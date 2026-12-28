// =====================================================================================
// rw::audio::core::VuMeter
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The X360 audio PDB gives the class, the names
// and the line table (vumeter.cpp:37-395) the statements below follow.
// =====================================================================================

#include "rw/audio/core/plugins/VuMeter.h"

#include "rw/audio/core/TimerManager.h"

#include <cstddef>
#include <math.h>
#include <new>

namespace rw
{
namespace audio
{
namespace core
{

u32 VuMeter::GetSize(PlugInConfig *)
{
    return sizeof(VuMeter);
}

// 0x82B9D158. The meter's six positions are fixed; the source channels land on them by layout.
void VuMeter::UpdateAttributes()
{
    if (GetOutputChannels() == 1)
    {
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_CENTER].f32 = mMaxPeakLevel[0];
        mAttribute[ATTRIBUTE_GETPEAK_CENTER].f32 = mPeakLevel[0];
        mAttribute[ATTRIBUTE_GETRMS_CENTER].f32 = mRMSLevel[0];
    }
    else if (GetOutputChannels() == 2)
    {
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_FRONTLEFT].f32 = mMaxPeakLevel[0];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_FRONTRIGHT].f32 = mMaxPeakLevel[1];

        mAttribute[ATTRIBUTE_GETPEAK_FRONTLEFT].f32 = mPeakLevel[0];
        mAttribute[ATTRIBUTE_GETPEAK_FRONTRIGHT].f32 = mPeakLevel[1];

        mAttribute[ATTRIBUTE_GETRMS_FRONTLEFT].f32 = mRMSLevel[0];
        mAttribute[ATTRIBUTE_GETRMS_FRONTRIGHT].f32 = mRMSLevel[1];
    }
    else if (GetOutputChannels() == 4)
    {
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_FRONTLEFT].f32 = mMaxPeakLevel[0];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_FRONTRIGHT].f32 = mMaxPeakLevel[1];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_REARLEFT].f32 = mMaxPeakLevel[2];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_REARRIGHT].f32 = mMaxPeakLevel[3];

        mAttribute[ATTRIBUTE_GETPEAK_FRONTLEFT].f32 = mPeakLevel[0];
        mAttribute[ATTRIBUTE_GETPEAK_FRONTRIGHT].f32 = mPeakLevel[1];
        mAttribute[ATTRIBUTE_GETPEAK_REARLEFT].f32 = mPeakLevel[2];
        mAttribute[ATTRIBUTE_GETPEAK_REARRIGHT].f32 = mPeakLevel[3];

        mAttribute[ATTRIBUTE_GETRMS_FRONTLEFT].f32 = mRMSLevel[0];
        mAttribute[ATTRIBUTE_GETRMS_FRONTRIGHT].f32 = mRMSLevel[1];
        mAttribute[ATTRIBUTE_GETRMS_REARLEFT].f32 = mRMSLevel[2];
        mAttribute[ATTRIBUTE_GETRMS_REARRIGHT].f32 = mRMSLevel[3];
    }
    else
    {
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_FRONTLEFT].f32 = mMaxPeakLevel[0];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_CENTER].f32 = mMaxPeakLevel[1];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_FRONTRIGHT].f32 = mMaxPeakLevel[2];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_REARLEFT].f32 = mMaxPeakLevel[3];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_REARRIGHT].f32 = mMaxPeakLevel[4];
        mAttribute[ATTRIBUTE_GETLARGESTPEAK_LFE].f32 = mMaxPeakLevel[5];

        mAttribute[ATTRIBUTE_GETPEAK_FRONTLEFT].f32 = mPeakLevel[0];
        mAttribute[ATTRIBUTE_GETPEAK_CENTER].f32 = mPeakLevel[1];
        mAttribute[ATTRIBUTE_GETPEAK_FRONTRIGHT].f32 = mPeakLevel[2];
        mAttribute[ATTRIBUTE_GETPEAK_REARLEFT].f32 = mPeakLevel[3];
        mAttribute[ATTRIBUTE_GETPEAK_REARRIGHT].f32 = mPeakLevel[4];
        mAttribute[ATTRIBUTE_GETPEAK_LFE].f32 = mPeakLevel[5];

        mAttribute[ATTRIBUTE_GETRMS_FRONTLEFT].f32 = mRMSLevel[0];
        mAttribute[ATTRIBUTE_GETRMS_CENTER].f32 = mRMSLevel[1];
        mAttribute[ATTRIBUTE_GETRMS_FRONTRIGHT].f32 = mRMSLevel[2];
        mAttribute[ATTRIBUTE_GETRMS_REARLEFT].f32 = mRMSLevel[3];
        mAttribute[ATTRIBUTE_GETRMS_REARRIGHT].f32 = mRMSLevel[4];
        mAttribute[ATTRIBUTE_GETRMS_LFE].f32 = mRMSLevel[5];
    }
}

// 0x82BA0FB0. Four samples a time while the block has room for them, one at a time otherwise.
void VuMeter::UpdateRunningPeakandRMS(SampleBuffer *pSrcSampleBuffer, int inputNumSamples)
{
    const u32 numChannels = GetOutputChannels();
    u32 curBlockSamples = 0;

    for (u32 channel = 0; channel < numChannels; channel++)
    {
        const f32 *pSrc = pSrcSampleBuffer->LockChannel(channel);
        curBlockSamples = mCurBlockSamples;
        const f32 *pEnd = pSrc + inputNumSamples;

        while (pSrc < pEnd)
        {
            const u32 samplesLeft = pEnd - pSrc;
            u32 samplesToDo = mBlockSamples - curBlockSamples;
            if (samplesToDo > samplesLeft)
                samplesToDo = samplesLeft;
            samplesToDo &= ~3;

            if (samplesToDo)
            {
                for (u32 i = 0; i < samplesToDo; i += 4)
                {
                    const f32 sample0 = pSrc[0] > 0.0f ? pSrc[0] : pSrc[0] * -1.0f;
                    const f32 sample1 = pSrc[1] > 0.0f ? pSrc[1] : pSrc[1] * -1.0f;
                    const f32 sample2 = pSrc[2] > 0.0f ? pSrc[2] : pSrc[2] * -1.0f;
                    const f32 sample3 = pSrc[3] > 0.0f ? pSrc[3] : pSrc[3] * -1.0f;

                    if (mPeakCollected[channel] < sample0)
                        mPeakCollected[channel] = sample0;
                    if (mPeakCollected[channel] < sample1)
                        mPeakCollected[channel] = sample1;
                    if (mPeakCollected[channel] < sample2)
                        mPeakCollected[channel] = sample2;
                    if (mPeakCollected[channel] < sample3)
                        mPeakCollected[channel] = sample3;

                    if (mMaxPeakLevel[channel] < mPeakCollected[channel])
                        mMaxPeakLevel[channel] = mPeakCollected[channel];

                    mRMSCollected[channel] += pSrc[0] * pSrc[0];
                    mRMSCollected[channel] += pSrc[1] * pSrc[1];
                    mRMSCollected[channel] += pSrc[2] * pSrc[2];
                    mRMSCollected[channel] += pSrc[3] * pSrc[3];

                    pSrc += 4;
                    curBlockSamples += 4;
                }
            }
            else
            {
                const f32 sample = pSrc[0] > 0.0f ? pSrc[0] : pSrc[0] * -1.0f;

                if (mPeakCollected[channel] < sample)
                    mPeakCollected[channel] = sample;
                if (mMaxPeakLevel[channel] < sample)
                    mMaxPeakLevel[channel] = sample;

                mRMSCollected[channel] += pSrc[0] * pSrc[0];

                pSrc++;
                curBlockSamples++;
            }

            if (curBlockSamples >= mBlockSamples)
            {
                mPeakLevel[channel] = mPeakCollected[channel];
                mRMSLevel[channel] = sqrtf(mRMSCollected[channel] / static_cast<f32>(mBlockSamples));
                mRMSCollected[channel] = 0.0f;
                mPeakCollected[channel] = 0.0f;
                curBlockSamples = 0;
            }
        }
    }

    mCurBlockSamples = static_cast<u16>(curBlockSamples);
}

void VuMeter::ResetFunc()
{
    for (int i = 0; i < ATTRIBUTE_MAX; i++)
        mAttribute[i].f32 = 0.0f;

    mMaxPeakLevel[0] = mPeakLevel[0] = mRMSLevel[0] = 0.0f;
    mMaxPeakLevel[1] = mPeakLevel[1] = mRMSLevel[1] = 0.0f;
    mMaxPeakLevel[2] = mPeakLevel[2] = mRMSLevel[2] = 0.0f;
    mMaxPeakLevel[3] = mPeakLevel[3] = mRMSLevel[3] = 0.0f;
    mMaxPeakLevel[4] = mPeakLevel[4] = mRMSLevel[4] = 0.0f;
    mMaxPeakLevel[5] = mPeakLevel[5] = mRMSLevel[5] = 0.0f;
}

inline void VuMeter::ResetNonMaxAttributes()
{
    mAttribute[ATTRIBUTE_GETRMS_FRONTLEFT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETRMS_CENTER].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETRMS_FRONTRIGHT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETRMS_REARLEFT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETRMS_REARRIGHT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETRMS_LFE].f32 = 0.0f;

    mAttribute[ATTRIBUTE_GETPEAK_FRONTLEFT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETPEAK_CENTER].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETPEAK_FRONTRIGHT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETPEAK_REARLEFT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETPEAK_REARRIGHT].f32 = 0.0f;
    mAttribute[ATTRIBUTE_GETPEAK_LFE].f32 = 0.0f;
}

bool VuMeter::CreateInstance(PlugIn *pPlugIn, void *)
{
    VuMeter *pThis = static_cast<VuMeter *>(pPlugIn);
    Initialize<VuMeter>(pThis, reinterpret_cast<uintptr_t>(pThis->mAttribute) - reinterpret_cast<uintptr_t>(pThis));

    pThis->mBlockSamples = 479;
    pThis->mTimerAdded = false;
    for (int i = 0; i < ATTRIBUTE_MAX; i++)
        pThis->mAttribute[i].f32 = 0.0f;

    pThis->mUpdateAvailable = false;
    pThis->ResetFunc();
    pThis->mCurBlockSamples = 0;
    for (int i = 0; i < MAX_CHANNELS; i++)
    {
        pThis->mRMSCollected[i] = 0.0f;
        pThis->mPeakCollected[i] = 0.0f;
    }

    if (pThis->GetSystem()->mTimerManager.AddTimer(
            &pThis->mTimerHandle, &VuMeter::RwacTimerClient, pThis, "VuMeter",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
        goto abort;

    pThis->mTimerAdded = true;
    return true;

abort:
    return false;
}

void VuMeter::ReleaseEvent()
{
    if (mTimerAdded == 1)
        System::RemoveTimer(GetSystem(), &mTimerHandle);
}

void VuMeter::RwacTimerClient(void *pContext, f32)
{
    VuMeter *pThis = static_cast<VuMeter *>(pContext);
    if (pThis->mBlockSamples == 0)
        pThis->mBlockSamples = 479;

    if (pThis->mUpdateAvailable)
        pThis->mUpdateAvailable = false;
    else
        pThis->ResetNonMaxAttributes();
}

int VuMeter::ResetHandler(Command *pCommand)
{
    VuMeter *pThis = static_cast<VuMeter *>(pCommand->pObject);
    pThis->ResetFunc();
    return sizeof(Command);
}

void VuMeter::EventEvent(int, void *)
{
    Command *pCommand = GetSystem()->GetCommandSlot(sizeof(Command));
    pCommand->handler = &VuMeter::ResetHandler;
    pCommand->pObject = this;
}

BufferStatus VuMeter::Process(PlugIn *pPlugIn, Mixer *pMixer, bool)
{
    VuMeter *pThis = static_cast<VuMeter *>(pPlugIn);
    pThis->UpdateRunningPeakandRMS(pMixer->mpSrcBuffer, Mixer::KU_FRAME_SIZE);
    pThis->UpdateAttributes();
    pThis->mUpdateAvailable = true;
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
