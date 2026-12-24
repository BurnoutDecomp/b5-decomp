#include "GameShared/GameClasses/RenderWare/cross/CgsModelResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (FixUp version tripwire)
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Graphics/Dispatch/Renderable.h"        // PostFixUp walks the graph
#include "GameShared/GameClasses/Graphics/Dispatch/alignptr.h"          // alignsize
#include "GameShared/GameClasses/Graphics/Dispatch/renderablemesh.h"    // mu8InstanceCount / mpMaterialAssembly
#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"        // GetLength()
#include "GameShared/GameClasses/Graphics/CgsModel.h"                   // Model: mu8NumRenderables / mu8NumStates
#define CGS_ARTIST_CGSMODELRESOURCETYPE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsModelResourceType.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::ModelResourceType::FixDown                       @ 0x828A8548
//   CgsResource::ModelResourceType::GetImportCount                @ 0x828A7D48
//   CgsResource::ModelResourceType::GetImportPointer              @ 0x828A7D08
//   CgsResource::ModelResourceType::GetSerialisedResourceDescriptor @ 0x828A9418
//   CgsResource::ModelResourceType::GetTypeID                     @ 0x828A7A60
//
// FixDown rebases the three pointers at 0/4/8 of the model resource by the
// relocation delta (the rw::Resource's load base). GetImportCount/GetImportPointer
// read the import table (count at +16, pointer base at +0).
// GetSerialisedResourceDescriptor returns a five-entry descriptor whose first entry's
// size is the rounded sum of three sub-block sizes (from the counts at +16/+18) + 20.

namespace CgsResource
{
    static const uint32_t KU_MODEL_RESOURCE_TYPE_ID = 42;

    uint32_t ModelResourceType::GetTypeID() const
    {
        return KU_MODEL_RESOURCE_TYPE_ID;
    }

    // FixUp @ 0x828A8578 (DWARF cpp:213, locals lpBase :215, lpModel :216): the streamed version assert (:219), then the
    // three table pointers through Type::FixUpPointer.
    void ModelResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        void* lpBase = lBaseResource.GetMemoryResource();
        CgsGraphics::Model* lpModel = static_cast<CgsGraphics::Model*>(lpResource);

        CGS_ASSERT_STREAM_AT(lpModel->GetVersionNumber() == 2,
            "Model data version mismatch. Code version = " << 2 << " Data version = " << lpModel->GetVersionNumber(),
            CGS_ARTIST_CGSMODELRESOURCETYPE_FILE, 219);

        lpModel->mppRenderables = FixUpPointer(lpModel->mppRenderables, lpBase);
        lpModel->mpu8StateRenderableIndices = FixUpPointer(lpModel->mpu8StateRenderableIndices, lpBase);
        lpModel->mpfLodDistances = FixUpPointer(lpModel->mpfLodDistances, lpBase);
    }

    // PostFixUp @ 0x828A7A68 (DWARF CgsModelResourceType.cpp:241): the pass the pool runs after every resource in the bundle
    // has been fixed up and had its imports resolved. It raises E_FLAG_MODEL_USES_INSTANCE_SHADER, which is never authored on
    // disc, when any mesh has an instance count. Meeting such a mesh leaves the mesh loop only.
    void ModelResourceType::PostFixUp(void* lpResource, const rw::Resource& /*lrResource*/) const
    {
        CgsGraphics::Model* lpModel = static_cast<CgsGraphics::Model*>(lpResource);
        bool lbUsesInstancingShader = false;

        for (u32 luI = 0; luI < lpModel->GetNumRenderables(); ++luI)
        {
            Renderable* lpRenderable = lpModel->mppRenderables[luI];
            const u32 num_meshes = lpRenderable->mu16NumMeshes;

            for (u32 lu32MeshId = 0; lu32MeshId < num_meshes; ++lu32MeshId)
            {
                RenderableMesh* lpMesh = lpRenderable->mppMeshes[lu32MeshId];

                CGS_ASSERT_STREAM_AT(lpMesh->GetNumVertexDescriptors() == lpMesh->mpMaterialAssembly->GetLength(),
                    "lpMesh->GetNumVertexDescriptors() == lpMesh->mpMaterialAssembly->GetLength()\n  lpMesh="
                        << reinterpret_cast<u32>(lpMesh)
                        << "  GetNumVertexDescriptors()=" << lpMesh->GetNumVertexDescriptors()
                        << "  GetLength()=" << static_cast<u32>(lpMesh->mpMaterialAssembly->GetLength())
                        << "\nTHIS ASSERT IS WANTED DEAD OR ALIVE. Please keep in debugger and report to graphics programmers.\n",
                    CGS_ARTIST_CGSMODELRESOURCETYPE_FILE, 261);

                if (lpMesh->mu8InstanceCount != 0)
                {
                    lbUsesInstancingShader = true;
                    break;
                }
            }
        }

        if (lbUsesInstancingShader)
        {
            lpModel->SetFlag(CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER, true);
        }
    }

    void ModelResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        uintptr_t lBase = reinterpret_cast<uintptr_t>(lpResource);
        const u32 luDelta = CgsResource::GetLoadBase(lrResource);

        u32 luP1 = *reinterpret_cast<u32*>(lBase + 4) - luDelta;
        u32 luP2 = *reinterpret_cast<u32*>(lBase + 8) - luDelta;
        *reinterpret_cast<u32*>(lBase + 0) -= luDelta;
        *reinterpret_cast<u32*>(lBase + 4) = luP1;   // serialised blob
        *reinterpret_cast<u32*>(lBase + 8) = luP2;   // serialised blob
    }

    uint32_t ModelResourceType::GetImportCount(const void* lpResource) const
    {
        // FLAG: ARTIST 0x828A7D48 `lbz r3,0x10(r4)` (and DecFIGS 0xC44A00 `lbz`) -- the
        // import count at +16 is a BYTE field (u8), not u16. Was incorrectly read as u16.
        return *reinterpret_cast<const u8*>(reinterpret_cast<uintptr_t>(lpResource) + 16);
    }

    // DWARF CgsModelResourceType.cpp:296 (`const Model* lpModel`) and :301 (`luRenderableArrayOffset`, in the
    // in-range arm). ARTIST 0x828A7D08 lays the in-range arm out first and the null pair last (`bge` to
    // 0x828A7D34), i.e. the original wrote `if (index < count) { ... } else { null, null }`. The count is the
    // header-inline GetNumRenderables (`lbz 0x10`, CgsModel.h:182); the table is Model::mppRenderables (protected in
    // DWARF, read here through the friend declaration in CgsModel.h).
    void ModelResourceType::GetImportPointer(const void* lpResource, uint32_t luImportIndex,
                                             uint32_t* lpuOutOffset, const void** lppOutResource) const
    {
        const CgsGraphics::Model* lpModel = static_cast<const CgsGraphics::Model*>(lpResource);

        if (luImportIndex < lpModel->GetNumRenderables())
        {
            uint32_t luRenderableArrayOffset = 4 * (luImportIndex + 5);
            *lppOutResource = lpModel->mppRenderables[luImportIndex];
            *lpuOutOffset = luRenderableArrayOffset;
        }
        else
        {
            *lppOutResource = 0;
            *lpuOutOffset = 0;
        }
    }

    ResourceDescriptor ModelResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // DWARF CgsModelResourceType.cpp:82/:83 names `luSize` and `lpModel`; the header's counts are the
        // u8 members at +0x10 (mu8NumRenderables, ARTIST 0x828A9420 `lbz r8,0x10(r5)`) and +0x12
        // (mu8NumStates, `lbz r9,0x12(r5)`). The size is the 4-aligned renderable pointer table, the
        // 4-aligned per-state float table and the 4-aligned per-state index table, after the 20-byte header.
        const CgsGraphics::Model* lpModel = static_cast<const CgsGraphics::Model*>(lpResource);
        const u32 luSize = alignsize(lpModel->GetNumRenderables() * sizeof(u32), 4)
                         + alignsize(lpModel->GetNumLods() * sizeof(f32), 4)
                         + alignsize(lpModel->GetNumLods(), 4)
                         + sizeof(CgsGraphics::Model);

        // A returned temporary (DWARF lists no ResourceDescriptor local here): ARTIST seeds all five entries
        // {0, 1}, entry 0 included (0x828A9430 / 0x828A9450), and replaces the first by the {size, 4} temporary
        // (0x828A9474..0x828A948C), the (size, alignment) constructor of resourcetarget.h:105.
        return ResourceDescriptor(luSize, 4);
    }
}
