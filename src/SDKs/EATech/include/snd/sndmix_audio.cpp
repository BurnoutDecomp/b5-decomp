// ARTIST 82B7F300: split the caller buffers into 512-sample mixer slices.
#include "SDKs/EATech/include/snd/sndmix.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "rw/audio/core/PlugIn.h"
#include <cstring>

using rw::audio::core::System;

extern "C" void MIX_audioslice(f32** appChannels, s32 aiSampleCount);
extern "C" void MIXI_stop(s32 aiVoice);

extern "C" void MIX_audio(f32* const* appChannels, s32 aiSampleCount)
{
    f32* lapChannels[6];
    const u8 lucCount = sndmix.mc.outputchannels;
    if (lucCount)
        std::memcpy(lapChannels, appChannels, sizeof(f32*) * lucCount);
    for (; aiSampleCount > 0; aiSampleCount -= 512)
    {
        const s32 liCount = aiSampleCount > 512 ? 512 : aiSampleCount;
        MIX_audioslice(lapChannels, liCount);
        for (s32 i = 0; i < sndmix.mc.outputchannels; ++i)
            lapChannels[i] += 512;
    }
}

// ARTIST 82B7B510: decay the previous final sample into sixteen outputs.
extern "C" void MIXI_interpolateto0(f32* apTail,f32* apDest)
{
    static const f32 kWeight[16] = {
        0.9411764740943909f, 0.8823529481887817f, 0.8235294222831726f, 0.7647058963775635f,
        0.7058823704719543f, 0.6470588445663452f, 0.5882353186607361f, 0.5294117927551270f,
        0.4705882370471954f, 0.4117647111415863f, 0.3529411852359772f, 0.2941176593303680f,
        0.2352941185235977f, 0.1764705926179886f, 0.1176470592617989f, 0.0588235296308994f
    };
    for (s32 i=0;i<16;++i) apDest[i]=*apTail*kWeight[i]+apDest[i];
    *apTail=0.0f;
}
// ARTIST 82B7B6C0: 16-sample transition between previous and new gains.
extern "C" void MIXI_interpolatemix(f32 afOld,f32 afNew,const f32* apSource,f32* apDest)
{
    const f32 lfStep=(afNew-afOld)*0.0588235296308994f;
    for (s32 i=0;i<16;++i)
        apDest[i]=(lfStep*static_cast<f32>(i+1)+afOld)*apSource[i]+apDest[i];
}
// ARTIST 82B7B8B0: ramp the initial 16 samples and retain the new gains.
extern "C" s32 SNDMIXI_volramp(SNDMIXVOICE* apVoice)
{
    SFILTERNODE* lpFilter=apVoice->filterhead;
    const s32 liCount=lpFilter->filterfn(lpFilter,16,sndmix.ptempbuf[0],sndmix.ptempbuf[1],0);
    if (liCount<=0)
    {
        for (s32 i=0;i<Snd9::gMaxFxBuses;++i)
            apVoice->wetbusgainprev[i]=apVoice->wetbusgain[i];
        for (s32 i=0;i<sndmix.mc.outputchannels;++i)
            apVoice->drybusgainprev[i]=apVoice->drybusgain[i];
        return 0;
    }
    apVoice->lastmixed=sndmix.ptempbuf[1][15];
    for (s32 i=0;i<Snd9::gMaxFxBuses;++i)
    {
        if (!sndmix.wetbusactive[i]) continue;
        const f32 lfOld=apVoice->wetbusgainprev[i], lfNew=apVoice->wetbusgain[i];
        if (lfOld!=lfNew) {
            MIXI_interpolatemix(lfOld,lfNew,sndmix.ptempbuf[1],sndfx.inbuf[i]);
            apVoice->wetbusgainprev[i]=apVoice->wetbusgain[i];
        } else if (lfNew!=0.0f) sndmix.mix(16,lfNew,sndmix.ptempbuf[1],sndfx.inbuf[i]);
    }
    for (s32 i=0;i<sndmix.mc.outputchannels;++i)
    {
        const f32 lfOld=apVoice->drybusgainprev[i], lfNew=apVoice->drybusgain[i];
        if (lfOld!=lfNew) {
            MIXI_interpolatemix(lfOld,lfNew,sndmix.ptempbuf[1],sndmix.pmixbuf[i]);
            apVoice->drybusgainprev[i]=apVoice->drybusgain[i];
        } else if (lfNew!=0.0f) sndmix.mix(16,lfNew,sndmix.ptempbuf[1],sndmix.pmixbuf[i]);
    }
    return 16;
}
// ARTIST 82B7BBB8 (the audio MAP: ?MIX_play@@YAXH@Z): start a voice: nothing mixed yet, the previous gains equal the
// targets (no ramp on the first slice), and the voice active (status 2).
extern "C" void MIX_play(s32 aiVoice)
{
    SNDMIXVOICE& lrVoice=sndmix.smv[aiVoice];
    lrVoice.lastmixed=0.0f; // 0x82001CC0
    lrVoice.gainchanged=0;
    for (s32 i=0;i<Snd9::gMaxFxBuses;++i)
        lrVoice.wetbusgainprev[i]=lrVoice.wetbusgain[i];
    for (s32 i=0;i<sndmix.mc.outputchannels;++i)
        lrVoice.drybusgainprev[i]=lrVoice.drybusgain[i];
    lrVoice.status=2;
}
// ARTIST 82B7BC58: preserve tail samples and release the actual filter chain.
extern "C" void MIX_stop(s32 aiVoice)
{
    SNDMIXVOICE& lrVoice=sndmix.smv[aiVoice];
    for (s32 i=0;i<Snd9::gMaxFxBuses;++i)
        sndmix.stoppedvoiceaccwet[i]=lrVoice.wetbusgainprev[i]*lrVoice.lastmixed+sndmix.stoppedvoiceaccwet[i];
    for (s32 i=0;i<sndmix.mc.outputchannels;++i)
        sndmix.stoppedvoiceaccdry[i]=lrVoice.drybusgainprev[i]*lrVoice.lastmixed+sndmix.stoppedvoiceaccdry[i];
    do {
        SFILTERNODE* lpFilter=lrVoice.filterhead;
        if (lpFilter->restorefn) lpFilter->restorefn(lpFilter);
        lpFilter=lrVoice.filterhead;
        SFILTERNODE* lpNext=lpFilter->pfnnext;
        System::GetInstance()->Free(lpFilter,0);
        lrVoice.filterhead=lpNext;
    } while (lrVoice.filterhead);
    lrVoice.status=0;
}
extern "C" void MIXI_stop(s32 aiVoice)
{
    MIX_stop(aiVoice);
    sndmix.mc.chanovercallback(aiVoice);
}
// ARTIST 82B7EFC8: clear, ramp, filter, mix and scale one native slice.
extern "C" void MIX_audioslice(f32** appChannels,s32 aiSampleCount)
{
    for (s32 i=0;i<Snd9::gMaxFxBuses;++i)
        if (sndmix.wetbusactive[i] && sndmix.stoppedvoiceaccwet[i]!=0.0f)
            MIXI_interpolateto0(&sndmix.stoppedvoiceaccwet[i],sndfx.inbuf[i]);
    for (s32 i=0;i<sndmix.mc.outputchannels;++i) {
        std::memset(sndmix.pmixbuf[i],0,4*aiSampleCount);
        if (sndmix.stoppedvoiceaccdry[i]!=0.0f) MIXI_interpolateto0(&sndmix.stoppedvoiceaccdry[i],sndmix.pmixbuf[i]);
    }
    for (s32 i=0;i<sndmix.mc.inputchannels;++i) {
        SNDMIXVOICE& lrVoice=sndmix.smv[i];
        if (lrVoice.status!=2) continue;
        s32 liOffset=0;
        if (lrVoice.gainchanged) { liOffset=SNDMIXI_volramp(&lrVoice); lrVoice.gainchanged=0; }
        const s32 liRemaining=aiSampleCount-liOffset;
        if (!liRemaining) continue;
        SFILTERNODE* lpFilter=lrVoice.filterhead;
        const s32 liProduced=lpFilter->filterfn(lpFilter,liRemaining,sndmix.ptempbuf[0],sndmix.ptempbuf[1],0);
        if (liProduced<0) { MIXI_stop(i); continue; }
        if (!liProduced) continue;
        lrVoice.lastmixed=sndmix.ptempbuf[1][liProduced-1];
        for (s32 j=0;j<sndmix.mc.outputchannels;++j)
            if (lrVoice.drybusgain[j]!=0.0f)
                sndmix.mix(liProduced,lrVoice.drybusgain[j],sndmix.ptempbuf[1],sndmix.pmixbuf[j]+liOffset);
        for (s32 j=0;j<Snd9::gMaxFxBuses;++j)
            if (sndmix.wetbusactive[j] && lrVoice.wetbusgain[j]!=0.0f) {
                sndmix.mix(liProduced,lrVoice.wetbusgain[j],sndmix.ptempbuf[1],sndfx.inbuf[j]+liOffset);
                sndfx.timeout=0;
            }
    }
    if (sndmix.fxadd) sndmix.fxadd(aiSampleCount);
    for (s32 i=0;i<sndmix.mc.outputchannels;++i)
        std::memcpy(appChannels[i],sndmix.pmixbuf[i],4*aiSampleCount);
    for (s32 i=0;i<sndmix.mc.outputchannels;++i)
        for (s32 j=0;j<aiSampleCount;++j) appChannels[i][j]*=0.000030499999411404133f;
}
