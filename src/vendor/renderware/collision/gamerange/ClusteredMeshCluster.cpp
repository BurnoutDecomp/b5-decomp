#include "vendor/renderware/collision/ClusteredMesh.hpp"

namespace rw
{
namespace collision
{

// BBoxOverlapQueryThis calls this entry.
// ARTIST 0x828A9D90, DecFIGS clusteredmeshbase.h:167.
u32 ClusteredMesh::GetUnitSize(u32 index, u32 offset) const
{
    return GetCluster(index).GetUnitSize(offset, mClusterParams);
}

} // namespace collision
} // namespace rw
