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
