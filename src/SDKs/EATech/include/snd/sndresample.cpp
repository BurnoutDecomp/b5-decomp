#include "SDKs/EATech/include/snd/sndsys.h"
#include "SDKs/EATech/include/snd/sndmix.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "rw/audio/core/PlugIn.h"

using rw::audio::core::System;

// ARTIST 0x82B7A9B0 (the audio MAP lists the kernel as the plain-named `rsflc`). Linear interpolation; the phase scale is the
// literal at 0x821565B0. The parameter names are the X360 audio PDB's.
extern "C" void rsflc(int frames, float* psrc, float* pdst, unsigned int* paccwhole, unsigned int* paccfrac,
                      unsigned int incwhole, unsigned int incfrac)
{
    const unsigned int inc = (incwhole << 16) | (incfrac >> 16);
    *paccfrac >>= 16;
    for (int i = 0; i < frames; ++i)
    {
        pdst[i] = (psrc[*paccwhole + 1] - psrc[*paccwhole]) * (static_cast<float>(*paccfrac) * 0.000015257999621098861f) // 0x821565B0
                + psrc[*paccwhole];
        *paccfrac += inc;
        *paccwhole += *paccfrac >> 16;
        *paccfrac &= 0xFFFF;
    }
    *paccfrac <<= 16;
}

// ARTIST 0x82B7A898 (the audio MAP: `rsfcc`). Cubic interpolation (Catmull-Rom).
extern "C" void rsfcc(int frames, float* psrc, float* pdst, unsigned int* paccwhole, unsigned int* paccfrac,
                      unsigned int incwhole, unsigned int incfrac)
{
    const unsigned int inc = (incwhole << 16) | (incfrac >> 16);
    *paccfrac >>= 16;
    for (int i = 0; i < frames; ++i)
    {
        const float x = static_cast<float>(*paccfrac) * 0.000015257999621098861f; // 0x821565B0
        const float xm1 = psrc[*paccwhole - 1];
        const float x1 = psrc[*paccwhole + 1];
        const float x0 = psrc[*paccwhole];
        const float x2 = psrc[*paccwhole + 2];
        const float a = (3.0f * (x0 - x1) - xm1 + x2) * 0.5f;     // 0x82004270, 0x82001DA0
        const float b = 2.0f * x1 + xm1 - (5.0f * x0 + x2) * 0.5f; // 0x82001D9C, 0x8200426C
        const float d = (x1 - xm1) * 0.5f;
        pdst[i] = a * (x * x * x) + b * (x * x) + d * x + x0;
        *paccfrac += inc;
        *paccwhole += *paccfrac >> 16;
        *paccfrac &= 0xFFFF;
    }
    *paccfrac <<= 16;
}

// ARTIST 0x82B7B010 (the audio MAP: ?SFILTER_rsf@@YAHPAXH00H@Z; the X360 audio PDB's parameters and the locals accfrac and
// accwhole). At unity pitch the next filter writes straight into the destination behind the frames kept from the last
// block; otherwise it fills the scratch buffer and the kernel resamples that. The last four frames are kept.
int SFILTER_rsf(void* pstate, int outputframes, void* psrcp, void* pdstp, int)
{
    RSFSTATE* prss = static_cast<RSFSTATE*>(pstate);
    float* psrc = static_cast<float*>(psrcp);
    float* pdst = static_cast<float*>(pdstp);
    int frames = outputframes;
    int ret = outputframes;
    if (prss->incr16_16 == 0x10000)
    {
        if (prss->firstdone == 0)
        {
            frames = outputframes - prss->centersample + 4;
        }
        else
        {
            for (int i = 0; i < 4 - prss->centersample; ++i)
                *pdst++ = prss->history[prss->centersample + i];
        }

        if (prss->sfn.pfnnext)
            ret = prss->sfn.pfnnext->filterfn(prss->sfn.pfnnext, frames, psrc, pdst, prss->sfn.requester);

        if (ret <= 0)
        {
            if (prss->firstdone == 0)
                prss->firstdone = 1;
            prss->history[0] = 0.0f;
            prss->history[1] = 0.0f;
            prss->history[2] = 0.0f;
            prss->history[3] = 0.0f;
            return ret;
        }

        if (prss->firstdone == 0)
        {
            prss->firstdone = 1;
            pdst += outputframes - prss->centersample;
        }
        else
        {
            pdst += outputframes - 4;
        }
        prss->history[0] = pdst[0];
        prss->history[1] = pdst[1];
        prss->history[2] = pdst[2];
        prss->history[3] = pdst[3];
    }
    else
    {
        unsigned int accfrac;
        unsigned int accwhole;
        frames = (prss->incr16_16 * outputframes + prss->acc16_16) >> 16;
        if (prss->firstdone == 0)
        {
            frames = frames - prss->centersample + 4;
            for (int i = 0; i < prss->centersample; ++i)
                *psrc++ = 0.0f;
        }
        else
        {
            psrc[0] = prss->history[0];
            psrc[1] = prss->history[1];
            psrc[2] = prss->history[2];
            psrc[3] = prss->history[3];
            psrc += 4;
        }

        if (frames > 0)
        {
            if (prss->sfn.pfnnext)
            {
                ret = prss->sfn.pfnnext->filterfn(prss->sfn.pfnnext, frames, pdst, psrc, prss->sfn.requester);
                if (ret <= 0)
                {
                    if (prss->firstdone == 0)
                        prss->firstdone = 1;
                    prss->history[0] = 0.0f;
                    prss->history[1] = 0.0f;
                    prss->history[2] = 0.0f;
                    prss->history[3] = 0.0f;
                    return ret;
                }
            }
        }

        if (prss->firstdone != 0)
            psrc += prss->centersample - 4;
        else
            prss->firstdone = 1;

        accfrac = prss->acc16_16 << 16;
        accwhole = 0;
        prss->rsf(outputframes, psrc, pdst, &accwhole, &accfrac, prss->incr16_16 >> 16, prss->incr16_16 << 16);
        prss->acc16_16 = (accwhole << 16) | (accfrac >> 16);
        psrc += (prss->acc16_16 >> 16) - prss->centersample;
        prss->history[0] = psrc[0];
        prss->history[1] = psrc[1];
        prss->history[2] = psrc[2];
        prss->history[3] = psrc[3];
        prss->acc16_16 &= 0xFFFF;
    }
    return outputframes;
}

// ARTIST 0x82B7B2E8 (the audio MAP: ?SFILTER_rsfinit@@YAXPAURSFSTATE@@HH@Z). MIX_setpitch passes sndgs.cputypes in
// r4 (0x82B7BF74), which the implementation does not use; the cubic flag is r5.
void SFILTER_rsfinit(RSFSTATE* apFilter, int, int abCubic)
{
    apFilter->sfn.restorefn = 0;
    apFilter->sfn.filterfn = SFILTER_rsf;
    apFilter->acc16_16 = 0;
    apFilter->firstdone = 0;
    apFilter->centersample = 0;
    if (abCubic == 0)
    {
        apFilter->rsf = rsflc;
    }
    else
    {
        apFilter->centersample = 1;
        apFilter->rsf = rsfcc;
    }
    for (s32 i = 0; i < 4; ++i)
        apFilter->history[i] = 0.0f;
}

// ARTIST 0x82B7AA58. Equal priorities insert before the current node.
extern "C" void SFILTER_add(SFILTERNODE** appHead, SFILTERNODE* apFilter)
{
    SFILTERNODE* lpNext = *appHead;
    SFILTERNODE* lpPrevious = 0;
    while (lpNext && lpNext->priority < apFilter->priority)
    {
        lpPrevious = lpNext;
        lpNext = lpNext->pfnnext;
    }

    apFilter->pfnnext = lpNext;
    if (lpNext)
        lpNext->pfnprev1 = apFilter;
    if (!lpPrevious)
    {
        *appHead = apFilter;
    }
    else
    {
        lpPrevious->pfnnext = apFilter;
        apFilter->pfnprev1 = lpPrevious;
    }
}

// ARTIST 0x82B7AAB8. Unlink one filter from the chain; a filter that is not in the chain leaves it unchanged.
extern "C" void SFILTER_remove(SFILTERNODE** appHead, SFILTERNODE* apFilter)
{
    SFILTERNODE* lpCurrent = *appHead;
    if (apFilter == lpCurrent)
    {
        *appHead = lpCurrent->pfnnext;
        return;
    }
    while (lpCurrent->pfnnext)
    {
        if (lpCurrent->pfnnext == apFilter)
            break;
        lpCurrent = lpCurrent->pfnnext;
    }
    SFILTERNODE* lpNext = lpCurrent->pfnnext;
    if (lpNext && lpNext == apFilter)
    {
        if (lpNext->pfnnext)
            lpNext->pfnnext->pfnprev1 = lpCurrent;
        lpCurrent->pfnnext = lpCurrent->pfnnext->pfnnext;
    }
}

// ARTIST 0x82B7BED0.
extern "C" void MIX_setpitch(s32 aiVoice, s32 aiPitch)
{
    // No debug information covers the library. ARTIST keeps a zero in r27 and copies it to r29 before the clamp
    // (0x82B7BEF4 / 0x82B7BEFC), sets r29 to 1 on the quality test (0x82B7BF3C..0x82B7BF48) and passes it to
    // SFILTER_rsfinit in r5 (0x82B7BF58): the cubic flag is a variable set by a branch.
    s32 liCubic = 0;
    SNDMIXVOICE& lrChannel = sndmix.smv[aiVoice];
    if (aiPitch > 0x40000)
        aiPitch = 0x40000;
    if (!lrChannel.prss)
    {
        lrChannel.prss = static_cast<RSFSTATE*>(
            SNDMEMI_alloc("Resample Filter State", sizeof(RSFSTATE)));
        if (sndmix.resamplequality >= 50)
            liCubic = 1;
        lrChannel.prss->sfn.restorefn = 0;
        lrChannel.prss->sfn.priority = 160;
        lrChannel.prss->sfn.requester = 0;
        SFILTER_rsfinit(lrChannel.prss, sndgs.cputypes, liCubic);
        SFILTER_add(&lrChannel.filterhead, &lrChannel.prss->sfn);
    }
    lrChannel.prss->incr16_16 = aiPitch;
}

// ARTIST 0x82B7F4F8 (the audio MAP: ?MIX_settimemult@@YAXHH@Z). The ratio is the signed integer scaled by the literal
// 0.000244140625 (2^-12) at 0x820AA8F4.
extern "C" void MIX_settimemult(s32 aiVoice, s32 aiRatio)
{
    TIMESTRETCHSTATE* lpStretch = sndmix.smv[aiVoice].ptss;
    if (lpStretch)
        lpStretch->stretchratio = static_cast<f32>(aiRatio) * 0.000244140625f; // 0x820AA8F4
}

// ARTIST 0x82B7F9B8 (the audio MAP: ?SNDPLATFORM_timemult@@YAHHH@Z). It sits in this file, after MIX_settimemult, because
// ARTIST keeps its loop values in volatile registers across the call (0x82B7F9EC..0x82B7FA04): the XDK does that only for a
// callee whose body it has already seen in the translation unit.
extern "C" s32 SNDPLATFORM_timemult(s32 aiVoice, s32 aiTimeMult)
{
    CHANPUB& lrChannel = sndgs.chan[aiVoice];
    for (s32 i = 0; i < lrChannel.numchan; ++i)
        MIX_settimemult(lrChannel.voices[i], aiTimeMult);
    return 0;
}
