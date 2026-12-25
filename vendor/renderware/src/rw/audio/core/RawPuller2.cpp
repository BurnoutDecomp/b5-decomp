// =====================================================================================
// rw::audio::core::RawPuller2 -- the "raw pull" source plug-in (PCM-from-callback into
// the audio output ring) with a deferred Play/Stop command path.
//
// The vendor rawpuller2.h supplies the planar pull callback and command field types.
// ARTIST supplies the command widths, output-buffer swap and per-channel copy.
//
// The RawPuller2 instance fields are modelled by name in RawPuller2.h. The System command
// ring (base @ +0x20, byte cursor @ +0x10B8) is reached through the committed System home
// in PlugIn.h; the per-Process node the asm walks at byte offsets 0x3000C..0x3002C is the
// shared rw::audio::core::AudioProcessContext (homed in Iir2Filters.h), so it is addressed
// by NAMED MEMBER -- Send::Process reads mpSrcBuffer at the same +0x3000C, and Rechannel /
// SinePlayer / the Iir2 shapes read the same slots. Each store WIDTH below
// (stw / stfs / stb) is reproduced from the asm.
// =====================================================================================

#include "rw/audio/core/RawPuller2.h"
#include "rw/audio/core/Iir2Filters.h" // AudioProcessContext / AudioChannelBuffer homes

#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// @0x82BA3798
bool RawPuller2::CreateInstance(PlugIn *pPlugIn, void *)
{
    RawPuller2 *pThis = static_cast<RawPuller2 *>(pPlugIn);
    Initialize<RawPuller2>(pThis, 0);

    pThis->mpPullCallback = 0;
    pThis->mSamplesRequested = 0;
    pThis->mFormatChanged = 1;
    return true;
}

int RawPuller2::GetSize()
{
    return static_cast<int>(sizeof(RawPuller2));
}

// @0x82B9F358
void RawPuller2::EventEvent(int event, void *pParameterBuffer)
{
    System *pSystem = mpSystemUseGetSystemAccessor;

    if (event == EVENT_PLAY)
        pSystem->SetParamHandler(static_cast<PlayParams *>(pParameterBuffer), &RawPuller2::PlayHandler, this);
    else
        pSystem->SetHandler(&RawPuller2::StopHandler, this);
}

int RawPuller2::PlayHandler(Command *pCommand)
{
    PlayCommand *pPlayCommand = static_cast<PlayCommand *>(pCommand);
    RawPuller2 *pThis = static_cast<RawPuller2 *>(pPlayCommand->pObject);

    if (pThis->mPlaySampleRate != pPlayCommand->sampleRate ||
        pThis->mPlayNumChannels != static_cast<u8>(pPlayCommand->numChannels))
    {
        pThis->mFormatChanged = 1;
    }

    pThis->mPlayNumChannels = static_cast<u8>(pPlayCommand->numChannels);
    pThis->mPlaySampleRate = pPlayCommand->sampleRate;
    pThis->mpContext = pPlayCommand->pContext;
    pThis->mpPullCallback = pPlayCommand->pPullCallback;
    return sizeof(PlayCommand);
}

int RawPuller2::StopHandler(Command *pCommand)
{
    static_cast<RawPuller2 *>(pCommand->pObject)->mpPullCallback = 0;
    return sizeof(Command);
}

int RawPuller2::PreProcess(PlugIn *pPlugIn, Mixer *, bool, int outputSamples)
{
    static_cast<RawPuller2 *>(pPlugIn)->mSamplesRequested = outputSamples;
    return 0;
}

namespace
{
    // The X360 unk_8327A600 staging buffer the puller fills then scatters per channel.
    // The callback writes planar float samples before the per-channel scatter.
    float skScratchBuffer[64 * 1024 / sizeof(float)];
}

BufferStatus RawPuller2::Process(PlugIn* plugIn, Mixer* mixer, bool)
{
    RawPuller2* self = static_cast<RawPuller2*>(plugIn);
    if (!self->mpPullCallback)
        return BUFFERSTATUS_UNAVAILABLE;

    const unsigned channels = self->mPlayNumChannels;
    if (self->mFormatChanged)
    {
        mixer->mbChannelCount = static_cast<u8>(channels);
        mixer->mNumSamples = 0;
        mixer->mfSampleRate = self->mPlaySampleRate;
        self->mFormatChanged = 0;
    }
    else
    {
        const float pitch = mixer->mfResampleGain;
        mixer->mbChannelCount = static_cast<u8>(channels);
        mixer->SwapBuffers();
        mixer->mNumSamples = self->mSamplesRequested;
        mixer->mfSampleRate = self->mPlaySampleRate;
        if (!self->mpPullCallback(self->mSamplesRequested, skScratchBuffer, pitch, self->mpContext))
            return BUFFERSTATUS_UNAVAILABLE;

        SampleBuffer* output = mixer->mpSrcBuffer;
        for (unsigned channel = 0; channel < channels; ++channel)
        {
            const int samples = self->mSamplesRequested;
            XMemCpy(output->LockChannel(channel), skScratchBuffer + samples * channel,
                        samples * sizeof(float));
        }
    }
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
