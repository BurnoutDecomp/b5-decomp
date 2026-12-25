#pragma once

// =============================================================================
// BrnTrafficLightCollection.h  (NEW OWNING HEADER)
//
// Home for BrnTraffic::TrafficLightType and BrnTraffic::TrafficLightCollection --
// the read-only, fixed-up (relocated-pointer) view over a track's baked traffic-
// light corona data. The X360 retail XEX bakes this exact header path into the
// collection's bounds asserts (".../sharedclasses/traffic/Junctions/
// BrnTrafficLightCollection.h", lines 208/215/222/223/230/231/248/249/288/294/295).
//
// Member offsets are pinned by the X360 asm across this batch's six functions:
//   +0x00  u16  muNumTrafficLights          lhz 0(this)
//   +0x02  u16  muNumTrafficLightTypes      lhz 2(this)
//   +0x04  u16  muNumCoronas                lhz 4(this)
//   +0x08  Vector3Plus* mpaPosAndYRotations lwz 8(this)   ; 16-byte stride (lvx, slwi ,4)
//   +0x0C  u32*  mpaInstanceIDs             (DWARF; not touched by this batch)
//   +0x10  u8*   mpauInstanceTypes          lwz 0x10(this); lbzx  (GetInstanceType)
//   +0x14  TrafficLightType* mpaTrafficLightTypes  lwz 0x14(this); slwi ,1 (2-byte stride)
//   +0x18  u8*   mpaCoronaTypes             lwz 0x18(this); lbzx (corona colour state)
//   +0x1C  Vector3* mpaCoronaPositions      lwz 0x1C(this); lvx  (16-byte stride)
//   +0x20  u16   mauInstanceHashOffsets[129]  lhzx this[luHash+16]/[luHash+17]
//   +0x124 u32*  mpauInstanceHashTable      lwz 0x124(this); +4*idx
//   +0x128 u16*  mpauInstanceHashToIndexLookup lwz 0x128(this); lhzx 2*idx
//
// (mauInstanceHashOffsets is a u16[129] at u16 index 16 == byte 0x20; 129*2 = 0x102
// bytes end at 0x122; the two trailing pointers begin at 0x124, so a 2-byte tail pad
// sits after the array.)
//
// DWARF (BrnTrafficLightCollection.h) is authoritative for member NAMES/offsets and
// method SHAPES; the six batch methods are DEFINED in the .cpp, the rest declared for
// a coherent type (bodies live in other TUs). GetCoronaState is declared because
// CalcArbitraryAmberCoronaTransform references it; its body is another TU's.
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficSharedMaths.h"
#include "BrnCommonTypes.h"                             // Vector3, Vector3Plus, Matrix44Affine
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT
#include "GameSource/Graphics/BrnCoronaManager.h"       // BrnCoronaManager::BrnSubmissionInterface, BrnCoronaType, eCoronaTypeTrafficLight*
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h" // BrnTraffic::ETrafficLightState (DWARF BrnTrafficSharedConstants.h:86)
// ARTIST 0x8221A4B0 loads this spelling for GetInstancePos.
#ifndef CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE
#define CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\Junctions/BrnTrafficLightCollection.h"
#endif

#include <cstddef>                                      // offsetof (the host-layout pins in _AssertLayout)

namespace BrnTraffic
{
    // The corona colour state (X360 stores it per corona as a u8 in mpaCoronaTypes).
    // Pinned by CalcArbitraryAmberCoronaTransform's asm: the per-corona type is asserted
    // `< 3` (`E_TRAFFICLIGHTSTATE_COUNT`) and an AMBER corona is the `== 1` state.
    // [L3 RACEINTRO 2026-09-27, structural merge of the BL-1 ODR fork] The type is the DWARF's
    // BrnTraffic::ETrafficLightState (BrnTrafficSharedConstants.h:86, included above). This header
    // carried a second copy of the same enum, so no TU could hold both homes; the copy is retired
    // and these asserts prove the home carries the retired copy's values, enumerator by enumerator.
    CGS_STATIC_ASSERT((E_TRAFFICLIGHTSTATE_RED   == 0), "ETrafficLightState: RED is 0, as the retired copy");
    CGS_STATIC_ASSERT((E_TRAFFICLIGHTSTATE_AMBER == 1), "ETrafficLightState: AMBER is 1, as the retired copy");
    CGS_STATIC_ASSERT((E_TRAFFICLIGHTSTATE_GREEN == 2), "ETrafficLightState: GREEN is 2, as the retired copy");
    CGS_STATIC_ASSERT((E_TRAFFICLIGHTSTATE_COUNT == 3), "ETrafficLightState: COUNT is 3, as the retired copy");

    // DWARF BrnTrafficLightCollection.h:60 -- a 2-byte record naming a type's corona run
    // (offset + count into the collection's flat corona arrays). Stride pinned at 2 by
    // GetTrafficLightType (slwi ,1); fields pinned by CalcArbitraryAmberCoronaTransform
    // (lbz 0 = muCoronaOffset, lbz 1 = muNumCoronas).
    struct TrafficLightType
    {
        u8 muCoronaOffset;  // +0
        u8 muNumCoronas;    // +1
    };

    // DWARF BrnTrafficLightCollection.h:78.
    struct TrafficLightCollection
    {
    public:
        // --- attested in this batch ---

        // CalcInstanceTransform @ 0x82753910
        Matrix44Affine CalcInstanceTransform(u32 luInstance) const;

        // CalcArbitraryAmberCoronaTransform @ 0x82757478
        const Matrix44Affine CalcArbitraryAmberCoronaTransform(u32 luInstance) const;

        // RenderCoronasForInstance @ 0x827571B8 -- submit this instance's active-state
        // coronas to the world corona buffer (back-face + distance culled, distance-scaled).
        void RenderCoronasForInstance(
            u32 luInstance,
            u32 luActiveStates,
            BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
            Vector3 lCameraPosition,
            Vector3 lCameraDirection,
            VecFloat lCullDistSq) const;

        // GetInstanceIndexForInstanceID @ 0x8274F590
        s32 GetInstanceIndexForInstanceID(u32 luInstanceID) const;

        // --- declared for a coherent type (DWARF); bodies live in other TUs ---
        // [L3 RACEINTRO 2026-09-27, the BL-1 merge] :82 -- a header inline (the retired
        // SharedClasses/Traffic/BrnTrafficLightCollection.h carried this body).
        u32 GetNumTrafficLights() const { return muNumTrafficLights; }
        // [L3 RACEINTRO 2026-09-27] :93 -- a header inline, bodied at this header's lines 266 / 267:
        // MainDirector::CalcTrafficLightSpace @0x8221A3A8 inlines it (0x8221A56C..0x8221A5C4) as the
        // "luInstance < muNumTrafficLights" tripwire (li r5, 0x10A == 266), the "mpaPosAndYRotations"
        // tripwire (li r5, 0x10B == 267), then `lvx128` of mpaPosAndYRotations[luInstance] (slwi ,4):
        // the whole 16-byte lane, the Y rotation riding in w.
        const Vector3 GetInstancePos(u32 luInstance) const
        {
            CGS_ASSERT_AT(luInstance < muNumTrafficLights, "luInstance < muNumTrafficLights", CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 266);
            CGS_ASSERT_AT(mpaPosAndYRotations, "mpaPosAndYRotations", CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 267);

            const Vector3Plus& lrPosAndYRotation = mpaPosAndYRotations[luInstance];
            const Vector3 lInstancePos(__lvx(&lrPosAndYRotation, 0));
            return lInstancePos;
        }
        void FixUp(const void* lpBaseData);
        void FixDown(const void* lpBaseData);

        // Native serialized record; a member function can check the private fields.
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((sizeof(TrafficLightType) == 2), "TrafficLightType stride");
            CGS_STATIC_ASSERT((sizeof(TrafficLightCollection) == 0x12C), "X360 traffic light collection size");
            CGS_STATIC_ASSERT((offsetof(TrafficLightCollection, mpaPosAndYRotations) == 0x08),
                          "TrafficLightCollection::mpaPosAndYRotations");
            CGS_STATIC_ASSERT((offsetof(TrafficLightCollection, mpaCoronaPositions) == 0x1C),
                          "TrafficLightCollection::mpaCoronaPositions");
            CGS_STATIC_ASSERT((offsetof(TrafficLightCollection, mauInstanceHashOffsets) == 0x20),
                          "TrafficLightCollection::mauInstanceHashOffsets");
            CGS_STATIC_ASSERT((offsetof(TrafficLightCollection, mpauInstanceHashTable) == 0x124),
                          "TrafficLightCollection::mpauInstanceHashTable");
            CGS_STATIC_ASSERT((offsetof(TrafficLightCollection, mpauInstanceHashToIndexLookup) == 0x128),
                          "TrafficLightCollection::mpauInstanceHashToIndexLookup");
        }

    private:
        // DWARF BrnTrafficLightCollection.h:167/168.
        static const u32 KU_INSTANCE_ID_HASH_MASK       = 127;  // 0x7F
        static const u32 KU_INSTANCE_ID_HASH_TABLE_SIZE = 129;  // 0x81

        // GetInstanceType @ 0x8274F438 -- mpauInstanceTypes[luInstance].
        u32 GetInstanceType(u32 luInstance) const;
        // GetTrafficLightType @ 0x8274F4A0 -- &mpaTrafficLightTypes[luType].
        const TrafficLightType* GetTrafficLightType(u32 luType) const;
        // GetCoronaState @ 0x8274F510 -- mpaCoronaTypes[luCorona] as ETrafficLightState.
        // NOT an inline: a real out-of-line symbol (32 insns), asserts baked at :222/:223.
        // Body in BrnTrafficLightCollection.cpp.
        ETrafficLightState GetCoronaState(u32 luCorona) const;
        // GetCoronaPosition @ 0x82753820 -- mpaCoronaPositions[luCorona] (validated).
        Vector3 GetCoronaPosition(u32 luCorona) const;

        // --- data members (offsets pinned by the X360 asm; see header banner) ---
        u16 muNumTrafficLights;                  // +0x00
        u16 muNumTrafficLightTypes;              // +0x02
        u16 muNumCoronas;                        // +0x04
        Vector3Plus* mpaPosAndYRotations;        // +0x08
        u32* mpaInstanceIDs;                     // +0x0C
        u8*  mpauInstanceTypes;                  // +0x10
        TrafficLightType* mpaTrafficLightTypes;  // +0x14
        u8*  mpaCoronaTypes;                     // +0x18
        Vector3* mpaCoronaPositions;             // +0x1C
        u16  mauInstanceHashOffsets[129];        // +0x20 (129*u16; +2-byte tail pad)
        u32* mpauInstanceHashTable;              // +0x124
        u16* mpauInstanceHashToIndexLookup;      // +0x128
    };
}

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNTRAFFICLIGHTCOLLECTION_H_BODY "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\Junctions/BrnTrafficLightCollection.h"

namespace BrnTraffic
{
    // -- GetCoronaPosition @ 0x82753820 -------------------------------------------
    inline Vector3 TrafficLightCollection::GetCoronaPosition(u32 luCorona) const
    {
        CGS_ASSERT_AT(luCorona < muNumCoronas, "luCorona < muNumCoronas", CGS_BRNTRAFFICLIGHTCOLLECTION_H_BODY, 230);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mpaCoronaPositions[luCorona]),
            "RwMath::IsValid( mpaCoronaPositions[luCorona] )", CGS_BRNTRAFFICLIGHTCOLLECTION_H_BODY, 231);

        return mpaCoronaPositions[luCorona];
    }
}

#undef CGS_BRNTRAFFICLIGHTCOLLECTION_H_BODY


namespace BrnTraffic {
    // -- CalcInstanceTransform @ 0x82753910 ---------------------------------------
    inline Matrix44Affine TrafficLightCollection::CalcInstanceTransform(u32 luInstance) const
    {
        CGS_ASSERT_AT(luInstance < muNumTrafficLights,
            "luInstance < muNumTrafficLights", CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 248 /* ARTIST 0x82753944 */);

        CGS_ASSERT_AT(mpaPosAndYRotations,
            "mpaPosAndYRotations", CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 249 /* ARTIST 0x8275396C */);

        return ExpandPosPlusYRotToTransform(mpaPosAndYRotations[luInstance]);
    }

    // -- GetCoronaState @ 0x8274F510 (32 insns) -----------------------------------
    // NOT a console header inline as this header's own
    // banner assumed: it is a real out-of-line symbol, found via xrefs_from of
    // RenderCoronasForInstance @0x827571B8 and dumped with headless idat on a private
    // .i64 copy (scratchpad/waveQ7/ida_q7t/). It has no .ida-exports JSON and no ledger
    // row -- an exporter-run gap. Its two baked assert lines 0xDE == 222 and 0xDF == 223
    // are already listed in this header's banner, which is what confirms the home.
    //   lhz  r11,4(this) ; cmplw luCorona,r11 ; blt -> assert "luCorona < muNumCoronas"  :222
    //   lwz  r11,0x18(this) ; lbzx r11,r11,luCorona ; cmplwi r11,3 ; blt
    //        -> assert "mpaCoronaTypes[luCorona] < E_TRAFFICLIGHTSTATE_COUNT"            :223
    //   lwz  r11,0x18(this) ; lbzx r3,r11,luCorona ; return
    // The console RE-LOADS mpaCoronaTypes for the return (0x8274F554 and 0x8274F580 are
    // two separate `lwz 0x18`), so the two subscripts are written out rather than cached.
    inline ETrafficLightState TrafficLightCollection::GetCoronaState(u32 luCorona) const
    {
        CGS_ASSERT_AT(luCorona < muNumCoronas, "luCorona < muNumCoronas",
                      CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 222);
        CGS_ASSERT_AT(mpaCoronaTypes[luCorona] < E_TRAFFICLIGHTSTATE_COUNT,
                      "mpaCoronaTypes[luCorona] < E_TRAFFICLIGHTSTATE_COUNT",
                      CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 223);

        return static_cast<ETrafficLightState>(mpaCoronaTypes[luCorona]);
    }

    // -- GetInstanceIndexForInstanceID @ 0x8274F590 -------------------------------
    // Resolve a persistent instance ID to its dense index via the ID hash table.
    // Returns -1 if the ID is not present. mauInstanceHashOffsets is a u16[129] at
    // member offset 0x20 (u16 index 16), which is why the asm addresses the two
    // bucket offsets as this[luHash+16]/[luHash+17].
    inline s32 TrafficLightCollection::GetInstanceIndexForInstanceID(u32 luInstanceID) const
    {
        const u32 luHash = luInstanceID & KU_INSTANCE_ID_HASH_MASK;
        CGS_ASSERT_AT((luHash + 1) < KU_INSTANCE_ID_HASH_TABLE_SIZE,
            "(luHash + 1) < KU_INSTANCE_ID_HASH_TABLE_SIZE",
                CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 288 /* ARTIST 0x8274F5C4 */);


        const u32 luBeginIndex = mauInstanceHashOffsets[luHash];
        const u32 luEndIndex   = mauInstanceHashOffsets[luHash + 1];
        CGS_ASSERT_AT(luEndIndex >= luBeginIndex,
            "luEndIndex >= luBeginIndex",
                CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 294 /* ARTIST 0x8274F600 */);

        CGS_ASSERT_AT(luEndIndex <= muNumTrafficLights,
            "luEndIndex <= muNumTrafficLights",
                CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 295 /* ARTIST 0x8274F628 */);


        for (u32 luIndex = luBeginIndex; luIndex < luEndIndex; ++luIndex)
        {
            if (mpauInstanceHashTable[luIndex] == luInstanceID)
            {
                return mpauInstanceHashToIndexLookup[luIndex];
            }
        }

        return -1;
    }

    // -- GetInstanceType @ 0x8274F438 ---------------------------------------------
    inline u32 TrafficLightCollection::GetInstanceType(u32 luInstance) const
    {
        CGS_ASSERT_AT(luInstance < muNumTrafficLights,
            "luInstance < muNumTrafficLights", CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 208 /* ARTIST 0x8274F468 */);


        return mpauInstanceTypes[luInstance];
    }

    // -- GetTrafficLightType @ 0x8274F4A0 -----------------------------------------
    inline const TrafficLightType* TrafficLightCollection::GetTrafficLightType(u32 luType) const
    {
        CGS_ASSERT_AT(luType < muNumTrafficLightTypes,
            "luType < muNumTrafficLightTypes", CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_H_FILE, 215 /* ARTIST 0x8274F4D0 */);


        return &mpaTrafficLightTypes[luType];
    }
}
