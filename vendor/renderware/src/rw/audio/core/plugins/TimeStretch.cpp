#include "rw/audio/core/plugins/TimeStretch.h"

#include <cstddef>
#include <cstring>
#include <xtl.h>
#include <vectorintrinsics.h>

namespace rw
{
namespace audio
{
namespace core
{

const f32 TimeStretch::WINDOWSIZEDEFAULT = 9.0f;   // ARTIST 0x8217B5E0
const f32 TimeStretch::STRETCHRATIODEFAULT = 1.0f; // ARTIST 0x8217B5E4

// ARTIST 0x82F90348
ChannelMapPair TimeStretch::sChannelMaps[] = {
    { CHANNELMAPVALUE_ANY, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

// ARTIST 0x82F90380: the three constructor parameters, then the attribute
ParameterDescRunTime TimeStretch::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 1.0, 15.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_ENUM, 0.0, 1.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_ENUM, 1.0, 32.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.5, 2.0, 0 }
};

// ARTIST 0x82F9034C
PlugInDescRunTime TimeStretch::sPlugInDescRunTime = {
    "TimeStretch",
    reinterpret_cast<void *>(&TimeStretch::GetSize),
    &TimeStretch::CreateInstance,
    reinterpret_cast<void *>(&TimeStretch::PreProcess),
    reinterpret_cast<void *>(&TimeStretch::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    3, 3, ATTRIBUTE_MAX, 0, 0, 0, 0
};

PlugInDescRunTime *TimeStretch::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

// ARTIST 0x82BA0CB8
u32 TimeStretch::GetSize(PlugInConfig *pPlugInConfig)
{
    return sizeof(TimeStretch) + pPlugInConfig->outputChannels * sizeof(TSChanData);
}

// ARTIST 0x82BA4778
bool TimeStretch::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    TimeStretch *pThis = static_cast<TimeStretch *>(pPlugIn);
    Initialize(pThis, reinterpret_cast<uintptr_t>(pThis->mAttribute) - reinterpret_cast<uintptr_t>(pThis));

    System *pSystem = pThis->GetSystem();
    f32 windowSize;
    MultiChannelMode multiChannelMode;
    Efficiency efficiency;

    if (pConstructorParams)
    {
        ConstructorParams *pParams = static_cast<ConstructorParams *>(pConstructorParams);
        windowSize = pParams->windowSize;
        multiChannelMode = static_cast<MultiChannelMode>(static_cast<int>(pParams->multiChannelMode));
        efficiency = static_cast<Efficiency>(static_cast<int>(pParams->efficiency));
    }
    else
    {
        windowSize = WINDOWSIZEDEFAULT;
        multiChannelMode = MULTICHANNELMODE_INDEPENDENT_CHANNELS;
        efficiency = EFFICIENCY_6;
    }

    int windowSizeSamples = CalcWindowSizeInSamples(windowSize, 48000.0f);
    int numChannels = pThis->GetOutputChannels();

    TSChanData *pTSChanData = reinterpret_cast<TSChanData *>((reinterpret_cast<uintptr_t>(pThis + 1) + 7) & ~7);
    pThis->mTSChanDataOffset = static_cast<u16>(reinterpret_cast<char *>(pTSChanData) - reinterpret_cast<char *>(pThis));
    pTSChanData = pThis->GetTSChanData();

    pThis->mOutputBufferSizeSamples = OUTPUTBUFFERWINDOWS * windowSizeSamples;
    int inputBufferWindowSize = (windowSizeSamples * sizeof(f32) + 15) & ~15;
    int outputBufferSize = (pThis->mOutputBufferSizeSamples * sizeof(f32) + 15) & ~15;
    pThis->mInputBufferWindowSize = inputBufferWindowSize;
    pThis->mOutputBufferSize = outputBufferSize;

    int size = 0;
    for (int channel = 0; channel < numChannels; channel++)
    {
        for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
            size = ((size + 15) & ~15) + inputBufferWindowSize;
        size = ((size + 15) & ~15) + outputBufferSize;
    }
    if (multiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS)
    {
        for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
            size = ((size + 15) & ~15) + inputBufferWindowSize;
    }

    pThis->mpBuffers = pSystem->Alloc(size, "rw::audio::core::TimeStretch - Samples Buffers", 16, 0);

    uintptr_t pBuffer = reinterpret_cast<uintptr_t>(pThis->mpBuffers);
    for (int channel = 0; channel < numChannels; channel++)
    {
        for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
        {
            uintptr_t pAligned = (pBuffer + 15) & ~15;
            pTSChanData[channel].pInBuffer[window] = reinterpret_cast<f32 *>(pAligned);
            pBuffer = pAligned + inputBufferWindowSize;
        }
        uintptr_t pAligned = (pBuffer + 15) & ~15;
        pTSChanData[channel].pOutBuffer = reinterpret_cast<f32 *>(pAligned);
        pBuffer = pAligned + outputBufferSize;
    }
    if (multiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS)
    {
        for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
        {
            uintptr_t pAligned = (pBuffer + 15) & ~15;
            pThis->mpCombinedInBuffer[window] = reinterpret_cast<f32 *>(pAligned);
            pBuffer = pAligned + inputBufferWindowSize;
        }
    }

    pThis->mWindowSize = windowSize;
    pThis->mNumChannels = numChannels;
    pThis->mWindowSizeSamples = windowSizeSamples;
    pThis->mCoarseCorrGranularity = efficiency;
    pThis->mMultiChannelMode = multiChannelMode;
    pThis->mpBufferStart = 0;
    pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 = 1.0f;
    pThis->mInputBufferSamples = 0;
    pThis->mStretchRatio = 1.0f;
    pThis->mOldestInBuffer = 0;
    pThis->mPeakCorrChannel = 0;
    pThis->mTSState = TSSTATE_NOTSTRETCHING;

    for (int channel = 0; channel < numChannels; channel++)
    {
        pTSChanData[channel].sampleError = 0.0f;
        pTSChanData[channel].outputSamplesBuffered = 0;
        pTSChanData[channel].outputBufferStart = 0;
    }

    return true;
}

// ARTIST 0x82B9C548
void TimeStretch::ReleaseEvent()
{
    if (mpBuffers)
    {
        GetSystem()->Free(mpBuffers, 0);
        mpBuffers = 0;
    }
}

// ARTIST 0x82B9C590: writes one window that moves from one copy of the input to the other, delta samples apart. The input
// goes on from pSrc1 to pSrc2.
void TimeStretch::CrossFade(f32 *pSrc1, f32 *pSrc2, f32 *pDst, int delta)
{
    f32 fade;
    f32 fadeStep;
    int overlap;

    if (delta > 0)
    {
        overlap = delta;
        fade = 1.0f;
        fadeStep = -1.0f / static_cast<f32>(mWindowSizeSamples);
    }
    else
    {
        overlap = -delta;
        fade = 0.0f;
        fadeStep = 1.0f / static_cast<f32>(mWindowSizeSamples);
    }

    for (int i = overlap; i < mWindowSizeSamples; i++)
    {
        pDst[i - overlap] = pSrc1[i] * fade + pSrc1[i - overlap] * (1.0f - fade);
        fade += fadeStep;
    }

    for (int i = 0; i < overlap; i++)
    {
        pDst[mWindowSizeSamples - overlap + i] =
            pSrc2[i] * fade + pSrc1[mWindowSizeSamples - overlap + i] * (1.0f - fade);
        fade += fadeStep;
    }
}

// ARTIST 0x82B9C6B0: 0 to copy the windows as they are, or the delay to move them by. It keeps the smaller of the two
// timing errors.
int TimeStretch::DetermineAction(TSChanData *pTSChanData)
{
    int delta = pTSChanData->peakCorrDelay;
    f32 errorWithChange;
    f32 errorWithoutChange;

    if (mStretchRatio < 1.0f)
    {
        errorWithChange = static_cast<f32>(2 * mWindowSizeSamples) * (1.0f - mStretchRatio) + pTSChanData->sampleError -
                          static_cast<f32>(delta);
        errorWithoutChange = static_cast<f32>(2 * mWindowSizeSamples) * (1.0f - mStretchRatio) + pTSChanData->sampleError;
        if (__fabs(errorWithoutChange) < __fabs(errorWithChange))
        {
            pTSChanData->sampleError = errorWithoutChange;
            return 0;
        }
        else
        {
            pTSChanData->sampleError = errorWithChange;
            return -delta;
        }
    }
    else
    {
        errorWithChange = static_cast<f32>(mWindowSizeSamples) * (1.0f - mStretchRatio) + static_cast<f32>(delta) +
                          pTSChanData->sampleError;
        errorWithoutChange = static_cast<f32>(mWindowSizeSamples) * (1.0f - mStretchRatio) + pTSChanData->sampleError;
        if (__fabs(errorWithoutChange) < __fabs(errorWithChange))
        {
            pTSChanData->sampleError = errorWithoutChange;
            return 0;
        }
        else
        {
            pTSChanData->sampleError = errorWithChange;
            return delta;
        }
    }
}

// ARTIST 0x82B9C780
void TimeStretch::ApplyAction(f32 *pInBuf1, f32 *pInBuf2, f32 *pOutBuf, TSChanData *pTSChanData, int delta)
{
    if (pTSChanData->outputSamplesBuffered > 0)
    {
        memmove(pOutBuf, pOutBuf + pTSChanData->outputBufferStart, pTSChanData->outputSamplesBuffered * sizeof(f32));
        pTSChanData->outputBufferStart = 0;
    }

    if (mStretchRatio >= 1.0f)
    {
        if (delta == 0)
        {
            XMemCpy(pOutBuf + pTSChanData->outputSamplesBuffered, pInBuf1, mWindowSizeSamples * sizeof(f32));
            pTSChanData->outputSamplesBuffered += mWindowSizeSamples;
        }
        else
        {
            XMemCpy(pOutBuf + pTSChanData->outputSamplesBuffered, pInBuf1, delta * sizeof(f32));
            CrossFade(pInBuf1, pInBuf2, pOutBuf + pTSChanData->outputSamplesBuffered + delta, delta);
            pTSChanData->outputSamplesBuffered += mWindowSizeSamples + delta;
        }
    }
    else
    {
        if (delta == 0)
        {
            XMemCpy(pOutBuf + pTSChanData->outputSamplesBuffered, pInBuf1, mWindowSizeSamples * sizeof(f32));
            XMemCpy(pOutBuf + pTSChanData->outputSamplesBuffered + mWindowSizeSamples, pInBuf2,
                    mWindowSizeSamples * sizeof(f32));
            pTSChanData->outputSamplesBuffered += 2 * mWindowSizeSamples;
        }
        else
        {
            CrossFade(pInBuf1, pInBuf2, pOutBuf + pTSChanData->outputSamplesBuffered, delta);
            XMemCpy(pOutBuf + pTSChanData->outputSamplesBuffered + mWindowSizeSamples, pInBuf2 - delta,
                    (mWindowSizeSamples + delta) * sizeof(f32));
            pTSChanData->outputSamplesBuffered += 2 * mWindowSizeSamples + delta;
        }
    }
}

// ARTIST 0x82B9C8E8
int TimeStretch::TransferData(f32 *pSrc, TSChanData *pTSChanData, int outputSamples, f32 *pOutputData)
{
    int copySamples = outputSamples > pTSChanData->outputSamplesBuffered ? pTSChanData->outputSamplesBuffered : outputSamples;

    XMemCpy(pOutputData, pSrc, copySamples * sizeof(f32));

    pTSChanData->outputSamplesBuffered -= copySamples;
    if (pTSChanData->outputSamplesBuffered <= 0)
        pTSChanData->outputBufferStart = 0;
    else
        pTSChanData->outputBufferStart += copySamples;

    return copySamples;
}

// ARTIST 0x82B9C960
f32 TimeStretch::Correlate(f32 *pIn1, f32 *pIn2, int numSamples)
{
    static const int VEC4sPERLOOP = 4;
    static const int SAMPLESperVEC4 = 4;
    static const int BYTESPERSAMPLE = 4;

    f32 *pSrc1 = pIn1;
    f32 *pSrc2 = pIn2;

    __dcbt(0, pIn1);
    __dcbt(128, pIn1);
    __dcbt(256, pIn1);
    __dcbt(384, pIn1);
    __dcbt(0, pIn2);
    __dcbt(128, pIn2);
    __dcbt(256, pIn2);
    __dcbt(384, pIn2);

    __vector4 corrOut0 = XMVectorSetInt(0, 0, 0, 0);
    __vector4 corrOut1 = XMVectorSetInt(0, 0, 0, 0);
    __vector4 corrOut2 = XMVectorSetInt(0, 0, 0, 0);
    __vector4 corrOut3 = XMVectorSetInt(0, 0, 0, 0);
    int numLoops = numSamples / (VEC4sPERLOOP * SAMPLESperVEC4);
    int samplesDone = numLoops * (VEC4sPERLOOP * SAMPLESperVEC4);

    if (((reinterpret_cast<uintptr_t>(pIn1) | reinterpret_cast<uintptr_t>(pIn2)) & 15) == 0)
    {
        for (int i = 0; i < numLoops; i++)
        {
            __vector4 in10 = __lvx(pSrc1, 0);
            __vector4 in11 = __lvx(pSrc1, 1 * SAMPLESperVEC4 * BYTESPERSAMPLE);
            __vector4 in12 = __lvx(pSrc1, 2 * SAMPLESperVEC4 * BYTESPERSAMPLE);
            __vector4 in13 = __lvx(pSrc1, 3 * SAMPLESperVEC4 * BYTESPERSAMPLE);
            __vector4 in20 = __lvx(pSrc2, 0);
            __vector4 in21 = __lvx(pSrc2, 1 * SAMPLESperVEC4 * BYTESPERSAMPLE);
            __vector4 in22 = __lvx(pSrc2, 2 * SAMPLESperVEC4 * BYTESPERSAMPLE);
            __vector4 in23 = __lvx(pSrc2, 3 * SAMPLESperVEC4 * BYTESPERSAMPLE);
            pSrc1 += VEC4sPERLOOP * SAMPLESperVEC4;
            pSrc2 += VEC4sPERLOOP * SAMPLESperVEC4;
            __dcbt(384, pSrc1);
            __dcbt(384, pSrc2);
            corrOut0 = __vmaddfp(in10, in20, corrOut0);
            corrOut1 = __vmaddfp(in11, in21, corrOut1);
            corrOut2 = __vmaddfp(in12, in22, corrOut2);
            corrOut3 = __vmaddfp(in13, in23, corrOut3);
        }
    }
    else
    {
        for (int i = 0; i < numLoops; i++)
        {
            __vector4 left10 = __lvlx(pSrc1, 0);
            __vector4 right10 = __lvrx(pSrc1, 16);
            __vector4 left11 = __lvlx(pSrc1, 16);
            __vector4 right11 = __lvrx(pSrc1, 32);
            __vector4 left12 = __lvlx(pSrc1, 32);
            __vector4 right12 = __lvrx(pSrc1, 48);
            __vector4 left13 = __lvlx(pSrc1, 48);
            __vector4 right13 = __lvrx(pSrc1, 64);
            __vector4 left20 = __lvlx(pSrc2, 0);
            __vector4 right20 = __lvrx(pSrc2, 16);
            __vector4 left21 = __lvlx(pSrc2, 16);
            __vector4 right21 = __lvrx(pSrc2, 32);
            __vector4 left22 = __lvlx(pSrc2, 32);
            __vector4 right22 = __lvrx(pSrc2, 48);
            __vector4 left23 = __lvlx(pSrc2, 48);
            __vector4 right23 = __lvrx(pSrc2, 64);
            pSrc1 += VEC4sPERLOOP * SAMPLESperVEC4;
            pSrc2 += VEC4sPERLOOP * SAMPLESperVEC4;
            __dcbt(384, pSrc1);
            __dcbt(384, pSrc1);
            corrOut0 = __vmaddfp(__vor(left10, right10), __vor(left20, right20), corrOut0);
            corrOut1 = __vmaddfp(__vor(left11, right11), __vor(left21, right21), corrOut1);
            corrOut2 = __vmaddfp(__vor(left12, right12), __vor(left22, right22), corrOut2);
            corrOut3 = __vmaddfp(__vor(left13, right13), __vor(left23, right23), corrOut3);
        }
    }

    __vector4 corrOutTotal = __vmsum4fp(
        __vaddfp(__vaddfp(corrOut0, corrOut1), __vaddfp(corrOut2, corrOut3)), XMVectorSet(1.0f, 1.0f, 1.0f, 1.0f));

    f32 corrOut = corrOutTotal.x;
    int samplesLeft = numSamples - samplesDone;
    for (int i = 0; i < samplesLeft; i++)
        corrOut += pIn1[samplesDone + i] * pIn2[samplesDone + i];

    return corrOut;
}

// ARTIST 0x82B9CBD8: the energy of the delayed window. A valid earlier result is moved to the new delay.
void TimeStretch::CalcAutocorr(f32 *pInWindow0, f32 *pInWindow1, int delay, AutoCorrData *pAutoCorrData)
{
    f32 autoCorr;

    if (!pAutoCorrData->dataValid)
    {
        autoCorr = Correlate(pInWindow0 + delay, pInWindow0 + delay, mWindowSizeSamples - delay);
        autoCorr += Correlate(pInWindow1, pInWindow1, delay);
    }
    else
    {
        autoCorr = pAutoCorrData->autoCorr;
        int delayChange = delay - pAutoCorrData->delay;
        f32 *pRemove;
        f32 *pAdd;
        if (delayChange > 0)
        {
            pRemove = pInWindow0 + pAutoCorrData->delay;
            pAdd = pInWindow1 + pAutoCorrData->delay;
        }
        else
        {
            delayChange = abs(delayChange);
            pRemove = pInWindow1 + delay;
            pAdd = pInWindow0 + delay;
        }
        f32 corrRemoved = Correlate(pRemove, pRemove, delayChange);
        f32 corrAdded = Correlate(pAdd, pAdd, delayChange);
        autoCorr = autoCorr - corrRemoved + corrAdded;
    }

    pAutoCorrData->autoCorr = autoCorr;
    pAutoCorrData->delay = delay;
}

// ARTIST 0x82BA0CC8
f32 TimeStretch::CalcNormdCorr(f32 *pInWindow0, f32 *pInWindow1, int delay, AutoCorrData *pAutoCorrData)
{
    f32 crossCorr = Correlate(pInWindow0, pInWindow0 + delay, mWindowSizeSamples - delay);
    crossCorr += Correlate(pInWindow0 + (mWindowSizeSamples - delay), pInWindow1, delay);

    CalcAutocorr(pInWindow0, pInWindow1, delay, pAutoCorrData);

    f32 autoCorr = pAutoCorrData->autoCorr;
    f32 normalizedCorr;
    if (autoCorr != 0.0f)
        normalizedCorr = crossCorr / autoCorr;
    else
        normalizedCorr = 0.0f;

    return normalizedCorr;
}

// ARTIST 0x82BA49C0: a coarse search over the second half of the window, then a fine one around the best coarse delay.
int TimeStretch::FindCorrPeak(f32 *pInWindow0, f32 *pInWindow1)
{
    AutoCorrData autoCorrData;
    f32 peakCorr = -1.0f;
    int peakDelay = mWindowSizeSamples / 2;
    f32 peakAutoCorr = 0.0f;
    int peakCoarseIndex = 0;
    int delay;

    autoCorrData.dataValid = false;
    int numCoarseSteps = (mWindowSizeSamples / 2) / mCoarseCorrGranularity;
    int remainder = (mWindowSizeSamples / 2) % mCoarseCorrGranularity;
    if (remainder > 0)
        numCoarseSteps++;

    for (int i = 0; i < numCoarseSteps; i++)
    {
        delay = i * mCoarseCorrGranularity + mWindowSizeSamples / 2;
        f32 corr = CalcNormdCorr(pInWindow0, pInWindow1, delay, &autoCorrData);
        if (corr > peakCorr)
        {
            peakCorr = corr;
            peakDelay = delay;
            peakAutoCorr = autoCorrData.autoCorr;
            peakCoarseIndex = i;
        }
        if (i == 0)
            autoCorrData.dataValid = true;
    }

    autoCorrData.autoCorr = peakAutoCorr;
    autoCorrData.delay = peakDelay;
    autoCorrData.dataValid = true;

    bool peakFound = false;
    int numFineSteps;
    if (peakCoarseIndex == numCoarseSteps - 1)
        numFineSteps = remainder - 1;
    else
        numFineSteps = mCoarseCorrGranularity - 1;

    int coarsePeakDelay = peakDelay;
    for (int i = 0; i < numFineSteps; i++)
    {
        delay = coarsePeakDelay + 1 + i;
        f32 corr = CalcNormdCorr(pInWindow0, pInWindow1, delay, &autoCorrData);
        if (corr <= peakCorr)
            break;

        peakCorr = corr;
        peakDelay = delay;
        peakAutoCorr = autoCorrData.autoCorr;
        if (i == 0)
            peakFound = true;
    }

    if (!peakFound)
    {
        autoCorrData.autoCorr = peakAutoCorr;
        autoCorrData.delay = peakDelay;

        if (peakCoarseIndex == 0)
            numFineSteps = 0;
        else
            numFineSteps = mCoarseCorrGranularity - 1;

        coarsePeakDelay = peakDelay;
        for (int i = 0; i < numFineSteps; i++)
        {
            delay = coarsePeakDelay - 1 - i;
            f32 corr = CalcNormdCorr(pInWindow0, pInWindow1, delay, &autoCorrData);
            if (corr <= peakCorr)
                break;

            peakCorr = corr;
            peakDelay = delay;
        }
    }

    return peakDelay;
}

// ARTIST 0x82B9CCA8
void TimeStretch::MoveInputDataToBuffers(f32 **pLoadedInBuf, f32 **pLoadedCombinedInBuf, int firstCopySamples,
                                         int secondCopySamples, int inputBufferSamples, f32 *pSrc, bool firstChannel)
{
    int newestInBuffer = mOldestInBuffer ^ 1;

    if (firstCopySamples > 0)
    {
        XMemCpy(pLoadedInBuf[mOldestInBuffer] + inputBufferSamples, pSrc, firstCopySamples * sizeof(f32));

        if (mMultiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS && pLoadedCombinedInBuf)
        {
            if (firstChannel)
            {
                XMemCpy(pLoadedCombinedInBuf[mOldestInBuffer] + inputBufferSamples, pSrc,
                        firstCopySamples * sizeof(f32));
            }
            else
            {
                for (int i = 0; i < firstCopySamples; i++)
                    pLoadedCombinedInBuf[mOldestInBuffer][inputBufferSamples + i] += pSrc[i];
            }
        }

        inputBufferSamples += firstCopySamples;
    }

    if (secondCopySamples > 0)
    {
        pSrc += firstCopySamples;
        XMemCpy(pLoadedInBuf[newestInBuffer] + (inputBufferSamples - mWindowSizeSamples), pSrc,
                secondCopySamples * sizeof(f32));

        if (mMultiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS && pLoadedCombinedInBuf)
        {
            if (firstChannel)
            {
                XMemCpy(pLoadedCombinedInBuf[newestInBuffer] + (inputBufferSamples - mWindowSizeSamples), pSrc,
                        secondCopySamples * sizeof(f32));
            }
            else
            {
                for (int i = 0; i < secondCopySamples; i++)
                    pLoadedCombinedInBuf[newestInBuffer][inputBufferSamples - mWindowSizeSamples + i] += pSrc[i];
            }
        }
    }
}

// ARTIST 0x82B9CE48
void TimeStretch::Reset()
{
    TSChanData *pTSChanData = GetTSChanData();

    mInputBufferSamples = 0;
    mOldestInBuffer = 0;

    for (u32 channel = 0; channel < mNumChannels; channel++)
    {
        pTSChanData[channel].sampleError = 0.0f;
        pTSChanData[channel].outputSamplesBuffered = 0;
        pTSChanData[channel].outputBufferStart = 0;
    }
}

// Inlined in Process (ARTIST 0x82BA5390..0x82BA53C0)
inline void TimeStretch::UpdateLatencyAndDecay()
{
    f32 latency = static_cast<f32>(mInputBufferSamples);
    mLatencyInSamples = latency;
    mpVoice->mDecaySamples += latency - mDecaySamples;
    mDecaySamples = latency;
}

// ARTIST 0x82BA0D58
int TimeStretch::PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamplesRequested)
{
    TimeStretch *pThis = static_cast<TimeStretch *>(pPlugIn);
    TSChanData *pTSChanData = pThis->GetTSChanData();

    if (pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 != pThis->mStretchRatio)
    {
        if (pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 == 1.0f)
        {
            pThis->mTSState = TSSTATE_FLUSHING_UNSYNCD;
        }
        else if (pThis->mStretchRatio == 1.0f)
        {
            pThis->Reset();
            pThis->mTSState = TSSTATE_STRETCHING;
        }

        if (pThis->mNumChannels > 1 && pThis->mMultiChannelMode == MULTICHANNELMODE_INDEPENDENT_CHANNELS)
        {
            if (pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 > 1.5f)
                pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 = 1.5f;
            else if (pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 < 0.75f)
                pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32 = 0.75f;
        }

        pThis->mStretchRatio = pThis->mAttribute[ATTRIBUTE_STRETCHRATIO].f32;
    }

    if (pThis->mTSState == TSSTATE_NOTSTRETCHING)
        return outputSamplesRequested;

    int minOutputSamplesAvailable = 0;
    for (u32 channel = 0; channel < pThis->mNumChannels; channel++)
    {
        if (channel == 0)
            minOutputSamplesAvailable = pTSChanData[0].outputSamplesBuffered;
        else if (pTSChanData[channel].outputSamplesBuffered < minOutputSamplesAvailable)
            minOutputSamplesAvailable = pTSChanData[channel].outputSamplesBuffered;
    }
    pThis->mMinOutputSamplesAvailable = minOutputSamplesAvailable;

    int inputSamplesRequested;
    if (pThis->mTSState == TSSTATE_STRETCHING)
    {
        inputSamplesRequested = 2 * pThis->mWindowSizeSamples - pThis->mInputBufferSamples;
    }
    else
    {
        int samplesAvailable = pThis->mInputBufferSamples + minOutputSamplesAvailable;
        if (samplesAvailable < outputSamplesRequested)
            inputSamplesRequested = outputSamplesRequested - samplesAvailable;
        else
            inputSamplesRequested = 0;
    }

    pThis->mOutputSamplesRequested = outputSamplesRequested;
    pThis->mInputSamplesRequested = inputSamplesRequested;
    return inputSamplesRequested;
}

// ARTIST 0x82BA4BB8
BufferStatus TimeStretch::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    TimeStretch *pThis = static_cast<TimeStretch *>(pPlugIn);
    int firstCopySamples = 0;
    int secondCopySamples = 0;
    int copySamples = 0;
    int inputSamplesUsed = 0;
    int samplesTransferred = 0;
    int minSamplesBuffered = 0;
    int outputSamplesStillRequired = 0;
    int delta = 0;
    bool inBufsFilled = false;

    if (pThis->mTSState == TSSTATE_NOTSTRETCHING)
        return BUFFERSTATUS_AVAILABLE;

    int numSrcSamples = pMixer->mNumSamples;
    SampleBuffer *pSrc = pMixer->mpSrcBuffer;
    SampleBuffer *pDst = pMixer->mpDstBuffer;
    int inputBufferSamples = pThis->mInputBufferSamples;
    int newestInBuffer = pThis->mOldestInBuffer ^ 1;
    TSChanData *pTSChanData = pThis->GetTSChanData();
    f32 *pLoadedInBuf[INPUTBUFFERWINDOWS];
    f32 *pLoadedCombinedInBuf[INPUTBUFFERWINDOWS];

    bool outputNeeded;
    if (pThis->mMinOutputSamplesAvailable < pThis->mOutputSamplesRequested)
        outputNeeded = true;
    else
        outputNeeded = false;

    bool inputReady;
    if (pThis->mTSState == TSSTATE_STRETCHING)
    {
        if (pThis->mInputBufferSamples + numSrcSamples < 2 * pThis->mWindowSizeSamples)
            inputReady = false;
        else
            inputReady = true;
    }
    else
    {
        inputReady = true;
    }

    bool processWindow;
    if (outputNeeded && inputReady)
        processWindow = true;
    else
        processWindow = false;

    if (pThis->mMultiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS && (processWindow || numSrcSamples > 0))
    {
        for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
            pLoadedCombinedInBuf[window] = pThis->mpCombinedInBuffer[window];
    }

    if (numSrcSamples > 0)
    {
        if (pThis->mInputBufferSamples < pThis->mWindowSizeSamples)
        {
            if (numSrcSamples < pThis->mWindowSizeSamples - pThis->mInputBufferSamples)
                firstCopySamples = numSrcSamples;
            else
                firstCopySamples = pThis->mWindowSizeSamples - pThis->mInputBufferSamples;
        }
        else
        {
            firstCopySamples = 0;
        }
        secondCopySamples = numSrcSamples - firstCopySamples;
        pThis->mInputBufferSamples += numSrcSamples;

        if (pThis->mMultiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS)
        {
            for (int channel = 0; channel < static_cast<int>(pThis->mNumChannels); channel++)
            {
                for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
                    pLoadedInBuf[window] = pTSChanData[channel].pInBuffer[window];
                pThis->MoveInputDataToBuffers(pLoadedInBuf, pLoadedCombinedInBuf, firstCopySamples, secondCopySamples,
                                              inputBufferSamples, pSrc->LockChannel(channel), channel == 0);
            }
            inBufsFilled = true;
        }
    }

    if (pThis->mMultiChannelMode == MULTICHANNELMODE_COMBINED_CHANNELS && processWindow &&
        pThis->mTSState == TSSTATE_STRETCHING)
    {
        pTSChanData->peakCorrDelay = pThis->FindCorrPeak(pLoadedCombinedInBuf[pThis->mOldestInBuffer],
                                                         pLoadedCombinedInBuf[newestInBuffer]);
        delta = pThis->DetermineAction(pTSChanData);
    }

    for (u32 channel = 0; channel < pThis->mNumChannels; channel++)
    {
        TSChanData *pChannel = &pTSChanData[channel];
        f32 *pOutBuffer = pChannel->pOutBuffer;

        if (processWindow || numSrcSamples > 0)
        {
            for (int window = 0; window < INPUTBUFFERWINDOWS; window++)
                pLoadedInBuf[window] = pChannel->pInBuffer[window];

            if (!inBufsFilled && numSrcSamples > 0)
            {
                pThis->MoveInputDataToBuffers(pLoadedInBuf, 0, firstCopySamples, secondCopySamples, inputBufferSamples,
                                              pSrc->LockChannel(channel), channel == 0);
            }

            if (processWindow)
            {
                if (pThis->mTSState == TSSTATE_STRETCHING)
                {
                    inputSamplesUsed =
                        pThis->mStretchRatio < 1.0f ? 2 * pThis->mWindowSizeSamples : pThis->mWindowSizeSamples;

                    if (pThis->mMultiChannelMode == MULTICHANNELMODE_INDEPENDENT_CHANNELS)
                    {
                        pChannel->peakCorrDelay = pThis->FindCorrPeak(pLoadedInBuf[pThis->mOldestInBuffer],
                                                                      pLoadedInBuf[newestInBuffer]);
                        delta = pThis->DetermineAction(pChannel);
                    }
                }

                if (pThis->mTSState == TSSTATE_STRETCHING)
                {
                    samplesTransferred = pThis->TransferData(pOutBuffer + pChannel->outputBufferStart, pChannel,
                                                             pThis->mMinOutputSamplesAvailable,
                                                             pDst->LockChannel(channel));

                    if (pChannel->outputSamplesBuffered > 0)
                    {
                        memmove(pOutBuffer, pOutBuffer + pChannel->outputBufferStart,
                                pChannel->outputSamplesBuffered * sizeof(f32));
                        pChannel->outputBufferStart = 0;
                    }

                    pThis->ApplyAction(pLoadedInBuf[pThis->mOldestInBuffer], pLoadedInBuf[newestInBuffer], pOutBuffer,
                                       pChannel, delta);
                }
                else if (pThis->mTSState == TSSTATE_FLUSHING_UNSYNCD)
                {
                    if (pChannel->outputSamplesBuffered > 0)
                    {
                        memmove(pOutBuffer, pOutBuffer + pChannel->outputBufferStart,
                                pChannel->outputSamplesBuffered * sizeof(f32));
                        pChannel->outputBufferStart = 0;
                    }

                    if (channel == 0)
                    {
                        inputSamplesUsed = pThis->mInputBufferSamples;
                        if (pThis->mInputBufferSamples > pThis->mWindowSizeSamples)
                        {
                            firstCopySamples = pThis->mWindowSizeSamples;
                            secondCopySamples = pThis->mInputBufferSamples - pThis->mWindowSizeSamples;
                        }
                        else
                        {
                            firstCopySamples = pThis->mInputBufferSamples;
                            secondCopySamples = 0;
                        }
                    }

                    if (pChannel->outputSamplesBuffered == pThis->mMinOutputSamplesAvailable)
                    {
                        XMemCpy(pOutBuffer + pChannel->outputSamplesBuffered, pLoadedInBuf[pThis->mOldestInBuffer],
                                firstCopySamples * sizeof(f32));
                        pChannel->outputSamplesBuffered += firstCopySamples;
                    }
                    else
                    {
                        int fadeSamples = pChannel->outputSamplesBuffered - pThis->mMinOutputSamplesAvailable;
                        if (fadeSamples >= FADEOUT_SAMPLES_MAX)
                            fadeSamples = FADEOUT_SAMPLES_MAX;
                        if (firstCopySamples < fadeSamples)
                            fadeSamples = firstCopySamples;

                        f32 fade = 1.0f;
                        f32 fadeStep = -1.0f / static_cast<f32>(fadeSamples);
                        f32 *pIn = pLoadedInBuf[pThis->mOldestInBuffer];
                        f32 *pOut = pOutBuffer + pThis->mMinOutputSamplesAvailable;
                        for (int i = 0; i < fadeSamples; i++)
                        {
                            pOut[i] = pOut[i] * fade + pIn[i] * (1.0f - fade);
                            fade += fadeStep;
                        }

                        pChannel->outputSamplesBuffered = pThis->mMinOutputSamplesAvailable + fadeSamples;
                        int remainingSamples = firstCopySamples - fadeSamples;
                        if (remainingSamples > 0)
                        {
                            XMemCpy(pOutBuffer + pChannel->outputSamplesBuffered,
                                    pLoadedInBuf[pThis->mOldestInBuffer] + fadeSamples, remainingSamples * sizeof(f32));
                            pChannel->outputSamplesBuffered += remainingSamples;
                        }
                    }

                    if (secondCopySamples > 0)
                    {
                        XMemCpy(pOutBuffer + pChannel->outputSamplesBuffered, pLoadedInBuf[newestInBuffer],
                                secondCopySamples * sizeof(f32));
                        pChannel->outputSamplesBuffered += secondCopySamples;
                    }

                    if (channel >= pThis->mNumChannels - 1)
                        pThis->mTSState = TSSTATE_FLUSHING_SYNCD;
                }
                else
                {
                    samplesTransferred = pThis->TransferData(pOutBuffer + pChannel->outputBufferStart, pChannel,
                                                             pThis->mMinOutputSamplesAvailable,
                                                             pDst->LockChannel(channel));

                    if (pChannel->outputSamplesBuffered > 0)
                    {
                        memmove(pOutBuffer, pOutBuffer + pChannel->outputBufferStart,
                                pChannel->outputSamplesBuffered * sizeof(f32));
                        pChannel->outputBufferStart = 0;
                    }

                    if (channel == 0)
                    {
                        inputSamplesUsed = pThis->mInputBufferSamples;
                        if (pThis->mInputBufferSamples > pThis->mWindowSizeSamples)
                        {
                            firstCopySamples = pThis->mWindowSizeSamples;
                            secondCopySamples = pThis->mInputBufferSamples - pThis->mWindowSizeSamples;
                        }
                        else
                        {
                            firstCopySamples = pThis->mInputBufferSamples;
                            secondCopySamples = 0;
                        }
                    }

                    XMemCpy(pOutBuffer + pChannel->outputSamplesBuffered, pLoadedInBuf[pThis->mOldestInBuffer],
                            firstCopySamples * sizeof(f32));
                    pChannel->outputSamplesBuffered += firstCopySamples;

                    if (secondCopySamples > 0)
                    {
                        XMemCpy(pOutBuffer + pChannel->outputSamplesBuffered, pLoadedInBuf[newestInBuffer],
                                secondCopySamples * sizeof(f32));
                        pChannel->outputSamplesBuffered += secondCopySamples;
                    }
                }
            }
        }

        if (channel == 0)
        {
            outputSamplesStillRequired = pThis->mOutputSamplesRequested - samplesTransferred;
            minSamplesBuffered = pTSChanData->outputSamplesBuffered;
        }
        else if (pChannel->outputSamplesBuffered < minSamplesBuffered)
        {
            minSamplesBuffered = pChannel->outputSamplesBuffered;
        }

        if (outputSamplesStillRequired <= minSamplesBuffered)
            copySamples = outputSamplesStillRequired;
        else
            copySamples = minSamplesBuffered;

        XMemCpy(pDst->LockChannel(channel) + samplesTransferred, pOutBuffer + pChannel->outputBufferStart,
                copySamples * sizeof(f32));
    }

    int numOutputSamples = samplesTransferred + copySamples;
    for (u32 channel = 0; channel < pThis->mNumChannels; channel++)
    {
        pTSChanData[channel].outputSamplesBuffered -= copySamples;
        if (pTSChanData[channel].outputSamplesBuffered <= 0)
            pTSChanData[channel].outputBufferStart = 0;
        else
            pTSChanData[channel].outputBufferStart += copySamples;
    }

    pThis->mInputBufferSamples -= inputSamplesUsed;
    if (inputSamplesUsed == pThis->mWindowSizeSamples)
        pThis->mOldestInBuffer ^= 1;

    if (pThis->mTSState == TSSTATE_FLUSHING_SYNCD && pThis->mInputBufferSamples <= 0 &&
        pTSChanData->outputSamplesBuffered <= 0)
        pThis->mTSState = TSSTATE_NOTSTRETCHING;

    pMixer->mNumSamples = numOutputSamples;
    pMixer->SwapBuffers();
    pThis->UpdateLatencyAndDecay();
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
