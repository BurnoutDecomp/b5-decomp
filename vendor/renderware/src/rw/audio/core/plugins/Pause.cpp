#include "rw/audio/core/plugins/Pause.h"

#include <cstddef>
#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82F8F4EC, 0x82F8F4F0, and 0x82F8F510 describe one input control.
ChannelMapPair Pause::sChannelMaps[] = {
    { CHANNELMAPVALUE_ANY, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime Pause::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_ENUM, 0.0, 1.0, 0 }
};

PlugInDescRunTime Pause::sPlugInDescRunTime = {
    "Pause",
    reinterpret_cast<void *>(&Pause::GetSize),
    &Pause::CreateInstance,
    reinterpret_cast<void *>(&Pause::PreProcess),
    reinterpret_cast<void *>(&Pause::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    3, 0, ATTRIBUTE_MAX, 0, 0, 0, 0
};

PlugInDescRunTime *Pause::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

u32 Pause::GetSize(PlugInConfig *)
{
    return sizeof(Pause);
}

bool Pause::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(Pause) == 0x40, "ARTIST pause stage size");
    CGS_STATIC_ASSERT(offsetof(Pause, mOutputSamplesRequested) == 0x34, "ARTIST output count");
    CGS_STATIC_ASSERT(offsetof(Pause, mPauseState) == 0x37, "ARTIST pause state");
    Pause *self = static_cast<Pause *>(plugIn);
    new (self) Pause;
    self->mAttribute[ATTRIBUTE_SETPAUSECONTROL].f32 = 0.0f;
    self->mpAttribute = self->mAttribute;
    self->mPauseState = STATE_UNPAUSED;
    self->mGain = 1.0f;
    self->mDiscontinuity = 0;
    return true;
}

int Pause::PreProcess(PlugIn *plugIn, Mixer *, bool discontinuity, int outputSamplesRequested)
{
    Pause *self = static_cast<Pause *>(plugIn);
    self->mOutputSamplesRequested = static_cast<u16>(outputSamplesRequested);
    if (discontinuity || self->mDiscontinuity)
    {
        self->mDiscontinuity = 1;
        if (self->mAttribute[ATTRIBUTE_SETPAUSECONTROL].f32 == static_cast<f32>(PAUSECONTROL_PAUSED))
        {
            self->mPauseState = STATE_PAUSED;
            self->mSamplesRemainingUntilStateChange = 0;
        }
        else if (self->mAttribute[ATTRIBUTE_SETPAUSECONTROL].f32 == static_cast<f32>(PAUSECONTROL_UNPAUSED))
        {
            self->mPauseState = STATE_UNPAUSED;
            self->mSamplesRemainingUntilStateChange = 0;
        }
    }

    if (self->mAttribute[ATTRIBUTE_SETPAUSECONTROL].f32 == static_cast<f32>(PAUSECONTROL_UNPAUSED))
    {
        if (self->mPauseState == STATE_PAUSED || self->mPauseState == STATE_PAUSING)
            self->mSamplesRemainingUntilStateChange = PAUSE_RAMP_SAMPLES;
        return outputSamplesRequested;
    }
    else
    {
        int samples;
        switch (self->mPauseState)
        {
            case STATE_PAUSED:
                return 0;
            case STATE_UNPAUSED:
            case STATE_UNPAUSING:
                self->mSamplesRemainingUntilStateChange = PAUSE_RAMP_SAMPLES;
                // fall through
            case STATE_PAUSING:
                samples = self->mSamplesRemainingUntilStateChange;
                if (samples > outputSamplesRequested)
                    samples = outputSamplesRequested;
                self->mOutputSamplesRequested = static_cast<u16>(samples);
                return samples;
        }
    }
    return 0;
}

// The runtime descriptor binds this callback at ARTIST 0x82B9A218.
BufferStatus Pause::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    Pause *self = static_cast<Pause *>(plugIn);
    const f32 control = self->mAttribute[ATTRIBUTE_SETPAUSECONTROL].f32;
    SampleBuffer *destination = mixer->mpDstBuffer;
    SampleBuffer *source = mixer->mpSrcBuffer;
    if (control == static_cast<f32>(PAUSECONTROL_PAUSED) && self->mPauseState == STATE_PAUSED)
    {
        mixer->mNumSamples = self->mOutputSamplesRequested;
        for (u32 channel = 0; channel < self->GetOutputChannels(); ++channel)
            XMemSet(source->LockChannel(channel), 0, sizeof(f32) * self->mOutputSamplesRequested);
        return BUFFERSTATUS_AVAILABLE;
    }

    self->mDiscontinuity = 0;
    if (control == static_cast<f32>(PAUSECONTROL_UNPAUSED) && self->mPauseState == STATE_UNPAUSED)
        return BUFFERSTATUS_AVAILABLE;

    u32 numSamples = mixer->mNumSamples;
    u32 rampSamples = self->mSamplesRemainingUntilStateChange;
    f32 slope;
    if (control == static_cast<f32>(PAUSECONTROL_UNPAUSED))
    {
        self->mPauseState = STATE_UNPAUSED;
        if (rampSamples > numSamples)
        {
            rampSamples = numSamples;
            self->mPauseState = STATE_UNPAUSING;
        }
        slope = (1.0f - self->mGain) / static_cast<f32>(self->mSamplesRemainingUntilStateChange);
    }
    else
    {
        self->mPauseState = STATE_PAUSED;
        if (rampSamples > numSamples)
        {
            rampSamples = numSamples;
            self->mPauseState = STATE_PAUSING;
        }
        slope = (self->mGain * -1.0f) / static_cast<f32>(self->mSamplesRemainingUntilStateChange);
    }
    const u32 copySamples = numSamples - rampSamples;

    // The gain that remains when there are no output channels (ARTIST 0x82B9A37C).
    f32 gain = 2.0f;
    for (u32 channel = 0; channel < self->GetOutputChannels(); ++channel)
    {
        f32 *input = source->LockChannel(channel);
        f32 *output = destination->LockChannel(channel);
        gain = self->mGain;
        for (u32 i = 0; i < rampSamples; ++i)
        {
            *output++ = *input++ * gain;
            gain += slope;
        }
        for (u32 i = 0; i < copySamples; ++i)
            *output++ = *input++;
    }

    self->mSamplesRemainingUntilStateChange -= static_cast<u8>(rampSamples);
    if (self->mPauseState == STATE_UNPAUSED)
        self->mGain = 1.0f;
    else if (self->mPauseState == STATE_PAUSED)
        self->mGain = 0.0f;
    else
        self->mGain = gain;

    mixer->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
