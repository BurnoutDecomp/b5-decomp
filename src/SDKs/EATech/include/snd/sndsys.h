#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"
#include "rw/audio/core/PlugIn.h"

namespace Snd9
{
    extern f32 gVariableTimerPeriod;         // ARTIST 0x83277644
}

// The audio MAP lists these two with C++ linkage (?SNDSYS_entercritical@@YAXXZ, ?SNDSYS_leavecritical@@YAXXZ).
void SNDSYS_entercritical();
void SNDSYS_leavecritical();

// The audio PDB's inline memory helpers (sndcmn.h; void* (char* id, int size) and void (void* pAddr)): every allocation of the
// library goes through the audio System's allocator with 16-byte alignment. ARTIST expands them in their callers (the
// size is formed before the name: 0x82B7CC10, 0x82B7CC14).
inline void* SNDMEMI_alloc(const char* id, s32 size)
{
    return rw::audio::core::System::GetInstance()->Alloc(size, id, 16, 0);
}

inline void SNDMEMI_free(void* pAddr)
{
    rw::audio::core::System::GetInstance()->Free(pAddr, 0);
}
extern "C" s32 SNDSYS_getopts(SNDSYSOPTS* apOptions);
extern "C" s32 SNDSYS_setopts(SNDSYSOPTS* apOptions);
extern "C" s32 SNDSYSI_chanpubinit();
extern "C" s32 SNDVOICEI_get(s32 aiVoiceHandle);
extern "C" void SNDVOICEI_free(s32 aiVoice);
extern "C" s32 SNDVOICEI_alloc(s32 aiVoicesNeeded, s32 aiPriority, s32* apHandle, s32 aiMinVoiceRange,
                               s32 aiMaxVoiceRange);
extern "C" s32 SNDDRV_getsamplechan(s32 aiVoice);

// The audio PDB's SNDDRV_getmastervoice (int (int voice)): the voice whose handle a voice belongs to. ARTIST keeps no copy; it
// is expanded in the packet filters' init functions (0x82B7CB20..0x82B7CB4C).
inline int SNDDRV_getmastervoice(int voice)
{
    const int master = sndgs.chan[voice].masterchan;
    if (master == -1)
        return voice;
    return master;
}
extern "C" void SNDSYS_service();
extern "C" void SNDSYSI_100hzserver();
extern "C" void SNDSYSI_variabletimerservice();
extern "C" s32 SNDSYS_restore();
