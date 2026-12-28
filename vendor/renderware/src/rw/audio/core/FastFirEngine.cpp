// =====================================================================================
// rw::audio::core::FastFirEngine bodies -- the partitioned-convolution FIR engine behind
// the impulse-response reverb plug-in (rw::audio::core::ReverbIR1).
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store and branch. The Xbox 360 RenderWare PDB corroborates
// the FFT descriptor and the Reset signature. See FastFirEngine.h for the X360 layout.
//
// Members: the constructor and destructor, Reset, SetChannels, Configure, Filter (the
// per-frame partition/FFT/MAC/IFFT driver), LoadDistributionCalc (the per-pass work
// split), MultiplyAccumulateComplex (the complex MAC kernel, hand-written VMX on the
// console) and EstimateLoad (the CPU-cost model ReverbIR1 budgets with).
// =====================================================================================

#include "rw/audio/core/FastFirEngine.h"
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h" // rw::audio::core::System (the shared allocator @+0x14)

#include <cmath>
#include "rw/audio/core/private/pbase.h" // PRIORITY_PERMANENT
#include <vectorintrinsics.h>
#include <xtl.h> // XMemSet / XMemCpy, the XDK block fill and copy ARTIST calls

namespace rw
{
namespace audio
{
namespace core
{

// The cost model's weights, in the units LoadDistributionCalc divides out (audio PDB static members).
const f32 FastFirEngine::K_FFT = 25.15f;  // ARTIST 0x8214AFB4, per channel per N log2 N
const f32 FastFirEngine::K_MAC = 19.22f;  // ARTIST 0x8214AFB8, per complex MAC sample
const f32 FastFirEngine::K_OADD = 50.09f; // ARTIST 0x8214AFBC, per output channel per sample

// -------------------------------------------------------------------------------------
// FastFirEngine::FastFirEngine -- clear only the running-state / handle slots the console
// writes (the sizing/pointer members are set later by Configure). Store order matches.
// -------------------------------------------------------------------------------------
FastFirEngine::FastFirEngine()
{
    mFFTInstance.pData = 0;
    mFFTInstance.size = 0;
    mpBuffer = 0; // +0x00
    miCurPass = 0;      // +0x5C
    miWriteBlock = 0;   // +0x30
    miPingA = 0;        // +0x64
    miPingB = 0;        // +0x68
    miFftDone = 0;      // +0x80
    miMacDone = 0;      // +0x84
    miIfftDone = 0;     // +0x88
}

// -------------------------------------------------------------------------------------
// FastFirEngine::~FastFirEngine -- release the scratch block through the System allocator
// and free the FFT context. Unlike Reset it neither nulls the slots nor clears the running
// state; it is the teardown path of ReverbIR1's deleting destructor.
// -------------------------------------------------------------------------------------
FastFirEngine::~FastFirEngine()
{
    if (mpBuffer)
        System::GetInstance()->mpAllocator->Free(mpBuffer, 0);

    if (mFFTInstance.pData)
        FFT_Free(&mFFTInstance);
}

// -------------------------------------------------------------------------------------
// FastFirEngine::Reset @0x82B6E7C0 -- free + null the scratch block and the FFT context, then
// zero the per-frame running state so the engine can be re-Configured or restarted cleanly.
// -------------------------------------------------------------------------------------
void FastFirEngine::Reset()
{
    if (mpBuffer)
    {
        System::GetInstance()->mpAllocator->Free(mpBuffer, 0);
        mpBuffer = 0;
    }
    if (mFFTInstance.pData)
    {
        FFT_Free(&mFFTInstance);
        mFFTInstance.pData = 0;
    }

    miCurPass = 0;
    miWriteBlock = 0;
    miPingA = 0;
    miPingB = 0;
    miFftDone = 0;
    miMacDone = 0;
    miIfftDone = 0;
}

// -------------------------------------------------------------------------------------
// FastFirEngine::SetChannels @0x82B68150 -- record the input/output channel counts; ret 1.
// -------------------------------------------------------------------------------------
int FastFirEngine::SetChannels(s32 inputChannels, s32 outputChannels)
{
    miInputChannels = inputChannels;   // stw r4 @ +0x74
    miOutputChannels = outputChannels; // stw r5 @ +0x78
    return 1;
}

// -------------------------------------------------------------------------------------
// FastFirEngine::Configure @0x82B6F048 -- (re)build the engine for a `blockSize`-sample FFT
// partition scheme over an `impulseSamples`-long response:
//   * partition count       = ceil(impulseSamples / blockSize)         (+ its remainder)
//   * transform length       = round-up(2*blockSize + 2, 16)            (real FFT + guard)
//   * one contiguous scratch block holds, in order: the two input partitions, the frequency
//     ring, the convolution accumulator, the two output partitions, and the LoadRecord table.
// All arithmetic below is store-for-store from the asm; the only float, mfField60, is
// (blockSize-a4)/blockSize * 100.0 (flt_8214AED0). The dead compiler trap checks (__twllei /
// __twlgei divide guards) are dropped -- the divisions express them.
// -------------------------------------------------------------------------------------
int FastFirEngine::Configure(s32 mixFrameSamples, s32 blockSize, s32 retainedBlockSamples,
                             s32 retainedFFTSamples, s32 filterChannels, s32 impulseSamples,
                             s16 *pImpulse, bool swapData)
{
    if (mpBuffer)
        Reset();

    // Partition the impulse response into blockSize-sample blocks; a partial tail becomes
    // its own (shorter) block.
    if (impulseSamples % blockSize == 0)
    {
        miField34 = blockSize;
        miNumBlocks = impulseSamples / blockSize;
    }
    else
    {
        miField34 = impulseSamples % blockSize;
        miNumBlocks = impulseSamples / blockSize + 1;
    }

    miFrameLen = mixFrameSamples;   // +0x38 (samples delivered per Filter call)
    miBlockLen = blockSize;  // +0x3C
    miField50 = blockSize;   // +0x50

    const s32 fftClearLen = 2 * blockSize + 2;
    miFftClearLen = fftClearLen; // +0x40

    // mfField60 = ((blockSize - retainedBlockSamples) / blockSize) * 100  (overlap percentage).
    mfField60 = (static_cast<f32>(blockSize - retainedBlockSamples) / static_cast<f32>(blockSize)) * 100.0f;

    // Transform length rounded up to a multiple of 16.
    s32 v37 = fftClearLen / 16;
    if (fftClearLen % 16)
        ++v37;
    const s32 blockFftLen = 16 * v37;

    const s32 outputChannels = miOutputChannels; // v38 (a1[30])
    const s32 inputChannels = miInputChannels;   // v40 (a1[29])

    miField44 = retainedFFTSamples;              // +0x44
    miField4C = retainedFFTSamples;              // +0x4C
    miBlockStride = blockFftLen; // +0x48
    miBlockFftLen = blockFftLen; // +0x24
    miNumPasses = blockSize / mixFrameSamples; // +0x54

    // Byte spans of the sub-regions inside the single scratch block.
    const s32 numBlocks = miNumBlocks;
    const s32 numPasses = blockSize / mixFrameSamples;                        // v42
    const s32 outPartBytes = 8 * outputChannels * blockSize;           // v44
    const s32 inFreqBytes = 4 * inputChannels * blockFftLen;           // v45
    const s32 convBytes = 4 * outputChannels * blockFftLen;            // v46
    const s32 impFreqBytes = 4 * numBlocks * inputChannels * retainedFFTSamples;       // v47

    miConvBytes = convBytes; // +0x20

    const u32 totalBytes = static_cast<u32>(
        2 * (6 * numPasses + inFreqBytes) + convBytes + outPartBytes + impFreqBytes); // v48

    // Straight to the System allocator's aligned Alloc (flags 1, align 16, offset 0); the
    // console does not go through System::Alloc here.
    void *buffer = System::GetInstance()->mpAllocator->Alloc(totalBytes, "Reverb IR Buffer", 1, 16, 0);
    mpBuffer = buffer;
    XMemSet(buffer, 0, totalBytes);

    // Carve the sub-region bases (the asm walks a running byte cursor).
    char *cursor = static_cast<char *>(buffer);
    mpInput[0] = reinterpret_cast<f32 *>(cursor);
    cursor += inFreqBytes;
    mpInput[1] = reinterpret_cast<f32 *>(cursor);
    cursor += inFreqBytes;
    mpFreq = reinterpret_cast<f32 *>(cursor);
    cursor += impFreqBytes;
    mpConv = reinterpret_cast<f32 *>(cursor);
    cursor += convBytes;
    mpOutput[0] = reinterpret_cast<f32 *>(cursor);
    cursor += outPartBytes / 2;
    mpOutput[1] = reinterpret_cast<f32 *>(cursor);
    cursor += outPartBytes / 2;
    mpDist = reinterpret_cast<LoadRecord *>(cursor);

    // log2 of the (2*blockSize) transform size for the FFT allocation.
    s32 sizeLog2 = 0;
    for (s32 n = 2 * blockSize; n > 1; n /= 2)
        ++sizeLog2;

    if (!mFFTInstance.pData)
    {
        FFT_Alloc(sizeLog2, false, &mFFTInstance);
        FFT_Init(mFFTInstance.pData);
    }

    miField28 = filterChannels;             // +0x28
    mpImpulse = pImpulse;       // +0x10
    const s32 impStride = retainedFFTSamples + 8;     // v60
    miField58 = impStride;      // +0x58

    // History-prime walk. In the X360 build this loop carries NO memory side effect (the
    // body was folded away by the compiler); reproduced faithfully for parity.
    if (swapData == 1)
    {
        const s32 guard = miNumBlocks * impStride * filterChannels;
        if (guard > 0)
        {
            s16 *pWalk = pImpulse;
            s32 count = 0;
            do
            {
                ++count;
                pWalk += 2;
            } while (count < miField58 * miNumBlocks * miField28);
            (void)pWalk;
        }
    }

    LoadDistributionCalc(this, sizeLog2, miNumBlocks);
    return 1;
}

// -------------------------------------------------------------------------------------
// FastFirEngine::Filter @0x82B6D068 -- process one frame:
//   1. stage this frame's input samples into the current input partition slot;
//   2. run this pass's forward FFTs (zero-padding then transforming the fresh partitions);
//   3. run this pass's complex MACs (impulse-partition x frequency-partition -> accumulator);
//   4. run this pass's inverse FFTs of finished accumulators;
//   5. on the last pass: overlap-add the finished output partition, advance the write ring,
//      flip the double buffers, and reset the running counters;
//   6. copy the finished output partition out to the output node.
// The Xbox 360 SDK signature also supplies the owning System. The ARTIST path
// overwrites its argument register before using it.
// -------------------------------------------------------------------------------------
void FastFirEngine::Filter(SampleBuffer *pSrcSampleBuffer, SampleBuffer *pDstSampleBuffer, System *)
{
    f32 *pSignal = 0;
    s16 *pFilter = 0;

    // Queue this frame's input.
    for (u32 channel = 0; channel < static_cast<u32>(miInputChannels); ++channel)
    {
        XMemCpy(mpInput[miPingB] + (miFrameLen * miCurPass + miBlockStride * channel),
                pSrcSampleBuffer->LockChannel(channel), miFrameLen * sizeof(f32));
    }

    LoadRecord *const pMixFrameWork = mpDist;

    // Forward transforms of the block that finished queuing.
    if (pMixFrameWork[miCurPass].miFftCount > 0)
    {
        void *pFFT = mFFTInstance.pData;
        const s32 processing = !miPingB;
        for (s32 channel = miFftDone; channel < miFftDone + pMixFrameWork[miCurPass].miFftCount; ++channel)
        {
            f32 *pFFTBuf = mpInput[processing] + miBlockStride * channel;
            const s32 clearSamples = miFftClearLen - miBlockLen;
            XMemSet(pFFTBuf + miBlockLen, 0, clearSamples * sizeof(f32));
            FFT_ForwardReal(pFFT, pFFTBuf);
            XMemCpy(mpFreq + (miWriteBlock * miInputChannels + channel) * miField4C, pFFTBuf,
                    miField44 * sizeof(f32));
        }
        miFftDone += pMixFrameWork[miCurPass].miFftCount;
    }

    // Multiply the filter blocks with the signal blocks.
    if (pMixFrameWork[miCurPass].miMacCount > 0)
    {
        for (s32 channel = 0; channel < miOutputChannels; ++channel)
        {
            f32 *pIFFTBuf = mpConv + miBlockFftLen * channel;
            if (miMacDone == 0)
                XMemSet(pIFFTBuf, 0, miBlockFftLen * sizeof(f32));

            for (s32 block = miMacDone; block < pMixFrameWork[miCurPass].miMacCount + miMacDone; ++block)
            {
                s32 signalBlock = miWriteBlock - block;
                if (signalBlock < 0)
                    signalBlock += miNumBlocks;

                // One filter channel, or one input channel, serves every output channel.
                if (miField28 == 1)
                {
                    if (channel == 0)
                        pFilter = mpImpulse + miField58 * block;
                }
                else
                {
                    pFilter = mpImpulse + (miField28 * block + channel) * miField58;
                }

                if (miInputChannels == 1)
                {
                    if (channel == 0)
                        pSignal = mpFreq + miField4C * signalBlock;
                }
                else
                {
                    pSignal = mpFreq + (miInputChannels * signalBlock + channel) * miField4C;
                }

                MultiplyAccumulateComplex(this, pSignal, pFilter, pIFFTBuf);
            }
        }
        miMacDone += pMixFrameWork[miCurPass].miMacCount;
    }

    // Inverse transforms.
    if (pMixFrameWork[miCurPass].miIfftCount > 0)
    {
        void *pFFT = mFFTInstance.pData;
        for (s32 channel = miIfftDone; channel < pMixFrameWork[miCurPass].miIfftCount + miIfftDone; ++channel)
            FFT_InverseReal(pFFT, mpConv + miBlockFftLen * channel);
        miIfftDone += pMixFrameWork[miCurPass].miIfftCount;
    }

    if (miCurPass >= miNumPasses - 1)
    {
        // Last frame of the block: overlap-add it, move on one block and swap the buffers.
        const s32 processing = !miPingA;
        for (s32 channel = 0; channel < miOutputChannels; ++channel)
        {
            f32 *pIFFTBuf = mpConv + miBlockFftLen * channel;
            f32 *pNext = mpOutput[miPingA] + miBlockLen * channel;
            f32 *pCurrent = mpOutput[processing] + miBlockLen * channel;
            for (s32 i = 0; i < miBlockLen; ++i)
            {
                pCurrent[i] += pIFFTBuf[i];
                pNext[i] = pIFFTBuf[i + miBlockLen];
            }
        }

        ++miWriteBlock;
        if (miWriteBlock >= miNumBlocks)
            miWriteBlock = 0;

        if (miPingA == 0)
        {
            miPingA = 1;
            miPingB = 1;
        }
        else
        {
            miPingA = 0;
            miPingB = 0;
        }
        miCurPass = 0;
        miFftDone = 0;
        miMacDone = 0;
        miIfftDone = 0;
    }
    else
    {
        ++miCurPass;
    }

    for (u32 channel = 0; channel < static_cast<u32>(miOutputChannels); ++channel)
    {
        XMemCpy(pDstSampleBuffer->LockChannel(channel),
                mpOutput[miPingA] + (miFrameLen * miCurPass + channel * miBlockLen), miFrameLen * sizeof(f32));
    }
}

// -------------------------------------------------------------------------------------
// FastFirEngine::LoadDistributionCalc -- split the frame's work across the miNumPasses
// sub-passes. Costs are in forward-FFT units: a forward or inverse FFT costs 1, the
// overlap-add costs outCh * 50.09 / ((log2 N - 1) * 25.15), and each MAC costs the share
// macTotal / numBlocks of macTotal = (1 - overlap%/100) * numBlocks * outCh * 19.22 /
// ((log2 N - 1) * 25.15). Each pass takes remaining / passesLeft, then greedily assigns the
// forward FFTs, then the MACs, then the inverse FFTs while at least half the next item's
// cost is left in its budget; whatever it did not spend carries over. The last pass picks up
// any inverse FFTs still unassigned. The counts accumulate onto the table Configure zeroed.
// (The comparisons keep the console's NaN behaviour.)
// -------------------------------------------------------------------------------------
void FastFirEngine::LoadDistributionCalc(FastFirEngine *self, s32 fftOrder, s32 blocks)
{
    const f32 oaddCost = static_cast<f32>(self->miOutputChannels) * K_OADD / (static_cast<f32>(fftOrder - 1) * K_FFT);
    const f32 macCost = (1.0f - self->mfField60 * 0.01f) * static_cast<f32>(blocks)
                      * static_cast<f32>(self->miOutputChannels) * K_MAC / (static_cast<f32>(fftOrder - 1) * K_FFT);
    const f32 blockCost = macCost / static_cast<f32>(blocks);
    f32 totalCost = oaddCost + static_cast<f32>(self->miInputChannels)
                  + static_cast<f32>(self->miOutputChannels) + macCost;

    f32 nextCost = 1.0f;
    s32 fftCount = 0;
    s32 macCount = 0;
    s32 ifftCount = 0;

    for (s32 frame = 0; frame < self->miNumPasses; ++frame)
    {
        const f32 frameCost = totalCost / static_cast<f32>(self->miNumPasses - frame);
        f32 remaining = frameCost;

        while (remaining >= nextCost * 0.5f)
        {
            if (fftCount < self->miInputChannels)
            {
                ++fftCount;
                remaining -= 1.0f;
                ++self->mpDist[frame].miFftCount;
                if (fftCount >= self->miInputChannels)
                    nextCost = blockCost;
            }
            else if (macCount < blocks)
            {
                ++macCount;
                remaining -= blockCost;
                ++self->mpDist[frame].miMacCount;
                if (macCount >= blocks)
                    nextCost = 1.0f;
            }
            else if (ifftCount < self->miOutputChannels)
            {
                ++ifftCount;
                remaining -= 1.0f;
                ++self->mpDist[frame].miIfftCount;
            }
            else
            {
                remaining = 0.0f;
            }
        }

        totalCost -= frameCost - remaining;

        // The last frame takes the inverse transforms still unassigned.
        if (frame == self->miNumPasses - 1)
        {
            if (ifftCount < self->miOutputChannels)
                self->mpDist[self->miNumPasses - 1].miIfftCount += self->miOutputChannels - ifftCount;
        }
    }
}

// -------------------------------------------------------------------------------------
// FastFirEngine::MultiplyAccumulateComplex -- acc[k] += (imp[k] * scale) * freq[k] over
// complex bins, 16 bins per step, miField44 / 32 steps (signed division).
//
// Each step widens four filter vectors to eight, scales them by 1 / pFilter[0], splits the real and imaginary
// lanes, multiplies and accumulates eight output vectors (ARTIST 0x82B68690..0x82B68880; the prefetches run
// 256 bytes ahead of the next step). The X360 audio PDB declares the three parameters __restrict.
// -------------------------------------------------------------------------------------
void FastFirEngine::MultiplyAccumulateComplex(FastFirEngine *self, f32 *__restrict pInput, s16 *__restrict pFilter,
                                              f32 *__restrict pOutput)
{
    static const int BYTESPERVEC4 = 16;
    static const int INOUT_VEC4sPERLOOP = 8;
    static const int FILT_VEC4sPERLOOP = 4;
    // vPerm0 / vPerm1 take the real and the imaginary lanes of two vectors, vPerm2 / vPerm3 put them back.
    static const __vector4 vPerm0 = XMVectorSetInt(0x00010203, 0x08090A0B, 0x10111213, 0x18191A1B);
    static const __vector4 vPerm1 = XMVectorSetInt(0x04050607, 0x0C0D0E0F, 0x14151617, 0x1C1D1E1F);
    static const __vector4 vPerm2 = XMVectorSetInt(0x00010203, 0x10111213, 0x04050607, 0x14151617);
    static const __vector4 vPerm3 = XMVectorSetInt(0x08090A0B, 0x18191A1B, 0x0C0D0E0F, 0x1C1D1E1F);

    // The bins start 16 bytes into the partition; its first value is the scale's divisor.
    s16 *__restrict pFilterData = pFilter + 8;
    __dcbt(0, pFilter);
    for (int i = 0; i < 256; i += 128)
    {
        __dcbt(i, pFilterData);
        __dcbt(i, pInput);
        __dcbt(i, pOutput);
    }

    const f32 scale = 1.0f / static_cast<f32>(pFilter[0]);
    const __vector4 vScale = {scale, scale, scale, scale};
    const int loops = self->miField44 / 32;
    const __vector4 *__restrict pInputVec = reinterpret_cast<const __vector4 *>(pInput);
    const __vector4 *__restrict pFilterVec = reinterpret_cast<const __vector4 *>(pFilterData);
    __vector4 *__restrict pOutputVec = reinterpret_cast<__vector4 *>(pOutput);
    for (int loop = 0; loop < loops; ++loop)
    {
        const __vector4 packed0 = pFilterVec[loop * FILT_VEC4sPERLOOP + 0];
        const __vector4 packed1 = pFilterVec[loop * FILT_VEC4sPERLOOP + 1];
        const __vector4 packed2 = pFilterVec[loop * FILT_VEC4sPERLOOP + 2];
        const __vector4 packed3 = pFilterVec[loop * FILT_VEC4sPERLOOP + 3];
        __dcbt(loop * FILT_VEC4sPERLOOP * BYTESPERVEC4 + 320, pFilterData);
        const __vector4 filter0 = __vmulfp(__vcfsx(__vupkhsh(packed0), 0), vScale);
        const __vector4 filter1 = __vmulfp(__vcfsx(__vupklsh(packed0), 0), vScale);
        const __vector4 filter2 = __vmulfp(__vcfsx(__vupkhsh(packed1), 0), vScale);
        const __vector4 filter3 = __vmulfp(__vcfsx(__vupklsh(packed1), 0), vScale);
        const __vector4 filter4 = __vmulfp(__vcfsx(__vupkhsh(packed2), 0), vScale);
        const __vector4 filter5 = __vmulfp(__vcfsx(__vupklsh(packed2), 0), vScale);
        const __vector4 filter6 = __vmulfp(__vcfsx(__vupkhsh(packed3), 0), vScale);
        const __vector4 filter7 = __vmulfp(__vcfsx(__vupklsh(packed3), 0), vScale);

        const __vector4 filterReal0 = __vperm(filter0, filter1, vPerm0);
        const __vector4 filterImag0 = __vperm(filter0, filter1, vPerm1);
        const __vector4 filterReal1 = __vperm(filter2, filter3, vPerm0);
        const __vector4 filterImag1 = __vperm(filter2, filter3, vPerm1);
        const __vector4 filterReal2 = __vperm(filter4, filter5, vPerm0);
        const __vector4 filterImag2 = __vperm(filter4, filter5, vPerm1);
        const __vector4 filterReal3 = __vperm(filter6, filter7, vPerm0);
        const __vector4 filterImag3 = __vperm(filter6, filter7, vPerm1);

        const __vector4 input0 = pInputVec[loop * INOUT_VEC4sPERLOOP + 0];
        const __vector4 input1 = pInputVec[loop * INOUT_VEC4sPERLOOP + 1];
        const __vector4 input2 = pInputVec[loop * INOUT_VEC4sPERLOOP + 2];
        const __vector4 input3 = pInputVec[loop * INOUT_VEC4sPERLOOP + 3];
        const __vector4 input4 = pInputVec[loop * INOUT_VEC4sPERLOOP + 4];
        const __vector4 input5 = pInputVec[loop * INOUT_VEC4sPERLOOP + 5];
        const __vector4 input6 = pInputVec[loop * INOUT_VEC4sPERLOOP + 6];
        const __vector4 input7 = pInputVec[loop * INOUT_VEC4sPERLOOP + 7];
        __dcbt(loop * INOUT_VEC4sPERLOOP * BYTESPERVEC4 + 384, pInput);

        const __vector4 inputReal0 = __vperm(input0, input1, vPerm0);
        const __vector4 inputReal1 = __vperm(input2, input3, vPerm0);
        const __vector4 inputReal2 = __vperm(input4, input5, vPerm0);
        const __vector4 inputReal3 = __vperm(input6, input7, vPerm0);
        const __vector4 inputImag0 = __vperm(input0, input1, vPerm1);
        const __vector4 inputImag1 = __vperm(input2, input3, vPerm1);
        const __vector4 inputImag2 = __vperm(input4, input5, vPerm1);
        const __vector4 inputImag3 = __vperm(input6, input7, vPerm1);

        const __vector4 real0 = __vsubfp(__vmulfp(filterReal0, inputReal0), __vmulfp(filterImag0, inputImag0));
        const __vector4 imag0 = __vmaddfp(filterReal0, inputImag0, __vmulfp(filterImag0, inputReal0));
        const __vector4 real1 = __vsubfp(__vmulfp(filterReal1, inputReal1), __vmulfp(filterImag1, inputImag1));
        const __vector4 imag1 = __vmaddfp(filterReal1, inputImag1, __vmulfp(filterImag1, inputReal1));
        const __vector4 real2 = __vsubfp(__vmulfp(filterReal2, inputReal2), __vmulfp(filterImag2, inputImag2));
        const __vector4 imag2 = __vmaddfp(filterReal2, inputImag2, __vmulfp(filterImag2, inputReal2));
        const __vector4 real3 = __vsubfp(__vmulfp(filterReal3, inputReal3), __vmulfp(filterImag3, inputImag3));
        const __vector4 imag3 = __vmaddfp(filterReal3, inputImag3, __vmulfp(filterImag3, inputReal3));

        const __vector4 accumulated0 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 0];
        const __vector4 accumulated1 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 1];
        const __vector4 accumulated2 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 2];
        const __vector4 accumulated3 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 3];
        const __vector4 accumulated4 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 4];
        const __vector4 accumulated5 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 5];
        const __vector4 accumulated6 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 6];
        const __vector4 accumulated7 = pOutputVec[loop * INOUT_VEC4sPERLOOP + 7];
        const __vector4 output0 = __vaddfp(__vperm(real0, imag0, vPerm2), accumulated0);
        const __vector4 output1 = __vaddfp(__vperm(real0, imag0, vPerm3), accumulated1);
        const __vector4 output2 = __vaddfp(__vperm(real1, imag1, vPerm2), accumulated2);
        const __vector4 output3 = __vaddfp(__vperm(real1, imag1, vPerm3), accumulated3);
        const __vector4 output4 = __vaddfp(__vperm(real2, imag2, vPerm2), accumulated4);
        const __vector4 output5 = __vaddfp(__vperm(real2, imag2, vPerm3), accumulated5);
        const __vector4 output6 = __vaddfp(__vperm(real3, imag3, vPerm2), accumulated6);
        const __vector4 output7 = __vaddfp(__vperm(real3, imag3, vPerm3), accumulated7);
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 0] = output0;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 1] = output1;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 2] = output2;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 3] = output3;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 4] = output4;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 5] = output5;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 6] = output6;
        pOutputVec[loop * INOUT_VEC4sPERLOOP + 7] = output7;
        __dcbt(loop * INOUT_VEC4sPERLOOP * BYTESPERVEC4 + 384, pOutput);

    }
}

// -------------------------------------------------------------------------------------
// FastFirEngine::EstimateLoad -- with N = blockSize:
//   fftUnit = (N * log(N)) / log(2)                      (N log2 N, the double CRT log)
//   cost    = outCh*N*50.09 + outCh*fftUnit*25.15
//           + ((impulseSamples/N)*macLen*outCh)*19.22 + inCh*fftUnit*25.15
//   return cost / (N / frameLen)                          (integer passes)
// The three weighted terms accumulate through fused multiply-adds in the order written
// in the body. The compiler's divide-by-zero / overflow traps on frameLen are expressed by
// the division.
// -------------------------------------------------------------------------------------
f32 FastFirEngine::EstimateLoad(s32 filterLength, s32 blockSize, s32 samplesRetained, s32 mixFrameSamples)
{
    // The X360 audio PDB's lines have the conversion of blockSize in this same statement.
    const f32 fftCost = static_cast<f32>(blockSize) * std::log(static_cast<f32>(blockSize))
                      / std::log(2.0f);

    const f32 fftLoad = static_cast<f32>(miInputChannels) * fftCost * K_FFT;
    const f32 macLoad = (static_cast<f32>(samplesRetained) / static_cast<f32>(blockSize)) * static_cast<f32>(filterLength)
                      * static_cast<f32>(miOutputChannels) * K_MAC;
    const f32 ifftLoad = static_cast<f32>(miOutputChannels) * fftCost * K_FFT;
    const f32 oaddLoad = static_cast<f32>(miOutputChannels) * static_cast<f32>(blockSize) * K_OADD;
    return (fftLoad + macLoad + ifftLoad + oaddLoad) / static_cast<f32>(blockSize / mixFrameSamples);
}

} // namespace core
} // namespace audio
} // namespace rw
