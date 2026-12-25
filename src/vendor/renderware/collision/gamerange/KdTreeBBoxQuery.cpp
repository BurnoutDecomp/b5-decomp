#include "vendor/renderware/collision/ClusteredMesh.hpp"
#include "vendor/renderware/collision/KdTreeBBoxQuery.hpp"

// The box query's constructor is header-inline (KdTreeBBoxQuery.hpp). ARTIST's copy, 0x828A9C08, comes from the scene manager's unit, whose
// user of the query is the contact generator's mesh iterator (DWARF CgsContactGenerator.h:58, constructor :62, members :137..:148). The
// linker dropped that iterator from ARTIST, so only its members and this constructor's inputs are attested; the shift and the mask are
// those of ClusteredMesh::BBoxOverlapQueryThis (0x82BB2EB8..0x82BB2ECC).
namespace CgsSceneManager
{

struct ClusteredMeshBBoxQueryIterator
{
    ClusteredMeshBBoxQueryIterator(const rw::collision::ClusteredMesh* lpClusteredMesh, const rw::collision::AABBox& lQueryBBox);

    const rw::collision::ClusteredMesh* mpClusteredMesh;
    u32 muShift;
    u32 muMask;
    rw::collision::KdTreeBBoxQuery mMapQuery;
    u32 muTotalUnitCount;
    u32 muProcessedUnitCount;
    u32 muClusterIndex;
    u32 muDataOffset;
};

ClusteredMeshBBoxQueryIterator::ClusteredMeshBBoxQueryIterator(const rw::collision::ClusteredMesh* lpClusteredMesh,
                                                               const rw::collision::AABBox& lQueryBBox)
    : mpClusteredMesh(lpClusteredMesh)
    , muShift(16 + (lpClusteredMesh->mClusterParams.mFlags & 4))
    , muMask((1 << muShift) - 1)
    , mMapQuery(lpClusteredMesh->GetKDTree(), lQueryBBox)
    , muTotalUnitCount(0)
    , muProcessedUnitCount(0)
    , muClusterIndex(0)
    , muDataOffset(0)
{
}

} // namespace CgsSceneManager
