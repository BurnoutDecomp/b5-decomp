#include "GameShared/GameClasses/RenderWare/cross/CgsKdTreeResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete
#include "vendor/renderware/collision/AggregateVolume.hpp"
#include "vendor/renderware/collision/TriangleKDTreeProcedural.hpp"
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::KdTreeResourceType::FixDown                       @ 0x828A9020
//   CgsResource::KdTreeResourceType::FixUp                         @ 0x828A9080
//   CgsResource::KdTreeResourceType::GetImportPointer             @ 0x828A7760
//   CgsResource::KdTreeResourceType::GetSerialisedResourceDescriptor @ 0x828A8F68
//   CgsResource::KdTreeResourceType::GetTypeID                     @ 0x828A7758
//
// The serialised resource is an rw::collision::AggregateVolume (DWARF's `VolRef::Volume *lpVolume` / `volume` /
// `lpVol`): a Volume whose aggregate is a TriangleKDTreeProcedural, with the vtable word holding the volume's type id
// on disk. FixDown / FixUp turn the aggregate and the procedural's four member pointers into offsets and back, and
// re-run the procedural's fix-up; GetSerialisedResourceDescriptor sizes the volume plus the procedural's block.

namespace CgsResource
{
    static const uint32_t KU_KD_TREE_RESOURCE_TYPE_ID = 23;

    uint32_t KdTreeResourceType::GetTypeID() const
    {
        return KU_KD_TREE_RESOURCE_TYPE_ID;
    }

    // DWARF CgsKdTreeResourceType.cpp:211. Locals lpOffset :213, lpVolume :216, vType :217, triKDTree :231, kdtree
    // :238, KdTreeDelta :239, delta :256, aggregate :277.
    void KdTreeResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        using namespace rw::collision;

        void* lpOffset = lBaseResource.GetMemoryResource();
        Volume* lpVolume = static_cast<Volume*>(lpResource);
        const VolumeType vType = lpVolume->GetType();
        TriangleKDTreeProcedural* triKDTree =
            static_cast<TriangleKDTreeProcedural*>(static_cast<AggregateVolume*>(lpVolume)->GetAggregate());

        // The aggregate becomes an offset from the resource's base, and the vtable word the volume's type id
        // (ARTIST 0x828A902C..0x828A9038: both stores come before the tree is touched).
        static_cast<AggregateVolume*>(lpVolume)->SetAggregate(
            reinterpret_cast<Aggregate*>(reinterpret_cast<uintptr_t>(triKDTree) - reinterpret_cast<uintptr_t>(lpOffset)));
        lpVolume->mpVTable = reinterpret_cast<Volume::VTable*>(vType);   // the serialised word occupies the slot, as FixableVolume::FixDown

        // The tree's branch table and the procedural's four member pointers become offsets from their owners.
        KDTree* kdtree = triKDTree->GetKDTree();
        // FixDown stores the tree's pointer fields as offsets from the triangle tree (DWARF CgsKdTreeResourceType.cpp locals
        // `kdtree` :238, `KdTreeDelta` :239): a uintptr_t subtraction on each field.
        kdtree->mpBranchNodes = reinterpret_cast<KDTree::BranchNode*>(
            reinterpret_cast<uintptr_t>(kdtree->mpBranchNodes) - reinterpret_cast<uintptr_t>(kdtree));
        const uintptr_t luDelta = reinterpret_cast<uintptr_t>(triKDTree);
        triKDTree->m_tris  = reinterpret_cast<TriangleKDTreeProcedural::Triangle*>(reinterpret_cast<uintptr_t>(triKDTree->m_tris) - luDelta);
        triKDTree->m_verts = reinterpret_cast<rw::math::vpu::Vector3*>(reinterpret_cast<uintptr_t>(triKDTree->m_verts) - luDelta);
        // DWARF CgsKdTreeResourceType.cpp:231 triKDTree; ARTIST FixDown 0x828A9020 converts the map pointer the way it does
        // m_tris / m_verts / m_flags in the lines around it: a uintptr_t subtraction of the tree's own address.
        triKDTree->m_map   = reinterpret_cast<KDTree*>(reinterpret_cast<uintptr_t>(triKDTree->m_map) - luDelta);
        triKDTree->m_flags = reinterpret_cast<u32*>(reinterpret_cast<uintptr_t>(triKDTree->m_flags) - luDelta);
    }

    // DWARF CgsKdTreeResourceType.cpp:301. Locals lpIter :313 (ArenaIterator *), lpOffset :315, volume :318,
    // mau8FakeIter :338 (the iterator block the procedural's Fixup reads, zeroed). ARTIST hands Fixup that block in r4
    // alone (0x828A90C4..0x828A90CC: nothing is set up in r5).
    void KdTreeResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        using namespace rw::collision;

        const uintptr_t lpOffset = reinterpret_cast<uintptr_t>(lBaseResource.GetMemoryResource());
        AggregateVolume* volume = static_cast<AggregateVolume*>(lpResource);
        volume->SetAggregate(reinterpret_cast<Aggregate*>(reinterpret_cast<uintptr_t>(volume->GetAggregate()) + lpOffset));
        volume->mpVTable = gVolumeVTable[VOLUMETYPEAGGREGATE];   // ARTIST 0x828A90B0..0x828A90BC: the table's entry 6

        // DWARF declares u8 mau8FakeIter[360] (the PS3 layout); ARTIST clears 0x15C bytes (0x828A9098).
        u8 mau8FakeIter[348];
        memset(mau8FakeIter, 0, sizeof(mau8FakeIter));
        TriangleKDTreeProcedural::Fixup(volume->GetAggregate(), reinterpret_cast<rw::core::arena::ArenaIterator*>(mau8FakeIter));
    }

    void KdTreeResourceType::GetImportPointer(const void*, uint32_t, uint32_t*, const void**) const
    {
        CGS_FAIL_AT(
            "KdTrees have no import pointers",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsKdTreeResourceType.cpp", 420 /* ARTIST 0x828A7774 */);

    }

    // DWARF CgsKdTreeResourceType.cpp:85. Locals lpVol :87, lpKdTree :88, lDesc :89, lFinalDesc :97. ARTIST passes the
    // procedural's own members to its static GetResourceDescriptor (0x828A8F88..0x828A8F9C: header size 0x50, vtable
    // word, tree branch count, volume count, vertex count) and copies the result (the ten-word loop), then adds the
    // volume record in front of it: the 0x60 bytes of the Volume itself.
    ResourceDescriptor KdTreeResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        using namespace rw::collision;

        const AggregateVolume* lpVol = static_cast<const AggregateVolume*>(lpResource);
        const TriangleKDTreeProcedural* lpKdTree = static_cast<const TriangleKDTreeProcedural*>(lpVol->GetAggregate());
        ResourceDescriptor lDesc;
        lDesc = TriangleKDTreeProcedural::GetResourceDescriptor(
            lpKdTree->m_numVerts, lpKdTree->m_numVolumes, lpKdTree->GetKDTree()->muNumBranchNodes,
            lpKdTree->GetBBox(), lpKdTree->m_vTable, sizeof(TriangleKDTreeProcedural));
        const u32 luSize = lDesc.GetSize() + sizeof(Volume);
        ResourceDescriptor lFinalDesc(luSize, lDesc.GetAlignment());
        return lFinalDesc;
    }
}
