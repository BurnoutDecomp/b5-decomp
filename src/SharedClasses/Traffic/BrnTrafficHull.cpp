// =============================================================================
// BrnTrafficHull.cpp -- owning .cpp for the BrnTraffic::Hull accessor family.
// The layout and the bounds-checked element accessors are in BrnTrafficHull.h;
// this file forces them out-of-line so the TU has a real object-code presence.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnTraffic::Hull::GetNeighbour      @ 0x821F5358
//   BrnTraffic::Hull::GetStaticVehicle  @ 0x82705C90
//   BrnTraffic::Hull::GetStopLine       @ 0x82705C20
// GetSection @ 0x821F52E0 stays inline in the header and is not re-emitted here.
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficSection.h"   // real Section/LaneRung (must precede Hull.h)
#include "SharedClasses/Traffic/BrnTrafficHull.h"
// [stuntrace waveB CLOSURE round] the two start-grid leaves below dereference both of these, so
// the forward declarations in BrnTrafficHull.h are not enough here.
#include "SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h"  // JunctionLogicBox (+0x3C/+0x40)
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"         // LightTriggerStartData (0x1A0)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"          // CGS_ASSERT_STREAM_AT
#include "rw/core/base/rwptr/ptrnative.h"                // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (DWARF ptrnative.h)
#include "types.hpp"

#define CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficHull.cpp"

namespace BrnTraffic
{
    // -------------------------------------------------------------------------
    // Hull::FixUp @0x827620A0 / Hull::FixDown @0x827622E0 (DWARF BrnTrafficHull.cpp:48 / :159).
    //
    // Twelve pointer slots (console +0x10 .. +0x3C) rebased against the resource block base
    // through rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (the _compile/BrnTrafficUnity2.cpp
    // call lists name one instance per pointee type: Section, SectionSpan, LaneRung, float32_t,
    // Neighbour, SectionFlow, JunctionLogicBox, StopLine, LightTrigger, LightTriggerStartData,
    // uint8_t, StaticTrafficVehicle), unconditionally: an empty per-hull array serialises as a
    // one-past-the-end offset, never as null. The statement order is the PS3 body's
    // (DecFIGS ELF 0x9B2600 / 0x989C64, where the helpers are real calls): Sections, SectionSpans,
    // Rungs, cumulative lengths, Neighbours, SectionFlows, Junctions, StopLines, LightTriggers,
    // LightTriggerStartData, the junction lookup, StaticTrafficVehicles.
    //
    // Then the element walks, in the PS3 order (junctions, static vehicles, light triggers, light
    // trigger start data, spans), with DWARF's four index locals (luJunction / luStaticVehicle /
    // luLightTrigger / luSpan, cpp:112..:115 / :166..:169). Every element FixUp / FixDown is an
    // empty endian shim on this platform (their own members' DWARF bodies hold no statement), so
    // the XDK emits no code for the loops; they still count as loops for the inliner: the streamed
    // assert below keeps StrStreamBase::operator<<(u32) inline, as ARTIST 0x827621B4..0x8276225C
    // does, where a loop-free body calls it out of line (DECISIONS D12). FixDown walks the
    // elements first and rebases afterwards.
    //
    // FixUp's asserts, in the asm's order: the streamed "too many junctions" message (line 143,
    // 0x82762154..0x82762278), then the two 16-byte table alignment checks (146 / 147) on the
    // REBASED pointers; FixDown checks the same two on the offset form, after the subtraction
    // (259 / 260). The conditions are inline expressions (their message text is the expression).
    // -------------------------------------------------------------------------
    void Hull::FixUp(const void* lpBaseData)
    {
        mpaSections = rw::RwPtrAddBasePtr(mpaSections, lpBaseData);
        mpaSectionSpans = rw::RwPtrAddBasePtr(mpaSectionSpans, lpBaseData);
        mpaRungs = rw::RwPtrAddBasePtr(mpaRungs, lpBaseData);
        mpafCumulativeRungLengths = rw::RwPtrAddBasePtr(mpafCumulativeRungLengths, lpBaseData);
        mpaNeighbourData = rw::RwPtrAddBasePtr(mpaNeighbourData, lpBaseData);
        mpaSectionFlows = rw::RwPtrAddBasePtr(mpaSectionFlows, lpBaseData);
        mpaJunctions = rw::RwPtrAddBasePtr(mpaJunctions, lpBaseData);
        mpaStopLines = rw::RwPtrAddBasePtr(mpaStopLines, lpBaseData);
        mpaLightTriggers = rw::RwPtrAddBasePtr(mpaLightTriggers, lpBaseData);
        mpaLightTriggerStartData = rw::RwPtrAddBasePtr(mpaLightTriggerStartData, lpBaseData);
        mpaLightTriggerJunctionLookup = rw::RwPtrAddBasePtr(mpaLightTriggerJunctionLookup, lpBaseData);
        mpaStaticTrafficVehicles = rw::RwPtrAddBasePtr(mpaStaticTrafficVehicles, lpBaseData);

        uint32_t luJunction;
        uint32_t luStaticVehicle;
        uint32_t luLightTrigger;
        uint32_t luSpan;

        for (luJunction = 0; luJunction < muNumJunctions; luJunction++)
        {
            mpaJunctions[luJunction].FixUp(lpBaseData);
        }
        for (luStaticVehicle = 0; luStaticVehicle < muNumStaticTraffic; luStaticVehicle++)
        {
            mpaStaticTrafficVehicles[luStaticVehicle].FixUp(lpBaseData);
        }
        for (luLightTrigger = 0; luLightTrigger < muNumLightTriggers; luLightTrigger++)
        {
            mpaLightTriggers[luLightTrigger].FixUp(lpBaseData);
        }
        for (luLightTrigger = 0; luLightTrigger < muNumLightTriggersStartData; luLightTrigger++)
        {
            mpaLightTriggerStartData[luLightTrigger].FixUp(lpBaseData);
        }
        for (luSpan = 0; luSpan < muNumSectionSpans; luSpan++)
        {
            mpaSectionSpans[luSpan].FixUp(lpBaseData);
        }

        CGS_ASSERT_STREAM_AT(muNumJunctions < KU_MAX_JUNCTIONS_PER_HULL,
                             "Hull has too many junctions. Max: " << KU_MAX_JUNCTIONS_PER_HULL << ", used: " << muNumJunctions,
                             CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 143);
        CGS_ASSERT_AT((reinterpret_cast<u32>(mpaRungs) & 0xf) == 0,
                      "( reinterpret_cast<uint32_t>( mpaRungs ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 146);
        CGS_ASSERT_AT((reinterpret_cast<u32>(mpafCumulativeRungLengths) & 0xf) == 0,
                      "( reinterpret_cast<uint32_t>( mpafCumulativeRungLengths ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 147);
    }

    void Hull::FixDown(const void* lpBaseData)
    {
        uint32_t luJunction;
        uint32_t luStaticVehicle;
        uint32_t luLightTrigger;
        uint32_t luSpan;

        for (luJunction = 0; luJunction < muNumJunctions; luJunction++)
        {
            mpaJunctions[luJunction].FixDown(lpBaseData);
        }
        for (luStaticVehicle = 0; luStaticVehicle < muNumStaticTraffic; luStaticVehicle++)
        {
            mpaStaticTrafficVehicles[luStaticVehicle].FixDown(lpBaseData);
        }
        for (luLightTrigger = 0; luLightTrigger < muNumLightTriggers; luLightTrigger++)
        {
            mpaLightTriggers[luLightTrigger].FixDown(lpBaseData);
        }
        for (luLightTrigger = 0; luLightTrigger < muNumLightTriggersStartData; luLightTrigger++)
        {
            mpaLightTriggerStartData[luLightTrigger].FixDown(lpBaseData);
        }
        for (luSpan = 0; luSpan < muNumSectionSpans; luSpan++)
        {
            mpaSectionSpans[luSpan].FixDown(lpBaseData);
        }

        mpaSections = rw::RwPtrSubtractBasePtr(mpaSections, lpBaseData);
        mpaSectionSpans = rw::RwPtrSubtractBasePtr(mpaSectionSpans, lpBaseData);
        mpaRungs = rw::RwPtrSubtractBasePtr(mpaRungs, lpBaseData);
        mpafCumulativeRungLengths = rw::RwPtrSubtractBasePtr(mpafCumulativeRungLengths, lpBaseData);
        mpaNeighbourData = rw::RwPtrSubtractBasePtr(mpaNeighbourData, lpBaseData);
        mpaSectionFlows = rw::RwPtrSubtractBasePtr(mpaSectionFlows, lpBaseData);
        mpaJunctions = rw::RwPtrSubtractBasePtr(mpaJunctions, lpBaseData);
        mpaStopLines = rw::RwPtrSubtractBasePtr(mpaStopLines, lpBaseData);
        mpaLightTriggers = rw::RwPtrSubtractBasePtr(mpaLightTriggers, lpBaseData);
        mpaLightTriggerStartData = rw::RwPtrSubtractBasePtr(mpaLightTriggerStartData, lpBaseData);
        mpaLightTriggerJunctionLookup = rw::RwPtrSubtractBasePtr(mpaLightTriggerJunctionLookup, lpBaseData);
        mpaStaticTrafficVehicles = rw::RwPtrSubtractBasePtr(mpaStaticTrafficVehicles, lpBaseData);

        CGS_ASSERT_AT((reinterpret_cast<u32>(mpaRungs) & 0xf) == 0,
                      "( reinterpret_cast<uint32_t>( mpaRungs ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 259);
        CGS_ASSERT_AT((reinterpret_cast<u32>(mpafCumulativeRungLengths) & 0xf) == 0,
                      "( reinterpret_cast<uint32_t>( mpafCumulativeRungLengths ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 260);
    }

    // =========================================================================================
    // Hull::GetJunctionForLightTrigger -- X360 0x82752870 (DWARF BrnTrafficHull.h:121)
    // =========================================================================================
    // One indirection: a light trigger names a junction through the per-hull byte lookup table,
    // and that junction index selects a 0x120-byte JunctionLogicBox. Both bounds are asserted.
    //
    //   0x82752884  lbz  r11, 0xE(r30)        ; muNumLightTriggers               (+0x0E)
    //   0x82752888  cmplw r31, r11            ; luIndex < muNumLightTriggers
    //   0x827528A0  li   r5, 0x112            ; assert line 274, BrnTrafficHull.cpp
    //   0x827528B4  lwz  r11, 0x3C(r30)       ; mpaLightTriggerJunctionLookup    (+0x3C)
    //   0x827528B8  lbz  r10, 2(r30)          ; muNumJunctions                   (+0x02)
    //   0x827528BC  lbzx r31, r11, r31        ; lu8JunctionIndex = lookup[luIndex]
    //   0x827528D4  li   r5, 0x114            ; assert line 276
    //   0x827528E4  slwi r11, r31, 3          ; \
    //   0x827528E8  lwz  r10, 0x2C(r30)       ;  |  mpaJunctions                 (+0x2C)
    //   0x827528EC  add  r11, r31, r11        ;  |  idx*9  ...
    //   0x827528F0  slwi r11, r11, 5          ;  |  ... * 32 == idx * 0x120
    //   0x827528F4  add  r3, r11, r10         ; /   &mpaJunctions[lu8JunctionIndex]
    //
    // The literal stride 0x120 IS sizeof(JunctionLogicBox) (pinned by that type's _AssertLayout),
    // so indexing the array by name reproduces the asm exactly -- the same rule GetStaticVehicle
    // (stride 80) and GetStopLine (stride 2) already follow in this file.
    // =========================================================================================
    const JunctionLogicBox* Hull::GetJunctionForLightTrigger(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muNumLightTriggers,
            "luIndex < muNumLightTriggers", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 274 /* ARTIST 0x827528A0 */);


        const u8 lu8JunctionIndex = mpaLightTriggerJunctionLookup[luIndex];
        CGS_ASSERT_AT(lu8JunctionIndex < muNumJunctions,
            "lu8JunctionIndex < muNumJunctions", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 276 /* ARTIST 0x827528D0 */);


        return &mpaJunctions[lu8JunctionIndex];
    }

    // =========================================================================================
    // Hull::GetLightTriggerStartDataForJunction -- X360 0x82752900 (DWARF BrnTrafficHull.h:124)
    // =========================================================================================
    // Picks the junction's start-grid block. A junction carries TWO independent start-data
    // indices -- JunctionLogicBox::miOfflineStartDataIndex (+0x3C) and miOnlineStartDataIndex
    // (+0x40) -- and `lbUseAlternateStartData` selects the ONLINE one. (That is what "alternate"
    // means here, and it is why ModeManager::GetStartDataForTrafficLight @0x82327310 passes FALSE
    // with `li r5,0`: an offline stunt race wants the offline grid.)
    //
    // [!] THE ALTERNATE ARM FALLS BACK, AND THE TWO SENTINEL TESTS ARE DIFFERENT. Reproduced as
    // shipped -- do NOT tidy them into one predicate:
    //   * online index, tested `cmpwi -1 / beq` @0x82752954 -- EQUALITY ONLY. -1 means "no online
    //     grid on this junction" and falls through to the offline index.
    //   * offline index, tested `cmpwi -1 / ble` @0x827529A0 and @0x827529E8 -- <= -1, i.e. ANY
    //     negative value means "no grid", and the function returns NULL (`li r3,0` @0x82752A28).
    // The console emits the offline arm TWICE (once as the alternate arm's fallback at
    // loc_82752998, once as the default arm at loc_827529E0) with the SAME code but DIFFERENT
    // baked assert lines -- 309 and 319 -- which is how we know they are two source statements
    // and not one shared tail. Written as one helper lambda here would erase that; written as the
    // straight-line form below it stays visible.
    //
    // Tail on every success arm: `lwz r10, 0x38(this)` (mpaLightTriggerStartData) plus
    // `mulli r11, idx, 0x1A0` -- and 0x1A0 == sizeof(LightTriggerStartData), so the array is
    // indexed by name.
    //
    // [!] DATA NOTE, so nobody reads an empty block as a load failure: the wave's traffic-data
    // survey (the B5TRAFFIC.BNDL transcode, tools/assets/bundles/lane_transcode.py, whose
    // LightTriggerStartData record is declared at :249-252 and console-pinned at 0x1A0 at :302)
    // reports muNumDestinations == 0 in all 443 shipped records -- only the start POSITIONS are
    // authored, the destination table is empty everywhere in the retail data. CARRIED FROM THAT
    // SURVEY, not re-measured in this pass; re-run the transcode before relying on the count. The
    // point that matters either way: a returned block with no destinations is normal.
    // =========================================================================================
    const LightTriggerStartData* Hull::GetLightTriggerStartDataForJunction(const JunctionLogicBox* lpJunction,
                                                                          bool lbOnline) const
    {
        CGS_ASSERT_AT(lpJunction, "lpJunction", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 293); // ARTIST 0x8275293C

        if (lbOnline)
        {
            s32 liStartIndex = lpJunction->GetOnlineStartDataIndex();
            if (liStartIndex != -1)
            {
                CGS_ASSERT_AT(liStartIndex < muNumLightTriggersStartData,
                              "liStartIndex < muNumLightTriggersStartData", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 301); // ARTIST 0x8275297C
                return &mpaLightTriggerStartData[liStartIndex];
            }

            // DWARF BrnTrafficHull.cpp:298 scopes the index across the online lookup and its fallback.
            liStartIndex = lpJunction->GetOfflineStartDataIndex();
            if (liStartIndex > -1)
            {
                CGS_ASSERT_AT(liStartIndex < muNumLightTriggersStartData,
                              "liStartIndex < muNumLightTriggersStartData", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 309); // ARTIST 0x827529C4
                return &mpaLightTriggerStartData[liStartIndex];
            }
        }
        else
        {
            const s32 liStartIndex = lpJunction->GetOfflineStartDataIndex();
            if (liStartIndex > -1)
            {
                CGS_ASSERT_AT(liStartIndex < muNumLightTriggersStartData,
                              "liStartIndex < muNumLightTriggersStartData", CGS_ARTIST_FILE_BRNTRAFFICHULL_CPP, 319); // ARTIST 0x82752A0C
                return &mpaLightTriggerStartData[liStartIndex];
            }
        }
        return 0;
    }

    // Out-of-line forwarders pin the three inline accessors into this TU.
    const void* Hull_GetNeighbour(const Hull& lrHull, u32 luIndex)
    {
        return lrHull.GetNeighbour(luIndex);
    }

    const StaticTrafficVehicle* Hull_GetStaticVehicle(const Hull& lrHull, u32 luIndex)
    {
        return lrHull.GetStaticVehicle(luIndex);
    }

    const StopLine* Hull_GetStopLine(const Hull& lrHull, u32 luIndex)
    {
        return lrHull.GetStopLine(luIndex);
    }
}
