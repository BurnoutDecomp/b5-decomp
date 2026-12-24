// =====================================================================================
// rw::audio::core::Snd9Service
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The X360 audio PDB gives the class, the names
// and the line table (snd9.cpp:30-260) the statements below follow.
// =====================================================================================

#include "rw/audio/core/Snd9Service.h"

#include "rw/audio/core/TimerManager.h"
#include "SDKs/EATech/include/snd/sndmix.h"
#include "SDKs/EATech/include/snd/sndpacket.h"
#include "SDKs/EATech/include/snd/sndsys.h"

#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

ChannelMapPair Snd9Service::sChannelMaps[] = {
    { 0, 6 },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

PlugInDescRunTime Snd9Service::sPlugInDescRunTime = {
    "Snd9Service",
    reinterpret_cast<void *>(&Snd9Service::GetSize),
    &Snd9Service::CreateInstance,
    0,
    reinterpret_cast<void *>(&Snd9Service::Process),
    sChannelMaps,
    0, 0, 0, 0,
    GUID,
    4, 0, 0, 0, 0, 0, 0
};

BufferStatus Snd9Service::Process(PlugIn *pPlugIn, Mixer *pMixer, bool)
{
    Snd9Service *pThis = static_cast<Snd9Service *>(pPlugIn);
    SampleBuffer *pDstBuffer = pMixer->mpDstBuffer;

    XMemCpy(pDstBuffer->LockChannel(0), pThis->mpMixBuf[4], MIXBUFSIZE * sizeof(f32));
    XMemCpy(pDstBuffer->LockChannel(1), pThis->mpMixBuf[0], MIXBUFSIZE * sizeof(f32));
    XMemCpy(pDstBuffer->LockChannel(2), pThis->mpMixBuf[1], MIXBUFSIZE * sizeof(f32));
    XMemCpy(pDstBuffer->LockChannel(3), pThis->mpMixBuf[3], MIXBUFSIZE * sizeof(f32));
    XMemCpy(pDstBuffer->LockChannel(4), pThis->mpMixBuf[2], MIXBUFSIZE * sizeof(f32));
    XMemCpy(pDstBuffer->LockChannel(5), pThis->mpMixBuf[5], MIXBUFSIZE * sizeof(f32));

    pMixer->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

PlugInDescRunTime *Snd9Service::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

bool Snd9Service::CreateInstance(PlugIn *pPlugIn, void *)
{
    Snd9Service *pThis = static_cast<Snd9Service *>(pPlugIn);
    new (pThis) Snd9Service;

    pThis->mTimerAdded = false;
    pThis->mpMixBufStart = static_cast<f32 *>(pThis->mpSystemUseGetSystemAccessor->Alloc(
        OUTPUT_CHANNELS * MIXBUFSIZE * sizeof(f32), "rw::audio::core::Snd9Service::mpMixBufStart",
        128, 0));
    if (!pThis->mpMixBufStart)
        return false;

    pThis->mpMixBuf[4] = pThis->mpMixBufStart;
    pThis->mpMixBuf[0] = pThis->mpMixBufStart + MIXBUFSIZE;
    pThis->mpMixBuf[1] = pThis->mpMixBufStart + 2 * MIXBUFSIZE;
    pThis->mpMixBuf[3] = pThis->mpMixBufStart + 3 * MIXBUFSIZE;
    pThis->mpMixBuf[2] = pThis->mpMixBufStart + 4 * MIXBUFSIZE;
    pThis->mpMixBuf[5] = pThis->mpMixBufStart + 5 * MIXBUFSIZE;

    pThis->mSampleRate = 48000.0f;
    pThis->mTimerTick = 0;
    pThis->mTimerSamplesMixed = 0;
    pThis->mSamplesToTimer = 0;

    if (pThis->mpSystemUseGetSystemAccessor->mTimerManager.AddTimer(
            &pThis->mTimerHandle, &Snd9Service::RwacTimerClient, pThis, "Snd9Service",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
        goto abort;

    pThis->mTimerAdded = true;
    return true;

abort:
    return false;
}

void Snd9Service::ReleaseEvent()
{
    if (mTimerAdded == 1)
        System::RemoveTimer(mpSystemUseGetSystemAccessor, &mTimerHandle);

    SNDSYS_restore();

    if (mpMixBufStart)
        System::GetInstance()->Free(mpMixBufStart, 0);
}

// 0x82B9BB98. The Snd9 mixer is rebuilt at the new rate, rounded to the nearest integer.
void Snd9Service::UpdateSnd9SampleRate(f32 sampleRate)
{
    MIXCONFIG mc;

    MIX_destroy();

    mc.inputchannels = sndgs.sso.set.voicesmaincpu;
    mc.outputchannels = sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe;
    int outputRate;
    if (sampleRate >= 0.0f)
        outputRate = static_cast<int>(sampleRate + 0.5f);
    else
        outputRate = static_cast<int>(sampleRate - 0.5f);
    mc.outputrate = outputRate;
    mc.chanovercallback = SNDVOICEI_free;
    mc.outputinterleaved = 0;
    MIX_create(&mc);
}

// 0x82B9BC38. Mixes one frame, running the 100 Hz server each time a tick's samples are used up.
void Snd9Service::RwacTimerClient(void *pContext, f32)
{
    Snd9Service *pThis = static_cast<Snd9Service *>(pContext);
    void *pmixbuf[OUTPUT_CHANNELS] = { pThis->mpMixBuf[0], pThis->mpMixBuf[1], pThis->mpMixBuf[2],
                                       pThis->mpMixBuf[3], pThis->mpMixBuf[4], pThis->mpMixBuf[5] };
    int samplesRequired;

    if (pThis->mSampleRate != 48000.0f)
    {
        pThis->UpdateSnd9SampleRate(48000.0f);
        pThis->mSampleRate = 48000.0f;
        pThis->mTimerTick = 0;
        pThis->mTimerSamplesMixed = 0;
        pThis->mSamplesToTimer = 0;
    }

    SNDSYS_service();

    samplesRequired = MIXBUFSIZE;
    while (samplesRequired > 0)
    {
        if (pThis->mSamplesToTimer <= 0)
        {
            pThis->mTimerTick++;
            SNDSYSI_100hzserver();
            SNDSYSI_variabletimerservice();

            pThis->mSamplesToTimer =
                (pThis->mTimerTick * 48000 / 100 - pThis->mTimerSamplesMixed) & 0x0FFFFFF0 /* 0x82B9BCF8 */;
            pThis->mTimerSamplesMixed += pThis->mSamplesToTimer;
            if (pThis->mTimerTick > 30000)
            {
                pThis->mTimerTick = 0;
                pThis->mTimerSamplesMixed = 0;
            }
        }

        int samples;
        if (pThis->mSamplesToTimer < samplesRequired)
            samples = pThis->mSamplesToTimer;
        else
            samples = samplesRequired;
        samplesRequired -= samples;
        pThis->mSamplesToTimer -= samples;

        MIX_audio(pmixbuf, samples);
        SNDPKTPLAYI_flushcallbackdata();

        for (int i = 0; i < OUTPUT_CHANNELS; i++)
            pmixbuf[i] = static_cast<f32 *>(pmixbuf[i]) + samples;
    }
}

} // namespace core
} // namespace audio
} // namespace rw
