#include "GameShared/GameClasses/RenderWare/cross/CgsMaterialResourceType.h"
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialAnimation.h"   // ARTIST: its name hash is the unit's second start-up constant (0x82CD2F6C)
#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"          // MaterialAssembly::FixupAnimatedMaterial
#include "GameShared/GameClasses/Graphics/CgsShaderConstantHashTable.h"   // ShaderConstantHashTable::GetName
#include "GameShared/GameClasses/Graphics/CgsShaderTechnique.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsTextureScopeTable.h"   // Sampler / TextureScopeTable
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h" // ProgramBuffer::GetVariableHandleByName
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>
#include "rw/rwcore_structs.h"   // rw::Resource complete for the body
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr
#define CGS_ARTIST_CGSMATERIALRESOURCETYPE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsMaterialResourceType.cpp"

namespace CgsResource
{
    // E_RESOURCETYPE_MATERIAL (CgsResourceTypeIds.h); see the header note.
    static const uint32_t KU_MATERIAL_RESOURCE_TYPE_ID = 0x1;

    uint32_t MaterialResourceType::GetTypeID() const
    {
        return KU_MATERIAL_RESOURCE_TYPE_ID;
    }

    // DWARF cpp:130 (locals :132, :133, :142, :143): one stage's constant block, laid out after luCurrentSize bytes: the
    // header with a size and a data pointer per instance, the 16-byte aligned values, the name hashes and the handles.
    uint32_t MaterialResourceType::GetShaderConstantSerialisedResourceDescriptorSize(ShaderConstantsInternal* lpShaderConstants,
                                                                                    uint32_t luCurrentSize) const
    {
        uint32_t lIndex;
        uint32_t lTotalSize;

        lTotalSize = sizeof(ShaderConstantsInternal) + lpShaderConstants->muNumConstantsInstances * 8;

        if (lpShaderConstants->muNumConstantsInstances > 0)
        {
            uint32_t lu32AlignedSize;
            uint32_t lu32AlignedOffset;

            lu32AlignedSize = (lTotalSize + luCurrentSize + 15) & ~15u;
            lu32AlignedOffset = lu32AlignedSize - lTotalSize - luCurrentSize;
            lTotalSize += lu32AlignedOffset;
            for (lIndex = 0; lIndex < lpShaderConstants->muNumConstantsInstances; ++lIndex)
            {
                lTotalSize += (lpShaderConstants->mpauConstantsInstanceSize[lIndex] * 16 + 15) & ~15u;
            }
        }

        lTotalSize += lpShaderConstants->muNumConstantsInstances * 4;
        lTotalSize += lpShaderConstants->muNumConstantsInstances * 4;
        return lTotalSize;
    }

    // DWARF cpp:164 (local :166).
    uint32_t MaterialResourceType::GetCPUShaderConstantsSerialisedResourceDescriptorSize(ShaderConstantsCPU* lpShaderConstants,
                                                                                        uint32_t luCurrentSize) const
    {
        uint32_t lTotalSize = 0;
        if (lpShaderConstants != 0 && lpShaderConstants->ShouldSerialise())
        {
            lTotalSize = lpShaderConstants->GetSizeOf(luCurrentSize);
        }
        return lTotalSize;
    }

    // @ 0x828A9230 (DWARF cpp:97, locals :99..:101, :108, :122): the assembly with its technique table and samplers, the
    // samplers' names, then the constant blocks.
    ResourceDescriptor MaterialResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        uint32_t luCurrSize;
        uint32_t luShaderConstantsTotal;
        CgsGraphics::MaterialAssembly* lpMaterial = static_cast<CgsGraphics::MaterialAssembly*>(const_cast<void*>(lpResource));

        luCurrSize = sizeof(CgsGraphics::MaterialAssembly) + lpMaterial->mu8NumMaterials * sizeof(CgsGraphics::MaterialTechnique*);

        int8_t lIndex;
        for (lIndex = 0; lIndex < lpMaterial->mi8NumSamplers; ++lIndex)
        {
            luCurrSize += (static_cast<uint32_t>(std::strlen(lpMaterial->mpaSamplers[lIndex].purpose)) + 4) & ~3u;
        }
        luCurrSize += lpMaterial->mi8NumSamplers * sizeof(CgsGraphics::Sampler);

        luShaderConstantsTotal = GetShaderConstantSerialisedResourceDescriptorSize(lpMaterial->mpVertexShaderConstants, luCurrSize);
        luShaderConstantsTotal += GetShaderConstantSerialisedResourceDescriptorSize(lpMaterial->mpPixelShaderConstants, luCurrSize + luShaderConstantsTotal);
        luShaderConstantsTotal += GetCPUShaderConstantsSerialisedResourceDescriptorSize(lpMaterial->mpCPUShaderConstants, luCurrSize + luShaderConstantsTotal);

        ResourceDescriptor lResourceDescriptior(luCurrSize + luShaderConstantsTotal, 16);
        return lResourceDescriptior;
    }

    // FixUp @ 0x828A8280 (DWARF cpp:686, locals lIndex :688, lpMaterial :689, lpBaseData :690): relocate the assembly's
    // technique table, constant blocks and samplers, and look up each sampler's purpose by name in the texture-purpose
    // registry (0x83011A78).
    void MaterialResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        u8 lIndex;
        CgsGraphics::MaterialAssembly* lpMaterial = static_cast<CgsGraphics::MaterialAssembly*>(lpResource);
        u8* lpBaseData = static_cast<u8*>(lBaseResource.GetMemoryResource());

        lpMaterial->mappMaterials = rw::RwPtrAddBasePtr(lpMaterial->mappMaterials, lpBaseData);

        lpMaterial->mpVertexShaderConstants = rw::RwPtrAddBasePtr(lpMaterial->mpVertexShaderConstants, lpBaseData);
        lpMaterial->mpVertexShaderConstants->FixUp(lpBaseData);

        lpMaterial->mpPixelShaderConstants = rw::RwPtrAddBasePtr(lpMaterial->mpPixelShaderConstants, lpBaseData);
        lpMaterial->mpPixelShaderConstants->FixUp(lpBaseData);

        if (lpMaterial->mpCPUShaderConstants != 0)
        {
            lpMaterial->mpCPUShaderConstants = rw::RwPtrAddBasePtr(lpMaterial->mpCPUShaderConstants, lpBaseData);
            lpMaterial->mpCPUShaderConstants->FixUp(lpBaseData);
        }

        lpMaterial->mpaSamplers = rw::RwPtrAddBasePtr(lpMaterial->mpaSamplers, lpBaseData);
        for (lIndex = 0; lIndex < lpMaterial->mi8NumSamplers; ++lIndex)
        {
            lpMaterial->mpaSamplers[lIndex].purpose = rw::RwPtrAddBasePtr(lpMaterial->mpaSamplers[lIndex].purpose, lpBaseData);
            lpMaterial->mpaSamplers[lIndex].ePurpose = CgsGraphics::gTextureScopeTable.GetTexturePurpose(lpMaterial->mpaSamplers[lIndex].purpose);
        }
    }

    // PostFixUpShaderConstants @ 0x828A77E8 (DWARF cpp:769, locals :771..:778, :782, :783, :806): for each technique, bind
    // one stage's internal constants (false: vertex, true: pixel) to the program's registers and to the material's values.
    void MaterialResourceType::PostFixUpShaderConstants(void* lpResource, ShaderConstantsInternal* /*lpShaderConstants*/,
                                                        bool lbVertexOrPixel) const
    {
        u8 luIndex;
        u8 luIndex2;
        u8 luIndex3;
        u8 luNumShaderConstants;
        u32 luShaderConstantHash;
        const renderengine::ProgramBuffer* lpProgramBuffer;
        renderengine::ProgramVariableHandle lTempProgramVariableHandle;
        CgsGraphics::MaterialAssembly* lpMaterial = static_cast<CgsGraphics::MaterialAssembly*>(lpResource);

        for (luIndex = 0; luIndex < lpMaterial->mu8NumMaterials; ++luIndex)
        {
            CgsGraphics::MaterialTechnique* lpMaterialTechnique = lpMaterial->mappMaterials[luIndex];
            CgsGraphics::ShaderTechnique* lpShaderTechnique = lpMaterialTechnique->mpShaderTechnique;

            if (!lbVertexOrPixel)
            {
                luNumShaderConstants = static_cast<u8>(lpShaderTechnique->mInternalVertexShaderConstants.muNumConstantsInstances);
                lpMaterialTechnique->mi8NumVertexShaderInternalConstants = luNumShaderConstants;
                lpProgramBuffer = lpShaderTechnique->GetVertexProgramBuffer();
            }
            else
            {
                luNumShaderConstants = static_cast<u8>(lpShaderTechnique->mInternalPixelShaderConstants.muNumConstantsInstances);
                lpMaterialTechnique->mi8NumPixelShaderInternalConstants = luNumShaderConstants;
                lpProgramBuffer = lpShaderTechnique->GetPixelProgramBuffer();
            }

            for (luIndex2 = 0; luIndex2 < luNumShaderConstants; ++luIndex2)
            {
                if (!lbVertexOrPixel)
                {
                    luShaderConstantHash = lpShaderTechnique->mInternalVertexShaderConstants.mpauNamesHash[luIndex2];
                }
                else
                {
                    luShaderConstantHash = lpShaderTechnique->mInternalPixelShaderConstants.mpauNamesHash[luIndex2];
                }

                const char* lpcConstantName = lpShaderTechnique->mShaderConstantHashTable.GetName(luShaderConstantHash);
                CGS_ASSERT_AT(lpcConstantName, "lpcConstantName", CGS_ARTIST_CGSMATERIALRESOURCETYPE_FILE, 808);

                if (renderengine::ProgramBuffer::GetVariableHandleByName(
                        reinterpret_cast<const renderengine::ProgramBufferData*>(lpProgramBuffer),
                        reinterpret_cast<const u8*>(lpcConstantName), &lTempProgramVariableHandle))
                {
                    if (!lbVertexOrPixel)
                    {
                        for (luIndex3 = 0; luIndex3 < lpMaterial->mpVertexShaderConstants->muNumConstantsInstances; ++luIndex3)
                        {
                            if (lpMaterial->mpVertexShaderConstants->mpauNamesHash[luIndex3] == luShaderConstantHash)
                            {
                                lpMaterialTechnique->mpaVertexShaderInternalConstantsHandles[luIndex2].muValueIndex = luIndex3;
                                break;
                            }
                        }
                        CGS_ASSERT_AT(luIndex3 < lpMaterial->mpVertexShaderConstants->muNumConstantsInstances,
                            "Tyring to postfixup a constant not present in the programbuffer", CGS_ARTIST_CGSMATERIALRESOURCETYPE_FILE, 822);
                        lpMaterialTechnique->mpaVertexShaderInternalConstantsHandles[luIndex2].muNumConstants = lTempProgramVariableHandle.mu8RegisterCount;
                        lpMaterialTechnique->mpaVertexShaderInternalConstantsHandles[luIndex2].muProgramIndex = lTempProgramVariableHandle.mu8RegisterIndex;
                    }
                    else
                    {
                        for (luIndex3 = 0; luIndex3 < lpMaterial->GetPixelShaderConstants()->muNumConstantsInstances; ++luIndex3)
                        {
                            if (lpMaterial->mpPixelShaderConstants->mpauNamesHash[luIndex3] == luShaderConstantHash)
                            {
                                lpMaterialTechnique->mpaPixelShaderInternalConstantsHandles[luIndex2].muValueIndex = luIndex3;
                                break;
                            }
                        }
                        CGS_ASSERT_AT(luIndex3 < lpMaterial->mpPixelShaderConstants->muNumConstantsInstances,
                            "Tyring to postfixup a constant not present in the programbuffer", CGS_ARTIST_CGSMATERIALRESOURCETYPE_FILE, 836);
                        lpMaterialTechnique->mpaPixelShaderInternalConstantsHandles[luIndex2].muNumConstants = lTempProgramVariableHandle.mu8RegisterCount;
                        lpMaterialTechnique->mpaPixelShaderInternalConstantsHandles[luIndex2].muProgramIndex = lTempProgramVariableHandle.mu8RegisterIndex;
                    }
                }
                else
                {
                    CGS_FAIL_AT("Tyring to postfixup a constant not present in the programbuffer", CGS_ARTIST_CGSMATERIALRESOURCETYPE_FILE, 843);
                }
            }
        }
    }

    // PostFixUp @ 0x828A83B8 (DWARF cpp:728, locals :730..:734): bind both stages' constants, set up the animated material,
    // then list for each technique the samplers its shader reads, and count the ones of a non-material scope apart.
    void MaterialResourceType::PostFixUp(void* lpResource, const rw::Resource& /*lrResource*/) const
    {
        CgsGraphics::MaterialAssembly* lpMaterial = static_cast<CgsGraphics::MaterialAssembly*>(lpResource);
        u8 luIndex;
        u8 liTextureIndex;
        s8 liTextureIndex2;

        PostFixUpShaderConstants(lpResource, lpMaterial->mpVertexShaderConstants, false);
        PostFixUpShaderConstants(lpResource, lpMaterial->mpPixelShaderConstants, true);
        lpMaterial->FixupAnimatedMaterial();

        for (luIndex = 0; luIndex < lpMaterial->mu8NumMaterials; ++luIndex)
        {
            lpMaterial->mappMaterials[luIndex]->mi8NumInternalSamplers = 0;
            lpMaterial->mappMaterials[luIndex]->mi8NumExternalSamplers = 0;
            for (liTextureIndex2 = 0; liTextureIndex2 < lpMaterial->mi8NumSamplers; ++liTextureIndex2)
            {
                for (liTextureIndex = 0; liTextureIndex < lpMaterial->mappMaterials[luIndex]->mpShaderTechnique->miNumSamplers; ++liTextureIndex)
                {
                    if (lpMaterial->mpaSamplers[liTextureIndex2].channel
                        == lpMaterial->mappMaterials[luIndex]->mpShaderTechnique->mpaSamplers[liTextureIndex].miChannel)
                    {
                        lpMaterial->mappMaterials[luIndex]->mpai8SamplersIndex[lpMaterial->mappMaterials[luIndex]->mi8NumInternalSamplers] = liTextureIndex2;
                        lpMaterial->mappMaterials[luIndex]->mi8NumInternalSamplers++;
                        if (lpMaterial->mpaSamplers[liTextureIndex2].scope != 0)
                        {
                            lpMaterial->mappMaterials[luIndex]->mi8NumExternalSamplers++;
                        }
                        break;
                    }
                }
            }
            lpMaterial->mappMaterials[luIndex]->mi8NumInternalSamplers -= lpMaterial->mappMaterials[luIndex]->mi8NumExternalSamplers;
        }
    }
}

#undef CGS_ARTIST_CGSMATERIALRESOURCETYPE_FILE
