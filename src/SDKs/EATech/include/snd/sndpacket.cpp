#include "SDKs/EATech/include/snd/sndpacket.h"

#include "SDKs/EATech/include/snd/sndcontrol.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndsys.h"
#include "rw/audio/core/PlugIn.h"
#include <cstddef>

using rw::audio::core::System;

// The packet player's state (sndtypes.h): the callback queue and the packet channel table. The audio MAP's public
// `sndpps`; its members sit at ARTIST 0x83277910 (callbackindex), 0x83277914 (spcb) and 0x83277C14 (ppc).
SNDPACKETSTATE sndpps;

// The X360 audio PDB compiles this function; ARTIST keeps no copy, its callers fold it (aiffPlayMem 0x82B83160 and its sisters).
extern "C" s32 SNDPKTPLAY_overhead(s32 aiMaxPackets)
{
    return aiMaxPackets * sizeof(SNDPACKETENTRY) + sizeof(SNDPACKETCHAN);
}

// ARTIST 0x82B7E290. The caller supplies the header and the trailing ring entries.
extern "C" s32 SNDPKTPLAY_create(void (*apPacketReleased)(void*, void*), void (*apFramesReleased)(s32, s32, void*),
                                 void* apContext, void* apBuffer, s32 aiBufferBytes)
{
    System::GetInstance()->Lock();
    s32 i;
    for (i = 0; i < sndgs.sso.set.maxstreams; ++i)
    {
        if (!sndpps.ppc[i])
            goto found; // the PDB's lines put the failure return (222, 225) before this block (230..247); ARTIST 0x82B7E2E8
    }
    System::GetInstance()->Unlock();
    return -9;

found:
    SNDPACKETCHAN* lpChan = static_cast<SNDPACKETCHAN*>(apBuffer);
    lpChan->preleasefunc = apPacketReleased;
    lpChan->pframesfunc = apFramesReleased;
    lpChan->pclientdata = apContext;
    lpChan->maxpackets = static_cast<s16>((aiBufferBytes - sizeof(SNDPACKETCHAN)) / sizeof(SNDPACKETENTRY));
    lpChan->shandle = -1;
    sndpps.ppc[i] = lpChan;
    System::GetInstance()->Unlock();
    return i;
}

// ARTIST 0x82B7E350 (the audio MAP: ?SNDPKTPLAY_destroy@@YAHH@Z, the counterpart of SNDPKTPLAY_create). Drop the
// channel's slot in the packet table under the system lock; the caller's buffer holds the channel and stays the
// caller's to free (the players free it with the rest of their state).
extern "C" s32 SNDPKTPLAY_destroy(s32 aiHandle)
{
    System::GetInstance()->Lock();
    sndpps.ppc[aiHandle] = 0;
    System::GetInstance()->Unlock();
    return 0;
}

// ARTIST 0x82B74068.
extern "C" s32 SNDPKTPLAY_submit(s32 aiHandle, SNDPACKET* apPacket)
{
    SNDPACKETCHAN& lrChan = *sndpps.ppc[aiHandle];
    for (s32 i = 0; i < lrChan.sampleformat.channels; ++i)
    {
        if (lrChan.outstandingpackets[i] >= lrChan.maxpackets - 1)
            return -13;
    }

    SNDPACKETENTRY& lrEntry = lrChan.pe[lrChan.submitpacket];
    lrEntry.numframes = apPacket->numframes;
    lrEntry.continuation = apPacket->continuation;
    lrEntry.handle = lrChan.lastpackethandle;
    for (s32 i = 0; i < lrChan.sampleformat.channels; ++i)
    {
        lrEntry.psamples[i] = apPacket->psamples[i];
        ++lrChan.outstandingpackets[i];
    }
    lrChan.outstandingframes += apPacket->numframes;
    const s32 liHandle = lrChan.lastpackethandle++;
    ++lrChan.submitpacket;
    if (lrChan.submitpacket >= lrChan.maxpackets)
        lrChan.submitpacket = 0;
    return liHandle;
}

// ARTIST 0x82B73F90.
extern "C" s32 SNDPKTPLAYI_voicetopackethandle(s32 aiVoice)
{
    for (s32 i = 0; i < sndgs.sso.set.maxstreams; ++i)
    {
        SNDPACKETCHAN* lpChan = sndpps.ppc[i];
        if (lpChan)
        {
            if (SNDVOICEI_get(lpChan->shandle) == aiVoice)
                return i;
        }
    }
    return -1;
}

// ARTIST 0x82B74010 (the audio MAP: ?SNDPKTPLAYI_gethighchannel@@YAHHH@Z). The index, among the first aiCount legs of
// the voice, of the one holding the highest voice number; -1 when there are none.
extern "C" s32 SNDPKTPLAYI_gethighchannel(s32 aiVoice, s32 aiCount)
{
    s32 liHighVoice = -1;
    s32 liHighIndex = -1;
    for (s32 i = 0; i < aiCount; ++i)
    {
        if (sndgs.chan[aiVoice].voices[i] > liHighVoice)
        {
            liHighVoice = sndgs.chan[aiVoice].voices[i];
            liHighIndex = i;
        }
    }
    return liHighIndex;
}

// ARTIST 0x82B74190. Packet release and frame accounting use separate ring cursors.
extern "C" void* SNDPKTPLAYI_get(s32 aiHandle, s32 aiChannel, s32* apFrames, s32* apContinuation)
{
    SNDPACKETCHAN& lrChan = *sndpps.ppc[aiHandle];
    s32 liRelease = 1;
    s32 liRead = 1;
    for (s32 i = 0; i < lrChan.sampleformat.channels; ++i)
    {
        if (lrChan.numPacketsProcessed[i] <= lrChan.masterReleasePacket)
            liRelease = 0;
    }
    if (liRelease)
    {
        // No DWARF exists for this library. ARTIST forms the entry's address (lha 0x44, slwi 5, add: 0x82B741F4 ..
        // 0x82B74204) before it tests preleasefunc.
        SNDPACKETENTRY* lpReleased = &lrChan.pe[lrChan.releasepacket];
        if (lrChan.preleasefunc)
        {
            SNDIPACKETCALLBACK& lrCallback = sndpps.spcb[sndpps.callbackindex];
            lrCallback.type = 1;
            lrCallback.chan = static_cast<u16>(aiHandle);
            lrCallback.u.psamples = lpReleased->psamples[0];
            ++sndpps.callbackindex;
        }
        ++lrChan.releasepacket;
        ++lrChan.masterReleasePacket;
        if (lrChan.releasepacket >= lrChan.maxpackets)
            lrChan.releasepacket = 0;
    }

    if (!lrChan.outstandingpackets[aiChannel])
        return 0;

    SNDPACKETENTRY* lpEntry = &lrChan.pe[lrChan.playpacket[aiChannel]];
    *apFrames = lpEntry->numframes;
    *apContinuation = lpEntry->continuation;
    ++lrChan.playpacket[aiChannel];
    ++lrChan.numPacketsProcessed[aiChannel];
    s32 i = 0;
    do
    {
        if (lrChan.numPacketsProcessed[i] <= lrChan.masterCurrentPacket)
            liRead = 0;
        ++i;
    } while (liRead == 1 && i < lrChan.sampleformat.channels);
    if (liRead)
    {
        ++lrChan.masterCurrentPacket;
        lrChan.outstandingframes -= lpEntry->numframes;
        lrChan.outstandingplatformframes += lpEntry->numframes;
    }
    if (lrChan.playpacket[aiChannel] >= lrChan.maxpackets)
        lrChan.playpacket[aiChannel] = 0;
    --lrChan.outstandingpackets[aiChannel];

    // An entry with no sample pointer returns the all-ones pointer: ARTIST 0x82B7437C (li r3, -1 when r3 is null).
    if (!lpEntry->psamples[aiChannel])
        return reinterpret_cast<void*>(~uintptr_t(0));
    return lpEntry->psamples[aiChannel];
}

// ARTIST 0x82B74388.
extern "C" void SNDPKTPLAYI_freeframes(s32 aiHandle, s32 aiChannel, s32 aiFrames)
{
    SNDPACKETCHAN& lrChan = *sndpps.ppc[aiHandle];
    if (aiChannel == lrChan.masterpacketchan)
    {
        lrChan.outstandingplatformframes -= aiFrames;
        if (lrChan.pframesfunc)
        {
            SNDIPACKETCALLBACK& lrCallback = sndpps.spcb[sndpps.callbackindex];
            lrCallback.type = 0;
            lrCallback.chan = static_cast<u16>(aiHandle);
            lrCallback.u.frames = aiFrames;
            ++sndpps.callbackindex;
        }
    }
}

// ARTIST 0x82B743F8.
extern "C" void SNDPKTPLAYI_flushcallbackdata()
{
    for (s32 i = 0; i < sndpps.callbackindex; ++i)
    {
        const SNDIPACKETCALLBACK& lrCallback = sndpps.spcb[i];
        const SNDPACKETCHAN& lrChan = *sndpps.ppc[lrCallback.chan];
        if (!lrCallback.type)
            lrChan.pframesfunc(lrCallback.chan, lrCallback.u.frames, lrChan.pclientdata);
        else
            lrChan.preleasefunc(lrCallback.u.psamples, lrChan.pclientdata);
    }
    sndpps.callbackindex = 0;
}

// ARTIST 0x82B80010 (the audio MAP: ?SNDPKTPLAY_stop@@YAHH@Z). Stop the voice, deliver the callbacks still queued,
// release the channel's voice and free each time-stretch buffer the stream holds.
extern "C" s32 SNDPKTPLAY_stop(s32 aiHandle)
{
    SNDPACKETCHAN* lpChan = sndpps.ppc[aiHandle];
    SNDstop(lpChan->shandle);
    SNDPKTPLAYI_flushcallbackdata();
    lpChan->shandle = -1;
    for (s32 i = 0; i < lpChan->sampleformat.channels; ++i)
    {
        if (lpChan->ptsdata[i])
            SNDMEMI_free(lpChan->ptsdata[i]);
    }
    return 0;
}

// ARTIST 0x82B82210 (the audio MAP: ?SNDPKTPLAY_start@@YAHHPAUSNDSAMPLEFORMAT@@PAUSNDSAMPLEATTR@@PAUSNDPLAYOPTS@@@Z; the X360
// audio PDB's parameters packetinstancehandle, pssf, pssa, pspo and the local `shandle`). Start the packet stream of a
// channel: reset its counters and per-leg state, allocate the mixer voices (one per leg, priority 101, from the main-CPU
// range), set the voice records up from the sample format, attributes and play options, and start the platform play.
// A failed platform start frees the voices and allocates again; no free voice ends the call with -9. No debug
// information covers the library; the shape follows the bytes.
extern "C" s32 SNDPKTPLAY_start(s32 aiPacketInstanceHandle, SNDSAMPLEFORMAT* apFormat, SNDSAMPLEATTR* apAttr,
                                SNDPLAYOPTS* apOptions)
{
    s32 shandle;
    if (apOptions->timemult > 0x2000)
        apOptions->timemult = 0x2000;
    else if (apOptions->timemult < 0x800)
        apOptions->timemult = 0x800;

    const s32 liChannels = apFormat->channels;
    SNDPACKETCHAN* lpChan = sndpps.ppc[aiPacketInstanceHandle];
    lpChan->sampleformat = *apFormat;
    lpChan->lastpackethandle = 0;
    lpChan->outstandingframes = 0;
    lpChan->outstandingplatformframes = 0;
    lpChan->masterCurrentPacket = 0;
    lpChan->masterReleasePacket = 0;
    lpChan->submitpacket = 0;
    lpChan->releasepacket = 0;
    for (s32 i = 0; i < lpChan->sampleformat.channels; ++i)
    {
        lpChan->numPacketsProcessed[i] = 0;
        lpChan->outstandingpackets[i] = 0;
        lpChan->playpacket[i] = 0;
        lpChan->ptsdata[i] = apAttr->ptsdata[i];
    }

    s32 liResult;
    do
    {
        const s32 liVoice = SNDVOICEI_alloc(liChannels, 101, &shandle, 0, sndgs.sso.set.voicesmaincpu);
        if (liVoice < 0)
        {
            lpChan->shandle = -9;
            break;
        }
        lpChan->shandle = shandle;
        lpChan->masterpacketchan = SNDPKTPLAYI_gethighchannel(liVoice, apFormat->channels);

        CHANPUB& lrVoice = sndgs.chan[liVoice];
        lrVoice.sustainend = -1;
        lrVoice.frames = 0;
        lrVoice.samplerate = apFormat->samplerate;
        lrVoice.samplerep = apFormat->samplerep;
        lrVoice.numchan = apFormat->channels;
        if (apFormat->channels == 1)
            lrVoice.azimuth = apOptions->azimuth;
        else
            Snd9::Util::SetDefaultAzimuths(&lrVoice);
        lrVoice.builtinazimuth = 0;
        lrVoice.bhandle = -1;
        lrVoice.initialdetune = apAttr->detune;
        lrVoice.progpitch = apOptions->pitchmult;
        lrVoice.progfxlevel = apOptions->fxlevel0;
        lrVoice.pFxVolume[0].fxLevel = static_cast<f32>(apOptions->fxlevel0) * 0.007874015718698502f; // 0x82156410
        lrVoice.patchkey = 0;
        lrVoice.ismaster = 0;
        lrVoice.ppitchlfo = 0;
        lrVoice.programmedVol = static_cast<f32>(apOptions->vol) * 0.007874015718698502f; // 0x82156410
        for (s32 i = 0; i < apFormat->channels; ++i)
        {
            lrVoice.azimuthOffsets[i] = apAttr->azimuth[i] - sndgs.srcchancfg3d[apFormat->channels - 1][i];
            CHANPUB& lrLeg = sndgs.chan[lrVoice.voices[i]];
            lrLeg.drylevel = apOptions->drylevel;
            lrLeg.builtinvol = apAttr->vol;
            lrLeg.programmedVol = lrVoice.programmedVol;
            lrLeg.pvoltable = 0;
            lrLeg.fadePer100Hz = 0.0f; // 0x82001CC0
            lrLeg.numenvelopes = 1;
            lrLeg.finalvol = lrLeg.programmedVol;
            lrLeg.releaseenvelope = 0;
            lrLeg.curenvelope = 0;
            lrLeg.envvol = 0x7F0000;
            lrLeg.envduration = 0x7FFFFFFF;
            lrLeg.envpertick = 0;
            lrLeg.paenvelope = 0;
            lrLeg.pvollfo = 0;
            if (i == 5)
                lrLeg.isLfe = 1;
            else
                lrLeg.isLfe = 0;
        }
        for (s32 i = 0; i < apFormat->channels; ++i)
        {
            CHANPUB& lrLeg = sndgs.chan[lrVoice.voices[i]];
            lrLeg.azimuth += lrVoice.azimuthOffsets[i];
        }
        lrVoice.detunepitch = 0;
        iSNDcalcpitch(liVoice);
        liResult = SNDPLATFORM_packetplay(liVoice, apOptions->timemult, apOptions->lowpasscutoff,
                                          apOptions->highpasscutoff, apAttr);
        if (liResult < 0)
        {
            for (s32 i = 0; i < liChannels; ++i)
                SNDVOICEI_free(sndgs.chan[liVoice].voices[i]);
            lpChan->shandle = liResult;
        }
    } while (liResult < 0);
    return lpChan->shandle;
}
