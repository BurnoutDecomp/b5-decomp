// RenderWare frame gain and de-clicking. The Legacy gain.h attests the native PlugIn owner.

#if defined(_XBOX) && defined(_MSC_VER)
// The XDK size setting reproduces Gain::Process's record-form discontinuity test.
#pragma optimize("s", on)
#endif

#include "rw/audio/core/Gain.h"
#include "rw/audio/core/PlugIn.h"      // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/MixKernels.h"

#include <cstddef>
#include <new>

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST folds the size callback with RawPuller2::GetSize at 0x82B97348.
u32 Gain::GetSize(PlugInConfig *)
{
    return sizeof(Gain);
}

ChannelMapPair Gain::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime Gain::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -100000.0, 100000.0, 0 }
};

// The runtime records begin at ARTIST 0x82F8CB4C.
PlugInDescRunTime Gain::sPlugInDescRunTime = {
    "Gain",
    reinterpret_cast<void *>(&Gain::GetSize),
    &Gain::CreateInstance,
    0,
    reinterpret_cast<void *>(&Gain::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    4, 0, ATTRIBUTE_MAX, 0, 0, 0, 0
};

// The full mixer frame is processed per Process call (li r7, 0x100 == MIXER_FRAME_SIZE),
// and the de-click ramp spans GAIN_DECLICK_FRAME_SIZE (64) samples, so the per-sample step
// scale is 1/64 == 0.015625 (flt_820ADC00).
enum { KI_MIXER_FRAME_SIZE = 256 };
static const f32 KF_GAIN_DECLICK_STEP = 0.015625f; // 1 / GAIN_DECLICK_FRAME_SIZE

PlugInDescRunTime *Gain::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

bool Gain::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(Gain) == 0x38, "ARTIST gain instance stride");
    CGS_STATIC_ASSERT(offsetof(Gain, mPreviousGain) == 0x30, "ARTIST previous gain field");
    Gain *self = static_cast<Gain *>(plugIn);
    new (self) Gain;
    self->mPreviousGain = 1.0f;
    self->mpAttribute = self->mAttribute;
    self->mAttribute[ATTRIBUTE_SETGAIN].f32 = 1.0f;
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B97600 -- apply the scalar gain to every channel of the input frame, ramping
// from mPreviousGain toward mAttribute[ATTRIBUTE_SETGAIN].f32 over the 64-sample de-click window, then ping-pong the
// context's src/dst channel-buffer slots and latch the current gain to the target.
//   src = ctx->mpSrcBuffer(+0x3000C);  dst = ctx->mpDstBuffer(+0x30010);
//   if (resetRamp) mPreviousGain = mAttribute[ATTRIBUTE_SETGAIN].f32;   // restart the ramp at the target
//   step = (mAttribute[ATTRIBUTE_SETGAIN].f32 - mPreviousGain) * (1/64);
//   for (c = 0; c < mOutputChannels; ++c)
//       CopyWithGainRamp(dst->mpSamples + dst->muStride*c,
//                        src->mpSamples + src->muStride*c, mPreviousGain, step, 256);
//   swap(ctx->mpSrcBuffer, ctx->mpDstBuffer);
//   mPreviousGain = mAttribute[ATTRIBUTE_SETGAIN].f32;
//   return 1;
// -------------------------------------------------------------------------------------
BufferStatus Gain::Process(PlugIn *pPlugIn, Mixer *ctx, bool discontinuity)
{
    Gain *self = static_cast<Gain *>(pPlugIn);
    SampleBuffer *srcBuffer = ctx->mpSrcBuffer; // *(a2+0x3000C) = v6
    SampleBuffer *dstBuffer = ctx->mpDstBuffer; // *(a2+0x30010) = v7

    if (discontinuity)
        self->mPreviousGain = self->mAttribute[ATTRIBUTE_SETGAIN].f32;

    const f32 step = (self->mAttribute[ATTRIBUTE_SETGAIN].f32 - self->mPreviousGain) * KF_GAIN_DECLICK_STEP;

    const u32 channelCount = self->mOutputChannels; // lbz +0x21
    for (u32 channel = 0; channel < channelCount; ++channel)
    {
        f32 *pDst = dstBuffer->mpSamples + dstBuffer->muStride * channel;
        f32 *pSrc = srcBuffer->mpSamples + srcBuffer->muStride * channel;
        CopyWithGainRamp(pDst, pSrc, self->mPreviousGain, step, KI_MIXER_FRAME_SIZE);
    }

    // Ping-pong the src/dst channel-buffer slots for the next stage.
    ctx->SwapBuffers();

    self->mPreviousGain = self->mAttribute[ATTRIBUTE_SETGAIN].f32;
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
