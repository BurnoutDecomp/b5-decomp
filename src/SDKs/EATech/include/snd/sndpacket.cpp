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

// ARTIST 0x82B7E290. The caller supplies the header and the trailing ring entries.
extern "C" s32 SNDPKTPLAY_create(void (*apPacketReleased)(void*, void*), void (*apFramesReleased)(s32, s32, void*),
                                 void* apContext, void* apBuffer, s32 aiBufferBytes)
{
    System::GetInstance()->Lock();
    const s32 liLimit = sndgs.sso.set.maxstreams;
    for (s32 i = 0; i < liLimit; ++i)
    {
        if (sndpps.ppc[i])
            continue;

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
    System::GetInstance()->Unlock();
    return -9;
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
    const s32 liLimit = sndgs.sso.set.maxstreams;
    for (s32 i = 0; i < liLimit; ++i)
    {
        if (sndpps.ppc[i] && SNDVOICEI_get(sndpps.ppc[i]->shandle) == aiVoice)
            return i;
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

s32 Snd9::Packet::FindVoiceHandle(s32 aiVoice)
{
    const s32 liParent = sndgs.chan[aiVoice].masterchan;
    return SNDPKTPLAYI_voicetopackethandle(liParent == -1 ? aiVoice : liParent);
}

// ARTIST 0x82B74190. Packet release and frame accounting use separate ring cursors.
extern "C" void* SNDPKTPLAYI_get(s32 aiHandle, s32 aiChannel, s32* apFrames, s32* apContinuation)
{
    SNDPACKETCHAN& lrChan = *sndpps.ppc[aiHandle];
    s32 liRelease = 1;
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

    SNDPACKETENTRY& lrEntry = lrChan.pe[lrChan.playpacket[aiChannel]];
    *apFrames = lrEntry.numframes;
    *apContinuation = lrEntry.continuation;
    ++lrChan.playpacket[aiChannel];
    ++lrChan.numPacketsProcessed[aiChannel];
    s32 liRead = 1;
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
        lrChan.outstandingframes -= lrEntry.numframes;
        lrChan.outstandingplatformframes += lrEntry.numframes;
    }
    if (lrChan.playpacket[aiChannel] >= lrChan.maxpackets)
        lrChan.playpacket[aiChannel] = 0;
    --lrChan.outstandingpackets[aiChannel];

    void* lpSamples = lrEntry.psamples[aiChannel];
    // An entry with no sample pointer returns the all-ones pointer: ARTIST 0x82B7437C (li r3, -1 when r3 is null).
    return lpSamples ? lpSamples : reinterpret_cast<void*>(~uintptr_t(0));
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
            System::GetInstance()->Free(lpChan->ptsdata[i], 0);
    }
    return 0;
}
