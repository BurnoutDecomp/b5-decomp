#ifndef SDKS_EATECH_SND_SNDHAL_H
#define SDKS_EATECH_SND_SNDHAL_H

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"
#include <cstddef>

// ============================================================================
// SDKs/EATech/include/snd/sndhal.h  (Snd9::Hal channel volume/pan home)
//
// EATech "Snd9" hardware-abstraction-layer channel mixer. Sibling of the sndo.h
// sample-player surface and the sndaems.h module-bank registry. This header is the
// canonical OWNING home for the Snd9::Hal channel-gain path reconstructed from
// BURNOUT_X360_ARTIST.XEX (the PowerPC asm is authoritative for every offset,
// width and side-effect; no LegacySrc source and no DecFIGS DWARF exist for this
// TU):
//     Snd9::Hal::SetPan          @ 0x82B7F910
//     Snd9::Hal::SetVol          @ 0x82B7E5F0
//     Snd9::Hal::SetVolInternal  @ 0x82B7D228
//
// The HAL keeps three parallel per-channel tables, each indexed by channel number:
//   * gpChannels    -- the source channel state (volume, sample level, pan info),
//   * gpChannelPan  -- the per-speaker pan gains a channel maps onto,
//   * gpMixChannels -- the mixer's per-speaker output gains + dirty flag.
// The tables themselves are allocated/initialised by the (not-yet-reconstructed)
// Snd9 HAL setup path; the functions here only read/write into them. `Snd9`/`Hal`
// are an EATech vendor boundary, so those identifiers are preserved verbatim per
// the naming convention.
//
// Layout follows the Xbox 360 channel and mixer array strides.
// ============================================================================

namespace Snd9
{
namespace Mix { struct FilterState; struct ResampleFilter; }
namespace Hal
{

// A channel's per-speaker pan gains (0x18 = 24 bytes, all f32 -> byte-exact). The
// reset path zeroes mafGain[0 .. numSpeakers-1] and forces mafGain[5] (+0x14) to
// unity, so index 5 is the reference/last-speaker slot.
struct SpeakerVol
{
    f32 mafGain[6]; // +0x00 .. +0x14  per-speaker gains
};
CGS_STATIC_ASSERT((sizeof(SpeakerVol) == 24), "Snd9::Hal::SpeakerVol must be 24 bytes");

// One mixer channel's computed output (X360 stride 0x5C). mafSpeakerGain holds the
// per-speaker gains SetVolInternal writes; mpOutputBuffer is the destination gain
// buffer SetVol writes through.
struct MixChannel
{
    u8   mucState;            // +0x00  native mixer voice state
    u8   mucDirty;            // +0x01  set to 1 whenever the gains are recomputed
    u8   mPad02[2];           // +0x02
    f32  mafPreviousSpeakerGain[6]; // +0x04  previous ramp gains
    f32  mafSpeakerGain[6];   // +0x1C  computed per-speaker gains
    f32* mpPreviousOutputGains; // +0x34  first per-output buffer from MIX_create
    f32* mpOutputBuffer;      // +0x38  destination gain buffer
    f32  mfLastSample;        // +0x3C
    Mix::FilterState* mpFilter; // +0x40
    u8   mPad44[0x50 - 0x44];
    Mix::ResampleFilter* mpResample; // +0x50
    u8   mPad54[0x5C - 0x54];
};
CGS_STATIC_ASSERT((sizeof(MixChannel) == 0x5C), "ARTIST mixer channel stride");
CGS_STATIC_ASSERT((offsetof(MixChannel, mafPreviousSpeakerGain) == 0x04), "ARTIST mixer previous gains");
CGS_STATIC_ASSERT((offsetof(MixChannel, mfLastSample) == 0x3C), "ARTIST mixer last sample");
CGS_STATIC_ASSERT((offsetof(MixChannel, mpFilter) == 0x40), "ARTIST mixer filter");
CGS_STATIC_ASSERT((offsetof(MixChannel, mpResample) == 0x50), "ARTIST mixer resampler");
CGS_STATIC_ASSERT((offsetof(MixChannel, mafSpeakerGain) == 0x1C), "ARTIST mixer speaker gains");
CGS_STATIC_ASSERT((offsetof(MixChannel, mpPreviousOutputGains) == 0x34), "ARTIST mixer previous output gains");
CGS_STATIC_ASSERT((offsetof(MixChannel, mpOutputBuffer) == 0x38), "ARTIST mixer output gains");

// The shared per-channel HAL tables + speaker/output counts. Owned here; the Snd9
// HAL setup path (its own not-yet-reconstructed TU) allocates/populates them, the
// mixer functions here only index into them.
extern SpeakerVol* gpChannelPan;   // dword_83277620 -> SpeakerVol[]
extern u8          gucNumSpeakers;  // byte_83277660   speaker count (pan/level loops)
extern MixChannel* gpMixChannels;   // off_8327781C   -> MixChannel[]
extern s32         giNumOutputs;    // dword_82F883D0  output count (mix loop)

// @ 0x82B7F910. Update channel aiChannel's pan: if the channel carries an explicit
// pan, clear its per-speaker gains and force the reference slot to unity; otherwise
// derive the per-speaker gains from the channel's azimuth via SNDI_aztospkrvol.
// Then re-run the volume path (SetVol) and forward its result.
int SetPan(int aiChannel);

// @ 0x82B7E5F0. Recompute channel aiChannel's per-output gains: run SetVolInternal,
// then, for each output, write output = source-gain * channel-volume and flag the
// mixer channel dirty.
int SetVol(int aiChannel);

// @ 0x82B7D228. Recompute channel aiChannel's per-speaker mixer gains from its pan
// gains scaled by (sample level 0..127) * volume / 127, flagging the mixer channel
// dirty. Returns aiChannel unchanged.
int SetVolInternal(int aiChannel);

} // namespace Hal
} // namespace Snd9

#endif // SDKS_EATECH_SND_SNDHAL_H
