// =====================================================================================
// rw::audio::core::CompressorLimiter1 bodies.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store. No DecFIGS DWARF exists.
//   ClearBuffer @0x82B671F0 -- store-for-store
//   Configure   @0x82B67188 -- store-for-store
//   Process     @0x82B64DB0 -- the gain kernel, see its comment
// See CompressorLimiter1.h for the byte-exact layout.
// =====================================================================================

#include "rw/audio/core/CompressorLimiter1.h"
#include "rw/audio/core/Mixer.h"  // Mixer (the process context) + SampleBuffer

#include <xtl.h>   // XMemSet
#include <xboxmath.h>

namespace rw
{
namespace audio
{
namespace core
{

const f32 CompressorLimiter1::mLpfPole = 0.997f;   // 0x8214AF04

// -------------------------------------------------------------------------------------
// ClearBuffer @0x82B671F0 -- XMemSet(self, 0, 0x30): zero the 48-byte envelope scratch.
// -------------------------------------------------------------------------------------
void CompressorLimiter1::ClearBuffer()
{
    XMemSet(mChannelHistory, 0, sizeof(mChannelHistory));
}

// -------------------------------------------------------------------------------------
// Configure @0x82B67188   (FLAG: rwaudio PDB reconcile 2026-06-27 -- member names)
//   self->mThresholdOn        = thresholdOn;                 // stfs f1 @ +0x30
//   self->mThresholdOff       = thresholdOff;                // stfs f2 @ +0x34
//   self->mCompExponent       = compExponent;                // stfs f3 @ +0x38
//   self->mAttackSamples      = attackSamples;               // stw  r7 @ +0x3C
//   self->mReleaseSamples     = releaseSamples;              // stw  r8 @ +0x40
//   self->mGroupChannels      = (groupChannels != 0);        // cntlzw/extrwi/xori @ +0x4C
//   self->mCompExponentStepOn = compExponent / (f32)attack;  // fcfid/frsp/fdivs @ +0x44
//   self->mCompExponentStepOff= compExponent / (f32)release; // fcfid/frsp/fdivs @ +0x48
// (store ORDER per the asm: +0x30, +0x34, +0x38, +0x3C, +0x40, +0x4C, then +0x44, +0x48 --
// the two derived steps come last, not in ascending offset order.)
//
// The bool is stored in the byte at +0x4C. The attack and release lengths pass through
// signed 64-bit integer conversion before computing the two float steps.
// -------------------------------------------------------------------------------------
void CompressorLimiter1::Configure(f32 thresholdOn, f32 thresholdOff, f32 compExponent,
                                     s32 attackSamples, s32 releaseSamples, bool groupChannels)
{
    mThresholdOn = thresholdOn;
    mThresholdOff = thresholdOff;
    mCompExponent = compExponent;
    mAttackSamples = attackSamples;
    mReleaseSamples = releaseSamples;
    mGroupChannels = static_cast<u8>(groupChannels ? 1 : 0);
    mCompExponentStepOn = compExponent / static_cast<f32>(static_cast<s64>(attackSamples));
    mCompExponentStepOff = compExponent / static_cast<f32>(static_cast<s64>(releaseSamples));
}

// -------------------------------------------------------------------------------------
// VectorProduct: name, parameters and their __restrict come from the X360 audio debug data, which gives both
// loops of Process's second pass one source line each, the calls. The body is read from ARTIST (0x82B67058 and
// 0x82B6710C, four vectors a round). __forceinline is ours: without it the compiler leaves one of the two calls.
// -------------------------------------------------------------------------------------
static __forceinline void VectorProduct(f32 *__restrict pDst, f32 *__restrict pSrc1, f32 *__restrict pSrc2, int numSamples)
{
    for (int i = 0; i < numSamples; i += 16)
    {
        const __vector4 *pSrc1Vector0 = reinterpret_cast<const __vector4 *>(&pSrc1[i]);
        const __vector4 *pSrc2Vector0 = reinterpret_cast<const __vector4 *>(&pSrc2[i]);
        *reinterpret_cast<__vector4 *>(&pDst[i]) = __vmulfp(*pSrc1Vector0, *pSrc2Vector0);

        const __vector4 *pSrc1Vector1 = reinterpret_cast<const __vector4 *>(&pSrc1[i + 4]);
        const __vector4 *pSrc2Vector1 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 4]);
        *reinterpret_cast<__vector4 *>(&pDst[i + 4]) = __vmulfp(*pSrc1Vector1, *pSrc2Vector1);

        const __vector4 *pSrc1Vector2 = reinterpret_cast<const __vector4 *>(&pSrc1[i + 8]);
        const __vector4 *pSrc2Vector2 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 8]);
        *reinterpret_cast<__vector4 *>(&pDst[i + 8]) = __vmulfp(*pSrc1Vector2, *pSrc2Vector2);

        const __vector4 *pSrc1Vector3 = reinterpret_cast<const __vector4 *>(&pSrc1[i + 12]);
        const __vector4 *pSrc2Vector3 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 12]);
        *reinterpret_cast<__vector4 *>(&pDst[i + 12]) = __vmulfp(*pSrc1Vector3, *pSrc2Vector3);
    }
}

// -------------------------------------------------------------------------------------
// Process @0x82B64DB0. Parameters, members and named locals come from the X360 audio debug data, which
// also gives the two inline steps, FilterAbsSignal and CalcExponent: compiled alone, both make the exact
// bytes of the copies that build keeps.
//
// First pass: per channel, 32 samples at a time, the filtered level and the exponent of each sample, then
// the gains (level / mThresholdOn) ^ exponent through XMVectorPowEst. Separate channels keep their gains
// in the destination buffer. Grouped channels (mGroupChannels) keep one set in destination channel 0:
// the smaller gain wins (vcmpgtuw, 0x82B66F24), and the first channel writes its own.
// Second pass: destination = source * gain. The grouped form runs from the last channel to the first,
// because channel 0 holds the gains.
//
// The gain pointers are __restrict: ARTIST loads mThresholdOn once before the channel loop (0x82B64E0C)
// and again only after the history stores (0x82B658F4), so the gain stores cannot alias it.
// Not exact: 13 words of the separate form's second pass and six uses of r19 / r20. ARTIST steps its destination pointer from the third
// vector of a round (0x82B67040), ours from the second.
// -------------------------------------------------------------------------------------
void CompressorLimiter1::Process(Mixer *pMixer, int numChannels)
{
    SampleBuffer *pSrcSampleBuffer = pMixer->GetSrcSampleBuffer();
    SampleBuffer *pDstSampleBuffer = pMixer->GetDstSampleBuffer();

    History *pHistory = mChannelHistory;
    for (u32 channel = 0; channel < static_cast<u32>(numChannels); ++channel)
    {
        f32 *__restrict pDst = pDstSampleBuffer->LockChannel(channel);
        f32 *__restrict pGroupGains = NULL;
        if (mGroupChannels)
        {
            pGroupGains = (channel != 0) ? pDstSampleBuffer->LockChannel(0) : pDst;
        }
        const f32 *pSrc = pSrcSampleBuffer->LockChannel(channel);

        if (!mGroupChannels)
        {
            __dcbt(0, pSrc);
            __dcbt(128, pSrc);
            __dcbt(256, pSrc);
            __dcbt(384, pSrc);
            __dcbt(0, pDst);
            __dcbt(128, pDst);
            __dcbt(256, pDst);
            __dcbt(384, pDst);

            for (int i = 0; i < 256; i += 32)
            {
                f32 lpfDelay1[32];
                f32 compExponentCurrent[32];
                // ARTIST weighs the 32 steps as memory traffic (each group of four levels runs first, 0x82B64F54), which
                // only a pointer to the array gives; the debug data lists memory locals only. Its name is ours.
                f32 *pLevels = lpfDelay1;

                pLevels[0] = FilterAbsSignal(pSrc[i], pHistory->lpfDelay1);
                pLevels[1] = FilterAbsSignal(pSrc[i + 1], pLevels[0]);
                pLevels[2] = FilterAbsSignal(pSrc[i + 2], pLevels[1]);
                pLevels[3] = FilterAbsSignal(pSrc[i + 3], pLevels[2]);
                compExponentCurrent[0] = CalcExponent(pHistory->compExponentCurrent, pLevels[0]);
                compExponentCurrent[1] = CalcExponent(compExponentCurrent[0], pLevels[1]);
                compExponentCurrent[2] = CalcExponent(compExponentCurrent[1], pLevels[2]);
                compExponentCurrent[3] = CalcExponent(compExponentCurrent[2], pLevels[3]);
                pLevels[4] = FilterAbsSignal(pSrc[i + 4], pLevels[3]);
                pLevels[5] = FilterAbsSignal(pSrc[i + 5], pLevels[4]);
                pLevels[6] = FilterAbsSignal(pSrc[i + 6], pLevels[5]);
                pLevels[7] = FilterAbsSignal(pSrc[i + 7], pLevels[6]);
                compExponentCurrent[4] = CalcExponent(compExponentCurrent[3], pLevels[4]);
                compExponentCurrent[5] = CalcExponent(compExponentCurrent[4], pLevels[5]);
                compExponentCurrent[6] = CalcExponent(compExponentCurrent[5], pLevels[6]);
                compExponentCurrent[7] = CalcExponent(compExponentCurrent[6], pLevels[7]);
                pLevels[8] = FilterAbsSignal(pSrc[i + 8], pLevels[7]);
                pLevels[9] = FilterAbsSignal(pSrc[i + 9], pLevels[8]);
                pLevels[10] = FilterAbsSignal(pSrc[i + 10], pLevels[9]);
                pLevels[11] = FilterAbsSignal(pSrc[i + 11], pLevels[10]);
                compExponentCurrent[8] = CalcExponent(compExponentCurrent[7], pLevels[8]);
                compExponentCurrent[9] = CalcExponent(compExponentCurrent[8], pLevels[9]);
                compExponentCurrent[10] = CalcExponent(compExponentCurrent[9], pLevels[10]);
                compExponentCurrent[11] = CalcExponent(compExponentCurrent[10], pLevels[11]);
                pLevels[12] = FilterAbsSignal(pSrc[i + 12], pLevels[11]);
                pLevels[13] = FilterAbsSignal(pSrc[i + 13], pLevels[12]);
                pLevels[14] = FilterAbsSignal(pSrc[i + 14], pLevels[13]);
                pLevels[15] = FilterAbsSignal(pSrc[i + 15], pLevels[14]);
                compExponentCurrent[12] = CalcExponent(compExponentCurrent[11], pLevels[12]);
                compExponentCurrent[13] = CalcExponent(compExponentCurrent[12], pLevels[13]);
                compExponentCurrent[14] = CalcExponent(compExponentCurrent[13], pLevels[14]);
                compExponentCurrent[15] = CalcExponent(compExponentCurrent[14], pLevels[15]);
                pLevels[16] = FilterAbsSignal(pSrc[i + 16], pLevels[15]);
                pLevels[17] = FilterAbsSignal(pSrc[i + 17], pLevels[16]);
                pLevels[18] = FilterAbsSignal(pSrc[i + 18], pLevels[17]);
                pLevels[19] = FilterAbsSignal(pSrc[i + 19], pLevels[18]);
                compExponentCurrent[16] = CalcExponent(compExponentCurrent[15], pLevels[16]);
                compExponentCurrent[17] = CalcExponent(compExponentCurrent[16], pLevels[17]);
                compExponentCurrent[18] = CalcExponent(compExponentCurrent[17], pLevels[18]);
                compExponentCurrent[19] = CalcExponent(compExponentCurrent[18], pLevels[19]);
                pLevels[20] = FilterAbsSignal(pSrc[i + 20], pLevels[19]);
                pLevels[21] = FilterAbsSignal(pSrc[i + 21], pLevels[20]);
                pLevels[22] = FilterAbsSignal(pSrc[i + 22], pLevels[21]);
                pLevels[23] = FilterAbsSignal(pSrc[i + 23], pLevels[22]);
                compExponentCurrent[20] = CalcExponent(compExponentCurrent[19], pLevels[20]);
                compExponentCurrent[21] = CalcExponent(compExponentCurrent[20], pLevels[21]);
                compExponentCurrent[22] = CalcExponent(compExponentCurrent[21], pLevels[22]);
                compExponentCurrent[23] = CalcExponent(compExponentCurrent[22], pLevels[23]);
                pLevels[24] = FilterAbsSignal(pSrc[i + 24], pLevels[23]);
                pLevels[25] = FilterAbsSignal(pSrc[i + 25], pLevels[24]);
                pLevels[26] = FilterAbsSignal(pSrc[i + 26], pLevels[25]);
                pLevels[27] = FilterAbsSignal(pSrc[i + 27], pLevels[26]);
                compExponentCurrent[24] = CalcExponent(compExponentCurrent[23], pLevels[24]);
                compExponentCurrent[25] = CalcExponent(compExponentCurrent[24], pLevels[25]);
                compExponentCurrent[26] = CalcExponent(compExponentCurrent[25], pLevels[26]);
                compExponentCurrent[27] = CalcExponent(compExponentCurrent[26], pLevels[27]);
                pLevels[28] = FilterAbsSignal(pSrc[i + 28], pLevels[27]);
                pLevels[29] = FilterAbsSignal(pSrc[i + 29], pLevels[28]);
                pLevels[30] = FilterAbsSignal(pSrc[i + 30], pLevels[29]);
                pLevels[31] = FilterAbsSignal(pSrc[i + 31], pLevels[30]);
                compExponentCurrent[28] = CalcExponent(compExponentCurrent[27], pLevels[28]);
                compExponentCurrent[29] = CalcExponent(compExponentCurrent[28], pLevels[29]);
                compExponentCurrent[30] = CalcExponent(compExponentCurrent[29], pLevels[30]);
                compExponentCurrent[31] = CalcExponent(compExponentCurrent[30], pLevels[31]);
                __dcbt(512 + i * 128, pSrc);
                pHistory->compExponentCurrent = compExponentCurrent[31];
                pHistory->lpfDelay1 = lpfDelay1[31];
                __dcbt(512 + i * 128, pDst);
                const f32 thresholdOnInverse = 1.0f / mThresholdOn;
                const __vector4 thresholdOnInverseVec = { thresholdOnInverse, thresholdOnInverse, thresholdOnInverse, thresholdOnInverse };
                __vector4 lpfDelay1Vec1 = { lpfDelay1[0], lpfDelay1[1], lpfDelay1[2], lpfDelay1[3] };
                __vector4 exponentVals1 = { compExponentCurrent[0], compExponentCurrent[1], compExponentCurrent[2], compExponentCurrent[3] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 0]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec1, thresholdOnInverseVec), exponentVals1);
                __vector4 lpfDelay1Vec2 = { lpfDelay1[4], lpfDelay1[5], lpfDelay1[6], lpfDelay1[7] };
                __vector4 exponentVals2 = { compExponentCurrent[4], compExponentCurrent[5], compExponentCurrent[6], compExponentCurrent[7] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 4]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec2, thresholdOnInverseVec), exponentVals2);
                __vector4 lpfDelay1Vec3 = { lpfDelay1[8], lpfDelay1[9], lpfDelay1[10], lpfDelay1[11] };
                __vector4 exponentVals3 = { compExponentCurrent[8], compExponentCurrent[9], compExponentCurrent[10], compExponentCurrent[11] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 8]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec3, thresholdOnInverseVec), exponentVals3);
                __vector4 lpfDelay1Vec4 = { lpfDelay1[12], lpfDelay1[13], lpfDelay1[14], lpfDelay1[15] };
                __vector4 exponentVals4 = { compExponentCurrent[12], compExponentCurrent[13], compExponentCurrent[14], compExponentCurrent[15] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 12]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec4, thresholdOnInverseVec), exponentVals4);
                __vector4 lpfDelay1Vec5 = { lpfDelay1[16], lpfDelay1[17], lpfDelay1[18], lpfDelay1[19] };
                __vector4 exponentVals5 = { compExponentCurrent[16], compExponentCurrent[17], compExponentCurrent[18], compExponentCurrent[19] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 16]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec5, thresholdOnInverseVec), exponentVals5);
                __vector4 lpfDelay1Vec6 = { lpfDelay1[20], lpfDelay1[21], lpfDelay1[22], lpfDelay1[23] };
                __vector4 exponentVals6 = { compExponentCurrent[20], compExponentCurrent[21], compExponentCurrent[22], compExponentCurrent[23] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 20]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec6, thresholdOnInverseVec), exponentVals6);
                __vector4 lpfDelay1Vec7 = { lpfDelay1[24], lpfDelay1[25], lpfDelay1[26], lpfDelay1[27] };
                __vector4 exponentVals7 = { compExponentCurrent[24], compExponentCurrent[25], compExponentCurrent[26], compExponentCurrent[27] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 24]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec7, thresholdOnInverseVec), exponentVals7);
                __vector4 lpfDelay1Vec8 = { lpfDelay1[28], lpfDelay1[29], lpfDelay1[30], lpfDelay1[31] };
                __vector4 exponentVals8 = { compExponentCurrent[28], compExponentCurrent[29], compExponentCurrent[30], compExponentCurrent[31] };
                *reinterpret_cast<__vector4 *>(&pDst[i + 28]) = XMVectorPowEst(__vmulfp(lpfDelay1Vec8, thresholdOnInverseVec), exponentVals8);
            }
        }
        else
        {
            __dcbt(0, pSrc);
            __dcbt(128, pSrc);
            __dcbt(256, pSrc);
            __dcbt(384, pSrc);
            __dcbt(0, pGroupGains);
            __dcbt(128, pGroupGains);
            __dcbt(256, pGroupGains);
            __dcbt(384, pGroupGains);

            const __vector4 zerosVect = { 0.0f, 0.0f, 0.0f, 0.0f };
            const __vector4 iVect = { static_cast<f32>(channel), static_cast<f32>(channel), static_cast<f32>(channel), static_cast<f32>(channel) };
            const __vector4 isFirstChannel = __vcmpeqfp(iVect, zerosVect);

            for (int i = 0; i < 256; i += 32)
            {
                f32 lpfDelay1[32];
                f32 compExponentCurrent[32];
                f32 *pLevels = lpfDelay1;

                pLevels[0] = FilterAbsSignal(pSrc[i], pHistory->lpfDelay1);
                pLevels[1] = FilterAbsSignal(pSrc[i + 1], pLevels[0]);
                pLevels[2] = FilterAbsSignal(pSrc[i + 2], pLevels[1]);
                pLevels[3] = FilterAbsSignal(pSrc[i + 3], pLevels[2]);
                compExponentCurrent[0] = CalcExponent(pHistory->compExponentCurrent, pLevels[0]);
                compExponentCurrent[1] = CalcExponent(compExponentCurrent[0], pLevels[1]);
                compExponentCurrent[2] = CalcExponent(compExponentCurrent[1], pLevels[2]);
                compExponentCurrent[3] = CalcExponent(compExponentCurrent[2], pLevels[3]);
                pLevels[4] = FilterAbsSignal(pSrc[i + 4], pLevels[3]);
                pLevels[5] = FilterAbsSignal(pSrc[i + 5], pLevels[4]);
                pLevels[6] = FilterAbsSignal(pSrc[i + 6], pLevels[5]);
                pLevels[7] = FilterAbsSignal(pSrc[i + 7], pLevels[6]);
                compExponentCurrent[4] = CalcExponent(compExponentCurrent[3], pLevels[4]);
                compExponentCurrent[5] = CalcExponent(compExponentCurrent[4], pLevels[5]);
                compExponentCurrent[6] = CalcExponent(compExponentCurrent[5], pLevels[6]);
                compExponentCurrent[7] = CalcExponent(compExponentCurrent[6], pLevels[7]);
                pLevels[8] = FilterAbsSignal(pSrc[i + 8], pLevels[7]);
                pLevels[9] = FilterAbsSignal(pSrc[i + 9], pLevels[8]);
                pLevels[10] = FilterAbsSignal(pSrc[i + 10], pLevels[9]);
                pLevels[11] = FilterAbsSignal(pSrc[i + 11], pLevels[10]);
                compExponentCurrent[8] = CalcExponent(compExponentCurrent[7], pLevels[8]);
                compExponentCurrent[9] = CalcExponent(compExponentCurrent[8], pLevels[9]);
                compExponentCurrent[10] = CalcExponent(compExponentCurrent[9], pLevels[10]);
                compExponentCurrent[11] = CalcExponent(compExponentCurrent[10], pLevels[11]);
                pLevels[12] = FilterAbsSignal(pSrc[i + 12], pLevels[11]);
                pLevels[13] = FilterAbsSignal(pSrc[i + 13], pLevels[12]);
                pLevels[14] = FilterAbsSignal(pSrc[i + 14], pLevels[13]);
                pLevels[15] = FilterAbsSignal(pSrc[i + 15], pLevels[14]);
                compExponentCurrent[12] = CalcExponent(compExponentCurrent[11], pLevels[12]);
                compExponentCurrent[13] = CalcExponent(compExponentCurrent[12], pLevels[13]);
                compExponentCurrent[14] = CalcExponent(compExponentCurrent[13], pLevels[14]);
                compExponentCurrent[15] = CalcExponent(compExponentCurrent[14], pLevels[15]);
                pLevels[16] = FilterAbsSignal(pSrc[i + 16], pLevels[15]);
                pLevels[17] = FilterAbsSignal(pSrc[i + 17], pLevels[16]);
                pLevels[18] = FilterAbsSignal(pSrc[i + 18], pLevels[17]);
                pLevels[19] = FilterAbsSignal(pSrc[i + 19], pLevels[18]);
                compExponentCurrent[16] = CalcExponent(compExponentCurrent[15], pLevels[16]);
                compExponentCurrent[17] = CalcExponent(compExponentCurrent[16], pLevels[17]);
                compExponentCurrent[18] = CalcExponent(compExponentCurrent[17], pLevels[18]);
                compExponentCurrent[19] = CalcExponent(compExponentCurrent[18], pLevels[19]);
                pLevels[20] = FilterAbsSignal(pSrc[i + 20], pLevels[19]);
                pLevels[21] = FilterAbsSignal(pSrc[i + 21], pLevels[20]);
                pLevels[22] = FilterAbsSignal(pSrc[i + 22], pLevels[21]);
                pLevels[23] = FilterAbsSignal(pSrc[i + 23], pLevels[22]);
                compExponentCurrent[20] = CalcExponent(compExponentCurrent[19], pLevels[20]);
                compExponentCurrent[21] = CalcExponent(compExponentCurrent[20], pLevels[21]);
                compExponentCurrent[22] = CalcExponent(compExponentCurrent[21], pLevels[22]);
                compExponentCurrent[23] = CalcExponent(compExponentCurrent[22], pLevels[23]);
                pLevels[24] = FilterAbsSignal(pSrc[i + 24], pLevels[23]);
                pLevels[25] = FilterAbsSignal(pSrc[i + 25], pLevels[24]);
                pLevels[26] = FilterAbsSignal(pSrc[i + 26], pLevels[25]);
                pLevels[27] = FilterAbsSignal(pSrc[i + 27], pLevels[26]);
                compExponentCurrent[24] = CalcExponent(compExponentCurrent[23], pLevels[24]);
                compExponentCurrent[25] = CalcExponent(compExponentCurrent[24], pLevels[25]);
                compExponentCurrent[26] = CalcExponent(compExponentCurrent[25], pLevels[26]);
                compExponentCurrent[27] = CalcExponent(compExponentCurrent[26], pLevels[27]);
                pLevels[28] = FilterAbsSignal(pSrc[i + 28], pLevels[27]);
                pLevels[29] = FilterAbsSignal(pSrc[i + 29], pLevels[28]);
                pLevels[30] = FilterAbsSignal(pSrc[i + 30], pLevels[29]);
                pLevels[31] = FilterAbsSignal(pSrc[i + 31], pLevels[30]);
                compExponentCurrent[28] = CalcExponent(compExponentCurrent[27], pLevels[28]);
                compExponentCurrent[29] = CalcExponent(compExponentCurrent[28], pLevels[29]);
                compExponentCurrent[30] = CalcExponent(compExponentCurrent[29], pLevels[30]);
                compExponentCurrent[31] = CalcExponent(compExponentCurrent[30], pLevels[31]);
                __dcbt(512 + i * 128, pSrc);
                pHistory->compExponentCurrent = compExponentCurrent[31];
                pHistory->lpfDelay1 = lpfDelay1[31];
                __dcbt(512 + i * 128, pGroupGains);
                const f32 thresholdOnInverse = 1.0f / mThresholdOn;
                const __vector4 thresholdOnInverseVec = { thresholdOnInverse, thresholdOnInverse, thresholdOnInverse, thresholdOnInverse };
                __vector4 lpfDelay1Vec1 = { lpfDelay1[0], lpfDelay1[1], lpfDelay1[2], lpfDelay1[3] };
                __vector4 exponentVals1 = { compExponentCurrent[0], compExponentCurrent[1], compExponentCurrent[2], compExponentCurrent[3] };
                __vector4 gains1 = XMVectorPowEst(__vmulfp(lpfDelay1Vec1, thresholdOnInverseVec), exponentVals1);
                __vector4 lpfDelay1Vec2 = { lpfDelay1[4], lpfDelay1[5], lpfDelay1[6], lpfDelay1[7] };
                __vector4 exponentVals2 = { compExponentCurrent[4], compExponentCurrent[5], compExponentCurrent[6], compExponentCurrent[7] };
                __vector4 gains2 = XMVectorPowEst(__vmulfp(lpfDelay1Vec2, thresholdOnInverseVec), exponentVals2);
                __vector4 lpfDelay1Vec3 = { lpfDelay1[8], lpfDelay1[9], lpfDelay1[10], lpfDelay1[11] };
                __vector4 exponentVals3 = { compExponentCurrent[8], compExponentCurrent[9], compExponentCurrent[10], compExponentCurrent[11] };
                __vector4 gains3 = XMVectorPowEst(__vmulfp(lpfDelay1Vec3, thresholdOnInverseVec), exponentVals3);
                __vector4 lpfDelay1Vec4 = { lpfDelay1[12], lpfDelay1[13], lpfDelay1[14], lpfDelay1[15] };
                __vector4 exponentVals4 = { compExponentCurrent[12], compExponentCurrent[13], compExponentCurrent[14], compExponentCurrent[15] };
                __vector4 gains4 = XMVectorPowEst(__vmulfp(lpfDelay1Vec4, thresholdOnInverseVec), exponentVals4);
                __vector4 lpfDelay1Vec5 = { lpfDelay1[16], lpfDelay1[17], lpfDelay1[18], lpfDelay1[19] };
                __vector4 exponentVals5 = { compExponentCurrent[16], compExponentCurrent[17], compExponentCurrent[18], compExponentCurrent[19] };
                __vector4 gains5 = XMVectorPowEst(__vmulfp(lpfDelay1Vec5, thresholdOnInverseVec), exponentVals5);
                __vector4 lpfDelay1Vec6 = { lpfDelay1[20], lpfDelay1[21], lpfDelay1[22], lpfDelay1[23] };
                __vector4 exponentVals6 = { compExponentCurrent[20], compExponentCurrent[21], compExponentCurrent[22], compExponentCurrent[23] };
                __vector4 gains6 = XMVectorPowEst(__vmulfp(lpfDelay1Vec6, thresholdOnInverseVec), exponentVals6);
                __vector4 lpfDelay1Vec7 = { lpfDelay1[24], lpfDelay1[25], lpfDelay1[26], lpfDelay1[27] };
                __vector4 exponentVals7 = { compExponentCurrent[24], compExponentCurrent[25], compExponentCurrent[26], compExponentCurrent[27] };
                __vector4 gains7 = XMVectorPowEst(__vmulfp(lpfDelay1Vec7, thresholdOnInverseVec), exponentVals7);
                __vector4 lpfDelay1Vec8 = { lpfDelay1[28], lpfDelay1[29], lpfDelay1[30], lpfDelay1[31] };
                __vector4 exponentVals8 = { compExponentCurrent[28], compExponentCurrent[29], compExponentCurrent[30], compExponentCurrent[31] };
                __vector4 gains8 = XMVectorPowEst(__vmulfp(lpfDelay1Vec8, thresholdOnInverseVec), exponentVals8);
                const __vector4 current1 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 0]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 0]) = __vsel(__vsel(current1, gains1, __vcmpgtuw(current1, gains1)), gains1, isFirstChannel);
                const __vector4 current2 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 4]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 4]) = __vsel(__vsel(current2, gains2, __vcmpgtuw(current2, gains2)), gains2, isFirstChannel);
                const __vector4 current3 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 8]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 8]) = __vsel(__vsel(current3, gains3, __vcmpgtuw(current3, gains3)), gains3, isFirstChannel);
                const __vector4 current4 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 12]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 12]) = __vsel(__vsel(current4, gains4, __vcmpgtuw(current4, gains4)), gains4, isFirstChannel);
                const __vector4 current5 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 16]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 16]) = __vsel(__vsel(current5, gains5, __vcmpgtuw(current5, gains5)), gains5, isFirstChannel);
                const __vector4 current6 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 20]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 20]) = __vsel(__vsel(current6, gains6, __vcmpgtuw(current6, gains6)), gains6, isFirstChannel);
                const __vector4 current7 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 24]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 24]) = __vsel(__vsel(current7, gains7, __vcmpgtuw(current7, gains7)), gains7, isFirstChannel);
                const __vector4 current8 = *reinterpret_cast<const __vector4 *>(&pGroupGains[i + 28]);
                *reinterpret_cast<__vector4 *>(&pGroupGains[i + 28]) = __vsel(__vsel(current8, gains8, __vcmpgtuw(current8, gains8)), gains8, isFirstChannel);
            }
        }

        ++pHistory;
    }

    if (!mGroupChannels)
    {
        for (u32 channel = 0; channel < static_cast<u32>(numChannels); ++channel)
        {
            f32 *pSrc = pSrcSampleBuffer->LockChannel(channel);
            f32 *pDst = pDstSampleBuffer->LockChannel(channel);
            VectorProduct(pDst, pSrc, pDst, 256);
        }
    }
    else
    {
        f32 *pGroupGains;
        for (int channel = numChannels - 1; channel >= 0; --channel)
        {
            f32 *pSrc = pSrcSampleBuffer->LockChannel(channel);
            f32 *pDst = pDstSampleBuffer->LockChannel(channel);
            if (channel <= 0)
                pGroupGains = pDst;
            else
                pGroupGains = pDstSampleBuffer->LockChannel(0);
            VectorProduct(pDst, pSrc, pGroupGains, 256);
        }
    }

    pMixer->SwapBuffers();
}

} // namespace core
} // namespace audio
} // namespace rw
