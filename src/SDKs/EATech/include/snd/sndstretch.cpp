#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndpacket.h"
#include "SDKs/EATech/include/snd/sndsys.h"
#include "rw/audio/core/PlugIn.h"
#include <cstring>

using rw::audio::core::System;

// The time-stretch filter (the audio MAP's SFILTER_timestretch family, the X360 audio PDB's TIMESTRETCHSTATE; sndtypes.h).
// A voice's playing sample carries a side-band stream (psideband) that tells how to retime it: windows of windowsize
// frames are either copied as they are or cross-faded against a shifted copy of themselves (the sideband byte chooses
// the shift), and the running difference between the wanted and the produced length (sampleerror) picks which. The
// PDB lists crossfade, determineaction, applyaction and transferframes as the file's local functions and stretch and
// stretchframesneeded as its globals; no debug information covers the library, so the shapes below follow the bytes.
extern "C" s32 SNDI_getb(void* apData, s32 aiSize);

int SFILTER_timestretch(void* apState, s32 aiOutputFrames, void* apSourcePassed, void* apDestPassed, s32 aiRequester);

// ARTIST 0x82B7BF98 (the X360 audio PDB's crossfade: src1, src2, dest, windowsize, delta). Blend a window: with a
// positive delta the weight of the shifted copy rises from 0.0 over the window, otherwise it falls from 1.0 (the
// constants 0x82001CC0, 0x82001C98 and -1.0 at 0x820037C8); the first windowsize - |delta| frames mix src1 with
// itself shifted by |delta|, the last |delta| frames src1's tail with src2.
static void crossfade(f32* apSource1, f32* apSource2, f32* apDest, s32 aiWindowSize, s32 aiDelta)
{
    s32 liShift;
    f32 lfWeight;
    f32 lfStep;
    if (aiDelta > 0)
    {
        liShift = aiDelta;
        lfWeight = 1.0f;
        lfStep = -1.0f / static_cast<f32>(aiWindowSize);
    }
    else
    {
        lfWeight = 0.0f;
        lfStep = 1.0f / static_cast<f32>(aiWindowSize);
        liShift = -aiDelta;
    }
    s32 i;
    for (i = liShift; i < aiWindowSize; ++i)
    {
        apDest[i - liShift] = apSource1[i - liShift] * (1.0f - lfWeight) + apSource1[i] * lfWeight;
        lfWeight += lfStep;
    }
    for (i = 0; i < liShift; ++i)
    {
        apDest[aiWindowSize - liShift + i] =
            apSource1[aiWindowSize - liShift + i] * (1.0f - lfWeight) + apSource2[i] * lfWeight;
        lfWeight += lfStep;
    }
}

// ARTIST 0x82B7C0A0 (the X360 audio PDB's determineaction: windowsize, stretchratio, ppsideband, sampleerror). Read the
// shift candidate from the side band (half a window plus the byte), score "no action" and "shift" by how close they keep
// the running error to zero (the constants 1.0 at 0x82001C98 and 2.0 at 0x82001D9C), take the better one, store its
// error, advance the side band (one byte for no action, two for a shift) and return the shift (negative when the
// ratio is below one, the window is then used twice).
static s32 determineaction(s32 aiWindowSize, f32 afStretchRatio, u8** appSideband, f32* apSampleError)
{
    s32 liDelta = aiWindowSize / 2 + **appSideband;
    f32 lfKeepError;
    f32 lfShiftError;
    if (afStretchRatio < 1.0f)
    {
        lfKeepError = (*apSampleError + static_cast<f32>(aiWindowSize)) - static_cast<f32>(aiWindowSize) * afStretchRatio;
        lfShiftError = (static_cast<f32>(aiWindowSize * 2 - liDelta) + *apSampleError)
                       - (static_cast<f32>(aiWindowSize) * afStretchRatio) * 2.0f;
        if ((lfKeepError >= 0.0f ? lfKeepError : -lfKeepError) < (lfShiftError >= 0.0f ? lfShiftError : -lfShiftError))
        {
            *apSampleError = lfKeepError;
            liDelta = 0;
            *appSideband += 1;
        }
        else
        {
            *apSampleError = lfShiftError;
            liDelta = -liDelta;
            *appSideband += 2;
        }
    }
    else
    {
        lfKeepError = (*apSampleError + static_cast<f32>(aiWindowSize)) - static_cast<f32>(aiWindowSize) * afStretchRatio;
        lfShiftError = (static_cast<f32>(liDelta + aiWindowSize) + *apSampleError)
                       - static_cast<f32>(aiWindowSize) * afStretchRatio;
        if ((lfKeepError >= 0.0f ? lfKeepError : -lfKeepError) < (lfShiftError >= 0.0f ? lfShiftError : -lfShiftError))
        {
            *apSampleError = lfKeepError;
            liDelta = 0;
            *appSideband += 1;
        }
        else
        {
            *apSampleError = lfShiftError;
            *appSideband += 1;
        }
    }
    return liDelta;
}

// ARTIST 0x82B7C1B0 (the X360 audio PDB's applyaction: ts, ppsampledata, delta). Build the next output window from the
// two windows at hand (the kept input window and the next one, or the next two from the stream) as the action says:
// copy the first, cross-fade into a shifted copy (delta > 0: the shifted part is appended after the first delta
// frames; delta < 0: the window is repeated through the fade, then continues from the second window), and move the
// stream cursor past what was used.
static void applyaction(TIMESTRETCHSTATE* apState, f32** appSampleData, s32 aiDelta)
{
    f32* lpFirst;
    f32* lpSecond;
    if (apState->inputsamples > 0)
    {
        lpSecond = *appSampleData;
        lpFirst = apState->input;
    }
    else
    {
        lpFirst = *appSampleData;
        lpSecond = lpFirst + apState->windowsize;
    }
    if (aiDelta == 0)
    {
        std::memcpy(apState->output, lpFirst, apState->windowsize * sizeof(f32));
        apState->framesleft -= apState->windowsize;
        apState->outputsamples = apState->windowsize;
        *appSampleData = lpSecond;
    }
    else if (aiDelta > 0)
    {
        std::memcpy(apState->output, lpFirst, aiDelta * sizeof(f32));
        crossfade(lpFirst, lpSecond, &apState->output[aiDelta], apState->windowsize, aiDelta);
        apState->framesleft -= apState->windowsize;
        apState->outputsamples = apState->windowsize + aiDelta;
        *appSampleData = lpSecond;
    }
    else
    {
        crossfade(lpFirst, lpSecond, apState->output, apState->windowsize, aiDelta);
        std::memcpy(&apState->output[apState->windowsize], lpSecond - aiDelta,
                    (apState->windowsize + aiDelta) * sizeof(f32));
        apState->framesleft -= apState->windowsize * 2;
        apState->outputsamples = apState->windowsize * 2 + aiDelta;
        *appSampleData = lpSecond + apState->windowsize;
    }
    apState->inputsamples = 0;
    apState->outputstart = 0;
}

// ARTIST 0x82B7C2E8 (the X360 audio PDB's stretchframesneeded: ptsstate, outputframes and the locals psideband and
// sampleerror). How many input frames the filter must pull to produce outputframes: walk the windows the side band
// will choose (determineaction on copies of the side-band cursor and the error) until enough output is counted.
int stretchframesneeded(void* apState, s32 aiOutputFrames)
{
    TIMESTRETCHSTATE* lpState = static_cast<TIMESTRETCHSTATE*>(apState);
    s32 liDelta = 0;
    if (aiOutputFrames > lpState->outputsamples)
    {
        aiOutputFrames -= lpState->outputsamples;
        f32 sampleerror = lpState->sampleerror;
        u8* psideband = lpState->psideband;
        s32 liNeeded = 0;
        s32 liFramesLeft = lpState->framesleft;
        while (aiOutputFrames > 0)
        {
            if (liFramesLeft < lpState->windowsize)
                break;
            if (liFramesLeft < lpState->windowsize * 2)
                liDelta = 0;
            else
                liDelta = determineaction(lpState->windowsize, lpState->stretchratio, &psideband, &sampleerror);
            s32 liConsumed;
            s32 liProduced;
            if (liDelta >= 0)
            {
                liConsumed = lpState->windowsize;
                liProduced = lpState->windowsize + liDelta;
            }
            else
            {
                liConsumed = lpState->windowsize * 2;
                liProduced = lpState->windowsize * 2 + liDelta;
            }
            liNeeded += liConsumed;
            liFramesLeft -= liConsumed;
            if (aiOutputFrames <= liProduced)
            {
                aiOutputFrames = 0;
                break;
            }
            aiOutputFrames -= liProduced;
        }
        if (liDelta > 0)
            liNeeded += lpState->windowsize;
        if (aiOutputFrames > 0)
        {
            if (aiOutputFrames > liFramesLeft)
                liNeeded += liFramesLeft;
            else
                liNeeded += aiOutputFrames;
        }
        if (liNeeded <= lpState->inputsamples)
            liDelta = 0;
        else
            liDelta = liNeeded - lpState->inputsamples;
    }
    return liDelta;
}

// The X360 audio PDB's transferframes (ts, poutputframes, ppoutputdata): move as many of the produced output frames
// as are wanted to the caller's buffer.
static s32 transferframes(TIMESTRETCHSTATE* apState, s32* apOutputFrames, f32** appOutputData)
{
    f32* lpSource = &apState->output[apState->outputstart];
    s32 liCount = apState->outputsamples;
    if (*apOutputFrames <= liCount)
        liCount = *apOutputFrames;
    std::memcpy(*appOutputData, lpSource, liCount * sizeof(f32));
    apState->outputstart = apState->outputstart + liCount;
    apState->outputsamples -= liCount;
    *apOutputFrames -= liCount;
    *appOutputData += liCount;
    return liCount;
}

// ARTIST 0x82B7C3E0 (the X360 audio PDB's stretch: ptsstate, outputframes, psampledata, poutputdata). Produce
// outputframes frames: first the ones left over from the last window, then one action per window while the stream
// has two windows left, then whatever remains of the stream unstretched. Returns the frames produced.
int stretch(void* apState, s32 aiOutputFrames, f32* apSampleData, f32* apOutputData)
{
    TIMESTRETCHSTATE* lpState = static_cast<TIMESTRETCHSTATE*>(apState);
    s32 liProduced = transferframes(lpState, &aiOutputFrames, &apOutputData);
    if (aiOutputFrames == 0)
        return liProduced;
    s32 liAction = 0;
    while (aiOutputFrames > 0)
    {
        if (lpState->framesleft < lpState->windowsize)
            break;
        if (lpState->framesleft < lpState->windowsize * 2)
            liAction = 0;
        else
            liAction = determineaction(lpState->windowsize, lpState->stretchratio, &lpState->psideband,
                                       &lpState->sampleerror);
        applyaction(lpState, &apSampleData, liAction);
        liProduced += transferframes(lpState, &aiOutputFrames, &apOutputData);
    }
    if (liAction > 0)
    {
        std::memcpy(lpState->input, apSampleData, lpState->windowsize * sizeof(f32));
        lpState->inputsamples = lpState->windowsize;
        apSampleData += lpState->windowsize;
    }
    if (aiOutputFrames > 0)
    {
        s32 liFrames;
        if (aiOutputFrames > lpState->framesleft)
            liFrames = lpState->framesleft;
        else
            liFrames = aiOutputFrames;
        std::memcpy(apOutputData, apSampleData, liFrames * sizeof(f32));
        lpState->framesleft -= liFrames;
        liProduced += liFrames;
    }
    return liProduced;
}

// ARTIST 0x82B7C580 (the X360 audio PDB's parameters pstate, outputframes, psrcpassed, pdstpassed). The filter this
// state installs (SFILTER_timestretchinit): with the stream used up it only passes through to the next filter (200 frames
// at 0x82B7C5B8); otherwise it asks the next filter for the input frames stretchframesneeded counts (into the filter's
// local source buffer when the caller's is too small: ReallocBuf, 4 bytes a frame, rounded up to 64 frames) and
// stretches them into the caller's buffer, clearing what the stream could not fill. The packet stream's own count of
// frames in flight caps the request (0x82B7C5E8..0x82B7C610).
int SFILTER_timestretch(void* apState, s32 aiOutputFrames, void* apSourcePassed, void* apDestPassed, s32 aiRequester)
{
    TIMESTRETCHSTATE* lpState = static_cast<TIMESTRETCHSTATE*>(apState);
    f32* lpSource = static_cast<f32*>(apSourcePassed);
    f32* lpDest = static_cast<f32*>(apDestPassed);
    if (lpState->framesleft == 0)
        return lpState->sfn.pfnnext->filterfn(lpState->sfn.pfnnext, 200, lpDest, lpSource, lpState->sfn.requester);

    const s32 liFrames = stretchframesneeded(lpState, aiOutputFrames);
    if (lpState->packetinstancehandle >= 0)
    {
        const SNDPACKETCHAN* lpChan = sndpps.ppc[lpState->packetinstancehandle];
        if (liFrames > static_cast<s32>(lpChan->outstandingframes + lpChan->outstandingplatformframes))
            return 0;
    }
    if (liFrames > 0)
    {
        if (liFrames * 4 > lpState->staticPingPongBufSize)
        {
            // ReallocBuf takes the buffer as void** (the X360 audio PDB: buffer, curSize, newMinSize, sizeofDataType); ARTIST
            // passes the address of plocalsrc (+0x1828) and of srcBufSize (+0x182C) at 0x82B7C638 / 0x82B7C64C.
            if (lpState->srcBufSize < (liFrames & ~0x3F) + 0x40)
                Snd9::Util::ReallocBuf(reinterpret_cast<void**>(&lpState->plocalsrc), &lpState->srcBufSize,
                                       (liFrames & ~0x3F) + 0x40, 4);
            lpSource = lpState->plocalsrc + 2;
        }
        const s32 liResult = lpState->sfn.pfnnext->filterfn(lpState->sfn.pfnnext, liFrames, lpDest, lpSource,
                                                            lpState->sfn.requester);
        if (liResult <= 0)
            return liResult;
    }
    const s32 liStretched = stretch(lpState, aiOutputFrames, lpSource, lpDest);
    if (liStretched < aiOutputFrames)
        std::memset(lpDest + liStretched, 0, (aiOutputFrames - liStretched) * sizeof(f32));
    return aiOutputFrames;
}

// ARTIST 0x82B7C6C8. Free the local source buffer the filter grew (ReallocBuf, SFILTER_timestretch).
void SFILTER_timestretchrestore(void* apState)
{
    TIMESTRETCHSTATE* lpState = static_cast<TIMESTRETCHSTATE*>(apState);
    if (lpState->plocalsrc)
    {
        SNDMEMI_free(lpState->plocalsrc);
        lpState->plocalsrc = 0;
        lpState->srcBufSize = 0;
    }
}

// ARTIST 0x82B7C718 (the X360 audio PDB's parameters ptss, psideband, voice). Install the filter and its restore, find
// the packet channel of the voice (its master voice when it is a leg), and read the side band: the ratio starts at
// one with no error, the window is twice the byte at +1, and the frames left are the four bytes at +2.
int SFILTER_timestretchinit(TIMESTRETCHSTATE* apState, u8* apSideband, s32 aiVoice)
{
    apState->sfn.filterfn = SFILTER_timestretch;
    apState->sfn.restorefn = SFILTER_timestretchrestore;
    if (aiVoice >= 0)
        apState->packetinstancehandle = SNDPKTPLAYI_voicetopackethandle(SNDDRV_getmastervoice(aiVoice));
    else
        apState->packetinstancehandle = -1;
    apState->psideband = apSideband + 6;
    apState->stretchratio = 1.0f;  // 0x82001C98
    apState->sampleerror = 0.0f;   // 0x82001CC0
    apState->windowsize = apSideband[1] << 1;
    apState->framesleft = SNDI_getb(apSideband + 2, 4);
    apState->inputsamples = 0;
    apState->outputsamples = 0;
    apState->outputstart = 0;
    apState->plocalsrc = 0;
    apState->srcBufSize = 0;
    apState->staticPingPongBufSize = 0x20BC;
    return 0;
}
