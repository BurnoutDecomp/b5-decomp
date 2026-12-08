#pragma once
#include "types.hpp"
namespace Snd9 {
    extern f32 gafSpeakerAzimuths[6];
    extern u8* gapAzimuthToSpeaker[6];
    extern u8* gpAzimuthToSpeakerStorage;
    extern u32 gauRandomSeeds[6];
    extern f32 gfSystemScale;
}
extern "C" void SNDI_spkrconfig();
extern "C" void SNDI_precalcaztospkrvol();
extern "C" void SNDI_freespkrtable();
extern "C" s32 SNDPLATFORM_init();
extern "C" s32 SNDPLATFORM_restore();
extern "C" s32 SNDSYSI_init();
extern "C" s32 SNDSYS_restore();
