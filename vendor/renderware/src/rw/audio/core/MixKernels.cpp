// =====================================================================================
// rw::audio::core sample-buffer mixing kernel bodies.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm
// is authoritative for every store/coefficient. These
// kernels live in the library's
// private channel TU, so each body below is grounded in the disassembly.
//   CopyWithGain              @0x82B67200 -- VMX block kernel with scalar fallback
//   CopyWithGainRamp          @0x82B67400 -- VMX ramp kernel, lowered scalar
//   MixWithGain               @0x82B6A3F8 -- VMX block kernel with scalar fallback
//   MixWithGainRamp           @0x82B6A568 -- VMX ramp kernel, lowered scalar
//   ScaleSamples              @0x82B6B708 -- VMX block kernel, lowered scalar
//   DeClick                   @0x82B676F8 -- store-for-store
//   ReOrderRwAudioCoreToWave  @0x82B6B590 -- store-for-store
//   ReChannelGainWrite1x4/1x6/2x4/2x6/4x1/4x2/4x4/4x6/6x2/6x4/6x6
//                             @0x82B6ACA0..0x82B6B25C -- store-for-store
//   ReChannelGainWrite        @0x82B6B268 -- store-for-store (dispatcher)
//   ReChannelGainMix          @0x82B6AB48 -- store-for-store (routing tables FLAGGED)
//   ReChannelGainMixRamp      @0x82B6ABE8 -- store-for-store (routing tables FLAGGED)
//   GainVectorLinearAmplitude @0x82B69938 -- store-for-store
//   GainVectorLinearPower     @0x82B69AB0 -- store-for-store
//   GainVectorSine            @0x82B69C30 -- store-for-store
//
// VMX lowering note (the committed Fir64::MultiplyAccumulate idiom): the X360 gives the
// five block kernels a 128-byte-alignment test ((dst|src) & 0x7F, count & 0x3F) that
// selects between a 32-float lvx128/vmulfp128-vmaddfp/stvx128 block loop and a scalar
// fallback. CopyWithGain and MixWithGain use the native block operations.
// =====================================================================================

#include "rw/audio/core/MixKernels.h"
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/private/pbase.h" // PRIORITY_PERMANENT, PI, CPU_CLOCK_MULTIPLIER

#include <xtl.h>
#include <vectorintrinsics.h>

#include <cmath>   // std::sin / std::sqrt (the X360 CRT sin / fsqrts)
#include <cstring>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{

// flt_82011C14 == 0.70700002f -- the centre/mono fold-down gain scale.
const f32 KF_CHANNEL_FOLD = 0.70700002f;

// GAIN_DECLICK_FRAME_SIZE == 64 (rwaudiocore 2.11.00 base.h) -- the ramped head of the
// *WithGainRamp kernels (asm: the first do-while runs to src + 0x100 bytes; the flat
// gain is fmadds step * flt_8214AED8(64.0) + gain).
const s32 KI_GAIN_DECLICK_FRAME_SIZE = 64;

// =====================================================================================
// ReChannelGainMix / ReChannelGainMixRamp channel-routing descriptor block recovered
// byte-for-byte from ARTIST rodata @0x8214AFD0..0x8214B050.
//
//   flt_8214AFD0 -- the two gain-scale slots selected by descriptor bit 6. No shipped
//                   descriptor selects slots 2/3; the range table begins immediately
//                   after these two floats.
//   unk_8214AFD8 -- u8[6][6][2] {first,last} descriptor-range pairs, indexed
//                   2 * (6*numSrcChannels + numDstChannels - 7) (72 bytes; the size is
//                   attested by the indexing range over src/dst in 1..6 and by the pair
//                   table starting exactly 72 bytes later at 0x8214B020).
//   unk_8214B020 -- 48 packed pair descriptors: dst = b & 7,
//                   src = (b >> 3) & 7, scale slot = (b >> 6) & 3. The next rodata
//                   object begins at 0x8214B050.
// =====================================================================================
extern const f32 gReChannelGainScaleTable[2] = { 1.0f, 0.70700002f }; // flt_8214AFD0
extern const u8 gReChannelGainRangeTable[72] = {                       // unk_8214AFD8
    0x28, 0x28, 0x00, 0x01, 0xFF, 0xFF, 0x02, 0x03,
    0xFF, 0xFF, 0x04, 0x04, 0x05, 0x06, 0x28, 0x29,
    0xFF, 0xFF, 0x07, 0x08, 0xFF, 0xFF, 0x09, 0x0A,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0x0B, 0x0E, 0x0F, 0x12,
    0xFF, 0xFF, 0x28, 0x2B, 0xFF, 0xFF, 0x13, 0x16,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0x17, 0x1B, 0x1C, 0x21,
    0xFF, 0xFF, 0x22, 0x27, 0xFF, 0xFF, 0x28, 0x2D,
};
extern const u8 gReChannelGainPairTable[48] = {                       // unk_8214B020
    0x40, 0x41, 0x40, 0x41, 0x01, 0x00, 0x08, 0x00,
    0x09, 0x00, 0x0A, 0x00, 0x08, 0x10, 0x18, 0x00,
    0x09, 0x10, 0x19, 0x00, 0x0A, 0x13, 0x1C, 0x08,
    0x10, 0x20, 0x18, 0x00, 0x48, 0x00, 0x18, 0x49,
    0x11, 0x21, 0x48, 0x00, 0x1A, 0x49, 0x11, 0x23,
    0x00, 0x09, 0x12, 0x1B, 0x24, 0x2D, 0x00, 0x00,
};

} // namespace

// -------------------------------------------------------------------------------------
// CopyWithGain @0x82B67200 -- pDst[i] = pSrc[i] * gain.
//
// The scalar path handles unaligned buffers or counts that are not multiples of 64.
// The aligned path loads and multiplies a full 128-byte line before clearing and
// storing the destination line.
// -------------------------------------------------------------------------------------
// The audio PDB keeps the three *OptimizedImplementation bodies apart and records them inlined in their callers.
__forceinline void CopyWithGainOptimizedImplementation(f32 *__restrict pDst, f32 *__restrict pSrc, f32 gain, s32 numSamples)
{
    __vector4 *__restrict pDstVector = reinterpret_cast<__vector4 *>(pDst);
    const __vector4 *pSrcVector = reinterpret_cast<const __vector4 *>(pSrc);
    __dcbt(0, pSrcVector);
    const __vector4 *const pEnd = pSrcVector + (numSamples >> 2);
    const __vector4 vecgain = {gain, gain, gain, gain};
    do
    {
        __vector4 samples0 = pSrcVector[0];
        __vector4 samples1 = pSrcVector[1];
        __vector4 samples2 = pSrcVector[2];
        __vector4 samples3 = pSrcVector[3];
        __vector4 samples4 = pSrcVector[4];
        __vector4 samples5 = pSrcVector[5];
        __vector4 samples6 = pSrcVector[6];
        __vector4 samples7 = pSrcVector[7];
        pSrcVector += 8;
        if (pSrcVector != pEnd)
            __dcbt(0, pSrcVector);

        samples0 = __vmulfp(vecgain, samples0);
        samples1 = __vmulfp(vecgain, samples1);
        samples2 = __vmulfp(vecgain, samples2);
        samples3 = __vmulfp(vecgain, samples3);
        samples4 = __vmulfp(vecgain, samples4);
        samples5 = __vmulfp(vecgain, samples5);
        samples6 = __vmulfp(vecgain, samples6);
        samples7 = __vmulfp(vecgain, samples7);
        __dcbz128(0, pDstVector);
        pDstVector[0] = samples0;
        pDstVector[1] = samples1;
        pDstVector[2] = samples2;
        pDstVector[3] = samples3;
        pDstVector[4] = samples4;
        pDstVector[5] = samples5;
        pDstVector[6] = samples6;
        pDstVector[7] = samples7;
        pDstVector += 8;
    } while (pSrcVector != pEnd);
}

void CopyWithGain(f32 *__restrict pDst, f32 *__restrict pSrc, f32 gain, u32 numSamples)
{
    if (((reinterpret_cast<uintptr_t>(pDst) | reinterpret_cast<uintptr_t>(pSrc)) & 127) == 0 && (numSamples & 63) == 0)
    {
        CopyWithGainOptimizedImplementation(pDst, pSrc, gain, numSamples);
    }
    else
    {
        const f32 *const pEnd = pDst + numSamples;
        const f32 *pIn = pSrc;
        for (f32 *pOut = pDst; pOut < pEnd; ++pOut, ++pIn)
            *pOut = *pIn * gain;
    }
}

// -------------------------------------------------------------------------------------
// CopyWithGainRamp @0x82B67400 -- de-clicked gain ramp (VMX-only on X360; the mixer
// always hands it 128-byte-aligned frame buffers and count == MIXER_FRAME_SIZE(256)).
//
// The head loop's lane vector v0 = {g, g+s, g+2s, g+3s} advances by the rodata group
// multipliers {1..8} * (4s) per 4-sample group (vmaddfp vG = vK*v13 + v0 with
// v13 = {4s x4}; unk_8214B110..8214B180 hold the lane constants {1},{2},{3},{7},{8},
// {4},{5},{6}), so sample i multiplies by exactly gain + step*i. After the first 64
// samples (2 blocks, GAIN_DECLICK_FRAME_SIZE) the gain freezes at
// gain + step*64 (fmadds f11 = f2 * flt_8214AED8(64.0) + f1) for the remaining
// (4*count & ~0xF) bytes.
//
// The destination vectors are __restrict like the parameter they come from: ARTIST keeps the two ramp passes rolled
// (0x82B67500..0x82B67598), which this compiler does only for a restrict destination.
// -------------------------------------------------------------------------------------
void CopyWithGainRamp(f32 *__restrict pDst, f32 *__restrict pSrc, f32 gain, f32 gainIncrement, u32 numSamples)
{
    __vector4 *__restrict pDstVector = reinterpret_cast<__vector4 *>(pDst);
    const __vector4 *pSrcVector = reinterpret_cast<const __vector4 *>(pSrc);
    const f32 finalGain = gain + gainIncrement * 64.0f; // the gain after the ramp, ARTIST 0x8214AED8
    const f32 gainIncrement4 = gainIncrement * 4.0f;
    __dcbt(0, pSrcVector);
    const __vector4 *const pEnd = pSrcVector + (numSamples >> 2);
    __vector4 vecgain = {gain, gain + gainIncrement, gain + gainIncrement * 2.0f, gain + gainIncrement * 3.0f};
    const __vector4 vecgainincrement = {gainIncrement4, gainIncrement4, gainIncrement4, gainIncrement4};
    static const __vector4 one = {1.0f, 1.0f, 1.0f, 1.0f};
    static const __vector4 two = {2.0f, 2.0f, 2.0f, 2.0f};
    static const __vector4 three = {3.0f, 3.0f, 3.0f, 3.0f};
    static const __vector4 seven = {7.0f, 7.0f, 7.0f, 7.0f};
    static const __vector4 eight = {8.0f, 8.0f, 8.0f, 8.0f};
    static const __vector4 four = {4.0f, 4.0f, 4.0f, 4.0f};
    static const __vector4 five = {5.0f, 5.0f, 5.0f, 5.0f};
    static const __vector4 six = {6.0f, 6.0f, 6.0f, 6.0f};

    // The first KI_GAIN_DECLICK_FRAME_SIZE samples ramp.
    const __vector4 *const pRampEnd = pSrcVector + KI_GAIN_DECLICK_FRAME_SIZE / 4;
    do
    {
        const __vector4 samples0 = pSrcVector[0];
        const __vector4 samples1 = pSrcVector[1];
        const __vector4 samples2 = pSrcVector[2];
        const __vector4 samples3 = pSrcVector[3];
        const __vector4 samples4 = pSrcVector[4];
        const __vector4 samples5 = pSrcVector[5];
        const __vector4 samples6 = pSrcVector[6];
        const __vector4 samples7 = pSrcVector[7];
        pSrcVector += 8;
        __dcbt(0, pSrcVector);

        const __vector4 vecgain0 = vecgain;
        const __vector4 vecgain1 = __vmaddfp(one, vecgainincrement, vecgain);
        const __vector4 vecgain2 = __vmaddfp(two, vecgainincrement, vecgain);
        const __vector4 vecgain3 = __vmaddfp(three, vecgainincrement, vecgain);
        const __vector4 vecgain4 = __vmaddfp(four, vecgainincrement, vecgain);
        const __vector4 vecgain5 = __vmaddfp(five, vecgainincrement, vecgain);
        const __vector4 vecgain6 = __vmaddfp(six, vecgainincrement, vecgain);
        const __vector4 vecgain7 = __vmaddfp(seven, vecgainincrement, vecgain);
        vecgain = __vmaddfp(eight, vecgainincrement, vecgain);

        __dcbz128(0, pDstVector);
        pDstVector[0] = __vmulfp(vecgain0, samples0);
        pDstVector[1] = __vmulfp(vecgain1, samples1);
        pDstVector[2] = __vmulfp(vecgain2, samples2);
        pDstVector[3] = __vmulfp(vecgain3, samples3);
        pDstVector[4] = __vmulfp(vecgain4, samples4);
        pDstVector[5] = __vmulfp(vecgain5, samples5);
        pDstVector[6] = __vmulfp(vecgain6, samples6);
        pDstVector[7] = __vmulfp(vecgain7, samples7);
        pDstVector += 8;
    } while (pSrcVector != pRampEnd);

    // The rest holds the final gain.
    const __vector4 finalvecgain = {finalGain, finalGain, finalGain, finalGain};
    do
    {
        const __vector4 samples0 = pSrcVector[0];
        const __vector4 samples1 = pSrcVector[1];
        const __vector4 samples2 = pSrcVector[2];
        const __vector4 samples3 = pSrcVector[3];
        const __vector4 samples4 = pSrcVector[4];
        const __vector4 samples5 = pSrcVector[5];
        const __vector4 samples6 = pSrcVector[6];
        const __vector4 samples7 = pSrcVector[7];
        pSrcVector += 8;
        if (pSrcVector != pEnd)
            __dcbt(0, pSrcVector);

        __dcbz128(0, pDstVector);
        pDstVector[0] = __vmulfp(finalvecgain, samples0);
        pDstVector[1] = __vmulfp(finalvecgain, samples1);
        pDstVector[2] = __vmulfp(finalvecgain, samples2);
        pDstVector[3] = __vmulfp(finalvecgain, samples3);
        pDstVector[4] = __vmulfp(finalvecgain, samples4);
        pDstVector[5] = __vmulfp(finalvecgain, samples5);
        pDstVector[6] = __vmulfp(finalvecgain, samples6);
        pDstVector[7] = __vmulfp(finalvecgain, samples7);
        pDstVector += 8;
    } while (pSrcVector != pEnd);
}

// -------------------------------------------------------------------------------------
// MixWithGain @0x82B6A3F8 -- pDst[i] += pSrc[i] * gain. Same alignment split as
// CopyWithGain (scalar fmadds fallback / 32-float vmaddfp block loop), same values.
// -------------------------------------------------------------------------------------
__forceinline void MixWithGainOptimizedImplementation(f32 *__restrict pDst, f32 *__restrict pSrc, f32 gain, u32 numSamples)
{
    __dcbt(0, pSrc);
    const __vector4 vecgain = {gain, gain, gain, gain};
    __vector4 *__restrict pDstVector = reinterpret_cast<__vector4 *>(pDst);
    const __vector4 *pSrcVector = reinterpret_cast<const __vector4 *>(pSrc);
    const __vector4 *const pEnd = pSrcVector + (numSamples >> 2);
    do
    {
        __dcbt(0, pDstVector);
        const __vector4 samples0 = pSrcVector[0];
        const __vector4 samples1 = pSrcVector[1];
        const __vector4 samples2 = pSrcVector[2];
        const __vector4 samples3 = pSrcVector[3];
        const __vector4 samples4 = pSrcVector[4];
        const __vector4 samples5 = pSrcVector[5];
        const __vector4 samples6 = pSrcVector[6];
        const __vector4 samples7 = pSrcVector[7];
        pSrcVector += 8;
        if (pSrcVector != pEnd)
            __dcbt(0, pSrcVector);

        pDstVector[0] = __vmaddfp(vecgain, samples0, pDstVector[0]);
        pDstVector[1] = __vmaddfp(vecgain, samples1, pDstVector[1]);
        pDstVector[2] = __vmaddfp(vecgain, samples2, pDstVector[2]);
        pDstVector[3] = __vmaddfp(vecgain, samples3, pDstVector[3]);
        pDstVector[4] = __vmaddfp(vecgain, samples4, pDstVector[4]);
        pDstVector[5] = __vmaddfp(vecgain, samples5, pDstVector[5]);
        pDstVector[6] = __vmaddfp(vecgain, samples6, pDstVector[6]);
        pDstVector[7] = __vmaddfp(vecgain, samples7, pDstVector[7]);
        pDstVector += 8;
    } while (pSrcVector != pEnd);
}

void MixWithGain(f32 *__restrict pDst, f32 *__restrict pSrc, f32 gain, u32 numSamples)
{
    if (((reinterpret_cast<uintptr_t>(pDst) | reinterpret_cast<uintptr_t>(pSrc)) & 127) == 0 && (numSamples & 63) == 0)
    {
        MixWithGainOptimizedImplementation(pDst, pSrc, gain, numSamples);
    }
    else
    {
        const f32 *const pEnd = pDst + numSamples;
        const f32 *pIn = pSrc;
        for (f32 *pOut = pDst; pOut < pEnd; ++pOut, ++pIn)
            *pOut += *pIn * gain;
    }
}

// -------------------------------------------------------------------------------------
// MixWithGainRamp @0x82B6A568 -- accumulating CopyWithGainRamp (identical ramp lane
// construction from unk_8214B1E0..8214B250, vmaddfp accumulate instead of vmulfp write).
// -------------------------------------------------------------------------------------
void MixWithGainRamp(f32 *__restrict pDst, f32 *__restrict pSrc, f32 gain, f32 gainIncrement, u32 numSamples)
{
    __vector4 *__restrict pDstVector = reinterpret_cast<__vector4 *>(pDst);
    const __vector4 *pSrcVector = reinterpret_cast<const __vector4 *>(pSrc);
    const f32 finalGain = gain + gainIncrement * 64.0f; // the gain after the ramp, ARTIST 0x8214AED8
    const f32 gainIncrement4 = gainIncrement * 4.0f;
    __dcbt(0, pSrcVector);
    const __vector4 *const pEnd = pSrcVector + (numSamples >> 2);
    __vector4 vecgain = {gain, gain + gainIncrement, gain + gainIncrement * 2.0f, gain + gainIncrement * 3.0f};
    const __vector4 vecgainincrement = {gainIncrement4, gainIncrement4, gainIncrement4, gainIncrement4};
    static const __vector4 one = {1.0f, 1.0f, 1.0f, 1.0f};
    static const __vector4 two = {2.0f, 2.0f, 2.0f, 2.0f};
    static const __vector4 three = {3.0f, 3.0f, 3.0f, 3.0f};
    static const __vector4 seven = {7.0f, 7.0f, 7.0f, 7.0f};
    static const __vector4 eight = {8.0f, 8.0f, 8.0f, 8.0f};
    static const __vector4 four = {4.0f, 4.0f, 4.0f, 4.0f};
    static const __vector4 five = {5.0f, 5.0f, 5.0f, 5.0f};
    static const __vector4 six = {6.0f, 6.0f, 6.0f, 6.0f};

    // The first KI_GAIN_DECLICK_FRAME_SIZE samples ramp.
    const __vector4 *const pRampEnd = pSrcVector + KI_GAIN_DECLICK_FRAME_SIZE / 4;
    do
    {
        __dcbt(0, pDstVector);
        const __vector4 samples0 = pSrcVector[0];
        const __vector4 samples1 = pSrcVector[1];
        const __vector4 samples2 = pSrcVector[2];
        const __vector4 samples3 = pSrcVector[3];
        const __vector4 samples4 = pSrcVector[4];
        const __vector4 samples5 = pSrcVector[5];
        const __vector4 samples6 = pSrcVector[6];
        const __vector4 samples7 = pSrcVector[7];
        pSrcVector += 8;
        __dcbt(0, pSrcVector);

        const __vector4 vecgain0 = vecgain;
        const __vector4 vecgain1 = __vmaddfp(one, vecgainincrement, vecgain);
        const __vector4 vecgain2 = __vmaddfp(two, vecgainincrement, vecgain);
        const __vector4 vecgain3 = __vmaddfp(three, vecgainincrement, vecgain);
        const __vector4 vecgain4 = __vmaddfp(four, vecgainincrement, vecgain);
        const __vector4 vecgain5 = __vmaddfp(five, vecgainincrement, vecgain);
        const __vector4 vecgain6 = __vmaddfp(six, vecgainincrement, vecgain);
        const __vector4 vecgain7 = __vmaddfp(seven, vecgainincrement, vecgain);
        vecgain = __vmaddfp(eight, vecgainincrement, vecgain);

        pDstVector[0] = __vmaddfp(vecgain0, samples0, pDstVector[0]);
        pDstVector[1] = __vmaddfp(vecgain1, samples1, pDstVector[1]);
        pDstVector[2] = __vmaddfp(vecgain2, samples2, pDstVector[2]);
        pDstVector[3] = __vmaddfp(vecgain3, samples3, pDstVector[3]);
        pDstVector[4] = __vmaddfp(vecgain4, samples4, pDstVector[4]);
        pDstVector[5] = __vmaddfp(vecgain5, samples5, pDstVector[5]);
        pDstVector[6] = __vmaddfp(vecgain6, samples6, pDstVector[6]);
        pDstVector[7] = __vmaddfp(vecgain7, samples7, pDstVector[7]);
        pDstVector += 8;
    } while (pSrcVector != pRampEnd);

    // The rest holds the final gain.
    const __vector4 finalvecgain = {finalGain, finalGain, finalGain, finalGain};
    do
    {
        __dcbt(0, pDstVector);
        const __vector4 samples0 = pSrcVector[0];
        const __vector4 samples1 = pSrcVector[1];
        const __vector4 samples2 = pSrcVector[2];
        const __vector4 samples3 = pSrcVector[3];
        const __vector4 samples4 = pSrcVector[4];
        const __vector4 samples5 = pSrcVector[5];
        const __vector4 samples6 = pSrcVector[6];
        const __vector4 samples7 = pSrcVector[7];
        pSrcVector += 8;
        if (pSrcVector != pEnd)
            __dcbt(0, pSrcVector);

        pDstVector[0] = __vmaddfp(finalvecgain, samples0, pDstVector[0]);
        pDstVector[1] = __vmaddfp(finalvecgain, samples1, pDstVector[1]);
        pDstVector[2] = __vmaddfp(finalvecgain, samples2, pDstVector[2]);
        pDstVector[3] = __vmaddfp(finalvecgain, samples3, pDstVector[3]);
        pDstVector[4] = __vmaddfp(finalvecgain, samples4, pDstVector[4]);
        pDstVector[5] = __vmaddfp(finalvecgain, samples5, pDstVector[5]);
        pDstVector[6] = __vmaddfp(finalvecgain, samples6, pDstVector[6]);
        pDstVector[7] = __vmaddfp(finalvecgain, samples7, pDstVector[7]);
        pDstVector += 8;
    } while (pSrcVector != pEnd);
}

// -------------------------------------------------------------------------------------
// ScaleSamples @0x82B6B708 -- pData[i] *= scale, guarded by count > 0 (blelr). Same
// alignment split (scalar fmuls fallback / 32-float vmulfp128 block loop).
// -------------------------------------------------------------------------------------
__forceinline void ScaleSamplesOptimizedImplementation(f32 *pData, f32 gain, s32 numSamples)
{
    __dcbt(0, pData);
    const __vector4 vecgain = {gain, gain, gain, gain};
    __vector4 *pVector = reinterpret_cast<__vector4 *>(pData);
    const __vector4 *const pEnd = pVector + (numSamples >> 2);
    do
    {
        pVector[0] = __vmulfp(vecgain, pVector[0]);
        pVector[1] = __vmulfp(vecgain, pVector[1]);
        pVector[2] = __vmulfp(vecgain, pVector[2]);
        pVector[3] = __vmulfp(vecgain, pVector[3]);
        pVector[4] = __vmulfp(vecgain, pVector[4]);
        pVector[5] = __vmulfp(vecgain, pVector[5]);
        pVector[6] = __vmulfp(vecgain, pVector[6]);
        pVector[7] = __vmulfp(vecgain, pVector[7]);
        pVector += 8;
        if (pVector != pEnd)
            __dcbt(0, pVector);
    } while (pVector != pEnd);
}

void ScaleSamples(f32 *pData, f32 gain, s32 numSamples)
{
    if (numSamples <= 0)
        return;

    if ((reinterpret_cast<uintptr_t>(pData) & 127) == 0 && (numSamples & 63) == 0)
    {
        ScaleSamplesOptimizedImplementation(pData, gain, numSamples);
    }
    else
    {
        const f32 *const pEnd = pData + numSamples;
        for (f32 *pSample = pData; pSample < pEnd; ++pSample)
            *pSample = *pSample * gain;
    }
}

// -------------------------------------------------------------------------------------
// DeClick @0x82B676F8 -- fold each channel's residual click value into the first 16
// output samples with linearly decaying coefficients (16-j)/17, then clear it.
//
// Float literals are the X360 rodata values verbatim (flt_8214B190..flt_8214B1C8, with
// 10/17 sourced from flt_820581AC -- same value, shared rodata slot). The asm reloads
// pDeClickValue[ch] before every fmadds (alias-exact); re-reading the array element
// per tap preserves that.
// -------------------------------------------------------------------------------------
void DeClick(SampleBuffer *pSampleBuffer, f32 *pDeClickValue, u32 numChannels, u32)
{
    for (u32 ch = 0; ch < numChannels; ++ch)
    {
        // lhz 0xE(r3) * ch, scaled to floats; lwz 4(r3) base.
        f32 *pOut = pSampleBuffer->LockChannel(ch);

        pOut[0] += pDeClickValue[ch] * 0.94117647f;
        pOut[1] += pDeClickValue[ch] * 0.88235295f;
        pOut[2] += pDeClickValue[ch] * 0.82352942f;
        pOut[3] += pDeClickValue[ch] * 0.7647059f;
        pOut[4] += pDeClickValue[ch] * 0.70588237f;
        pOut[5] += pDeClickValue[ch] * 0.64705884f;
        pOut[6] += pDeClickValue[ch] * 0.58823532f;
        pOut[7] += pDeClickValue[ch] * 0.52941179f;
        pOut[8] += pDeClickValue[ch] * 0.47058824f;
        pOut[9] += pDeClickValue[ch] * 0.41176471f;
        pOut[10] += pDeClickValue[ch] * 0.35294119f;
        pOut[11] += pDeClickValue[ch] * 0.29411766f;
        pOut[12] += pDeClickValue[ch] * 0.23529412f;
        pOut[13] += pDeClickValue[ch] * 0.17647059f;
        pOut[14] += pDeClickValue[ch] * 0.11764706f;
        pOut[15] += pDeClickValue[ch] * 0.05882353f;

        pDeClickValue[ch] = 0.0f; // stfs flt_82001CC0(0.0)
    }
}

// -------------------------------------------------------------------------------------
// ReOrderRwAudioCoreToWave @0x82B6B590 -- planar rwaudio channels -> interleaved WAV.
// rwaudio channel order (attested by this map + the 6x2/6x4 fold-downs):
//   ch0 = FL, ch1 = C, ch2 = FR, ch3 = BL, ch4 = BR, ch5 = LFE
// WAV 5.1 order: { FL, FR, C, LFE, BL, BR } = { ch0, ch2, ch1, ch5, ch3, ch4 }.
// -------------------------------------------------------------------------------------
void ReOrderRwAudioCoreToWave(f32 *pDst, void *pSampleBuffer, u32 numChannels, u32 numSamples)
{
    SampleBuffer *pSrcSampleBuffer = static_cast<SampleBuffer *>(pSampleBuffer);

    if (numChannels == 6)
    {
        const f32 *pSrc1 = pSrcSampleBuffer->LockChannel(1);
        const f32 *pSrc2 = pSrcSampleBuffer->LockChannel(2);
        const f32 *pSrc4 = pSrcSampleBuffer->LockChannel(4);
        const f32 *pSrc3 = pSrcSampleBuffer->LockChannel(3);
        const f32 *pSrc0 = pSrcSampleBuffer->LockChannel(0);
        const f32 *pSrc5 = pSrcSampleBuffer->LockChannel(5);
        const f32 *pEnd = pSrc2 + numSamples;
        while (pSrc2 < pEnd)
        {
            pDst[2] = *pSrc1++;
            pDst[1] = *pSrc2++;
            pDst[5] = *pSrc4++;
            pDst[4] = *pSrc3++;
            pDst[0] = *pSrc0++;
            pDst[3] = *pSrc5++;
            pDst += 6;
        }
    }
    else if (numChannels == 4)
    {
        const f32 *pSrc1 = pSrcSampleBuffer->LockChannel(1);
        const f32 *pSrc3 = pSrcSampleBuffer->LockChannel(3);
        const f32 *pSrc2 = pSrcSampleBuffer->LockChannel(2);
        const f32 *pSrc0 = pSrcSampleBuffer->LockChannel(0);
        const f32 *pEnd = pSrc1 + numSamples;
        while (pSrc1 < pEnd)
        {
            pDst[1] = *pSrc1++;
            pDst[3] = *pSrc3++;
            pDst[2] = *pSrc2++;
            pDst[0] = *pSrc0++;
            pDst += 4;
        }
    }
    else if (numChannels == 2)
    {
        const f32 *pSrc1 = pSrcSampleBuffer->LockChannel(1);
        const f32 *pSrc0 = pSrcSampleBuffer->LockChannel(0);
        const f32 *pEnd = pSrc1 + numSamples;
        while (pSrc1 < pEnd)
        {
            pDst[1] = *pSrc1++;
            pDst[0] = *pSrc0++;
            pDst += 2;
        }
    }
    else if (numChannels == 1)
    {
        XMemCpy(pDst, pSrcSampleBuffer->mpSamples, numSamples * sizeof(f32));
    }
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite1x4 @0x82B6ACA0 -- mono -> quad: equal-power split into FL/FR
// (both at gain * 0.707; the second CopyWithGain reuses f1, which the first call
// preserves), rears zeroed.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite1x4(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    const f32 scaled = gain * KF_CHANNEL_FOLD; // fmuls f1, f1, flt_82011C14
    CopyWithGain(ppDst[0], ppSrc[0], scaled, numSamples);
    CopyWithGain(ppDst[1], ppSrc[0], scaled, numSamples); // f1 unchanged across the call
    const u32 bytes = static_cast<u32>(numSamples) << 2;
    ::XMemSet(ppDst[2], 0, bytes);
    ::XMemSet(ppDst[3], 0, bytes);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite1x6 @0x82B6AD10 -- mono -> 5.1: straight into the centre channel
// (ch1, no fold gain), all other channels zeroed.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite1x6(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    CopyWithGain(ppDst[1], ppSrc[0], gain, numSamples);
    const u32 bytes = static_cast<u32>(numSamples) << 2;
    ::XMemSet(ppDst[0], 0, bytes);
    ::XMemSet(ppDst[2], 0, bytes);
    ::XMemSet(ppDst[3], 0, bytes);
    ::XMemSet(ppDst[4], 0, bytes);
    ::XMemSet(ppDst[5], 0, bytes);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite2x4 @0x82B6ADA8 -- stereo -> quad: L/R into fronts, rears zeroed.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite2x4(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
    CopyWithGain(ppDst[1], ppSrc[1], gain, numSamples);
    const u32 bytes = static_cast<u32>(numSamples) << 2;
    ::XMemSet(ppDst[2], 0, bytes);
    ::XMemSet(ppDst[3], 0, bytes);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite2x6 @0x82B6AE08 -- stereo -> 5.1: L -> FL (ch0), R -> FR (ch2);
// centre/rears/LFE zeroed.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite2x6(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
    CopyWithGain(ppDst[2], ppSrc[1], gain, numSamples);
    const u32 bytes = static_cast<u32>(numSamples) << 2;
    ::XMemSet(ppDst[1], 0, bytes);
    ::XMemSet(ppDst[3], 0, bytes);
    ::XMemSet(ppDst[4], 0, bytes);
    ::XMemSet(ppDst[5], 0, bytes);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite4x1 @0x82B6AE88 -- quad -> mono: sum all four into dst channel 0.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite4x1(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    f32 *dst0 = ppDst[0]; // lwz r29, 0(r3)
    CopyWithGain(dst0, ppSrc[0], gain, numSamples);
    MixWithGain(dst0, ppSrc[1], gain, numSamples);
    MixWithGain(dst0, ppSrc[2], gain, numSamples);
    MixWithGain(dst0, ppSrc[3], gain, numSamples);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite4x2 @0x82B6AEE8 -- quad -> stereo: L = FL + BL, R = FR + BR.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite4x2(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    f32 *dst0 = ppDst[0];
    CopyWithGain(dst0, ppSrc[0], gain, numSamples);
    MixWithGain(dst0, ppSrc[2], gain, numSamples);
    f32 *dst1 = ppDst[1];
    CopyWithGain(dst1, ppSrc[1], gain, numSamples);
    MixWithGain(dst1, ppSrc[3], gain, numSamples);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite4x4 @0x82B6AF50 -- quad -> quad: four straight copies.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite4x4(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
    CopyWithGain(ppDst[1], ppSrc[1], gain, numSamples);
    CopyWithGain(ppDst[2], ppSrc[2], gain, numSamples);
    CopyWithGain(ppDst[3], ppSrc[3], gain, numSamples);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite4x6 @0x82B6AFB0 -- quad -> 5.1: FL -> ch0, FR -> ch2, BL -> ch3,
// BR -> ch4; centre (ch1) and LFE (ch5) zeroed.
// -------------------------------------------------------------------------------------
void ReChannelGainWrite4x6(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
    CopyWithGain(ppDst[2], ppSrc[1], gain, numSamples);
    CopyWithGain(ppDst[3], ppSrc[2], gain, numSamples);
    CopyWithGain(ppDst[4], ppSrc[3], gain, numSamples);
    const u32 bytes = static_cast<u32>(numSamples) << 2;
    ::XMemSet(ppDst[1], 0, bytes);
    ::XMemSet(ppDst[5], 0, bytes);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite6x2 @0x82B6B0A0 -- 5.1 -> stereo fold-down:
//   L = 0.707*C + FL + BL,  R = 0.707*C + FR + BR  (LFE dropped).
// -------------------------------------------------------------------------------------
void ReChannelGainWrite6x2(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    const f32 foldGain = gain * KF_CHANNEL_FOLD; // fmuls f11, f12, flt_82011C14
    f32 *dst0 = ppDst[0];
    CopyWithGain(dst0, ppSrc[1], foldGain, numSamples); // centre
    MixWithGain(dst0, ppSrc[0], gain, numSamples);      // FL
    MixWithGain(dst0, ppSrc[3], gain, numSamples);      // BL (f1 preserved)
    f32 *dst1 = ppDst[1];
    CopyWithGain(dst1, ppSrc[1], foldGain, numSamples); // centre
    MixWithGain(dst1, ppSrc[2], gain, numSamples);      // FR
    MixWithGain(dst1, ppSrc[4], gain, numSamples);      // BR
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite6x4 @0x82B6B148 -- 5.1 -> quad fold-down:
//   FL' = 0.707*C + FL, FR' = 0.707*C + FR, BL' = BL, BR' = BR (LFE dropped).
// -------------------------------------------------------------------------------------
void ReChannelGainWrite6x4(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    const f32 foldGain = gain * KF_CHANNEL_FOLD;
    CopyWithGain(ppDst[0], ppSrc[1], foldGain, numSamples);
    MixWithGain(ppDst[0], ppSrc[0], gain, numSamples);
    CopyWithGain(ppDst[1], ppSrc[1], foldGain, numSamples);
    MixWithGain(ppDst[1], ppSrc[2], gain, numSamples);
    CopyWithGain(ppDst[2], ppSrc[3], gain, numSamples); // f1 = gain after the Mix
    CopyWithGain(ppDst[3], ppSrc[4], gain, numSamples);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite6x6 @0x82B6B1E8 -- 5.1 -> 5.1: six straight copies (channel 1
// first, exactly as the asm orders them).
// -------------------------------------------------------------------------------------
void ReChannelGainWrite6x6(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    CopyWithGain(ppDst[1], ppSrc[1], gain, numSamples);
    CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
    CopyWithGain(ppDst[2], ppSrc[2], gain, numSamples);
    CopyWithGain(ppDst[3], ppSrc[3], gain, numSamples);
    CopyWithGain(ppDst[4], ppSrc[4], gain, numSamples);
    CopyWithGain(ppDst[5], ppSrc[5], gain, numSamples);
}

// -------------------------------------------------------------------------------------
// ReChannelGainWrite @0x82B6B268 -- the channel-remap dispatcher (see MixKernels.h).
// -------------------------------------------------------------------------------------
// The jumps to nonStandard are the original's: the X360 audio PDB lists that label in this function.
void ReChannelGainWrite(f32 *ppDst[], f32 *ppSrc[], f32 gain,
                      u32 numDstChannels, u32 numSrcChannels, u32 numSamples)
{
    if (numSrcChannels == 1)
    {
        if (numDstChannels == 1)
        {
            CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
        }
        else if (numDstChannels == 2)
        {
            // Mono -> stereo: both sides at gain * 0.707 (the second call reuses f1).
            const f32 scaled = gain * KF_CHANNEL_FOLD; // fmuls f1, f1, flt_82011C14
            CopyWithGain(ppDst[0], ppSrc[0], scaled, numSamples);
            CopyWithGain(ppDst[1], ppSrc[0], scaled, numSamples);
        }
        else if (numDstChannels == 4)
        {
            ReChannelGainWrite1x4(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 6)
        {
            ReChannelGainWrite1x6(ppDst, ppSrc, gain, numSamples);
        }
        else
            goto nonStandard;
    }
    else if (numSrcChannels == 2)
    {
        if (numDstChannels == 1)
        {
            // Stereo -> mono: L + R summed into dst channel 0.
            CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
            MixWithGain(ppDst[0], ppSrc[1], gain, numSamples);
        }
        else if (numDstChannels == 2)
        {
            CopyWithGain(ppDst[0], ppSrc[0], gain, numSamples);
            CopyWithGain(ppDst[1], ppSrc[1], gain, numSamples);
        }
        else if (numDstChannels == 4)
        {
            ReChannelGainWrite2x4(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 6)
        {
            ReChannelGainWrite2x6(ppDst, ppSrc, gain, numSamples);
        }
        else
            goto nonStandard;
    }
    else if (numSrcChannels == 4)
    {
        if (numDstChannels == 1)
        {
            ReChannelGainWrite4x1(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 2)
        {
            ReChannelGainWrite4x2(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 4)
        {
            ReChannelGainWrite4x4(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 6)
        {
            ReChannelGainWrite4x6(ppDst, ppSrc, gain, numSamples);
        }
        else
            goto nonStandard;
    }
    else if (numSrcChannels == 6)
    {
        if (numDstChannels == 1)
        {
            ReChannelGainWrite6x1(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 2)
        {
            ReChannelGainWrite6x2(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 4)
        {
            ReChannelGainWrite6x4(ppDst, ppSrc, gain, numSamples);
        }
        else if (numDstChannels == 6)
        {
            ReChannelGainWrite6x6(ppDst, ppSrc, gain, numSamples);
        }
        else
            goto nonStandard;
    }
    else
        goto nonStandard;

    return;

nonStandard:
    // Any other pair (ARTIST 0x82B6B48C): copy channel by channel and silence the rest.
    if (numSrcChannels < numDstChannels)
    {
        u32 channel;
        for (channel = 0; channel < numSrcChannels; ++channel)
            CopyWithGain(ppDst[channel], ppSrc[channel], gain, numSamples);
        for (; channel < numDstChannels; ++channel)
            XMemSet(ppDst[channel], 0, numSamples * sizeof(f32));
    }
    else
    {
        for (u32 channel = 0; channel < numDstChannels; ++channel)
            CopyWithGain(ppDst[channel], ppSrc[channel], gain, numSamples);
    }
}

// -------------------------------------------------------------------------------------
// ReChannelGainMix @0x82B6AB48 -- table-driven accumulate remap (Send::Process).
// Descriptor decode, bit-exact to the asm's rlwinm forms:
//   dst channel = b & 7            (clrlslwi r11, 29,2 -> word index)
//   src channel = (b >> 3) & 7     (rlwinm 31,27,29    -> word index)
//   gain scale  = table[(b>>6)&3]  (rlwinm 28,4,29     -> float index)
// The asm re-reads the range table's `last` byte after every call; the table is const
// rodata so a hoisted read is value-identical.
// -------------------------------------------------------------------------------------
void ReChannelGainMix(f32 *ppDst[], f32 *ppSrc[], f32 gain,
                      u32 numDstChannels, u32 numSrcChannels, u32 numSamples)
{
    // mulli r11, r7, 6 ; add r6 ; addi -7 ; slwi 1.
    const u8 *range =
        &gReChannelGainRangeTable[2 * (6 * numSrcChannels + numDstChannels - 7)];
    // ARTIST 0x82B6ABCC re-reads the range end (lbz 1(r30)) after every pair.
    for (u32 first = range[0]; first <= range[1]; ++first)
    {
        const u8 b = gReChannelGainPairTable[first];
        MixWithGain(ppDst[b & 7], ppSrc[(b >> 3) & 7],
                    gReChannelGainScaleTable[(b >> 6) & 3] * gain, numSamples);
    }
}

// -------------------------------------------------------------------------------------
// ReChannelGainMixRamp @0x82B6ABE8 -- ramped ReChannelGainMix. Ramp step =
// (targetGain - currentGain) * flt_8214B268 (0.015384615f == 1/65); each routed pair
// runs MixWithGainRamp from scale*currentGain with scale*step.
// -------------------------------------------------------------------------------------
void ReChannelGainMixRamp(f32 *ppDst[], f32 *ppSrc[], f32 targetGain, f32 currentGain,
                      u32 numDstChannels, u32 numSrcChannels, u32 numSamples)
{
    const f32 step = (targetGain - currentGain) * 0.015384615f; // fmuls f8, f13, flt_8214B268

    const u8 *range =
        &gReChannelGainRangeTable[2 * (6 * numSrcChannels + numDstChannels - 7)];
    for (u32 first = range[0]; first <= range[1]; ++first)
    {
        const u8 b = gReChannelGainPairTable[first];
        const f32 scale = gReChannelGainScaleTable[(b >> 6) & 3];
        MixWithGainRamp(ppDst[b & 7], ppSrc[(b >> 3) & 7], scale * currentGain,
                        scale * step, numSamples);
    }
}

// -------------------------------------------------------------------------------------
// GainVectorLinearAmplitude @0x82B69938 -- linear gain ramp filler (see MixKernels.h).
//
// Shared skeleton (all three fillers):
//   last  (r26) = numSamples + startIndex - 1   -- last ramp position to render
//   limit (r28) = min(last, rampLength - 1)     -- last position still ON the ramp
//   startIndex < 0: out[0] = startGain, blkmov-replicate over the -startIndex leading
//   entries, clamp index to 0 and advance the output cursor.
//   Ramp loop: positions index+1 .. limit+1 (the asm evaluates the curve at i = pos+1).
//   Tail: positions past the ramp filled with endGain via the same blkmov replicate.
// The delta test is fcmpu/blt: NaN deltas take the fade-up body, hence !(delta < 0).
// -------------------------------------------------------------------------------------
int GainVectorLinearAmplitude(f32 *pFadeGainVector, s32 numSamples, f32 startGain, f32 endGain,
                 s32 currentFadeSample, s32 fadeSamplesTotal)
{
    f32 *pGain = pFadeGainVector;
    const f32 deltaGain = endGain - startGain;
    const s32 lastSample = numSamples + currentFadeSample - 1;
    const s32 lastFadeSample = lastSample > fadeSamplesTotal - 1 ? fadeSamplesTotal - 1 : lastSample;

    // Ahead of the fade: hold the start gain. (The compiler fills through _blkmov, ARTIST 0x82B699A0.)
    for (; currentFadeSample < 0; ++currentFadeSample)
        *pGain++ = startGain;

    const f32 fadeSamples = static_cast<f32>(fadeSamplesTotal);
    const f32 gainStep = deltaGain / fadeSamples;

    if (deltaGain >= 0.0f)
    {
        for (; currentFadeSample <= lastFadeSample; ++currentFadeSample)
            *pGain++ = static_cast<f32>(currentFadeSample + 1) * gainStep + startGain;
    }
    else
    {
        for (; currentFadeSample <= lastFadeSample; ++currentFadeSample)
            *pGain++ = endGain - (fadeSamples - static_cast<f32>(currentFadeSample + 1)) * gainStep;
    }

    // Past the fade: hold the end gain.
    for (; currentFadeSample <= lastSample; ++currentFadeSample)
        *pGain++ = endGain;
    return 1;
}

// -------------------------------------------------------------------------------------
// GainVectorLinearPower @0x82B69AB0 -- equal-power (sqrt) gain ramp filler. Identical
// skeleton; curve = sqrt(i) * delta/sqrt(rampLength) (fsqrts on the fcfid-converted
// integers).
// -------------------------------------------------------------------------------------
int GainVectorLinearPower(f32 *pFadeGainVector, s32 numSamples, f32 startGain, f32 endGain,
                 s32 currentFadeSample, s32 fadeSamplesTotal)
{
    f32 *pGain = pFadeGainVector;
    const f32 deltaGain = endGain - startGain;
    const s32 lastSample = numSamples + currentFadeSample - 1;
    const s32 lastFadeSample = lastSample > fadeSamplesTotal - 1 ? fadeSamplesTotal - 1 : lastSample;

    // Ahead of the fade: hold the start gain. (The compiler fills through _blkmov, ARTIST 0x82B69B1C.)
    for (; currentFadeSample < 0; ++currentFadeSample)
        *pGain++ = startGain;

    const f32 fadeSamples = static_cast<f32>(fadeSamplesTotal);
    const f32 gainStep = deltaGain / std::sqrt(fadeSamples);

    if (deltaGain >= 0.0f)
    {
        for (; currentFadeSample <= lastFadeSample; ++currentFadeSample)
            *pGain++ = std::sqrt(static_cast<f32>(currentFadeSample + 1)) * gainStep + startGain;
    }
    else
    {
        for (; currentFadeSample <= lastFadeSample; ++currentFadeSample)
            *pGain++ = endGain - std::sqrt(fadeSamples - static_cast<f32>(currentFadeSample + 1)) * gainStep;
    }

    // Past the fade: hold the end gain.
    for (; currentFadeSample <= lastSample; ++currentFadeSample)
        *pGain++ = endGain;
    return 1;
}

// -------------------------------------------------------------------------------------
// GainVectorSine @0x82B69C30 -- quarter-sine gain ramp filler. Identical skeleton;
// curve angle = i * PI/(2*rampLength) with PI = flt_8214AED4 (3.1415927f) and the CRT
// double `sin` (bl sin, frsp on the result).
// -------------------------------------------------------------------------------------
int GainVectorSine(f32 *pFadeGainVector, s32 numSamples, f32 startGain, f32 endGain,
                 s32 currentFadeSample, s32 fadeSamplesTotal)
{
    f32 *pGain = pFadeGainVector;
    const f32 deltaGain = endGain - startGain;
    const s32 lastSample = numSamples + currentFadeSample - 1;
    const s32 lastFadeSample = lastSample > fadeSamplesTotal - 1 ? fadeSamplesTotal - 1 : lastSample;

    // Ahead of the fade: hold the start gain. (The compiler fills through _blkmov, ARTIST 0x82B69CA0.)
    for (; currentFadeSample < 0; ++currentFadeSample)
        *pGain++ = startGain;

    const f32 fadeSamples = static_cast<f32>(fadeSamplesTotal);
    const f32 angleStep = PI / (fadeSamples * 2.0f);

    if (deltaGain >= 0.0f)
    {
        for (; currentFadeSample <= lastFadeSample; ++currentFadeSample)
        {
            const f32 sine = static_cast<f32>(std::sin(static_cast<f64>(static_cast<f32>(currentFadeSample + 1) * angleStep)));
            *pGain++ = sine * deltaGain + startGain;
        }
    }
    else
    {
        for (; currentFadeSample <= lastFadeSample; ++currentFadeSample)
        {
            const f32 sine = static_cast<f32>(std::sin(static_cast<f64>((fadeSamples - static_cast<f32>(currentFadeSample + 1)) * angleStep)));
            *pGain++ = endGain - sine * deltaGain;
        }
    }

    // Past the fade: hold the end gain.
    for (; currentFadeSample <= lastSample; ++currentFadeSample)
        *pGain++ = endGain;
    return 1;
}

} // namespace core
} // namespace audio
} // namespace rw

// ---------------------------------------------------------------------------
// ReChannelGainWrite6x1 @0x82B6B030 -- 5.1 -> mono fold-down. ARTIST copies
// centre first, then accumulates front-right, rear-right, rear-left, front-left;
// the LFE channel is deliberately omitted.
// ---------------------------------------------------------------------------
namespace rw { namespace audio { namespace core {
void ReChannelGainWrite6x1(f32 *ppDst[], f32 *ppSrc[], f32 gain, u32 numSamples)
{
    f32 *dst0 = ppDst[0];
    CopyWithGain(dst0, ppSrc[1], gain, numSamples);
    MixWithGain(dst0, ppSrc[2], gain, numSamples);
    MixWithGain(dst0, ppSrc[4], gain, numSamples);
    MixWithGain(dst0, ppSrc[3], gain, numSamples);
    MixWithGain(dst0, ppSrc[0], gain, numSamples);
}
} } }
