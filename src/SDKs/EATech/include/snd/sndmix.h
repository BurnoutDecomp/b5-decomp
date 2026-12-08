#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"
#include <cstddef>

// The sound allocator hooks the audio MAP names Snd::CODANew / Snd::CODADelete (MIX_create installs SNDI_New /
// SNDI_Delete) and Snd::Coda::gpMemCpy (the copy hook; ARTIST 0x82F883DC initially points at memcpy).
namespace Snd
{
    extern void* (*CODANew)(u32 auSize);                    // ARTIST 0x83277830
    extern void (*CODADelete)(void* apBlock);               // ARTIST 0x83277834
    namespace Coda
    {
        extern void* (*gpMemCpy)(void* apDest, const void* apSource, u32 auBytes);
    }
}

// The mixer's state is the library's public structures sndmix / sndfx / snddrv and the CListStack fxBusesLinkList
// (sndtypes.h); the audio MAP's signatures of its functions follow.
extern "C" void* SNDI_New(u32 auSize);
extern "C" void SNDI_Delete(void* apBlock);
extern "C" void MIX_create(const MIXCONFIG* apParams);
extern "C" void MIX_destroy();
extern "C" void MIX_audio(f32* const* appChannels, s32 aiSampleCount);
extern "C" void MIX_setpitch(s32 aiVoice, s32 aiPitch);
extern "C" void MIX_stop(s32 aiVoice);
