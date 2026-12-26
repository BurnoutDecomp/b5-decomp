#include "vendor/renderware/collision/Aggregate.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37)

// ===========================================================================
// rw::collision::Aggregate -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   Aggregate::Fixup  @ 0x82BBBBD8
//
// ARTIST's entry at 0x82BBBBD8 is the single tail branch `b 0x82BAC980`, the folded
// leaf `li r3,1 ; blr` that is AABBoxMemoryDumpPolicy::Fixup. The PS3 body is
// `return AABBoxMemoryDumpPolicy::Fixup(this, a2, a3)` (_ZN2rw9collision9Aggregate5FixupEPvPNS_4core5arena13ArenaIteratorE):
// an aggregate's only fixed-up member is its cached box. ClusteredMesh::Fixup and
// TriangleKDTreeProcedural::Fixup test the result before performing their own fix-ups.
// ===========================================================================

namespace rw
{
namespace collision
{

u32 Aggregate::Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator)
{
    return AABBoxMemoryDumpPolicy::Fixup(lpPtr, lpIterator);
}

} // namespace collision
} // namespace rw
