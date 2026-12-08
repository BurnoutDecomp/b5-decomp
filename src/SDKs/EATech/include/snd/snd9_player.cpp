#include "SDKs/EATech/include/snd/snd9_player.h"

#include "SDKs/EATech/include/snd/sndcontrol.h"

// The generic player's per-format drivers, the setters and the pause / resume pair: each takes the player's PlayerState
// and the format's state, scales one setting to the SND API's integer (rounded half away from zero: the
// `x < 0 ? x - 0.5 : x + 0.5` of 0x82001CC0 / 0x82001DA0) and hands it to the handle the format keeps in sHandle.
// The three formats' bodies are the same text over different state structures (the audio MAP lists each under its
// own name, aiff*, mp3*, wave*, and ARTIST keeps nine separate copies of every setter).
namespace Snd9
{

// ARTIST 0x82B7FB18. The pitch is scaled by 4096.0f (0x821478DC) into SNDpitchmult's 4.12 fixed point.
Result aiffSetPitch(PlayerState* apPlayer, void* apState)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    // 0x821478DC: 4096.0f.
    f32 lfPitch = apPlayer->pitch * 4096.0f;
    if (lfPitch >= 0.0f)
        lfPitch += 0.5f;
    else
        lfPitch -= 0.5f;
    const s32 liPitch = static_cast<s32>(lfPitch);
    SNDpitchmult(lpState->sHandle, liPitch);
    return RESULT_OK;
}

// ARTIST 0x82B819A8. The dry level is scaled by 127.0f (0x820D6E84) into SNDCTRL_drylevel's integer.
Result aiffSetDry(PlayerState* apPlayer, void* apState)
{
    f32 lfDry = apPlayer->dry * 127.0f;
    if (lfDry >= 0.0f)
        lfDry += 0.5f;
    else
        lfDry -= 0.5f;
    SNDCTRL_drylevel(static_cast<AIFFSTATE*>(apState)->sHandle, static_cast<s32>(lfDry));
    return RESULT_OK;
}

// ARTIST 0x82B7DAF8. The bus's wet level is scaled by 127.0f into SNDfxlevel's integer.
Result aiffSetWet(PlayerState* apPlayer, int aiBus, void* apState)
{
    f32 lfWet = apPlayer->wet[aiBus] * 127.0f;
    if (lfWet >= 0.0f)
        lfWet += 0.5f;
    else
        lfWet -= 0.5f;
    SNDfxlevel(static_cast<AIFFSTATE*>(apState)->sHandle, aiBus, static_cast<s32>(lfWet));
    return RESULT_OK;
}

// ARTIST 0x82B7FB88. Pausing sets the pitch multiplier to zero (the voice stops advancing) and records the state.
Result aiffPause(void* apState)
{
    SNDpitchmult(static_cast<AIFFSTATE*>(apState)->sHandle, 0);
    static_cast<AIFFSTATE*>(apState)->status = STATUS_PAUSED;
    return RESULT_OK;
}

// ARTIST 0x82B7FBC8. Resuming re-applies the player's pitch and records the state.
Result aiffResume(PlayerState* apPlayer, void* apState)
{
    aiffSetPitch(apPlayer, apState);
    static_cast<AIFFSTATE*>(apState)->status = STATUS_PLAYING;
    return RESULT_OK;
}

// ARTIST 0x82B81A18. The volume is scaled by 127.0f into SNDvol's integer.
Result aiffSetVolume(PlayerState* apPlayer, void* apState)
{
    f32 lfVolume = apPlayer->volume * 127.0f;
    if (lfVolume >= 0.0f)
        lfVolume += 0.5f;
    else
        lfVolume -= 0.5f;
    SNDvol(static_cast<AIFFSTATE*>(apState)->sHandle, static_cast<s32>(lfVolume));
    return RESULT_OK;
}

// ARTIST 0x82B7FC00. The low-pass setting goes to SNDCTRL_lowpass rounded, unscaled.
Result aiffSetLowPass(PlayerState* apPlayer, void* apState)
{
    f32 lfLowPass = apPlayer->lowpass;
    if (lfLowPass >= 0.0f)
        lfLowPass += 0.5f;
    else
        lfLowPass -= 0.5f;
    SNDCTRL_lowpass(static_cast<AIFFSTATE*>(apState)->sHandle, static_cast<s32>(lfLowPass));
    return RESULT_OK;
}

// ARTIST 0x82B81A88. The high-pass setting goes to SNDCTRL_highpass rounded, unscaled.
Result aiffSetHighPass(PlayerState* apPlayer, void* apState)
{
    f32 lfHighPass = apPlayer->highpass;
    if (lfHighPass >= 0.0f)
        lfHighPass += 0.5f;
    else
        lfHighPass -= 0.5f;
    SNDCTRL_highpass(static_cast<AIFFSTATE*>(apState)->sHandle, static_cast<s32>(lfHighPass));
    return RESULT_OK;
}

// ARTIST 0x82B734C0. The state's status word.
Result aiffGetStatus(void* apState, Status* apStatus)
{
    *apStatus = static_cast<AIFFSTATE*>(apState)->status;
    return RESULT_OK;
}

// The audio MAP lists waveGetStatus as its own function (?waveGetStatus@Snd9@@YA?AW4Result@1@PAXPAW4Status@1@@Z).
// ARTIST's wave driver table slot 0x82F88054 holds 0x82B734C0, aiffGetStatus's address: the linker folded the two
// identical bodies (status word at +0xC in WAVESTATE as in AIFFSTATE). The fold is filed in msgs/sdk-r37-folds.json.
Result waveGetStatus(void* apState, Status* apStatus)
{
    *apStatus = static_cast<WAVESTATE*>(apState)->status;
    return RESULT_OK;
}

// ARTIST 0x82B7FC68. The pitch is scaled by 4096.0f (0x821478DC) into SNDpitchmult's 4.12 fixed point.
Result mp3SetPitch(PlayerState* apPlayer, void* apState)
{
    // 0x821478DC: 4096.0f.
    f32 lfPitch = apPlayer->pitch * 4096.0f;
    if (lfPitch >= 0.0f)
        lfPitch += 0.5f;
    else
        lfPitch -= 0.5f;
    SNDpitchmult(static_cast<MP3STATE*>(apState)->sHandle, static_cast<s32>(lfPitch));
    return RESULT_OK;
}

// ARTIST 0x82B81D68. The dry level is scaled by 127.0f (0x820D6E84) into SNDCTRL_drylevel's integer.
Result mp3SetDry(PlayerState* apPlayer, void* apState)
{
    f32 lfDry = apPlayer->dry * 127.0f;
    if (lfDry >= 0.0f)
        lfDry += 0.5f;
    else
        lfDry -= 0.5f;
    SNDCTRL_drylevel(static_cast<MP3STATE*>(apState)->sHandle, static_cast<s32>(lfDry));
    return RESULT_OK;
}

// ARTIST 0x82B7DC68. The bus's wet level is scaled by 127.0f into SNDfxlevel's integer.
Result mp3SetWet(PlayerState* apPlayer, int aiBus, void* apState)
{
    f32 lfWet = apPlayer->wet[aiBus] * 127.0f;
    if (lfWet >= 0.0f)
        lfWet += 0.5f;
    else
        lfWet -= 0.5f;
    SNDfxlevel(static_cast<MP3STATE*>(apState)->sHandle, aiBus, static_cast<s32>(lfWet));
    return RESULT_OK;
}

// ARTIST 0x82B7FCD8. Pausing sets the pitch multiplier to zero (the voice stops advancing) and records the state.
Result mp3Pause(void* apState)
{
    SNDpitchmult(static_cast<MP3STATE*>(apState)->sHandle, 0);
    static_cast<MP3STATE*>(apState)->status = STATUS_PAUSED;
    return RESULT_OK;
}

// ARTIST 0x82B7FD18. Resuming re-applies the player's pitch and records the state.
Result mp3Resume(PlayerState* apPlayer, void* apState)
{
    mp3SetPitch(apPlayer, apState);
    static_cast<MP3STATE*>(apState)->status = STATUS_PLAYING;
    return RESULT_OK;
}

// ARTIST 0x82B81EE0. The volume is scaled by 127.0f into SNDvol's integer.
Result mp3SetVolume(PlayerState* apPlayer, void* apState)
{
    f32 lfVolume = apPlayer->volume * 127.0f;
    if (lfVolume >= 0.0f)
        lfVolume += 0.5f;
    else
        lfVolume -= 0.5f;
    SNDvol(static_cast<MP3STATE*>(apState)->sHandle, static_cast<s32>(lfVolume));
    return RESULT_OK;
}

// ARTIST 0x82B7FD50. The low-pass setting goes to SNDCTRL_lowpass rounded, unscaled.
Result mp3SetLowPass(PlayerState* apPlayer, void* apState)
{
    f32 lfLowPass = apPlayer->lowpass;
    if (lfLowPass >= 0.0f)
        lfLowPass += 0.5f;
    else
        lfLowPass -= 0.5f;
    SNDCTRL_lowpass(static_cast<MP3STATE*>(apState)->sHandle, static_cast<s32>(lfLowPass));
    return RESULT_OK;
}

// ARTIST 0x82B81F50. The high-pass setting goes to SNDCTRL_highpass rounded, unscaled.
Result mp3SetHighPass(PlayerState* apPlayer, void* apState)
{
    f32 lfHighPass = apPlayer->highpass;
    if (lfHighPass >= 0.0f)
        lfHighPass += 0.5f;
    else
        lfHighPass -= 0.5f;
    SNDCTRL_highpass(static_cast<MP3STATE*>(apState)->sHandle, static_cast<s32>(lfHighPass));
    return RESULT_OK;
}

// ARTIST 0x82B73AD0. The state's status word.
Result mp3GetStatus(void* apState, Status* apStatus)
{
    *apStatus = static_cast<MP3STATE*>(apState)->status;
    return RESULT_OK;
}

// ARTIST 0x82B7FE50. The pitch is scaled by 4096.0f (0x821478DC) into SNDpitchmult's 4.12 fixed point.
Result waveSetPitch(PlayerState* apPlayer, void* apState)
{
    // 0x821478DC: 4096.0f.
    f32 lfPitch = apPlayer->pitch * 4096.0f;
    if (lfPitch >= 0.0f)
        lfPitch += 0.5f;
    else
        lfPitch -= 0.5f;
    SNDpitchmult(static_cast<WAVESTATE*>(apState)->sHandle, static_cast<s32>(lfPitch));
    return RESULT_OK;
}

// ARTIST 0x82B81FB8. The dry level is scaled by 127.0f (0x820D6E84) into SNDCTRL_drylevel's integer.
Result waveSetDry(PlayerState* apPlayer, void* apState)
{
    f32 lfDry = apPlayer->dry * 127.0f;
    if (lfDry >= 0.0f)
        lfDry += 0.5f;
    else
        lfDry -= 0.5f;
    SNDCTRL_drylevel(static_cast<WAVESTATE*>(apState)->sHandle, static_cast<s32>(lfDry));
    return RESULT_OK;
}

// ARTIST 0x82B7E110. The bus's wet level is scaled by 127.0f into SNDfxlevel's integer.
Result waveSetWet(PlayerState* apPlayer, int aiBus, void* apState)
{
    f32 lfWet = apPlayer->wet[aiBus] * 127.0f;
    if (lfWet >= 0.0f)
        lfWet += 0.5f;
    else
        lfWet -= 0.5f;
    SNDfxlevel(static_cast<WAVESTATE*>(apState)->sHandle, aiBus, static_cast<s32>(lfWet));
    return RESULT_OK;
}

// ARTIST 0x82B7FEC0. Pausing sets the pitch multiplier to zero (the voice stops advancing) and records the state.
Result wavePause(void* apState)
{
    SNDpitchmult(static_cast<WAVESTATE*>(apState)->sHandle, 0);
    static_cast<WAVESTATE*>(apState)->status = STATUS_PAUSED;
    return RESULT_OK;
}

// ARTIST 0x82B7FF00. Resuming re-applies the player's pitch and records the state.
Result waveResume(PlayerState* apPlayer, void* apState)
{
    waveSetPitch(apPlayer, apState);
    static_cast<WAVESTATE*>(apState)->status = STATUS_PLAYING;
    return RESULT_OK;
}

// ARTIST 0x82B82138. The volume is scaled by 127.0f into SNDvol's integer.
Result waveSetVolume(PlayerState* apPlayer, void* apState)
{
    f32 lfVolume = apPlayer->volume * 127.0f;
    if (lfVolume >= 0.0f)
        lfVolume += 0.5f;
    else
        lfVolume -= 0.5f;
    SNDvol(static_cast<WAVESTATE*>(apState)->sHandle, static_cast<s32>(lfVolume));
    return RESULT_OK;
}

// ARTIST 0x82B7FF38. The low-pass setting goes to SNDCTRL_lowpass rounded, unscaled.
Result waveSetLowPass(PlayerState* apPlayer, void* apState)
{
    f32 lfLowPass = apPlayer->lowpass;
    if (lfLowPass >= 0.0f)
        lfLowPass += 0.5f;
    else
        lfLowPass -= 0.5f;
    SNDCTRL_lowpass(static_cast<WAVESTATE*>(apState)->sHandle, static_cast<s32>(lfLowPass));
    return RESULT_OK;
}

// ARTIST 0x82B821A8. The high-pass setting goes to SNDCTRL_highpass rounded, unscaled.
Result waveSetHighPass(PlayerState* apPlayer, void* apState)
{
    f32 lfHighPass = apPlayer->highpass;
    if (lfHighPass >= 0.0f)
        lfHighPass += 0.5f;
    else
        lfHighPass -= 0.5f;
    SNDCTRL_highpass(static_cast<WAVESTATE*>(apState)->sHandle, static_cast<s32>(lfHighPass));
    return RESULT_OK;
}

} // namespace Snd9
