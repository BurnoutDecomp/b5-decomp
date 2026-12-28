#pragma once

// ===========================================================================
//  Nicotine::SnapshotMixer -- the snapshot (mix-state) mixer that IDynamicMixer drives:
//  it holds the loaded snapshot header, the per-channel ramp array (SnapshotChannel),
//  and the snapshot/status array, and each frame ramps the active snapshot's channel
//  volumes into the NFS mix map.
//
//  LAYOUT IS ARTIST-DERIVED (NOT the PDB's): the X360 audio PDB SnapshotMixer [sizeof=28]
//  DIVERGES from ARTIST -- the ARTIST object has an extra owner pointer at +0x00 that
//  shifts every field. The layout below is cross-checked across the ARTIST bodies:
//    Construct @0x82B46CE8, GetChannel @0x82B47170 (idx < +0x14), GetSnapshot @0x82B46EE0
//    (idx < +0x18), GetSnapshotChannel @0x82B475B0 (+0x04 hdr, +0x14 count), AttachToMixMap
//    @0x82B47648 (+0x08 state==2, +0x0C channels stride 0x18, +0x14 count, +0x18 snaps).
//  Names align to the PDB where the field role matches. x64 widths; +0xNN = X360 offsets.
//  (Non-polymorphic: Construct installs no vtable; +0x00 is the owner, not a vptr.)
// ===========================================================================

#include "types.hpp"
#include "SDKs/EATech/include/NFSMix/MixerMemBase.hpp"
#include "SDKs/EATech/include/Nicotine/SnapshotChannel.hpp" // SnapshotChannel (stride 0x18)

class NFSMixMap;

namespace Nicotine
{

class IDynamicMixer;

// The hold timer of a snapshot that is off. ARTIST reads every -1.0f of SnapshotMixer.cpp at 0x82147C24, a word of its own, not at the
// pooled 0x820037C8. The name is ours: no build holds the original's.
static const f32 KF_SNAPSHOT_TIME_OFF = -1.0f;

// ---------------------------------------------------------------------------
//  SnapshotStatus -- one entry of the mixer's runtime status array (mpSnapshots,
//  stride 8). Each element tracks whether its snapshot is active and, when a
//  timed snapshot is applied, how long it has left to hold. Derived from the
//  status loops in ActiveStatesChanged / Update / SetSnapshotOverride.
//      +0x00  mfTimeRemaining  hold timer; -1.0 == off, >0 counts down each Update
//      +0x04  mFlags           bit0 active(requested) / bit1 active-mirror / bit2 override-save
// ---------------------------------------------------------------------------
struct SnapshotStatus : public MixerMemBase
{
    // The X360 audio PDB lists these inline members (IsEnabled, SetEnabled, SetPrevFrameEnabled, HasChanged, Update).
    // ARTIST inlines it into SnapshotMixer::Update (0x82B47CDC..0x82B47D2C).
    void Update(float lfDeltaTime)
    {
        SetPrevFrameEnabled(IsEnabled());
        if (mfTimeRemaining > 0.0f)
        {
            mfTimeRemaining -= lfDeltaTime;
            if (mfTimeRemaining <= 0.0f)
                SetEnabled(false);
        }
    }

    bool IsEnabled() const { return (mFlags & 1) != 0; }

    void SetEnabled(bool lbEnabled)
    {
        if (lbEnabled)
            mFlags |= 1;
        else
            mFlags &= 0xFE;
        mfTimeRemaining = KF_SNAPSHOT_TIME_OFF;
    }

    void SetPrevFrameEnabled(bool lbEnabled)
    {
        if (lbEnabled)
            mFlags |= 2;
        else
            mFlags &= 0xFD;
    }

    f32 mfTimeRemaining;  // [0x00]
    u8  mFlags;           // [0x04]
    u8  maPad05[3];       // [0x05] pad to the 8-byte stride
};

// A single snapshot's per-channel record inside the loaded header blob (stride 8):
// the destination volume (packed: hi16 = priority marker, lo16 = target millibels)
// and the ramp duration in seconds. GetSnapshot returns the base of one snapshot's
// miNumChannels-long array of these.
struct SnapshotChannelData
{
    // The X360 audio PDB's accessors.
    s16 GetVolume() const     { return static_cast<s16>(mTarget); }
    s16 GetDominance() const  { return static_cast<s16>(mTarget >> 16); }
    f32 GetAttackTime() const { return mDuration; }

    // Signed: ARTIST UpdateMixerTargets 0x82B47AB8 reads the priority with `srawi r10,r11,0x10 ; extsh` (an
    // arithmetic shift), and both Recall bodies (0x82B47858, 0x82B47950) test it as `rlwinm 0,0,15 ; cmpwi`.
    s32 mTarget;     // [0x00] hi16 priority / lo16 target millibel volume
    f32 mDuration;   // [0x04] ramp duration (seconds)
};

// The per-channel descriptor table at header +0x10 (miNumChannels 12-byte entries).
struct SnapshotChannelDesc
{
    s32 mMixChannelId;  // [0x00] packed into the MIXCHINID handed to NFSMixMap
    s32 mChannelId;     // [0x04] logical channel id (GetSnapshotChannel / ...Id lookup)
    s32 mField08;       // [0x08] index of the ceiling channel, -1 = none (InitSnapshots 0x82B47430)
};

// The loaded snapshot-mix header blob (serialised MixMap data): a fixed head, then
// the per-channel descriptor table, then the variable-stride snapshot data walked by
// GetSnapshot. Only the head + descriptor table are fixed-offset; the snapshot data
// stride is runtime (8*miNumChannels), so it is reached by documented blob pointer math.
class SnapshotHeader
{
public:
    s32 miNumSnapshots;                // +0x00
    s32 miNumChannels;                 // +0x04
    s32 meType;                        // +0x08  1 = active-state data, 2 = recall data
    u32 mField0C;                      // +0x0C
    SnapshotChannelDesc maChannels[1]; // +0x10  (miNumChannels entries; flexible)
};

class SnapshotMixer : public MixerMemBase
{
public:
    void Construct(IDynamicMixer* lpOwner);                    // @0x82B46CE8
    SnapshotChannel*     GetChannel(int liIndex);      // @0x82B47170 (bounds vs miNumChannels)
    SnapshotChannelData* GetSnapshot(int liIndex);     // @0x82B46EE0 (bounds vs miNumSnapshots)
    // @0x82B475B0 -- &(snapshot liSnapshotIdx's data) for the channel whose descriptor
    // mChannelId == liChannelId, or null.
    SnapshotChannelData* GetSnapshotChannel(int liSnapshotIdx, int liChannelId);

    static const int KI_CHANNEL_NOT_FOUND = -1;   // the X360 audio PDB's constant
    int  GetSnapshotChannelId(int liChannelIdx);       // @0x82B46F60 (descriptor mChannelId)
    void AttachToMixMap(NFSMixMap* lpMixMap);          // @0x82B47648 (bind each channel's mix proc)
    void Update(float lfDeltaTime);                    // @0x82B47C68 (per-frame ramp -> mix procs)

    bool ActiveStatesChanged();                        // @0x82B47550 (any snapshot toggled?)
    bool IsStatusActive(int liSnapshotIdx);            // @0x82B46FE0
    void UpdateMixerTargets();                         // @0x82B479A8 (pick + apply winning snapshot)
    void UpdateNicotineChannelData(int liMixChannelId);// @0x82B47760 (refresh cached proc volume)
    void UpdateSnapshotChannelData(int liSnapshotIdx, const void* lpSrc, int liChannelId); // @0x82B47708
    void Recall(int liSnapshotIdx, float lfDuration); // @0x82B478B8
    void Recall(int liSnapshotIdx);                    // @0x82B477C8 (apply recall-type snapshot)
    void SetSnapshot(int liSnapshotIdx, bool lbActive);// @0x82B46E30 (set active-state bit)
    void SetSnapshotOverride(bool lbOverride);         // @0x82B47020 (freeze/restore all snapshots)
    void TurnOnSnapshot(int liSnapshotIdx);            // @0x82B47120
    void TurnOffAllSnapshots();                        // @0x82B46DE0

    // ---- driven by Nicotine::IDynamicMixer (declared here; bodied by other TUs) ----
    void InitSnapshots(SnapshotHeader* lpHeader);    // @0x82B47350
    void DestroySnapshots();                         // tear down the snapshot/channel arrays

    IDynamicMixer*   mpOwner;        // +0x00  owner (has the assert vtable; Construct arg)
    SnapshotHeader*  mpSnapshotHdr;  // +0x04
    int              meState;        // +0x08  1 = constructed, 2 = attached
    SnapshotChannel* mpChannels;     // +0x0c  per-channel ramps (stride 0x18)
    SnapshotStatus*  mpSnapshots;    // +0x10  per-snapshot status (stride 0x08)
    int              miNumChannels;  // +0x14
    int              miNumSnapshots; // +0x18
    u8               mbForceUpdate;  // +0x1c  targets dirty -> recompute next Update
    u8               mbOverride;     // +0x1d  snapshot-override active
};

} // namespace Nicotine
