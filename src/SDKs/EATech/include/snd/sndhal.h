#ifndef SDKS_EATECH_SND_SNDHAL_H
#define SDKS_EATECH_SND_SNDHAL_H

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"
#include "SDKs/EATech/include/snd/sndservice.h"
#include <cstddef>
#include <string.h>

// ============================================================================
// SDKs/EATech/include/snd/sndhal.h  (the audio library's hardware abstraction class)
//
// The X360 audio PDB declares `Snd9::Hal` as a class of static members only (SetCustomFx, Reset, SetFxOutputLevel,
// SetVolInternal (private), SetDry, SetPan, SetVol; every volume / pan function returns void). The per-channel tables the
// functions use are members of the library's public structures, not globals of the class:
//   sndgs.chan      the common voice records (CHANPUB, sndtypes.h)
//   snddrv.voice    the per-speaker balances of each voice (SNDDRVVOICE)
//   sndmix.smv      the mixer's voices (SNDMIXVOICE)
// and two plain globals of the Snd9 namespace, named by the audio MAP: gMaxFxBuses (the number of FX buses, an int
// initialised to 1: ARTIST 0x82F883D0) and gTotalOutputChannels (a byte: ARTIST 0x83277660).
//     Snd9::Hal::SetPan          @ 0x82B7F910
//     Snd9::Hal::SetVol          @ 0x82B7E5F0
//     Snd9::Hal::SetVolInternal  @ 0x82B7D228
// ============================================================================

namespace Snd9
{
extern s32 gMaxFxBuses;             // ARTIST 0x82F883D0 (initially 1)
extern u8 gTotalOutputChannels;     // ARTIST 0x83277660
extern f32 gMasterVol;              // ARTIST 0x82F883CC (initially 1.0f)

// The default azimuth of each leg, one row per channel count (the audio MAP's Snd9::gAzimuthSpacingsLut: ARTIST
// 0x8214B360, 36 bytes), in 1/256 of the 16-bit azimuth range.
extern const u8 gAzimuthSpacingsLut[6][6];

// The PDB's Snd9::Util (static members only; only the members a body here defines are declared).
class Util
{
public:
    // @ 0x82B732C8. Give every leg of the channel its default azimuth for the channel's leg count.
    static void SetDefaultAzimuths(CHANPUB* apChannel);

    // The audio PDB's inline Az65536To360 (sndcmn.h, float (unsigned short azimuth)): a 16-bit azimuth in degrees, 360 / 65536
    // (0x820AD9B0). ARTIST expands it in SNDI_precalcaztospkrvol (0x82B7CCAC..0x82B7CCC8).
    static f32 Az65536To360(u16 azimuth) { return static_cast<f32>(azimuth) * 0.0054931640625f; }

    // The audio PDB's inline MemCpy (sndcmn.h:1279, void* (void* pDst, const void* pSrc, unsigned bytes)). The players read the
    // fields of a file header through it: with a constant count ARTIST expands it byte by byte through the destination's address
    // (wavePlayMem 0x82B84974..0x82B849D0, aiffPlayMem 0x82B8327C..0x82B832D8) and calls memcpy for ten bytes (0x82B83314).
    static void* MemCpy(void* apDst, const void* apSrc, unsigned int auBytes) { return memcpy(apDst, apSrc, auBytes); }

    // @ 0x82B74570. Grow a buffer (first size: the request; then doubling) and move its contents over.
    static void ReallocBuf(void** appBuffer, s32* apCurSize, s32 aiNewMinSize, s32 aiSizeofDataType);

    // The audio PDB lists AddVariableTimerClient as inline too (one parameter, pClient; 44 bytes in the PDB's build):
    // the client goes at the head of the services list (mp3PlayFile 0x82B84064..0x82B84088).
    static void AddVariableTimerClient(VariableTimerClient* apClient)
    {
        gVariableTimerList.Push(&apClient->ln);
    }

    // The audio MAP lists RemoveVariableTimerClient as an inline function (`f i`); ARTIST keeps no copy and expands it in
    // its callers (mp3Stop 0x82B81E68..0x82B81EA8). The client leaves the list (the 68 bytes the PDB gives it); the caller
    // tests and clears it.
    static void RemoveVariableTimerClient(VariableTimerClient* apClient)
    {
        gVariableTimerList.Remove(&apClient->ln);
    }
};

class Hal
{
public:
    // @ 0x82B7F910. An LFE channel clears its per-speaker balances and forces the last slot to unity; any other
    // channel derives them from its azimuth (SNDI_aztospkrvol). Then SetVol.
    static void SetPan(int aiChannel);

    // @ 0x82B7E5F0. SetVolInternal, then each wet bus gain = the channel's FX level * its final volume.
    static void SetVol(int aiChannel);

private:
    // @ 0x82B7D228. Each speaker's dry bus gain = its balance * (dry level * final volume / 127).
    static void SetVolInternal(int aiChannel);
};

} // namespace Snd9

#endif // SDKS_EATECH_SND_SNDHAL_H
