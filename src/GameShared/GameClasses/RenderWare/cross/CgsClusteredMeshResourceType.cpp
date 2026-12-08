#include "GameShared/GameClasses/RenderWare/cross/CgsClusteredMeshResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Physics/CgsCollisionMeshData.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "vendor/renderware/collision/AggregateVolume.hpp"
#include "vendor/renderware/collision/ClusteredMesh.hpp"
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::ClusteredMeshResourceType::GetSerialisedResourceDescriptor @ 0x828A90E8
//   CgsResource::ClusteredMeshResourceType::FixDown          @ 0x828A9148
//   CgsResource::ClusteredMeshResourceType::FixUp            @ 0x828A91A8
//   CgsResource::ClusteredMeshResourceType::GetImportPointer @ 0x828A77A8
//   CgsResource::ClusteredMeshResourceType::GetTypeID        @ 0x828A77A0
//   (ReBase @ 0x828A8278 is defined in CgsResourceType.cpp)
//
// The serialised resource is a CgsPhysics::CollisionMeshData (DWARF's `CollisionMeshData *lpMeshData`, FixDown :242 /
// FixUp :395) whose first word is the collision volume, an rw::collision::AggregateVolume (DWARF `VolRef::Volume
// *lpVolume` / `volume`) whose aggregate is an rw::collision::ClusteredMesh. FixDown / FixUp turn the aggregate and the
// mesh's two member pointers into offsets and back and then hand the mesh data to CollisionMeshData::FixDown / FixUp;
// FixUp re-runs the clustered mesh's own fix-up with a zeroed iterator block.

namespace CgsResource
{
    static const uint32_t KU_CLUSTERED_MESH_RESOURCE_TYPE_ID = 36;

    uint32_t ClusteredMeshResourceType::GetTypeID() const
    {
        return KU_CLUSTERED_MESH_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x828A90E8 -- the serialised carve-out the resource
    // loader needs to lay this clustered mesh down: a 5-entry descriptor whose first entry is
    // {m_size, m_alignment=16} and whose remaining four entries are {0,1}. The first entry's
    // size is 32 by default, or (when the serialised blob carries an embedded clustered mesh)
    // the mesh's cluster-table byte size (clusters[+0x50]) plus a 0x80 header allowance. Pointer
    // arithmetic walks the serialised blob (an external/platform format), accessed by serialised
    // offset -- the same chain FixDown/FixUp use (resource -> mesh -> clusters).
    ResourceDescriptor ClusteredMeshResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        u32 luSize = 32;   // r9 = 0x20 default

        // The resource pointer is not tested: ARTIST loads the word at +0 directly (0x828A90E8).
        const u32  luMesh = *reinterpret_cast<const u32*>(lpResource);   // lwz r11, 0(r5)
        if (luMesh)
        {
            u32 luClusters = *reinterpret_cast<const u32*>(luMesh + 0x44);   // lwz r11, 0x44(r11)
            luSize = *reinterpret_cast<const u32*>(luClusters + 0x50) + 0x80; // lwz r11,0x50 ; addi +0x80
        }

        // DWARF CgsClusteredMeshResourceType.cpp:100 names the result `lFinalDesc`: built with the (size, alignment)
        // constructor, a named local keeps no entry-0 seed stores (ARTIST 0x828A911C..0x828A9138 seed entries 1..4
        // only, and 0x828A9104..0x828A913C builds the {size, 16} temporary for entry 0).
        ResourceDescriptor lFinalDesc(luSize, 16);
        return lFinalDesc;
    }

    // DWARF CgsClusteredMeshResourceType.cpp:242. Locals lpMeshData :242, lpOffset :244, lpVolume :254, vType :255,
    // clusteredMesh :269, kdtree :276, aggregate :354 (the PS3 build's SPU branches are not in ARTIST: 92 bytes).
    // ARTIST 0x828A9148..0x828A91A0: with a volume, its vtable word becomes the volume's type id and its aggregate an
    // offset from the resource's base, the mesh's tree and cluster pointers become offsets from their owners; the
    // mesh data is relocated last (a tail call).
    void ClusteredMeshResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        using namespace rw::collision;

        CgsPhysics::CollisionMeshData* lpMeshData = static_cast<CgsPhysics::CollisionMeshData*>(lpResource);
        void* lpOffset = lBaseResource.GetMemoryResource();
        // The volume is tested through the inline accessor (ARTIST's signed `cmpwi` of the loaded word) and the mesh data
        // is relocated on both paths: ARTIST holds two tail calls of CollisionMeshData::FixDown (0x828A915C for no volume,
        // 0x828A91A0 after the body); a single trailing call after an `if (GetVolume())` block compiles to one tail call
        // (88 B, 93.3), so the no-volume path calls it itself. The locals are DWARF's flat list (:242..:354); lpVolume
        // :254 is a mutable `VolRef::Volume *`, while GetVolume (h:76) returns it const.
        if (!lpMeshData->GetVolume())
        {
            lpMeshData->FixDown(lpOffset);
            return;
        }
        AggregateVolume* lpVolume = static_cast<AggregateVolume*>(const_cast<Volume*>(lpMeshData->GetVolume()));
        const VolumeType vType = lpVolume->GetType();
        ClusteredMesh* clusteredMesh = static_cast<ClusteredMesh*>(lpVolume->GetAggregate());
        lpVolume->mpVTable = reinterpret_cast<Volume::VTable*>(vType);   // the serialised word occupies the slot
        lpVolume->SetAggregate(reinterpret_cast<Aggregate*>(
            reinterpret_cast<uintptr_t>(clusteredMesh) - reinterpret_cast<uintptr_t>(lpOffset)));

        // The tree's branch table becomes an offset from the tree, then the mesh's two pointers offsets from the
        // mesh; both are read back from the mesh after the store through the tree (ARTIST 0x828A9188 / 0x828A918C).
        KDTree* kdtree = clusteredMesh->mpKDTree;
        kdtree->mpBranchNodes = reinterpret_cast<KDTree::BranchNode*>(
            reinterpret_cast<uintptr_t>(kdtree->mpBranchNodes) - reinterpret_cast<uintptr_t>(kdtree));
        // The pointer field turns back into an offset from the mesh base (the FixDown direction; DWARF's own locals for this
        // function list `kdtree`), exactly as the line above does for the branch array: a uintptr_t subtraction.
        clusteredMesh->mpKDTree = reinterpret_cast<KDTree*>(
            reinterpret_cast<uintptr_t>(clusteredMesh->mpKDTree) - reinterpret_cast<uintptr_t>(clusteredMesh));
        clusteredMesh->mpCluster = reinterpret_cast<u32*>(
            reinterpret_cast<uintptr_t>(clusteredMesh->mpCluster) - reinterpret_cast<uintptr_t>(clusteredMesh));
        lpMeshData->FixDown(lpOffset);
    }

    // DWARF CgsClusteredMeshResourceType.cpp:390 (the `ArenaIterator * lpIter` :390, `lpOffset` :392, `lpMeshData`
    // :395, `volume` :400, `mau8FakeIter` :433). ARTIST 0x828A91BC..0x828A9210: the mesh data is relocated first, then
    // the volume's aggregate becomes absolute again, its vtable word the table's aggregate entry, and the mesh's own
    // fix-up runs over a zeroed block (0x15C bytes) in r4. Remaining difference (57.6, same size): ARTIST keeps the
    // volume in r31 across the memset and reloads the aggregate from the volume (0x828A920C `lwz r3, 0x44(r31)`), where
    // ours forwards the stored aggregate through a register; no evidenced source form moved it (DWARF's locals are all
    // used, SetAggregate / GetAggregate and a plain member read compile alike).
    void ClusteredMeshResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        using namespace rw::collision;

        CgsPhysics::CollisionMeshData* lpMeshData = static_cast<CgsPhysics::CollisionMeshData*>(lpResource);
        void* lpOffset = lBaseResource.GetMemoryResource();
        lpMeshData->FixUp(lpOffset);
        AggregateVolume* volume = static_cast<AggregateVolume*>(const_cast<Volume*>(lpMeshData->GetVolume()));
        if (volume)
        {
            volume->SetAggregate(reinterpret_cast<Aggregate*>(
                reinterpret_cast<uintptr_t>(volume->GetAggregate()) + reinterpret_cast<uintptr_t>(lpOffset)));
            volume->mpVTable = gVolumeVTable[VOLUMETYPEAGGREGATE];   // ARTIST 0x828A91F4..0x828A9200: the table's entry 6

            // DWARF declares u8 mau8FakeIter[360] (the PS3 layout); ARTIST clears 0x15C bytes (0x828A91E0).
            u8 mau8FakeIter[348];
            memset(mau8FakeIter, 0, sizeof(mau8FakeIter));
            ClusteredMesh::Fixup(volume->GetAggregate(), reinterpret_cast<rw::core::arena::ArenaIterator*>(mau8FakeIter));
        }
    }

    void ClusteredMeshResourceType::GetImportPointer(const void*, uint32_t, uint32_t*, const void**) const
    {
        CGS_FAIL_AT(
            "ClusteredMeshs have no import pointers",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsClusteredMeshResourceType.cpp", 513 /* ARTIST 0x828A77BC */);

    }
}
