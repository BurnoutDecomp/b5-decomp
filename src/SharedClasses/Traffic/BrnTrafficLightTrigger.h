#pragma once

// =============================================================================
// BrnTrafficLightTrigger.h  (NEW OWNING HEADER)
//
// Home for the BrnTraffic traffic-light-trigger value types. This slice
// reconstructs only BrnTraffic::LightTriggerStartData -- the per-junction
// start-grid block read by the ModeManager / online-mode start-grid setup when a
// race is launched at a set of lights. The X360 ARTIST build attests two of its
// methods as standalone functions:
//   GetStartPosition  @ 0x8231BB50
//   GetStartDirection @ 0x8231BC68
//
// LAYOUT: member names/types/order are DWARF-authoritative
// (references/DecFIGS/dwarfdump/SharedClasses/Traffic/BrnTrafficLightTrigger.h,
// struct @ line 133). Vector3 is the engine 16-byte SIMD type, so offset 400
// (muNumStartingPositions, the X360 `*(this+400)` bounds field) falls out of the
// natural member list with no synthetic padding.
// =============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / Vector3Plus / Matrix44Affine (rw::math::vpu), CgsID
#include "GameShared/GameClasses/Core/CgsAssert.h"                                      // CGS_ASSERT_AT (LightTriggerId::Set)
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerId.h"            // BrnWorld::TriggerId (the base of LightTriggerId)
#include "SharedClasses/Traffic/BrnTrafficSharedMaths.h"                                // ExpandPosPlusYRotToTransform (LightTrigger::GetTransform)
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"                            // KU_MAX_HULLS (LightTriggerId::Set's assert)

// The assert file ARTIST bakes for the asserts inlined from this header (ManageTriggers 0x82747518:
// "..\..\..\SharedClasses\Traffic/BrnTrafficLightTrigger.h", the string at 0x820216C4).
#define CGS_ARTIST_BRNTRAFFICLIGHTTRIGGER_H_FILE "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficLightTrigger.h"

#include <cstddef>            // offsetof (the LightTrigger layout pin below)

namespace BrnTraffic
{
// =============================================================================================
// [stuntrace waveD, agent D1] THE PACKED LightTriggerId, and the TRIGGER BOX it names.
//
// DWARF declares `struct BrnTraffic::LightTriggerId : public TriggerId` at :55 with Set(u32,u32),
// SetInvalid(), IsValid(), GetHull() and GetLightTriggerIndex(); the struct is below. It replaced the
// bare `typedef u32 LightTriggerId` stub (BrnGameModeParams.h) in every user, so the places that pack
// or unpack the handle call its members instead of each carrying a private copy of the magic numbers.
//
// THE PACKING, from BrnTraffic::TrafficEntityModule::ManageTriggers @0x82747518 -- the ONE
// producer, the function that registers every light-trigger box with the world:
//   0x82747798  cmplwi r28, 0x190   -> assert BrnTrafficLightTrigger.h:211 "luHull < KU_MAX_HULLS"
//   0x827477B8  cmplwi r29, 0x100   -> assert BrnTrafficLightTrigger.h:212 "luLightTriggerIndex < 256"
//   0x827477EC  slwi  r11, r28, 8   \
//   0x827477F8  oris  r11, r11, 0x3900   >  id = (hull << 8) | 0x39000000 | lightTriggerIndex
//   0x827477FC  or    r30, r11, r29 /
// and the matching UNPACK in TrafficData::GetJunctionLogicBoxForTrafficLight @0x82207FA4/FB0:
//   hull = (id >> 8) & 0xFFFF   (extrwi 16,8 -- the tag is dropped BY THE MASK, not stripped
//                                first), lightTriggerIndex = id & 0xFF; either half all-ones
//   means "no light trigger", which is what LightTriggerId::SetInvalid()'s stw -1 produces.
// The owner byte 0x39 == 57 is the tag TriggerQueryManager::PostWorldUpdate @0x82386F54 switches
// on to recognise a traffic-light line-test result (56 == a TriggerData region, 57 == this).
// =============================================================================================
// (KU_MAX_HULLS -- the 0x190 the :211 assert compares against -- is ALREADY HOMED, in
// SharedClasses/Traffic/BrnTrafficSharedConstants.h:30, recovered there from
// TrafficNetworkOutputInterface::ActivateHull's own bounds assert against the same 0x190. Include
// that header and use it; do not re-declare it here.)
static const u32 KU_LIGHT_TRIGGER_ID_OWNER_TAG = 0x39000000u;  // owner 57, in bits 24..31

// BrnTrafficLightTrigger.h:55 -- the light-trigger handle: a BrnWorld::TriggerId whose owner tag is 57
// and whose 24-bit index packs (hull << 8) | lightTriggerIndex. Every member is inlined at its callers
// in ARTIST (no out-of-line copy), so all are header-inline here. Passed and returned by value as the
// 4-byte struct DWARF declares: StartGameModeParams::GetTrafficLightTriggerId 0x8231C2D8 returns it
// through the hidden result pointer (`stw r11, 0(r30)`), not in r3.
struct LightTriggerId : public BrnWorld::TriggerId
{
public:
    // :62 -- the one producer is TrafficEntityModule::ManageTriggers 0x82747518, whose inlined copy asserts
    // both halves first (:211 / :212, cmplwi 0x190 / 0x100) and packs `(hull << 8) | 0x39000000 | index`.
    // DWARF local `uint32_t luIndex` at h:209, declared before the two asserts.
    void Set(u32 luHull, u32 luLightTriggerIndex)
    {
        u32 luIndex;
        CGS_ASSERT_AT(luHull < KU_MAX_HULLS, "luHull < KU_MAX_HULLS", CGS_ARTIST_BRNTRAFFICLIGHTTRIGGER_H_FILE, 211);
        CGS_ASSERT_AT(luLightTriggerIndex < 256, "luLightTriggerIndex < 256", CGS_ARTIST_BRNTRAFFICLIGHTTRIGGER_H_FILE, 212);
        luIndex = (luHull << 8) | luLightTriggerIndex;
        TriggerId::Set(static_cast<u8>(KU_LIGHT_TRIGGER_ID_OWNER_TAG >> 24), luIndex);
    }

    // :66 -- `stw -1` through TriggerId::SetIndex (DWARF callers: BrnTriggerQueryManager.cpp:34 / :316, BrnModeManager.cpp:2395, BrnMapIconManager.cpp:227 / :1267).
    void SetInvalid() { TriggerId::SetIndex(0xFFFFFFFFu); }

    // :70 -- neither half all-ones. TrafficData::GetJunctionLogicBoxForTrafficLight 0x82207FA4..0x82207FB4 and
    // GetStartDataForTrafficLight 0x8231CC5C..0x8231CC70 extract the hull (extrwi 16,8) and test it against 0xFFFF,
    // then test clrlwi 24 against 0xFF, and materialise the bool (li 1 / li 0) for their assert.
    // The same body gives the mask form (rlwinm 8,0x17) at StartGameModeParams::GetTrafficLightTriggerId 0x8231C2D8.
    bool IsValid() const
    {
        return GetHull() != 0xFFFFu && GetLightTriggerIndex() != 0xFFu;
    }

    // :73 -- `extrwi 16,8`: TrafficData::GetJunctionLogicBoxForTrafficLight 0x82207FA4 (the tag is dropped by the mask).
    u32 GetHull() const { return (GetIndex() >> 8) & 0xFFFFu; }

    // :74 -- `clrlwi 24` (0x82207FB0).
    u32 GetLightTriggerIndex() const { return GetIndex() & 0xFFu; }
};

// BrnTrafficLightTrigger.h:89 -- ONE JUNCTION-APPROACH TRIGGER BOX. A car inside this volume is
// "at the lights" for the junction the hull's mpaLightTriggerJunctionLookup maps this trigger to.
//
// [stuntrace waveD, agent D1] HOMED. Until now this type was a bare forward declaration in
// BrnTrafficHull.h:33 ("PARK -- still un-homed"), which made Hull::mpaLightTriggers unindexable
// and left junction detection with nothing to test the car against.
//
// LAYOUT, from ManageTriggers' per-trigger body (the only reader of the array in the image):
//   0x827477D8  lwz     r11, 0x34(r26)  ; lpHull->mpaLightTriggers      (console Hull +0x34)
//   0x827477E0  add     r31, r11, r27   ; &mpaLightTriggers[i]
//   0x82747884  addi    r27, r27, 0x20  ; ELEMENT STRIDE = 32
//   0x827477F0  lvx128  v1, r31, r23    ; r23 == 16 -> mPosPlusYRot @ +0x10, handed straight to
//                                       ;   BrnTraffic::ExpandPosPlusYRotToTransform -> GetTransform()
//   0x82747808  lvx128  v127, r0, r31   ; mDimensions @ +0x00
//   0x82747834  vandc128 v0, v127, <0x80000000 splat>   ; per-lane fabs of the dimensions
//   0x8274787C  lbz     r11, 0xE(r26)   ; loop bound == lpHull->muNumLightTriggers
// and the DWARF member list (:117 mDimensions, :118 mPosPlusYRot) agrees: two 16-byte SIMD lanes,
// no pointers, so console offsets are host offsets and the static_asserts below are exact. The
// same two members and the same stride 32 are what tools/assets/bundles/lane_transcode.py emits
// (STRUCTS['LightTrigger'] @ :248).
//
// [!] mDimensions ARE FULL EXTENTS, NOT HALF EXTENTS. ManageTriggers hands abs(mDimensions)
// through InAddBoxTriggerEvent::mDimensions unchanged, and it is the WORLD side that halves them:
// TriggerEntityModule::ProcessAddTriggerEvents @0x822D9520..0x822D9554 does
// `vspltisw128 v126,1 ; vcsxwfp128 v127,v126,1` (== 0.5) then `vmulfp128 v1, v0, v127` and only
// then calls rw::collision::BoxVolume::Initialize. So any point test written against this record
// must use `abs(GetDimensions()) * 0.5f` as the half extents -- see the light-region stand-in in
// BrnTriggerQueryManager.cpp, which is the one place in this tree that runs that test directly.
struct LightTrigger
{
    // :93. No standalone X360 symbol (folded into ManageTriggers' `lvx128 v127, r0, r31`), so it
    // is inline here for the same reason Hull::GetSection and friends are.
    Vector3 GetDimensions() const { return mDimensions; }

    // :94. Likewise folded on the console -- ManageTriggers calls
    // BrnTraffic::ExpandPosPlusYRotToTransform(mPosPlusYRot) directly @0x82747800, on its own result slot.
    Matrix44Affine GetTransform() const { return ExpandPosPlusYRotToTransform(mPosPlusYRot); }

    // :100 / :105 -- declared-only, the LightTriggerStartData precedent below. The record holds no
    // pointers, so both are no-ops on the shipped data and nothing in this tree calls them.
    void FixUp(const void* lpBase);
    void FixDown(const void* lpBase);

    // Layout pin. NEVER CALLED, in-class because the members it measures are private.
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(LightTrigger, mDimensions)  == 0x00), "LightTrigger::mDimensions");
        CGS_STATIC_ASSERT((offsetof(LightTrigger, mPosPlusYRot) == 0x10), "LightTrigger::mPosPlusYRot");
        CGS_STATIC_ASSERT((sizeof(LightTrigger) == 0x20), "sizeof(LightTrigger) -- ManageTriggers stride");
    }

private:
    Vector3     mDimensions;    // +0x00 (:117)  FULL extents -- see the banner
    Vector3Plus mPosPlusYRot;   // +0x10 (:118)  xyz == centre, w == Y rotation (radians)
};

// DWARF spells this "ERaceDesinationType" (sic) at BrnTrafficLightTrigger.h:145; the
// per-destination difficulty grade. Only referenced by the declared-only
// GetDestinationDifficulty below, so a forward enum decl is sufficient for this slice.
enum ERaceDesinationType ;

// BrnTrafficLightTrigger.h:133 -- the start/destination block for one traffic-light junction.
struct LightTriggerStartData
{
    // BrnTrafficLightTrigger.h:136 -- bound shared by the two bounds asserts ("<= 8").
    static const u32 KU_MAX_START_POSITIONS = 8;

    // --- attested standalone accessors (defined in BrnTrafficLightTrigger.cpp) ---
    Vector3 GetStartPosition(u32 luIndex) const;   // X360 @ 0x8231BB50
    Vector3 GetStartDirection(u32 luIndex) const;  // X360 @ 0x8231BC68

    // --- declared-only (inlined / PS3-drift in the X360 build) for shape coherence ---
    u32                 GetNumStartPositions() const { return muNumStartingPositions; }   // DWARF h:139; ARTIST inlines it (lbz 0x190 at 0x823286D8)
    u32                 GetNumDestinations() const;
    CgsID               GetDestinationID(u32 luIndex) const;
    ERaceDesinationType GetDestinationDifficulty(u32 luIndex) const;
    void                FixUp(const void* lpBase);
    void                FixDown(const void* lpBase);

private:
    Vector3 maStartingPositions[KU_MAX_START_POSITIONS];   // +0
    Vector3 maStartingDirections[KU_MAX_START_POSITIONS];  // +128
    CgsID   maDestinationIDs[16];                           // +256
    u8      maeDestinationDifficulties[16];                 // +384
    u8      muNumStartingPositions;                         // +400
    u8      muNumDestinations;                              // +401
    u8      muNumLanes;                                     // +402
};
}

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficLightTrigger.h"   // ARTIST 0x820216C4

namespace BrnTraffic
{
// GetStartPosition (X360 @ 0x8231BB50) - spawn position for start-grid slot luIndex.
// R31 = 16*luIndex + this -> &maStartingPositions[luIndex] (array at +0).
inline Vector3 LightTriggerStartData::GetStartPosition(u32 luIndex) const
{
    CGS_ASSERT_AT(muNumStartingPositions <= KU_MAX_START_POSITIONS, "muNumStartingPositions <= KU_MAX_START_POSITIONS", CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY, 280);
    CGS_ASSERT_AT(luIndex < muNumStartingPositions, "luIndex < muNumStartingPositions", CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY, 281);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(maStartingPositions[luIndex]), "RwMath::IsValid( maStartingPositions[luIndex] )", CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY, 282);
    return maStartingPositions[luIndex];
}

// GetStartDirection (X360 @ 0x8231BC68) - facing for start-grid slot luIndex.
// R31 = 16*(luIndex + 8) + this -> &maStartingDirections[luIndex] (the directions array
// follows the 8-entry positions array, base +128).
inline Vector3 LightTriggerStartData::GetStartDirection(u32 luIndex) const
{
    CGS_ASSERT_AT(muNumStartingPositions <= KU_MAX_START_POSITIONS, "muNumStartingPositions <= KU_MAX_START_POSITIONS", CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY, 289);
    CGS_ASSERT_AT(luIndex < muNumStartingPositions, "luIndex < muNumStartingPositions", CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY, 290);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(maStartingDirections[luIndex]), "RwMath::IsValid( maStartingDirections[luIndex] )", CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY, 291);
    return maStartingDirections[luIndex];
}
}

#undef CGS_BRNTRAFFICLIGHTTRIGGER_H_BODY
