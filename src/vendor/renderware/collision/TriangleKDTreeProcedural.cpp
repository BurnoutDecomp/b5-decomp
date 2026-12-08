#include "vendor/renderware/collision/TriangleKDTreeProcedural.hpp"

// rw::collision::TriangleKDTreeProcedural -- reconstructed from BURNOUT_X360_ARTIST.XEX and the DecFIGS DWARF
// (trianglekdtreeprocedural.h). The six functions ARTIST holds, of which these are recovered:
//   UpdateThis                @ 0x82BB0650   (vtable m_Update)
//   GetResourceDescriptor     @ 0x82BB1098   (static)
//   GetSizeThis               @ 0x82BB1120   (vtable m_GetSize)
// Not recovered: LineIntersectionQueryThis @ 0x82BB0700 and BBoxOverlapQueryThis @ 0x82BB0C98 (the KD tree walks) and
// Fixup @ 0x82BB1168, which reads a field at +0x90 of an arena-iterator block no dump describes.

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

// DWARF :256, ARTIST 0x82BB1168 (144 B): NOT RECOVERED, a loud trap stub (never a quiet fake). The asm calls the aggregate
// fix-up, then rebases the tree, triangle, vertex and flag pointers by (this - word at +0x90 of the block passed in r4),
// runs the tree's own fix-up (0x82BBBBE0, unnamed) and installs sm_vTable (0x82F91954); no dump describes that block.
u32 TriangleKDTreeProcedural::Fixup(void* /*lpFixupInfo*/)
{
    __debugbreak();
    return 0;
}

} // namespace collision
} // namespace rw
