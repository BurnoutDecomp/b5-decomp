#include "rw/audio/core/plugins/SampleCapture.h"

#include "rw/audio/core/MixKernels.h"
#include "rw/audio/core/StackAllocator.h"
#include "SDKs/EATech/include/snd/snd_endian.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82F8FCD0
ChannelMapPair SampleCapture::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

// ARTIST 0x82F8FD08: the attribute, then the start parameters
ParameterDescRunTime SampleCapture::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_OUTPUT, PARAMETERTYPE_FLOAT32, 0.0, 1.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 4000.0, 192000.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 8.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 0.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_POINTER, 0.0, 0.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_POINTER, 0.0, 0.0, 0 }
};

// ARTIST 0x82F8FDC8
EventDescRunTime SampleCapture::sEventDescRunTime[] = {
    { NUM_STARTPARAMS, 0 }, { NUM_STOPPARAMS, 0 }
};

// ARTIST 0x82F8FCD4
PlugInDescRunTime SampleCapture::sPlugInDescRunTime = {
    "SampleCapture",
    reinterpret_cast<void *>(&SampleCapture::GetSize),
    &SampleCapture::CreateInstance,
    0,
    reinterpret_cast<void *>(&SampleCapture::Process),
    sChannelMaps,
    sParameterDescRunTime,
    sEventDescRunTime,
    0, 0,
    GUID,
    4, 0, ATTRIBUTE_MAX, 2, 0, 0, 0
};

PlugInDescRunTime *SampleCapture::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

// ARTIST 0x82B9FC00
u32 SampleCapture::GetSize(PlugInConfig *pPlugInConfig)
{
    return sizeof(SampleCapture) + 6 * MAX_RESAMPLE_HISTORY * sizeof(f32);
}

// ARTIST 0x82B9FC08
bool SampleCapture::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    SampleCapture *pThis = static_cast<SampleCapture *>(pPlugIn);
    Initialize(pThis, reinterpret_cast<uintptr_t>(pThis->mAttribute) - reinterpret_cast<uintptr_t>(pThis));

    pThis->mAttribute[ATTRIBUTE_ISRECORDING].f32 = 0.0f;
    pThis->mTimerAdded = 0;
    pThis->mpBuf = 0;
    pThis->mNumBytesBuffered = 0;
    pThis->mCallback = 0;
    pThis->mHistoryBufferOffset = static_cast<u16>(
        ((reinterpret_cast<uintptr_t>(pThis + 1) + 7) & ~7) - reinterpret_cast<uintptr_t>(pThis));
    XMemSet(pThis->GetHistoryBuffer(), 0, 6 * MAX_RESAMPLE_HISTORY * sizeof(f32));

    return true;
}

// ARTIST 0x82B9FC80
void SampleCapture::ReleaseEvent()
{
    Command command;
    command.pObject = this;
    StopHandler(&command);

    if (mpBuf)
        GetSystem()->Free(mpBuf, 0);
}

// ARTIST 0x82BA3E18
void SampleCapture::EventEvent(int event, void *pParameterBuffer)
{
    System *pSystem = GetSystem();

    if (event == EVENT_START)
    {
        // The queued record: the command, its whole size, then the caller's parameters.
        int size = sizeof(Command) + sizeof(int) + sizeof(StartParams);
        Command *pCommand = pSystem->GetCommandSlot(size);
        int *pSize = reinterpret_cast<int *>(pCommand + 1);
        pCommand->handler = &SampleCapture::StartHandler;
        pCommand->pObject = this;
        *pSize = size;
        std::memcpy(pSize + 1, pParameterBuffer, sizeof(StartParams));
    }
    else if (event == EVENT_STOP)
    {
        pSystem->SetHandler(&SampleCapture::StopHandler, this);
    }
}

// ARTIST 0x82B9FCD0
int SampleCapture::StartHandler(Command *pCommand)
{
    SampleCapture *pThis = static_cast<SampleCapture *>(pCommand->pObject);
    int *pSize = reinterpret_cast<int *>(pCommand + 1);
    StartParams *pParams = reinterpret_cast<StartParams *>(pSize + 1);

    if (pThis->mCallback)
        goto abort;

    pThis->mTimerAdded = 0;
    pThis->mNumBytesBuffered = 0;
    pThis->mSamplingRate = pParams->samplingRate;
    pThis->mSamplingFormat = static_cast<u32>(pParams->samplingFormat);
    pThis->mNumChannels = static_cast<u32>(pParams->numChannels);
    pThis->mCallback = pParams->callback;
    pThis->mUserData = pParams->userData;

    if (pThis->mSamplingFormat == FORMAT_16BIT_INT_LE)
        pThis->mSizeOfSample = sizeof(s16);

    // The most samples one mixer frame can give at the capture rate.
    {
        f32 resampledSamples = pThis->mSamplingRate * static_cast<f32>(Mixer::KU_FRAME_SIZE);
        resampledSamples /= 48000.0f;
        resampledSamples = static_cast<f32>(ceil(resampledSamples));
        pThis->mNumResampledSamples = static_cast<u32>(resampledSamples);
    }
    pThis->mSizeOfBuffer = (pThis->mSizeOfSample * pThis->mNumChannels * pThis->mNumResampledSamples + 15) & ~15;
    pThis->mpBuf = static_cast<s16 *>(pThis->GetSystem()->Alloc(
        pThis->mSizeOfBuffer, "rw::audio::core::SampleCapture::mpBuf", 16, 0));
    if (pThis->mpBuf == 0)
        return 0;

    pThis->mIncr16_16 = 0;
    pThis->mAcc16_16 = 0;
    pThis->mCurrentHistorySamples = 0;
    pThis->mTargetHistorySamples = 2;
    pThis->mRequestedResampleRatio = -1.0f;

    if (!pThis->GetSystem()->mTimerManager.AddTimer(
            &pThis->mTimerHandle, &SampleCapture::RwacTimerClient, pThis, "SampleCapture",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
    {
        pThis->mAttribute[ATTRIBUTE_ISRECORDING].f32 = 1.0f;
        pThis->mTimerAdded = 1;
    }

abort:
    return *pSize;
}

// ARTIST 0x82B9B328
int SampleCapture::StopHandler(Command *pCommand)
{
    SampleCapture *pThis = static_cast<SampleCapture *>(pCommand->pObject);

    if (pThis->mCallback == 0)
        goto abort;

    pThis->mCallback = 0;
    if (pThis->mTimerAdded)
    {
        System::RemoveTimer(pThis->GetSystem(), &pThis->mTimerHandle);
        pThis->mTimerAdded = 0;
    }
    pThis->mAttribute[ATTRIBUTE_ISRECORDING].f32 = 0.0f;

abort:
    return sizeof(Command);
}

// ARTIST 0x82B9B398
void SampleCapture::RwacTimerClient(void *pContext, f32 timeToNextCall)
{
    SampleCapture *pThis = static_cast<SampleCapture *>(pContext);
    u32 numBytes = pThis->mNumBytesBuffered;

    if (numBytes == 0)
    {
        XMemSet(pThis->mpBuf, 0, pThis->mSizeOfBuffer);
        numBytes = pThis->mSizeOfBuffer;
    }

    pThis->mCallback(pThis->mpBuf, numBytes, pThis->mUserData);
    pThis->mNumBytesBuffered = 0;
}

// ARTIST 0x82B9B3F8
void SampleCapture::SetResampleIncrement(f32 resampleRatio)
{
    f32 scaled = resampleRatio * 65536.0f;
    int increment;
    if (!(scaled < 0.0f))
        increment = static_cast<int>(scaled + 0.5f);
    else
        increment = static_cast<int>(scaled - 0.5f);

    if (increment > (MAX_RESAMPLE_RATIO << 16))
        increment = MAX_RESAMPLE_RATIO << 16;

    mRequestedResampleRatio = resampleRatio;
    mIncr16_16 = increment;
}

// ARTIST 0x82B9B458
u32 SampleCapture::GetOutputSamples(u32 totalInputSamples)
{
    int usableSamples = totalInputSamples - mTargetHistorySamples + 1;
    if (usableSamples <= 0)
        return 0;

    if (mIncr16_16 == 0)
        return MAX_OUTPUTSIZE;

    return ((static_cast<u32>(usableSamples) << 16) - mAcc16_16 - 1) / mIncr16_16;
}

// ARTIST 0x82B9B4A0: the two-tap resampling kernel, eight output samples at a time and then one at a time. It advances the
// whole and fractional read positions. The rounded 1/65536 scale is 1.5258e-05f (ARTIST 0x821565B0).
static void LinearInterpolate(u32 frames, f32 *__restrict pSrc, f32 *__restrict pDst, u32 *pAccWhole, u32 *pAccFrac, u32 inc)
{
    // The caller hands over whole input samples and a fraction in the top half of its word.
    u32 whole = *pAccWhole;
    u32 frac = *pAccFrac >> 16;

    const u32 incrementor1 = inc + inc;
    const u32 incrementor2 = incrementor1 + inc;
    const u32 incrementor3 = incrementor2 + inc;
    const u32 incrementor4 = incrementor3 + inc;
    const u32 incrementor5 = incrementor4 + inc;
    const u32 incrementor6 = incrementor5 + inc;
    const u32 incrementor7 = incrementor6 + inc;

    const f32 *const pEnd = pDst + (frames & 0xFFF8);
    const f32 *const pUnalignedEnd = pDst + frames;

    // Eight samples a pass (0x82B9B50C..0x82B9B71C), then one by one.
    while (pDst < pEnd)
    {
        const u32 acc1 = frac + inc;
        const u32 acc2 = frac + incrementor1;
        const u32 acc3 = frac + incrementor2;
        const u32 acc4 = frac + incrementor3;
        const u32 acc5 = frac + incrementor4;
        const u32 acc6 = frac + incrementor5;
        const u32 acc7 = frac + incrementor6;

        const u32 whole0 = whole;
        const u32 whole1 = whole + (acc1 >> 16);
        const u32 whole2 = whole + (acc2 >> 16);
        const u32 whole3 = whole + (acc3 >> 16);
        const u32 whole4 = whole + (acc4 >> 16);
        const u32 whole5 = whole + (acc5 >> 16);
        const u32 whole6 = whole + (acc6 >> 16);
        const u32 whole7 = whole + (acc7 >> 16);

        const u32 frac0 = frac;
        const u32 frac1 = acc1 & 0xFFFF;
        const u32 frac2 = acc2 & 0xFFFF;
        const u32 frac3 = acc3 & 0xFFFF;
        const u32 frac4 = acc4 & 0xFFFF;
        const u32 frac5 = acc5 & 0xFFFF;
        const u32 frac6 = acc6 & 0xFFFF;
        const u32 frac7 = acc7 & 0xFFFF;

        const f32 current0 = pSrc[whole0];
        const f32 next0 = pSrc[whole0 + 1];
        const f32 current1 = pSrc[whole1];
        const f32 next1 = pSrc[whole1 + 1];
        const f32 current2 = pSrc[whole2];
        const f32 next2 = pSrc[whole2 + 1];
        const f32 current3 = pSrc[whole3];
        const f32 next3 = pSrc[whole3 + 1];
        const f32 current4 = pSrc[whole4];
        const f32 next4 = pSrc[whole4 + 1];
        const f32 current5 = pSrc[whole5];
        const f32 next5 = pSrc[whole5 + 1];
        const f32 current6 = pSrc[whole6];
        const f32 next6 = pSrc[whole6 + 1];
        const f32 current7 = pSrc[whole7];
        const f32 next7 = pSrc[whole7 + 1];

        const f32 phase0 = static_cast<f32>(frac0) * 1.5258e-05f;
        const f32 phase1 = static_cast<f32>(frac1) * 1.5258e-05f;
        const f32 phase2 = static_cast<f32>(frac2) * 1.5258e-05f;
        const f32 phase3 = static_cast<f32>(frac3) * 1.5258e-05f;
        const f32 phase4 = static_cast<f32>(frac4) * 1.5258e-05f;
        const f32 phase5 = static_cast<f32>(frac5) * 1.5258e-05f;
        const f32 phase6 = static_cast<f32>(frac6) * 1.5258e-05f;
        const f32 phase7 = static_cast<f32>(frac7) * 1.5258e-05f;

        pDst[0] = (next0 - current0) * phase0 + current0;
        pDst[1] = (next1 - current1) * phase1 + current1;
        pDst[2] = (next2 - current2) * phase2 + current2;
        pDst[3] = (next3 - current3) * phase3 + current3;
        pDst[4] = (next4 - current4) * phase4 + current4;
        pDst[5] = (next5 - current5) * phase5 + current5;
        pDst[6] = (next6 - current6) * phase6 + current6;
        pDst[7] = (next7 - current7) * phase7 + current7;

        frac += incrementor7;
        whole += frac >> 16;
        frac &= 0xFFFF;
        pDst += 8;
    }

    while (pDst < pUnalignedEnd)
    {
        const f32 current = pSrc[whole];
        const f32 next = pSrc[whole + 1];
        const f32 phase = static_cast<f32>(frac) * 1.5258e-05f;
        *pDst++ = (next - current) * phase + current;
        frac += inc;
        whole += frac >> 16;
        frac &= 0xFFFF;
    }

    *pAccFrac = frac << 16;
    *pAccWhole = whole;
}

// ARTIST 0x82BA5820
BufferStatus SampleCapture::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    SampleCapture *pThis = static_cast<SampleCapture *>(pPlugIn);

    if (pThis->mCallback == 0)
        return BUFFERSTATUS_AVAILABLE;

    StackMemoryHandle rechannelHandle = { 0, 0 };
    StackMemoryHandle scratchHandle = { 0, 0 };
    StackMemoryHandle resampledHandle = { 0, 0 };
    StackMemoryHandle interleavedHandle;
    f32 *pSrcPointers[6];

    SampleBuffer *pSrc = pMixer->mpSrcBuffer;
    f32 sampleRate = pMixer->mpFormat->mfSampleRate;
    u32 numInputChannels = pThis->GetOutputChannels();
    u32 numSamples = Mixer::KU_FRAME_SIZE;
    u32 numChannels = pThis->mNumChannels;

    for (u32 channel = 0; channel < numInputChannels; channel++)
        pSrcPointers[channel] = pSrc->LockChannel(channel);
    // UnlockChannel is empty (X360 audio PDB); the loop leaves two of the compiler's temporaries before 0x82BA5998.
    for (u32 channel = 0; channel < numInputChannels; channel++)
        pSrc->UnlockChannel(channel);

    if (numInputChannels != numChannels)
    {
        f32 *pDstPointers[6];
        pThis->GetSystem()->GetStackAllocator()->Alloc(
            &rechannelHandle, numChannels * Mixer::KU_FRAME_SIZE * sizeof(f32));

        for (u32 channel = 0; channel < numChannels; channel++)
            pDstPointers[channel] = static_cast<f32 *>(rechannelHandle.pMem) + channel * Mixer::KU_FRAME_SIZE;

        ReChannelGainWrite(pDstPointers, pSrcPointers, 1.0f, numChannels, numInputChannels, Mixer::KU_FRAME_SIZE);
        for (u32 channel = 0; channel < numChannels; channel++)
            pSrcPointers[channel] = pDstPointers[channel];
    }

    if (sampleRate != pThis->mSamplingRate)
    {
        f32 *pDstPointers[6];
        f32 resampleRatio = sampleRate / pThis->mSamplingRate;
        if (pThis->mRequestedResampleRatio != resampleRatio)
            pThis->SetResampleIncrement(resampleRatio);

        u32 totalInputSamples = Mixer::KU_FRAME_SIZE + pThis->mCurrentHistorySamples;
        pThis->GetSystem()->GetStackAllocator()->Alloc(
            &scratchHandle, (Mixer::KU_FRAME_SIZE + MAX_RESAMPLE_HISTORY) * sizeof(f32));
        pThis->GetSystem()->GetStackAllocator()->Alloc(
            &resampledHandle, pThis->mNumChannels * pThis->mNumResampledSamples * sizeof(f32));

        for (u32 channel = 0; channel < numChannels; channel++)
            pDstPointers[channel] = static_cast<f32 *>(resampledHandle.pMem) + channel * pThis->mNumResampledSamples;

        f32 *pHistoryBuffer = pThis->GetHistoryBuffer();
        f32 *__restrict pScratch = static_cast<f32 *>(scratchHandle.pMem);
        numSamples = pThis->GetOutputSamples(totalInputSamples);

        u32 accFrac = 0;
        u32 remainingSamples = 0;
        for (u32 channel = 0; channel < numChannels; channel++)
        {
            for (u32 i = 0; i < pThis->mCurrentHistorySamples; i++)
                pScratch[i] = pHistoryBuffer[channel * MAX_RESAMPLE_HISTORY + i];

            f32 *__restrict pSrcData = pSrcPointers[channel];
            f32 *__restrict pDst = pDstPointers[channel];
            XMemCpy(pScratch + pThis->mCurrentHistorySamples, pSrcData, Mixer::KU_FRAME_SIZE * sizeof(f32));

            u32 accWhole = 0;
            accFrac = pThis->mAcc16_16 << 16;
            LinearInterpolate(numSamples, pScratch, pDst, &accWhole, &accFrac, pThis->mIncr16_16);

            remainingSamples = totalInputSamples - accWhole;
            for (u32 i = 0; i < remainingSamples; i++)
                pHistoryBuffer[channel * MAX_RESAMPLE_HISTORY + i] = pScratch[accWhole + i];
        }

        pThis->mCurrentHistorySamples = static_cast<u8>(remainingSamples);
        pThis->mAcc16_16 = accFrac >> 16;

        for (u32 channel = 0; channel < numChannels; channel++)
            pSrcPointers[channel] = pDstPointers[channel];
    }

    u32 numBytes = pThis->mSizeOfSample * numChannels * numSamples;
    pThis->GetSystem()->GetStackAllocator()->Alloc(&interleavedHandle, numBytes);
    if (!interleavedHandle.pMem)
        goto abort;

    if (pThis->mSamplingFormat == FORMAT_16BIT_INT_LE)
    {
        for (u32 channel = 0; channel < numChannels; channel++)
        {
            f32 *pSrcData = pSrcPointers[channel];
            s16 *pDst = static_cast<s16 *>(interleavedHandle.pMem) + channel;
            for (u32 i = 0; i < numSamples; i++)
            {
                f32 sample = pSrcData[i];
                if (sample > 1.0f)
                    sample = 1.0f;
                else if (sample < -1.0f)
                    sample = -1.0f;

                s16 temp = static_cast<s16>(sample * 32767.0f);
                ENDIAN::PutUL(pDst[i * numChannels], temp);
            }
        }
    }

    pThis->mNumBytesBuffered = numBytes;
    if (numBytes > pThis->mSizeOfBuffer)
        pThis->mNumBytesBuffered = pThis->mSizeOfBuffer;

    XMemCpy(pThis->mpBuf, interleavedHandle.pMem, pThis->mNumBytesBuffered);
    pThis->GetSystem()->GetStackAllocator()->Free(&interleavedHandle);

abort:
    if (resampledHandle.pMem)
        pThis->GetSystem()->GetStackAllocator()->Free(&resampledHandle);
    if (scratchHandle.pMem)
        pThis->GetSystem()->GetStackAllocator()->Free(&scratchHandle);
    if (rechannelHandle.pMem)
        pThis->GetSystem()->GetStackAllocator()->Free(&rechannelHandle);

    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
