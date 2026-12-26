#include "GameShared/GameClasses/RenderWare/PS3/materialstates/CgsRwShaderParameterResourceTypePS3.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Graphics/Dispatch/parameter.h"
#include <cstring>
#include <new>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::RwShaderParameterResourceType::FixDown  @ 0x828A8C30
//   CgsResource::RwShaderParameterResourceType::FixUp    @ 0x828A8C98
//   CgsResource::RwShaderParameterResourceType::GetTypeID@ 0x82876410
//
// FixUp/FixDown relocate a serialised shader-parameter resource by the delta (the
// rw::Resource's load base). The resource holds two relocatable pointers at +0/+4;
// the first points to a header { u32 muCount; u32; void* mpParams } whose mpParams
// is a packed array of muCount 28-byte entries (starting 4 bytes in) with relocatable
// words at +0/+8. FixUp relocates the header/pointers then walks the entries; FixDown
// walks the entries then relocates the pointers. Serialised blob -> offset access.

namespace CgsResource
{
    static const uint32_t KU_RW_SHADER_PARAMETER_RESOURCE_TYPE_ID = 20;

    uint32_t RwShaderParameterResourceType::GetTypeID() const
    {
        return KU_RW_SHADER_PARAMETER_RESOURCE_TYPE_ID;
    }

    // DWARF cpp:45: gives this file the block's protected members (only the accessor a recovered body calls).
    struct ShaderParams : public Shader::ParameterBlock
    {
        Shader::ParameterSemanticBlock* GetSemanticBlock() { return mpSemanticBlock; }   // cpp:47
    };

    // @ 0x828A8AE8 (DWARF cpp:132, locals :134 to :155). ARTIST adds the semantic's name size to both totals (it reads
    // lpSemanticNameSize back at 0x828A8BEC for the second one) and never frees the two arrays.
    ResourceDescriptor RwShaderParameterResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        ShaderParams* lpShaderParams = static_cast<ShaderParams*>(const_cast<void*>(lpResource));
        Shader::ParameterSemanticBlock* lpSemanticBlock = lpShaderParams->GetSemanticBlock();

        Shader::ParameterBlock::Parameters lParameters;
        lParameters.pSemanticBlock = lpSemanticBlock;
        ResourceDescriptor lSerialisedDescriptor = Shader::ParameterBlock::GetResourceDescriptor(lParameters);

        Shader::ParameterSemanticBlock::Parameters lSemParameters;
        lSemParameters.count = lpSemanticBlock->GetCount();
        lSemParameters.dataSize = lpSemanticBlock->GetDataSize();
        const Shader::ParameterSemantic* const lpSemanticParams = lpSemanticBlock->GetSemantics();

        unsigned int* lpSemanticNameSize = new unsigned int[lSemParameters.count];
        unsigned int* lpSemanticNameSpaceSize = new unsigned int[lSemParameters.count];
        uint32_t lSemanticNameTotal = 0;
        uint32_t lSemanticNameSpaceTotal = 0;
        for (uint32_t i = 0; i < lSemParameters.count; ++i)
        {
            lpSemanticNameSize[i] = static_cast<unsigned int>(std::strlen(lpSemanticParams[i].m_Semantic)) + 1;
            lSemanticNameTotal += lpSemanticNameSize[i];
            lpSemanticNameSpaceSize[i] = static_cast<unsigned int>(std::strlen(lpSemanticParams[i].m_Namespace)) + 1;
            lSemanticNameSpaceTotal += lpSemanticNameSize[i];
        }

        lSemParameters.semanticNameTotal = lSemanticNameTotal;
        lSemParameters.semanticNameSize = lpSemanticNameSize;
        lSemParameters.namespaceNameTotal = lSemanticNameSpaceTotal;
        lSemParameters.namespaceNameSize = lpSemanticNameSpaceSize;
        lSerialisedDescriptor += Shader::ParameterSemanticBlock::GetResourceDescriptor(lSemParameters);
        return lSerialisedDescriptor;
    }

    void RwShaderParameterResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        const int liDelta = static_cast<int>(CgsResource::GetLoadBase(lrResource));
        uintptr_t lBase = reinterpret_cast<uintptr_t>(lpResource);

        uintptr_t lHeader = *reinterpret_cast<u32*>(lBase + 0);
        *reinterpret_cast<u32*>(lBase + 4) -= liDelta;

        u32       luCount = *reinterpret_cast<u32*>(lHeader + 0);
        uintptr_t lParams = *reinterpret_cast<u32*>(lHeader + 8);

        if (*reinterpret_cast<u32*>(lHeader + 0))
        {
            uintptr_t lEntry = lParams + 4;
            do
            {
                --luCount;
                *reinterpret_cast<u32*>(lEntry + 8) -= liDelta;
                *reinterpret_cast<u32*>(lEntry + 0) -= liDelta;
                lEntry += 28;
            } while (luCount);
        }

        *reinterpret_cast<u32*>(lHeader + 8) = static_cast<u32>(lParams - liDelta);
        *reinterpret_cast<u32*>(lBase + 0)   = static_cast<u32>(lHeader - liDelta);
    }

    void RwShaderParameterResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        const int liDelta = static_cast<int>(CgsResource::GetLoadBase(lrResource));
        uintptr_t lBase = reinterpret_cast<uintptr_t>(lpResource);

        uintptr_t lHeader = *reinterpret_cast<u32*>(lBase + 0) + liDelta;
        u32 luField4 = *reinterpret_cast<u32*>(lBase + 4) + liDelta;
        *reinterpret_cast<u32*>(lBase + 0) = static_cast<u32>(lHeader);
        *reinterpret_cast<u32*>(lBase + 4) = luField4;

        const uintptr_t lParams = *reinterpret_cast<u32*>(lHeader + 8) + liDelta;
        u32 luCount = *reinterpret_cast<u32*>(lHeader + 0);
        *reinterpret_cast<u32*>(lHeader + 8) = static_cast<u32>(lParams);

        if (luCount)
        {
            uintptr_t lEntry = lParams + 4;
            do
            {
                --luCount;
                *reinterpret_cast<u32*>(lEntry + 8) += liDelta;
                *reinterpret_cast<u32*>(lEntry + 0) += liDelta;
                lEntry += 28;
            } while (luCount);
        }
    }
}
