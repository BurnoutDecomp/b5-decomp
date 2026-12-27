// This unit's spelling of AISectionsData.h's path (0x820A7670), loaded by the inlined GetAISection assert (h:1201)
// in BuildAISectionPointMap (0x8267A7B0) and FindNearestAISection(Vector3) (0x8267A5D8).
#define CGS_ARTIST_AISECTIONSDATA_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\ai\\AISectionsData.h"
// Order from ARTIST's shared class unity (0x82CD1BE0..0x82CD1C9C).
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Physics/PropManager/SharedIO/BrnPropEvents.h"
#include "rw/core/base/rwptr/ptrnative.h"
#include "rw/rwcore_structs.h"
#include "GameSource/World/AI/BrnAIPortal.h"
#include "SharedClasses/AI/AISectionsResourceType.h"          // BrnAI::AISection / AISectionsData (layout home)
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"    // CgsMemory::LinearMalloc (the scratch allocator)
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT

#include "types.hpp"   // uintptr_t (load-time pointer relocation arithmetic)

#include <cstring>   // memset
#include <cmath>     // ceilf, floorf
#define CGS_ARTIST_FILE_AISECTIONSDATA_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/AI/AISectionsData.cpp"

// BrnAI::AISectionsData spatial-lookup bodies.
//
//   BrnAI::AISectionsData::BuildAISectionPointMap @ 0x8267A688
//   BrnAI::AISectionsData::FindNearestAISection   @ 0x82676CC0   (the (Vector3, AISectionPointMap*) overload)
//
// These two build and query a uniform-grid spatial acceleration structure over the AI
// sections. The grid is KI_GRID_WIDTH x KI_GRID_HEIGHT (100 x 100) cells covering the
// section AABB in the horizontal (world X, world Z) plane; each section is bucketed by
// the cell that contains its middle (BrnAI::AISection::GetMiddle). FindNearestAISection
// expands a square ring of cells around the query position until a section whose middle is
// nearest is found, returning that section's index.
//
// The GetAISection/GetMiddle/GetSizeInBytes members live in AISectionsResourceType.cpp.
// The AISectionPointMap layout is X360-asm
// authoritative (the DWARF AISectionPointMap orders the two Vector2 grid fields before the
// pointers; the X360 build stores mvGridUnitSize @+0x10, mvGridMin @+0x20 and the five
// pointers @+0x30..+0x40, so the struct is modelled to those offsets and pinned below).

namespace BrnAI
{
    // DecFIGS AISectionsData.cpp:43 / :59 places both empty boundary fixups here.
    void BoundaryLine::FixUp()
    {
    }

    void BoundaryLine::FixDown()
    {
    }

    // DecFIGS AISectionsData.cpp:74 / :186 places the Portal walks here. ARTIST
    // expands them into AISection::FixUp / FixDown at 0x8267D904 / 0x8267D9A8.
    void Portal::FixUp(const rw::Resource& lBaseResource)
    {
        void* lpBaseData = lBaseResource.GetMemoryResource();
        if (mpaBoundaryLines != 0)
        {
            mpaBoundaryLines = rw::RwPtrAddBasePtr(mpaBoundaryLines, lpBaseData);
            for (u8 i = 0; i < mu8NumBoundaryLines; ++i)
            {
                mpaBoundaryLines[i].FixUp();
            }
        }
    }

    void Portal::FixDown(void* lpBaseData)
    {
        if (mpaBoundaryLines != 0)
        {
            for (u8 i = 0; i < mu8NumBoundaryLines; ++i)
            {
                mpaBoundaryLines[i].FixDown();
            }
            mpaBoundaryLines = rw::RwPtrSubtractBasePtr(mpaBoundaryLines, lpBaseData);
        }
    }

    // Grid dimensions baked into the X360 asm (li r11, 100 stored at map+0x00/+0x04;
    // the count arrays are Malloc'd at 20000 bytes == 10000 u16 == 100*100; the asserts
    // read "liGridX < KI_GRID_WIDTH", "liGridY < KI_GRID_HEIGHT",
    // "liGridUnit < (KI_GRID_WIDTH*KI_GRID_HEIGHT)").

    // BrnAI::AISectionPointMap -- the uniform-grid bucket index produced by
    // BuildAISectionPointMap. DWARF home SharedClasses/AI/AISectionsData.h:540 gives the
    // member NAMES/TYPES. The X360 stores (BuildAISectionPointMap @0x8267A688) place the
    // header ints at +0x00/+0x04, the two Vector2 grid fields 16-aligned at +0x10/+0x20, and
    // the five bucket pointers at +0x30..+0x40 (map Malloc'd at 0x50 == 80 console bytes).
    // The PC reconstruction keeps the same field ORDER and reaches every member by NAME (the
    // X360 raw-offset indexing v6[12]..v6[16] is reproduced as named member access); byte
    // offsets are NOT static-pinned here because PC pointers are 8 bytes -- matching the
    // committed AISectionsData/AISection layout convention, which likewise documents the
    // console offsets in comments without static_assert.
    struct CGS_ALIGN(16) AISectionPointMap
    {
        s32      miGridWidth;             // +0x00  cell count along world-X (== KI_GRID_WIDTH)
        s32      miGridHeight;            // +0x04  cell count along world-Z (== KI_GRID_HEIGHT)
        Vector2  mvGridUnitSize;          // +0x10  world-space cell SIZE (extent / 100); FindNearest reciprocates it
        Vector2  mvGridMin;               // +0x20  AABB-min corner of the grid (floor'd)
        Vector3* mpPoints;                // +0x30  per-valid-section middle (parallel to mpuSections)
        u16*     mpuSections;             // +0x34  per-valid-section -> original section index
        u16*     mpuGridUnitMap;          // +0x38  scatter array: bucketed valid-section indices
        u16*     mpuGridUnitPointIndices; // +0x3C  prefix-sum first-index per grid cell
        u16*     mpuGridUnitPointCount;   // +0x40  count of points per grid cell
    };

    // ------------------------------------------------------------------------------------
    // BrnAI::AISectionsData::BuildAISectionPointMap @ 0x8267A688
    //
    // Allocates the AISectionPointMap and its bucket arrays out of lpMalloc (16-aligned),
    // then:
    //   1. Walks every section; for the ones usable for spatial lookup (those NOT flagged
    //      IsUnsuitableForResetOnTrackLink -- mx8Flags bit 0x01 or 0x40), records the
    //      section's middle and original index, and accumulates the world-space AABB.
    //   2. Floors the AABB min and (floor+1)'s the max, then derives a per-axis
    //      cell-inverse scale = KI_GRID_WIDTH / (max - min) so a world position maps to a
    //      [0,100) grid cell via floor((pos - min) * cellInv).
    //   3. Histograms each valid point's grid cell (counts), prefix-sums the counts into
    //      first-indices, then scatters the valid-section indices into the grid-unit map.
    //   4. Fills the map header and (in the original) runs a debug pass asserting every
    //      stored point lies within its assigned cell's bounds.
    // ------------------------------------------------------------------------------------
    AISectionPointMap* AISectionsData::BuildAISectionPointMap(CgsMemory::LinearMalloc* lpMalloc) const
    {
        lpMalloc->SetAlignment(16);

        AISectionPointMap* lpMap = static_cast<AISectionPointMap*>(lpMalloc->Malloc(sizeof(AISectionPointMap)));
        Vector3* lpPoints = lpMalloc->MallocArray<Vector3>(muNumSections);
        u16* lpuSections = lpMalloc->MallocArray<u16>(muNumSections);
        u16* lpuGridUnit = lpMalloc->MallocArray<u16>(muNumSections);
        CGS_ASSERT_AT(lpMap && lpPoints && lpuSections && lpuGridUnit,
                   "lpMap && lpPoints && lpuSections && lpuGridUnit", CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 720);
        u16 luNumSections = 0;

        // The bounds start inverted: 100000.0f (0x820080E8) and -100000.0f (0x820936E0) in every lane.
        Vector3 lvGridMin(VecFloat(100000.0f).mV);
        Vector3 lvGridMax(VecFloat(-100000.0f).mV);

        for (u16 luAISectionIndex = 0; luAISectionIndex < muNumSections; ++luAISectionIndex)
        {
            const AISection* lpAISection = GetAISection(luAISectionIndex);
            if (!lpAISection->IsShortcut() && !lpAISection->IsAIShortcut())
            {
                lpPoints[luNumSections] = lpAISection->GetMiddle();
                lpuSections[luNumSections] = luAISectionIndex;
                lvGridMin = rw::math::vpu::Min(lvGridMin, lpPoints[luNumSections]);
                lvGridMax = rw::math::vpu::Max(lvGridMax, lpPoints[luNumSections]);
                ++luNumSections;
            }
        }

        lvGridMin = rw::math::vpl::VecFloor(lvGridMin);
        lvGridMax = rw::math::vpl::VecAdd(rw::math::vpl::VecFloor(lvGridMax), rw::math::vpl::VecGetOne());

        const s32 KI_GRID_WIDTH = 100;
        const s32 KI_GRID_HEIGHT = 100;

        u16* lpuGridUnitPointCounts = lpMalloc->MallocArray<u16>(KI_GRID_WIDTH * KI_GRID_HEIGHT);
        u16* lpuGridUnitPointIndices = lpMalloc->MallocArray<u16>(KI_GRID_WIDTH * KI_GRID_HEIGHT);
        u16* lpuGridPointMap = lpMalloc->MallocArray<u16>(luNumSections);
        CGS_ASSERT_AT(lpuGridUnitPointCounts && lpuGridUnitPointIndices && lpuGridPointMap,
                   "lpuGridUnitPointCounts && lpuGridUnitPointIndices && lpuGridPointMap",
                   CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 753);
        memset(lpuGridUnitPointCounts, 0, sizeof(u16) * KI_GRID_WIDTH * KI_GRID_HEIGHT);

        Vector3 lvGridSize = lvGridMax - lvGridMin;
        Vector3 lvGridUnitCount(static_cast<f32>(KI_GRID_WIDTH), 1.0f, static_cast<f32>(KI_GRID_HEIGHT));
        Vector3 lvGridUnitSize(lvGridSize.GetX() / lvGridUnitCount.GetX(), rw::math::vpu::GetVecFloat_One(),
                               lvGridSize.GetZ() / lvGridUnitCount.GetZ());
        // Both quotients take the count's X (0x8267AA14 / 0x8267AA34 multiply by the same splat; DWARF: operator/<X, Z>).
        Vector3 lvGridUnitInvSize(lvGridUnitCount.GetX() / lvGridSize.GetX(), rw::math::vpu::GetVecFloat_One(),
                                  lvGridUnitCount.GetX() / lvGridSize.GetZ());

        // The grid cell of every point, and the number of points in every cell.
        for (u16 luSectionIndex = 0; luSectionIndex < luNumSections; ++luSectionIndex)
        {
            Vector3 lvGridEntry = (lpPoints[luSectionIndex] - lvGridMin) * lvGridUnitInvSize;
            s32 liGridX = static_cast<s32>(lvGridEntry.GetX().GetFloat());
            s32 liGridY = static_cast<s32>(lvGridEntry.GetZ().GetFloat());
            s32 liGridUnit = liGridX * KI_GRID_WIDTH + liGridY;
            CGS_ASSERT_AT(liGridX < KI_GRID_WIDTH,  "liGridX < KI_GRID_WIDTH",
                          CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 770);
            CGS_ASSERT_AT(liGridY < KI_GRID_HEIGHT, "liGridY < KI_GRID_HEIGHT",
                          CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 771);
            CGS_ASSERT_AT(liGridUnit < (KI_GRID_WIDTH*KI_GRID_HEIGHT),
                       "liGridUnit < (KI_GRID_WIDTH*KI_GRID_HEIGHT)", CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 772);
            lpuGridUnit[luSectionIndex] = static_cast<u16>(liGridUnit);
            ++lpuGridUnitPointCounts[liGridUnit];
        }

        // The first index of every cell; the counts start again at zero and serve as write positions below.
        u16 luGridUnit;
        u16 luNextIndex = 0;
        for (luGridUnit = 0; luGridUnit < KI_GRID_WIDTH * KI_GRID_HEIGHT; ++luGridUnit)
        {
            lpuGridUnitPointIndices[luGridUnit] = luNextIndex;
            luNextIndex += lpuGridUnitPointCounts[luGridUnit];
            lpuGridUnitPointCounts[luGridUnit] = 0;
        }

        memset(lpuGridPointMap, 0xFF, sizeof(u16) * luNumSections);

        for (u16 luSectionIndex = 0; luSectionIndex < luNumSections; ++luSectionIndex)
        {
            u16 luGridUnit = lpuGridUnit[luSectionIndex];
            u16 luFirstIndex = lpuGridUnitPointIndices[luGridUnit];
            u16 luCurrentCount = lpuGridUnitPointCounts[luGridUnit];
            CGS_ASSERT_AT(luGridUnit < (KI_GRID_WIDTH*KI_GRID_HEIGHT),
                       "luGridUnit < (KI_GRID_WIDTH*KI_GRID_HEIGHT)", CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 799);
            CGS_ASSERT_AT((luFirstIndex+luCurrentCount) < luNumSections,
                       "(luFirstIndex+luCurrentCount) < luNumSections", CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 800);
            lpuGridPointMap[luFirstIndex + luCurrentCount] = luSectionIndex;
            ++lpuGridUnitPointCounts[luGridUnit];
        }

        lpMap->miGridHeight = KI_GRID_HEIGHT;
        lpMap->miGridWidth = KI_GRID_WIDTH;
        lpMap->mpPoints = lpPoints;
        lpMap->mpuSections = lpuSections;
        lpMap->mpuGridUnitPointCount = lpuGridUnitPointCounts;
        lpMap->mpuGridUnitPointIndices = lpuGridUnitPointIndices;
        lpMap->mpuGridUnitMap = lpuGridPointMap;
        lpMap->mvGridUnitSize = Vector2(lvGridUnitSize.GetX(), lvGridUnitSize.GetZ());
        lpMap->mvGridMin = Vector2(lvGridMin.GetX(), lvGridMin.GetZ());

        // Every point must lie inside its cell.
        for (u16 luGridX = 0; luGridX < lpMap->miGridWidth; ++luGridX)
        {
            for (u16 luGridZ = 0; luGridZ < lpMap->miGridHeight; ++luGridZ)
            {
                Vector2 lGridIntCoords(luGridX, luGridZ);
                Vector2 lGridMin = lGridIntCoords * lpMap->mvGridUnitSize + lpMap->mvGridMin;
                Vector2 lGridMax = lGridMin + lpMap->mvGridUnitSize;
                u16 luGridIndex = static_cast<u16>(luGridX * lpMap->miGridWidth + luGridZ);
                for (u16 luPoint = 0; luPoint < lpMap->mpuGridUnitPointCount[luGridIndex]; ++luPoint)
                {
                    Vector3 lPos = lpMap->mpPoints[lpMap->mpuGridUnitMap[lpMap->mpuGridUnitPointIndices[luGridIndex] + luPoint]];
                    CGS_ASSERT_AT((lPos.X() >= lGridMin.X()) && (lPos.X() <= lGridMax.X()),
                               "(lPos.X() >= lGridMin.X()) && (lPos.X() <= lGridMax.X())",
                               CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 833);
                    CGS_ASSERT_AT((lPos.Z() >= lGridMin.Y()) && (lPos.Z() <= lGridMax.Y()),
                               "(lPos.Z() >= lGridMin.Y()) && (lPos.Z() <= lGridMax.Y())",
                               CGS_ARTIST_FILE_AISECTIONSDATA_CPP, 834);
                }
            }
        }

        return lpMap;
    }

    // ------------------------------------------------------------------------------------
    // BrnAI::AISectionsData::FindNearestAISection @ 0x82676CC0  (Vector3, AISectionPointMap*)
    //
    // Returns the original section index of the section whose middle is closest to lPosition,
    // searched through the point map. The search grows outward in concentric square rings of
    // grid cells: it maps lPosition to its cell, then for an expanding half-extent it
    // clamps a [minX,maxX] x [minY,maxY] cell window to the grid, visits every cell in the
    // window, and over the points bucketed there keeps the one with the smallest squared
    // distance to lPosition. When a ring yields no hit, the window half-extent is grown by
    // the per-cell size and the search repeats; the first ring that finds a section returns
    // its index (mpuSections[best]).
    // ------------------------------------------------------------------------------------
    u16 AISectionsData::FindNearestAISection(const Vector3 lPosition, AISectionPointMap* lpMap) const
    {
        VecFloat lvfGridMinDimension = rw::math::vpu::Min<VecFloat>(lpMap->mvGridUnitSize.GetX(), lpMap->mvGridUnitSize.GetY());
        VecFloat lvfSphereRad = lvfGridMinDimension * rw::math::vpu::GetVecFloat_Half();

        u16 luGridWidth = static_cast<u16>(lpMap->miGridWidth);
        u16 luGridHeight = static_cast<u16>(lpMap->miGridHeight);
        VecFloat lvfGridMaxX = static_cast<f32>(luGridWidth - 1);
        VecFloat lvfGridMaxZ = static_cast<f32>(luGridHeight - 1);

        while (true)
        {
            VecFloat lvfSphereRadSq = lvfSphereRad * lvfSphereRad;

            // The square around the search circle, measured from the grid's corner, then in grid cells.
            VecFloat lvfMinX = lPosition.GetX() - lvfSphereRad - lpMap->mvGridMin.GetX();
            VecFloat lvfMinZ = lPosition.GetZ() - lvfSphereRad - lpMap->mvGridMin.GetY();
            VecFloat lvfMaxX = lPosition.GetX() + lvfSphereRad - lpMap->mvGridMin.GetX();
            VecFloat lvfMaxZ = lPosition.GetZ() + lvfSphereRad - lpMap->mvGridMin.GetY();

            VecFloat lvfMinGridX = rw::math::vpu::Max(rw::math::vpu::Floor(lvfMinX / lpMap->mvGridUnitSize.GetX()), rw::math::vpu::GetVecFloat_Zero());
            VecFloat lvfMinGridZ = rw::math::vpu::Max(rw::math::vpu::Floor(lvfMinZ / lpMap->mvGridUnitSize.GetY()), rw::math::vpu::GetVecFloat_Zero());
            VecFloat lvfMaxGridX = rw::math::vpu::Min(rw::math::vpu::Ceil(lvfMaxX / lpMap->mvGridUnitSize.GetX()), lvfGridMaxX);
            VecFloat lvfMaxGridZ = rw::math::vpu::Min(rw::math::vpu::Ceil(lvfMaxZ / lpMap->mvGridUnitSize.GetY()), lvfGridMaxZ);

            u16 luGridMinX = static_cast<u16>(lvfMinGridX.GetFloat());
            u16 luGridMinZ = static_cast<u16>(lvfMinGridZ.GetFloat());
            u16 luGridMaxX = static_cast<u16>(lvfMaxGridX.GetFloat());
            u16 luGridMaxZ = static_cast<u16>(lvfMaxGridZ.GetFloat());

            u16 luSectionIndex = 0xFFFF;
            VecFloat lvfSectionDist = lvfSphereRadSq;

            for (u16 luX = luGridMinX; luX <= luGridMaxX; ++luX)
            {
                for (u16 luZ = luGridMinZ; luZ <= luGridMaxZ; ++luZ)
                {
                    u16 luGridIndex = static_cast<u16>(luX * luGridWidth + luZ);
                    u16 luGridPointCount = lpMap->mpuGridUnitPointCount[luGridIndex];
                    u16* lpuGridIndex = &lpMap->mpuGridUnitMap[lpMap->mpuGridUnitPointIndices[luGridIndex]];

                    for (u16 luGridPoint = 0; luGridPoint < luGridPointCount; ++luGridPoint)
                    {
                        u16 luIndex = lpuGridIndex[luGridPoint];
                        VecFloat lvfDist = rw::math::vpu::MagnitudeSquared(lpMap->mpPoints[luIndex] - lPosition);
                        if (lvfDist < lvfSectionDist)
                        {
                            luSectionIndex = luIndex;
                            lvfSectionDist = lvfDist;
                        }
                    }
                }
            }

            if (luSectionIndex != 0xFFFF)
            {
                return lpMap->mpuSections[luSectionIndex];
            }

            // Nothing inside the circle: widen it by one cell.
            lvfSphereRad += lvfGridMinDimension;
        }
    }

    // ------------------------------------------------------------------------------------
    // BrnAI::AISectionsData::FindNearestAISection @ 0x8267A588  (Vector3), DWARF AISectionsData.cpp:582 (h:447)
    //
    // The linear search without a point map: every section that is neither a shortcut nor an AI shortcut, the
    // one whose middle is nearest lPosition (squared distance). DWARF locals :584..:594; 0x7FFF and FLT_MAX
    // (0x820A366C) seed the result, as ARTIST loads them at 0x8267A5AC / 0x8267A5B8. Its one caller is
    // GameStateModule::SendRouteRequestAction (0x82381F7C / 0x82381F98).
    // ------------------------------------------------------------------------------------
    u16 AISectionsData::FindNearestAISection(const Vector3 lPosition) const
    {
        u16 luAISectionIndex;
        u16 luNearestAISectionIndex = 0x7FFF;
        // 0x820A366C: FLT_MAX.
        f32 lfMinDistance = 3.4028234663852886e+38f;

        for (luAISectionIndex = 0; luAISectionIndex < muNumSections; ++luAISectionIndex)
        {
            const AISection* lpAISection = GetAISection(luAISectionIndex);
            if (!lpAISection->IsShortcut() && !lpAISection->IsAIShortcut())
            {
                f32 lfNewDistance = rw::math::vpu::MagnitudeSquared(lpAISection->GetMiddle() - lPosition);
                if (lfNewDistance < lfMinDistance)
                {
                    luNearestAISectionIndex = luAISectionIndex;
                    lfMinDistance = lfNewDistance;
                }
            }
        }

        return luNearestAISectionIndex;
    }

    // ------------------------------------------------------------------------------
    // AISectionsData::FixUp @0x8267DA28 / FixDown @0x8267DAA0 -- load-time pointer
    // relocation of the AI lane graph.
    //
    // Reached from AISectionsResourceType::FixUp @0x8267DB28
    // (`mr r3,r4; mr r4,r5; b ...`), which forwards the rw::Resource; the body's first
    // instruction is `lwz r29, 0(r4)`, i.e. it reads the resource's segment-0 base out of
    // it. The forwarder here resolves that to the block pointer and passes it directly, so
    // nothing narrows the 64-bit host base (the console's 32-bit `int` delta was bug class
    // (a) waiting to happen once the slots were widened).
    //
    // Order (the asm's): the section table first, then every AISection, then the reset
    // pairs. FixDown mirrors it, walking the sections BEFORE un-rebasing the table that
    // holds them. Both slots are NULL-GUARDED on this path -- unlike the Traffic graph.
    //
    // NOTE the console does NOT check muVersion here (KU_AI_SECTIONS_DATA_VERSION == 12),
    // unlike TrafficData::FixUp's version assert. Left unchecked, faithfully.
    // ------------------------------------------------------------------------------
    void AISectionsData::FixUp(const rw::Resource& lBaseResource)
    {
        void* lpBaseData = lBaseResource.GetMemoryResource();

        if (mpaSections != 0)
        {
            mpaSections = rw::RwPtrAddBasePtr(mpaSections, lpBaseData);

            for (u32 i = 0; i < muNumSections; ++i)
            {
                mpaSections[i].FixUp(lBaseResource);
            }
        }

        if (mpaSectionResetPairs != 0)
        {
            mpaSectionResetPairs = rw::RwPtrAddBasePtr(mpaSectionResetPairs, lpBaseData);
        }
    }

    // DecFIGS AISectionsData.cpp:521 takes MemoryResource (void*), as does
    // AISection::FixDown at :340. ARTIST 0x8267DADC forwards that base in r4.
    void AISectionsData::FixDown(void* lpBaseData)
    {
        if (mpaSections != 0)
        {
            for (u32 i = 0; i < muNumSections; ++i)
            {
                mpaSections[i].FixDown(lpBaseData);
            }

            mpaSections = rw::RwPtrSubtractBasePtr(mpaSections, lpBaseData);
        }

        if (mpaSectionResetPairs != 0)
        {
            mpaSectionResetPairs = rw::RwPtrSubtractBasePtr(mpaSectionResetPairs, lpBaseData);
        }
    }
}

#undef CGS_ARTIST_FILE_AISECTIONSDATA_CPP
