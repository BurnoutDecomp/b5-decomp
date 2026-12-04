#include "vendor/renderware/collision/ClusteredMesh.hpp"

namespace rw
{
namespace collision
{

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
