// RenderWare sample-rate conversion for the Xenon audio mixer.
// Legacy rwaudiocore 2.11.00 declares the Resample owner and its callback types.
// ARTIST supplies the history layout, fixed-point arithmetic and mixer dispatch.

#include "rw/audio/core/Resample.h"
#include "rw/audio/core/PlugIn.h"   // PlugInDescRunTime (the real descriptor record) + System
#include "rw/audio/core/Mixer.h"    // the process context + StackAllocator (the scratch carve)

#include "rw/audio/core/Voice.h"

#include <cstddef>
#include <cstring>
#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// The exact phase-scale literal at 0x821565B0 is 0x377FFC9C.
static const f32 KF_PHASE_SCALE = 1.5258e-05f;

// ARTIST 0x82F8F8BC: accept any input channel count and keep it on output.
ChannelMapPair Resample::sChannelMaps[] = {
    { CHANNELMAPVALUE_ANY, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

// ARTIST 0x82F8F8C0: the runtime descriptor for the pitch attribute.
ParameterDescRunTime Resample::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 32.0, 0 }
};

// The ARTIST runtime descriptor is at 0x82F8F8E0.
PlugInDescRunTime Resample::sPlugInDescRunTime = {
    "Resample",
    reinterpret_cast<void *>(&Resample::GetSize),         // @0x82B9F3D8
    &Resample::CreateInstance,  // @0x82BA37F0
    reinterpret_cast<void *>(&Resample::PreProcess),      // @0x82B9AC10
    reinterpret_cast<void *>(&Resample::Process),         // @0x82B9F3E8
    sChannelMaps, sParameterDescRunTime, 0, 0,
    0,
    GUID,
    2, 0, 1, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B9A850 -- return the address of the registered descriptor
// record (its label is the string "Resample").
// -------------------------------------------------------------------------------------
PlugInDescRunTime *Resample::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

u32 Resample::GetSize(PlugInConfig *pPlugInConfig)
{
    return MAX_RESAMPLE_HISTORY * sizeof(f32) * pPlugInConfig->outputChannels + sizeof(Resample);
}

bool Resample::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(Resample) == 0x50, "ARTIST resampler header size");
    CGS_STATIC_ASSERT(offsetof(Resample, mHistoryBufferOffset) == 0x44, "ARTIST history offset field");
    Resample *self = static_cast<Resample *>(plugIn);
    new (self) Resample;

    self->mpAttribute = self->mAttribute;
    const uintptr_t base = reinterpret_cast<uintptr_t>(self);
    const uintptr_t history = (base + sizeof(Resample) + 7u) & ~static_cast<uintptr_t>(7u);
    self->mHistoryBufferOffset = static_cast<u16>(history - base);
    XMemSet(self->GetHistoryBuffer(), 0, MAX_RESAMPLE_HISTORY * sizeof(f32) * self->mOutputChannels);

    self->mPreviousSampleRate = 48000.0f;
    self->mIncr16_16 = 0;
    self->mAcc16_16 = 0;
    self->mCurrentHistorySamples = 0;
    self->mAttribute[ATTRIBUTE_SETPITCH].f32 = 1.0f;
    self->mRequestedResampleRatio = -1.0f;
    self->mTargetHistorySamples = 2;
    return true;
}

// -------------------------------------------------------------------------------------
// SetResampleIncrement @0x82B9A860 -- convert the resample ratio to a 16.16 fixed-point
// increment (round-to-nearest), clamp it (and the stored ratio) to 4x, and cache the raw
// ratio for change detection.
// ARTIST branches at 0x82B9A884 to subtract rather than add the half-unit
// rounding adjustment when the scaled ratio is negative, and converts each arm's own sum:
// the frame address of the result is formed above the branch (0x82B9A880), which a single
// `scaled += ..` followed by one cast does not give (sdk r41, the same shape as the audio
// PDB's inline SNDI_ftoiround).
// -------------------------------------------------------------------------------------
void Resample::SetResampleIncrement(f32 ratio)
{
    f32 scaled = ratio * 65536.0f;                                   // flt_8217F368
    int increment;
    if (!(scaled < 0.0f))
        increment = static_cast<int>(scaled + 0.5f);
    else
        increment = static_cast<int>(scaled - 0.5f);

    // 0x40000 == RESAMPLE_UNITY * MAX_RESAMPLE_RATIO (4x in 16.16).
    const int maxIncrement = RESAMPLE_UNITY * MAX_RESAMPLE_RATIO;
    if (increment > maxIncrement)
    {
        increment = maxIncrement;
        mActualResampleRatio = static_cast<f32>(MAX_RESAMPLE_RATIO); // flt_82004EF4 @ +0x30
    }
    else
    {
        mActualResampleRatio = ratio;  // @ +0x30
    }
    // The REQUESTED (unclamped) ratio is what PreProcess change-detects against, so a
    // pitch pinned above 4x recomputes once and then compares equal.
    mRequestedResampleRatio = ratio;              // @ +0x34
    mIncr16_16 = static_cast<u32>(increment);     // @ +0x3C
}

// -------------------------------------------------------------------------------------
// PreProcess @0x82B9AC10 -- update the increment when (inputRate/outputRate)*pitch
// changes, compute the input needed for the requested output, and scale the mixer gain.
// -------------------------------------------------------------------------------------
int Resample::PreProcess(PlugIn *pPlugIn, Mixer *ctx, bool /*discontinuity*/,
                         int outputSamples)
{
    Resample *self = static_cast<Resample *>(pPlugIn);
    const f32 outputRate = ctx->mpFormat->mfSampleRate;             // *(ctx+0x30018)->+0x0C
    const f32 ratio = (self->mPreviousSampleRate / outputRate)
                    * self->mAttribute[ATTRIBUTE_SETPITCH].f32;
    if (self->mRequestedResampleRatio != ratio)
        self->SetResampleIncrement(ratio);

    // How many INPUT samples this stage must pull to yield `outputSamples`: the phase the
    // accumulator will reach, less what history already holds, plus the kernel's taps.
    const u32 phase = self->mIncr16_16 * static_cast<u32>(outputSamples) + self->mAcc16_16;
    int result = static_cast<int>(phase >> 16)
               - self->mCurrentHistorySamples + self->mTargetHistorySamples;
    if (result < 0)
        result = 0;

    self->mOutputSamplesRequested = static_cast<u16>(outputSamples);       // sth r6 @ +0x46
    ctx->mfResampleGain = self->mActualResampleRatio * ctx->mfResampleGain; // ctx+0x30028 *= +0x30
    return result;
}

// -------------------------------------------------------------------------------------
// GetOutputSamples @0x82B9A8D0 -- given `inputSamples` available, how many output samples
// this stage yields. Returns 0 if the input can't cover the kernel latency, 0x2000 while
// the increment is still unset, else floor(((usable<<16) - fraction - 1) / increment).
// -------------------------------------------------------------------------------------
u32 Resample::GetOutputSamples(u32 totalInputSamples)
{
    const s32 usable = static_cast<s32>(totalInputSamples - mTargetHistorySamples + 1u);
    if (usable <= 0)
        return 0;

    const u32 increment = mIncr16_16;
    if (increment == 0)
        return MAX_OUTPUTSIZE;   // 0x2000 -- the vendor MAX_OUTPUTSIZE

    const u32 fraction = mAcc16_16;
    // asm `twllei increment, 0` is the compiler's div-by-zero trap; already guarded above.
    return ((static_cast<u32>(usable) << 16) - fraction - 1u) / increment;
}

// -------------------------------------------------------------------------------------
// LinearInterpolate @0x82B9A918 -- the 2-tap interpolation kernel. RAW-DECODED from the
// decrypted XEX (file_off 0xB9D918); the IDA export has no dossier for this address, so all
// 190 instructions were disassembled and walked directly.
//
// The two sample pointers are __restrict in the X360 audio PDB, which also names incrementor7 and pUnalignedEnd: the
// inputs, phases and outputs of eight samples are worked out side by side, and a scalar loop makes the rest.
//
// Register contract at Process's call site (0x82B9F51C..0x82B9F54C), matching the vendor
// signature: r3=this, r4=frames, r5=pSrc, r6=pDst, r7=pAccWhole, r8=pAccFrac, r9=inc.
// -------------------------------------------------------------------------------------
void Resample::LinearInterpolate(u32 frames, f32 *__restrict pSrc, f32 *__restrict pDst,
                                 u32 *pAccWhole, u32 *pAccFrac, u32 inc)
{
    // The caller hands over whole input samples and a fraction in the top half of its word.
    u32 whole = *pAccWhole;
    u32 frac = *pAccFrac >> 16;

    const u32 incrementor1 = inc + inc;
    const u32 incrementor2 = incrementor1 + inc;
    const u32 incrementor3 = incrementor2 + inc;
    const u32 incrementor4 = incrementor3 + inc;
    const u32 incrementor5 = incrementor4 + inc;
    const u32 incrementor6 = incrementor5 + inc;
    const u32 incrementor7 = incrementor6 + inc;

    const f32 *const pEnd = pDst + (frames & 0xFFF8);
    const f32 *const pUnalignedEnd = pDst + frames;

    // Eight samples a pass (0x82B9A984..0x82B9AB94), then one by one.
    while (pDst < pEnd)
    {
        const u32 acc1 = frac + inc;
        const u32 acc2 = frac + incrementor1;
        const u32 acc3 = frac + incrementor2;
        const u32 acc4 = frac + incrementor3;
        const u32 acc5 = frac + incrementor4;
        const u32 acc6 = frac + incrementor5;
        const u32 acc7 = frac + incrementor6;

        const u32 whole0 = whole;
        const u32 whole1 = whole + (acc1 >> 16);
        const u32 whole2 = whole + (acc2 >> 16);
        const u32 whole3 = whole + (acc3 >> 16);
        const u32 whole4 = whole + (acc4 >> 16);
        const u32 whole5 = whole + (acc5 >> 16);
        const u32 whole6 = whole + (acc6 >> 16);
        const u32 whole7 = whole + (acc7 >> 16);

        const u32 frac0 = frac;
        const u32 frac1 = acc1 & 0xFFFF;
        const u32 frac2 = acc2 & 0xFFFF;
        const u32 frac3 = acc3 & 0xFFFF;
        const u32 frac4 = acc4 & 0xFFFF;
        const u32 frac5 = acc5 & 0xFFFF;
        const u32 frac6 = acc6 & 0xFFFF;
        const u32 frac7 = acc7 & 0xFFFF;

        const f32 current0 = pSrc[whole0];
        const f32 next0 = pSrc[whole0 + 1];
        const f32 current1 = pSrc[whole1];
        const f32 next1 = pSrc[whole1 + 1];
        const f32 current2 = pSrc[whole2];
        const f32 next2 = pSrc[whole2 + 1];
        const f32 current3 = pSrc[whole3];
        const f32 next3 = pSrc[whole3 + 1];
        const f32 current4 = pSrc[whole4];
        const f32 next4 = pSrc[whole4 + 1];
        const f32 current5 = pSrc[whole5];
        const f32 next5 = pSrc[whole5 + 1];
        const f32 current6 = pSrc[whole6];
        const f32 next6 = pSrc[whole6 + 1];
        const f32 current7 = pSrc[whole7];
        const f32 next7 = pSrc[whole7 + 1];

        const f32 phase0 = static_cast<f32>(frac0) * KF_PHASE_SCALE;
        const f32 phase1 = static_cast<f32>(frac1) * KF_PHASE_SCALE;
        const f32 phase2 = static_cast<f32>(frac2) * KF_PHASE_SCALE;
        const f32 phase3 = static_cast<f32>(frac3) * KF_PHASE_SCALE;
        const f32 phase4 = static_cast<f32>(frac4) * KF_PHASE_SCALE;
        const f32 phase5 = static_cast<f32>(frac5) * KF_PHASE_SCALE;
        const f32 phase6 = static_cast<f32>(frac6) * KF_PHASE_SCALE;
        const f32 phase7 = static_cast<f32>(frac7) * KF_PHASE_SCALE;

        pDst[0] = (next0 - current0) * phase0 + current0;
        pDst[1] = (next1 - current1) * phase1 + current1;
        pDst[2] = (next2 - current2) * phase2 + current2;
        pDst[3] = (next3 - current3) * phase3 + current3;
        pDst[4] = (next4 - current4) * phase4 + current4;
        pDst[5] = (next5 - current5) * phase5 + current5;
        pDst[6] = (next6 - current6) * phase6 + current6;
        pDst[7] = (next7 - current7) * phase7 + current7;

        frac += incrementor7;
        whole += frac >> 16;
        frac &= 0xFFFF;
        pDst += 8;
    }

    while (pDst < pUnalignedEnd)
    {
        const f32 current = pSrc[whole];
        const f32 next = pSrc[whole + 1];
        const f32 phase = static_cast<f32>(frac) * KF_PHASE_SCALE;
        *pDst++ = (next - current) * phase + current;
        frac += inc;
        whole += frac >> 16;
        frac &= 0xFFFF;
    }

    *pAccFrac = frac << 16;
    *pAccWhole = whole;
}

// -------------------------------------------------------------------------------------
// Process @0x82B9F3E8 -- resample the frame to the output rate. r5 (discontinuity) is never
// read; both paths return BUFFERSTATUS_AVAILABLE (1).
//
// The FORMAT HANDSHAKE comes first: if the rate the upstream source published differs from
// the cached one, this frame is spent adopting it (so the next PreProcess computes a fresh
// increment) and NOTHING else happens -- no carve, no interpolation, no count change, and
// critically NO buffer swap, so the frame passes through untouched.
//
// Otherwise it carves scratch from the System stack allocator, prefixes each channel's
// carried-over history in front of that channel's incoming samples, interpolates into the
// destination, copies the unconsumed tail back to history, publishes the produced count,
// swaps, republishes the output rate, and releases the scratch.
// -------------------------------------------------------------------------------------
BufferStatus Resample::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    Resample *self = static_cast<Resample *>(plugIn);
    f32 &sampleRate = mixer->mfSampleRate;
    if (sampleRate != self->mPreviousSampleRate)
    {
        self->mPreviousSampleRate = sampleRate;
        sampleRate = mixer->mpFormat->mfSampleRate;
        return BUFFERSTATUS_AVAILABLE;
    }

    u32 &frameSamples = mixer->mNumSamples;
    SampleBuffer *&sourceSlot = mixer->mpSrcBuffer;
    SampleBuffer *&destinationSlot = mixer->mpDstBuffer;
    StackAllocator *allocator = static_cast<StackAllocator *>(self->mpSystemUseGetSystemAccessor->mpObjectTable);
    u8 *savedTop = allocator->mpTop;
    const u32 inputs = frameSamples;
    const u32 totalInput = inputs + self->mCurrentHistorySamples;
    const u32 scratchSize = (sizeof(f32) * (inputs + MAX_RESAMPLE_HISTORY) + 127u) & ~127u;
    allocator->mpTop = savedTop - scratchSize;
    f32 *scratch = reinterpret_cast<f32 *>(allocator->mpTop);

    f32 *history = self->GetHistoryBuffer();
    SampleBuffer *source = sourceSlot;
    SampleBuffer *destination = destinationSlot;
    u32 outputs = self->GetOutputSamples(totalInput);
    if (outputs > self->mOutputSamplesRequested)
        outputs = self->mOutputSamplesRequested;

    u32 fraction = 0;
    u32 residual = 0;
    for (u32 channel = 0; channel < self->mOutputChannels; ++channel)
    {
        const u8 carried = self->mCurrentHistorySamples;
        if (carried)
            std::memcpy(scratch, history, sizeof(f32) * carried);

        f32 *input = source->LockChannel(channel);
        f32 *output = destination->LockChannel(channel);
        XMemCpy(scratch + carried, input, sizeof(f32) * inputs);

        u32 whole = 0;
        fraction = self->mAcc16_16 << 16;
        self->LinearInterpolate(outputs, scratch, output, &whole, &fraction, self->mIncr16_16);
        residual = totalInput - whole;
        if (residual)
            std::memcpy(history, scratch + whole, sizeof(f32) * residual);
        history += MAX_RESAMPLE_HISTORY;
    }

    self->mCurrentHistorySamples = static_cast<u8>(residual);
    self->mAcc16_16 = fraction >> 16;
    frameSamples = outputs;
    mixer->SwapBuffers();
    sampleRate = mixer->mpFormat->mfSampleRate;
    static_cast<StackAllocator *>(self->mpSystemUseGetSystemAccessor->mpObjectTable)->mpTop = savedTop;
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
