// ARTIST 82B7F300: split the caller buffers into 512-sample mixer slices.
#include "SDKs/EATech/include/snd/sndmix.h"
#include "SDKs/EATech/include/snd/sndcontrol.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndsys.h"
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
// ARTIST 0x82B7BD50 (the audio MAP: ?MIX_setlowpass@@YAXHM@Z). A frequency of 1.0 (the Nyquist fraction, 0x82001C98) or
// more removes the voice's RC low-pass; below it the filter is created on first use (the state is a 0x28-byte
// allocation, priority 40) and set to the frequency as a rounded count of 1/48000 steps: cut-off << 7 over the rate
// << 8 (0xBB8000), and a gain of 256 (unity).
void MIX_setlowpass(s32 aiVoice, f32 afFrequency)
{
    SNDMIXVOICE& lrVoice = sndmix.smv[aiVoice];
    if (afFrequency < 1.0f)
    {
        if (!lrVoice.plps)
        {
            lrVoice.plps = static_cast<LPFRCSTATE*>(
                System::GetInstance()->Alloc(sizeof(LPFRCSTATE), "Mixer Lowpass Filter State", 16, 0));
            lrVoice.plps->sfn.restorefn = 0;
            lrVoice.plps->sfn.priority = 40;
            lrVoice.plps->sfn.requester = 0;
            SFILTER_createLPFRC(lrVoice.plps);
            SFILTER_add(&lrVoice.filterhead, &lrVoice.plps->sfn);
        }
        // 0x820AA808: 48000.0f; the rounding is the library's `x < 0 ? x - 0.5 : x + 0.5` (0x82001DA0 = 0.5).
        s32 laiParams[3];
        laiParams[1] = 0xBB8000;
        f32 lfCutoff = afFrequency * 48000.0f;
        if (lfCutoff >= 0.0f)
            lfCutoff += 0.5f;
        else
            lfCutoff -= 0.5f;
        laiParams[0] = static_cast<s32>(lfCutoff) << 7;
        laiParams[2] = 0x100;
        SFILTER_modifyLPFRC(lrVoice.plps, laiParams);
    }
    else if (lrVoice.plps)
    {
        SFILTER_remove(&lrVoice.filterhead, &lrVoice.plps->sfn);
        System::GetInstance()->Free(lrVoice.plps, 0);
        lrVoice.plps = 0;
    }
}

extern "C" void MIXI_stop(s32 aiVoice)
{
    MIX_stop(aiVoice);
    sndmix.mc.chanovercallback(aiVoice);
}
// ARTIST 0x82B7F3A8 (the audio MAP: ?MIX_sethighpass@@YAXHH@Z). A frequency above zero creates the voice's eight-tap
// FIR high-pass on first use (a 0x58-byte allocation, priority 80) and sets its cut-off: the frequency << 8 over the
// rate << 8 (0xBB8000); zero or less removes the filter.
void MIX_sethighpass(s32 aiVoice, s32 aiFrequency)
{
    SNDMIXVOICE& lrVoice = sndmix.smv[aiVoice];
    if (aiFrequency > 0)
    {
        if (!lrVoice.phps)
        {
            lrVoice.phps = static_cast<HPFSTATE*>(
                System::GetInstance()->Alloc(sizeof(HPFSTATE), "Highpass Filter State", 16, 0));
            lrVoice.phps->sfn.restorefn = 0;
            lrVoice.phps->sfn.priority = 80;
            lrVoice.phps->sfn.requester = 0;
            SFILTER_createHPFFIR8(lrVoice.phps);
            SFILTER_add(&lrVoice.filterhead, &lrVoice.phps->sfn);
        }
        s32 laiParams[2];
        laiParams[0] = aiFrequency << 8;
        laiParams[1] = 0xBB8000;
        SFILTER_modifyHPFFIR8(lrVoice.phps, laiParams);
    }
    else if (lrVoice.phps)
    {
        SFILTER_remove(&lrVoice.filterhead, &lrVoice.phps->sfn);
        System::GetInstance()->Free(lrVoice.phps, 0);
        lrVoice.phps = 0;
    }
}

// ARTIST 0x82B7FA20 (the audio MAP: ?SNDPLATFORM_highpass@@YAXHH@Z; the ledger still holds the address as an export
// hole). Apply the frequency to every leg of the channel.
void SNDPLATFORM_highpass(s32 aiVoice, s32 aiFrequency)
{
    const CHANPUB& lrChannel = sndgs.chan[aiVoice];
    for (s32 i = 0; i < lrChannel.numchan; ++i)
        MIX_sethighpass(lrChannel.voices[i], aiFrequency);
}

// ARTIST 0x82B7FFA0 (the audio MAP: ?SNDCTRL_highpass@@YAHHH@Z). Set the high-pass of every voice of the handle's
// patch-key group.
s32 SNDCTRL_highpass(s32 aiVoiceHandle, s32 aiFrequency)
{
    const s32 liVoice = SNDVOICEI_get(aiVoiceHandle);
    if (liVoice >= 0)
    {
        s32 liCursor = -1;
        while (iSNDpatchkey(liVoice, &liCursor))
            SNDPLATFORM_highpass(liCursor, aiFrequency);
    }
    return liVoice;
}

// ARTIST 0x82B7ED58 (the audio MAP: ?MIX_playinit@@YAXHHHPAX00HHHHHH@Z; the X360 audio PDB's parameters voice, samplerep,
// playtype, psample, ploopstart, ptsdata, numchan, totalframes, sustainstart, sustainend, platformver, requester and the
// local `upip`). Build a mixer voice's filter chain for a new play: the sample decoder (the init function of the
// table cell for the sample's representation and the play type) and, when the sample carries side-band time-stretch
// data, the time-stretch filter after it. No debug information covers the library; the shape follows the bytes.
extern "C" void MIX_playinit(s32 aiVoice, s32 aiSampleRep, s32 aiPlayType, void* apSample, void* apLoopStart,
                             void* apTsData, s32 aiNumChan, s32 aiTotalFrames, s32 aiSustainStart, s32 aiSustainEnd,
                             s32 aiPlatformVer, s32 aiRequester)
{
    SNDMIXVOICE& lrVoice = sndmix.smv[aiVoice];
    UNPACKINITPARAMS upip;
    s32 liFormat = -1;
    s32 liKind = 0;
    lrVoice.filterhead = 0;
    lrVoice.pups = 0;
    lrVoice.prss = 0;
    lrVoice.plps = 0;
    lrVoice.phps = 0;
    lrVoice.ptss = 0;
    upip.unpackgetframe = 0;

    // The row of sndmix.filterunpackinit / filterunpacksize for the sample's representation (the cases ARTIST tests, in its
    // order: 0x82B7EDA8 .. 0x82B7EE14); any other representation keeps -1.
    if (aiSampleRep == 7)
        liFormat = 0;
    else if (aiSampleRep == 10)
        liFormat = 1;
    else if (aiSampleRep == 4)
        liFormat = 2;
    else if (aiSampleRep == 22)
        liFormat = 3;
    else if (aiSampleRep == 16)
        liFormat = 4;
    else if (aiSampleRep == 23)
        liFormat = 5;

    // The column: a looping play with a sustain end (1), a packet stream (2), any other (0).
    if (aiPlayType == 1)
    {
        if (aiSustainEnd > 0)
            liKind = 1;
    }
    else if (aiPlayType == 0)
        liKind = 2;

    if (sndmix.filterunpackinit[liFormat][liKind])
    {
        lrVoice.pups = System::GetInstance()->Alloc(sndmix.filterunpacksize[liFormat][liKind],
                                                    "Mixer Decoder Instance Data", 16, 0);
        upip.psample = apSample;
        upip.ploopstart = apLoopStart;
        upip.numchan = aiNumChan;
        upip.platformver = aiPlatformVer;
        upip.totalframes = aiTotalFrames;
        upip.sustainstart = aiSustainStart;
        upip.sustainend = aiSustainEnd;
        upip.voice = aiVoice;
        upip.cpu = sndgs.cputypes;
        // Every filter state starts with the SFILTERNODE header (sndtypes.h).
        static_cast<SFILTERNODE*>(lrVoice.pups)->restorefn = 0;
        static_cast<SFILTERNODE*>(lrVoice.pups)->priority = 240;
        static_cast<SFILTERNODE*>(lrVoice.pups)->requester = static_cast<u8>(aiRequester);
        sndmix.filterunpackinit[liFormat][liKind](lrVoice.pups, &upip);
        lrVoice.unpackgetframe = upip.unpackgetframe;
        SFILTER_add(&lrVoice.filterhead, static_cast<SFILTERNODE*>(lrVoice.pups));
    }

    if (apTsData)
    {
        if (aiPlayType)
            aiVoice = -1;
        lrVoice.ptss = static_cast<TIMESTRETCHSTATE*>(
            System::GetInstance()->Alloc(sizeof(TIMESTRETCHSTATE), "Mixer Time Stretch Instance Data", 16, 0));
        lrVoice.ptss->sfn.restorefn = 0;
        lrVoice.ptss->sfn.priority = 200;
        lrVoice.ptss->sfn.requester = static_cast<u8>(aiRequester);
        SFILTER_timestretchinit(lrVoice.ptss, static_cast<u8*>(apTsData), aiVoice);
        SFILTER_add(&lrVoice.filterhead, &lrVoice.ptss->sfn);
    }
    lrVoice.status = 1;
}

// ARTIST 0x82B81760 (the audio MAP: ?SNDPLATFORM_packetplay@@YAHHHHHPAUSNDSAMPLEATTR@@@Z; the X360 audio PDB's
// parameters voice, timemult, lowpasscutoff, highpasscutoff, pssa). Start the mixer voice of every leg of a packet
// stream: the packet play type (0) with no sample or loop (the data arrives in packets), each leg's time-stretch
// side band, no sustain range (-1, -1), then the pan, pitch, time multiplier and filters of the channel, then play.
extern "C" s32 SNDPLATFORM_packetplay(s32 aiVoice, s32 aiTimeMult, s32 aiLowPassCutoff, s32 aiHighPassCutoff,
                                      SNDSAMPLEATTR* apAttr)
{
    const CHANPUB& lrChannel = sndgs.chan[aiVoice];
    for (s32 i = 0; i < lrChannel.numchan; ++i)
    {
        MIX_playinit(lrChannel.voices[i], lrChannel.samplerep, 0, 0, 0, apAttr->ptsdata[i], lrChannel.numchan,
                     lrChannel.frames, -1, -1, apAttr->platformver, i);
        Snd9::Hal::SetPan(lrChannel.voices[i]);
    }
    SNDPLATFORM_setpitch(aiVoice);
    SNDPLATFORM_timemult(aiVoice, aiTimeMult);
    SNDPLATFORM_lowpass(aiVoice, aiLowPassCutoff);
    SNDPLATFORM_highpass(aiVoice, aiHighPassCutoff);
    for (s32 i = 0; i < lrChannel.numchan; ++i)
        MIX_play(lrChannel.voices[i]);
    return 0;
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
