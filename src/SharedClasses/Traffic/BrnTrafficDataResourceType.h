#ifndef BRN_TRAFFIC_DATA_RESOURCE_TYPE_H
#define BRN_TRAFFIC_DATA_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "BrnCommonTypes.h"                                // Vector4
#include "SharedClasses/Traffic/BrnTrafficKillZone.h"      // KillZone, KillZoneRegion
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"   // LightTriggerId (GetStartDataForTrafficLight / GetJunctionLogicBoxForTrafficLight)
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"   // VehicleTypeData, VehicleTypeUpdateData
#include "SharedClasses/Traffic/BrnTrafficVehicleTraits.h" // VehicleTraits
#include "SharedClasses/Traffic/BrnTrafficVehicleAsset.h"  // VehicleAsset
#include "SharedClasses/Traffic/Junctions/BrnTrafficLightCollection.h" // TrafficLightCollection (by value)
#include <cstddef>                                         // offsetof

namespace BrnTraffic
{
// Forward decls: TrafficData hands these out only by pointer, and their real layouts live
// in their own owning headers (BrnTrafficHull.h / BrnTrafficPvs.h / BrnTrafficFlowType.h),
// which the .cpp files that dereference the results #include.
struct Hull;
class  Pvs;
struct FlowType;
// [stuntrace waveB fix round] returned by GetStartDataForTrafficLight below; real layout is
// SharedClasses/Traffic/BrnTrafficLightTrigger.h:32.
struct LightTriggerStartData;
// [stuntrace waveD D1] returned by GetJunctionLogicBoxForTrafficLight below; real layout is
// SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h (0x120, DWARF BrnJunctionLogicBox.h:77).
// Pointer-only here, exactly like the four above -- the .cpp that dereferences it includes that
// header. Spelled `class` because that is what its owning header declares it as.
class JunctionLogicBox;

// =============================================================================
// BrnTraffic::TrafficData -- the serialised lane graph ("BaseTraffic", resource type
// 65538, shipped in B5TRAFFIC.BNDL). DWARF home BrnTrafficData.h:54.
//
// SERIALISED FORM / RELOCATION (X360-attested, 2026-07-29 lane-data wave):
//   Every pointer member below is stored on disc as a BYTE OFFSET from the start of
//   this header, and CgsResource::Pool::FixUpEntry @0x828EB860 turns them into real
//   pointers by calling vtable slot 4 -- TrafficDataResourceType::FixUp @0x82763E70, an
//   8-byte thunk (`mr r3,r4; b 0x827637D8`) that hands TrafficData::FixUp the resource
//   block as BOTH this and the relocation base.
//   ⚠️ That thunk is ABSENT from .ida-exports/ because it has no .pdata unwind record,
//   so IDA never promoted it to a function -- which is the whole reason this type looked
//   like it "had no FixUp" and why TrafficData::FixUp @0x827637D8 looks xref-less (it is
//   reached only through the vtable). It is a real, registered virtual: the vtable at
//   0x820A1520 holds {GetTypeID 0x82752560, GetSerialisedResourceDescriptor 0x82760660,
//   DeSerialise, FixDown 0x82763E68, FixUp 0x82763E70, ...}.
//
// The native resource keeps the original four-byte pointer slots. Its member
// offsets and complete header size are checked below.
// =============================================================================
struct TrafficData
{
    // KU_DATA_VERSION (44) is a u32 constant of BrnTrafficData.cpp (DWARF BrnTrafficData.cpp:38), not a member:
    // TrafficData::FixUp's streamed assert (:65) formats it through operator<<(u32).
    u8  muDataVersion;           // +0x00 (:56)
    u16 muNumHulls;               // +0x02 (:59)
    u32 muSizeInBytes;            // +0x04 (:60)  total serialised byte size

    Pvs*       mpPvs;             // (:62)  X360 +0x08  the hull lookup grid
    Hull**     mpapHulls;         // (:63)  X360 +0x0C  muNumHulls entries
    FlowType** mpapFlowTypes;     // (:65)  X360 +0x10  muNumFlowTypes entries

    u16 muNumFlowTypes;           // (:67)  X360 +0x14
    u16 muNumVehicleTypes;        // (:68)  X360 +0x16
    u8  muNumVehicleAssets;       // (:69)  X360 +0x18
    u8  muNumVehicleTraits;       // (:70)  X360 +0x19
    u16 muNumKillZones;           // (:72)  X360 +0x1A
    u16 muNumKillZoneRegions;     // (:73)  X360 +0x1C

    typedef u64 KillZoneId;                             // BrnTrafficKillZone.h:37
    KillZoneId*            mpaKillZoneIds;              // (:76)  X360 +0x20
    KillZone*              mpaKillZones;                // (:77)  X360 +0x24
    KillZoneRegion*        mpaKillZoneRegions;          // (:78)  X360 +0x28
    VehicleTypeData*       mpaVehicleTypes;             // (:80)  X360 +0x2C
    VehicleTypeUpdateData* mpaVehicleTypesUpdate;       // (:81)  X360 +0x30 (16-aligned)
    VehicleAsset*          mpaVehicleAssets;            // (:82)  X360 +0x34
    VehicleTraits*         mpaVehicleTraits;            // (:83)  X360 +0x38

    TrafficLightCollection mTrafficLights;              // (:85)  X360 +0x3C..+0x168

    u8       muNumPaintColours;   // (:87)  X360 +0x168
    Vector4* mpaPaintColours;     // (:89)  X360 +0x16C (16-aligned)

    // Load-time pointer relocation (X360 @0x827637D8 / @0x82763CB8). The base is the
    // resource block itself; the DWARF signature is `void FixUp(const void*)` (:95/:100).
    void FixUp(const void* lpBaseData);
    void FixDown(const void* lpBaseData);

    // Runtime getters bodied in BrnTrafficData.cpp. X360 entry points:
    //   GetKillZoneRegions             @ 0x82705D08  (DWARF :111)
    //   GetVehicleTraitsForVehicleType @ 0x82705DF0  (DWARF :116)
    //   GetNumPaintColours             @ 0x82705F58  (DWARF :126)
    const KillZoneRegion* GetKillZoneRegions(u32 luOffset) const;

    //  -- the nearest-lane search (bodied in BrnTrafficData_wBT_01.cpp).
    bool FindNearestLaneForPoint(Vector3 lPosition, VecFloat lfMaxDistance, Vector3 lDirection,
                                 VecFloat lfMinCosAngleToDir, u32* lpuOutHull, u32* lpuOutSection,
                                 f32* lpfOutParam, u32* lpuOutSegment) const;
    bool FindNearestLaneForPointInHull(u32 luHull, Vector3 lPosition, VecFloat lfMaxDistance,
                                       Vector3 lDirection, VecFloat lfMinCosAngleToDir,
                                       u32* lpuOutSection, f32* lpfOutParam, u32* lpuOutSegment,
                                       VecFloat& lfOutDistance) const;
    const VehicleTraits*  GetVehicleTraitsForVehicleType(u32 luVehicleType) const;
    s32                   GetNumPaintColours() const;

    // ADDITIVE (crash parity FX-TRAFFICLIGHTS, 2026-09-25) -- FindKillZone @ 0x827570A0 (DWARF :80), bodied in
    // BrnTrafficData.cpp: the kill zone with this id (binary search over the sorted mpaKillZoneIds), or NULL
    // after the BrnTrafficData.cpp:303 tripwire. Caller: TrafficEntityModule::FireKillZone @0x827343B8.
    const KillZone*       FindKillZone(KillZoneId lKillZoneId) const;

    // Thin hull-array accessor over mpapHulls. DWARF declares no such member (BrnTrafficData.h:54 holds the
    // `Hull** mpapHulls` the game code indexes), ARTIST holds no function of this name, and every caller reads
    // `mpapHulls[luHull]` inline with no check (OnlineRaceMode::GetBestStartGridID 0x82330BCC..0x82330BD8:
    // `lwz r10,0xC(r3); slwi r9,r25,2; lwzx r29,r9,r10`), so the accessor is header-inline.
    const Hull* GetHull(u32 luHull) const { return mpapHulls[luHull]; }

    // [stuntrace waveB fix round, 2026-08-26] X360 0x8231CC48 -- a REAL standalone export, not an
    // inline. Resolves a packed LightTriggerId ({ hull index = bits 8..23, light-trigger index =
    // bits 0..7 }) to that junction's start-grid block. Callers: ModeManager::
    // GetStartDataForTrafficLight @0x82327310 (passes lbUseAlternateStartData = FALSE, `li r5,0`
    // @0x82327360) and GameStateModule::SendSetUpAllEventStartsMessage.
    // Console body, walked instruction for instruction this pass (asserts verbatim, all baked
    // against "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficData.h"):
    //   :265 "lTriggerId.IsValid()"                        -- (id>>8) != 0xFFFF && (id&0xFF) != 0xFF
    //   :268 "luHull < muNumHulls"                         -- muNumHulls read at +0x02
    //   :271 "lpHull"                                      -- mpapHulls[luHull]
    //   :274 "luLightTrigger < lpHull->muNumLightTriggers" -- Hull+0x0E
    //   :278 "lpJunction"                                  -- Hull::GetJunctionForLightTrigger
    //   tail: return Hull::GetLightTriggerStartDataForJunction(lpHull, lpJunction, lbAlternate)
    // [x] BODIED 2026-08-26 (wave-B CLOSURE round) in BrnTrafficData.cpp -- this banner used to
    // read "DECLARE-ONLY: the body needs BrnTraffic::JunctionLogicBox (288-byte stride, fields at
    // +60/+64), which is UN-HOMED in this tree". That was accurate and is now stale: the type has
    // a real header home at SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h (promoted out of
    // GameSource/.../BrnTrafficHullRuntime.cpp, where it had been declared under its own
    // "RETIRE THIS BLOCK when BrnJunctionLogicBox.h lands" note). Both callees landed with it:
    // Hull::GetJunctionForLightTrigger @0x82752870 and
    // Hull::GetLightTriggerStartDataForJunction @0x82752900, in BrnTrafficHull.cpp.
    // [!] The validity test is an ASSERT, not a guard -- see the body's banner before adding any
    // early return; SetStartingGrid @0x82328678 is the caller that tests the handle itself.
    const LightTriggerStartData* GetStartDataForTrafficLight(LightTriggerId lTriggerId,
                                                             bool lbOnline) const;

    // [stuntrace waveD, agent D1] X360 0x82207F90 (DWARF BrnTrafficData.h:99) -- a REAL standalone
    // export. THE ONLY LightTriggerId -> JunctionLogicBox MAP IN THE IMAGE, and therefore the only
    // way anything reaches JunctionLogicBox::muEventJunctionID, the key into PROGRESSION.DAT's
    // EventJunction table. Its two console callers are the two halves of the offline event-start
    // chain: GameStateModule::CheckIfPlayerIsAtJunctionWithAnEvent @0x82390418 (the junction
    // prompt) and GameStateModule::StartModeAtLights @0x82396CF8 (the actual start).
    //
    // Same packed handle as GetStartDataForTrafficLight above and the SAME four bounds checks in
    // the same order, only with a different tail -- the console really does write the pair out
    // twice rather than share a helper. Walked instruction for instruction (assert strings and
    // lines verbatim, all baked against "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficData.h"):
    //   0x82207FA4  extrwi r30, r28, 16,8    ; luHull = (id >> 8) & 0xFFFF -- the 0x39 owner tag
    //                                        ;   sits in bits 24..31 and this mask drops it
    //   0x82207FB0  clrlwi r11, r28, 24      ; luLightTrigger = id & 0xFF
    //   0x82207FE0  li r5, 0x12C             ; :300 "lTriggerId.IsValid()"
    //   0x82207FF4  lhz  r11, 2(r29)         ; muNumHulls (+0x02)
    //   0x82208008  li r5, 0x12F             ; :303 "luHull < muNumHulls"
    //   0x8220801C  lwz  r11, 0xC(r29)       ; mpapHulls (console +0x0C)
    //   0x82208024  lwzx r29, r10, r11       ; lpHull = mpapHulls[luHull]
    //   0x82208038  li r5, 0x132             ; :306 "lpHull"
    //   0x8220804C  lbz  r11, 0xE(r29)       ; lpHull->muNumLightTriggers (+0x0E)
    //   0x82208064  li r5, 0x135             ; :309 "luLightTrigger < lpHull->muNumLightTriggers"
    //   0x82208080  bl   Hull::GetJunctionForLightTrigger   ; TAIL CALL -- no null check on the
    //                                        ;   result here (its caller does that itself)
    // [!] LIKE ITS SIBLING, THE VALIDITY TEST IS AN ASSERT, NOT A GUARD -- read the
    // GetStartDataForTrafficLight banner above before adding any early return.
    const JunctionLogicBox* GetJunctionLogicBoxForTrafficLight(LightTriggerId lTriggerId) const;
};

#define CGS_ARTIST_BRNTRAFFICDATA_H_FILE "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficData.h"

inline const KillZoneRegion* TrafficData::GetKillZoneRegions(u32 luOffset) const
{
    // ARTIST 0x82705DCC and caller 0x8273445C.
    CGS_ASSERT_STREAM_AT(luOffset < muNumKillZoneRegions,
                         "Attempt to access kill zone region " << luOffset << " when max is " << muNumKillZoneRegions,
                         CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 194);
    return &mpaKillZoneRegions[luOffset];
}

inline const VehicleTraits* TrafficData::GetVehicleTraitsForVehicleType(u32 luVehicleType) const
{
    // ARTIST 0x82705E90 and 0x82705F38, called at 0x82736838.
    CGS_ASSERT_STREAM_AT(luVehicleType < muNumVehicleTypes, "Out of range vehicle type: " << luVehicleType,
                         CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 212);
    const u32 luTraitsIndex = mpaVehicleTypes[luVehicleType].muTraitsId;
    CGS_ASSERT_STREAM_AT(luTraitsIndex < muNumVehicleTraits,
                         "Out of range vehicle traits in data: " << luTraitsIndex << ", used by vehicle id " << luVehicleType,
                         CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 215);
    return &mpaVehicleTraits[luTraitsIndex];
}

// ---- ARTIST serialized resource layout -------------------------------------------
CGS_STATIC_ASSERT((offsetof(TrafficData, muSizeInBytes)         == 0x004), "TrafficData::muSizeInBytes");
CGS_STATIC_ASSERT((offsetof(TrafficData, mpPvs)                 == 0x008), "TrafficData::mpPvs");
CGS_STATIC_ASSERT((offsetof(TrafficData, mpapHulls)             == 0x00C), "TrafficData::mpapHulls");
CGS_STATIC_ASSERT((offsetof(TrafficData, mpapFlowTypes)         == 0x010), "TrafficData::mpapFlowTypes");
CGS_STATIC_ASSERT((offsetof(TrafficData, muNumFlowTypes)        == 0x014), "TrafficData::muNumFlowTypes");
CGS_STATIC_ASSERT((offsetof(TrafficData, muNumKillZoneRegions)  == 0x01C), "TrafficData::muNumKillZoneRegions");
CGS_STATIC_ASSERT((offsetof(TrafficData, mpaKillZoneIds)        == 0x020), "TrafficData::mpaKillZoneIds");
CGS_STATIC_ASSERT((offsetof(TrafficData, mpaVehicleTraits)      == 0x038), "TrafficData::mpaVehicleTraits");
CGS_STATIC_ASSERT((offsetof(TrafficData, mTrafficLights)        == 0x03C), "TrafficData::mTrafficLights");
CGS_STATIC_ASSERT((offsetof(TrafficData, muNumPaintColours)     == 0x168), "TrafficData::muNumPaintColours");
CGS_STATIC_ASSERT((offsetof(TrafficData, mpaPaintColours)       == 0x16C), "TrafficData::mpaPaintColours");
CGS_STATIC_ASSERT((sizeof(TrafficData) == 0x170), "X360 TrafficData header size");

class TrafficDataResourceType : public CgsResource::Type
{
public:
    uint32_t                        GetTypeID() const ;
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    void                            FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void                            FixUp(void* lpResource, const rw::Resource& lrResource) const ;
};
}


namespace BrnTraffic
{

// @0x82705F58. Asserts the paint-colour count is non-zero ("muNumPaintColours > 0",
// BrnTrafficData.h:247 -- the X360 `cmplwi r11,0; bne` fires the assert when the count is 0)
// then returns the u8 count read at +0x168 (`lbz 0x168`). The DWARF return type is int32_t.
inline s32 TrafficData::GetNumPaintColours() const
{
    CGS_ASSERT_AT(muNumPaintColours != 0,
        "muNumPaintColours > 0",
            CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 247 /* ARTIST 0x82705F80 */);

    return muNumPaintColours;
}

} // namespace BrnTraffic

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#include "SharedClasses/Traffic/BrnTrafficHull.h"

namespace BrnTraffic
{
    // =========================================================================================
    // TrafficData::GetStartDataForTrafficLight -- X360 0x8231CC48 (DWARF BrnTrafficData.h:95)
    // =========================================================================================
    // [stuntrace waveB CLOSURE round, 2026-08-26] Bodied. This was the last link hole on the
    // seat-the-cars path: ModeManager::SetStartingGrid @0x82328608 -> ModeManager::
    // GetStartDataForTrafficLight @0x82327310 -> HERE -> Hull::GetJunctionForLightTrigger ->
    // Hull::GetLightTriggerStartDataForJunction. Its two callees landed in BrnTrafficHull.cpp
    // this pass, and BrnTraffic::JunctionLogicBox got a real header home
    // (SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h), which is what had blocked it.
    //
    // A LightTriggerId packs { hull index = bits 8..23, light-trigger index = bits 0..7 } and
    // BOTH halves carry an all-ones "none" sentinel. Every step is asserted; assert lines are
    // baked against "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficData.h" (path string
    // @0x820063??; the asserts are 265 / 268 / 271 / 274 / 278).
    //
    //   0x8231CC5C  extrwi r30, r28, 16,8    ; luHull        = (id >> 8) & 0xFFFF
    //   0x8231CC64  cmplwi r30, 0xFFFF       ; \ IsValid()
    //   0x8231CC6C  clrlwi r11, r28, 24      ;  |  luLightTrigger = id & 0xFF
    //   0x8231CC70  cmplwi r11, 0xFF         ; /
    //   0x8231CC9C  li r5, 0x109             ; assert 265 "lTriggerId.IsValid()"
    //   0x8231CCB0  lhz  r11, 2(r29)         ; muNumHulls (+0x02)
    //   0x8231CCC4  li r5, 0x10C             ; assert 268 "luHull < muNumHulls"
    //   0x8231CCD8  lwz  r11, 0xC(r29)       ; mpapHulls  (console +0x0C)
    //   0x8231CCE0  lwzx r29, r10, r11       ; lpHull = mpapHulls[luHull]
    //   0x8231CCF4  li r5, 0x10F             ; assert 271 "lpHull"
    //   0x8231CD08  lbz  r11, 0xE(r29)       ; lpHull->muNumLightTriggers (+0x0E)
    //   0x8231CD20  li r5, 0x112             ; assert 274 "luLightTrigger < lpHull->muNumLightTriggers"
    //   0x8231CD3C  bl   Hull::GetJunctionForLightTrigger
    //   0x8231CD54  li r5, 0x116             ; assert 278 "lpJunction"
    //   0x8231CD74  b/bl Hull::GetLightTriggerStartDataForJunction(lpHull, lpJunction, a3)
    //
    // [!] THE VALIDITY TEST IS AN ASSERT, NOT A GUARD. The console asserts and then carries on
    // into the hull lookup with the sentinel index; it never returns early. Callers that can
    // legitimately hold an invalid handle test it THEMSELVES first -- SetStartingGrid @0x82328678
    // does exactly that and skips the whole grid loop, which is the authored path for a mode
    // started away from lights. Do not "harden" this by returning NULL: that would silently
    // change which of the two behaviours a caller gets.
    //
    // [!] `lbUseAlternateStartData` selects the junction's ONLINE start-data index; see the
    // GetLightTriggerStartDataForJunction banner in BrnTrafficHull.cpp for the two different
    // -1 sentinel tests and the NULL return. ModeManager passes FALSE (`li r5,0` @0x82327360).
    // =========================================================================================
    inline const LightTriggerStartData* TrafficData::GetStartDataForTrafficLight(LightTriggerId lTriggerId,
                                                                         bool lbOnline) const
    {
        // LightTriggerId::IsValid() (DWARF BrnTrafficLightTrigger.h:70), inlined by the console exactly as
        // at the SetStartingGrid site. This assert is what NAMES that predicate. Locals and lines are
        // DWARF's: luHull :267, lpHull :270, luLightTrigger :273, lpJunction :277, lpStartData :280.
        CGS_ASSERT_AT(lTriggerId.IsValid(), "lTriggerId.IsValid()", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 265);

        const u32 luHull = lTriggerId.GetHull();
        CGS_ASSERT_AT(luHull < muNumHulls, "luHull < muNumHulls", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 268);

        const Hull* lpHull = mpapHulls[luHull];
        CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 271);

        const u32 luLightTrigger = lTriggerId.GetLightTriggerIndex();
        CGS_ASSERT_AT(luLightTrigger < lpHull->muNumLightTriggers,
                      "luLightTrigger < lpHull->muNumLightTriggers", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 274);

        const JunctionLogicBox* lpJunction = lpHull->GetJunctionForLightTrigger(luLightTrigger);
        CGS_ASSERT_AT(lpJunction != 0, "lpJunction", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 278);

        const LightTriggerStartData* lpStartData = lpHull->GetLightTriggerStartDataForJunction(lpJunction, lbOnline);
        return lpStartData;
    }

    // =========================================================================================
    // TrafficData::GetJunctionLogicBoxForTrafficLight -- X360 0x82207F90 (DWARF BrnTrafficData.h:99)
    // =========================================================================================
    // [stuntrace waveD, agent D1] THE LightTriggerId -> JunctionLogicBox MAP. Nothing else in the
    // image performs it, and every consumer of an "event junction" goes through it:
    //   GameStateModule::CheckIfPlayerIsAtJunctionWithAnEvent @0x82390418 and
    //   GameStateModule::StartModeAtLights @0x82396CF8
    // both call it, read JunctionLogicBox::muEventJunctionID (+0x38) off the result, and use that
    // id to linear-search ProgressionData's EventJunction table for the offline RaceEventData.
    //
    // It is the STRUCTURAL TWIN of GetStartDataForTrafficLight above -- the same handle decode and
    // the same four bounds checks, in the same order, against the same members, with four DIFFERENT
    // baked assert lines (300 / 303 / 306 / 309 instead of 265 / 268 / 271 / 274). That is not a
    // shared helper the compiler duplicated: the two source statements are 35 lines apart in
    // BrnTrafficData.h, so both are written out here rather than folded into one.
    //
    //   0x82207FA4  extrwi r30, r28, 16,8    ; luHull         = (id >> 8) & 0xFFFF
    //   0x82207FB0  clrlwi r11, r28, 24      ; luLightTrigger = id & 0xFF
    //   0x82207FA8  cmplwi r30, 0xFFFF       ; \ IsValid(): NEITHER half may be all-ones
    //   0x82207FB4  cmplwi r11, 0xFF         ; /
    //   0x82207FE0  li r5, 0x12C             ; assert 300 "lTriggerId.IsValid()"
    //   0x82207FF4  lhz  r11, 2(r29)         ; muNumHulls (+0x02)
    //   0x82208008  li r5, 0x12F             ; assert 303 "luHull < muNumHulls"
    //   0x8220801C  lwz  r11, 0xC(r29)       ; mpapHulls (console +0x0C)
    //   0x82208024  lwzx r29, r10, r11       ; lpHull = mpapHulls[luHull]
    //   0x82208038  li r5, 0x132             ; assert 306 "lpHull"
    //   0x8220804C  lbz  r11, 0xE(r29)       ; lpHull->muNumLightTriggers (+0x0E)
    //   0x82208064  li r5, 0x135             ; assert 309 "luLightTrigger < lpHull->muNumLightTriggers"
    //   0x82208080  bl   Hull::GetJunctionForLightTrigger  (tail call, result returned unchecked)
    //
    // [!] THE 0x39 OWNER TAG DOES NOT NEED MASKING OFF FIRST, and code that "helpfully" strips it
    // is wrong twice over. `extrwi r30, r28, 16, 8` extracts bits 8..23 only, so the tag in bits
    // 24..31 is already dropped by the hull decode; and the SENTINEL test is against the extracted
    // 16-bit hull (0xFFFF), which a pre-masked id would still satisfy. Keep the packed handle
    // exactly as TrafficEntityModule::ManageTriggers @0x827477EC..0x827477FC built it --
    // `(hull << 8) | 0x39000000 | lightTriggerIndex`.
    //
    // [!] NO NULL CHECK ON THE RESULT HERE. GetStartDataForTrafficLight's sibling body asserts
    // "lpJunction" before using it; this one tail-calls and hands the pointer straight back. Its
    // callers do their own test. Reproduced as shipped.
    // =========================================================================================
    inline const JunctionLogicBox* TrafficData::GetJunctionLogicBoxForTrafficLight(LightTriggerId lTriggerId) const
    {
        // LightTriggerId::IsValid() (DWARF BrnTrafficLightTrigger.h:70), inlined by the console as the two
        // all-ones tests above. Locals and lines are DWARF's: luHull :302, lpHull :305,
        // luLightTrigger :308, lpJunction :312.
        CGS_ASSERT_AT(lTriggerId.IsValid(), "lTriggerId.IsValid()", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 300);

        const u32 luHull = lTriggerId.GetHull();
        CGS_ASSERT_AT(luHull < muNumHulls, "luHull < muNumHulls", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 303);

        const Hull* lpHull = mpapHulls[luHull];
        CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 306);

        const u32 luLightTrigger = lTriggerId.GetLightTriggerIndex();
        CGS_ASSERT_AT(luLightTrigger < lpHull->muNumLightTriggers,
                      "luLightTrigger < lpHull->muNumLightTriggers", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 309);

        const JunctionLogicBox* lpJunction = lpHull->GetJunctionForLightTrigger(luLightTrigger);
        return lpJunction;
    }
}


#endif
