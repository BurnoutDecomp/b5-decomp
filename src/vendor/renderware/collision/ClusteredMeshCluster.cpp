#include "vendor/renderware/collision/ClusteredMesh.hpp"

namespace rw
{
namespace collision
{

// ARTIST 0x828A9C70 and DecFIGS clusteredmeshcluster_methods.h:660.
// The ID payloads store their low byte first. The signed shifts preserve
// ARTIST's all-bits mask convention for unit kinds and edge-angle data.
void ClusteredMeshCluster::GetGroupAndSurfaceId(u32 offset, const ClusterParams& clusterParams,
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

// DecFIGS clusteredmeshcluster_methods.h:605 and LegacySrc rwccore.h:4900: an inline method
// of the SDK's cluster header.
// Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST holds no out-of-line
// copy of this member and inlines its record-size walk into ClusteredMesh::GetUnitSize
// (0x828A9D90, 160 B); the XDK calls it under plain inline. Satisfies that function. Replace by
// a faithful form once one passes both checks.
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

// BBoxOverlapQueryThis calls this entry.
// ARTIST 0x828A9D90, DecFIGS clusteredmeshbase.h:167.
u32 ClusteredMesh::GetUnitSize(u32 index, u32 offset) const
{
    return GetCluster(index).GetUnitSize(offset, mClusterParams);
}

} // namespace collision
} // namespace rw
