#include "GameShared/GameClasses/Graphics/Resources/CgsShaderTechniqueResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Graphics/CgsShaderTechnique.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsTextureScopeTable.h"
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"          // ShaderConstantsInternal/External::FixUp
#include "GameShared/GameClasses/Graphics/CgsShaderConstantHashTable.h"  // CgsGraphics::ShaderConstantHashTable::FixUp
#include "rw/core/base/rwptr/ptrnative.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the FixUp body
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"  // renderengine::ProgramBuffer
#include <cstring>               // strstr (PostFixUp's profile classification)
#define CGS_ARTIST_CGSSHADERTECHNIQUERESOURCETYPE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Resources/CgsShaderTechniqueResourceType.cpp"
//   CgsResource::ShaderTechniqueResourceType::GetTypeID        @ 0x827E9C28
//   CgsResource::ShaderTechniqueResourceType::GetImportPointer @ 0x827E9D00
//   CgsResource::ShaderTechniqueResourceType::FixUp            @ 0x827EEB30
//   CgsResource::ShaderTechniqueResourceType::PostFixUp        @ 0x827EEBF0
//
// GetTypeID returns the shader-technique registry id (50). GetImportPointer publishes the
// two embedded shader-program imports (vertex @ offset 0, pixel @ offset 4) for the
// resource loader's import-pointer table. FixUp re-runs every nested constant block's
// relocation FixUp and rebases the technique's sampler table, all by the rw::Resource's
// load base.

// DecFIGS CgsShaderTechniqueResourceType.cpp:44-49. ARTIST PostFixUp
// 0x827EEC50 indexes this table. Each address is an image {pointer, code} record.
struct ShaderTechniqueSortHint
{
    const char* lpacShaderName;
    u32 luPriority;
};

ShaderTechniqueSortHint gaShaderTechniqueSortHintArray[8] =
{
    { "Vehicle_Opaque_PaintGloss_Textured", 0u },         // 0x82F30F78
    { "Vehicle_Opaque_PaintGloss_Textured_Traffic", 0u }, // 0x82F30F80
    { "Vehicle_Opaque_Chrome_Damaged", 0u },             // 0x82F30F88
    { "Vehicle_Opaque", 1u },                            // 0x82F30F90
    { "Vehicle_Livery_Alpha_CarGuts", 2u },               // 0x82F30F98
    { "Vehicle_Greyscale_Window", 4u },                  // 0x82F30FA0
    { "Water_", 5u },                                    // 0x82F30FA8
    { "*", 3u },                                         // 0x82F30FB0
};

namespace CgsResource
{

    // Shader-technique handler's registry id. X360 0x827E9C28 returns the literal 50.
    static const uint32_t KU_SHADER_TECHNIQUE_RESOURCE_TYPE_ID = 50;
}

namespace CgsResource
{

    // --- GetTypeID @ 0x827E9C28 -------------------------------------------------------
    // Trivial constant return (X360: `li r3, 50; blr`).
    uint32_t ShaderTechniqueResourceType::GetTypeID() const
    {
        return KU_SHADER_TECHNIQUE_RESOURCE_TYPE_ID;
    }

    // DecFIGS CgsShaderTechniqueResourceType.cpp:205 (PS3 lines :212..:224), ARTIST 0x827F7A68. The hash table is
    // PS3 :220, the samplers :222, the name's length :224; ARTIST's compiler turns the sum round (0x827F7B40 first).
    ResourceDescriptor ShaderTechniqueResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        uint32_t luSize = 160u;   // ARTIST 0x827F7A94 / 0x827F7AF0
        CgsGraphics::ShaderTechnique* lpShaderTechnique =
            static_cast<CgsGraphics::ShaderTechnique*>(const_cast<void*>(lpResource));

        luSize += GetShaderConstantInternalSerialisedResourceDescriptorSize(&lpShaderTechnique->mInternalVertexShaderConstants, luSize);
        luSize += GetShaderConstantExternalSerialisedResourceDescriptorSize(&lpShaderTechnique->GetExternalGlobalVertexShaderConstants());
        luSize += GetShaderConstantExternalSerialisedResourceDescriptorSize(&lpShaderTechnique->GetExternalObjectVertexShaderConstants());

        luSize += GetShaderConstantInternalSerialisedResourceDescriptorSize(&lpShaderTechnique->mInternalPixelShaderConstants, luSize);
        luSize += GetShaderConstantExternalSerialisedResourceDescriptorSize(&lpShaderTechnique->GetExternalGlobalPixelShaderConstants());
        luSize += GetShaderConstantExternalSerialisedResourceDescriptorSize(&lpShaderTechnique->GetExternalObjectPixelShaderConstants());
        luSize += GetConstantHashTableSerialisedResourceDescriptorSize(lpShaderTechnique->GetConstantHashTable());
        luSize += GetShaderSamplersSerialisedResourceDescriptorSize(lpShaderTechnique);
        luSize += static_cast<uint32_t>(std::strlen(lpShaderTechnique->mpacName)) + 1u;

        return ResourceDescriptor(luSize, 16u);
    }

    // ARTIST 827E9C30 sizes the relocated sampler records and each aligned name.
    uint32_t ShaderTechniqueResourceType::GetShaderSamplersSerialisedResourceDescriptorSize(
        CgsGraphics::ShaderTechnique* lpTechnique) const
    {
        const s8 liCount = lpTechnique->miNumSamplers;
        u32 luTotalSize = liCount * sizeof(CgsGraphics::ShaderSampler);
        if (liCount > 0)
        {
            s8 liIndex = 0;
            const CgsGraphics::ShaderSampler* lpSamplers = lpTechnique->mpaSamplers;
            do
            {
                const u32 luLength = static_cast<u32>(std::strlen(lpSamplers[liIndex].mpacName));
                ++liIndex;
                luTotalSize += (luLength + 4u) & ~3u;
            } while (liIndex < liCount);
        }
        return luTotalSize;
    }

    // DecFIGS CgsShaderTechniqueResourceType.cpp:249 (PS3 lines :256..:277). ARTIST expands it at 0x827F7A80..0x827F7AC4 and
    // 0x827F7AF4..0x827F7B3C: each instance's data takes whole 16-byte lines, measured from the size counted so far.
    // ARTIST holds no out-of-line copy and the XDK keeps it out of line under plain `inline`: __forceinline.
    __forceinline uint32_t ShaderTechniqueResourceType::GetShaderConstantInternalSerialisedResourceDescriptorSize(
        ShaderConstantsInternal* lpShaderConstants, uint32_t luCurrentSize) const
    {
        uint32_t luIndex;
        uint32_t luTotalSize = lpShaderConstants->muNumConstantsInstances * 8u;
        if (lpShaderConstants->muNumConstantsInstances != 0)
        {
            uint32_t lu32AlignedSize;
            uint32_t lu32AlignedOffset = (luTotalSize + luCurrentSize + 15u) & ~15u;
            luTotalSize = lu32AlignedOffset - luCurrentSize;
            for (luIndex = 0; luIndex < lpShaderConstants->muNumConstantsInstances; ++luIndex)
            {
                lu32AlignedSize = (lpShaderConstants->mpauConstantsInstanceSize[luIndex] * 16u + 15u) & ~15u;
                luTotalSize += lu32AlignedSize;
            }
        }
        luTotalSize += lpShaderConstants->muNumConstantsInstances * 8u;
        return luTotalSize;
    }

    // ARTIST 827E9C98 sizes the external constant records and aligned names.
    uint32_t ShaderTechniqueResourceType::GetShaderConstantExternalSerialisedResourceDescriptorSize(
        const ShaderConstantsExternal* lpBlock) const
    {
        const u32 luNumConstants = lpBlock->muNumConstantsInstances;
        u32 luTotalSize = 8u * luNumConstants;
        if (luNumConstants)
        {
            const char* const* lppNames = lpBlock->mppacNames;
            u32 luRemaining = luNumConstants;
            do
            {
                const u32 luLength = static_cast<u32>(std::strlen(*lppNames));
                --luRemaining;
                ++lppNames;
                luTotalSize += (luLength + 4u) & ~3u;
            } while (luRemaining);
        }
        return 4u * luNumConstants + luTotalSize;
    }

    // --- GetImportPointer @ 0x827E9D00 ------------------------------------------------
    // The serialised shader-technique blob begins with two embedded shader-program
    // pointers: the vertex shader at word 0 (byte offset 0) and the pixel shader at word 1
    // (byte offset 4). The loader walks GetImportCount(==2) and asks for each import's
    // (offset, value) pair so it can register / relocate them. Index 0 -> {offset 0,
    // value = *(blob+0)}; index 1 -> {offset 4, value = *(blob+4)}. Any other index is
    // ignored (the X360 falls through with the out-params untouched).
    //
    // Raw-offset access on lpResource is the DOCUMENTED exception: this is the serialised
    // rw resource blob (a flat streamed image), not a C++ object with a recovered layout.
    void ShaderTechniqueResourceType::GetImportPointer(const void* lpResource, uint32_t luIndex,
                                                       uint32_t* lpuOffset, const void** lppValue) const
    {
        const uint32_t* lpuBlob = static_cast<const uint32_t*>(lpResource);
        if (luIndex == 0)
        {
            *lpuOffset = 0;                                                  // vertex shader at byte offset 0
            *lppValue  = reinterpret_cast<const void*>(lpuBlob[0]);
        }
        else if (luIndex == 1)
        {
            *lpuOffset = 4;                                                  // pixel shader at byte offset 4
            *lppValue  = reinterpret_cast<const void*>(lpuBlob[1]);
        }
    }

    // DecFIGS CgsShaderTechniqueResourceType.cpp:601-615 names the technique, base data and signed index.
    // ARTIST 0x827EEB4C-0x827EEB7C fixes the seven embedded blocks before rebasing the sampler array and names.
    void ShaderTechniqueResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        CgsGraphics::ShaderTechnique* lpShaderTechnique = static_cast<CgsGraphics::ShaderTechnique*>(lpResource);
        u8* lpBaseData = static_cast<u8*>(lBaseResource.GetMemoryResource());

        lpShaderTechnique->mInternalVertexShaderConstants.FixUp(lpBaseData);
        lpShaderTechnique->mExternalObjectVertexShaderConstants.FixUp(lpBaseData);
        lpShaderTechnique->mExternalGlobalVertexShaderConstants.FixUp(lpBaseData);
        lpShaderTechnique->mInternalPixelShaderConstants.FixUp(lpBaseData);
        lpShaderTechnique->mExternalObjectPixelShaderConstants.FixUp(lpBaseData);
        lpShaderTechnique->mExternalGlobalPixelShaderConstants.FixUp(lpBaseData);
        lpShaderTechnique->mShaderConstantHashTable.FixUp(lpBaseData);

        lpShaderTechnique->mpaSamplers = rw::RwPtrAddBasePtr(lpShaderTechnique->mpaSamplers, lpBaseData);
        for (s8 liI = 0; liI < lpShaderTechnique->miNumSamplers; ++liI)
        {
            lpShaderTechnique->mpaSamplers[liI].mpacName =
                rw::RwPtrAddBasePtr(lpShaderTechnique->mpaSamplers[liI].mpacName, lpBaseData);
        }
        lpShaderTechnique->mpacName = rw::RwPtrAddBasePtr(lpShaderTechnique->mpacName, lpBaseData);
    }

    // ARTIST 0x827EECB8-0x827EECE8 materializes both validation predicates as bytes (`clrlwi`). DWARF declares
    // lbIsValidInstanceShader / lbIsValidNonInstancedShader as plain `bool` (CgsShaderTechniqueResourceType.cpp:675 / :679,
    // no const), and a `const bool` lets the XDK elide that conversion.
    void ShaderTechniqueResourceType::PostFixUp(void* lpResource, const rw::Resource& /*lBaseResource*/) const
    {
        CgsGraphics::ShaderTechnique* lpShaderTechnique =
            static_cast<CgsGraphics::ShaderTechnique*>(lpResource);

        const renderengine::ProgramBuffer* lpVertexProgramBuffer = lpShaderTechnique->GetVertexProgramBuffer();
        const renderengine::ProgramBuffer* lpPixelProgramBuffer = lpShaderTechnique->GetPixelProgramBuffer();
        if (lpVertexProgramBuffer != 0)
        {
            lpShaderTechnique->mExternalObjectVertexShaderConstants.FixUp(lpVertexProgramBuffer);
            lpShaderTechnique->mExternalGlobalVertexShaderConstants.FixUp(lpVertexProgramBuffer);
        }
        if (lpPixelProgramBuffer != 0)
        {
            lpShaderTechnique->mExternalObjectPixelShaderConstants.FixUp(lpPixelProgramBuffer);
            lpShaderTechnique->mExternalGlobalPixelShaderConstants.FixUp(lpPixelProgramBuffer);
        }

        const u32 luHintCount = sizeof(gaShaderTechniqueSortHintArray) / sizeof(gaShaderTechniqueSortHintArray[0]);
        u32 luShaderPriority = gaShaderTechniqueSortHintArray[luHintCount - 1].luPriority;
        for (u32 luShaderPriorityHint = 0; luShaderPriorityHint < luHintCount; ++luShaderPriorityHint)
        {
            if (std::strstr(lpShaderTechnique->mpacName, gaShaderTechniqueSortHintArray[luShaderPriorityHint].lpacShaderName))
            {
                luShaderPriority = gaShaderTechniqueSortHintArray[luShaderPriorityHint].luPriority;
                break;
            }
        }
        lpShaderTechnique->mpacName[0] = static_cast<char>(luShaderPriority + '0');

        // ARTIST compares the vertex object constant indices at 0x827EECB4,
        // 0x827EECD8 and 0x827EED00 (instancing, world, world-view-projection).
        bool lbIsValidInstanceShader =
            lpShaderTechnique->mExternalObjectVertexShaderConstants.GetNumConstantInstances() >= 1u &&
            lpShaderTechnique->mExternalObjectVertexShaderConstants.mppaConstantsInstanceData[0] == 6u;
        bool lbIsValidNonInstancedShader =
            lpShaderTechnique->mExternalObjectVertexShaderConstants.GetNumConstantInstances() >= 1u &&
            lpShaderTechnique->mExternalObjectVertexShaderConstants.mppaConstantsInstanceData[0] == 0u;

        bool lbHasWorldViewProjectionMatrix = false;
        for (u32 luIndex = 0;
             luIndex < lpShaderTechnique->mExternalObjectVertexShaderConstants.GetNumConstantInstances();
             ++luIndex)
        {
            if (lpShaderTechnique->mExternalObjectVertexShaderConstants.mppaConstantsInstanceData[luIndex] == 4u)
            {
                lbHasWorldViewProjectionMatrix = true;
            }
        }

        CGS_ASSERT_STREAM_AT(lbIsValidInstanceShader || lbIsValidNonInstancedShader,
            "Warning: shader technique does not have WORLD or INSTANCING_MATRIX_ARRAY (required) as first constant: "
                << lpShaderTechnique->GetName(),
            CGS_ARTIST_CGSSHADERTECHNIQUERESOURCETYPE_FILE, 695);
        CGS_ASSERT_STREAM_AT(!lbHasWorldViewProjectionMatrix,
            "Warning: shader technique has WORLD_VIEW_PROJECTION (unsupported) as first constant: \n"
                << lpShaderTechnique->GetName(),
            CGS_ARTIST_CGSSHADERTECHNIQUERESOURCETYPE_FILE, 700);
    }

    // --- GetConstantHashTableSerialisedResourceDescriptorSize @ 0x827E9D38 ------------
    // Size of the serialised constant-hash-table sub-block. The hash table's word @ +8 is the
    // entry count and word @ +4 is the array of NUL-terminated key-name char*'s. The serialised
    // size is 4*count (the returned base term, X360 r6) plus a running total also seeded at
    // 4*count (X360 r8) that adds, per entry, the name length rounded up to a 4-byte boundary
    // INCLUDING the terminator: (strlen + 4) & ~3. Net result = 8*count + Sum((strlen(key)+4)&~3).
    // Raw-offset access is the DOCUMENTED serialised-blob exception.
    uint32_t ShaderTechniqueResourceType::GetConstantHashTableSerialisedResourceDescriptorSize(
        const CgsGraphics::ShaderConstantHashTable* lpHashTable) const
    {
        // SERIALISED-BLOB walk: the hash table is three u32 slots (+0 keys, +4 names, +8 count)
        // -- the same console word view CgsShaderConstantHashTable.cpp's banner documents, NOT
        // the host-width members. The name ARRAY is therefore also u32 slots.
        // Locals are DWARF's luTotalSize / luI (CgsShaderTechniqueResourceType.cpp:730/:732); ARTIST 0x827E9D4C
        // loads the names pointer inside the loop and 0x827E9D68-0x827E9D80 is an inlined strlen.
        const u32* const lpaWords = reinterpret_cast<const u32*>(lpHashTable);
        u32 luTotalSize = 4u * lpaWords[2];   // serialised blob: count @+8
        for (u32 luI = 0; luI < lpaWords[2]; ++luI)
        {
            luTotalSize += (static_cast<u32>(std::strlen(reinterpret_cast<const char*>(static_cast<uintptr_t>(
                reinterpret_cast<const u32*>(static_cast<uintptr_t>(lpaWords[1]))[luI])))) + 4u) & 0xFFFFFFFCu;   // names @+4; round up incl. NUL
        }
        return 4u * lpaWords[2] + luTotalSize;
    }
}
