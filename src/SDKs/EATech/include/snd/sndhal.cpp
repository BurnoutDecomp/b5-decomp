// ============================================================================
// SDKs/EATech/include/snd/sndhal.cpp
//
// Snd9::Hal's volume and pan functions. The class and every member name are the X360 audio PDB's (a class of static
// members; SetVol / SetPan / SetVolInternal return void); the PowerPC asm is authoritative for the bodies. No
// LegacySrc source and no DecFIGS DWARF exist for this TU.
//   Snd9::Hal::SetPan          @ 0x82B7F910
//   Snd9::Hal::SetVol          @ 0x82B7E5F0
//   Snd9::Hal::SetVolInternal  @ 0x82B7D228
// ============================================================================

#include "SDKs/EATech/include/snd/sndhal.h"

// The azimuth -> per-speaker-balance distributor (the audio MAP lists it as ?SNDI_aztospkrvol@@YAXHQAM@Z, a plain
// function of the library; its body is in snd_panning_x360.cpp).
extern "C" void SNDI_aztospkrvol(u16 auPanPosition, SNDDRVVOICE* apDest);

namespace Snd9
{

s32 gMaxFxBuses = 1;           // ARTIST 0x82F883D0
u8 gTotalOutputChannels = 0;   // ARTIST 0x83277660
f32 gMasterVol = 1.0f;         // ARTIST 0x82F883CC

// ----------------------------------------------------------------------------
// Snd9::Hal::SetVolInternal @ 0x82B7D228
// ----------------------------------------------------------------------------
void Hal::SetVolInternal(int aiChannel)
{
    CHANPUB& lrChannel = sndgs.chan[aiChannel];

    // The signed dry level goes through fcfid (int64 -> double) purely to convert the integer; it is a plain float
    // conversion. The scale is the literal 1/127 at 0x82156410 (0x3C010204).
    const f32 lfScaledVol =
        static_cast<f32>(lrChannel.drylevel) * lrChannel.finalvol * 0.0078740157f;

    SNDDRVVOICE& lrPan = snddrv.voice[aiChannel];
    // ARTIST 0x82B7D2A4 / 0x82B7D2C0 reloads sndmix.smv before each of the two stores of an iteration, so the voice
    // is addressed through the member each time.
    for (int liSpeaker = 0; liSpeaker < gTotalOutputChannels; ++liSpeaker)
    {
        sndmix.smv[aiChannel].drybusgain[liSpeaker] = lrPan.balances[liSpeaker] * lfScaledVol;
        sndmix.smv[aiChannel].gainchanged = 1;
    }
}

// ----------------------------------------------------------------------------
// Snd9::Hal::SetVol @ 0x82B7E5F0
// ----------------------------------------------------------------------------
void Hal::SetVol(int aiChannel)
{
    SetVolInternal(aiChannel);

    // ARTIST 0x82B7E638..0x82B7E66C reloads sndgs.chan and sndmix.smv in every iteration (the stores may alias their
    // pointers): the record's address is formed once per iteration and both of its fields read from it (0x82B7E650,
    // 0x82B7E654), the voice is addressed through the member for each store.
    for (int liOutput = 0; liOutput < gMaxFxBuses; ++liOutput)
    {
        CHANPUB& lrChannel = sndgs.chan[aiChannel];
        sndmix.smv[aiChannel].wetbusgain[liOutput] = lrChannel.pFxVolume[liOutput].fxLevel * lrChannel.finalvol;
        sndmix.smv[aiChannel].gainchanged = 1;
    }
}

// ----------------------------------------------------------------------------
// Snd9::Hal::SetPan @ 0x82B7F910
// ----------------------------------------------------------------------------
void Hal::SetPan(int aiChannel)
{
    CHANPUB& lrChannel = sndgs.chan[aiChannel];
    SNDDRVVOICE& lrPan = snddrv.voice[aiChannel];

    if (lrChannel.isLfe)
    {
        // An LFE channel: clear the active speaker balances and force the last slot (+0x14) to unity.
        for (int liSpeaker = 0; liSpeaker < gTotalOutputChannels; ++liSpeaker)
        {
            lrPan.balances[liSpeaker] = 0.0f;
        }
        lrPan.balances[5] = 1.0f;
    }
    else
    {
        // Derive the per-speaker balances from the channel azimuth.
        SNDI_aztospkrvol(lrChannel.azimuth, &lrPan);
    }

    SetVol(aiChannel);
}

} // namespace Snd9
