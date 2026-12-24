// =====================================================================================
// rw::audio::core::Route -- member bodies reconstructed from BURNOUT_X360_ARTIST.XEX
// (PowerPC). The asm is authoritative for every store; see Route.h for the
// reconstructed layout. No reference source and no DecFIGS DWARF exist for this type.
//
// Route is a PlugIn-family node that attaches a source into a SubMix through an embedded
// SubMixConnector subobject (this+0x24), with a deferred connect/release path through the
// owning System's command ring (base @ +0x20, byte cursor @ +0x10B8). Each store WIDTH
// below (stw / stfs / stb) is reproduced from the asm.
// =====================================================================================

#include "rw/audio/core/Route.h"
#include <new>
#include "rw/audio/core/MixKernels.h" // MixWithGain
#include "rw/audio/core/SubMix.h" // SubMix (the real class; moved out of SubMixConnector.h)

namespace rw
{
namespace audio
{
namespace core
{
// off_8217F524 -- the Route (derived) vtable. Modelled as a single file-static sentinel
// slot; CreateInstance stores its address and this TU never dispatches through it.

// off_820AA810 -- the PlugIn base vtable the scalar-deleting destructor reverts to during
// teardown. Modelled as a separate file-static sentinel slot.
// off_820AA810 is the SHARED gpBasePlugInVTableSentinel (PlugIn.h; wave 5 --
// the file-local slot this TU used to hold gave the same console object a
// second host address vs Send.cpp).

// off_82F8FBC8 -- the complete mutable Route descriptor. RegisterPlugInRunTime threads
// the record through mpNext and writes mbSeq, so this must be real writable descriptor
// storage rather than the former single read-only name pointer.
static PlugInDescRunTime g_RouteDesc = {
    "Route",
    reinterpret_cast<void *>(&Route::GetSize),             // @0x82B982F8
    &Route::CreateInstance,   // @0x82BA3D40
    0,
    reinterpret_cast<void *>(&Route::Process),             // @0x82B9B268
    0, 0, 0, 0,
    0,
    0x526F7530u,       // 'Rou0'
    4, 0, 0, 1, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA3D40
//   if (a1) { *a1 = off_8217F524 ; *(a1+0x2C)=0 ; *(a1+0x30)=0 ; *(a1+0x34)=0 (stb) }
//   zero 6 dwords at a1+0x38 (the foldback gain array)  -- always, even when a1 == 0
//   return 1
// The +0x2C/+0x30/+0x34 stores clear the embedded connector's mField08 / mpSubMix /
// mbField10; the +0x38 loop clears maChannelGain[0..5].
// -------------------------------------------------------------------------------------
bool Route::CreateInstance(PlugIn* instance, void* /*context*/)
{
    // Placement construction: the vtable and the connector's constructor run under the
    // placement-new null check (ARTIST 0x82BA3D44..0x82BA3D60); the de-click clear runs
    // through `instance` unconditionally.
    ::new (instance) Route;
    Route* self = static_cast<Route*>(instance);

    for (int li = 0; li < 6; ++li)
        self->mDeClickValue[li] = 0.0f;
    return true;
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B982F8 -- li r3, 0x54 ; blr
// -------------------------------------------------------------------------------------
int Route::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit, phase-D follow-up): the console
    // immediate under-allocates the widened host object -- GetSize is the stage
    // factory's allocation stride, so return host sizeof (the RawPuller2/Send/
    // SinePlayer precedent).
    return static_cast<int>(sizeof(Route));   // X360: li r3, 0x54 (84)
}

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B9B258 -- lis/addi off_82F8FBC8 ; blr  (returns &descriptor)
// -------------------------------------------------------------------------------------
PlugInDescRunTime *Route::GetPlugInDescRunTime()
{
    return &g_RouteDesc;
}

// -------------------------------------------------------------------------------------
// Process @0x82B9B268 -- route selected source channels into the attached SubMix.
//   if (!connector.mNumSubMixChannels) return 1
//   dst = connector.mpSubMixBuffer + targetStart * 256
//   for (i = 0; i < mNumChannels; ++i) {
//       src = ctx->mpSrcBuffer->mpSamples
//           + (sourceStart + i) * ctx->mpSrcBuffer->muStride
//       MixWithGain(dst, src, 1.0f, 256)
//       mDeClickValue[targetStart + i] = src[255]
//       dst += 256
//   }
// -------------------------------------------------------------------------------------
int Route::Process(Route *self, AudioProcessContext *ctx, char /*resetRamp*/)
{
    if (!self->mSubMixConnector.mNumSubMixChannels)
        return 1;

    f32 *lpDestination = self->mSubMixConnector.mpSubMixBuffer
        + static_cast<u32>(self->mTargetStartChannel) * Mixer::KU_FRAME_SIZE;
    AudioChannelBuffer *lpSourceBuffer = ctx->mpSrcBuffer;

    for (u32 luChannel = 0; luChannel < self->mNumChannels; ++luChannel)
    {
        const u32 luSourceChannel = static_cast<u32>(self->mSourceStartChannel) + luChannel;
        const f32 *lpSource = lpSourceBuffer->mpSamples
            + static_cast<u32>(lpSourceBuffer->muStride) * luSourceChannel;

        MixWithGain(lpDestination, lpSource, 1.0f, Mixer::KU_FRAME_SIZE);
        self->mDeClickValue[static_cast<u32>(self->mTargetStartChannel) + luChannel]
            = lpSource[Mixer::KU_FRAME_SIZE - 1];
        lpDestination += Mixer::KU_FRAME_SIZE;
    }
    return 1;
}

// Route::EventEvent @0x82BA3DC8. The parameter block is copied whole into the command.
void Route::EventEvent(int, void *pParameterBuffer)
{
    System *pSystem = mpSystemUseGetSystemAccessor;
    RouteConnectCommand *pCommand =
        static_cast<RouteConnectCommand *>(pSystem->GetCommandSlot(sizeof(RouteConnectCommand)));
    pCommand->handler = &Route::ConnectByPointerHandler;
    pCommand->pObject = this;
    static_cast<RouteConnectEvent &>(*pCommand) = *static_cast<const RouteConnectEvent *>(pParameterBuffer);
}

} // namespace core
} // namespace audio
} // namespace rw
