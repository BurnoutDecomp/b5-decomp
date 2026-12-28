#pragma once

// =====================================================================================
// rw::audio::core::Snd9Service -- runs the Snd9 mixer as a plug-in: a timer pumps the 100 Hz
// server and mixes ahead into six channel buffers, Process hands them to the voice mixer.
//
// Class, members and signatures come from the X360 audio PDB (Snd9Service, 0x6C bytes,
// snd9.h / snd9.cpp); ARTIST decides the bodies.
// =====================================================================================

#include "types.hpp"
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/TimerHandle.h"
#include "rw/audio/core/Voice.h" // PlugInConfig

namespace rw
{
namespace audio
{
namespace core
{

class Snd9Service : public PlugIn
{
public:
    // Declared inline in the X360 audio PDB (line 26 of its header); the destructor is the compiler's.
    Snd9Service() {}

    static const u32 GUID = 0x53395330u;                                   // 'S9S0'
    static PlugInDescRunTime *GetPlugInDescRunTime();                      // @0x82B9BB28

private:
    friend class PlugIn;

    static const u8 OUTPUT_CHANNELS = 6;
    static const u16 MIXBUFSIZE = 256;

    static u32 GetSize(PlugInConfig *) { return sizeof(Snd9Service); }     // @0x82B9BB20
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams); // @0x82BA0130
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity); // @0x82B9BD80
    virtual void ReleaseEvent();                                           // @0x82B9BB38
    static void RwacTimerClient(void *pContext, f32 timeToNextCall);       // @0x82B9BC38
    void UpdateSnd9SampleRate(f32 sampleRate);                             // @0x82B9BB98

    static PlugInDescRunTime sPlugInDescRunTime; // 0x82F90158
    static ChannelMapPair sChannelMaps[];        // 0x82F90154

    TimerHandle mTimerHandle;         // +0x24
    f32 *mpMixBufStart;               // +0x3C
    f32 *mpMixBuf[OUTPUT_CHANNELS];   // +0x40
    f32 mSampleRate;                  // +0x58
    int mTimerTick;                   // +0x5C 100 Hz ticks
    int mTimerSamplesMixed;           // +0x60
    int mSamplesToTimer;              // +0x64
    u8 mTimerAdded;                   // +0x68
};

CGS_STATIC_ASSERT(sizeof(Snd9Service) == 0x6C, "ARTIST Snd9Service size (GetSize 0x82B9BB20)");

} // namespace core
} // namespace audio
} // namespace rw
