#include "rw/audio/core/plugins/MapChannels.h"

#include "rw/audio/core/MixKernels.h"

#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82F8D538
ChannelMapPair MapChannels::sChannelMaps[] = {
    { CHANNELMAPVALUE_ANY, CHANNELMAPVALUE_ANY },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

// ARTIST 0x82F8D570: 64 equal records
ParameterDescRunTime MapChannels::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -1.0, 63.0, 0 }
};

// ARTIST 0x82F8D53C
PlugInDescRunTime MapChannels::sPlugInDescRunTime = {
    "MapChannels",
    reinterpret_cast<void *>(&MapChannels::GetSize),
    &MapChannels::CreateInstance,
    reinterpret_cast<void *>(&MapChannels::PreProcess),
    reinterpret_cast<void *>(&MapChannels::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    1, 64, 0, 0, 1, 0, 0
};

PlugInDescRunTime *MapChannels::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

// ARTIST 0x82B9E8C8
u32 MapChannels::GetSize(PlugInConfig *pPlugInConfig)
{
    return sizeof(MapChannels) + pPlugInConfig->outputChannels;
}

// ARTIST 0x82BA3218
bool MapChannels::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    MapChannels *pThis = static_cast<MapChannels *>(pPlugIn);
    Initialize(pThis, 0);

    int numChannels = pThis->GetOutputChannels();
    s8 *pMapChannels = reinterpret_cast<s8 *>((reinterpret_cast<uintptr_t>(pThis + 1) + 7) & ~7);
    pThis->mMapChannelsOffset = static_cast<u16>(pMapChannels - reinterpret_cast<s8 *>(pThis));

    if (pConstructorParams)
    {
        f32 *pParams = static_cast<f32 *>(pConstructorParams);
        for (int i = 0; i < numChannels; i++)
            pMapChannels[i] = static_cast<s8>(pParams[i]);
    }
    else
    {
        for (int i = 0; i < numChannels; i++)
            pMapChannels[i] = static_cast<s8>(i);
    }

    return true;
}

// ARTIST 0x82B97F98 (one copy with Rechannel::PreProcess)
int MapChannels::PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamplesRequested)
{
    return outputSamplesRequested;
}

// ARTIST 0x82B97FA0
BufferStatus MapChannels::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    MapChannels *pThis = static_cast<MapChannels *>(pPlugIn);
    s8 *pMapChannels = reinterpret_cast<s8 *>(pThis) + pThis->mMapChannelsOffset;
    u32 numSamples = pMixer->mNumSamples;
    u32 inputChannels = pMixer->mbChannelCount;

    if (numSamples == 0)
        pThis->mInputChannels = static_cast<u8>(inputChannels);

    bool passThrough = true;
    u32 numChannels = inputChannels < pThis->GetOutputChannels() ? inputChannels : pThis->GetOutputChannels();
    for (u32 i = 0; i < numChannels; i++)
    {
        if (static_cast<u32>(pMapChannels[i]) != i)
        {
            passThrough = false;
            break;
        }
    }

    if (passThrough)
    {
        for (u32 i = inputChannels; i < pThis->GetOutputChannels(); i++)
            XMemSet(pMixer->mpSrcBuffer->LockChannel(i), 0, numSamples * sizeof(f32));

        // Written in both arms (the X360 audio PDB has a line of its own, :74, for this one's branch): ARTIST joins the two at 0x82B98130, and `pThis` ranks before the byte count (r24, r23).
        pMixer->mbChannelCount = pThis->GetOutputChannels();
    }
    else
    {
        if (numSamples)
        {
            SampleBuffer *pSrc = pMixer->mpSrcBuffer;
            SampleBuffer *pDst = pMixer->mpDstBuffer;
            for (u32 i = 0; i < pThis->GetOutputChannels(); i++)
            {
                u32 inputChannel = pMapChannels[i];
                f32 *pDstData = pDst->LockChannel(i);
                if (inputChannel < inputChannels)
                    CopyWithGain(pDstData, pSrc->LockChannel(inputChannel), 1.0f, numSamples);
                else
                    XMemSet(pDstData, 0, numSamples * sizeof(f32));
            }
        }
        pMixer->SwapBuffers();
        pMixer->mbChannelCount = pThis->GetOutputChannels();
    }

    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
