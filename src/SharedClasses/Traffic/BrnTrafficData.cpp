// BrnTraffic::TrafficData runtime getters. Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   GetKillZoneRegions             @ 0x82705D08  (TrafficEntityModule::FireKillZone)
//   GetVehicleTraitsForVehicleType @ 0x82705DF0  (TrafficEntityModule::GenerateNewVehicle,
//                                                  UpdateVehicles_CreateNewVehicles)
//   GetNumPaintColours             @ 0x82705F58  (TrafficEntityModule::RenderTrafficCar)
//

#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h" // Section/LaneRung (must precede Hull.h)
#include "SharedClasses/Traffic/BrnTrafficHull.h"    // BrnTraffic::Hull (GetHull return layout, FixUp)
#include "SharedClasses/Traffic/BrnTrafficPvs.h"     // BrnTraffic::Pvs::FixUp / FixDown
#include "SharedClasses/Traffic/BrnTrafficFlowType.h"// BrnTraffic::FlowType::FixUp / FixDown
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h" // KU_MAX_HULLS / KU_MAX_VEHICLE_TYPES
#include "rw/core/base/rwptr/ptrnative.h"              // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (DWARF ptrnative.h)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "types.hpp"
#define CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficData.cpp"

namespace BrnTraffic
{
    // BrnTrafficData.cpp:38 (DWARF, file scope in namespace BrnTraffic): a u32, so the streamed version assert of
    // FixUp (:65) goes through operator<<(u32) (ARTIST 0x82763890 calls 0x821F0EC8 for it, and the u8
    // muDataVersion through the int overload 0x821F0E50).
    const u32 KU_DATA_VERSION = 44;

    // -------------------------------------------------------------------------
    // LOAD-TIME POINTER RELOCATION
    //
    // The shipped lane graph stores every pointer slot as a BYTE OFFSET from the start
    // of the TrafficData header. CgsResource::Pool::FixUpEntry @0x828EB860 calls the
    // registered type's vtable slot 4 -- TrafficDataResourceType::FixUp @0x82763E70, an
    // 8-byte thunk `mr r3,r4; b 0x827637D8` -- so TrafficData::FixUp receives the
    // resource block as BOTH `this` and the relocation base. FixDown @0x82763CB8 is the
    // exact inverse and runs INNER-FIRST (it must read a pointer before un-rebasing it).
    //
    // The slots are rebased through rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (DWARF ptrnative.h), which the PS3
    // body calls for every slot (DecFIGS ELF 0x9B2AE0 / 0x989F5C, lines :85..:95 and :235..:245, in the member
    // order of the struct). Every Traffic slot is rebased unconditionally on the console -- an empty array
    // serialises as a one-past-the-end offset, never as 0 -- so there is no null guard.
    //
    // Statement order = the PS3 line table of FixUp (:54..:153) and FixDown (:164..:264): the version assert, the
    // eleven slots, Pvs::FixUp, then one loop per DWARF local (luHull, luFlowType, luVehicleType,
    // luVehicleAsset, luVehicleTraits, luKillZone, luKillZoneRegion), the embedded light collection, the
    // paint-colour loop (luPaintColour), the two alignment checks and the two range checks. The element loops past
    // the first two walk the records' EndianSwap shims, which are empty on the console (DWARF's cpp dumps hold no
    // statement for them and ARTIST has no symbol for any): they compile to nothing but still count as loops
    // for the inliner, which keeps StrStreamBase::operator<<(u32) inline after a loop (D12; as in Hull::FixUp).
    // -------------------------------------------------------------------------

    // TrafficLightCollection::FixUp / FixDown (DWARF BrnTrafficLightCollection.h:126 / :131, cpp:166 / :131).
    // The console has no standalone symbol -- TrafficData::FixUp/FixDown inline these eight
    // slot rebases (X360 offsets +0x44/+0x48/+0x4C/+0x50/+0x54/+0x58/+0x160/+0x164, i.e. this
    // struct's +0x08..+0x1C and +0x124/+0x128).
    void TrafficLightCollection::FixUp(const void* lpBaseData)
    {
        mpaPosAndYRotations = rw::RwPtrAddBasePtr(mpaPosAndYRotations, lpBaseData);
        mpaInstanceIDs = rw::RwPtrAddBasePtr(mpaInstanceIDs, lpBaseData);
        mpauInstanceTypes = rw::RwPtrAddBasePtr(mpauInstanceTypes, lpBaseData);
        mpaTrafficLightTypes = rw::RwPtrAddBasePtr(mpaTrafficLightTypes, lpBaseData);
        mpaCoronaTypes = rw::RwPtrAddBasePtr(mpaCoronaTypes, lpBaseData);
        mpaCoronaPositions = rw::RwPtrAddBasePtr(mpaCoronaPositions, lpBaseData);
        mpauInstanceHashTable = rw::RwPtrAddBasePtr(mpauInstanceHashTable, lpBaseData);
        mpauInstanceHashToIndexLookup = rw::RwPtrAddBasePtr(mpauInstanceHashToIndexLookup, lpBaseData);
    }

    void TrafficLightCollection::FixDown(const void* lpBaseData)
    {
        mpaPosAndYRotations = rw::RwPtrSubtractBasePtr(mpaPosAndYRotations, lpBaseData);
        mpaInstanceIDs = rw::RwPtrSubtractBasePtr(mpaInstanceIDs, lpBaseData);
        mpauInstanceTypes = rw::RwPtrSubtractBasePtr(mpauInstanceTypes, lpBaseData);
        mpaTrafficLightTypes = rw::RwPtrSubtractBasePtr(mpaTrafficLightTypes, lpBaseData);
        mpaCoronaTypes = rw::RwPtrSubtractBasePtr(mpaCoronaTypes, lpBaseData);
        mpaCoronaPositions = rw::RwPtrSubtractBasePtr(mpaCoronaPositions, lpBaseData);
        mpauInstanceHashTable = rw::RwPtrSubtractBasePtr(mpauInstanceHashTable, lpBaseData);
        mpauInstanceHashToIndexLookup = rw::RwPtrSubtractBasePtr(mpauInstanceHashToIndexLookup, lpBaseData);
    }

    // X360 @0x827637D8 (DWARF BrnTrafficData.cpp:54).
    void TrafficData::FixUp(const void* lpBaseData)
    {
        uint32_t luHull;
        uint32_t luFlowType;
        uint32_t luVehicleType;
        uint32_t luVehicleAsset;
        uint32_t luVehicleTraits;
        uint32_t luKillZone;
        uint32_t luKillZoneRegion;
        uint32_t luPaintColour;

        CGS_ASSERT_STREAM_AT(muDataVersion == KU_DATA_VERSION,
                             "Traffic data out of date. Loaded: " << muDataVersion << ", expected: " << KU_DATA_VERSION,
                             CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 65);

        mpPvs = rw::RwPtrAddBasePtr(mpPvs, lpBaseData);
        mpapHulls = rw::RwPtrAddBasePtr(mpapHulls, lpBaseData);
        mpapFlowTypes = rw::RwPtrAddBasePtr(mpapFlowTypes, lpBaseData);
        mpaKillZoneIds = rw::RwPtrAddBasePtr(mpaKillZoneIds, lpBaseData);
        mpaKillZones = rw::RwPtrAddBasePtr(mpaKillZones, lpBaseData);
        mpaKillZoneRegions = rw::RwPtrAddBasePtr(mpaKillZoneRegions, lpBaseData);
        mpaVehicleTypes = rw::RwPtrAddBasePtr(mpaVehicleTypes, lpBaseData);
        mpaVehicleTypesUpdate = rw::RwPtrAddBasePtr(mpaVehicleTypesUpdate, lpBaseData);
        mpaVehicleAssets = rw::RwPtrAddBasePtr(mpaVehicleAssets, lpBaseData);
        mpaVehicleTraits = rw::RwPtrAddBasePtr(mpaVehicleTraits, lpBaseData);
        mpaPaintColours = rw::RwPtrAddBasePtr(mpaPaintColours, lpBaseData);

        mpPvs->FixUp(lpBaseData);

        for (luHull = 0; luHull < muNumHulls; luHull++)
        {
            mpapHulls[luHull] = rw::RwPtrAddBasePtr(mpapHulls[luHull], lpBaseData);
            mpapHulls[luHull]->FixUp(lpBaseData);
        }

        for (luFlowType = 0; luFlowType < muNumFlowTypes; luFlowType++)
        {
            mpapFlowTypes[luFlowType] = rw::RwPtrAddBasePtr(mpapFlowTypes[luFlowType], lpBaseData);
            mpapFlowTypes[luFlowType]->FixUp(lpBaseData);
        }

        for (luVehicleType = 0; luVehicleType < muNumVehicleTypes; luVehicleType++)
        {
            mpaVehicleTypes[luVehicleType].EndianSwap();
            mpaVehicleTypesUpdate[luVehicleType].EndianSwap();
        }

        for (luVehicleAsset = 0; luVehicleAsset < muNumVehicleAssets; luVehicleAsset++)
        {
            mpaVehicleAssets[luVehicleAsset].EndianSwap();
        }

        for (luVehicleTraits = 0; luVehicleTraits < muNumVehicleTraits; luVehicleTraits++)
        {
            mpaVehicleTraits[luVehicleTraits].EndianSwap();
        }

        for (luKillZone = 0; luKillZone < muNumKillZones; luKillZone++)
        {
            mpaKillZones[luKillZone].EndianSwap();
        }
        for (luKillZoneRegion = 0; luKillZoneRegion < muNumKillZoneRegions; luKillZoneRegion++)
        {
            mpaKillZoneRegions[luKillZoneRegion].EndianSwap();
        }

        mTrafficLights.FixUp(lpBaseData);

        for (luPaintColour = 0; luPaintColour < muNumPaintColours; luPaintColour++)
        {
        }

        // ARTIST 0x82763A58 / 0x82763A84 give each alignment guard its own message and line.
        CGS_ASSERT_AT((reinterpret_cast<u32>(mpaVehicleTypesUpdate) & 0xf) == 0,
                      "( ( (uint32_t)mpaVehicleTypesUpdate ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 147);
        CGS_ASSERT_AT((reinterpret_cast<u32>(mpaPaintColours) & 0xf) == 0,
                      "( ( (uint32_t)mpaPaintColours ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 148);

        // BrnTrafficData.cpp:151 / :152 -- both range guards test the halfword at +0x16 (muNumVehicleTypes) against
        // 96 (ARTIST 0x82763A8C..0x82763AA8 and 0x82763BA8..0x82763BB0 `lhz 0x16 ; cmplwi 0x60`), although the
        // first one's message names the hull count (muNumHulls, +0x02) and 400: reproduced as the console has it.
        CGS_ASSERT_STREAM_AT(muNumVehicleTypes <= KU_MAX_VEHICLE_TYPES,
                             "Too many traffic hulls in traffic data. Got " << muNumHulls << ", max is " << KU_MAX_HULLS,
                             CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 151);
        CGS_ASSERT_STREAM_AT(muNumVehicleTypes <= KU_MAX_VEHICLE_TYPES,
                             "Too many traffic vehicle types in traffic data. Got " << muNumVehicleTypes << ", max is "
                                 << KU_MAX_VEHICLE_TYPES,
                             CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 152);
    }

    // X360 @0x82763CB8 (DWARF BrnTrafficData.cpp:164). The exact inverse of FixUp, inner-first so every sub-object
    // is read through a still-valid pointer before that pointer is un-rebased. No version assert on this path.
    void TrafficData::FixDown(const void* lpBaseData)
    {
        uint32_t luHull;
        uint32_t luFlowType;
        uint32_t luVehicleType;
        uint32_t luVehicleAsset;
        uint32_t luVehicleTraits;
        uint32_t luKillZone;
        uint32_t luKillZoneRegion;
        uint32_t luPaintColour;

        mpPvs->FixDown(lpBaseData);

        for (luHull = 0; luHull < muNumHulls; luHull++)
        {
            mpapHulls[luHull]->FixDown(lpBaseData);
            mpapHulls[luHull] = rw::RwPtrSubtractBasePtr(mpapHulls[luHull], lpBaseData);
        }

        for (luFlowType = 0; luFlowType < muNumFlowTypes; luFlowType++)
        {
            mpapFlowTypes[luFlowType]->FixDown(lpBaseData);
            mpapFlowTypes[luFlowType] = rw::RwPtrSubtractBasePtr(mpapFlowTypes[luFlowType], lpBaseData);
        }

        for (luVehicleType = 0; luVehicleType < muNumVehicleTypes; luVehicleType++)
        {
            mpaVehicleTypes[luVehicleType].EndianSwap();
            mpaVehicleTypesUpdate[luVehicleType].EndianSwap();
        }

        for (luVehicleAsset = 0; luVehicleAsset < muNumVehicleAssets; luVehicleAsset++)
        {
            mpaVehicleAssets[luVehicleAsset].EndianSwap();
        }

        for (luVehicleTraits = 0; luVehicleTraits < muNumVehicleTraits; luVehicleTraits++)
        {
            mpaVehicleTraits[luVehicleTraits].EndianSwap();
        }

        for (luKillZone = 0; luKillZone < muNumKillZones; luKillZone++)
        {
            mpaKillZones[luKillZone].EndianSwap();
        }
        for (luKillZoneRegion = 0; luKillZoneRegion < muNumKillZoneRegions; luKillZoneRegion++)
        {
            mpaKillZoneRegions[luKillZoneRegion].EndianSwap();
        }

        mTrafficLights.FixDown(lpBaseData);

        for (luPaintColour = 0; luPaintColour < muNumPaintColours; luPaintColour++)
        {
        }

        mpPvs = rw::RwPtrSubtractBasePtr(mpPvs, lpBaseData);
        mpapHulls = rw::RwPtrSubtractBasePtr(mpapHulls, lpBaseData);
        mpapFlowTypes = rw::RwPtrSubtractBasePtr(mpapFlowTypes, lpBaseData);
        mpaKillZoneIds = rw::RwPtrSubtractBasePtr(mpaKillZoneIds, lpBaseData);
        mpaKillZones = rw::RwPtrSubtractBasePtr(mpaKillZones, lpBaseData);
        mpaKillZoneRegions = rw::RwPtrSubtractBasePtr(mpaKillZoneRegions, lpBaseData);
        mpaVehicleTypes = rw::RwPtrSubtractBasePtr(mpaVehicleTypes, lpBaseData);
        mpaVehicleTypesUpdate = rw::RwPtrSubtractBasePtr(mpaVehicleTypesUpdate, lpBaseData);
        mpaVehicleAssets = rw::RwPtrSubtractBasePtr(mpaVehicleAssets, lpBaseData);
        mpaVehicleTraits = rw::RwPtrSubtractBasePtr(mpaVehicleTraits, lpBaseData);
        mpaPaintColours = rw::RwPtrSubtractBasePtr(mpaPaintColours, lpBaseData);
    }

    // @0x82705F58. Asserts the paint-colour count is non-zero ("muNumPaintColours > 0",
    // BrnTrafficData.h:247 -- the X360 `cmplwi r11,0; bne` fires the assert when the count is 0)
    // then returns the u8 count read at +0x168 (`lbz 0x168`). The DWARF return type is int32_t.
    s32 TrafficData::GetNumPaintColours() const
    {
        CGS_ASSERT_AT(muNumPaintColours != 0,
            "muNumPaintColours > 0",
                CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 247 /* ARTIST 0x82705F80 */);

        return muNumPaintColours;
    }

    // TrafficData::GetHull is header-inline now (BrnTrafficDataResourceType.h): ARTIST has no function of that name.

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
    const LightTriggerStartData* TrafficData::GetStartDataForTrafficLight(LightTriggerId lTriggerId,
                                                                         bool lbOnline) const
    {
        // [bmFull17 traffic2] IsValid() written out: ARTIST 0x8231CC5C extracts the hull (rlwinm 24,16,31) and tests it
        // against 0xFFFF at 0x8231CC64, then tests clrlwi 24 against 0xFF at 0x8231CC70, then materialises the bool
        // (li 1 / li 0, clrlwi 24, cmplwi 0 at 0x8231CC74..0x8231CC84). Needs header IsValid() = GetHull() != 0xFFFF
        // && GetLightTriggerIndex() != 0xFF (BrnTrafficLightTrigger.h:70), see LOG.
        // LightTriggerId::IsValid() (DWARF BrnTrafficLightTrigger.h:70), inlined by the console exactly as
        // at the SetStartingGrid site. This assert is what NAMES that predicate. Locals and lines are
        // DWARF's: luHull :267, lpHull :270, luLightTrigger :273, lpJunction :277, lpStartData :280.
        CGS_ASSERT_AT(static_cast<bool>(lTriggerId.GetHull() != 0xFFFFu && lTriggerId.GetLightTriggerIndex() != 0xFFu), "lTriggerId.IsValid()", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 265);

        const u32 luHull = lTriggerId.GetHull();
        CGS_ASSERT_AT(luHull < muNumHulls, "luHull < muNumHulls", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 268);

        const Hull* lpHull = mpapHulls[luHull];
        CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 271);

        const u32 luLightTrigger = lTriggerId.GetLightTriggerIndex();
        CGS_ASSERT_AT(luLightTrigger < lpHull->muNumLightTriggers,
                      "luLightTrigger < lpHull->muNumLightTriggers", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 274);

        const JunctionLogicBox* lpJunction = lpHull->GetJunctionForLightTrigger(luLightTrigger);
        CGS_ASSERT_AT(lpJunction != 0, "lpJunction", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 278);

        return lpHull->GetLightTriggerStartDataForJunction(lpJunction, lbOnline);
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
    const JunctionLogicBox* TrafficData::GetJunctionLogicBoxForTrafficLight(LightTriggerId lTriggerId) const
    {
        // [bmFull17 traffic2] IsValid() written out, see GetStartDataForTrafficLight: hull extract 0x82207FA4, tests
        // 0x82207FA8 / 0x82207FB4, bool materialised 0x82207FB8..0x82207FC8. Header lead in LOG.
        // LightTriggerId::IsValid() (DWARF BrnTrafficLightTrigger.h:70), inlined by the console as the two
        // all-ones tests above. Locals and lines are DWARF's: luHull :302, lpHull :305,
        // luLightTrigger :308, lpJunction :312.
        CGS_ASSERT_AT(static_cast<bool>(lTriggerId.GetHull() != 0xFFFFu && lTriggerId.GetLightTriggerIndex() != 0xFFu), "lTriggerId.IsValid()", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 300);

        const u32 luHull = lTriggerId.GetHull();
        CGS_ASSERT_AT(luHull < muNumHulls, "luHull < muNumHulls", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 303);

        const Hull* lpHull = mpapHulls[luHull];
        CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 306);

        const u32 luLightTrigger = lTriggerId.GetLightTriggerIndex();
        CGS_ASSERT_AT(luLightTrigger < lpHull->muNumLightTriggers,
                      "luLightTrigger < lpHull->muNumLightTriggers", CGS_ARTIST_BRNTRAFFICDATA_H_FILE, 309);

        return lpHull->GetJunctionForLightTrigger(luLightTrigger);
    }

    // =========================================================================================
    // TrafficData::FindKillZone -- X360 0x827570A0 (DWARF BrnTrafficData.h:80)
    // ADDITIVE (crash parity FX-TRAFFICLIGHTS, 2026-09-25). Its one caller is
    // TrafficEntityModule::FireKillZone @0x827343B8 (HandleExternalRequests' KILLZONE arm, 110).
    // =========================================================================================
    // A binary search of the id-sorted mpaKillZoneIds; the kill zone is the same index of
    // mpaKillZones.
    //   0x827570AC  lhz r11, 0x1A(r3) ; addi r9, r11, -1  ; high = muNumKillZones - 1 (signed; 0 zones -> -1)
    //   0x827570BC  cmpwi r9, 0 ; blt                      ; nothing to search
    //   0x827570C8  add ; srawi 1 ; addze                  ; mid = (low + high) / 2, signed division
    //   0x827570D8  ldx r10, mid*8, mpaKillZoneIds (+0x20) ; cmpld r28, r10 -- UNSIGNED 64-bit compare
    //   0x827570E0  bge -> ble found / low = mid + 1       ; else high = mid - 1
    //   0x827570F4  cmpw low, high ; ble loop
    //   0x827570FC  the BrnTrafficData.cpp:303 (0x12F) tripwire "Failed to find traffic kill zone with id "
    //               << id << ". Your traffic & trigger data are probably out of date.", then return NULL
    //   0x827571A4  lwz r10, 0x24(r3) ; slwi mid, 2 ; add ; return &mpaKillZones[mid] (stride 4 ==
    //               sizeof(KillZone))
    const KillZone* TrafficData::FindKillZone(KillZoneId lKillZoneId) const
    {
        s32 liLow  = 0;
        s32 liHigh = static_cast<s32>(muNumKillZones) - 1;
        while (liLow <= liHigh)
        {
            const s32        liMid = (liLow + liHigh) / 2;
            const KillZoneId lMid  = mpaKillZoneIds[liMid];
            if (lKillZoneId < lMid)
            {
                liHigh = liMid - 1;
            }
            else if (lKillZoneId > lMid)
            {
                liLow = liMid + 1;
            }
            else
            {
                return &mpaKillZones[liMid];
            }
        }

        CGS_FAIL_STREAM_AT("Failed to find traffic kill zone with id " << lKillZoneId
                           << ". Your traffic & trigger data are probably out of date.",
                           CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 303);
        return 0;
    }
}

// FOLDED FROM BrnTrafficData_wBT_01.cpp
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"

#include "SharedClasses/Traffic/BrnTrafficPvs.h"            // Pvs::GetHullIndexForPoint / GetCellSize
#include "SharedClasses/Traffic/BrnTrafficHull.h"           // Hull::GetSection / mpaRungs
#include "SharedClasses/Traffic/BrnTrafficSection.h"        // Section / LaneRung
#include "GameShared/GameClasses/Containers/CgsArray.h"     // Array<u16,400>
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                  // Dot / Normalize / IsValid / axes

#include <cmath>   // std::sqrt

// BrnTrafficData partfile (blocked-TU wave): the nearest-lane search, beside its home
// SharedClasses/Traffic/BrnTrafficData.cpp (asserts cite BrnTrafficData.cpp).

namespace BrnTraffic
{
    namespace
    {
        // The console's all-lanes self-equality test on a VecFloat (vcmpeqfp. v, v, v).
        inline bool IsValidVecFloat(VecFloat lfValue)
        {
            return lfValue.mV.x == lfValue.mV.x && lfValue.mV.y == lfValue.mV.y
                && lfValue.mV.z == lfValue.mV.z && lfValue.mV.w == lfValue.mV.w;
        }

        // Every lane of lfLhs strictly greater than the same lane of lfRhs (vcmpgtfp. "all true").
        inline bool AllGreater(VecFloat lfLhs, VecFloat lfRhs)
        {
            return lfLhs.mV.x > lfRhs.mV.x && lfLhs.mV.y > lfRhs.mV.y && lfLhs.mV.z > lfRhs.mV.z && lfLhs.mV.w > lfRhs.mV.w;
        }

        inline VecFloat SplatScalar(f32 lfValue) { return VecFloat(lfValue); }
    }

    // BrnTrafficData.h. Search the hull under lPosition plus the hulls under the four
    // points lfMaxDistance away along +Z, +X, -Z and -X (each hull once), for the lane segment
    // whose start rung is nearest to lPosition within lfMaxDistance and whose direction is within
    // lfMinCosAngleToDir of lDirection. Each hull searched shrinks the radius to the best distance
    // so far. Sole caller: TrafficEntityModule::UpdateParams_TryToReinsertParam.
    bool TrafficData::FindNearestLaneForPoint(Vector3 lPosition, VecFloat lfMaxDistance, Vector3 lDirection,
                                              VecFloat lfMinCosAngleToDir, u32* lpuOutHull, u32* lpuOutSection,
                                              f32* lpfOutParam, u32* lpuOutSegment) const
    {
        CGS_ASSERT_AT(lpuOutHull != 0, "lpuOutHull", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 339);
        CGS_ASSERT_AT(lpuOutSection != 0, "lpuOutSection", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 340);
        CGS_ASSERT_AT(lpfOutParam != 0, "lpfOutParam", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 341);
        CGS_ASSERT_AT(lpuOutSegment != 0, "lpuOutSegment", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 342);
        CGS_ASSERT_AT(AllGreater(mpPvs->GetCellSize(), lfMaxDistance), "lfMaxDistance < mpPvs->GetCellSize()",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 343);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "RwMath::IsValid( lPosition )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 344);
        CGS_ASSERT_AT(IsValidVecFloat(lfMaxDistance), "RwMath::IsValid( lfMaxDistance )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 345);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lDirection), "RwMath::IsValid( lDirection )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 346);
        CGS_ASSERT_AT(IsValidVecFloat(lfMinCosAngleToDir), "RwMath::IsValid( lfMinCosAngleToDir )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 347);

        static const s32 KI_NUM_PROBES = 4;
        const Vector3 laProbeDirections[KI_NUM_PROBES] =
        {
            rw::math::vpu::GetVector3_ZAxis(),
            rw::math::vpu::GetVector3_XAxis(),
            -rw::math::vpu::GetVector3_ZAxis(),
            -rw::math::vpu::GetVector3_XAxis(),
        };

        CgsContainers::Array<u16, 400> lHulls;
        lHulls.Clear();
        lHulls.Append(static_cast<u16>(mpPvs->GetHullIndexForPoint(lPosition)));

        for (s32 liProbe = 0; liProbe < KI_NUM_PROBES; ++liProbe)
        {
            const Vector3& lrDirection = laProbeDirections[liProbe];
            const rw::math::vpu::VectorIntrinsic lProbeLanes = {
                lfMaxDistance.mV.x * lrDirection.mV.x + lPosition.mV.x,
                lfMaxDistance.mV.y * lrDirection.mV.y + lPosition.mV.y,
                lfMaxDistance.mV.z * lrDirection.mV.z + lPosition.mV.z,
                lfMaxDistance.mV.w * lrDirection.mV.w + lPosition.mV.w
            };
            const Vector3 lProbe(lProbeLanes);
            const u16 luHull = static_cast<u16>(mpPvs->GetHullIndexForPoint(lProbe));
            if (lHulls.FindFirstInstanceOf(luHull) == lHulls.KU_INVALID)
                lHulls.Append(luHull);
        }

        bool lbFound = false;
        VecFloat lfSearchDistance = lfMaxDistance;
        for (u32 luIndex = 0; luIndex < lHulls.GetLength(); ++luIndex)
        {
            const u32 luHull = lHulls.GetItem(luIndex);
            u32 luSection = 0;
            f32 lfParam = 0.0f;
            u32 luSegment = 0;
            if (FindNearestLaneForPointInHull(luHull, lPosition, lfSearchDistance, lDirection, lfMinCosAngleToDir,
                                              &luSection, &lfParam, &luSegment, lfSearchDistance))
            {
                lbFound        = true;
                *lpuOutHull    = luHull;
                *lpuOutSection = luSection;
                *lpfOutParam   = lfParam;
                *lpuOutSegment = luSegment;
            }
        }
        return lbFound;
    }

    // BrnTrafficData.h. Within one hull: for every lane segment (rung i -> rung i+1 of
    // every section) measure the squared distance from lPosition to the segment's start rung
    // point; a candidate nearer than the best so far (initially lfMaxDistance squared) counts
    // when the segment's direction makes a cosine of at least lfMinCosAngleToDir with lDirection
    // (a zero-length segment scores -1). On success the section, segment, the segment index as
    // the parameter, and the best distance (0 for a coincident point) are handed back.
    bool TrafficData::FindNearestLaneForPointInHull(u32 luHull, Vector3 lPosition, VecFloat lfMaxDistance,
                                                    Vector3 lDirection, VecFloat lfMinCosAngleToDir,
                                                    u32* lpuOutSection, f32* lpfOutParam, u32* lpuOutSegment,
                                                    VecFloat& lfOutDistance) const
    {
        const Hull* lpHull = mpapHulls[luHull];

        f32  lfBestDistanceSquared = lfMaxDistance.mV.x * lfMaxDistance.mV.x;
        u32  luBestSection = 255;
        u32  luBestSegment = 0xFFFFFFFFu;
        bool lbFound = false;

        for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
        {
            const Section* lpSection = lpHull->GetSection(luSection);
            const LaneRung* lpRung = &lpHull->mpaRungs[lpSection->muRungOffset];

            for (u32 luSegment = 0; luSegment < lpSection->GetNumSegments(); ++luSegment, ++lpRung)
            {
                const Vector3 lToPosition = lPosition - lpRung[0].maPoints[0];
                const f32 lfDistanceSquared = rw::math::vpu::Dot(lToPosition, lToPosition);
                if (!(lfDistanceSquared >= lfBestDistanceSquared))
                {
                    const Vector3 lSegment = lpRung[1].maPoints[0] - lpRung[0].maPoints[0];
                    const f32 lfSegmentLengthSquared = rw::math::vpu::Dot(lSegment, lSegment);
                    const f32 lfCosAngle = (lfSegmentLengthSquared == 0.0f)
                                         ? -1.0f
                                         : rw::math::vpu::Dot(rw::math::vpu::Normalize(lSegment), lDirection);
                    if (!AllGreater(lfMinCosAngleToDir, SplatScalar(lfCosAngle)))
                    {
                        lfBestDistanceSquared = lfDistanceSquared;
                        luBestSection = luSection;
                        luBestSegment = luSegment;
                        lbFound = true;
                    }
                }
            }
        }

        if (lbFound)
        {
            *lpuOutSection = luBestSection;
            *lpuOutSegment = luBestSegment;
            *lpfOutParam   = static_cast<f32>(luBestSegment);

            const f32 lfDistance = (lfBestDistanceSquared == 0.0f) ? 0.0f : std::sqrt(lfBestDistanceSquared);
            lfOutDistance = SplatScalar(lfDistance);
        }
        return lbFound;
    }
}

#undef CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP
