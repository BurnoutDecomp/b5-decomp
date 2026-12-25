#pragma once

// =====================================================================================
// rw::audio::core::RawPuller2 -- a "raw pull" source plug-in: a processing-graph node
// that pulls PCM frames from a user-supplied callback into the audio output ring, with
// a deferred play/stop command path through the owning System's command ring.
//
// EARenderWare "rwaudio" middleware. Reconstructed from BURNOUT_X360_ARTIST.XEX
// (PowerPC) -- the X360 asm is authoritative for member layout. There is NO matching
// translation unit available for this type and no DecFIGS DWARF, so every
// offset below is grounded directly in the disassembly of the bodied members.
//
// LAYOUT AUTHORITY (sizeof = 56 == GetSize() @0x82B97348 returns 0x38):
//   +0x00  mpVTable     vtable pointer (off_8217F4E4)            -- CreateInstance
//   +0x04  mpSystem     owning System* (its +0x20 ring base / +0x10B8 ring cursor are
//                        used by EventEvent to queue Play/Stop commands)
//   +0x24  mpCallback   Planar pull callback, invoked by Process. Null while idle.
//   +0x28  mpContext    callback context/userdata pointer (PlayHandler installs it)
//   +0x2C  mfRate       float pull rate/pitch (PlayHandler stores it; PreProcess/Process
//                        push it into the output node)
//   +0x30  muFrameCount frames-per-pull count (PreProcess sets it from its a4; Process
//                        uses it as the per-channel frame stride)
//   +0x34  mbRestart    byte: 1 == the next Process must re-prime the output (set 1 at
//                        construct + on a Play whose params changed; Process clears it)
//   +0x35  mbNumChannels byte channel count (PlayHandler derives it from the play
//                        command's float arg; Process copies that many channels)
//
// X360 pointers are 32-bit; on the 64-bit host they widen so the absolute offsets above
// do NOT hold. Members are pinned BY NAME/ORDER and the per-member store WIDTHS (stw / stfs
// / stb) are reproduced. GROW additively.
// =====================================================================================

#include "types.hpp" // f32, u32, s32
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h" // rw::audio::core::System

namespace rw
{
namespace audio
{
namespace core
{

// The fill callback the puller drives each Process. Register setup at the X360 bctrl
// (@0x82B9A6B4): r3 = muFrameCount, r4 = scratch dst, r6 = mpContext, f1 = the peek float;
// returns true (low byte) when it produced the requested frames into the scratch buffer.
// PPC ABI: a float argument travels in an FPR and its GPR slot is SKIPPED. The bctrl
// setup @0x82B9A6A4..0x82B9A6B4 loads r3 (frames), r4 (dst) and r6 (context) but never
// r5 -- r5 still holds leftover data -- and passes the gain in f1. An argument in r6
// with r5 unset can only mean an intervening float, so the third parameter is the gain
// and the fourth is the context. The X360 audio PDB agrees:
// bool(*)(int, float*, float, void*). (An earlier note here read register NUMBERS as
// parameter POSITIONS and had the last two swapped.)
typedef bool (*RawPuller2FillFn)(int luFrameCount, float* lpDst, f32 lfArg, void* lpContext);


// Layout and prototypes from the audio PDB (size 0x38). ARTIST: CreateInstance 0x82BA3798, EventEvent 0x82B9F358,
// PlayHandler 0x82B9A540, StopHandler 0x82B9A5B0.
class RawPuller2 : public PlugIn
{
public:
    enum EventId
    {
        EVENT_PLAY,
        EVENT_STOP
    };

    struct PlayParams
    {
        f32              numChannels;
        f32              sampleRate;
        void            *pContext;
        RawPuller2FillFn pPullCallback;
    };

    static int GetSize();
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);
    static int PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamples);
    virtual void EventEvent(int event, void *pParameterBuffer);

private:
    struct PlayCommand : Command, PlayParams
    {
    };

    static int PlayHandler(Command *pCommand);
    static int StopHandler(Command *pCommand);

    RawPuller2FillFn mpPullCallback;    // +0x24
    void            *mpContext;         // +0x28
    f32              mPlaySampleRate;   // +0x2C
    int              mSamplesRequested; // +0x30
    u8               mFormatChanged;    // +0x34
    u8               mPlayNumChannels;  // +0x35
};

} // namespace core
} // namespace audio
} // namespace rw
