#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

class Pause : public PlugIn
{
public:
    static const u32 GUID = 0x50617530u;
    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *plugIn, Mixer *mixer, bool discontinuity);
    static int PreProcess(PlugIn *plugIn, Mixer *mixer, bool discontinuity, int outputSamplesRequested);

    enum PauseControl
    {
        PAUSECONTROL_UNPAUSED,
        PAUSECONTROL_PAUSED,
        PAUSECONTROL_MAX
    };
    enum Attribute
    {
        ATTRIBUTE_SETPAUSECONTROL,
        ATTRIBUTE_MAX
    };

private:
    enum PauseState
    {
        STATE_PAUSED,
        STATE_PAUSING,
        STATE_UNPAUSED,
        STATE_UNPAUSING
    };
    static const u8 PAUSE_RAMP_SAMPLES = 64;

    static u32 GetSize(PlugInConfig *config);
    static bool CreateInstance(PlugIn *plugIn, void *constructorParams);

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    Attribute_t mAttribute[ATTRIBUTE_MAX];
    f32 mGain;
    u16 mOutputSamplesRequested;
    u8 mSamplesRemainingUntilStateChange;
    u8 mPauseState;
    u8 mDiscontinuity;
};

} // namespace core
} // namespace audio
} // namespace rw
