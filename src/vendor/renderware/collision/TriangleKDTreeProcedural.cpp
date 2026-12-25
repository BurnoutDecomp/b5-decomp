#include "vendor/renderware/collision/TriangleKDTreeProcedural.hpp"
#include "vendor/renderware/collision/KdTreeLineQuery.hpp"
#include "vendor/renderware/collision/TriangleVolume.hpp"
#include "vendor/renderware/collision/VolumeBBoxQuery.hpp"
#include "vendor/renderware/collision/VolumeQuery.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/core/arena/arena.h"
#include <new>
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

// ARTIST 0x82BB0700. Returns 1 when the walk of the tree is finished, 0 when a result buffer is full (the walk resumes on the next call).
u32 TriangleKDTreeProcedural::LineIntersectionQueryThis(VolumeLineQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform)
{
    using namespace math::vpu;

    Matrix44Affine lInverse = *lpTransform;
    lInverse = InverseOfMatrixWithOrthonormal3x3(lInverse);
    const Vector3 lvStart = TransformPoint(lpQuery->m_pt1, lInverse);
    const Vector3 lvEnd = TransformPoint(lpQuery->m_pt2, lInverse);

    KdTreeLineQuery* lpKdQuery = static_cast<KdTreeLineQuery*>(lpQuery->m_curSpatialMapQuery);
    if (lpKdQuery == 0)
    {
        lpKdQuery = new (lpQuery->m_spatialMapQueryMem) KdTreeLineQuery(m_map, lvStart, lvEnd, lpQuery->m_fatness);
        lpQuery->m_curSpatialMapQuery = lpKdQuery;
    }

    if (lpQuery->m_resultsSet != VolumeLineQuery::ALLLINEINTERSECTIONS)
    {
        lpKdQuery->ClipEnd(lpQuery->m_endClipVal);
    }

    u32 luHasRoom;
    for (;;)
    {
        luHasRoom = lpQuery->m_resCount < lpQuery->m_resMax && lpQuery->m_instVolCount < lpQuery->m_instVolMax;
        if (!luHasRoom)
        {
            break;
        }
        u32 luIndex;
        if (!lpKdQuery->GetNext(luIndex))
        {
            break;
        }

        const Triangle& lrTriangle = m_tris[luIndex];
        const Vector3 lvV0 = m_verts[lrTriangle.indices[0]];
        const Vector3 lvV1 = m_verts[lrTriangle.indices[1]];
        const Vector3 lvV2 = m_verts[lrTriangle.indices[2]];
        VolumeLineSegIntersectResult* lpResult = &lpQuery->m_resBuffer[lpQuery->m_resCount];
        if (TriangleLineSegIntersect(lpResult, lvStart, lvEnd, lvV0, lvV1, lvV2, lpQuery->m_fatness))
        {
            ++lpQuery->m_resCount;
            TriangleVolume* lpVolume = TriangleVolume::Initialize(
                Resource(&lpQuery->m_instVolPool[lpQuery->m_instVolCount++]), lvV0, lvV1, lvV2);
            lpVolume->muGroupID = lrTriangle.id;
            lpVolume->muSurfaceID = lrTriangle.id;
            lpVolume->muFlags = 3u | (GetTriangleFlags(luIndex) << 4);

            if (lpQuery->m_resultsSet != VolumeLineQuery::ALLLINEINTERSECTIONS && lpResult->lineParam < lpQuery->m_endClipVal)
            {
                lpQuery->m_endClipVal = lpResult->lineParam;
                lpKdQuery->ClipEnd(lpQuery->m_endClipVal);
            }

            lpResult->v = lpQuery->m_inputVols[lpQuery->m_currInput - 1];
            lpResult->vRef.volume = lpVolume;
            lpResult->vRef.tmContents = *lpTransform;
            lpResult->vRef.tm = &lpResult->vRef.tmContents;
            lpResult->position = TransformPoint(lpResult->position, *lpTransform);
            lpVolume->GetNormal(lpResult->normal, 0);
            lpResult->normal = TransformVector(lpResult->normal, *lpTransform);
            lpResult->vRef.tag = ((luIndex + 1) << lpQuery->m_numTagBits) | lpQuery->m_tag;
            lpResult->vRef.numTagBits = static_cast<u8>(m_numTagBits + lpQuery->m_numTagBits);
        }
    }
    return luHasRoom;
}

// ARTIST 0x82BB0C98. The same contract as the line query.
u32 TriangleKDTreeProcedural::BBoxOverlapQueryThis(VolumeBBoxQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform)
{
    using namespace math::vpu;

    KdTreeBBoxQuery* lpKdQuery = static_cast<KdTreeBBoxQuery*>(lpQuery->m_curSpatialMapQuery);
    if (lpKdQuery == 0)
    {
        const AABBox* lpBox;
        AABBox lLocalBox;
        if (lpTransform)
        {
            Matrix44Affine lInverse = *lpTransform;
            lInverse = InverseOfMatrixWithOrthonormal3x3(lInverse);
            lLocalBox = lpQuery->m_aabb.Transform(&lInverse);
            lpBox = &lLocalBox;
        }
        else
        {
            lpBox = &lpQuery->m_aabb;
        }
        lpKdQuery = new (lpQuery->m_spatialMapQueryMem) KdTreeBBoxQuery(m_map, *lpBox);
        lpQuery->m_curSpatialMapQuery = lpKdQuery;
    }

    u32 luHasRoom;
    for (;;)
    {
        luHasRoom = lpQuery->m_instVolCount < lpQuery->m_instVolMax && lpQuery->m_primNext < lpQuery->m_primBufferSize;
        if (!luHasRoom)
        {
            break;
        }
        u32 luIndex;
        if (!lpKdQuery->GetNext(luIndex))
        {
            break;
        }

        const Triangle& lrTriangle = m_tris[luIndex];
        Vector3 lavLocal[3];
        lavLocal[0] = m_verts[lrTriangle.indices[0]];
        lavLocal[1] = m_verts[lrTriangle.indices[1]];
        lavLocal[2] = m_verts[lrTriangle.indices[2]];
        Vector3 lavWorld[3];
        const Vector3* lpVerts;
        if (lpTransform)
        {
            for (s32 li = 0; li < 3; ++li)
            {
                lavWorld[li] = TransformPoint(lavLocal[li], *lpTransform);
            }
            lpVerts = lavWorld;
        }
        else
        {
            lpVerts = lavLocal;
        }
        const AABBox lBox(Min(lpVerts[0], Min(lpVerts[1], lpVerts[2])), Max(lpVerts[0], Max(lpVerts[1], lpVerts[2])));

        TriangleVolume* lpVolume = TriangleVolume::Initialize(
            Resource(&lpQuery->m_instVolPool[lpQuery->m_instVolCount++]), lavLocal[0], lavLocal[1], lavLocal[2]);
        lpVolume->muGroupID = lrTriangle.id;
        lpVolume->muSurfaceID = lrTriangle.id;
        lpVolume->muFlags = 3u | (GetTriangleFlags(luIndex) << 4);

        const u8 luNumTagBits = static_cast<u8>(m_numTagBits + lpQuery->m_numTagBits);
        const u32 luTag = lpQuery->m_tag | ((luIndex + 1) << lpQuery->m_numTagBits);
        lpQuery->AddPrimitiveRef(lpVolume, lpTransform, lBox, luTag, luNumTagBits);
    }
    return luHasRoom;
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
