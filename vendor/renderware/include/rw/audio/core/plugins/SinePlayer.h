#pragma once

// =====================================================================================
// rw::audio::core::SinePlayer -- a sine-tone generator source plug-in. A PlugIn
// processing-graph node that synthesises a pure sine wave at a settable frequency into
// every channel of its output buffer, with a deferred play/stop command path through the
// owning System's command ring and a per-sample "start time" gate (samples before the
// scheduled start are written as silence).
//
// EARenderWare "rwaudio" middleware. The declaration follows the reference rwaudiocore 2.11.00
// plugins/sineplayer.h (member names, attribute enum, PlayParams / PlayCommand, the static entry
// points) with the X360 layout from BURNOUT_X360_ARTIST.XEX; the asm is authoritative for every member
// offset and every store. The X360 audio MAP lists ??_7SinePlayer@core@audio@rw@@6B@ in
// BB_runtime.rwaudiocore_plugins.cpp, so the class derives from PlugIn (the Send / Route / Rechannel /
// Pan2D1 shape). ARTIST addresses:
//   CreateInstance                @0x82BA3FB8  (Initialize<SinePlayer> and the constructor, inlined)
//   GetSize                       @0x82B98308  (li r3, 0x48)
//   PlayHandler                   @0x82B9B900  (deferred play cmd: latch start time)
//   StopHandler                   @0x82B9B920  (deferred stop cmd: clear playing)
//   PreProcess                    @0x82B9B938  (stow requested sample count)
//   Process                       @0x82B9B948  (generate the frame; ping-pong)
//   `vector deleting destructor'  @0x82BA1DA0  (the implicit ~SinePlayer)
//
// The live "frequency" graph attribute is the one slot of mAttribute (+0x30): Initialize points the base
// attribute pointer (+0x0C) at it, and the active channel count (the per-channel Process-loop
// bound) is the base's mOutputChannels (+0x21).
// =====================================================================================

#include "types.hpp" // f32, f64, s32, u32, u8
#include "rw/audio/core/PlugIn.h" // PlugIn, Command
#include "rw/audio/core/Mixer.h" // Mixer, BufferStatus

namespace rw
{
namespace audio
{
namespace core
{

class SinePlayer : public PlugIn
{
public:
    enum Attribute
    {
        ATTRIBUTE_SETFREQUENCY = 0,
        ATTRIBUTE_MAX = 1
    };

    enum EventId
    {
        EVENT_PLAY = 0,
        EVENT_STOP = 1
    };

    struct PlayParams
    {
        double startTime;
    };

    // X360 instance footprint: li r3,0x48 == 72. @0x82B98308.
    static unsigned int GetSize(PlugInConfig *);

    // @0x82BA3FB8. Returns true.
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);

    // Per-frame setup: stow the requested sample count. @0x82B9B938. Returns 0.
    static int PreProcess(PlugIn *pPlugInLs, Mixer *pMixer, bool discontinuity, int outputSamplesRequested);

    // Per-frame render: publish the frame descriptor, and while playing, generate the sine
    // (gating pre-start samples to silence) and ping-pong the context buffer slots.
    // @0x82B9B948. Unavailable when idle, available when it produced a frame.
    static BufferStatus Process(PlugIn *pPlugInLs, Mixer *pMixer, bool discontinuity);

private:
    struct PlayCommand : public Command, PlayParams
    {
    };

    // Deferred command handlers replayed off the System command ring. @0x82B9B900 /
    // @0x82B9B920. Each returns its command-record size, the ring cursor advance
    // System::ExecuteCommands applies.
    static int PlayHandler(Command *pCommand); // returns sizeof(PlayCommand)
    static int StopHandler(Command *pCom);     // returns sizeof(Command)

    // ---- layout (X360 sizeof 0x48 == 72) ----
    // PlugIn base +0x00 .. +0x23.
    double mStartTime;                     // +0x28 -- scheduled start time; samples earlier than it are silence
    Attribute_t mAttribute[ATTRIBUTE_MAX]; // +0x30 -- the live "frequency" attribute (f32 in the first word)
    float mAngle;                          // +0x38 -- phase accumulator (radians, wraps at 2pi)
    bool mPlaying;                         // +0x3C -- true while playing (PlayHandler sets, StopHandler clears)
    int mOutputSamplesRequested;           // +0x40 -- requested sample count (PreProcess sets it)
};

} // namespace core
} // namespace audio
} // namespace rw
