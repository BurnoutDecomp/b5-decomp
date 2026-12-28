#pragma once

// =====================================================================================
// rw::audio::core::Delay -- the "Delay" feedback delay-line audio plug-in.
//
// A PlugIn processing-graph node (sibling of Gain / Pan2D / the Iir2* filter shapes and the
// ReverbModel1 reverb) that runs a single feedback DelayLine coloured by a DelayFilter. Each
// frame Process installs the filter's apply/reset dispatch funcs, allocates a scratch local
// buffer from the System object table, and -- driven by a three-state crossfade machine
// (start / running / re-tune) -- primes or re-delays the line then filters one frame through
// it. A per-frame profiling TimerHandle (registered on the System's TimerManager, callback
// RwacTimerClient) re-sizes the ring whenever the delay-time attribute or the sample rate
// grows the required buffer. UpdateLatencyAndDecay reports the delay latency the mixer must
// pre-roll (Schroeder RT60 form d - d*5/log10(g)).
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is
// authoritative for every member offset and store; the X360 audio PDB gives the class shape:
//   GetSize                @0x82B96A38 -> 184 (0xB8)
//   Delay (ctor)           @0x82B9DD90
//   GetPpuTicksEvent       @0x82B9DDE0
//   `vector deleting destructor' @0x82B9DDE8
//   UpdateLatencyAndDecay  @0x82B9DE50
//   ReleaseEvent           @0x82B97278
//   RwacTimerClient        @0x82B972C8
//   Process                @0x82BA2A08
//   CreateInstance         @0x82BA2918
//
// Lowercase rw::audio:: namespaces match the third-party middleware API (per
// CXX_NAMING_CONVENTIONS: lowercase namespaces are acceptable to match a third-party API).
//
// It derives from PlugIn: the constructor installs the vtable 0x8217F58C, and the X360 audio PDB
// gives the class, its members and its virtual overrides.
//
// The embedded DelayFilter / DelayLine / TimerHandle widen on the x64 PC target (they carry
// pointer members), so the +0xNN annotations below are the X360 (32-bit) offsets and are
// documentary only -- only the member ORDER is load-bearing, and every access is by name.
// =====================================================================================

#include "types.hpp" // f32, s32, u8, u32

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/DelayFilter.h" // DelayFilter
#include "rw/audio/core/DelayLine.h"   // DelayLine
#include "rw/audio/core/TimerHandle.h" // TimerHandle

namespace rw
{
namespace audio
{
namespace core
{

struct PlugInConfig;

class Delay : public PlugIn
{
public:
    // Declared inline in the X360 audio PDB (line 42 of its header); the destructor is the compiler's.
    Delay() {}

    enum Attribute
    {
        ATTRIBUTE_SETDELAYTIME = 0,
        ATTRIBUTE_SETFEEDBACK = 1,
        ATTRIBUTE_MAX = 2
    };

    struct ConstructorParams
    {
        f32 maxDelaySeconds;
    };

    enum FilterState
    {
        FILTERSTATE_OFF = 0,
        FILTERSTATE_ON = 1,
        FILTERSTATE_PENDING = 2, // waits until the line holds enough valid samples
        MAX_STATES = 3
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static u32 GetSize(PlugInConfig *) { return sizeof(Delay); }  // @0x82B96A38 (184)
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams); // @0x82BA2918
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);  // @0x82BA2A08
    static void RwacTimerClient(void *context, f32 time);         // @0x82B972C8

    virtual void ReleaseEvent();                                  // @0x82B97278
    virtual unsigned int GetPpuTicksEvent() const { return mTimerHandle.mCpuTicks; } // @0x82B9DDE0

private:
    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    void UpdateLatencyAndDecay();                                 // @0x82B9DE50

    Attribute_t mAttribute[ATTRIBUTE_MAX]; // +0x28
    FilterState mFilterState;              // +0x38
    f32 mSampleRate;                       // +0x3C
    f32 mMaxDelaySeconds;                  // +0x40
    DelayFilter mDelayFilter;              // +0x44
    DelayLine mDelayLine;                  // +0x5C
    TimerHandle mTimerHandle;              // +0x98
    u8 mTimerAdded;                        // +0xB0
};

} // namespace core
} // namespace audio
} // namespace rw
