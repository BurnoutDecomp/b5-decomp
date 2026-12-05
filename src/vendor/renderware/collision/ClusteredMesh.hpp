#pragma once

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
    KdTree* mpKDTree;
    u32* mpCluster;
    ClusterParams mClusterParams;

    // DWARF clusteredmeshbase.h:157 `RwBool Fixup(void *, rw::core::arena::ArenaIterator *)`, static: ARTIST 0x82BB31B8
    // takes the mesh in r3 and the iterator block in r4 (the resource type's FixUp passes a zeroed block of its own).
    // No body is recovered (the iterator's +0x90 offset and KDTree::Fixup 0x82BBBBE0 have no dump): a trap stub.
    static s32 Fixup(void* lpMemory, core::arena::ArenaIterator* lpIterator);

    u32 GetUnitSize(u32 index, u32 offset) const;
    u32 NumVolumesInUnit(u32 index, u32 offset) const;

    KdTree* GetKDTree() const { return mpKDTree; }
    const u32* GetClusterOffsets() const { return mpCluster; }

    // DecFIGS clusteredmeshbase.h: GetCluster(uint32_t) const returns a mutable cluster reference.
    ClusteredMeshCluster& GetCluster(u32 clusterIndex) const
    {
        u8* bytes = reinterpret_cast<u8*>(const_cast<ClusteredMesh*>(this));
        return *reinterpret_cast<ClusteredMeshCluster*>(bytes + mpCluster[clusterIndex]);
    }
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
