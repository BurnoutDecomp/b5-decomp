#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/snd_panning_x360.h"
#include "SDKs/EATech/include/snd/sndsys.h"

// The audio library's low-pass and high-pass filters: the RC low-pass, the eight-tap symmetric FIR, and the
// coefficient designer the FIR's modify function calls. Every name is the audio MAP's (rwaudiocore_9) and every
// signature is the MAP's too; the bodies are written from ARTIST's bytes, which the audio PDB's SNDFIRSTATE /
// LPFRCSTATE / HPFSTATE structures (sndtypes.h) give names to. No debug information covers the library.

// ARTIST 0x82B7AB20 (the audio MAP: ?calcFIRCoeffs@@YAXPAUSNDFIRSTATE@@H@Z). Windowed-sinc design of the five distinct
// taps of an eight-tap symmetric FIR: aiType 2 low-pass at cutHigh, 3 high-pass at cutLow (spectral inversion), 4
// band-pass between the two. Ideal response, a Hamming window (0.54 - 0.46 * cos(i * pi / 4), the literals at 0x8214B1DC
// and 0x8214B1D8), then a unity-gain scale of the whole tap set.
void calcFIRCoeffs(SNDFIRSTATE* apFir, s32 aiType)
{
    if (aiType == 3 || aiType == 4)
    {
        // 0x820054C8: the high cut-off is limited to 0.8.
        if (apFir->cutLow > 0.8f)
            apFir->cutLow = 0.8f;
    }

    // ARTIST lays the three design arms out band-pass, high-pass, low-pass (0x82B7AB80 / 0x82B7AC0C / 0x82B7AC64) behind a
    // compare chain on 2, 3, 4: a switch with the cases in that source order.
    switch (aiType)
    {
    case 4:
        apFir->coef[4] = apFir->cutHigh - apFir->cutLow;
        for (s32 i = 1; i <= 4; ++i)
        {
            // 0x820FEC5C: pi.
            const f32 lfAngle = static_cast<f32>(i) * 3.1415927f;
            const f32 lfSinc = SNDI_sin(((apFir->cutHigh - apFir->cutLow) * lfAngle) * 0.5f) / lfAngle;
            apFir->coef[4 - i] = (lfSinc * SNDI_cos(((apFir->cutHigh + apFir->cutLow) * lfAngle) * 0.5f)) * 2.0f;
        }
        break;
    case 3:
        apFir->coef[4] = apFir->cutLow;
        for (s32 i = 1; i <= 4; ++i)
        {
            // 0x820FEC5C: pi.
            const f32 lfAngle = static_cast<f32>(i) * 3.1415927f;
            apFir->coef[4 - i] = SNDI_sin(apFir->cutLow * lfAngle) / lfAngle;
        }
        break;
    case 2:
        apFir->coef[4] = apFir->cutHigh;
        for (s32 i = 1; i <= 4; ++i)
        {
            // 0x820FEC5C: pi.
            const f32 lfAngle = static_cast<f32>(i) * 3.1415927f;
            apFir->coef[4 - i] = SNDI_sin(apFir->cutHigh * lfAngle) / lfAngle;
        }
        break;
    }

    // 0x82008064: pi / 4. The window stage is a switch too: the high-pass arm first (0x82B7AD00), then the arm the
    // low-pass and band-pass share (0x82B7AD4C, reached from two compares).
    f32 lfSum = 0.0f;
    // One counter serves the window loop and the scaling loop: it decides the operand order at 0x82B7ADDC.
    s32 i;
    for (i = 0; i <= 4; ++i)
    {
        if (aiType == 2 || aiType == 4)
        {
            // 0x8214B1DC (0.54f), 0x8214B1D8 (0.46f) and 0x82008064 (pi / 4).
            apFir->coef[i] = (0.54f - SNDI_cos(static_cast<f32>(i) * 0.7853982f) * 0.46f) * apFir->coef[i];
            lfSum = apFir->coef[i] + lfSum;
        }
        else if (aiType == 3)
        {
            // 0x8214B1DC (0.54f), 0x8214B1D8 (0.46f) and 0x82008064 (pi / 4).
            apFir->coef[i] = -((0.54f - SNDI_cos(static_cast<f32>(i) * 0.7853982f) * 0.46f) * apFir->coef[i]);
            if (i % 2 == 0)
                lfSum = apFir->coef[i] + lfSum;
            else
                lfSum = lfSum - apFir->coef[i];
        }
    }

    if (aiType == 3)
    {
        lfSum = lfSum + 1.0f;
        apFir->coef[4] = apFir->coef[4] + 1.0f;
    }

    f32 lfGain = lfSum * 2.0f - apFir->coef[4];
    if (lfGain < 0.0f)
        lfGain = lfGain * -1.0f;
    lfGain = 1.0f / lfGain;
    for (i = 0; i < 5; ++i)
        apFir->coef[i] = lfGain * apFir->coef[i];
}

// ARTIST 0x82B7AE08 (the audio MAP: ?SNDI_fir8@@YAXPAUSNDFIRSTATE@@HPAX1@Z). One output sample per input: the eight
// history samples and the new one pair up symmetrically around the centre tap (history[3]); ARTIST fuses the
// multiply-adds in the order below. The history then shifts by one.
void SNDI_fir8(SNDFIRSTATE* apFir, s32 aiCount, void* apIn, void* apOut)
{
    const f32* lpIn = static_cast<const f32*>(apIn);
    f32* lpOut = static_cast<f32*>(apOut);
    for (s32 i = 0; i < aiCount; ++i)
    {
        lpOut[i] = (apFir->history[2] + apFir->history[4]) * apFir->coef[3] +
                   (apFir->history[7] + lpIn[i]) * apFir->coef[0] +
                   (apFir->history[5] + apFir->history[1]) * apFir->coef[2] +
                   (apFir->history[0] + apFir->history[6]) * apFir->coef[1] +
                   apFir->history[3] * apFir->coef[4];
        apFir->history[7] = apFir->history[6];
        apFir->history[6] = apFir->history[5];
        apFir->history[5] = apFir->history[4];
        apFir->history[4] = apFir->history[3];
        apFir->history[3] = apFir->history[2];
        apFir->history[2] = apFir->history[1];
        apFir->history[1] = apFir->history[0];
        apFir->history[0] = lpIn[i];
    }
}

// ARTIST 0x82B7AED0 (the audio MAP: ?SFILTER_lpfRC@@YAHPAXH00H@Z). A one-pole RC low-pass: the upstream filter fills
// the input buffer first (it is handed the two buffers the other way round, 0x82B7AEFC..0x82B7AF10), then
// acc = leakage * acc + in * inverse is written to the output for every sample.
int SFILTER_lpfRC(void* apState, s32 aiCount, void* apSource, void* apDest, s32)
{
    LPFRCSTATE* lpState = static_cast<LPFRCSTATE*>(apState);
    f32* lpIn = static_cast<f32*>(apSource);
    f32* lpOut = static_cast<f32*>(apDest);
    if (lpState->sfn.pfnnext)
    {
        const s32 liResult = lpState->sfn.pfnnext->filterfn(lpState->sfn.pfnnext, aiCount, apDest, apSource,
                                                              lpState->sfn.requester);
        if (liResult <= 0)
            return liResult;
    }
    // ARTIST forms &lpf (addi r9,r31,0x1C, 0x82B7AF1C) once the upstream call has returned and addresses the three
    // cells through it; the state pointer is not live in the loop.
    LPFRC* lpFilter = &lpState->lpf;
    for (s32 i = 0; i < aiCount; ++i)
    {
        lpFilter->accumulator = (lpFilter->leakage * lpFilter->accumulator + lpFilter->inverse * lpIn[i]);
        lpOut[i] = lpFilter->accumulator;
    }
    return aiCount;
}

// The audio MAP's ?SFILTER_createLPFRC@@YAHPAULPFRCSTATE@@@Z. ARTIST keeps no copy: MIX_setlowpass 0x82B7BD50 expands it
// (0x82B7BDE0..0x82B7BE14: the accumulator, the four list links, the clean flag, the restore callback and the filter
// callback are stored in that order, after the caller's own priority and requester stores), as MIX_setpitch expands
// nothing but calls SFILTER_rsfinit. The int return is the MAP's; no caller reads it.
int SFILTER_createLPFRC(LPFRCSTATE* apState)
{
    apState->lpf.accumulator = 0.0f;
    apState->sfn.pfnnext = 0;
    apState->sfn.pfnnext2 = 0;
    apState->sfn.pfnprev1 = 0;
    apState->sfn.pfnprev2 = 0;
    apState->sfn.clean = 0;
    apState->sfn.restorefn = 0;
    apState->sfn.filterfn = SFILTER_lpfRC;
    return 0;
}

// ARTIST 0x82B7AF70 (the audio MAP: ?SFILTER_modifyLPFRC@@YAXPAULPFRCSTATE@@PAH@Z). Three integers: the cut-off and the
// sample rate (the pole's input gain = 2 * cutoff / rate, the leakage its complement) and a gain in 1/256 that scales
// both (0x820B1B64 = 1/256; the literals 2.0 and 1.0 are 0x82001D9C and 0x82001C98).
void SFILTER_modifyLPFRC(LPFRCSTATE* apState, s32* apParams)
{
    apState->lpf.inverse = (static_cast<f32>(apParams[0]) * 2.0f) / static_cast<f32>(apParams[1]);
    apState->lpf.leakage = 1.0f - apState->lpf.inverse;
    // 0x820B1B64: 1/256.
    apState->lpf.inverse = (static_cast<f32>(apParams[2]) * apState->lpf.inverse) * 0.00390625f;
    // 0x820B1B64: 1/256.
    apState->lpf.leakage = (static_cast<f32>(apParams[2]) * apState->lpf.leakage) * 0.00390625f;
}

// ARTIST 0x82B7EC80 (the audio MAP: ?SFILTER_hpfFIR8@@YAHPAXH00H@Z). The same upstream hand-off as the RC low-pass; the
// FIR then runs over the count the upstream filter produced.
int SFILTER_hpfFIR8(void* apState, s32 aiCount, void* apSource, void* apDest, s32)
{
    HPFSTATE* lpState = static_cast<HPFSTATE*>(apState);
    s32 liCount = aiCount;
    if (lpState->sfn.pfnnext)
    {
        liCount = lpState->sfn.pfnnext->filterfn(lpState->sfn.pfnnext, aiCount, apDest, apSource,
                                                 lpState->sfn.requester);
        if (liCount <= 0)
            return liCount;
    }
    SNDI_fir8(&lpState->fir, liCount, apSource, apDest);
    return liCount;
}

// The audio MAP's ?SNDI_fir8init@@YAXPAUSNDFIRSTATE@@@Z (0x30 bytes there): clear the eight history samples. ARTIST
// keeps no copy; MIX_sethighpass 0x82B7F3A8 expands it as eight float stores from the zero register
// (0x82B7F460..0x82B7F47C), after the filter node's own stores.
void SNDI_fir8init(SNDFIRSTATE* apFir)
{
    apFir->history[0] = 0.0f;
    apFir->history[1] = 0.0f;
    apFir->history[2] = 0.0f;
    apFir->history[3] = 0.0f;
    apFir->history[4] = 0.0f;
    apFir->history[5] = 0.0f;
    apFir->history[6] = 0.0f;
    apFir->history[7] = 0.0f;
}

// The audio MAP's ?SFILTER_createHPFFIR8@@YAHPAUHPFSTATE@@@Z, expanded by MIX_sethighpass 0x82B7F3A8 (0x82B7F444..0x82B7F47C:
// the four list links, the clean flag, the restore and filter callbacks, then SNDI_fir8init); ARTIST keeps no copy and
// nothing reads the return.
int SFILTER_createHPFFIR8(HPFSTATE* apState)
{
    apState->sfn.pfnnext = 0;
    apState->sfn.pfnnext2 = 0;
    apState->sfn.pfnprev1 = 0;
    apState->sfn.pfnprev2 = 0;
    apState->sfn.clean = 0;
    apState->sfn.restorefn = 0;
    apState->sfn.filterfn = SFILTER_hpfFIR8;
    SNDI_fir8init(&apState->fir);
    return 0;
}

// ARTIST 0x82B7ECE8 (the audio MAP: ?SFILTER_modifyHPFFIR8@@YAXPAUHPFSTATE@@PAH@Z; the ledger still holds the address as
// an export hole). The two integers are the cut-off (7 fractional bits) and the sample rate (8): their ratio is the
// low cut-off fraction, and the taps are redesigned as a high-pass (type 3).
void SFILTER_modifyHPFFIR8(HPFSTATE* apState, s32* apParams)
{
    apState->fir.cutLow = static_cast<f32>(apParams[0] >> 7) / static_cast<f32>(apParams[1] >> 8);
    calcFIRCoeffs(&apState->fir, 3);
}
