#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/indexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/meshhelper.h"
#include "SharedClasses/Graphics/BrnVFXMeshCollectionResourceType.h"
#include "rw/rwcore_structs.h"                            // rw::Resource / BaseResourceDescriptors complete
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // the stale-asset line (IsUnconvertedPC)
#include "rw/core/base/endianswap.h"
#include "rw/core/base/rwptr/ptrnative.h"
#include "types.hpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnParticle::BrnVFXMeshCollectionResourceType::GetTypeID  @ 0x82675908
//   BrnParticle::BrnVFXMeshCollectionResourceType::FixUp      @ 0x82678490
//   BrnParticle::BrnVFXMeshCollectionResourceType::FixDown    @ 0x82675918
//   BrnParticle::BrnVFXMeshCollectionResourceType::Serialise  @ 0x826758C8
//
// A serialised BrnVFXMeshCollection is a fixed dword header:
//   [ 0]      muVersion (must equal E_VERSION_CURRENT = 2)
//   [ 1..32]  mafRadius[32]            (the 32-entry debris-radius table)
//   [33] 0x84 mpMeshHelper             (file-relative, rebased to load base)
//   [34] 0x88 muNumIndices
//   [35] 0x8C muNumVertices
//   [36] 0x90 mMaterial.mpTextureName  (file-relative, rebased to load base)
// MeshHelper owns the trailing buffer slots.
//
// The embedded MeshHelper is a small dword header:
//   [0] GetNumIndexBuffers()  (must be 1)
//   [1] GetNumVertexBuffers() (must be 1)
//   [2] 0x8 m_buffers[0] -> IndexBuffer  (file-relative, rebased to load base)
//   [3] 0xC m_buffers[1] -> VertexBuffer (file-relative, rebased to load base)

#define CGS_ARTIST_VFX_MESH_COLLECTION_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Graphics/BrnVFXMeshCollectionResourceType.cpp"

namespace BrnParticle
{
    static const uint32_t KU_VFX_MESH_COLLECTION_RESOURCE_TYPE_ID = 65561;  // 0x10019
    static const uint32_t KU_VFX_MESH_COLLECTION_VERSION_CURRENT  = 2;      // E_VERSION_CURRENT
    // E_VERSION_CURRENT as a big-endian (unconverted) collection's version word reads on this host.
    static const uint32_t KU_VFX_MESH_COLLECTION_VERSION_UNCONVERTED = 0x02000000u;

    uint32_t BrnVFXMeshCollectionResourceType::GetTypeID() const
    {
        return KU_VFX_MESH_COLLECTION_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267C3F8. This handler does not compute a
    // build-time allocation descriptor at runtime: the X360 body fires the single
    // "not expected at runtime" assert, then returns a five-entry descriptor. Slots 1..4
    // are {size=0, alignment=1} (no main allocation; the mesh/buffers come in as imports);
    // slot0 is then zeroed wholesale by a trailing `std r9,0(r31)` (r9 = 64-bit 0), so
    // slot0 ends {size=0, alignment=0}.
    CgsResource::ResourceDescriptor
    BrnVFXMeshCollectionResourceType::GetSerialisedResourceDescriptor(const void* /*lpResource*/) const
    {
        CGS_FAIL_AT("This code is not expected at runtime.", CGS_ARTIST_VFX_MESH_COLLECTION_CPP, 211);
        return CgsResource::ResourceDescriptor(rw::MemoryResourceDescriptor(0, 0));
    }

    void BrnVFXMeshCollectionResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        BrnVFXMeshCollection* lpBrnVFXMeshCollection = static_cast<BrnVFXMeshCollection*>(lpResource);
        const u32 luBaseOffset = reinterpret_cast<u32>(lrResource.GetMemoryResource());

        CGS_ASSERT_AT(lpBrnVFXMeshCollection->muVersion == KU_VFX_MESH_COLLECTION_VERSION_CURRENT,
            "lpBrnVFXMeshCollection->muVersion == BrnVFXMeshCollection::E_VERSION_CURRENT", CGS_ARTIST_VFX_MESH_COLLECTION_CPP, 294);

        // The swaps are empty on the console. DecFIGS :296 still walks the 32 radii (PS3 mtctr 0x20), and the shared-class
        // unity instantiates rw::EndianSwap for char, MeshHelper, VertexBuffer and IndexBuffer pointers.
        for (u32 luCount = 0; luCount < 32; ++luCount)
        {
            rw::EndianSwap(lpBrnVFXMeshCollection->mafRadius[luCount]);
        }
        rw::EndianSwap(lpBrnVFXMeshCollection->muNumIndices);
        rw::EndianSwap(lpBrnVFXMeshCollection->muNumVertices);

        // DecFIGS :303/:307 place the byte-name and mesh relocations in that order.
        // The PS3 body adds both offsets directly, and ARTIST 0x826784D8–0x826784EC uses the same base.
        rw::EndianSwap(lpBrnVFXMeshCollection->mMaterial.mpTextureName);
        lpBrnVFXMeshCollection->mMaterial.mpTextureName =
            rw::RwPtrAddOffset(lpBrnVFXMeshCollection->mMaterial.mpTextureName, luBaseOffset);
        rw::EndianSwap(lpBrnVFXMeshCollection->mpMeshHelper);
        lpBrnVFXMeshCollection->mpMeshHelper = rw::RwPtrAddOffset(lpBrnVFXMeshCollection->mpMeshHelper, luBaseOffset);
        renderengine::MeshHelper* lpMeshHelper = lpBrnVFXMeshCollection->mpMeshHelper;

        // ARTIST 0x82678508–0x82678514 retains the vertex equality after validating the counts.
        CGS_ASSERT_AT(lpMeshHelper->GetNumIndexBuffers() == 1u && lpMeshHelper->GetNumVertexBuffers() == 1u
            && static_cast<const renderengine::MeshHelper*>(lpMeshHelper)->GetVertexBuffer(0)
                == *reinterpret_cast<renderengine::VertexBuffer* const*>(reinterpret_cast<const u8*>(lpMeshHelper) + 0xC),
            "( lpMeshHelper->GetNumIndexBuffers() == 1 ) && ( lpMeshHelper->GetIndexBuffer( 0 ) == "
            "reinterpret_cast<const renderengine::IndexBuffer*>( lpMeshHelper->m_buffers[0] ) ) && "
            "( lpMeshHelper->GetNumVertexBuffers() == 1 ) && ( lpMeshHelper->GetVertexBuffer( 0 ) == "
            "reinterpret_cast<const renderengine::VertexBuffer*>( lpMeshHelper->m_buffers[1] ) )", CGS_ARTIST_VFX_MESH_COLLECTION_CPP, 316);

        {
            // DWARF :320 and ARTIST 0x82678534 use the typed vertex slot at +0xC in the SDK's protected buffer tail.
            renderengine::VertexBuffer** const lppVertexBuffer = reinterpret_cast<renderengine::VertexBuffer**>(
                reinterpret_cast<u8*>(lpMeshHelper) + 0xC);
            rw::EndianSwap(*lppVertexBuffer);
            *lppVertexBuffer = rw::RwPtrAddOffset(*lppVertexBuffer, luBaseOffset);
            renderengine::VertexBuffer* const lpVertexBuffer = *lppVertexBuffer;
            lpVertexBuffer->Format.dword[0] = (lpVertexBuffer->Format.dword[0] & 3u)
                | (((lpVertexBuffer->Format.dword[0] & ~3u) + reinterpret_cast<u32>(lrResource.GetPhysicalMemoryResource())) & ~3u);
            lpVertexBuffer->Xbox2CheckPhysicalMemoryFlags();
        }

        {
            // DWARF :353 and ARTIST 0x8267855C use the typed index slot at +0x8 and reread the physical lane.
            renderengine::IndexBuffer** const lppIndexBuffer = reinterpret_cast<renderengine::IndexBuffer**>(
                reinterpret_cast<u8*>(lpMeshHelper) + 0x8);
            rw::EndianSwap(*lppIndexBuffer);
            *lppIndexBuffer = rw::RwPtrAddOffset(*lppIndexBuffer, luBaseOffset);
            renderengine::IndexBuffer* const lpIndexBuffer = *lppIndexBuffer;
            lpIndexBuffer->Address += reinterpret_cast<u32>(lrResource.GetPhysicalMemoryResource());
            lpIndexBuffer->Xbox2CheckPhysicalMemoryFlags();
        }
    }

    // Both FixDown and Serialise are non-tool-build code paths: the X360 fires a
    // single assert and (for Serialise) returns null.
    void BrnVFXMeshCollectionResourceType::FixDown(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
        CGS_FAIL_AT(
            "This code is not expected at runtime.", CGS_ARTIST_VFX_MESH_COLLECTION_CPP, 394 /* ARTIST 0x8267592C */);

    }

    void* BrnVFXMeshCollectionResourceType::Serialise(const void* /*lpResource*/, const rw::Resource& /*lrDest*/) const
    {
        CGS_FAIL_AT(
            "This code is not expected at runtime.", CGS_ARTIST_VFX_MESH_COLLECTION_CPP, 85 /* ARTIST 0x826758DC */);

        return 0;
    }
}
