#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/CEAXABLKDecf.h"
#include "SDKs/EATech/include/snd/CMTBLKDecf.h"
#include "SDKs/EATech/include/snd/sndpacket.h"
#include "SDKs/EATech/include/snd/sndsys.h"
#include <cstring>

// The per-codec filter states are the X360 audio PDB's UNPACK*STATE structures (sndtypes.h), each starting with the
// SFILTERNODE header the voice's filter chain links.
CGS_STATIC_ASSERT((sizeof(Snd::CMTBLKDecf) == 0xD68), "ARTIST MicroTalk decoder");

// The cursor readers and restore callbacks the SFILTER_unpack* init functions install (the audio MAP lists each one
// as its own global function: ?SFILTER_unpackfgetframe@@YAHPAX@Z, ?SFILTER_unpackmtfrestore@@YAXPAX@Z and so on).
// ARTIST folds identical bodies: 0x82B7B358 (`lwz r3,0x20(r3) ; blr`) serves the f / lf / mtf / mtlf / xalf cursor
// readers, 0x82B7F560 the xaf / xalf / mtlf restores; the plain XA filter's cursor (+0x28) has its own body, 0x82AD5F20,
// and so does the MicroTalk filter's restore, 0x82B7F540 (decoder at +0x28). The X360 audio PDB's UNPACK*STATE
// structures give each offset (sndtypes.h).
int SFILTER_unpackfgetframe(void* apState)
{
    return static_cast<int>(static_cast<UNPACKFSTATE*>(apState)->curframe);
}

int SFILTER_unpacklfgetframe(void* apState)
{
    return static_cast<int>(static_cast<UNPACKLFSTATE*>(apState)->curframe);
}

int SFILTER_unpackgetframemtf(void* apState)
{
    return static_cast<int>(static_cast<UNPACKMTFSTATE*>(apState)->curframe);
}

int SFILTER_unpackgetframemtlf(void* apState)
{
    return static_cast<int>(static_cast<UNPACKMTLFSTATE*>(apState)->curframe);
}

// ARTIST 0x82AD5F20 (8 B).
int SFILTER_unpackgetframexaf(void* apState)
{
    return static_cast<int>(static_cast<UNPACKXAFSTATE*>(apState)->curframe);
}

int SFILTER_unpackgetframexalf(void* apState)
{
    return static_cast<int>(static_cast<UNPACKXALFSTATE*>(apState)->curframe);
}

// ARTIST 0x82B7F540 (32 B).
void SFILTER_unpackmtfrestore(void* apState)
{
    Snd::CMTBLKDecf* lpDecoder = static_cast<UNPACKMTFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        delete lpDecoder;
}

void SFILTER_unpackmtlfrestore(void* apState)
{
    Snd::CMTBLKDecf* lpDecoder = static_cast<UNPACKMTLFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        delete lpDecoder;
}

void SFILTER_unpackxafrestore(void* apState)
{
    Snd::CEAXABLKDecf* lpDecoder = static_cast<UNPACKXAFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        delete lpDecoder;
}

// ARTIST 0x82B7F560 (32 B).
void SFILTER_unpackxalfrestore(void* apState)
{
    Snd::CEAXABLKDecf* lpDecoder = static_cast<UNPACKXALFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        delete lpDecoder;
}

void SFILTER_unpackxapfrestore(void* apState)
{
    Snd::CEAXABLKDecf* lpDecoder = static_cast<UNPACKXAPFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        delete lpDecoder;
}

template <class Filter>
static void ReleaseDecodedFrames(Filter& arFilter)
{
    if (arFilter.prevframesunpacked)
    {
        SNDPKTPLAYI_freeframes(arFilter.packetinstancehandle, arFilter.samplechan, arFilter.prevframesunpacked);
        arFilter.prevframesunpacked = 0;
    }
}

// The nine filter process callbacks. The audio MAP lists them as global C++ functions
// (?SFILTER_unpackf@@YAHPAXH00H@Z and the eight siblings below), the names ARTIST's export carries at these
// addresses. Each init function below stores its callback's address in the filter header, which the comparator
// checks by name.
// ARTIST 0x82B7C808. The PDB declares psample a `char *`; the decoder takes 16-bit samples, so the frame index scales
// by the sample width (the sample array's element type is short).
int SFILTER_unpackf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKFSTATE& lrFilter = *static_cast<UNPACKFSTATE*>(apState);
    f32* lpDest = static_cast<f32*>(apDest);
    const u32 luCursor = lrFilter.curframe;
    const u32 luSampleCount = lrFilter.totalframes;
    if (luCursor >= luSampleCount)
        return -1;

    lrFilter.curframe = luCursor + aiCount;
    if (lrFilter.curframe < luSampleCount)
    {
        // The PDB declares psample a char * and sndmix.decode16 takes short *: the frame index scales by the sample
        // width (ARTIST 0x82B7C850 / 0x82B7C878: slwi r11,r11,1).
        sndmix.decode16(aiCount, reinterpret_cast<s16*>(lrFilter.psample) + luCursor, lpDest);
    }
    else
    {
        const s32 liAvailable = luSampleCount - luCursor;
        // As above (psample is a char *, decode16 takes short *; ARTIST 0x82B7C878).
        sndmix.decode16(liAvailable, reinterpret_cast<s16*>(lrFilter.psample) + luCursor, lpDest);
        std::memset(lpDest + liAvailable, 0, (aiCount - liAvailable) * sizeof(f32));
    }
    return 1;
}

// ARTIST 0x82B7C8F0.
int SFILTER_unpacklf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKLFSTATE& lrFilter = *static_cast<UNPACKLFSTATE*>(apState);
    f32* lpDest = static_cast<f32*>(apDest);
    while (aiCount > 0)
    {
        s32 liCount = lrFilter.sustainend - lrFilter.curframe + 1;
        if (aiCount < liCount)
            liCount = aiCount;
        // As above (psample is a char *, decode16 takes short *; ARTIST 0x82B7C938).
        sndmix.decode16(liCount, reinterpret_cast<s16*>(lrFilter.psample) + lrFilter.curframe, lpDest);
        lpDest += liCount;
        aiCount -= liCount;
        lrFilter.curframe += liCount;
        if (lrFilter.curframe > lrFilter.sustainend)
            lrFilter.curframe = lrFilter.sustainstart;
    }
    return 1;
}

// ARTIST 0x82B7C9F8.
int SFILTER_unpackpf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKPFSTATE& lrFilter = *static_cast<UNPACKPFSTATE*>(apState);
    f32* lpDest = static_cast<f32*>(apDest);
    ReleaseDecodedFrames(lrFilter);
    while (aiCount > 0)
    {
        if (lrFilter.curframe >= lrFilter.totalframes)
        {
            s32 liFrames;
            s32 liContinuation;
            lrFilter.psample = static_cast<char*>(
                SNDPKTPLAYI_get(lrFilter.packetinstancehandle, lrFilter.samplechan, &liFrames, &liContinuation));
            if (!lrFilter.psample)
            {
                if (lrFilter.prevframesunpacked)
                    std::memset(lpDest, 0, aiCount * sizeof(f32));
                break;
            }
            lrFilter.curframe = 0;
            lrFilter.totalframes = liFrames;
        }

        s32 liCount = lrFilter.totalframes - lrFilter.curframe;
        if (aiCount < liCount)
            liCount = aiCount;
        // As above (psample is a char *, decode16 takes short *; ARTIST 0x82B7CA98).
        sndmix.decode16(liCount, reinterpret_cast<s16*>(lrFilter.psample) + lrFilter.curframe, lpDest);
        lrFilter.curframe += liCount;
        lrFilter.prevframesunpacked += liCount;
        aiCount -= liCount;
        lpDest += liCount;
    }
    return lrFilter.prevframesunpacked;
}

// ARTIST 0x82B81178.
int SFILTER_unpackxaf(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKXAFSTATE* pfs = static_cast<UNPACKXAFSTATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    if (pfs->curframe >= pfs->totalframes)
        return -1;

    const int frames = pfs->pDecoder->Decode(&pdst, framestoup);
    int total = frames;
    pfs->curframe += frames;
    pdst += frames;
    if (frames < framestoup)
    {
        framestoup -= frames;
        std::memset(pdst, 0, framestoup * sizeof(float));
        total = frames + framestoup;
    }
    return total;
}

// ARTIST 0x82B812D0.
int SFILTER_unpackxalf(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKXALFSTATE* pfs = static_cast<UNPACKXALFSTATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    int total = 0;
    while (framestoup > 0)
    {
        const int frames = pfs->pDecoder->Decode(&pdst, framestoup);
        framestoup -= frames;
        pfs->curframe += frames;
        total += frames;
        pdst += frames;
        if (frames < framestoup)
        {
            pfs->curframe = pfs->loopstart;
            pfs->pDecoder->Feed(pfs->ploop, (pfs->loopend - pfs->loopstart + 1) * 4, pfs->loopend - pfs->loopstart + 1);
        }
    }
    return total;
}

// ARTIST 0x82B814A0.
int SFILTER_unpackxapf(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKXAPFSTATE* pfs = static_cast<UNPACKXAPFSTATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    int continuation;
    int frames;
    int total = 0;
    if (pfs->prevframesunpacked)
    {
        SNDPKTPLAYI_freeframes(pfs->packetinstancehandle, pfs->samplechan, pfs->prevframesunpacked);
        pfs->prevframesunpacked = 0;
    }
    while (framestoup > 0)
    {
        frames = pfs->pDecoder->Decode(&pdst, framestoup);
        total += frames;
        pdst += frames;
        pfs->curframe += frames;
        pfs->prevframesunpacked += frames;
        if (frames < framestoup)
        {
            framestoup -= frames;
            unsigned char* psample = static_cast<unsigned char*>(SNDPKTPLAYI_get(pfs->packetinstancehandle, pfs->samplechan,
                                                                                 &pfs->totalframes, &continuation));
            pfs->psample = psample;
            if (psample)
            {
                pfs->curframe = 0;
                pfs->pDecoder->Feed(pfs->psample, pfs->totalframes * 4, pfs->totalframes);
            }
            else
            {
                if (framestoup > 0 && pfs->prevframesunpacked)
                    std::memset(pdst, 0, framestoup * sizeof(float));
                framestoup = 0;
            }
        }
        else
        {
            framestoup -= frames;
        }
    }
    return total;
}

// ARTIST 0x82B85480.
int SFILTER_unpackmtf(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKMTFSTATE* pfs = static_cast<UNPACKMTFSTATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    if (pfs->curframe >= pfs->totalframes)
        return -1;

    const int frames = pfs->pDecoder->Decode(&pdst, framestoup);
    pfs->curframe += frames;
    pdst += frames;
    if (frames < framestoup)
        std::memset(pdst, 0, (framestoup - frames) * sizeof(float));
    return 1;
}

// ARTIST 0x82B855D8.
int SFILTER_unpackmtlf(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKMTLFSTATE* pfs = static_cast<UNPACKMTLFSTATE*>(pstate);
    float* ptmpdst = static_cast<float*>(pdstp);
    while (framestoup > 0)
    {
        const int frames = pfs->pDecoder->Decode(&ptmpdst, framestoup);
        framestoup -= frames;
        pfs->curframe += frames;
        ptmpdst += frames;
        if (frames < framestoup)
        {
            Snd::MTFSTATE mts;
            pfs->curframe = pfs->loopstart;
            mts.shiftreg = 0;
            mts.doWholeInit = 1;
            mts.bufframes = 0;
            pfs->pDecoder->SetState(&mts, 0);
            pfs->pDecoder->Feed(pfs->ploop, (pfs->loopend - pfs->loopstart + 1) * 4, pfs->loopend - pfs->loopstart + 1);
        }
    }
    return 1;
}

// ARTIST 0x82B85760.
int SFILTER_unpackmtpf(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKMTPFSTATE* pfs = static_cast<UNPACKMTPFSTATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    int continuation;
    Snd::MTFSTATE mts;
    int total = 0;
    if (pfs->prevframesunpacked)
    {
        SNDPKTPLAYI_freeframes(pfs->packetinstancehandle, pfs->samplechan, pfs->prevframesunpacked);
        pfs->prevframesunpacked = 0;
    }
    while (framestoup > 0)
    {
        const int frames = pfs->pDecoder->Decode(&pdst, framestoup);
        pfs->curframe += frames;
        pfs->prevframesunpacked += frames;
        pdst += frames;
        total += frames;
        if (frames < framestoup)
        {
            framestoup -= frames;
            pfs->psample = static_cast<unsigned char*>(SNDPKTPLAYI_get(pfs->packetinstancehandle, pfs->samplechan,
                                                                       &pfs->totalframes, &continuation));
            if (pfs->psample)
            {
                pfs->curframe = 0;
                if (continuation == 0)
                {
                    mts = pfs->pDecoder->GetState();
                    mts.bufframes = 0;
                    mts.doWholeInit = 1;
                }
                else
                {
                    mts = pfs->pDecoder->GetState();
                    mts.doWholeInit = 0;
                }
                pfs->pDecoder->SetState(&mts, 0);
                pfs->pDecoder->SetCodecVersion(1);
                pfs->pDecoder->Feed(pfs->psample + 1, pfs->totalframes * 4, pfs->totalframes);
            }
            else
            {
                if (framestoup > 0 && pfs->prevframesunpacked)
                    std::memset(pdst, 0, framestoup * sizeof(float));
                framestoup = 0;
                pfs->totalframes = 0;
            }
        }
        else
        {
            framestoup -= frames;
        }
    }
    return total;
}

// ARTIST 0x82B7C9D8. The audio MAP lists this restore hook as a global C++ function of its own
// (?SFILTER_unpackmtpfrestore@@YAXPAX@Z), not a template instance: it frees the packet MicroTalk
// filter's decoder (+0x34) through the sound allocator's free hook (0x83277834).
void SFILTER_unpackmtpfrestore(void* apState)
{
    Snd::CMTBLKDecf* lpDecoder = static_cast<UNPACKMTPFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        delete lpDecoder;
}

// ARTIST 0x82B7C8B8. The init functions are global C++ functions of the library (the audio MAP:
// ?SFILTER_unpackfinit@@YAXPAXPAUUNPACKINITPARAMS@@@Z and the eight siblings).
void SFILTER_unpackfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKFSTATE& lrFilter = *static_cast<UNPACKFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackf;
    lrFilter.psample = static_cast<char*>(apParams->psample);
    lrFilter.curframe = 0;
    lrFilter.totalframes = apParams->totalframes;
    apParams->unpackgetframe = SFILTER_unpackfgetframe;
    lrFilter.sfn.restorefn = 0;
}

// ARTIST 0x82B7C998.
void SFILTER_unpacklfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKLFSTATE& lrFilter = *static_cast<UNPACKLFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpacklf;
    lrFilter.curframe = 0;
    lrFilter.psample = static_cast<char*>(apParams->psample);
    lrFilter.sustainstart = apParams->sustainstart;
    lrFilter.sustainend = apParams->sustainend;
    apParams->unpackgetframe = SFILTER_unpacklfgetframe;
}

// ARTIST 0x82B85500.
void SFILTER_unpackmtfinit(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKMTFSTATE* pfs = static_cast<UNPACKMTFSTATE*>(pstate);
    pfs->sfn.filterfn = SFILTER_unpackmtf;
    pfs->totalframes = pupip->totalframes;
    pfs->curframe = 0;
    pfs->platformver = pupip->platformver;
    pupip->unpackgetframe = SFILTER_unpackgetframemtf;
    pfs->sfn.restorefn = SFILTER_unpackmtfrestore;
    pfs->pDecoder = new Snd::CMTBLKDecf;

    Snd::MTFSTATE mts = pfs->pDecoder->GetState();
    mts.doWholeInit = 1;
    pfs->pDecoder->SetState(&mts, 0);
    pfs->pDecoder->SetCodecVersion(pfs->platformver);
    pfs->pDecoder->Feed(pupip->psample, pfs->totalframes * 4, pfs->totalframes);
}

// ARTIST 0x82B85688.
void SFILTER_unpackmtlfinit(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKMTLFSTATE* pfs = static_cast<UNPACKMTLFSTATE*>(pstate);
    pfs->sfn.filterfn = SFILTER_unpackmtlf;
    pfs->sfn.restorefn = SFILTER_unpackmtlfrestore;
    pfs->ploop = pupip->ploopstart;
    pfs->curframe = 0;
    pfs->loopstart = pupip->sustainstart;
    pfs->loopend = pupip->sustainend;
    pfs->pDecoder = new Snd::CMTBLKDecf;

    Snd::MTFSTATE mts = pfs->pDecoder->GetState();
    mts.doWholeInit = 1;
    pfs->pDecoder->SetState(&mts, 0);
    pfs->pDecoder->Feed(pupip->psample, pfs->loopstart * 4, pfs->loopstart);
    pupip->unpackgetframe = SFILTER_unpackgetframemtlf;
}

// ARTIST 0x82B81200.
void SFILTER_unpackxafinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKXAFSTATE& lrFilter = *static_cast<UNPACKXAFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackxaf;
    lrFilter.sfn.restorefn = SFILTER_unpackxafrestore;
    lrFilter.psample = static_cast<unsigned char*>(apParams->psample);
    lrFilter.totalframes = apParams->totalframes;
    lrFilter.curframe = 0;
    lrFilter.pDecoder = new Snd::CEAXABLKDecf;
    apParams->unpackgetframe = SFILTER_unpackgetframexaf;
    lrFilter.pDecoder->Feed(lrFilter.psample, 4 * lrFilter.totalframes, lrFilter.totalframes);
}

// ARTIST 0x82B81388.
void SFILTER_unpackxalfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKXALFSTATE& lrFilter = *static_cast<UNPACKXALFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackxalf;
    lrFilter.sfn.restorefn = SFILTER_unpackxalfrestore;
    lrFilter.ploop = apParams->ploopstart;
    lrFilter.curframe = 0;
    lrFilter.platformver = apParams->platformver;
    lrFilter.loopstart = apParams->sustainstart;
    lrFilter.loopend = apParams->sustainend;
    lrFilter.pDecoder = new Snd::CEAXABLKDecf;
    apParams->unpackgetframe = SFILTER_unpackgetframexalf;
    if (lrFilter.platformver <= 1)
    {
        lrFilter.psample = static_cast<unsigned char*>(apParams->psample);
        lrFilter.totalframes = apParams->totalframes;
        lrFilter.startblockmet = 0;
        lrFilter.feddatabeforess = 0;
        lrFilter.sustainstart = apParams->sustainstart;
        lrFilter.sustainend = apParams->sustainend;
    }
    else
    {
        lrFilter.pDecoder->Feed(apParams->psample, 4 * lrFilter.loopstart, lrFilter.loopstart);
    }
}

// ARTIST 0x82B7CB08.
void SFILTER_unpackpfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKPFSTATE& lrFilter = *static_cast<UNPACKPFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackpf;
    lrFilter.packetinstancehandle = SNDPKTPLAYI_voicetopackethandle(SNDDRV_getmastervoice(apParams->voice));
    lrFilter.samplechan = SNDDRV_getsamplechan(apParams->voice);
    lrFilter.psample = 0;
    lrFilter.totalframes = -1;
    lrFilter.curframe = 0;
    lrFilter.prevframesunpacked = 0;
}

// ARTIST 0x82B815B8.
void SFILTER_unpackxapfinit(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKXAPFSTATE* pfs = static_cast<UNPACKXAPFSTATE*>(pstate);
    pfs->sfn.filterfn = SFILTER_unpackxapf;
    pfs->sfn.restorefn = SFILTER_unpackxapfrestore;
    pfs->packetinstancehandle = SNDPKTPLAYI_voicetopackethandle(SNDDRV_getmastervoice(pupip->voice));
    pfs->samplechan = SNDDRV_getsamplechan(pupip->voice);
    pfs->platformver = pupip->platformver;
    pfs->psample = 0;
    pfs->totalframes = pupip->totalframes;
    pfs->curframe = 0;
    pfs->prevframesunpacked = 0;
    pfs->pDecoder = new Snd::CEAXABLKDecf;
}

// ARTIST 0x82B858C0.
void SFILTER_unpackmtpfinit(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKMTPFSTATE* pfs = static_cast<UNPACKMTPFSTATE*>(pstate);
    pfs->sfn.filterfn = SFILTER_unpackmtpf;
    pfs->packetinstancehandle = SNDPKTPLAYI_voicetopackethandle(SNDDRV_getmastervoice(pupip->voice));
    pfs->samplechan = SNDDRV_getsamplechan(pupip->voice);
    pfs->psample = 0;
    pfs->curframe = 0;
    pfs->platformver = pupip->platformver;
    pfs->totalframes = pupip->totalframes;
    pfs->sfn.restorefn = SFILTER_unpackmtpfrestore;
    pfs->pDecoder = new Snd::CMTBLKDecf;
    pfs->prevframesunpacked = 0;
}
