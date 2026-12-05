#include "GameShared/GameClasses/RenderWare/cross/CgsClusteredMeshResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::ClusteredMeshResourceType::GetSerialisedResourceDescriptor @ 0x828A90E8
//   CgsResource::ClusteredMeshResourceType::FixDown          @ 0x828A9148
//   CgsResource::ClusteredMeshResourceType::FixUp            @ 0x828A91A8
//   CgsResource::ClusteredMeshResourceType::GetImportPointer @ 0x828A77A8
//   CgsResource::ClusteredMeshResourceType::GetTypeID        @ 0x828A77A0
//   (ReBase @ 0x828A8278 is defined in CgsResourceType.cpp)
//
// FixDown/FixUp (un)relocate the embedded rw::collision::ClusteredMesh pointers
// around the base CollisionMeshData relocation; the delta is the leading word of
// the rw::Resource (its load base). On fix-up the RenderWare clustered-mesh fix-up
// re-runs with a scratch parameter block. Pointer arithmetic operates on the
// serialised blob (an external/platform format), accessed by serialised offset.

namespace CgsPhysics
{
    class CollisionMeshData
    {
    public:
        static void* FixDown(void* pData, int liDelta);
        static void* FixUp(void* pData, int liDelta);
    };
    void* CollisionMeshData::FixDown(void*, int) { __debugbreak(); return 0; }
    void* CollisionMeshData::FixUp(void*, int)   { __debugbreak(); return 0; }
}

namespace rw { namespace collision
{
    class ClusteredMesh
    {
    public:
        static int Fixup(void* pMesh, void* pParams);
    };
    int ClusteredMesh::Fixup(void*, void*) { __debugbreak(); return 0; }
}}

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

    void ClusteredMeshResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        uintptr_t lData   = reinterpret_cast<uintptr_t>(lpResource);
        u32       luMesh  = *reinterpret_cast<u32*>(lData);
        const u32 luDelta = static_cast<u32>(reinterpret_cast<uintptr_t>(lrResource.m_baseResources[0]));

        if (luMesh)
        {
            u32 luClusters = *reinterpret_cast<u32*>(luMesh + 68);
            *reinterpret_cast<u32*>(luMesh + 64) = *reinterpret_cast<u32*>(*reinterpret_cast<u32*>(luMesh + 64));
            *reinterpret_cast<u32*>(luMesh + 68) = luClusters - luDelta;
            *reinterpret_cast<u32*>(*reinterpret_cast<u32*>(luClusters + 48)) -= *reinterpret_cast<u32*>(luClusters + 48);
            u32 luUnit = *reinterpret_cast<u32*>(luClusters + 52) - luClusters;
            *reinterpret_cast<u32*>(luClusters + 48) -= luClusters;
            *reinterpret_cast<u32*>(luClusters + 52) = luUnit;
        }
        CgsPhysics::CollisionMeshData::FixDown(lpResource, static_cast<int>(luDelta));
    }

    void ClusteredMeshResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        uintptr_t lData   = reinterpret_cast<uintptr_t>(lpResource);
        const u32 luDelta = static_cast<u32>(reinterpret_cast<uintptr_t>(lrResource.m_baseResources[0]));

        CgsPhysics::CollisionMeshData::FixUp(lpResource, static_cast<int>(luDelta));
        u32 luMesh = *reinterpret_cast<u32*>(lData);
        if (luMesh)
        {
            *reinterpret_cast<u32*>(luMesh + 68) += luDelta;
            *reinterpret_cast<u32*>(luMesh + 64) = 0; // patched to the rw clustered-mesh vtable on fix-up
            u8 laParams[348] = {};
            rw::collision::ClusteredMesh::Fixup(reinterpret_cast<void*>(*reinterpret_cast<u32*>(luMesh + 68)), laParams);
        }
    }

    void ClusteredMeshResourceType::GetImportPointer(const void*, uint32_t, uint32_t*, const void**) const
    {
        CGS_FAIL_AT(
            "ClusteredMeshs have no import pointers",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsClusteredMeshResourceType.cpp", 513 /* ARTIST 0x828A77BC */);

    }
}
