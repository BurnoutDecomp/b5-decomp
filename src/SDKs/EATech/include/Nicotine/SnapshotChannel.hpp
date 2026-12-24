#pragma once

// ===========================================================================
//  Nicotine/SnapshotChannel.hpp  --  EATech "Nicotine" audio middleware:
//  per-snapshot mixer volume channel.
//
//  A SnapshotChannel holds one interpolating volume value used by the snapshot
//  mixer (Nicotine::SnapshotMixer / NFSLiveLink::UpdateActiveSnapshots). The
//  channel ramps from a base volume to a target volume over a duration; a
//  "ceiling" link (another SnapshotChannel) lets a channel's contribution be
//  summed onto a parent channel's final volume (and clamped to the DirectSound
//  minimum, -10000 millibels). Volumes are stored as signed-16-bit millibel
//  values (-10000 .. 0).
//
//  NO DWARF exists for this class (X360-only; not in the PS3 DecFIGS dump). The
//  shape below is derived STRICTLY from the X360 binary accessor bodies:
//      Nicotine::SnapshotChannel::GetCeilingVolume  @ 0x82B47338
//      Nicotine::SnapshotChannel::GetCurrentVolume  @ 0x82B47200
//      Nicotine::SnapshotChannel::GetFinalVolume    @ 0x82B472B8
//
//  LAYOUT (offsets reproduced from the accessor loads + the SnapshotMixer bodies
//  that drive the channel -- AttachToMixMap @0x82B47648 / Update @0x82B47C68 /
//  UpdateNicotineChannelData @0x82B47760):
//      +0x00  mi16TargetVolume  target / destination millibel volume (s16)
//      +0x02  mi16ProcVolume    cached master-mix-channel volume (s16; proc MixData hi16)
//      +0x04  mi16BaseVolume    base / starting millibel volume (s16)
//      +0x08  mpMixChProc       bound NFS master-mix-channel proc, or null
//      +0x0C  mpCeiling         parent "ceiling" channel, or null
//      +0x10  mfElapsed         seconds elapsed into the ramp (f32)
//      +0x14  mfDuration        total ramp duration in seconds (f32)
//  The +0x06..+0x07 hole is explicit padding so the named members land at the
//  binary offsets; its contents are owned/initialised by another TU.
// ===========================================================================

#include "types.hpp"
#include "SDKs/EATech/include/NFSMix/MixerMemBase.hpp"

// The bound master-mix channel proc lives in the NFS mix record vocabulary; the
// channel holds it by pointer only, so a forward declaration suffices here (the
// SnapshotMixer TU includes NFSMixRecords.hpp to walk it).
struct stMasterMixChProc;

// FLAG (rwaudio/Nicotine PDB cross-check -- the X360 audio PDB):
// The audio PDB's Nicotine::SnapshotChannel [sizeof=20, : public MixerMemBase] is a DIFFERENT
// layout (mpChProc@0x00, mpCurrentTarget@0x04, mfTimeThroughLerp@0x08, mi16NicotineVolume@0x0C,
// mi16SnapshotVolume@0x0E, mi16LerpStartVolume@0x10). That is a genuine cross-build VERSION
// divergence -- NOT applicable here. Burnout's layout below is CONFIRMED by the ARTIST asm
// (GetCurrentVolume @0x82B47200: lfs 0x10=mfElapsed / lfs 0x14=mfDuration / lhz 0x04=base /
// lhz 0x00=target, then ratio = elapsed/duration interpolation). ARTIST wins; do NOT retrofit
// the audio PDB shape.

namespace Nicotine
{

// ---------------------------------------------------------------------------
// ARTIST 0x82B453C0 evaluates a normalized ramp position and a curve selector.
// SnapshotMixer.cpp supplies the 512-entry table and its squared or inverted variants.
//
// The X360 entry consumes the ratio as the first floating-point argument and
// the curve-type selector as the first integer argument (its recursive third
// parameter is the same selector under a different IDA name). The two snapshot
// curve selectors this channel uses are: 1 when ramping up (base <= target),
// 7 when ramping down (base > target).
// ---------------------------------------------------------------------------
f32 SnapshotVolumeCurve(f32 lfRatio, int liCurveType);

struct SnapshotChannel : public MixerMemBase
{
    // ---- layout (offsets verified against the X360 accessors + mixer bodies) ----
    s16   mi16TargetVolume;  // [0x00] target millibel volume
    s16   mi16ProcVolume;    // [0x02] cached master-mix-channel volume (proc MixData hi16)
    s16   mi16BaseVolume;    // [0x04] base millibel volume
    u8    maPad06[2];        // [0x06] (owned elsewhere)
    stMasterMixChProc* mpMixChProc;  // [0x08] bound NFS master-mix channel proc, or null
    SnapshotChannel* mpCeiling;  // [0x0C] parent channel, or null
    f32   mfElapsed;         // [0x10] seconds into the ramp
    f32   mfDuration;        // [0x14] total ramp duration (seconds)

    // GetCurrentVolume @ 0x82B47200: the channel's own interpolated volume.
    //   if (mfElapsed >= mfDuration) return mi16TargetVolume;            // ramp done
    //   ratio = mfElapsed / mfDuration;
    //   curve = (mi16BaseVolume <= mi16TargetVolume) ? 1 : 7;            // up vs down
    //   blend = SnapshotVolumeCurve(ratio, curve);
    //   return mi16BaseVolume + (s16)trunc(blend * (mi16TargetVolume - mi16BaseVolume));
    s16 GetCurrentVolume();

    // Start a ramp from the current volume. The name is the X360 audio PDB's; ARTIST inlines it with the
    // volume and time read before the GetCurrentVolume call (0x82B47868..0x82B4788C, 0x82B47C20..0x82B47C38).
    void SetNewTarget(s16 li16Volume, f32 lfAttackTime)
    {
        mi16BaseVolume   = GetCurrentVolume();
        mfElapsed        = 0.0f;
        mfDuration       = lfAttackTime;
        mi16TargetVolume = li16Volume;
    }

    // Advance the ramp clock (the PDB's SnapshotChannel::Update; ARTIST 0x82B47D58..0x82B47D74, inlined).
    void Update(float lfDeltaTime)
    {
        if (mfElapsed <= mfDuration)
            mfElapsed += lfDeltaTime;
    }

    // GetFinalVolume @ 0x82B472B8: this channel's current volume, plus -- when a
    // ceiling channel is linked -- the ceiling's (recursive) final volume,
    // clamped to >= -10000 (the DirectSound minimum). With no ceiling it is just
    // GetCurrentVolume().
    s16 GetFinalVolume();

    // GetCeilingVolume @ 0x82B47338: the ceiling channel's final volume, or 0 if
    // no ceiling is linked.
    s16 GetCeilingVolume();
};

} // namespace Nicotine
