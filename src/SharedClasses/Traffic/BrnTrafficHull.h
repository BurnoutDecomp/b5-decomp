#pragma once
#define CGS_ARTIST_BRNTRAFFICHULL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficHull.h"
// =============================================================================
// BrnTraffic::Hull -- the per-hull traffic-graph geometry block of the TrafficData
// resource. Member order and names are DWARF-authoritative
// (dwarfdump/SharedClasses/Traffic/BrnTrafficHull.h, struct @ :53).
//
// The pointer block starts at +0x10, where the X360 asm reads mpaSections
// (`lwz r10, 0x10(r30)`). The 16 leading scalar bytes (7 u8, 1 alignment pad, u16
// muNumRungs, 2 u16 lights, 2 u8 counters) put it there with no synthetic padding.
//
// Native four-byte pointer slots and the inline asset table are checked below.
// =============================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h"        // Section / LaneRung / Neighbour (real home)
#include "SharedClasses/Traffic/BrnTrafficStaticTraffic.h"  // StaticTrafficVehicle (by value in the array)
#include "SharedClasses/Traffic/BrnTrafficSectionFlow.h"    // SectionFlow (real pointee for mpaSectionFlows)
#include "SharedClasses/Traffic/Junctions/BrnTrafficStopLine.h" // StopLine (real pointee for mpaStopLines)
#include <cstddef>   // offsetof (native layout checks)

namespace BrnTraffic
{

// PARK -- still un-homed. These are pointer targets only inside Hull, so opaque
// forward declarations suffice. Their DWARF homes (BrnTrafficSection.h siblings,
// BrnJunctionLogicBox.h) are not reconstructed yet. StopLine is homed now
// (Junctions/BrnTrafficStopLine.h, included above).
struct SectionSpan;
struct LightTrigger;
struct LightTriggerStartData;
class  JunctionLogicBox;

// BrnTrafficHull.h:53 -- per-hull traffic-graph geometry block.
struct Hull
{
    // --- scalar header (offsets +0 .. +15) -----------------------------------
    u8  muNumSections;              // +0   (GetSection bounds field)
    u8  muNumSectionSpans;          // +1
    u8  muNumJunctions;             // +2
    u8  muNumStoplines;             // +3
    u8  muNumNeighbours;            // +4
    u8  muNumStaticTraffic;         // +5
    u8  muNumVehicleAssets;         // +6
    u8  maPad7;                     // +7   (alignment hole before muNumRungs)
    u16 muNumRungs;                 // +8
    u16 muFirstTrafficLight;        // +10
    u16 muLastTrafficLight;         // +12
    u8  muNumLightTriggers;         // +14
    u8  muNumLightTriggersStartData;// +15

    // --- pointer block (starts at +0x10 on X360) -----------------------------
    Section*               mpaSections;                 // +0x10
    LaneRung*              mpaRungs;
    f32*                   mpafCumulativeRungLengths;
    Neighbour*            mpaNeighbourData;
    SectionSpan*          mpaSectionSpans;
    StaticTrafficVehicle* mpaStaticTrafficVehicles;
    SectionFlow*          mpaSectionFlows;
    JunctionLogicBox*     mpaJunctions;
    StopLine*             mpaStopLines;
    LightTrigger*         mpaLightTriggers;
    LightTriggerStartData* mpaLightTriggerStartData;
    u8*                    mpaLightTriggerJunctionLookup;

    // BrnTrafficHull.h:90 -- inline per-hull vehicle-asset index table.
    static const u32 KU_MAX_VEHICLE_ASSETS_PER_HULL = 16;
    u8 mauVehicleAssets[KU_MAX_VEHICLE_ASSETS_PER_HULL];

    // X360 @ 0x821F52E0. Bounds-asserts luIndex against muNumSections, then returns
    // &mpaSections[luIndex] (stride 48, from the asm index math).
    inline const Section* GetSection(u32 luIndex) const;

    // Console-inlined, with its own range assert; returns &mpaSectionSpans[luIndex].
    inline const SectionSpan* GetSectionSpan(u32 luIndex) const;

    // DWARF BrnTrafficHull.h:106 `const SectionFlow * GetFlowData(uint32_t) const`; ARTIST holds no function
    // of that name and inlines it with its range assert on h:264 ("luIndex < muNumSections", RebuildGeneratorList
    // 0x82742F58 li r5,0x108; CalcTimeToNextGeneration 0x82721B..).
    inline const SectionFlow* GetFlowData(u32 luIndex) const;

    // DWARF BrnTrafficHull.h:108 `const float32_t * GetRungLengthsForSection(uint32_t) const`, body local
    // `const Section * lpSection` (h:216). The cumulative rung-length table is one array for the whole hull, so a
    // section's slice starts at its own muRungOffset (ARTIST TrafficEntityModule::UpdateParams_HandleLaneChanges
    // 0x82725AEC..0x82725B18: a second GetSection call, `lwz r11,0(r11) ; slwi r11,r11,2 ; add r6,r11,r10` over the
    // table at hull+0x18).
    inline const f32* GetRungLengthsForSection(u32 luSection) const;

    // X360 @ 0x821F5358. asm: assert(mpaNeighbourData != 0); assert(luIndex <
    // muNumNeighbours); return mpaNeighbourData + 4*luIndex (`slwi r11, r29, 2`), which is
    // sizeof(Neighbour) -- the element type is modelled and sizeof-pinned in
    // BrnTrafficSection.h, so this indexes by name.
    inline const Neighbour* GetNeighbour(u32 luIndex) const;

    // DWARF BrnTrafficHull.h:100. Console-inlined; the ship's assert sits at
    // BrnTrafficHull.h:231 (Section::FindNeighbourForRung @0x82752C2C hoists it out of the
    // scan loop, which is why the whole array -- not one element -- is the accessor).
    inline const Neighbour* GetNeighbours() const;

    // X360 @ 0x82705C90 (DWARF BrnTrafficHull.h:130). asm:
    // `return 80 * luIndex + *(this + 36);` -- +36 is the console's
    // mpaStaticTrafficVehicles slot and 80 is sizeof(StaticTrafficVehicle), so
    // indexing by name reproduces it. Assert baked at BrnTrafficHull.h:297.
    inline const StaticTrafficVehicle* GetStaticVehicle(u32 luIndex) const;

    // X360 @ 0x82705C20. asm: assert(luIndex < muNumStoplines);
    // return mpaStopLines + 2*luIndex (`slwi r10, r30, 1`) -- 2 == sizeof(StopLine), so
    // this indexes by name.
    inline const StopLine* GetStopLine(u32 luIndex) const;

    // ===========================================================================================
    // [stuntrace waveB CLOSURE round, 2026-08-26] THE START-GRID LEAF PAIR. Both are REAL
    // standalone X360 exports (not inlines) and both are bodied in BrnTrafficHull.cpp; together
    // they are everything TrafficData::GetStartDataForTrafficLight @0x8231CC48 does after its own
    // bounds checks, and therefore everything ModeManager::SetStartingGrid needs to seat a car.
    // Shapes are DWARF-exact (BrnTrafficHull.h:121 and :124); the console's asserts for both live
    // in SharedClasses/Traffic/BrnTrafficHull.cpp (path string @0x820C1BA8), which is why the
    // bodies are in this directory's .cpp rather than inline here.
    //
    //   GetJunctionForLightTrigger          @ 0x82752870  (asserts BrnTrafficHull.cpp:274 / :276)
    //   GetLightTriggerStartDataForJunction @ 0x82752900  (asserts :293 / :301 / :309 / :319)
    //
    // The second one returns NULL for a junction that has no start grid of the requested flavour;
    // that is an AUTHORED outcome, not a failure -- see the .cpp banner.
    const JunctionLogicBox*      GetJunctionForLightTrigger(u32 luIndex) const;
    const LightTriggerStartData* GetLightTriggerStartDataForJunction(const JunctionLogicBox* lpJunction,
                                                                    bool lbUseAlternateStartData) const;
    // ===========================================================================================

    // X360 @0x827620A0 / @0x827622E0 (DWARF :135 / :140). Rebases the twelve
    // consecutive pointer slots (console +0x10..+0x3C) against the resource block
    // base, then asserts the junction count and the two 16-byte alignment guards.
    // Called per hull from TrafficData::FixUp / FixDown; bodied in the .cpp.
    void FixUp(const void* lpBaseData);
    void FixDown(const void* lpBaseData);
};

// ARTIST pointer stores at 82762114..14C and the following inline asset table.
CGS_STATIC_ASSERT((offsetof(Hull, muNumRungs)                    == 0x08), "Hull::muNumRungs");
CGS_STATIC_ASSERT((offsetof(Hull, mpaSections)                   == 0x10), "Hull::mpaSections");
CGS_STATIC_ASSERT((offsetof(Hull, mpaRungs)                      == 0x14), "Hull::mpaRungs");
CGS_STATIC_ASSERT((offsetof(Hull, mpaLightTriggerJunctionLookup) == 0x3C), "Hull::mpaLightTriggerJunctionLookup");
CGS_STATIC_ASSERT((offsetof(Hull, mauVehicleAssets)              == 0x40), "Hull::mauVehicleAssets");
CGS_STATIC_ASSERT((sizeof(Hull) == 0x50), "X360 Hull stride");

// The accessors below carry the header lines ARTIST bakes into their tripwires (string at
// 0x820035D0): GetSection h:185, GetNeighbour h:247/248, GetStopLine h:280, GetStaticVehicle
// h:297. This header's layout is not the original's, so the lines are given explicitly.

inline const Section* Hull::GetSection(u32 luIndex) const
{
    CGS_ASSERT_AT(luIndex < muNumSections,
        "luIndex < muNumSections",
            CGS_ARTIST_BRNTRAFFICHULL_FILE, 185 /* ARTIST 0x821F5310 */);
    return &mpaSections[luIndex];
}

inline const SectionSpan* Hull::GetSectionSpan(u32 luIndex) const
{
    // ARTIST 0x8275C5B8 (DebugComponent::DrawPressure) inlines it with the header's line 200.
    CGS_ASSERT_AT(luIndex < muNumSectionSpans, "luIndex < muNumSectionSpans", CGS_ARTIST_BRNTRAFFICHULL_FILE, 200);
    return &mpaSectionSpans[luIndex];
}

inline const SectionFlow* Hull::GetFlowData(u32 luIndex) const
{
    CGS_ASSERT_AT(luIndex < muNumSections, "luIndex < muNumSections", CGS_ARTIST_BRNTRAFFICHULL_FILE, 264);
    return &mpaSectionFlows[luIndex];
}

inline const f32* Hull::GetRungLengthsForSection(u32 luSection) const
{
    const Section* lpSection = GetSection(luSection);
    return mpafCumulativeRungLengths + lpSection->muRungOffset;
}

inline const Neighbour* Hull::GetNeighbour(u32 luIndex) const
{
    CGS_ASSERT_AT(mpaNeighbourData != 0,
        "mpaNeighbourData",
            CGS_ARTIST_BRNTRAFFICHULL_FILE, 247 /* ARTIST 0x821F5388 */);
    CGS_ASSERT_AT(luIndex < muNumNeighbours,
        "luIndex < muNumNeighbours",
            CGS_ARTIST_BRNTRAFFICHULL_FILE, 248 /* ARTIST 0x821F53B0 */);
    return &mpaNeighbourData[luIndex];
}

inline const Neighbour* Hull::GetNeighbours() const
{
    CGS_ASSERT_AT(mpaNeighbourData != 0, "mpaNeighbourData", CGS_ARTIST_BRNTRAFFICHULL_FILE, 231);
    return mpaNeighbourData;
}

inline const StaticTrafficVehicle* Hull::GetStaticVehicle(u32 luIndex) const
{
    CGS_ASSERT_AT(luIndex < muNumStaticTraffic,
        "luIndex < muNumStaticTraffic",
            CGS_ARTIST_BRNTRAFFICHULL_FILE, 297 /* ARTIST 0x82705CC0 */);
    return &mpaStaticTrafficVehicles[luIndex];
}

inline const StopLine* Hull::GetStopLine(u32 luIndex) const
{
    CGS_ASSERT_AT(luIndex < muNumStoplines,
        "luIndex < muNumStoplines",
            CGS_ARTIST_BRNTRAFFICHULL_FILE, 280 /* ARTIST 0x82705C50 */);
    return &mpaStopLines[luIndex];
}

}

#undef CGS_ARTIST_BRNTRAFFICHULL_FILE
