#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"

namespace Snd9
{
    extern f32 gVariableTimerPeriod;         // ARTIST 0x83277644
}

// The audio MAP lists these two with C++ linkage (?SNDSYS_entercritical@@YAXXZ, ?SNDSYS_leavecritical@@YAXXZ).
void SNDSYS_entercritical();
void SNDSYS_leavecritical();
extern "C" s32 SNDSYS_getopts(SNDSYSOPTS* apOptions);
extern "C" s32 SNDSYS_setopts(SNDSYSOPTS* apOptions);
extern "C" s32 SNDSYSI_chanpubinit();
extern "C" s32 SNDVOICEI_get(s32 aiVoiceHandle);
extern "C" void SNDVOICEI_free(s32 aiVoice);
extern "C" s32 SNDVOICEI_alloc(s32 aiVoicesNeeded, s32 aiPriority, s32* apHandle, s32 aiMinVoiceRange,
                               s32 aiMaxVoiceRange);
extern "C" s32 SNDDRV_getsamplechan(s32 aiVoice);
extern "C" void SNDSYS_service();
extern "C" void SNDSYSI_100hzserver();
extern "C" void SNDSYSI_variabletimerservice();
extern "C" s32 SNDSYS_restore();
