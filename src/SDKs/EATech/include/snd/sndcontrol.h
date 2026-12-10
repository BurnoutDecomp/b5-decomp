#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"

extern "C" s32 iSNDcalcpitch(s32 aiVoice);
extern "C" s32 SNDPLATFORM_setpitch(s32 aiVoice);
extern "C" s32 SNDPLATFORM_timemult(s32 aiVoice, s32 aiTimeMult);
extern "C" s32 SNDPLATFORM_packetplay(s32 aiVoice, s32 aiTimeMult, s32 aiLowPassCutoff, s32 aiHighPassCutoff,
                                      SNDSAMPLEATTR* apAttr);
// The audio MAP lists the filter platform calls as C++ functions of the library.
void SNDPLATFORM_lowpass(s32 aiVoice, s32 aiFrequency);
void SNDPLATFORM_highpass(s32 aiVoice, s32 aiFrequency);
extern "C" s32 iSNDcalcvol(s32 aiVoice);
extern "C" s32 iSNDpatchkey(s32 aiVoice, s32* apCursor);
extern "C" s32 SNDpitchmult(s32 aiVoiceHandle, s32 aiPitch);
extern "C" s32 SNDvol(s32 aiVoiceHandle, s32 aiVolume);
extern "C" s32 SNDfxlevel(s32 aiVoiceHandle, s32 aiBus, s32 aiLevel);
extern "C" s32 SNDCTRL_drylevel(s32 aiVoiceHandle, s32 aiLevel);
// The audio MAP lists the filter controls as C++ functions of the library.
s32 SNDCTRL_lowpass(s32 aiVoiceHandle, s32 aiFrequency);
s32 SNDCTRL_highpass(s32 aiVoiceHandle, s32 aiFrequency);
extern "C" s32 SNDstop(s32 aiVoiceHandle);
