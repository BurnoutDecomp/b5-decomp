#ifndef BRN_TRIGGER_DATA_H
#define BRN_TRIGGER_DATA_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 (rw::math::vpu::Vector3), CgsID
#include "types.hpp"            // uintptr_t (relocation delta)
#include <cstddef>            // native layout checks
#include "SharedClasses/Trigger/BrnKillzone.h"   // complete BrnTrigger::Killzone (GetKillzone 16B stride)
#include "SharedClasses/Trigger/BrnRoamingLocation.h" // unchecked array indexing needs the complete element
#include "SharedClasses/Trigger/BrnSpawnLocation.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"   // complete GenericRegion (the inline GetGenericRegion indexes the 0x38 stride)
#include "SharedClasses/Trigger/BrnLandmark.h"
#include "SharedClasses/Trigger/BrnSignatureStunt.h"  // complete SignatureStunt (the inline GetSignatureStunt stride)
#include "SharedClasses/Trigger/BrnBlackspot.h"      // complete Blackspot (the inline GetBlackspot stride)
#include "SharedClasses/Trigger/BrnVFXBoxregion.h"   // complete VFXBoxRegion (the inline GetVFXBoxRegion stride)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// Owning header for BrnTrigger::TriggerData — the track-trigger resource payload.
//
// SCOPE (minimal): this header exists so BrnGameState::OfflineGameMode::SelectRandomDestinations
// (X360 0x82321E38, GameState/.../BrnOfflineGameMode.cpp) can walk a track's landmark list by
// name instead of raw offsets. SelectRandomDestinations' body needs exactly three accessors:
//   - GetLandmarkCount() / GetNumLandmarks()  -> the loop bound (X360 offset 0x34 == 52)
//   - GetLandmark(int) const                  -> &mpLandmarks[i] (X360 offset 0x30 == 48; 52-byte stride)
// so only those (plus the X360-attested GetLandmarkFromRegionIndex, whose home this header is)
// are declared here. The remaining TriggerData accessors enumerated in the DecFIGS DWARF
// (signature stunts, killzones, blackspots, generic/VFX regions, roaming/spawn locations, the
// region table, FixUp/FixDown, etc.) are deliberately omitted to keep this minimal; add them
// only when a reconstructed caller actually uses them.
//
// LAYOUT (X360-faithful, proven against the SelectRandomDestinations pseudocode/asm):
//   lwz r11, 0x30(this)  -> mpLandmarks       (offset 48)
//   lwz r11, 0x34(this)  -> miLandmarkCount   (offset 52)
//   addi r29,r29,0x34    -> sizeof(Landmark) stride == 52
// The preceding members are taken from the DecFIGS DWARF (BrnTriggerData.h):
//   miVersionNumber @0, muSize @4, then two 16-byte SIMD Vector3 (start pos/dir) @16/@32,
//   which lands mpLandmarks at 48 and miLandmarkCount at 52 — exactly the observed offsets.
//
// GATING: the X360 ledger (progress/identity.json) attests TriggerData methods FindLandmark,
// FixUp, FixDown, GetKillzone, GetOnlineLandmark, GetRegion and GetLandmarkFromRegionIndex as
// real (own) functions; the landmark count/index accessors used by SelectRandomDestinations are
// NOT separate symbols (they were inlined into the caller), so they are correctly modeled as
// inline accessors. Only GetLandmarkFromRegionIndex is forward-declared here (its body lives in
// the BrnTriggerData TU); everything OfflineGameMode needs is inline below.
//
// ARTIST8267FC08/8267F800 take a native32-bit load-base delta.
// Both methods return void in the declaration reference; the residual r3 value
// in the instruction stream is not a return-value contract.

namespace BrnTrigger
{
struct TriggerRegion;     // committed: SharedClasses/Trigger/BrnTriggerBase.h
// Remaining region-table element types are not yet committed; forward-declared so the extended
// struct's declared-only accessors compile (their bodies live in their own future TUs).
struct SignatureStunt;
struct GenericRegion;
struct Blackspot;
struct VFXBoxRegion;
struct RoamingLocation;
struct SpawnLocation;

struct TriggerData
{
    static const int32_t KI_VERSION_NUMBER = 34;   // DWARF BrnTriggerData.h:60
    static const int32_t KI_ALIGNMENT      = 16;   // DWARF BrnTriggerData.h:233

    // --- Landmark accessors used by OfflineGameMode::SelectRandomDestinations ----------------

    // Number of landmarks in this track's trigger data (X360 offset 0x34). GetNumLandmarks is
    // the spelling the SelectRandomDestinations body uses for its loop bound; GetLandmarkCount
    // is the DWARF-attested name. Both alias the same member.
    int GetLandmarkCount() const { return miLandmarkCount; }
    int GetNumLandmarks()  const { return miLandmarkCount; }
    int GetOnlineLandmarkCount() const { return miOnlineLandmarkCount; }

    // The liIndex'th landmark (const). Declaration only -- the body (&mpLandmarks[liIndex]) needs
    // the complete Landmark layout and is provided by a sibling TU.
    const Landmark* GetLandmark(int liIndex) const;
          Landmark* GetLandmark(int liIndex);

    // X360 0x824EAA00. Returns the liLandmarkIndex'th online landmark.
    const Landmark* GetOnlineLandmark(int liLandmarkIndex) const;

    // --- Region table accessors owned by the BrnTriggerData TU -------------------------------
    int GetRegionCount() const { return miRegionCount; }

    // X360 0x8230E490. The liRegionIndex'th entry of the region table. Header-inline (defined below).
    const TriggerRegion* GetRegion(int liRegionIndex) const;

    // X360 0x8231B648. Maps a region-table index back to its owning Landmark (asserts the type).
    const Landmark* GetLandmarkFromRegionIndex(int liRegionIndex) const;

    // DWARF BrnTriggerData.h:93/96 (`Vector3 GetPlayerStartPosition() const`, ...Direction).
    // The track's authored start pose. Inlined on the X360: GameStateModule::
    // SendSetupPlayerCarEvent @0x8239A918 opens with two GetMemory() calls and
    // `lvx128 v127, r11, 0x10` / `lvx128 v0, r3, 0x20` -- these two members -- and hands the
    // POSITION straight to FindNearestJunkyardID. De-inlined here to the DWARF's own names.
    Vector3 GetPlayerStartPosition()  const { return mPlayerStartPosition; }
    Vector3 GetPlayerStartDirection() const { return mPlayerStartDirection; }

    // --- Killzone accessor owned by the BrnTriggerData TU ------------------------------------
    int GetKillzoneCount() const { return miKillzoneCount; }

    // X360 0x82354820. &mpKillzones[liKillzoneIndex]. Body in the BrnTriggerData TU.
    const Killzone* GetKillzone(int liKillzoneIndex) const;
          Killzone* GetKillzone(int liKillzoneIndex);

    // Remaining DWARF-attested accessors (declared-only; bodies in their own TUs / not yet
    // reconstructed). Kept so the one coherent struct matches the DWARF interface.
    const SignatureStunt*  GetSignatureStunt(int liIndex) const;
          SignatureStunt*  GetSignatureStunt(int liIndex);
    int  GetSignatureStuntCount() const { return miSignatureStuntCount; }
    // Header-inline (body after the struct, below): &mpGenericRegions[liIndex] behind the range assert of
    // BrnTriggerData.h:495. Like every other &mp<Table>[i] accessor on this struct it has no standalone X360 symbol
    // (inlined at every call site -- GameStateModule::FindNearestJunkyardID @0x8236BAC8 and
    // WorldMap::GetInterestingPointNear @0x8221D2A0 walk it with the stride 0x38 that sizeof(GenericRegion) gives).
    const GenericRegion*   GetGenericRegion(int liIndex) const;
          GenericRegion*   GetGenericRegion(int liIndex);
          VFXBoxRegion*    GetVFXBoxRegion(int liIndex);
    int  GetGenericRegionCount() const { return miGenericRegionCount; }
    const Blackspot*       GetBlackspot(int liIndex) const;
          Blackspot*       GetBlackspot(int liIndex);
    int  GetBlackspotCount() const { return miBlackspotCount; }
    const RoamingLocation* GetRoamingLocation(int liIndex) const;
          RoamingLocation* GetRoamingLocation(int liIndex);
    int  GetRoamingLocationCount() const { return miRoamingLocationCount; }
    // RenderWorld @0x82364E10 carries the inlined bound assertion from BrnTriggerData.h:569.
    const RoamingLocation* GetRoamingLocationUnchecked(int liIndex) const { return &mpRoamingLocations[liIndex]; }
    const SpawnLocation*   GetSpawnLocation(int liIndex) const;
          SpawnLocation*   GetSpawnLocation(int liIndex);
    int  GetSpawnLocationCount() const { return miSpawnLocationCount; }
    // RenderWorld @0x82364E10 carries the inlined bound assertion from BrnTriggerData.h:585.
    const SpawnLocation* GetSpawnLocationUnchecked(int liIndex) const { return &mpSpawnLocations[liIndex]; }

    // X360 0x82675738. Linear scan of the landmark table for one whose GetId() == lId. Returns the
    // matching Landmark, or the base pointer mpLandmarks (NOT null) on miss/empty. Body in the TU.
    const Landmark*        FindLandmark(CgsID lId) const;
    const Landmark*        FindLandmarkByDesignIndex(uint8_t luDesignIndex) const;
    uint32_t GetSize() const { return muSize; }

    // DecFIGS BrnTriggerData.cpp:48/:154 takes the memory lane (BaseResource, void*).
    void FixDown(void* lpBaseData);
    void FixUp(void* lpBaseData);

private:
    // Full X360 layout (DWARF order). Trailing members past miLandmarkCount were absent from the
    // former minimal slice and are added here in offset order (same struct, extended, NOT forked).
    int32_t          miVersionNumber;        // 0x00
    u32              muSize;                  // 0x04
    // 8 bytes implicit padding to the 16-byte Vector3 alignment boundary (0x08..0x0F)
    Vector3          mPlayerStartPosition;    // 0x10 (16-byte SIMD)
    Vector3          mPlayerStartDirection;   // 0x20 (16-byte SIMD)
    Landmark*        mpLandmarks;             // 0x30
    int32_t          miLandmarkCount;         // 0x34
    int32_t          miOnlineLandmarkCount;   // 0x38
    SignatureStunt*  mpSignatureStunts;       // 0x3C
    int32_t          miSignatureStuntCount;   // 0x40
    GenericRegion*   mpGenericRegions;        // 0x44
    int32_t          miGenericRegionCount;    // 0x48
    Killzone*        mpKillzones;             // 0x4C
    int32_t          miKillzoneCount;         // 0x50
    Blackspot*       mpBlackspots;            // 0x54
    int32_t          miBlackspotCount;        // 0x58
    VFXBoxRegion*    mpVFXBoxRegions;         // 0x5C
    int32_t          miVFXBoxRegionCount;     // 0x60
    RoamingLocation* mpRoamingLocations;      // 0x64
    int32_t          miRoamingLocationCount;  // 0x68
    SpawnLocation*   mpSpawnLocations;        // 0x6C
    int32_t          miSpawnLocationCount;    // 0x70
    TriggerRegion**  mppRegions;              // 0x74
    int32_t          miRegionCount;           // 0x78

    // Native file layout, read directly by ARTIST FixUp/Down and the accessors.
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(TriggerData) == 0x80), "X360 trigger header size");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miVersionNumber) == 0x0), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, muSize) == 0x4), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mPlayerStartPosition) == 0x10), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mPlayerStartDirection) == 0x20), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpLandmarks) == 0x30), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miLandmarkCount) == 0x34), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miOnlineLandmarkCount) == 0x38), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpSignatureStunts) == 0x3C), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miSignatureStuntCount) == 0x40), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpGenericRegions) == 0x44), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miGenericRegionCount) == 0x48), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpKillzones) == 0x4C), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miKillzoneCount) == 0x50), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpBlackspots) == 0x54), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miBlackspotCount) == 0x58), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpVFXBoxRegions) == 0x5C), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miVFXBoxRegionCount) == 0x60), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpRoamingLocations) == 0x64), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miRoamingLocationCount) == 0x68), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mpSpawnLocations) == 0x6C), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miSpawnLocationCount) == 0x70), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, mppRegions) == 0x74), "ARTIST trigger header member");
        CGS_STATIC_ASSERT((offsetof(TriggerData, miRegionCount) == 0x78), "ARTIST trigger header member");
    }
};

#define CGS_TRIGGER_DATA_ARTIST_FILE "..\\..\\..\\SharedClasses\\Trigger/BrnTriggerData.h"

// DecFIGS BrnTriggerData.h:406–425. ARTIST's out-of-line copy is called at 0x82501AB4.
inline const Landmark* TriggerData::GetOnlineLandmark(int liLandmarkIndex) const
{
    int liIndex;
    int liLandmarkCount = 0;
    CGS_ASSERT_AT(liLandmarkIndex < miLandmarkCount,
        "liLandmarkIndex < miLandmarkCount", CGS_TRIGGER_DATA_ARTIST_FILE, 409);
    CGS_ASSERT_AT(liLandmarkIndex < miOnlineLandmarkCount,
        "liLandmarkIndex < miOnlineLandmarkCount", CGS_TRIGGER_DATA_ARTIST_FILE, 410);

    for (liIndex = 0; liIndex < miLandmarkCount; ++liIndex)
    {
        if (mpLandmarks[liIndex].IsOnline())
        {
            if (liLandmarkCount == liLandmarkIndex)
                return &mpLandmarks[liIndex];
            ++liLandmarkCount;
        }
    }

    CGS_FAIL_STREAM_AT("Couldn't find online landmark " << liLandmarkIndex
        << " out of " << miOnlineLandmarkCount << "\n", CGS_TRIGGER_DATA_ARTIST_FILE, 425);
    return mpLandmarks;
}

// BrnTriggerData.h:495, as inlined at ARTIST 0x82501B50 and 0x8221D394.
inline const GenericRegion* TriggerData::GetGenericRegion(int liIndex) const
{
    CGS_ASSERT_AT(liIndex < miGenericRegionCount, "liGenericRegionIndex < miGenericRegionCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 495);
    return &mpGenericRegions[liIndex];
}

// BrnTriggerData.h:569, as inlined at ARTIST 0x8236FF1C..0x8236FF3C (ProgressionManager::
// SetupRoamingSections). DWARF declares it (h:156) and its dump has no BrnTriggerData.cpp entry, so
// like GetGenericRegion it is header-inline. The assert text is the one the X360 streams there.
inline const RoamingLocation* TriggerData::GetRoamingLocation(int liIndex) const
{
    CGS_ASSERT_AT(liIndex < miRoamingLocationCount, "liRoamingLocationIndex < miRoamingLocationCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 569);
    return &mpRoamingLocations[liIndex];
}

// BrnTriggerData.h:390, as inlined at ARTIST 0x823700BC..0x823700D0 (ProgressionManager::
// ComputeLandmarkAISectionIndices; message and path read from 0x82021410 / 0x820027D8). DWARF
// declares the const form (h:99) with no BrnTriggerData.cpp entry.
inline const Landmark* TriggerData::GetLandmark(int liIndex) const
{
    CGS_ASSERT_AT(liIndex < miLandmarkCount, "liLandmarkIndex < miLandmarkCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 390);
    return &mpLandmarks[liIndex];
}

// The non-const table accessors (DWARF h:101-184). ARTIST expands each, with its own assert line, in the element walks of
// TriggerData::FixDown (0x8267F800) and TriggerData::FixUp (0x8267FC08).
inline Landmark* TriggerData::GetLandmark(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miLandmarkCount, "liLandmarkIndex < miLandmarkCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 398);
    return &mpLandmarks[liIndex];
}

inline SignatureStunt* TriggerData::GetSignatureStunt(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miSignatureStuntCount, "liSignatureStuntIndex < miSignatureStuntCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 480);
    return &mpSignatureStunts[liIndex];
}

inline GenericRegion* TriggerData::GetGenericRegion(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miGenericRegionCount, "liGenericRegionIndex < miGenericRegionCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 503);
    return mpGenericRegions + liIndex;
}

inline VFXBoxRegion* TriggerData::GetVFXBoxRegion(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miVFXBoxRegionCount, "liVFXBoxRegionIndex < miVFXBoxRegionCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 511);
    return &mpVFXBoxRegions[liIndex];
}

inline Killzone* TriggerData::GetKillzone(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miKillzoneCount, "liKillzoneIndex < miKillzoneCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 533);
    return &mpKillzones[liIndex];
}

inline Blackspot* TriggerData::GetBlackspot(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miBlackspotCount, "liBlackspotIndex < miBlackspotCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 555);
    return &mpBlackspots[liIndex];
}

inline RoamingLocation* TriggerData::GetRoamingLocation(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miRoamingLocationCount, "liRoamingLocationIndex < miRoamingLocationCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 577);
    return &mpRoamingLocations[liIndex];
}

inline SpawnLocation* TriggerData::GetSpawnLocation(int liIndex)
{
    CGS_ASSERT_AT(liIndex < miSpawnLocationCount, "liSpawnLocationIndex < miSpawnLocationCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 593);
    return &mpSpawnLocations[liIndex];
}

// BrnTriggerData.h:624 (DWARF :195 declares it; the unity CUs define it with no locals, so it is header-inline). ARTIST
// inlines it with this single assert in StuntManager::OnPropHit (0x8236EF00..0x8236EF08) and keeps one out-of-line copy
// at 0x8230E490.
inline const TriggerRegion* TriggerData::GetRegion(int liRegionIndex) const
{
    CGS_ASSERT_AT(liRegionIndex < miRegionCount, "liRegionIndex < miRegionCount",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 624);
    return mppRegions[liRegionIndex];
}

// BrnTriggerData.h:615, header-inline: PS3 inlines this line at every caller, ARTIST inlines it with both asserts at
// 0x823297D0..0x82329820 (SetupCheckpointDistricts) and keeps its one copy, 0x8231B648, inside the scoring-and-modes unity.
inline const Landmark* TriggerData::GetLandmarkFromRegionIndex(int liRegionIndex) const
{
    const TriggerRegion* lpTriggerRegion = GetRegion(liRegionIndex);
    CGS_ASSERT_AT(lpTriggerRegion->GetType() == TriggerRegion::E_TYPE_LANDMARK,
                  "lpTriggerRegion->GetType() == TriggerRegion::E_TYPE_LANDMARK",
                  CGS_TRIGGER_DATA_ARTIST_FILE, 615);
    return static_cast<const Landmark*>(lpTriggerRegion);
}
#undef CGS_TRIGGER_DATA_ARTIST_FILE

}

#endif
