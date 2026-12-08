#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/CEAXABLKDecf.h"
#include "SDKs/EATech/include/snd/CMTBLKDecf.h"
#include "SDKs/EATech/include/snd/sndpacket.h"
#include "SDKs/EATech/include/snd/sndsys.h"
#include <cstring>

// The per-codec filter states are the X360 audio PDB's UNPACK*STATE structures (sndtypes.h), each starting with the
// SFILTERNODE header the voice's filter chain links.
CGS_STATIC_ASSERT((offsetof(Snd::CMTBLKDecf, miMode) == 0xD64), "ARTIST MicroTalk mode");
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
        Snd::CODADelete(lpDecoder);
}

void SFILTER_unpackmtlfrestore(void* apState)
{
    Snd::CMTBLKDecf* lpDecoder = static_cast<UNPACKMTLFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        Snd::CODADelete(lpDecoder);
}

void SFILTER_unpackxafrestore(void* apState)
{
    Snd::CEAXABLKDecf* lpDecoder = static_cast<UNPACKXAFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        Snd::CODADelete(lpDecoder);
}

// ARTIST 0x82B7F560 (32 B).
void SFILTER_unpackxalfrestore(void* apState)
{
    Snd::CEAXABLKDecf* lpDecoder = static_cast<UNPACKXALFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        Snd::CODADelete(lpDecoder);
}

void SFILTER_unpackxapfrestore(void* apState)
{
    Snd::CEAXABLKDecf* lpDecoder = static_cast<UNPACKXAPFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        Snd::CODADelete(lpDecoder);
}

static Snd::CMTBLKDecf* NewMicroTalkDecoder()
{
    Snd::CMTBLKDecf* lpDecoder = static_cast<Snd::CMTBLKDecf*>(
        Snd::CODANew(sizeof(Snd::CMTBLKDecf)));
    if (lpDecoder)
    {
        lpDecoder->miWindowCount = 0;
        lpDecoder->miBlockRemaining = 0;
        lpDecoder->miCapacity = 0;
        lpDecoder->miHeaderA = 0;
        lpDecoder->miHeaderB = 0;
        lpDecoder->miInitFlag = 0;
        lpDecoder->miFrameFlag = 0;
        lpDecoder->miMode = 1;
    }
    return lpDecoder;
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
int SFILTER_unpackxaf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKXAFSTATE& lrFilter = *static_cast<UNPACKXAFSTATE*>(apState);
    f32* lpFrames = static_cast<f32*>(apDest);
    // No DWARF covers the snd library. ARTIST 0x82B81198 stores the destination into the stack slot Decode takes the
    // address of before the cursor test, and the zero fill at 0x82B811D0 / 0x82B811E8 starts from the unmodified
    // parameter (r28): Decode advances its own copy.
    f32* lpDest = lpFrames;
    if (lrFilter.curframe >= lrFilter.totalframes)
        return -1;

    const s32 liDecoded = lrFilter.pDecoder->Decode(&lpDest, aiCount);
    lrFilter.curframe += liDecoded;
    s32 liProduced = liDecoded;
    if (liDecoded < aiCount)
    {
        const s32 liRemaining = aiCount - liDecoded;
        std::memset(lpFrames + liDecoded, 0, liRemaining * sizeof(f32));
        liProduced = liDecoded + liRemaining;
    }
    return liProduced;
}

// ARTIST 0x82B812D0.
int SFILTER_unpackxalf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKXALFSTATE& lrFilter = *static_cast<UNPACKXALFSTATE*>(apState);
    f32* lpDest = static_cast<f32*>(apDest);   // Decode takes the address of a copy (ARTIST 0x82B812EC: the copy is stored before the loop)
    s32 liProduced = 0;
    while (aiCount > 0)
    {
        const s32 liDecoded = lrFilter.pDecoder->Decode(&lpDest, aiCount);
        aiCount -= liDecoded;
        liProduced += liDecoded;
        lpDest += liDecoded;
        lrFilter.curframe += liDecoded;
        if (liDecoded < aiCount)
        {
            lrFilter.curframe = lrFilter.loopstart;
            Snd::CEAXABLKDecf* lpDecoder = lrFilter.pDecoder;
            const s32 liLoopCount = lrFilter.loopend - lrFilter.loopstart + 1;
            if (lrFilter.ploop && lpDecoder->miRemaining == 0)
            {
                lpDecoder->miCapacity = 4 * liLoopCount;
                lpDecoder->mBlock.mpSource = static_cast<const u8*>(lrFilter.ploop);
                lpDecoder->miRemaining = liLoopCount;
            }
        }
    }
    return liProduced;
}

// ARTIST 0x82B814A0.
int SFILTER_unpackxapf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKXAPFSTATE& lrFilter = *static_cast<UNPACKXAPFSTATE*>(apState);
    f32* lpFrames = static_cast<f32*>(apDest);
    f32* lpDest = lpFrames;   // as SFILTER_unpackxaf: Decode takes the address of a copy of the destination
    s32 liProduced = 0;
    ReleaseDecodedFrames(lrFilter);
    while (aiCount > 0)
    {
        const s32 liDecoded = lrFilter.pDecoder->Decode(&lpDest, aiCount);
        lrFilter.prevframesunpacked += liDecoded;
        lrFilter.curframe += liDecoded;
        liProduced += liDecoded;
        lpDest += liDecoded;
        aiCount -= liDecoded;
        if (aiCount > 0)
        {
            s32 liContinuation;
            lrFilter.psample = static_cast<unsigned char*>(SNDPKTPLAYI_get(lrFilter.packetinstancehandle, lrFilter.samplechan,
                                               &lrFilter.totalframes, &liContinuation));
            if (!lrFilter.psample)
            {
                if (lrFilter.prevframesunpacked)
                    std::memset(lpFrames, 0, aiCount * sizeof(f32));
                break;
            }
            lrFilter.curframe = 0;
            lrFilter.pDecoder->Feed(lrFilter.psample, 4 * lrFilter.totalframes, lrFilter.totalframes);
        }
    }
    return liProduced;
}

// ARTIST 0x82B85480.
int SFILTER_unpackmtf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKMTFSTATE& lrFilter = *static_cast<UNPACKMTFSTATE*>(apState);
    f32* lpFrames = static_cast<f32*>(apDest);
    f32* lpDest = lpFrames;   // as SFILTER_unpackxaf: Decode takes the address of a copy of the destination
    if (lrFilter.curframe >= lrFilter.totalframes)
        return -1;

    const s32 liDecoded = lrFilter.pDecoder->Decode(&lpDest, aiCount);
    lrFilter.curframe += liDecoded;
    if (liDecoded < aiCount)
        std::memset(lpFrames + liDecoded, 0, (aiCount - liDecoded) * sizeof(f32));
    return 1;
}

// ARTIST 0x82B855D8.
int SFILTER_unpackmtlf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKMTLFSTATE& lrFilter = *static_cast<UNPACKMTLFSTATE*>(apState);
    f32* lpDest = static_cast<f32*>(apDest);   // as SFILTER_unpackxaf: Decode takes the address of a copy of the destination
    while (aiCount > 0)
    {
        const s32 liDecoded = lrFilter.pDecoder->Decode(&lpDest, aiCount);
        aiCount -= liDecoded;
        lpDest += liDecoded;
        lrFilter.curframe += liDecoded;
        if (liDecoded < aiCount)
        {
            lrFilter.curframe = lrFilter.loopstart;
            lrFilter.pDecoder->mReader.muAccum = 0;
            lrFilter.pDecoder->miInitFlag = 1;
            lrFilter.pDecoder->miWindowCount = 0;
            const s32 liLoopCount = lrFilter.loopend - lrFilter.loopstart + 1;
            lrFilter.pDecoder->Feed(static_cast<u8*>(lrFilter.ploop), 4 * liLoopCount, liLoopCount);
        }
    }
    return 1;
}

// ARTIST 0x82B85760.
int SFILTER_unpackmtpf(void* apState, int aiCount, void*, void* apDest, int)
{
    UNPACKMTPFSTATE& lrFilter = *static_cast<UNPACKMTPFSTATE*>(apState);
    f32* lpFrames = static_cast<f32*>(apDest);
    f32* lpDest = lpFrames;   // as SFILTER_unpackxaf: Decode takes the address of a copy of the destination
    s32 liProduced = 0;
    ReleaseDecodedFrames(lrFilter);
    while (aiCount > 0)
    {
        const s32 liDecoded = lrFilter.pDecoder->Decode(&lpDest, aiCount);
        lrFilter.prevframesunpacked += liDecoded;
        lrFilter.curframe += liDecoded;
        liProduced += liDecoded;
        lpDest += liDecoded;
        aiCount -= liDecoded;
        if (aiCount > 0)
        {
            s32 liContinuation;
            lrFilter.psample = static_cast<u8*>(SNDPKTPLAYI_get(lrFilter.packetinstancehandle, lrFilter.samplechan,
                                               &lrFilter.totalframes, &liContinuation));
            if (!lrFilter.psample)
            {
                if (lrFilter.prevframesunpacked)
                    std::memset(lpFrames, 0, aiCount * sizeof(f32));
                lrFilter.totalframes = 0;
                break;
            }
            lrFilter.curframe = 0;
            lrFilter.pDecoder->miInitFlag = liContinuation ? 0 : 1;
            if (!liContinuation)
                lrFilter.pDecoder->miWindowCount = 0;
            lrFilter.pDecoder->miMode = 1;
            lrFilter.pDecoder->Feed(lrFilter.psample + 1, 4 * lrFilter.totalframes,
                                     lrFilter.totalframes);
        }
    }
    return liProduced;
}

// ARTIST 0x82B7C9D8. The audio MAP lists this restore hook as a global C++ function of its own
// (?SFILTER_unpackmtpfrestore@@YAXPAX@Z), not a template instance: it frees the packet MicroTalk
// filter's decoder (+0x34) through the sound allocator's free hook (0x83277834).
void SFILTER_unpackmtpfrestore(void* apState)
{
    Snd::CMTBLKDecf* lpDecoder = static_cast<UNPACKMTPFSTATE*>(apState)->pDecoder;
    if (lpDecoder)
        Snd::CODADelete(lpDecoder);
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
void SFILTER_unpackmtfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKMTFSTATE& lrFilter = *static_cast<UNPACKMTFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackmtf;
    lrFilter.curframe = 0;
    lrFilter.totalframes = apParams->totalframes;
    lrFilter.platformver = apParams->platformver;
    apParams->unpackgetframe = SFILTER_unpackgetframemtf;
    lrFilter.sfn.restorefn = SFILTER_unpackmtfrestore;
    lrFilter.pDecoder = NewMicroTalkDecoder();
    lrFilter.pDecoder->miInitFlag = 1;
    lrFilter.pDecoder->miMode = 1;
    lrFilter.pDecoder->Feed(static_cast<u8*>(apParams->psample), 4 * lrFilter.totalframes, lrFilter.totalframes);
}

// ARTIST 0x82B85688.
void SFILTER_unpackmtlfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKMTLFSTATE& lrFilter = *static_cast<UNPACKMTLFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackmtlf;
    lrFilter.sfn.restorefn = SFILTER_unpackmtlfrestore;
    lrFilter.curframe = 0;
    lrFilter.ploop = apParams->ploopstart;
    lrFilter.loopstart = apParams->sustainstart;
    lrFilter.loopend = apParams->sustainend;
    lrFilter.pDecoder = NewMicroTalkDecoder();
    lrFilter.pDecoder->miInitFlag = 1;
    lrFilter.pDecoder->Feed(static_cast<u8*>(apParams->psample), 4 * lrFilter.loopstart, lrFilter.loopstart);
    apParams->unpackgetframe = SFILTER_unpackgetframemtlf;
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
        lrFilter.pDecoder->Feed(static_cast<const u8*>(apParams->psample), 4 * lrFilter.loopstart, lrFilter.loopstart);
    }
}

// ARTIST 0x82B7CB08.
void SFILTER_unpackpfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKPFSTATE& lrFilter = *static_cast<UNPACKPFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackpf;
    lrFilter.packetinstancehandle = Snd9::Packet::FindVoiceHandle(apParams->voice);
    lrFilter.samplechan = SNDDRV_getsamplechan(apParams->voice);
    lrFilter.psample = 0;
    lrFilter.totalframes = -1;
    lrFilter.curframe = 0;
    lrFilter.prevframesunpacked = 0;
}

// ARTIST 0x82B815B8.
void SFILTER_unpackxapfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKXAPFSTATE& lrFilter = *static_cast<UNPACKXAPFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackxapf;
    lrFilter.sfn.restorefn = SFILTER_unpackxapfrestore;
    lrFilter.packetinstancehandle = Snd9::Packet::FindVoiceHandle(apParams->voice);
    lrFilter.samplechan = SNDDRV_getsamplechan(apParams->voice);
    lrFilter.psample = 0;
    lrFilter.platformver = apParams->platformver;
    lrFilter.curframe = 0;
    lrFilter.prevframesunpacked = 0;
    lrFilter.totalframes = apParams->totalframes;
    lrFilter.pDecoder = new Snd::CEAXABLKDecf;
}

// ARTIST 0x82B858C0.
void SFILTER_unpackmtpfinit(void* apState, UNPACKINITPARAMS* apParams)
{
    UNPACKMTPFSTATE& lrFilter = *static_cast<UNPACKMTPFSTATE*>(apState);
    lrFilter.sfn.filterfn = SFILTER_unpackmtpf;
    lrFilter.packetinstancehandle = Snd9::Packet::FindVoiceHandle(apParams->voice);
    lrFilter.samplechan = SNDDRV_getsamplechan(apParams->voice);
    lrFilter.psample = 0;
    lrFilter.curframe = 0;
    lrFilter.platformver = apParams->platformver;
    lrFilter.sfn.restorefn = SFILTER_unpackmtpfrestore;
    lrFilter.totalframes = apParams->totalframes;
    lrFilter.pDecoder = NewMicroTalkDecoder();
    lrFilter.prevframesunpacked = 0;
}
