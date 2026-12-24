// =============================================================================
// BrnTrafficPvs.cpp -- owning .cpp for BrnTraffic::Pvs. Layout in BrnTrafficPvs.h.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnTraffic::Pvs::GetHullIndexForPoint(Vector3)            @ 0x82208090
//   BrnTraffic::Pvs::GetHullIndexForPoint(Vector3, s32&, s32&) @ 0x827106B8
//   BrnTraffic::Pvs::GetHullPvs                               @ 0x82705FB0
//   BrnTraffic::Pvs::FixUp / FixDown            @ 0x827623E8 / @ 0x827624A0
// GetHullIndexForIndices has no standalone symbol: header-inline.
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficPvs.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "types.hpp"   // uintptr_t
#include "rw/core/stdc/util.h"   // rw::core::stdc::Max / Min
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr
#define CGS_ARTIST_FILE_BRNTRAFFICPVS_H "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficPvs.h"
#define CGS_ARTIST_FILE_BRNTRAFFICPVS_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficPvs.cpp"

namespace BrnTraffic
{

// X360 @ 0x82208090. The point arrives in a VMX register; the grid offset is a
// vector subtract and a componentwise multiply by the reciprocal cell size, then
// the X and Z lanes are truncated to int (fctiwz) and clamped into the grid.
// Only the X and Z lanes are consumed.
u32 Pvs::GetHullIndexForPoint(Vector3 lPoint) const
{
    // DWARF BrnTrafficPvs.h:128..132 locals. ARTIST converts both lanes (fctiwz/stfiwx at 0x822080C8..0x822080D8)
    // before either clamp (0x822080E0..0x82208120).
    const Vector3 lGridSpace = lPoint - mGridMin;
    const Vector3 lScaled = rw::math::vpu::Mult(lGridSpace, mRecipCellSize);

    s32 liIndexX = static_cast<s32>(lScaled.GetX());
    s32 liIndexZ = static_cast<s32>(lScaled.GetZ());

    liIndexX = rw::core::stdc::Max(liIndexX, 0);
    liIndexX = rw::core::stdc::Min(liIndexX, static_cast<s32>(muNumCells_X) - 1);
    liIndexZ = rw::core::stdc::Max(liIndexZ, 0);
    liIndexZ = rw::core::stdc::Min(liIndexZ, static_cast<s32>(muNumCells_Z) - 1);

    const u32 luIndex = muNumCells_X * static_cast<u32>(liIndexZ) + static_cast<u32>(liIndexX);

    CGS_ASSERT_AT(luIndex < muNumCells, "luIndex < muNumCells", CGS_ARTIST_FILE_BRNTRAFFICPVS_H, 141);

    return luIndex;
}

// ----------------------------------------------------------------------------
// Pvs::GetHullIndexForPoint(Vector3, s32&, s32&) @ 0x827106B8 (DWARF BrnTrafficPvs.h:64).
// The rectangle-walk form: the same point-to-cell mapping as the one-argument overload,
// plus the two clamped grid coordinates handed back so the caller can enumerate a box of
// cells. Assert baked at BrnTrafficPvs.h:171.
//
// THE WRITE-BACKS ARE LOAD-BEARING. The console stores each clamp back through the
// reference (`stw r11,0(r4)` then re-loads), so the caller receives the CLAMPED pair.
// UpdateRaceCarHulls walks [minX..maxX] x [minZ..maxZ] with those values; without the
// write-back a sim box whose corner fell off the map would walk cells that do not exist.
// ----------------------------------------------------------------------------
u32 Pvs::GetHullIndexForPoint(Vector3 lPoint, s32& lriOutX, s32& lriOutZ) const
{
    // DWARF BrnTrafficPvs.h:158 / :159 / :170 locals.
    const Vector3 lGridSpace = lPoint - mGridMin;
    const Vector3 lScaled = rw::math::vpu::Mult(lGridSpace, mRecipCellSize);

    lriOutX = static_cast<s32>(lScaled.GetX());
    lriOutZ = static_cast<s32>(lScaled.GetZ());

    lriOutX = rw::core::stdc::Max(lriOutX, 0);
    lriOutX = rw::core::stdc::Min(lriOutX, static_cast<s32>(muNumCells_X) - 1);
    lriOutZ = rw::core::stdc::Max(lriOutZ, 0);
    lriOutZ = rw::core::stdc::Min(lriOutZ, static_cast<s32>(muNumCells_Z) - 1);

    const u32 luIndex = muNumCells_X * static_cast<u32>(lriOutZ) + static_cast<u32>(lriOutX);

    CGS_ASSERT_AT(luIndex < muNumCells, "luIndex < muNumCells", CGS_ARTIST_FILE_BRNTRAFFICPVS_H, 171);

    return luIndex;
}


// -----------------------------------------------------------------------------
// Pvs::FixUp @0x827623E8 / Pvs::FixDown @0x827624A0 -- load-time pointer relocation.
// The grid holds exactly one serialised pointer (mpaHullPvs). The console guards that
// `this` is 16-byte aligned (the three leading Vector3 lanes use aligned VMX loads),
// rebases the slot, then walks every cell asserting its Set was Constructed. FixDown
// runs the walk BEFORE un-rebasing, since the walk dereferences the pointer.
// Asserts baked at BrnTrafficPvs.cpp:45 and CgsSet.h:430 (FixUp) / :453 (FixDown).
// -----------------------------------------------------------------------------
void Pvs::FixUp(const void* lpBaseData)
{
    u32 luHull;   // DWARF BrnTrafficPvs.cpp:42

    CGS_ASSERT_AT(( reinterpret_cast<uintptr_t>( this ) & 0xf ) == 0,
        "( reinterpret_cast<uint32_t>( this ) & 0xf ) == 0", CGS_ARTIST_FILE_BRNTRAFFICPVS_CPP, 45);

    mpaHullPvs = rw::RwPtrAddBasePtr(mpaHullPvs, lpBaseData);

    for (luHull = 0; luHull < muNumCells; ++luHull)
    {
        mpaHullPvs[luHull].FixUp();
    }
}

void Pvs::FixDown(const void* lpBaseData)
{
    u32 luHull;   // DWARF BrnTrafficPvs.cpp:74

    for (luHull = 0; luHull < muNumCells; ++luHull)
    {
        mpaHullPvs[luHull].FixDown();
    }

    mpaHullPvs = rw::RwPtrSubtractBasePtr(mpaHullPvs, lpBaseData);
}

}

#undef CGS_ARTIST_FILE_BRNTRAFFICPVS_CPP
#undef CGS_ARTIST_FILE_BRNTRAFFICPVS_H
