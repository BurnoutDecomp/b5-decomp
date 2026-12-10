#include "SDKs/EATech/include/snd/sndmix.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "rw/audio/core/PlugIn.h"

using rw::audio::core::System;

// ARTIST 0x821565B0. This rounded coefficient is shared by both kernels.
static const f32 KF_PHASE_TO_FLOAT = 0.000015257999621098861f;

// ARTIST 0x82B7A9B0 (the audio MAP lists the kernel as the plain-named `rsflc`).
extern "C" void rsflc(s32 aiCount, f32* apSource, f32* apDest,
                      u32* apPosition, u32* apFraction, u32 auPitchWhole, u32 auPitchFraction)
{
    const u32 luPitch = (auPitchWhole << 16) | (auPitchFraction >> 16);
    u32 luFraction = *apFraction >> 16;
    u32 luPosition = *apPosition;
    for (s32 i = 0; i < aiCount; ++i)
    {
        const f32 lfPhase = static_cast<f32>(luFraction) * KF_PHASE_TO_FLOAT;
        const f32* lpPair = apSource + luPosition;
        const f32 lfDelta = lpPair[1] - lpPair[0];
        apDest[i] = lfDelta * lfPhase + lpPair[0];

        const u32 luAdvanced = luFraction + luPitch;
        luPosition += luAdvanced >> 16;
        luFraction = luAdvanced & 0xFFFF;
    }
    *apPosition = luPosition;
    *apFraction = luFraction << 16;
}

// ARTIST 0x82B7A898 (the audio MAP: `rsfcc`). Evaluate the Catmull-Rom coefficients in the native order.
extern "C" void rsfcc(s32 aiCount, f32* apSource, f32* apDest,
                      u32* apPosition, u32* apFraction, u32 auPitchWhole, u32 auPitchFraction)
{
    const u32 luPitch = (auPitchWhole << 16) | (auPitchFraction >> 16);
    u32 luFraction = *apFraction >> 16;
    u32 luPosition = *apPosition;
    for (s32 i = 0; i < aiCount; ++i)
    {
        const f32* lpSamples = apSource + luPosition;
        const f32 lfPrevious = lpSamples[-1];
        const f32 lfCurrent = lpSamples[0];
        const f32 lfNext = lpSamples[1];
        const f32 lfFollowing = lpSamples[2];
        const f32 lfDelta = lfCurrent - lfNext;
        const f32 lfSlope = (lfNext - lfPrevious) * 0.5f;
        const f32 lfQuadraticHigh = lfNext * 2.0f + lfPrevious;
        const f32 lfQuadraticLow = lfCurrent * 5.0f + lfFollowing;
        const f32 lfQuadratic = lfQuadraticHigh - lfQuadraticLow * 0.5f;
        const f32 lfCubicBase = lfDelta * 3.0f - lfPrevious;
        const f32 lfCubic = (lfCubicBase + lfFollowing) * 0.5f;

        const f32 lfPhase = static_cast<f32>(luFraction) * KF_PHASE_TO_FLOAT;
        const f32 lfPhase2 = lfPhase * lfPhase;
        const f32 lfPhase3 = lfPhase2 * lfPhase;
        const f32 lfQuadraticTerm = lfQuadratic * lfPhase2;
        const f32 lfCurve = lfCubic * lfPhase3 + lfQuadraticTerm;
        const f32 lfInterpolated = lfSlope * lfPhase + lfCurve;
        apDest[i] = lfInterpolated + lfCurrent;

        const u32 luAdvanced = luFraction + luPitch;
        luPosition += luAdvanced >> 16;
        luFraction = luAdvanced & 0xFFFF;
    }
    *apPosition = luPosition;
    *apFraction = luFraction << 16;
}

static void Remember(RSFSTATE& arFilter, const f32* apSamples)
{
    for (s32 i = 0; i < 4; ++i)
        arFilter.history[i] = apSamples[i];
}

static void ClearHistory(RSFSTATE& arFilter)
{
    if (!arFilter.firstdone)
        arFilter.firstdone = 1;
    for (s32 i = 0; i < 4; ++i)
        arFilter.history[i] = 0.0f;
}

// ARTIST 0x82B7B010 (the audio MAP: ?SFILTER_rsf@@YAHPAXH00H@Z, a global function of the library).
int SFILTER_rsf(void* apState, int aiCount, void* apScratch, void* apDest, int)
{
    RSFSTATE& lrFilter = *static_cast<RSFSTATE*>(apState);
    f32* lpScratch = static_cast<f32*>(apScratch);
    f32* lpDest = static_cast<f32*>(apDest);
    s32 liRequested = aiCount;
    s32 liResult = aiCount;
    if (lrFilter.incr16_16 == 0x10000)
    {
        if (lrFilter.firstdone)
        {
            for (s32 i = lrFilter.centersample; i < 4; ++i)
                *lpDest++ = lrFilter.history[i];
        }
        else
        {
            liRequested += 4 - lrFilter.centersample;
        }

        SFILTERNODE* lpNext = lrFilter.sfn.pfnnext;
        if (lpNext)
            liResult = lpNext->filterfn(lpNext, liRequested, lpScratch, lpDest, lrFilter.sfn.requester);
        if (liResult <= 0)
        {
            ClearHistory(lrFilter);
            return liResult;
        }

        const s32 liTail = aiCount - (lrFilter.firstdone ? 4 : lrFilter.centersample);
        if (!lrFilter.firstdone)
            lrFilter.firstdone = 1;
        Remember(lrFilter, lpDest + liTail);
        return aiCount;
    }

    const u32 luPitch = lrFilter.incr16_16;
    liRequested = (luPitch * static_cast<u32>(aiCount) + lrFilter.acc16_16) >> 16;
    f32* lpInput = lpScratch;
    if (lrFilter.firstdone)
    {
        for (s32 i = 0; i < 4; ++i)
            *lpInput++ = lrFilter.history[i];
    }
    else
    {
        liRequested += 4 - lrFilter.centersample;
        for (s32 i = 0; i < lrFilter.centersample; ++i)
            *lpInput++ = 0.0f;
    }

    SFILTERNODE* lpNext = lrFilter.sfn.pfnnext;
    if (liRequested > 0 && lpNext)
    {
        liResult = lpNext->filterfn(lpNext, liRequested, lpDest, lpInput, lrFilter.sfn.requester);
        if (liResult <= 0)
        {
            ClearHistory(lrFilter);
            return liResult;
        }
    }

    if (lrFilter.firstdone)
        lpInput += lrFilter.centersample - 4;
    else
        lrFilter.firstdone = 1;
    u32 luPosition = 0;
    u32 luFraction = lrFilter.acc16_16 << 16;
    lrFilter.rsf(aiCount, lpInput, lpDest, &luPosition, &luFraction, luPitch >> 16, luPitch << 16);
    lrFilter.acc16_16 = (luPosition << 16) | (luFraction >> 16);
    Remember(lrFilter, lpInput + (static_cast<s32>(lrFilter.acc16_16 >> 16) - lrFilter.centersample));
    lrFilter.acc16_16 &= 0xFFFF;
    return aiCount;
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
            System::GetInstance()->Alloc(sizeof(RSFSTATE), "Resample Filter State", 16, 0));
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
