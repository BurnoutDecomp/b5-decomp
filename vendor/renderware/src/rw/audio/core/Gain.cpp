// =====================================================================================
// rw::audio::core::Gain bodies -- the per-voice volume audio plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store and branch. The X360 audio PDB attests the callback ABI.
//   CreateInstance         @0x82BA2BD0 -- store-for-store
//   GetPlugInDescRunTime   @0x82B97350 -- returns the registered "Gain" descriptor
//   Process                @0x82B97600 -- branch-for-branch de-clicked gain ramp
//   `vector deleting destructor' @0x82BA1710 -- reinstalls base vtable, conditional free
// See Gain.h for the byte-exact layout.
// =====================================================================================

#if defined(_XBOX) && defined(_MSC_VER)
// The XDK size setting reproduces Gain::Process's record-form discontinuity test.
#pragma optimize("s", on)
#endif

#include "rw/audio/core/Gain.h"
#include "rw/audio/core/PlugIn.h"      // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/RawPuller2.h"  // RawPuller2::GetSize (the ICF-shared GetSize body)
#include "rw/audio/core/MixKernels.h" // CopyWithGainRamp

namespace rw
{
namespace audio
{
namespace core
{

// off_8217F3D4 -- the Gain v-table installed at construction. off_820AA810 -- the base
// PlugIn v-table the deleting destructor reinstalls before any free. off_82F8CB70 -- the
// registered run-time descriptor record (its +0x00 label is the string "Gain"). These are
// opaque data symbols in the XEX (no exported contents); modelled as honest placeholder
// storage so the bodies below link without fabricating their contents.
static void *const KGN_GainVTable = 0;    // off_8217F3D4
static void *const KGN_BasePlugInVTable = 0; // off_820AA810
// ARTIST folds this size callback with RawPuller2::GetSize at 0x82B97348.
u32 Gain::GetSize(PlugInConfig *)
{
    return sizeof(Gain);
}

PlugInDescRunTime Gain::sPlugInDescRunTime = {
    "Gain",
    reinterpret_cast<void *>(&Gain::GetSize),                                       // @0x82B97348 (console ICF fold; host unfolded)
    &Gain::CreateInstance, // @0x82BA2BD0
    0,
    reinterpret_cast<void *>(&Gain::Process),        // @0x82B97600
    0, 0, 0, 0,
    0,
    0x47616930u,       // 'Gai0'
    4, 0, 1, 0, 0, 0,
    0
};

// The full mixer frame is processed per Process call (li r7, 0x100 == MIXER_FRAME_SIZE),
// and the de-click ramp spans GAIN_DECLICK_FRAME_SIZE (64) samples, so the per-sample step
// scale is 1/64 == 0.015625 (flt_820ADC00).
enum { KI_MIXER_FRAME_SIZE = 256 };
static const f32 KF_GAIN_DECLICK_STEP = 0.015625f; // 1 / GAIN_DECLICK_FRAME_SIZE

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97350 -- return the address of the registered descriptor
// record (its label is the string "Gain").
// -------------------------------------------------------------------------------------
char **Gain::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&sPlugInDescRunTime); // &off_82F8CB70 (the record address)
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2BD0 -- placement-init a Gain over `self`.
//   if (self) self->mBase.mpVTable = off_8217F3D4;
//   self->mPreviousGain(+0x30) = 1.0;
//   self->mBase.mpAttributes(+0x0C) = self->mAttribute(+0x28);
//   self->mAttribute[ATTRIBUTE_SETGAIN].f32(+0x28) = 1.0;
//   return 1;
// -------------------------------------------------------------------------------------
bool Gain::CreateInstance(PlugIn* instance, void* /*context*/)
{
    Gain* self = reinterpret_cast<Gain*>(instance);
    if (self)
        self->mBase.mpVTable = KGN_GainVTable; // off_8217F3D4

    self->mPreviousGain = 1.0f;                // flt_82001C98 @ +0x30
    // Point the base attribute-table slot at the live gain attribute (self+0x28) so the
    // base SetAttribute writes land on mAttribute[ATTRIBUTE_SETGAIN].f32.
    self->mBase.mpAttributes = self->mAttribute;  // @ +0x0C
    self->mAttribute[ATTRIBUTE_SETGAIN].f32 = 1.0f;                        // flt_82001C98 @ +0x28
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B97600 -- apply the scalar gain to every channel of the input frame, ramping
// from mPreviousGain toward mAttribute[ATTRIBUTE_SETGAIN].f32 over the 64-sample de-click window, then ping-pong the
// context's src/dst channel-buffer slots and latch the current gain to the target.
//   src = ctx->mpSrcBuffer(+0x3000C);  dst = ctx->mpDstBuffer(+0x30010);
//   if (resetRamp) mPreviousGain = mAttribute[ATTRIBUTE_SETGAIN].f32;   // restart the ramp at the target
//   step = (mAttribute[ATTRIBUTE_SETGAIN].f32 - mPreviousGain) * (1/64);
//   for (c = 0; c < mBase.mbChannelCount; ++c)
//       CopyWithGainRamp(dst->mpSamples + dst->muStride*c,
//                        src->mpSamples + src->muStride*c, mPreviousGain, step, 256);
//   swap(ctx->mpSrcBuffer, ctx->mpDstBuffer);
//   mPreviousGain = mAttribute[ATTRIBUTE_SETGAIN].f32;
//   return 1;
// -------------------------------------------------------------------------------------
BufferStatus Gain::Process(PlugIn *pPlugIn, Mixer *ctx, bool discontinuity)
{
    // The existing layout places the PlugIn view at offset zero.
    Gain *self = reinterpret_cast<Gain *>(pPlugIn);
    AudioChannelBuffer *srcBuffer = ctx->mpSrcBuffer; // *(a2+0x3000C) = v6
    AudioChannelBuffer *dstBuffer = ctx->mpDstBuffer; // *(a2+0x30010) = v7

    if (discontinuity)
        self->mPreviousGain = self->mAttribute[ATTRIBUTE_SETGAIN].f32;

    const f32 step = (self->mAttribute[ATTRIBUTE_SETGAIN].f32 - self->mPreviousGain) * KF_GAIN_DECLICK_STEP;

    const u32 channelCount = self->mBase.mbChannelCount; // lbz +0x21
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

// -------------------------------------------------------------------------------------
// `vector deleting destructor' @0x82BA1710
//   self->mBase.mpVTable = off_820AA810; // reinstall the base PlugIn vtable
//   if (flags & 1) operator delete(self);
//   return self;
// -------------------------------------------------------------------------------------
void *Gain::VectorDeletingDestructor(Gain *self, char flags)
{
    self->mBase.mpVTable = KGN_BasePlugInVTable; // off_820AA810
    if ((flags & 1) != 0)
        ::operator delete(self);
    return self;
}

} // namespace core
} // namespace audio
} // namespace rw
