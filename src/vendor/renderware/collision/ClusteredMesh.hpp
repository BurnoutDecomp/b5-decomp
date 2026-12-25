#pragma once

#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // Volume
#include "types.hpp"

#include "vendor/renderware/collision/Aggregate.hpp"
#include "vendor/renderware/collision/Procedural.hpp"
#include "vendor/renderware/collision/ClusteredMeshCluster.hpp"
#include "vendor/renderware/collision/KdTreeBBoxQuery.hpp"

// ===========================================================================
// rw::collision::ClusteredMesh -- the clustered collision mesh procedural
// (clusteredmeshbase.h), viewed up to its cluster parameters.
//
// Its own header (rather than ClusteredMeshQuery.hpp) so a translation unit that
// already carries the game's 4-lane Vector3 can name the mesh without the AABBox
// header that query file pulls in. Everything before +0x30 is the Procedural /
// Aggregate base, which neither GetUnitBBox nor the scene manager's
// clustered-mesh line walk touches. The mesh is a serialised resource image, so its
// two pointer members are console-width words that resolve through the project's
// low-4 GB convention (GetKDTree / GetClusterOffsets).
// ===========================================================================

namespace rw
{
namespace core { namespace arena { struct ArenaIterator; } }

namespace collision
{

// DecFIGS procedural.h:49 / clusteredmeshbase.h:49; ARTIST Fixup
// 82BB31E8..3200 reads and writes the two genuine pointers at +30/+34.
// Aggregate +28 and the mesh tail are still unrecovered.
struct ClusteredMesh : public Procedural
{
    KDTree* mpKDTree;
    u32* mpCluster;
    ClusterParams mClusterParams;
    // DWARF clusteredmeshbase.h:248..:258; ARTIST reads mMaxClusters at +0x44 (0x82BB23D8, 0x82BB2E98).
    u32 mNumClusters;
    u32 mMaxClusters;
    u32 mNumUnits;
    u32 mMaxUnits;
    u32 mSizeOfThis;
    u16 mDefaultGroupId;
    u16 mDefaultSurfaceId;
    u8 mDefaultEdgeAngle;

    static Aggregate::VTable sm_vTable;   // 0x82F91974

    // DWARF clusteredmeshbase.h:185, :188, :209.
    u32 GetSizeThis() { return mSizeOfThis; }
    void UpdateThis();
    static u32 Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator);

    u32 GetUnitSize(u32 index, u32 offset) const;
    u32 NumVolumesInUnit(u32 index, u32 offset) const;

    KDTree* GetKDTree() const { return mpKDTree; }
    const u32* GetClusterOffsets() const { return mpCluster; }
    // By value: ARTIST ComputeLineTestFine copies the eight bytes for each use (0x828C8078, 0x828C8638).
    ClusterParams GetClusterParams() const { return mClusterParams; }

    // DecFIGS clusteredmeshbase.h: GetCluster(uint32_t) const returns a mutable cluster reference.
    ClusteredMeshCluster& GetCluster(u32 clusterIndex) const
    {
        u8* bytes = reinterpret_cast<u8*>(const_cast<ClusteredMesh*>(this));
        return *reinterpret_cast<ClusteredMeshCluster*>(bytes + mpCluster[clusterIndex]);
    }
    // DWARF clusteredmeshbase.h:118, :192, :196.
    u32 GetUnitVolumes(u32 index, u32 offset, Volume* lpVolumes, u32& lruTriCount) const;
    u32 LineIntersectionQueryThis(VolumeLineQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform);
    u32 BBoxOverlapQueryThis(VolumeBBoxQuery* lpQuery, const math::vpu::Matrix44Affine* lpTransform);
private:
    AABBox GetUnitBBox(u32 index, u32 offset) const;
    math::vpu::Vector3 GetVertex(u32 index, u8 vertid) const;
};
CGS_STATIC_ASSERT((sizeof(Aggregate)==0x30), "Aggregate native base extent");
CGS_STATIC_ASSERT((offsetof(ClusteredMesh,mpKDTree)==0x30), "ClusteredMesh KDTree");
CGS_STATIC_ASSERT((offsetof(ClusteredMesh,mpCluster)==0x34), "ClusteredMesh cluster offsets");
CGS_STATIC_ASSERT((offsetof(ClusteredMesh,mClusterParams)==0x38), "ARTIST cluster parameters offset");

} // namespace collision
} // namespace rw
