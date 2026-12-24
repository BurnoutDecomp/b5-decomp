#include "vendor/renderware/collision/TriangleKDTreeProcedural.hpp"
#include "rw/core/arena/arena.h"
#include "rw/core/base/rwptr/ptrnative.h"

// rw::collision::TriangleKDTreeProcedural -- reconstructed from BURNOUT_X360_ARTIST.XEX and the DecFIGS DWARF
// (trianglekdtreeprocedural.h). The six functions ARTIST holds, of which these are recovered:
//   UpdateThis                @ 0x82BB0650   (vtable m_Update)
//   GetResourceDescriptor     @ 0x82BB1098   (static)
//   GetSizeThis               @ 0x82BB1120   (vtable m_GetSize)
//   Fixup                     @ 0x82BB1168
// Not recovered: LineIntersectionQueryThis @ 0x82BB0700 and BBoxOverlapQueryThis @ 0x82BB0C98 (the KD tree walks).

namespace rw
{
namespace collision
{

// DWARF :238.
void TriangleKDTreeProcedural::UpdateThis()
{
    m_AABB = m_map->mBBox;
}

// DWARF :76. ARTIST 0x82BB1120 calls GetResourceDescriptor with the object's own members (the vertex count at +0x30,
// the volume count at +0x28, the tree's branch count, the box at +0, the vtable word at +0x20 and the header size 0x50)
// and returns lane 0's size.
u32 TriangleKDTreeProcedural::GetSizeThis() const
{
    return GetResourceDescriptor(m_numVerts, m_numVolumes, m_map->muNumBranchNodes, m_AABB, m_vTable,
                                 sizeof(TriangleKDTreeProcedural)).GetSize();
}

// DWARF :84. The block is the header, the 16-byte vertex rows, the 16-byte triangle records and one word per eight
// triangles for the flags, rounded up to 16, followed by the tree (KDTree::GetResourceDescriptor, DWARF kdtree.h:192).
// ARTIST 0x82BB1098..0x82BB111C: the tree's descriptor is built and only its size is read (the seed stores of the five
// entries survive at -0x30(r1), 0x82BB10CC..0x82BB10DC), then the result is the {size, 16} temporary.
ResourceDescriptor TriangleKDTreeProcedural::GetResourceDescriptor(u32 luNumVerts, u32 luNumTris, u32 luNumBranchNodes,
                                                                   const AABBox& lrBBox, const VTable* /*lpVTable*/,
                                                                   u32 /*luSizeOfThis*/)
{
    u32 luSize = sizeof(TriangleKDTreeProcedural) + luNumVerts * sizeof(math::vpu::Vector3)
               + luNumTris * sizeof(Triangle) + ((luNumTris + 7) >> 3) * sizeof(u32);
    const ResourceDescriptor lKdTreeDescriptor = KDTree::GetResourceDescriptor(luNumBranchNodes, luNumTris, lrBBox);
    luSize = BaseResourceDescriptor::SizeAlign(luSize, 16) + lKdTreeDescriptor.GetSize();
    return ResourceDescriptor(luSize, 16);
}

// DWARF :256, ARTIST 0x82BB1168: the aggregate's fix-up, the four block pointers rebased from the saved address (the
// iterator's offset, +0x90) to this one, the tree's own fix-up (0x82BBBBE0), and the vtable word sm_vTable (0x82F91954).
u32 TriangleKDTreeProcedural::Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator)
{
    TriangleKDTreeProcedural* lpKdTree = static_cast<TriangleKDTreeProcedural*>(lpPtr);

    if (!Aggregate::Fixup(lpPtr, lpIterator))
    {
        return 0;
    }

    const s32 liDelta = static_cast<u8*>(lpPtr) - reinterpret_cast<u8*>(lpIterator->offset);
    lpKdTree->m_tris = reinterpret_cast<Triangle*>(reinterpret_cast<u8*>(lpKdTree->m_tris) + liDelta);
    lpKdTree->m_verts = reinterpret_cast<math::vpu::Vector3*>(reinterpret_cast<u8*>(lpKdTree->m_verts) + liDelta);
    lpKdTree->m_map = reinterpret_cast<KDTree*>(reinterpret_cast<u8*>(lpKdTree->m_map) + liDelta);
    lpKdTree->m_flags = reinterpret_cast<u32*>(reinterpret_cast<u8*>(lpKdTree->m_flags) + liDelta);
    KDTree::Fixup(lpKdTree->m_map, lpIterator);
    lpKdTree->m_vTable = &sm_vTable;
    return 1;
}

// ARTIST 0x82BB0700 and 0x82BB0C98: the KD tree walks, not recovered. The table below needs them.
u32 TriangleKDTreeProcedural::LineIntersectionQueryThis(VolumeLineQuery* /*lpQuery*/, const math::vpu::Matrix44Affine* /*lpTransform*/)
{
    __debugbreak();
    return 0;
}

u32 TriangleKDTreeProcedural::BBoxOverlapQueryThis(VolumeBBoxQuery* /*lpQuery*/, const math::vpu::Matrix44Affine* /*lpTransform*/)
{
    __debugbreak();
    return 0;
}

// DWARF :315, ARTIST 0x82F91954.
Aggregate::VTable TriangleKDTreeProcedural::sm_vTable =
{
    RWCOBJECTTYPE_TRIANGLEKDTREEPROCEDURAL,
    reinterpret_cast<Aggregate::GetSizeFn>(&TriangleKDTreeProcedural::GetSizeThis),
    16,
    1,
    static_cast<Aggregate::UpdateFn>(&TriangleKDTreeProcedural::UpdateThis),
    static_cast<Aggregate::LineIntersectionQueryFn>(&TriangleKDTreeProcedural::LineIntersectionQueryThis),
    static_cast<Aggregate::BBoxOverlapQueryFn>(&TriangleKDTreeProcedural::BBoxOverlapQueryThis)
};

} // namespace collision
} // namespace rw
