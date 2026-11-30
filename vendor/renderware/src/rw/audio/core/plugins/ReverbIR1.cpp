#include "rw/audio/core/plugins/ReverbIR1.h"

#include "rw/audio/core/Voice.h"

#include <cstddef>
#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

struct EventDescToolSide;
struct EventDescRunTime
{
    int numParameters;
    EventDescToolSide *pEventDescToolSide;
};

ChannelMapPair ReverbIR1::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { 1, 2 }, { 1, 4 }, { 1, 6 },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime ReverbIR1::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_POINTER, 0.0, 0.0, 0 }
};

EventDescRunTime ReverbIR1::sEventDescRunTime[] = {
    { 1, 0 }, { 0, 0 }
};

PlugInDescRunTime ReverbIR1::sPlugInDescRunTime = {
    "ReverbIR1",
    reinterpret_cast<void *>(&ReverbIR1::GetSize),
    &ReverbIR1::CreateInstance,
    0,
    reinterpret_cast<void *>(&ReverbIR1::Process),
    sChannelMaps,
    sParameterDescRunTime,
    sEventDescRunTime, 0, 0,
    GUID,
    4, 0, 0, 2, 0, 0, 0
};

PlugInDescRunTime *ReverbIR1::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

u32 ReverbIR1::GetSize(PlugInConfig *)
{
    return sizeof(ReverbIR1);
}

#if defined(_XBOX) && defined(_MSC_VER)
// Both Xbox 360 audio images share exit paths and retain scalar buffer loops.
#pragma optimize("s", on)
#endif
bool ReverbIR1::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(ReverbIR1) == 0xE4, "ARTIST ReverbIR instance size");
    CGS_STATIC_ASSERT(offsetof(ReverbIR1, mFastFirEngine) == 0x50, "ARTIST FIR engine offset");
    CGS_STATIC_ASSERT(offsetof(ReverbIR1, mFilterState) == 0xE0, "ARTIST filter state");
    new (plugIn) ReverbIR1;
    ReverbIR1 *reverb = static_cast<ReverbIR1 *>(plugIn);
    FastFirEngine *engine = &reverb->mFastFirEngine[0];
    reverb->mFilter[0].pFilter = 0;
    engine->SetChannels(reverb->mInputChannels, reverb->mOutputChannels);
    reverb->mFilterState = FILTERSTATE_OFF;
    return true;
}

void ReverbIR1::EventEvent(int event, void *parameterBuffer)
{
    System *system = mpSystemUseGetSystemAccessor;
    if (event == EVENT_APPLYREVERB)
    {
        ApplyReverbCommand *command = reinterpret_cast<ApplyReverbCommand *>(
            system->mpDeferredRingBase + system->muDeferredRingCursor);
        system->muDeferredRingCursor += sizeof(ApplyReverbCommand);
        command->handler = ApplyReverbHandler;
        command->pObject = this;
        command->pReverbIRFile = static_cast<ReverbParams *>(parameterBuffer)->pReverbIRFile;
    }
    else
    {
        Command *command = reinterpret_cast<Command *>(
            system->mpDeferredRingBase + system->muDeferredRingCursor);
        system->muDeferredRingCursor += sizeof(Command);
        command->handler = StopReverbHandler;
        command->pObject = this;
    }
}

int ReverbIR1::ApplyReverbHandler(Command *command)
{
    ReverbIR1 *reverb = static_cast<ReverbIR1 *>(command->pObject);
    void *file = static_cast<ApplyReverbCommand *>(command)->pReverbIRFile;
    reverb->mRequest.pReverbIRFile = file;
    s32 *field = static_cast<s32 *>(file);
    FilterInfo &filter = reverb->mFilter[0];
    filter.id = *field++;
    filter.version = *field++;
    filter.numChannels = *field++;
    filter.numSamplesPerChannel = *field++;
    filter.sampleRate = *field++;
    filter.samplesPerBlock = *field++;
    filter.samplesPerBlockRetained = *field++;
    filter.samplesPerFFTRetained = *field++;
    reverb->mpFilterBigEndianField = field;
    filter.bigEndian = *field;

    const f32 budget = reverb->mFastFirEngine[0].EstimateLoad(filter.numSamplesPerChannel,
                     filter.samplesPerBlock, filter.samplesPerBlockRetained, Mixer::KU_FRAME_SIZE);
    Voice *voice = reverb->mpVoice;
    if (voice->mfAverageCpuTicks * 64.0f < budget)
    {
        const f32 normalized = budget * (1.0f / 64.0f);
        voice->mfAverageCpuTicks = normalized;
        voice->mafCpuTickHistory[0] = normalized;
        voice->mafCpuTickHistory[1] = normalized;
    }

    reverb->Configure(0);
    reverb->mFilterState = FILTERSTATE_ON;
    return sizeof(ApplyReverbCommand);
}

int ReverbIR1::StopReverbHandler(Command *command)
{
    ReverbIR1 *reverb = static_cast<ReverbIR1 *>(command->pObject);
    reverb->mFastFirEngine[0].Reset();
    reverb->mFilter[0].pFilter = 0;
    reverb->mFilterState = FILTERSTATE_OFF;
    return sizeof(Command);
}

void ReverbIR1::Configure(int firFilterNumber)
{
    if (mFilter[firFilterNumber].pFilter)
        mFastFirEngine[firFilterNumber].Reset();

    // ARTIST leaves the file header in place and gives FIR the data 48 bytes later.
    s16 *filterData = reinterpret_cast<s16 *>(static_cast<char *>(mRequest.pReverbIRFile) + 48);
    mFilter[firFilterNumber].pFilter = filterData;
    mFastFirEngine[firFilterNumber].Configure(Mixer::KU_FRAME_SIZE, mFilter[firFilterNumber].samplesPerBlock,
        mFilter[firFilterNumber].samplesPerBlockRetained, mFilter[firFilterNumber].samplesPerFFTRetained,
        mFilter[firFilterNumber].numChannels, mFilter[firFilterNumber].numSamplesPerChannel, filterData, false);

    mLatencyInSamples = static_cast<f32>(mFilter[firFilterNumber].samplesPerBlock - Mixer::KU_FRAME_SIZE);
    const f32 decay = static_cast<f32>(mFilter[firFilterNumber].numSamplesPerChannel) + mLatencyInSamples;
    mpVoice->mfFadeStart = (decay - mDecaySamples) + mpVoice->mfFadeStart;
    mDecaySamples = decay;
}

BufferStatus ReverbIR1::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    ReverbIR1 *reverb = static_cast<ReverbIR1 *>(plugIn);
    SampleBuffer *&sourceSlot = mixer->mpSrcBuffer;
    SampleBuffer *source = sourceSlot;
    switch (reverb->mFilterState)
    {
        case FILTERSTATE_ON:
        {
            SampleBuffer *&destinationSlot = mixer->mpDstBuffer;
            reverb->mFastFirEngine[0].Filter(source, destinationSlot, reverb->mpSystemUseGetSystemAccessor);
            mixer->SwapBuffers();
            break;
        }
        case FILTERSTATE_OFF:
            for (u32 channel = 0; channel < reverb->mOutputChannels; ++channel)
                XMemSet(source->LockChannel(channel), 0, sizeof(f32) * Mixer::KU_FRAME_SIZE);
            break;
    }
    return BUFFERSTATUS_AVAILABLE;
}

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

} // namespace core
} // namespace audio
} // namespace rw
