#pragma once

#include "types.hpp"
#include <cstddef>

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

// LegacySrc rwccore.h:4121 and the GetTriangleCount switch at :4972.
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
    // DecFIGS clusteredmeshcluster.h:132-146 and LegacySrc rwccore.h:4165-4194.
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

} // namespace collision
} // namespace rw
