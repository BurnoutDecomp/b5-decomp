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

    // TrafficData::GetHull is header-inline now (BrnTrafficDataResourceType.h): ARTIST has no function of that name.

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
    // DWARF BrnTrafficData.cpp:326, X360 0x82760208. Search the hull under lPosition and the hulls under the four points
    // lfMaxDistance away from it along Z and X, each hull once, for the nearest lane segment that runs along lDirection.
    // Each hull searched shrinks the distance to the best one so far.
    bool TrafficData::FindNearestLaneForPoint(Vector3 lPosition, VecFloat lfMaxDistance, Vector3 lDirection,
                                              VecFloat lfMinCosAngleToDir, u32* lpuOutHull, u32* lpuOutSection,
                                              f32* lpfOutParam, u32* lpuOutSegment) const
    {
        CgsContainers::Array<u16, 400> lHullsToLookIn;
        Vector3 laDirections[4];
        u32 luDirection;
        u32 luHullToLookForIndex;
        u32 luHull;
        u32 luSection;
        f32 lfParam;
        u32 luSegment;
        VecFloat lfDistance;
        bool lbFoundLane;

        CGS_ASSERT_AT(lpuOutHull != 0, "lpuOutHull", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 339);
        CGS_ASSERT_AT(lpuOutSection != 0, "lpuOutSection", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 340);
        CGS_ASSERT_AT(lpfOutParam != 0, "lpfOutParam", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 341);
        CGS_ASSERT_AT(lpuOutSegment != 0, "lpuOutSegment", CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 342);
        CGS_ASSERT_AT(lfMaxDistance < mpPvs->GetCellSize(), "lfMaxDistance < mpPvs->GetCellSize()",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 343);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "RwMath::IsValid( lPosition )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 344);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lfMaxDistance), "RwMath::IsValid( lfMaxDistance )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 345);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lDirection), "RwMath::IsValid( lDirection )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 346);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lfMinCosAngleToDir), "RwMath::IsValid( lfMinCosAngleToDir )",
                      CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP, 347);

        lHullsToLookIn.Construct();

        laDirections[0] = rw::math::vpu::GetVector3_ZAxis();
        laDirections[1] = rw::math::vpu::GetVector3_XAxis();
        laDirections[2] = -rw::math::vpu::GetVector3_ZAxis();
        laDirections[3] = -rw::math::vpu::GetVector3_XAxis();

        lHullsToLookIn.Append(mpPvs->GetHullIndexForPoint(lPosition));
        for (luDirection = 0; luDirection < 4; luDirection++)
        {
            luHull = mpPvs->GetHullIndexForPoint(lPosition + laDirections[luDirection] * lfMaxDistance);
            if (!lHullsToLookIn.Contains(luHull))
            {
                lHullsToLookIn.Append(luHull);
            }
        }

        lbFoundLane = false;
        lfDistance = lfMaxDistance;
        for (luHullToLookForIndex = 0; luHullToLookForIndex < lHullsToLookIn.GetLength(); luHullToLookForIndex++)
        {
            luHull = lHullsToLookIn[luHullToLookForIndex];
            if (FindNearestLaneForPointInHull(luHull, lPosition, lfDistance, lDirection, lfMinCosAngleToDir,
                                              &luSection, &lfParam, &luSegment, lfDistance))
            {
                *lpuOutHull = luHull;
                *lpuOutSection = luSection;
                *lpfOutParam = lfParam;
                *lpuOutSegment = luSegment;
                lbFoundLane = true;
            }
        }

        return lbFoundLane;
    }

    // DWARF BrnTrafficData.cpp:407, X360 0x82752298. Within one hull: the lane segment whose start is nearest to
    // lPosition (under lfMaxDistance) and whose direction is within lfMinCosAngleToDir of lDirection.
    bool TrafficData::FindNearestLaneForPointInHull(u32 luHull, Vector3 lPosition, VecFloat lfMaxDistance,
                                                    Vector3 lDirection, VecFloat lfMinCosAngleToDir,
                                                    u32* lpuOutSection, f32* lpfOutParam, u32* lpuOutSegment,
                                                    VecFloat& lfOutDistance) const
    {
        const Hull* lpHull = mpapHulls[luHull];
        u32 luSection;
        bool lbFoundLane;
        f32 lfMinDistanceSquared;
        u32 luBestSection;
        u32 luBestSegment;

        lfMinDistanceSquared = lfMaxDistance * lfMaxDistance;
        luBestSection = 0xFF;          // ARTIST 0x827522F4
        luBestSegment = 0xFFFFFFFF;    // ARTIST 0x827522F8
        lbFoundLane = false;

        for (luSection = 0; luSection < lpHull->muNumSections; luSection++)
        {
            const Section* lpSection = lpHull->GetSection(luSection);
            const LaneRung* lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset];
            const LaneRung* lpRung1 = lpRung0 + 1;
            u32 luSegment;

            for (luSegment = 0; luSegment < lpSection->GetNumSegments(); luSegment++, lpRung0++, lpRung1++)
            {
                const Vector3 lLanePos = lpRung0->maPoints[0];
                const VecFloat lfDistanceSquared = rw::math::vpu::MagnitudeSquared(lPosition - lLanePos);

                if (lfDistanceSquared >= lfMinDistanceSquared)
                {
                    continue;
                }

                const Vector3 lLaneDir = lpRung1->maPoints[0] - lLanePos;
                // A segment without length has no direction and never matches.
                const VecFloat lfCosAngle = rw::math::vpu::Select(
                    rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lLaneDir), rw::math::vpu::GetVecFloat_Zero()),
                    rw::math::vpu::Dot(rw::math::vpu::Normalize(lLaneDir), lDirection),
                    rw::math::vpu::GetVecFloat_NegativeOne());

                if (lfCosAngle < lfMinCosAngleToDir)
                {
                    continue;
                }

                luBestSection = luSection;
                luBestSegment = luSegment;
                lbFoundLane = true;
                lfMinDistanceSquared = lfDistanceSquared;
            }
        }

        if (lbFoundLane)
        {
            *lpuOutSection = luBestSection;
            *lpuOutSegment = luBestSegment;
            *lpfOutParam = static_cast<f32>(luBestSegment);
            lfOutDistance = rw::math::vpu::Sqrt(lfMinDistanceSquared);
        }

        return lbFoundLane;
    }
}

#undef CGS_ARTIST_FILE_BRNTRAFFICDATA_CPP
