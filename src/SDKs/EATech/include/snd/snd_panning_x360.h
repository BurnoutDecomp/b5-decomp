#pragma once
#include "types.hpp"
// The library's writable configuration cells, named as the audio MAP names them (global scope unless noted).
namespace Snd9 {
    extern f32 gSpeakerPositions[6];     // ARTIST 0x83277624
}
extern u8* sndaztospkr[6];               // ARTIST 0x83277700
extern u8* sndaztospkr_buf;              // ARTIST 0x83277C94
extern u32 SNDIrandseed[6];              // ARTIST 0x832776E8
extern u32 SNDIrandseedorig[6];          // the initial seeds (the audio MAP's .data array)
extern "C" void SNDI_spkrconfig();
extern "C" void SNDI_precalcaztospkrvol();
extern "C" void SNDI_freespkrtable();
extern "C" s32 SNDPLATFORM_init();
extern "C" s32 SNDPLATFORM_restore();
extern "C" s32 SNDSYSI_init();
extern "C" s32 SNDSYS_restore();
