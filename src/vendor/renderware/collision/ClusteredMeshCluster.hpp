#pragma once

#include "types.hpp"
#include <cstddef>
#include "rw/math/vpu/vector3_operation.h"

// ===========================================================================
// rw::collision::ClusteredMeshCluster -- one cluster of a RenderWare clustered
// collision mesh. A cluster packs a vertex array followed by a stream of
// variable-length "unit" records (triangles / quads, optionally carrying a
// per-unit group id and surface id). CgsSceneManager's fine line-test reads the
// group/surface ids of the unit a ray hit.
//
// The separate ARTIST group/surface ID decoder is at:
//     rw::collision::ClusteredMeshCluster::GetGroupAndSurfaceId  @ 0x828A9C70
//
// The header member names are the declaration's (clusteredmeshcluster.h); the
// unit-record decode is reconstructed from the console asm (pure integer
// bit-twiddling; no SIMD).
//
// Cluster header (the field the function touches):
//     +0x04  muUnitDataStart : u16 -- the unit data starts at
//                                     this+0x10*(muUnitDataStart+1) (header row + the
//                                     16-byte-strided vertex array).
//
// The unit's first byte carries the type in its low nibble. A counted
// triangle list stores its triangle count in the next byte. Bit 0x20 marks
// per-vertex edge-angle bytes, 0x40 marks a group ID, and 0x80 a surface ID.
// ===========================================================================

namespace rw
{
namespace math { namespace vpu { class Vector3; } }
namespace collision
{

// DecFIGS clusteredmeshcluster.h:90-94 and ARTIST 0x828A9D1C/0x828A9D54.
struct ClusterParams
{
    f32 mVertexCompressionGranularity;
    u16 mFlags;
    u8 mGroupIdSize;
    u8 mSurfaceIdSize;
};

enum UnitTypeAndFlags
{
    UNITTYPE_QUAD = 2,
    UNITTYPE_TRILIST = 3,
    UNITTYPE_MASK = 15,
    UNITFLAG_EDGEANGLE = 0x20,
    UNITFLAG_GROUPID = 0x40,
    UNITFLAG_SURFACEID = 0x80
};

struct CGS_ALIGN(16) ClusteredMeshCluster
{
    // DecFIGS clusteredmeshcluster.h:132-146.
    enum
    {
        VERTICES_UNCOMPRESSED = 0,
        VERTICES_16BIT_COMPRESSED = 1,
        VERTICES_32BIT_COMPRESSED = 2
    };
    struct Vertex16
    {
        u16 x, y, z;
    };
    struct Vertex32
    {
        s32 x, y, z;
    };

    math::vpu::Vector3 GetVertex(u8 vertid, const f32& vertexGranularity);
    u8* UnitData();
    u32 GetUnitType(u32 offset);   // DecFIGS clusteredmeshcluster.h; no ARTIST copy
    u32 GetUnitSize(u32 offset, const ClusterParams& clusterParams);
    void Get3Vertices(math::vpu::Vector3* out, u8 v0, u8 v1, u8 v2, const f32& granularity);
    void Get4Vertices(math::vpu::Vector3* out, u8 v0, u8 v1, u8 v2, u8 v3, const f32& granularity);

    // ARTIST 0x828A9C70 and DecFIGS clusteredmeshcluster.h:157.
    void GetGroupAndSurfaceId(u32 offset, const ClusterParams& clusterParams, u32& groupID, u32& surfaceID);

    // The header, by its declaration's names (clusteredmeshcluster.h).
    u16 muUnitCount;       // +0x00  unitCount
    u16 muUnitDataSize;    // +0x02  unitDataSize (bytes of unit records)
    u16 muUnitDataStart;   // +0x04  unitDataStart: the unit records start at
                           //        this + 0x10 * (muUnitDataStart + 1), i.e. that many
                           //        16-byte vertex rows past the header row
    u16 muNormalStart;     // +0x06  normalStart
    u16 muTotalSize;       // +0x08  totalSize
    u8  muVertexCount;     // +0x0A  vertexCount
    u8  muNormalCount;     // +0x0B  normalCount
    u8  muCompressionMode; // +0x0C  compressionMode (1 = 16-bit, 2 = 32-bit, else float rows)
    u8  mauPadding[3];     // +0x0D  padding
    // The vertex array (vertexArray, +0x10) and the unit records follow; they are
    // addressed by byte offset from `this`, not by a named member.
};

CGS_STATIC_ASSERT((sizeof(ClusteredMeshCluster)==0x10), "ARTIST cluster header");
CGS_STATIC_ASSERT((__alignof(ClusteredMeshCluster)==0x10), "ARTIST cluster alignment");
CGS_STATIC_ASSERT((sizeof(ClusteredMeshCluster::Vertex16)==6), "ARTIST 16-bit vertex stride");
CGS_STATIC_ASSERT((sizeof(ClusteredMeshCluster::Vertex32)==12), "ARTIST 32-bit vertex stride");
CGS_STATIC_ASSERT((sizeof(ClusterParams)==8), "ARTIST cluster parameters");
CGS_STATIC_ASSERT((offsetof(ClusterParams,mGroupIdSize)==6), "ARTIST group ID width");
CGS_STATIC_ASSERT((offsetof(ClusterParams,mSurfaceIdSize)==7), "ARTIST surface ID width");

inline u8* ClusteredMeshCluster::UnitData()
{
    return reinterpret_cast<u8*>(this) + (static_cast<u32>(muUnitDataStart) + 1) * 16;
}

inline u32 ClusteredMeshCluster::GetUnitType(u32 offset)
{
    return UnitData()[offset] & UNITTYPE_MASK;
}

// ARTIST 0x828A9C70 and DecFIGS clusteredmeshcluster_methods.h:660.
// The ID payloads store their low byte first. The signed shifts preserve
// ARTIST's all-bits mask convention for unit kinds and edge-angle data.
inline void ClusteredMeshCluster::GetGroupAndSurfaceId(u32 offset, const ClusterParams& clusterParams,
                                              u32& groupID, u32& surfaceID)
{
    const u8* dataStream = reinterpret_cast<const u8*>(this)
                         + ((static_cast<u32>(muUnitDataStart) + 1) * 16 + offset);
    u8 unitType = dataStream[0]; // ARTIST copies the original byte before dropping its flags.
    const u32 unitFlags = unitType;
    unitType &= 0x0f;
    const u32 groupFlag = unitFlags & 0x40u;
    const s32 edgeAngleBits = -static_cast<s32>(unitFlags & 0x20u);
    const u32 triangleMask = ~(-(static_cast<s32>(unitType ^ 1)) >> 31);
    const u32 quadMask = ~(-(static_cast<s32>(unitType ^ 2)) >> 31);
    const u32 triListMask = ~(-(static_cast<s32>(unitType ^ 3)) >> 31);
    const u32 triCount = (quadMask & 2) + (triangleMask & 1) + (triListMask & dataStream[1]);
    const u8* vIndex = dataStream + 1 + (triListMask & 1);
    const u8* edge = vIndex + triCount + 2;
    const u32 edgeAngleMask = edgeAngleBits >> 31;
    const u8* misc = edge + ((triCount + 2) & edgeAngleMask);

    u32 groupIdTmp = 0;
    u32 surfaceIdTmp = 0;
    if (groupFlag != 0)
    {
        const u8 groupSize = clusterParams.mGroupIdSize;
        const u32 low = *misc++;
        const u32 high = (groupSize == 2) ? (static_cast<u32>(*misc++) << 8) : 0;
        groupIdTmp = high + low;
    }
    if (unitFlags & 0x80)
    {
        const u8 surfaceSize = clusterParams.mSurfaceIdSize;
        const u32 low = *misc;
        const u32 high = (surfaceSize == 2) ? (static_cast<u32>(misc[1]) << 8) : 0;
        surfaceIdTmp = high + low;
    }
    groupID = groupIdTmp;
    surfaceID = surfaceIdTmp;
}

// The vertex decoder: ARTIST adds the bias with signed saturation and multiplies by the granularity.
// Get3Vertices, Get4Vertices and GetUnitSize are header inlines, and forced: ARTIST holds no copy of any of them and expands every call
// (ClusteredMesh::GetUnitBBox 0x82BB17E0, ComputeLineTestFine 0x828C82FC..0x828C8540 and 0x828C89DC..0x828C8A70, ClusteredMesh::GetUnitSize
// 0x828A9D90).
__forceinline void ClusteredMeshCluster::Get3Vertices(math::vpu::Vector3* out, u8 v0, u8 v1, u8 v2, const f32& g)
{
    using namespace math::vpu;
    if (muCompressionMode == VERTICES_16BIT_COMPRESSED)
    {
        const Vertex16* vert = reinterpret_cast<const Vertex16*>(
            reinterpret_cast<const u8*>(this) + sizeof(*this) + 2 * sizeof(Vertex16));
        const VectorIntrinsic zero = __vspltisb(0);
        const VectorIntrinsic offset = __lvx(this, 16);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        vInt0 = __vmrghh(zero, vInt0);
        vInt1 = __vmrghh(zero, vInt1);
        vInt2 = __vmrghh(zero, vInt2);
        vInt0 = __vaddsws(vInt0, offset);
        vInt1 = __vaddsws(vInt1, offset);
        vInt2 = __vaddsws(vInt2, offset);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
    }
    else if (muCompressionMode == VERTICES_32BIT_COMPRESSED)
    {
        const Vertex32* vert = reinterpret_cast<const Vertex32*>(this + 1);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
    }
    else
    {
        out[0] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v0) + 1];
        out[1] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v1) + 1];
        out[2] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v2) + 1];
    }
}

__forceinline void ClusteredMeshCluster::Get4Vertices(math::vpu::Vector3* out, u8 v0, u8 v1, u8 v2, u8 v3, const f32& g)
{
    using namespace math::vpu;
    if (muCompressionMode == VERTICES_16BIT_COMPRESSED)
    {
        const Vertex16* vert = reinterpret_cast<const Vertex16*>(
            reinterpret_cast<const u8*>(this) + sizeof(*this) + 2 * sizeof(Vertex16));
        const VectorIntrinsic zero = __vspltisb(0);
        const VectorIntrinsic offset = __lvx(this, 16);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic l3 = __lvlx(&vert[v3].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        const VectorIntrinsic r3 = __lvrx(&vert[v3].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        VectorIntrinsic vInt3 = __vor(l3, r3);
        vInt0 = __vmrghh(zero, vInt0);
        vInt1 = __vmrghh(zero, vInt1);
        vInt2 = __vmrghh(zero, vInt2);
        vInt3 = __vmrghh(zero, vInt3);
        vInt0 = __vaddsws(vInt0, offset);
        vInt1 = __vaddsws(vInt1, offset);
        vInt2 = __vaddsws(vInt2, offset);
        vInt3 = __vaddsws(vInt3, offset);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        const VectorIntrinsic floatVertex3 = __vcfsx(vInt3, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
        out[3] = Vector3(__vmulfp(floatVertex3, scale.mV));
    }
    else if (muCompressionMode == VERTICES_32BIT_COMPRESSED)
    {
        const Vertex32* vert = reinterpret_cast<const Vertex32*>(this + 1);
        const VecFloat scale(g);
        const VectorIntrinsic l0 = __lvlx(&vert[v0].x, 0);
        const VectorIntrinsic l1 = __lvlx(&vert[v1].x, 0);
        const VectorIntrinsic l2 = __lvlx(&vert[v2].x, 0);
        const VectorIntrinsic l3 = __lvlx(&vert[v3].x, 0);
        const VectorIntrinsic r0 = __lvrx(&vert[v0].x, 16);
        const VectorIntrinsic r1 = __lvrx(&vert[v1].x, 16);
        const VectorIntrinsic r2 = __lvrx(&vert[v2].x, 16);
        const VectorIntrinsic r3 = __lvrx(&vert[v3].x, 16);
        VectorIntrinsic vInt0 = __vor(l0, r0);
        VectorIntrinsic vInt1 = __vor(l1, r1);
        VectorIntrinsic vInt2 = __vor(l2, r2);
        VectorIntrinsic vInt3 = __vor(l3, r3);
        const VectorIntrinsic floatVertex0 = __vcfsx(vInt0, 0);
        const VectorIntrinsic floatVertex1 = __vcfsx(vInt1, 0);
        const VectorIntrinsic floatVertex2 = __vcfsx(vInt2, 0);
        const VectorIntrinsic floatVertex3 = __vcfsx(vInt3, 0);
        out[0] = Vector3(__vmulfp(floatVertex0, scale.mV));
        out[1] = Vector3(__vmulfp(floatVertex1, scale.mV));
        out[2] = Vector3(__vmulfp(floatVertex2, scale.mV));
        out[3] = Vector3(__vmulfp(floatVertex3, scale.mV));
    }
    else
    {
        out[0] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v0) + 1];
        out[1] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v1) + 1];
        out[2] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v2) + 1];
        out[3] = reinterpret_cast<Vector3*>(this)[static_cast<u32>(v3) + 1];
    }
}

// DecFIGS clusteredmeshcluster_methods.h:605.
__forceinline u32 ClusteredMeshCluster::GetUnitSize(u32 offset, const ClusterParams& clusterParams)
{
    const u8* data = UnitData() + offset;
    const u8 flags = data[0];
    u32 i = 1;
    u32 triangleCount = 1;
    switch (flags & UNITTYPE_MASK)
    {
    case UNITTYPE_QUAD:
        triangleCount = 2;
        break;
    case UNITTYPE_TRILIST:
        triangleCount = data[1];
        i = 2;
        break;
    }
    i += triangleCount + 2;
    if (flags & UNITFLAG_EDGEANGLE)
        i += triangleCount + 2;
    if (flags & UNITFLAG_GROUPID)
        i += clusterParams.mGroupIdSize;
    if (flags & UNITFLAG_SURFACEID)
        i += clusterParams.mSurfaceIdSize;
    return i;
}

} // namespace collision
} // namespace rw
