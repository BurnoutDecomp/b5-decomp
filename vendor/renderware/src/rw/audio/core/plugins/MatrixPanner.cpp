#include "rw/audio/core/plugins/MatrixPanner.h"

#include "rw/audio/core/MixKernels.h"

#include <cstddef>

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82F8E974
ChannelMapPair MatrixPanner::sChannelMaps[] = {
    { 1, 2 },
    { 1, 4 },
    { 1, 6 },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

// ARTIST 0x82F8E9B0
ParameterDescRunTime MatrixPanner::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -2.0, 2.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -2.0, 2.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -2.0, 2.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -2.0, 2.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -2.0, 2.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, -2.0, 2.0, 0 }
};

// ARTIST 0x82F8E97C
PlugInDescRunTime MatrixPanner::sPlugInDescRunTime = {
    "MatrixPanner",
    reinterpret_cast<void *>(&MatrixPanner::GetSize),
    &MatrixPanner::CreateInstance,
    0,
    reinterpret_cast<void *>(&MatrixPanner::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    4, 0, ATTRIBUTE_MAX, 0, 0, 0, 0
};

// The attribute each output channel reads, per output configuration (2, 4 and 6 channels). ARTIST 0x82F8EA70.
u8 MatrixPanner::sConfigChannelMap[3][6] = {
    { 0, 2, 0xFF, 0xFF, 0xFF, 0xFF },
    { 0, 2, 3, 4, 0xFF, 0xFF },
    { 0, 1, 2, 3, 4, 5 }
};

PlugInDescRunTime *MatrixPanner::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

// ARTIST 0x82BA32A0
bool MatrixPanner::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    MatrixPanner *pThis = static_cast<MatrixPanner *>(pPlugIn);
    Initialize(pThis, reinterpret_cast<uintptr_t>(pThis->mAttribute) - reinterpret_cast<uintptr_t>(pThis));

    if (pThis->GetOutputChannels() == 2)
        pThis->mConfigChannelMapIndex = 0;
    else if (pThis->GetOutputChannels() == 4)
        pThis->mConfigChannelMapIndex = 1;
    else
        pThis->mConfigChannelMapIndex = 2;

    for (int i = 0; i < ATTRIBUTE_MAX; i++)
    {
        pThis->mAttribute[i].f32 = 1.0f;
        pThis->mGain[i] = 1.0f;
    }

    return true;
}

// ARTIST 0x82B98150
BufferStatus MatrixPanner::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    MatrixPanner *pThis = static_cast<MatrixPanner *>(pPlugIn);
    u8 *pChannelMap = sConfigChannelMap[pThis->mConfigChannelMapIndex];
    SampleBuffer *pSrc = pMixer->mpSrcBuffer;
    SampleBuffer *pDst = pMixer->mpDstBuffer;
    u32 numOutputChannels = pThis->GetOutputChannels();

    if (discontinuity)
    {
        for (u32 i = 0; i < numOutputChannels; i++)
            pThis->mGain[i] = pThis->mAttribute[pChannelMap[i]].f32;
    }

    f32 *pSrcData = pSrc->LockChannel(0);
    for (u32 i = 0; i < numOutputChannels; i++)
    {
        f32 *pDstData = pDst->LockChannel(i);
        f32 targetGain = pThis->mAttribute[pChannelMap[i]].f32;
        CopyWithGainRamp(pDstData, pSrcData, pThis->mGain[i],
                         (targetGain - pThis->mGain[i]) * 0.015625f /* 0x820ADC00 */, Mixer::KU_FRAME_SIZE);
        pThis->mGain[i] = targetGain;
    }

    pMixer->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
