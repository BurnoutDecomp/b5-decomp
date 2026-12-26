#include "vendor/renderware/collision/KdTreeBBoxQuery.hpp"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37)
#include "rw/core/arena/arena.h"
#include "rw/core/base/rwptr/ptrnative.h"

// rw::collision::KDTree::Fixup -- ARTIST 0x82BBBBE0 (64 B), DWARF kdtree.h:263, static.
// The PS3 body (_ZN2rw9collision6KDTree5FixupEPvPNS_4core5arena13ArenaIteratorE) rebases the branch-node table from the dump
// address to the tree's own address and fixes up the bounding box:
//     m_branchNodes = m_branchNodes + this - iterator->offset;  AABBoxMemoryDumpPolicy::Fixup(&m_bbox, iterator);  return 1;

namespace rw
{
namespace collision
{

u32 KDTree::Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator)
{
    KDTree* lpKdTree = static_cast<KDTree*>(lpPtr);
    lpKdTree->mpBranchNodes = RwPtrSubtractBasePtr(RwPtrAddBasePtr(lpKdTree->mpBranchNodes, lpKdTree), lpIterator->offset);
    AABBoxMemoryDumpPolicy::Fixup(&lpKdTree->mBBox, lpIterator);
    return 1;
}

} // namespace collision
} // namespace rw
