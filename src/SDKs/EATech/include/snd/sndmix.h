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
extern "C" void MIX_play(s32 aiVoice);
extern "C" void MIX_playinit(s32 aiVoice, s32 aiSampleRep, s32 aiPlayType, void* apSample, void* apLoopStart,
                             void* apTsData, s32 aiNumChan, s32 aiTotalFrames, s32 aiSustainStart, s32 aiSustainEnd,
                             s32 aiPlatformVer, s32 aiRequester);
int SFILTER_timestretchinit(TIMESTRETCHSTATE* apState, u8* apSideband, s32 aiVoice);

// The low-pass / high-pass filters (the audio MAP lists them as C++ functions of the library, sndfir.cpp), the filter
// chain's list functions and the mixer's two switches.
extern "C" void SFILTER_add(SFILTERNODE** appHead, SFILTERNODE* apFilter);
extern "C" void SFILTER_remove(SFILTERNODE** appHead, SFILTERNODE* apFilter);
void calcFIRCoeffs(SNDFIRSTATE* apFir, s32 aiType);
void SNDI_fir8(SNDFIRSTATE* apFir, s32 aiCount, void* apIn, void* apOut);
void SNDI_fir8init(SNDFIRSTATE* apFir);
int SFILTER_lpfRC(void* apState, s32 aiCount, void* apSource, void* apDest, s32 aiRequester);
int SFILTER_createLPFRC(LPFRCSTATE* apState);
void SFILTER_modifyLPFRC(LPFRCSTATE* apState, s32* apParams);
int SFILTER_hpfFIR8(void* apState, s32 aiCount, void* apSource, void* apDest, s32 aiRequester);
int SFILTER_createHPFFIR8(HPFSTATE* apState);
void SFILTER_modifyHPFFIR8(HPFSTATE* apState, s32* apParams);
void MIX_setlowpass(s32 aiVoice, f32 afFrequency);
void MIX_sethighpass(s32 aiVoice, s32 aiFrequency);
