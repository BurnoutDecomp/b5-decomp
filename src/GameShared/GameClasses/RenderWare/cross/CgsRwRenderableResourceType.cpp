// ARTIST 0x828A7E0C retains the relative header path for the inlined material lookup.
#define CGS_ARTIST_CGSMATERIALASSEMBLY_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsMaterialAssembly.h"
#include "GameShared/GameClasses/RenderWare/cross/CgsRwRenderableResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "SDKs/RenderEngineClub/MAIN/components/src/indexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "GameShared/GameClasses/Graphics/Dispatch/Renderable.h"     // Renderable / ObjectScopeTextureInfo
#include "GameShared/GameClasses/Graphics/Dispatch/renderablemesh.h" // RenderableMesh
#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"      // CgsGraphics::MaterialAssembly
#include "GameShared/GameClasses/Graphics/Dispatch/alignptr.h"        // alignsize
#include <cstring>                                                    // strlen
// ARTIST renderable metadata and graph relocation. Native meshes use four-byte
// pointer slots; FixUp forwards the original resource lanes to the mesh helper.

static const char KAC_ARTIST_ASSERT_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsRwRenderableResourceType.cpp";

namespace CgsResource
{
    static const uint32_t KU_RW_RENDERABLE_RESOURCE_TYPE_ID = 12;

    // The single renderable data version the code understands (X360 fires BOTH the
    // "Data is out of date" (<) and "Code is out of date" (>) asserts against 11).
    static const u32 KU_RENDERABLE_DATA_VERSION = 11;

    // Renderable::mu16Flags bit set once the graph has been relocated (X360 `ori r11,r11,8`).
    static const u16 KU_RENDERABLE_FLAG_FIXED_UP = 8;

    uint32_t RwRenderableResourceType::GetTypeID() const
    {
        return KU_RW_RENDERABLE_RESOURCE_TYPE_ID;
    }

    namespace
    {
        // Add the native main-memory resource base to one serialized pointer.
        template <typename T>
        inline T* RebaseSlot(T* lpSlot, uintptr_t luBase)
        {
            return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lpSlot) + luBase);
        }
    }

    // ARTIST 828A9498: relocate the mesh table and object-scope texture graph,
    // then forward the same five-lane resource to each mesh fixup.
    void RwRenderableResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        Renderable* lpRenderable = static_cast<Renderable*>(lpResource);

        const uintptr_t luPointerBase = reinterpret_cast<uintptr_t>(lrResource.m_baseResources[0]);

        // CgsRwRenderableResourceType.cpp:490 / :492 -- the two halves of the version tripwire.
        CGS_ASSERT_AT(lpRenderable->mu16VersionNumber >= KU_RENDERABLE_DATA_VERSION,
                   "Error loading renderable. Data is out of date. Data version : ", KAC_ARTIST_ASSERT_FILE, 490);
        CGS_ASSERT_AT(lpRenderable->mu16VersionNumber <= KU_RENDERABLE_DATA_VERSION,
                   "Error loading renderable. Code is out of date. Data version : ", KAC_ARTIST_ASSERT_FILE, 492);

        // 2) the mesh pointer table (X360 `lwz r10,0x14` / `add` / `stw` -- unconditional).
        lpRenderable->mppMeshes = RebaseSlot(lpRenderable->mppMeshes, luPointerBase);

        // 3) the object-scope texture-info block and everything it points at.
        Renderable::ObjectScopeTextureInfo* lpTextureInfo = lpRenderable->mpObjectScopeTextureInfo;
        if (lpTextureInfo != 0)
        {
            lpTextureInfo = RebaseSlot(lpTextureInfo, luPointerBase);
            lpRenderable->mpObjectScopeTextureInfo = lpTextureInfo;

            // The three interior tables (X360 +4 / +8 / +0xC, read into temporaries before the
            // stores). The purpose map and the texture-pointer array are relocated even when the
            // count is zero, exactly as the console does.
            lpTextureInfo->mpi16PurposeToIndexMapping =
                RebaseSlot(lpTextureInfo->mpi16PurposeToIndexMapping, luPointerBase);
            lpTextureInfo->mppTextures =
                RebaseSlot(lpTextureInfo->mppTextures, luPointerBase);
            lpTextureInfo->mppcTextureNames =
                RebaseSlot(lpTextureInfo->mppcTextureNames, luPointerBase);

            // ...then each texture-name string pointer in the name table.
            const u32 luNumTextures = lpTextureInfo->mu16NumTextures;
            for (u32 luName = 0; luName < luNumTextures; ++luName)
            {
                lpTextureInfo->mppcTextureNames[luName] =
                    RebaseSlot(lpTextureInfo->mppcTextureNames[luName], luPointerBase);
            }
        }

        // 4) each mesh pointer, then the mesh's own buffer relocation.
        const u32 luNumMeshes = lpRenderable->mu16NumMeshes;
        for (u32 luMesh = 0; luMesh < luNumMeshes; ++luMesh)
        {
            RenderableMesh* lpMesh =
                RebaseSlot(lpRenderable->mppMeshes[luMesh], luPointerBase);
            lpRenderable->mppMeshes[luMesh] = lpMesh;
            FixUpRenderableMesh(lpMesh, lrResource);
        }

        // 5) mark the graph relocated.
        if ((lpRenderable->mu16Flags & KU_RENDERABLE_FLAG_FIXED_UP) == 0)
            lpRenderable->mu16Flags |= KU_RENDERABLE_FLAG_FIXED_UP;
    }

    void RwRenderableResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        (void)lpResource;
        (void)lrResource;
        CGS_FAIL_AT(
            "Don't call this function at runtime", KAC_ARTIST_ASSERT_FILE, 445 /* ARTIST 0x828A7D74 */);

    }

    void RwRenderableResourceType::GetImportPointer(const void* lpResource, uint32_t luIndex, uint32_t* lpuOffset, const void** lppValue) const
    {
        (void)lpResource;
        (void)luIndex;
        (void)lpuOffset;
        (void)lppValue;
        CGS_FAIL_AT(
            "Should not be called at runtime", KAC_ARTIST_ASSERT_FILE, 1005 /* ARTIST 0x828A7DB4 */);

    }

    bool RwRenderableResourceType::DebugValidate(const void* lpResource) const
    {
        const Renderable* lpRenderable = static_cast<const Renderable*>(lpResource);
        for (u32 luMeshId = 0; luMeshId < lpRenderable->mu16NumMeshes; ++luMeshId)
        {
            const RenderableMesh* lpRenderableMesh = lpRenderable->mppMeshes[luMeshId];
            const CgsGraphics::MaterialAssembly* lpMaterialAssembly = lpRenderableMesh->mpMaterialAssembly;
            if (lpMaterialAssembly)
            {
                if (lpMaterialAssembly->GetLength() == 0)
                {
                    CGS_FAIL_AT("Mesh material assembly is empty", KAC_ARTIST_ASSERT_FILE, 1273);
                    return false;
                }
                if (!lpMaterialAssembly->GetMaterial(0))
                {
                    CGS_FAIL_AT("Material assembly contains a NULL material", KAC_ARTIST_ASSERT_FILE, 1278);
                    return false;
                }
            }
        }
        return true;
    }

    // @0x828A96F0 -- size the fixed per-renderable overhead: the mesh table, the object-scope
    // texture-info block (texture-pointer array + purpose->index map + name-pointer array) and the
    // packed texture-name string pool. DWARF CgsRwRenderableResourceType.cpp:736: locals luSize :738, lpOstInfo :743
    // and the loop index :754, with alignsize (alignptr.h:67) for every table.
    CgsResource::ResourceDescriptor
    RwRenderableResourceType::GetRenderableBasicResourceDescriptor(const Renderable* lpRenderable) const
    {
        u32 luSize = alignsize(lpRenderable->mu16NumMeshes * sizeof(RenderableMesh*), 4) + sizeof(Renderable);

        const Renderable::ObjectScopeTextureInfo* lpOstInfo = lpRenderable->mpObjectScopeTextureInfo;
        if (lpOstInfo)
        {
            luSize += sizeof(Renderable::ObjectScopeTextureInfo)
                    + alignsize(lpOstInfo->mu16NumTextures * sizeof(renderengine::Texture*), 4)
                    + alignsize(lpOstInfo->mu16MaxNumTextures * sizeof(s16), 4)
                    + alignsize(lpOstInfo->mu16NumTextures * sizeof(char*), 4);
            for (u32 i = 0; i < lpOstInfo->mu16NumTextures; ++i)
            {
                luSize += alignsize(strlen(lpOstInfo->mppcTextureNames[i]) + 1, 4);
            }
        }

        return CgsResource::ResourceDescriptor(luSize, 4);
    }

    // DWARF cpp:796 (locals IndexBufferParams :800, lSerialRasterDescriptor :802).
    CgsResource::ResourceDescriptor
    RwRenderableResourceType::GetIndexBufferResourceDescriptor(const renderengine::IndexBuffer* lpIndexBufferPtr) const
    {
        renderengine::IndexBuffer::Parameters IndexBufferParams;
        lpIndexBufferPtr->GetParameters(IndexBufferParams);
        CgsResource::ResourceDescriptor lSerialRasterDescriptor = renderengine::IndexBuffer::GetResourceDescriptor(IndexBufferParams);
        return lSerialRasterDescriptor;
    }

    // DWARF cpp:842 (locals vertexBufferParams :846, lSerialRasterDescriptor :852).
    CgsResource::ResourceDescriptor
    RwRenderableResourceType::GetVertexBufferResourceDescriptor(const renderengine::VertexBuffer* lpVertexBufferPtr) const
    {
        renderengine::VertexBuffer::Parameters vertexBufferParams;
        lpVertexBufferPtr->GetParameters(vertexBufferParams);
        CgsResource::ResourceDescriptor lSerialRasterDescriptor = renderengine::VertexBuffer::GetResourceDescriptor(vertexBufferParams);
        return lSerialRasterDescriptor;
    }

    // DWARF cpp:869 (local lSerialRasterDescriptor :874): the mesh's own vertex-descriptor block. The asm passes
    // numVertexBuffers @+0x26 then numVertexDescriptors @+0x24 (DWARF renderablemesh.h:83).
    CgsResource::ResourceDescriptor
    RwRenderableResourceType::GetRenderableMeshResourceDescriptor(const RenderableMesh* lpRenderableMesh) const
    {
        CgsResource::ResourceDescriptor lSerialRasterDescriptor =
            RenderableMesh::GetResourceDescriptor(lpRenderableMesh->mu8NumVertexBuffers, lpRenderableMesh->mu8NumVertexDescriptors);
        return lSerialRasterDescriptor;
    }

    // @0x828A9AB0 -- override. Total serialised allocation for a renderable: the fixed per-renderable overhead
    // plus, for each mesh, its vertex-descriptor block, its index buffer and each of its vertex buffers, folded in
    // with rw::BaseResourceDescriptors<5>::operator+=. DWARF cpp:685 (locals lpRenderable :689, lSerialResourceDescriptor
    // :690, luI :692, lpMesh :694, luJ :701).
    CgsResource::ResourceDescriptor
    RwRenderableResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const Renderable* lpRenderable = static_cast<const Renderable*>(lpResource);
        CgsResource::ResourceDescriptor lSerialResourceDescriptor = GetRenderableBasicResourceDescriptor(lpRenderable);
        for (u32 luI = 0; luI < lpRenderable->mu16NumMeshes; ++luI)
        {
            RenderableMesh* lpMesh = lpRenderable->mppMeshes[luI];
            lSerialResourceDescriptor += GetRenderableMeshResourceDescriptor(lpMesh);
            lSerialResourceDescriptor += GetIndexBufferResourceDescriptor(lpMesh->GetIndexBuffer());
            for (u32 luJ = 0; luJ < lpMesh->GetNumVertexBuffers(); ++luJ)
            {
                lSerialResourceDescriptor += GetVertexBufferResourceDescriptor(lpMesh->GetVertexBuffer(luJ));
            }
        }
        return lSerialResourceDescriptor;
    }
}
