#pragma once

#include <cstddef>

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor (returned by value), rw::Resource
#include "vendor/renderware/collision/KdTreeBBoxQuery.hpp"
#include "vendor/renderware/collision/Procedural.hpp"

namespace rw { namespace core { namespace arena { struct ArenaIterator; struct SizeAndAlignment; } } }

namespace rw
{
namespace collision
{

// DWARF trianglekdtreeprocedural.h:50 `struct rw::collision::TriangleKDTreeProcedural : public Procedural`. A mesh of
// triangles with a KD tree over them, laid out as one block: this header, the vertices (16-byte rows), the triangles, the
// per-triangle flag words and the tree. Its members are public (a struct, nothing in the dump marks them otherwise).
struct TriangleKDTreeProcedural : public Procedural
{
    // trianglekdtreeprocedural.h:70
    struct Triangle
    {
        u32 indices[3];   // :71
        u32 id;           // :72
    };

    // :315 `extern rw::collision::Aggregate::VTable sm_vTable`; its fields are ARTIST's 0x82F91954 table
    // (type 524291, GetSizeThis 0x82BB1120, alignment 16, procedural 1, UpdateThis 0x82BB0650,
    // LineIntersectionQueryThis 0x82BB0700, BBoxOverlapQueryThis 0x82BB0C98).
    static Aggregate::VTable sm_vTable;

    u32                 m_numVerts;   // :317
    Triangle*           m_tris;       // :321
    math::vpu::Vector3* m_verts;      // :326
    KDTree*             m_map;        // :331  (DWARF KDTree)
    u32*                m_flags;      // :336

    // :56. No out-of-line copy in ARTIST (Initialize is not in the image either).
    TriangleKDTreeProcedural(u32 luNumVerts, u32 luNumTris, VTable* lpVTable, u32 luSizeOfThis);

    // :76 (vtable m_GetSize, ARTIST 0x82BB1120)
    u32 GetSizeThis() const;

    // :84. STATIC: the hidden result is r3 and the first argument r4 (ARTIST 0x82BB1098); the caller passes the
    // header size as the last argument (0x50), the body sizes the block from sizeof(TriangleKDTreeProcedural).
    static ResourceDescriptor GetResourceDescriptor(u32 luNumVerts, u32 luNumTris, u32 luNumBranchNodes,
                                                    const AABBox& lrBBox, const VTable* lpVTable, u32 luSizeOfThis);

    // :93 / :96
    static TriangleKDTreeProcedural* Initialize(const Resource& lrResource, u32 luNumVerts, u32 luNumTris,
                                                u32 luNumBranchNodes, AABBox& lrBBox, VTable* lpVTable,
                                                u32 luSizeOfThis);
    static void Release(TriangleKDTreeProcedural* lpKdTree);

    // :109 / :119 / :134 / :144 (header-inline accessors: ARTIST reads the members in place)
    math::vpu::Vector3*       GetVertices()       { return m_verts; }
    const math::vpu::Vector3* GetVertices() const { return m_verts; }
    Triangle*                 GetTriangles()       { return m_tris; }
    const Triangle*           GetTriangles() const { return m_tris; }

    // :162 / :188
    // Four flag bits a triangle, eight triangles a word (ARTIST 0x82BB0B4C..0x82BB0B68, 0x82BB1030..0x82BB1050).
    u32  GetTriangleFlags(u32 luIndex) const { return (m_flags[luIndex >> 3] >> ((luIndex & 7) * 4)) & 0xF; }
    void SetTriangleFlags(u32 luIndex, u32 luMask, u32 luValue);

    // :211 / :226
    const KDTree* GetKDTree() const { return m_map; }
    KDTree*       GetKDTree()       { return m_map; }

    // :234 .. :256
    u32  IsValid();
    void UpdateThis();                                                          // ARTIST 0x82BB0650
    u32  LineIntersectionQueryThis(VolumeLineQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform);  // 0x82BB0700
    u32  BBoxOverlapQueryThis(VolumeBBoxQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform);       // 0x82BB0C98
    core::arena::SizeAndAlignment* Unfix(void* lpData, core::arena::SizeAndAlignment* lpSizeAndAlignment);
    void Refix(void* lpOld, void* lpNew, core::arena::ArenaIterator* lpIterator);
    // :256, static like Aggregate::Fixup and KDTree::Fixup: the block is r3 and the iterator r4 (ARTIST 0x82BB1168).
    static u32 Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator);

    // :265 .. :310
    void RegisterArenaReadCallbacks();
    void RegisterArenaWriteCallbacks();
    f32  GetTriangleNormal(u32 luIndex, math::vpu::Vector3& lrNormal) const;
    void AutoSetFlags(f32 lfAngle);
    u32  TriangleIsOutside(u32 luTriangle, u32 luVertex, const math::vpu::Vector3& lrPoint) const;
    void MateTriangles(u32 luA, u32 luB, f32 lfX, f32 lfY, const math::vpu::Vector3& lrPoint);
};

CGS_STATIC_ASSERT((offsetof(TriangleKDTreeProcedural, m_numVerts) == 0x30), "ARTIST procedural vertex count");
CGS_STATIC_ASSERT((offsetof(TriangleKDTreeProcedural, m_tris) == 0x34), "ARTIST procedural triangles");
CGS_STATIC_ASSERT((offsetof(TriangleKDTreeProcedural, m_verts) == 0x38), "ARTIST procedural vertices");
CGS_STATIC_ASSERT((offsetof(TriangleKDTreeProcedural, m_map) == 0x3C), "ARTIST procedural map");
CGS_STATIC_ASSERT((offsetof(TriangleKDTreeProcedural, m_flags) == 0x40), "ARTIST procedural flags");
CGS_STATIC_ASSERT((sizeof(TriangleKDTreeProcedural) == 0x50), "ARTIST procedural layout");
CGS_STATIC_ASSERT((sizeof(TriangleKDTreeProcedural::Triangle) == 0x10), "triangle record");

// DWARF kdtree.h:192, header-inline (ARTIST has no KDTree function of its own): the block is the tree header plus one
// 32-byte branch node each, 16-aligned; TriangleKDTreeProcedural::GetResourceDescriptor adds it to its own size
// (PS3 0xDCD37C `32 * a4 + 48`, ARTIST 0x82BB10AC / 0x82BB10B4).
inline ResourceDescriptor KDTree::GetResourceDescriptor(u32 luNumBranchNodes, u32 /*luNumEntries*/, const AABBox& /*lrBBox*/)
{
    const u32 luSize = sizeof(KDTree) + luNumBranchNodes * sizeof(BranchNode);
    return ResourceDescriptor(luSize, 16);
}

} // namespace collision
} // namespace rw
