#pragma once

// =====================================================================================
// rw::audio::core::VuMeter -- the level meter plug-in: RMS, peak and largest peak per channel,
// published as 18 attributes.
//
// Class, members, attributes and signatures come from the X360 audio PDB (VuMeter, 0x150
// bytes) and DecFIGS DWARF (vumeter.h:64 MAX_CHANNELS); ARTIST decides the bodies.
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

class VuMeter : public PlugIn
{
public:
    // Declared inline in the X360 audio PDB (line 57 of its header); the destructor is the compiler's.
    VuMeter() {}

    enum EventId
    {
        EVENT_RESET
    };

    enum Attribute
    {
        ATTRIBUTE_GETRMS_FRONTLEFT,
        ATTRIBUTE_GETRMS_CENTER,
        ATTRIBUTE_GETRMS_FRONTRIGHT,
        ATTRIBUTE_GETRMS_REARLEFT,
        ATTRIBUTE_GETRMS_REARRIGHT,
        ATTRIBUTE_GETRMS_LFE,
        ATTRIBUTE_GETPEAK_FRONTLEFT,
        ATTRIBUTE_GETPEAK_CENTER,
        ATTRIBUTE_GETPEAK_FRONTRIGHT,
        ATTRIBUTE_GETPEAK_REARLEFT,
        ATTRIBUTE_GETPEAK_REARRIGHT,
        ATTRIBUTE_GETPEAK_LFE,
        ATTRIBUTE_GETLARGESTPEAK_FRONTLEFT,
        ATTRIBUTE_GETLARGESTPEAK_CENTER,
        ATTRIBUTE_GETLARGESTPEAK_FRONTRIGHT,
        ATTRIBUTE_GETLARGESTPEAK_REARLEFT,
        ATTRIBUTE_GETLARGESTPEAK_REARRIGHT,
        ATTRIBUTE_GETLARGESTPEAK_LFE,
        ATTRIBUTE_MAX
    };

private:
    friend class PlugIn;

    static const u8 MAX_CHANNELS = 6;

    static u32 GetSize(PlugInConfig *pPlugInConfig);                       // @0x82B98360
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams); // @0x82BA0EA8
    virtual void ReleaseEvent();                                           // @0x82B9D0A8
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity); // @0x82BA11F0
    virtual void EventEvent(int event, void *pParameterBuffer);            // @0x82BA0F80
    static void RwacTimerClient(void *pContext, f32 timeToNextCall);       // @0x82B9D0C8
    static int ResetHandler(Command *pCommand);                            // @0x82B9D130
    void ResetFunc();                                                      // @0x82B9D038
    void ResetNonMaxAttributes();
    void UpdateAttributes();                                               // @0x82B9D158
    void UpdateRunningPeakandRMS(SampleBuffer *pSrcSampleBuffer, int inputNumSamples); // @0x82BA0FB0

    TimerHandle mTimerHandle;               // +0x024
    Attribute_t mAttribute[ATTRIBUTE_MAX];  // +0x040
    f32 mRMSCollected[MAX_CHANNELS];        // +0x0D0 sum of squares over the block
    f32 mRMSLevel[MAX_CHANNELS];            // +0x0E8
    f32 mPeakCollected[MAX_CHANNELS];       // +0x100
    f32 mPeakLevel[MAX_CHANNELS];           // +0x118
    f32 mMaxPeakLevel[MAX_CHANNELS];        // +0x130
    u16 mBlockSamples;                      // +0x148
    u16 mCurBlockSamples;                   // +0x14A
    u8 mUpdateAvailable;                    // +0x14C
    u8 mTimerAdded;                         // +0x14D

    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT(offsetof(VuMeter, mAttribute) == 0x40, "ARTIST attribute table");
        CGS_STATIC_ASSERT(offsetof(VuMeter, mBlockSamples) == 0x148, "ARTIST block length");
        CGS_STATIC_ASSERT(sizeof(VuMeter) == 0x150, "ARTIST meter size (GetSize 0x82B98360)");
    }
};

} // namespace core
} // namespace audio
} // namespace rw
