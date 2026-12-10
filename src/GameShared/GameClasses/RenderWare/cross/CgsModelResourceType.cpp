#include "GameShared/GameClasses/RenderWare/cross/CgsModelResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (FixUp version tripwire)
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

    // FixUp @ 0x828A8578 -- the serialise-IN counterpart of FixDown. Tripwires the model
    // data version (a BYTE at +19; the X360 streams "Model data version mismatch. Code
    // version = 2 Data version = <n>" at CgsModelResourceType.cpp:219), then rebases the
    // three u32 pointer slots at +0/+4/+8 by the load base -- reading +4 and +8 into
    // temporaries BEFORE storing +0, exactly like FixDown. Without this override the model
    // keeps its file-relative LOD-radius / renderable tables and every consumer
    // (InstanceListResourceType::PostFixUp first) walks from a raw file offset.
    void ModelResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        uintptr_t lBase = reinterpret_cast<uintptr_t>(lpResource);
        const u32 luDelta = CgsResource::GetLoadBase(lrResource);

        CGS_ASSERT_AT(*reinterpret_cast<const u8*>(lBase + 19) == 2,   // serialised blob
                   "Model data version mismatch. Code version = ", CGS_ARTIST_CGSMODELRESOURCETYPE_FILE, 219);

        u32 luP1 = *reinterpret_cast<u32*>(lBase + 4) + luDelta;   // serialised blob
        u32 luP2 = *reinterpret_cast<u32*>(lBase + 8) + luDelta;   // serialised blob
        *reinterpret_cast<u32*>(lBase + 0) += luDelta;   // serialised blob
        *reinterpret_cast<u32*>(lBase + 4) = luP1;
        *reinterpret_cast<u32*>(lBase + 8) = luP2;
    }

    // PostFixUp @ 0x828A7A68 (DWARF CgsModelResourceType.cpp:241) -- the pass the pool runs
    // after EVERY resource in the bundle has been fixed up AND had its imports resolved
    // (CgsResourceBundleLoader: FixUp-all -> ResolveImports-all -> PostFixUp-all), so the
    // renderable pointers below are live and their own graphs are already relocated.
    //
    // Its whole job is to RAISE Model::E_FLAG_MODEL_USES_INSTANCE_SHADER. That bit is never
    // authored on disc -- measured 0x00 in the X360 retail wheel bundle, in our port and in
    // the BPR Remaster -- it is COMPUTED HERE from the per-mesh mu8InstanceCount:
    //
    //     for each renderable of the model
    //         for each mesh of the renderable
    //             assert mu8NumVertexDescriptors == mpMaterialAssembly->GetLength()
    //             if (mu8InstanceCount) { anyInstanced = true; break; }   // MESH loop only
    //     if (anyInstanced) mu8Flags |= 1
    //
    // Store-for-store against the asm: mu8NumRenderables is re-read from +0x10 on every
    // outer iteration; the inner break leaves the remaining meshes of THAT renderable
    // unasserted but the renderable loop runs to completion; the local flag is set once and
    // never cleared; the OR happens exactly once at the end.
    //
    // WIDTHS. The Model is the console's own 20-byte on-disc header -- its three pointer
    // slots stay 32-bit on x64 (Ptr32, see CgsModel.h) and Pool::ResolveImportForEntry writes
    // the narrow store into the renderable table -- so the header is walked by OFFSET with
    // the member name on every line, exactly as FixUp/FixDown above do. The Renderable and
    // RenderableMesh graphs are the deliberately WIDENED x64 relayout, so those are walked by
    // NAMED MEMBER and never by a pinned offset.
    //
    // ⛔ Do not "simplify" this to a Model method call: the DWARF makes mppRenderables /
    // mu8NumRenderables / mu8Flags protected with no by-index accessor, and the console body
    // makes no method calls at all.
    void ModelResourceType::PostFixUp(void* lpResource, const rw::Resource& /*lrResource*/) const
    {
        const uintptr_t lBase = reinterpret_cast<uintptr_t>(lpResource);

        bool lbAnyInstanced = false;

        for (u32 luRenderable = 0;
             luRenderable < *reinterpret_cast<const u8*>(lBase + 16);   // serialised blob: mu8NumRenderables
             ++luRenderable)
        {
            // mppRenderables (+0x00) -> a table of 32-bit renderable slots; the console
            // re-reads the table base every iteration.
            const uintptr_t lTable =
                static_cast<uintptr_t>(*reinterpret_cast<const u32*>(lBase + 0));   // serialised blob
            const Renderable* lpRenderable = reinterpret_cast<const Renderable*>(
                static_cast<uintptr_t>(*reinterpret_cast<const u32*>(   // serialised blob: mppRenderables[i]
                    lTable + 4u * luRenderable)));

            const u32 luNumMeshes = lpRenderable->mu16NumMeshes;
            for (u32 luMesh = 0; luMesh < luNumMeshes; ++luMesh)
            {
                const RenderableMesh* lpMesh = lpRenderable->mppMeshes[luMesh];
                const CgsGraphics::MaterialAssembly* lpAssembly = lpMesh->mpMaterialAssembly;
                CGS_ASSERT_AT(lpMesh->mu8NumVertexDescriptors == lpAssembly->GetLength(),
                           "lpMesh->GetNumVertexDescriptors() == lpMesh->mpMaterialAssembly->GetLength()", CGS_ARTIST_CGSMODELRESOURCETYPE_FILE, 261);

                if (lpMesh->mu8InstanceCount != 0)
                {
                    lbAnyInstanced = true;
                    break;
                }
            }
        }

        if (lbAnyInstanced)
        {
            // mu8Flags |= E_FLAG_MODEL_USES_INSTANCE_SHADER   (`lbz/ori 1/stb` @0x828A7CF4)
            *reinterpret_cast<u8*>(lBase + 17) |= 1u;   // serialised blob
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
