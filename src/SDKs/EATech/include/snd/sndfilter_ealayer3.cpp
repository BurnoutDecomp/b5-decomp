// The EALayer3 unpack filters (one-shot, looped, packet) and their link function; names, states and locals from the X360 audio
// PDB (sfupealayer3.cpp, sfupealayer3l.cpp, sfupealayer3p.cpp, siniteal3.cpp).

#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/CEALayer3.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndpacket.h"
#include "SDKs/EATech/include/snd/sndsys.h"
#include "rw/audio/core/PlugIn.h" // System

#include <cstring>

CGS_STATIC_ASSERT(sizeof(UNPACKEALAYER3STATE) == 0x20, "PDB UNPACKEALAYER3STATE");
CGS_STATIC_ASSERT(sizeof(UNPACKEALAYER3LSTATE) == 0x34, "PDB UNPACKEALAYER3LSTATE");
CGS_STATIC_ASSERT(sizeof(UNPACKEALAYER3PSTATE) == 0x38, "PDB UNPACKEALAYER3PSTATE");

// ARTIST 0x82B80BA0
int SFILTER_unpackealayer3(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKEALAYER3STATE* pfs = static_cast<UNPACKEALAYER3STATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    float* pdest[2];
    int silentframes;

    if (pfs->pdecstate->curframe >= pfs->pdecstate->totalframes)
        return -1;

    if (framestoup > pfs->pdecstate->totalframes - pfs->pdecstate->curframe)
    {
        silentframes = framestoup - (pfs->pdecstate->totalframes - pfs->pdecstate->curframe);
        framestoup = pfs->pdecstate->totalframes - pfs->pdecstate->curframe;
    }
    else
    {
        silentframes = 0;
    }

    if (pfs->pdecstate->numchannels == 2)
    {
        if (pfs->sfn.requester == 0)
        {
            const int size = pfs->pdecstate->requestdecoded[0] + framestoup;
            if (size > pfs->pdecstate->rightBufSize)
            {
                Snd9::Util::ReallocBuf(reinterpret_cast<void**>(&pfs->pdecstate->pRightBuf), &pfs->pdecstate->rightBufSize,
                                       size, sizeof(float));
            }
            pdest[0] = pdst;
            pdest[1] = pfs->pdecstate->pRightBuf + pfs->pdecstate->requestdecoded[0];
            pfs->pdecstate->decoder->Decode(pdest, framestoup);
        }
        else
        {
            std::memcpy(pdst, pfs->pdecstate->pRightBuf + pfs->pdecstate->requestdecoded[1], framestoup * sizeof(float));
            pfs->pdecstate->curframe += framestoup;
        }
    }
    else
    {
        pdest[0] = pdst;
        pdest[1] = 0;
        pfs->pdecstate->decoder->Decode(pdest, framestoup);
        pfs->pdecstate->curframe += framestoup;
    }

    if (silentframes)
        std::memset(pdst + framestoup, 0, silentframes * sizeof(float));

    if (pfs->pdecstate->numchannels <= 2)
    {
        pfs->pdecstate->requestdecoded[pfs->sfn.requester] += framestoup;
        if (pfs->pdecstate->requestdecoded[0] == pfs->pdecstate->requestdecoded[1])
        {
            pfs->pdecstate->requestdecoded[0] = 0;
            pfs->pdecstate->requestdecoded[1] = 0;
        }
    }
    return 1;
}

// ARTIST 0x82B85110
void SFILTER_unpackealayer3restore(void* pstate)
{
    UNPACKEALAYER3STATE* pfs = static_cast<UNPACKEALAYER3STATE*>(pstate);
    if (!pfs->pdecstate)
        return;

    if (--pfs->pdecstate->refCount == 0)
    {
        delete pfs->pdecstate->decoder;
        if (pfs->pdecstate->pRightBuf)
        {
            rw::audio::core::System::GetInstance()->Free(pfs->pdecstate->pRightBuf, 0);
            pfs->pdecstate->pRightBuf = 0;
        }
        rw::audio::core::System::GetInstance()->Free(pfs->pdecstate, 0);
        pfs->pdecstate = 0;
    }
}

// ARTIST 0x82B7B348
int SFILTER_unpackgetframeealayer3(void* pstate)
{
    return static_cast<UNPACKEALAYER3STATE*>(pstate)->pdecstate->curframe;
}

// ARTIST 0x82B851B8
void SFILTER_unpackealayer3init(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKEALAYER3STATE* pfs = static_cast<UNPACKEALAYER3STATE*>(pstate);
    static EALAYER3_DECODESTATE* pdecstate; // ARTIST 0x83277DCC

    if (pupip->numchan == 2)
    {
        if (pfs->sfn.requester == 0)
        {
            pfs->pdecstate = pdecstate = static_cast<EALAYER3_DECODESTATE*>(
                rw::audio::core::System::GetInstance()->Alloc(sizeof(EALAYER3_DECODESTATE), "StereoEaLayer3Decode", 16, 0));
            pdecstate->decoder = new Snd::CEALayer3DecF;
            pdecstate->decoder->Reset();
            pdecstate->decoder->Feed(pupip->psample, 0, pupip->totalframes);
            pfs->pdecstate->requestdecoded[0] = 0;
            pfs->pdecstate->requestdecoded[1] = 0;
            pfs->pdecstate->refCount = 1;
            pfs->pdecstate->pRightBuf = 0;
            pfs->pdecstate->rightBufSize = 0;
        }
        else
        {
            pfs->pdecstate = pdecstate;
            pfs->pdecstate->refCount = 2;
        }
    }
    else
    {
        pfs->pdecstate = pdecstate = static_cast<EALAYER3_DECODESTATE*>(
            rw::audio::core::System::GetInstance()->Alloc(sizeof(EALAYER3_DECODESTATE), "MonoEaLayer3Decode", 16, 0));
        pdecstate->decoder = new Snd::CEALayer3DecF;
        pdecstate->decoder->Reset();
        pdecstate->decoder->Feed(pupip->psample, 0, pupip->totalframes);
        pdecstate->requestdecoded[0] = 0;
        pfs->pdecstate->refCount = 1;
        pfs->pdecstate->pRightBuf = 0;
        pfs->pdecstate->rightBufSize = 0;
    }

    pfs->sfn.filterfn = SFILTER_unpackealayer3;
    pfs->sfn.restorefn = SFILTER_unpackealayer3restore;
    pupip->unpackgetframe = SFILTER_unpackgetframeealayer3;
    pfs->pdecstate->totalframes = pupip->totalframes;
    pfs->pdecstate->curframe = 0;
    pfs->pdecstate->numchannels = pupip->numchan;
}

// ARTIST 0x82B80D48
int SFILTER_unpackealayer3l(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKEALAYER3LSTATE* pfs = static_cast<UNPACKEALAYER3LSTATE*>(pstate);
    float* pdst = static_cast<float*>(pdstp);
    float* pdest[2];
    int total = 0;

    while (framestoup > 0)
    {
        int frames;
        if (pfs->sfn.requester != 0 && pfs->numchannels <= 2)
        {
            std::memcpy(pdst, pfs->pdecstate->pRightBuf + pfs->pdecstate->requestdecoded[1], framestoup * sizeof(float));
            frames = framestoup;
            total = frames;
            framestoup = 0;
        }
        else
        {
            if (pfs->sfn.requester == 0 && pfs->numchannels == 2)
            {
                if (pfs->pdecstate->requestdecoded[0] + framestoup > pfs->pdecstate->rightBufSize)
                {
                    Snd9::Util::ReallocBuf(reinterpret_cast<void**>(&pfs->pdecstate->pRightBuf), &pfs->pdecstate->rightBufSize,
                                           pfs->pdecstate->requestdecoded[0] + framestoup, sizeof(float));
                }
            }
            pdest[0] = pdst;
            if (pfs->numchannels == 2)
                pdest[1] = pfs->pdecstate->pRightBuf + pfs->pdecstate->requestdecoded[0];
            frames = pfs->pdecstate->decoder->Decode(pdest, framestoup);
            pfs->curframe += frames;
            total += frames;
        }

        pdst += frames;
        if (pfs->numchannels <= 2)
        {
            // One index for the read and the write; the name is the audio PDB's for the filters' last parameter.
            const int requester = pfs->sfn.requester;
            pfs->pdecstate->requestdecoded[requester] += frames;
            if (pfs->pdecstate->requestdecoded[0] == pfs->pdecstate->requestdecoded[1])
            {
                pfs->pdecstate->requestdecoded[0] = 0;
                pfs->pdecstate->requestdecoded[1] = 0;
            }
        }

        if (frames < framestoup)
        {
            pfs->curframe = pfs->loopstart;
            pfs->pdecstate->decoder->Reset();
            pfs->pdecstate->decoder->Feed(pfs->ploop, 0, pfs->loopend - pfs->loopstart + 1);
        }
        framestoup -= frames;
    }
    return total;
}

// ARTIST 0x82B825E0
void SFILTER_unpackealayer3lrestore(void* pstate)
{
    UNPACKEALAYER3LSTATE* pfs = static_cast<UNPACKEALAYER3LSTATE*>(pstate);
    if (!pfs->pdecstate)
        return;

    if (--pfs->pdecstate->refCount == 0)
    {
        delete pfs->pdecstate->decoder;
        if (pfs->pdecstate->pRightBuf)
        {
            rw::audio::core::System::GetInstance()->Free(pfs->pdecstate->pRightBuf, 0);
            pfs->pdecstate->pRightBuf = 0;
        }
        rw::audio::core::System::GetInstance()->Free(pfs->pdecstate, 0);
        pfs->pdecstate = 0;
    }
}

int SFILTER_unpackgetframeealayer3l(void* pstate)
{
    return static_cast<UNPACKEALAYER3LSTATE*>(pstate)->curframe;
}

// ARTIST 0x82B82688
void SFILTER_unpackealayer3linit(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKEALAYER3LSTATE* pfs = static_cast<UNPACKEALAYER3LSTATE*>(pstate);
    static EALAYER3L_DECODESTATE* pdecstate; // ARTIST 0x83277DC4

    if (pupip->numchan == 2)
    {
        if (pfs->sfn.requester == 0)
        {
            pfs->pdecstate = pdecstate = static_cast<EALAYER3L_DECODESTATE*>(
                rw::audio::core::System::GetInstance()->Alloc(sizeof(EALAYER3L_DECODESTATE), "StereoLoopedEALayer3Decode", 16, 0));
            pdecstate->decoder = new Snd::CEALayer3DecF;
            pdecstate->decoder->Reset();
            pfs->ploop = static_cast<unsigned char*>(pupip->ploopstart);
            pfs->loopstart = pupip->sustainstart;
            pfs->loopend = pupip->sustainend;
            pdecstate->decoder->Feed(pupip->psample, 0, pfs->loopstart);
            pdecstate->requestdecoded[0] = 0;
            pdecstate->requestdecoded[1] = 0;
            pdecstate->refCount = 1;
            pdecstate->pRightBuf = 0;
            pdecstate->rightBufSize = 0;
        }
        else
        {
            pfs->pdecstate = pdecstate;
            pfs->pdecstate->refCount = 2;
        }
    }
    else
    {
        pfs->pdecstate = pdecstate = static_cast<EALAYER3L_DECODESTATE*>(
            rw::audio::core::System::GetInstance()->Alloc(sizeof(EALAYER3L_DECODESTATE), "LoopEALayer3Decode", 16, 0));
        pdecstate->decoder = new Snd::CEALayer3DecF;
        pdecstate->decoder->Reset();
        pfs->ploop = static_cast<unsigned char*>(pupip->ploopstart);
        pfs->loopstart = pupip->sustainstart;
        pfs->loopend = pupip->sustainend;
        pdecstate->decoder->Feed(pupip->psample, 0, pfs->loopstart);
        pdecstate->requestdecoded[0] = 0;
        pfs->pdecstate->refCount = 1;
        pfs->pdecstate->pRightBuf = 0;
        pfs->pdecstate->rightBufSize = 0;
    }

    pfs->sfn.filterfn = SFILTER_unpackealayer3l;
    pfs->sfn.restorefn = SFILTER_unpackealayer3lrestore;
    pupip->unpackgetframe = SFILTER_unpackgetframeealayer3l;
    pfs->curframe = 0;
    pfs->numchannels = pupip->numchan;
}

// ARTIST 0x82B80F20
int SFILTER_unpackealayer3p(void* pstate, int framestoup, void*, void* pdstp, int)
{
    UNPACKEALAYER3PSTATE* pfs = static_cast<UNPACKEALAYER3PSTATE*>(pstate);
    EALAYER3P_DECODESTATE* pdecstate = pfs->pdecstate;
    float* pdst = static_cast<float*>(pdstp);
    float* pdest[2];
    int continuation;
    int total = 0;

    if (pfs->prevframesunpacked)
    {
        SNDPKTPLAYI_freeframes(pfs->packetinstancehandle, pfs->samplechan, pfs->prevframesunpacked);
        pfs->prevframesunpacked = 0;
    }

    while (total < framestoup)
    {
        if (pfs->curframe >= pfs->totalframes)
        {
            pfs->psample = static_cast<unsigned char*>(SNDPKTPLAYI_get(pfs->packetinstancehandle, pfs->samplechan,
                                                                       &pfs->totalframes, &continuation));
            if (pfs->psample)
            {
                if (pfs->sfn.requester == 0 || pfs->numchannels > 2)
                {
                    if (continuation == 0)
                        pdecstate->decoder->Reset();
                    pdecstate->decoder->Feed(pfs->psample, 0, pfs->totalframes);
                }
                pfs->curframe = 0;
            }
            else
            {
                if (pfs->prevframesunpacked)
                    std::memset(pdst + total, 0, (framestoup - total) * sizeof(float));
                total = framestoup;
            }
        }

        int frames = pfs->totalframes - pfs->curframe;
        if (framestoup - total < frames)
            frames = framestoup - total;
        pfs->curframe += frames;
        pfs->prevframesunpacked += frames;
        if (frames)
        {
            if (pfs->sfn.requester != 0 && pfs->numchannels <= 2)
            {
                std::memcpy(pdst + total, pdecstate->pRightBuf + pdecstate->requestdecoded[1], frames * sizeof(float));
            }
            else
            {
                if (pfs->sfn.requester == 0 && pfs->numchannels == 2)
                {
                    if (pfs->pdecstate->requestdecoded[0] + frames > pfs->pdecstate->rightBufSize)
                    {
                        Snd9::Util::ReallocBuf(reinterpret_cast<void**>(&pfs->pdecstate->pRightBuf), &pfs->pdecstate->rightBufSize,
                                               pfs->pdecstate->requestdecoded[0] + frames, sizeof(float));
                    }
                }
                pdest[0] = pdst + total;
                if (pfs->numchannels == 2)
                    pdest[1] = pdecstate->pRightBuf + pdecstate->requestdecoded[0];
                pdecstate->decoder->Decode(pdest, frames);
            }
        }

        total += frames;
        // One index for the read and the write; the name is the audio PDB's for the filters' last parameter.
        const int requester = pfs->sfn.requester;
        pdecstate->requestdecoded[requester] += frames;
        if (pdecstate->requestdecoded[0] == pdecstate->requestdecoded[1])
        {
            pdecstate->requestdecoded[0] = 0;
            pdecstate->requestdecoded[1] = 0;
        }
    }
    return pfs->prevframesunpacked;
}

// ARTIST 0x82B82928
void SFILTER_unpackealayer3prestore(void* pstate)
{
    UNPACKEALAYER3PSTATE* pfs = static_cast<UNPACKEALAYER3PSTATE*>(pstate);
    if (!pfs->pdecstate)
        return;

    if (--pfs->pdecstate->refCount == 0)
    {
        delete pfs->pdecstate->decoder;
        if (pfs->pdecstate->pRightBuf)
        {
            rw::audio::core::System::GetInstance()->Free(pfs->pdecstate->pRightBuf, 0);
            pfs->pdecstate->pRightBuf = 0;
        }
        rw::audio::core::System::GetInstance()->Free(pfs->pdecstate, 0);
        pfs->pdecstate = 0;
    }
}

// ARTIST 0x82B829D0
void SFILTER_unpackealayer3pinit(void* pstate, UNPACKINITPARAMS* pupip)
{
    UNPACKEALAYER3PSTATE* pfs = static_cast<UNPACKEALAYER3PSTATE*>(pstate);
    static EALAYER3P_DECODESTATE* pdecstate; // ARTIST 0x83277DC8

    if (pupip->numchan == 2)
    {
        if (pfs->sfn.requester == 0)
        {
            pfs->pdecstate = pdecstate = static_cast<EALAYER3P_DECODESTATE*>(
                rw::audio::core::System::GetInstance()->Alloc(sizeof(EALAYER3P_DECODESTATE), "ealayer3pdecode", 16, 0));
            pdecstate->decoder = new Snd::CEALayer3DecF;
            pdecstate->requestdecoded[0] = 0;
            pdecstate->requestdecoded[1] = 0;
            pfs->pdecstate->refCount = 1;
            pfs->pdecstate->pRightBuf = 0;
            pfs->pdecstate->rightBufSize = 0;
        }
        else
        {
            pfs->pdecstate = pdecstate;
            pfs->pdecstate->refCount = 2;
        }
    }
    else
    {
        pfs->pdecstate = pdecstate = static_cast<EALAYER3P_DECODESTATE*>(
            rw::audio::core::System::GetInstance()->Alloc(sizeof(EALAYER3P_DECODESTATE), "ealayer3pdecode", 16, 0));
        pdecstate->decoder = new Snd::CEALayer3DecF;
        pdecstate->requestdecoded[0] = 0;
        pdecstate->requestdecoded[1] = 0;
        pfs->pdecstate->refCount = 1;
        pfs->pdecstate->pRightBuf = 0;
        pfs->pdecstate->rightBufSize = 0;
    }

    pfs->sfn.filterfn = SFILTER_unpackealayer3p;
    pfs->sfn.restorefn = SFILTER_unpackealayer3prestore;
    pfs->packetinstancehandle = SNDPKTPLAYI_voicetopackethandle(SNDDRV_getmastervoice(pupip->voice));
    pfs->pdecstate->rightBufSize = 0;
    pfs->totalframes = 0;
    pfs->curframe = 0;
    pfs->numchannels = pupip->numchan;
    pfs->samplechan = SNDDRV_getsamplechan(pupip->voice);
    pfs->psample = 0;
    pfs->prevframesunpacked = 0;
}

// ARTIST 0x82B85438
void SNDSYS_linkealayer3()
{
    sndmix.filterunpackinit[5][0] = SFILTER_unpackealayer3init;
    sndmix.filterunpackinit[5][1] = SFILTER_unpackealayer3linit;
    sndmix.filterunpackinit[5][2] = SFILTER_unpackealayer3pinit;
    sndmix.filterunpacksize[5][0] = sizeof(UNPACKEALAYER3STATE);
    sndmix.filterunpacksize[5][1] = sizeof(UNPACKEALAYER3LSTATE);
    sndmix.filterunpacksize[5][2] = sizeof(UNPACKEALAYER3PSTATE);
}
