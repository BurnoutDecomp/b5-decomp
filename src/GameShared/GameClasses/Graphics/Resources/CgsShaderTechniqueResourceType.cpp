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

    // --- GetTypeID @ 0x827E9C28 -------------------------------------------------------
    // Trivial constant return (X360: `li r3, 50; blr`).
    uint32_t ShaderTechniqueResourceType::GetTypeID() const
    {
        return KU_SHADER_TECHNIQUE_RESOURCE_TYPE_ID;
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
        const u32* const lpaWords = reinterpret_cast<const u32*>(lpHashTable);
        u32 luCount = lpaWords[2];                                    // serialised blob: count @+8
        const u32 luBase  = 4u * luCount;   // X360 r6 (returned base term)
        u32       luTotal = 4u * luCount;   // X360 r8 (running total, seeded identically)
        if (luCount)
        {
            const u32* lpaNames =
                reinterpret_cast<const u32*>(static_cast<uintptr_t>(lpaWords[1]));  // serialised blob: names @+4
            do
            {
                const char* lpName =
                    reinterpret_cast<const char*>(static_cast<uintptr_t>(*lpaNames++));
                const char* lpScan = lpName;
                while (*lpScan++)
                    ;
                const u32 luLen = static_cast<u32>(lpScan - lpName - 1);   // strlen
                --luCount;
                luTotal += (luLen + 4u) & 0xFFFFFFFCu;                     // round up incl. NUL
            } while (luCount);
        }
        return luBase + luTotal;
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

    // --- GetSerialisedResourceDescriptor @ 0x827F7A68 ---------------------------------
    // Compute the whole-resource serialised size of one shader technique and package it as a
    // five-entry rw::BaseResourceDescriptors<5>. The technique blob embeds, at fixed byte
    // offsets, two engine-internal constant blocks (+8, +60), four external constant blocks
    // (+28, +44, +80, +96), one constant hash table (+128), the sampler table (base @ +0), and
    // the technique name string (ptr @ +148). Slot 0 of the descriptor is {size, alignment 16};
    // slots 1..4 are the identity {0, 1}. Raw-offset access is the DOCUMENTED serialised-blob
    // exception.
    ResourceDescriptor ShaderTechniqueResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const u8* const lpBlob = static_cast<const u8*>(lpResource);

        // --- first internal-constant block @ +8 (count @ +8, ptr @ +12) --------------------
        u32 luCount0 = *reinterpret_cast<const u32*>(lpBlob + 8);
        const u32 luFixed0 = 8u * luCount0;      // X360 v7 (r27, contributes via luPrefix)
        u32 luBlock0 = 8u * luCount0;            // X360 v8 (r28, running per-entry size)
        if (luCount0)
        {
            luBlock0 = ((luBlock0 + 175u) & 0xFFFFFFF0u) - 160u;
            const u32* lpuElems = *reinterpret_cast<const u32* const*>(lpBlob + 12);
            do
            {
                --luCount0;
                const u32 luElem = 16u * *lpuElems++;
                luBlock0 += (luElem + 15u) & 0xFFFFFFF0u;
            } while (luCount0);
        }

        // --- external-constant blocks @ +44 and +28 ---------------------------------------
        const u32 luExtA = GetShaderConstantExternalSerialisedResourceDescriptorSize(
                               reinterpret_cast<const ShaderConstantsExternal*>(lpBlob + 44));
        const u32 luExtB = GetShaderConstantExternalSerialisedResourceDescriptorSize(
                               reinterpret_cast<const ShaderConstantsExternal*>(lpBlob + 28));

        // Accumulated prefix size (X360 v12/r24): the two external blocks + the two block-0
        // terms + a fixed 160-byte header block.
        const u32 luPrefix = luExtA + luExtB + luFixed0 + luBlock0 + 160u;

        // --- second internal-constant block @ +60 (count @ +60, ptr @ +64) ----------------
        u32 luCount1 = *reinterpret_cast<const u32*>(lpBlob + 60);
        const u32 luFixed1 = 8u * luCount1;      // X360 v14/r25
        u32 luBlock1 = 8u * luCount1;            // X360 v15
        if (luCount1)
        {
            luBlock1 = ((luBlock1 + luPrefix + 15u) & 0xFFFFFFF0u) - luPrefix;
            const u32* lpuElems = *reinterpret_cast<const u32* const*>(lpBlob + 64);
            do
            {
                --luCount1;
                const u32 luElem = 16u * *lpuElems++;
                luBlock1 += (luElem + 15u) & 0xFFFFFFF0u;
            } while (luCount1);
        }

        // --- technique name string @ +148 : plain strlen (X360 v20/r27) -------------------
        const char* lpName = *reinterpret_cast<const char* const*>(lpBlob + 148);
        const char* lpScan = lpName;
        while (*lpScan++)
            ;
        const u32 luNameLen = static_cast<u32>(lpScan - lpName - 1);

        // --- hash table @ +128 and the two remaining external blocks @ +96 / +80 ----------
        const u32 luHash = GetConstantHashTableSerialisedResourceDescriptorSize(
                               reinterpret_cast<const CgsGraphics::ShaderConstantHashTable*>(lpBlob + 128));
        const u32 luExtC = GetShaderConstantExternalSerialisedResourceDescriptorSize(
                               reinterpret_cast<const ShaderConstantsExternal*>(lpBlob + 96));
        const u32 luHashPlusC = luHash + luExtC;                                 // X360 v22 (r26)
        const u32 luExtD = GetShaderConstantExternalSerialisedResourceDescriptorSize(
                               reinterpret_cast<const ShaderConstantsExternal*>(lpBlob + 80)); // X360 v23
        const u32 luTail = luHashPlusC + luExtD;   // X360 r5 (also passed to the sampler sizer)

        // --- sampler table @ +0 -----------------------------------------------------------
        // The X360 passes luTail as a third argument here, but the sampler sizer ignores it;
        // its value is still folded into the total below.
        const u32 luSamplers = GetShaderSamplersSerialisedResourceDescriptorSize(
                                   reinterpret_cast<CgsGraphics::ShaderTechnique*>(const_cast<u8*>(lpBlob)));

        const u32 luSize = luTail + luSamplers + luFixed1 + luNameLen + luBlock1 + luPrefix + 1u;

        ResourceDescriptor lDescriptor;
        u32* lpData = reinterpret_cast<u32*>(&lDescriptor);
        lpData[0] = luSize;  lpData[1] = 16u;   // slot0: {whole-resource size, align 16}
        lpData[2] = 0u;  lpData[3] = 1u;
        lpData[4] = 0u;  lpData[5] = 1u;
        lpData[6] = 0u;  lpData[7] = 1u;
        lpData[8] = 0u;  lpData[9] = 1u;
        return lDescriptor;
    }
}
