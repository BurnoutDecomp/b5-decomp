#include "GameShared/GameClasses/RenderWare/cross/CgsMaterialTechniqueResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // the unresolved-import boot gate
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h"   // MaterialTechnique (the serialised record)
#include "GameShared/GameClasses/Graphics/CgsMaterialState.h"
#include "GameShared/GameClasses/Graphics/CgsShaderTechnique.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h" // renderengine::BlendState::GetParameters
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"          // ShaderConstantsExternal::HasShaderConstant
#define CGS_ARTIST_CGSMATERIALTECHNIQUERESOURCETYPE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsMaterialTechniqueResourceType.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::MaterialTechniqueResourceType::FixDown          @ 0x828A8740
//   CgsResource::MaterialTechniqueResourceType::FixUp            @ 0x828A8770
//   CgsResource::MaterialTechniqueResourceType::GetImportPointer @ 0x828A80A8
//   CgsResource::MaterialTechniqueResourceType::GetTypeID        @ 0x828A7EC0
//   CgsResource::MaterialTechniqueResourceType::PostFixUp        @ 0x828A7EC8
//
// FixDown/FixUp (un)relocate the three serialised pointers at +24/+28/+36 of the
// material-technique blob (delta = the rw::Resource's load base). PostFixUp resolves
// a loaded material: it queries the blend-state parameters, sets the technique's
// render flags (alpha-blend, alpha-test, hardware instancing when an
// InstancingMatrixArray shader constant is present), and caches three content hashes
// plus the shader's parameter count.

// The four helpers PostFixUp calls, and their homes:
//   renderengine::BlendState::GetParameters               @0x82B60A50
//       SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.cpp
//   ::ShaderConstantsExternal::HasShaderConstant
//       GameShared/GameClasses/Graphics/CgsShaderConstants.cpp (serialised-block view --
//       exactly what this call site hands it: a block inside a streamed technique blob)
//   CgsContainers::CgsHash16::CalculateHash / CgsHash12::CalculateHash
//       GameShared/GameClasses/Containers/CgsHash16.cpp / CgsHash12.cpp (no header exists
//       for either; declared here against their definitions, as their other callers do).
namespace CgsContainers
{
    // Return types differ between the two homes (CgsHash16.cpp returns int, CgsHash12.cpp
    // returns unsigned int); both are the same 32-bit CRC accumulator.
    namespace CgsHash16 { int CalculateHash(char* a1, int a2); }
    namespace CgsHash12 { u32 CalculateHash(void* lpData, u32 lnSize); }
}

namespace CgsResource
{
    namespace
    {
        // SEAM (platform-4 flip-type blob): the MaterialTechnique blob KEEPS the console's
        // 32-bit u32-slot serialised convention (it is byte-flipped, NOT widened), so every
        // stored pointer is a u32 slot widened to a host pointer on read (PointerFromU32,
        // matching the other u32-slot resource handlers).
        template <typename T>
        T* PointerFromU32(u32 luAddress)
        {
            return reinterpret_cast<T*>(static_cast<uintptr_t>(luAddress));
        }
    }

    static const uint32_t KU_MATERIAL_TECHNIQUE_RESOURCE_TYPE_ID = 13;

    uint32_t MaterialTechniqueResourceType::GetTypeID() const
    {
        return KU_MATERIAL_TECHNIQUE_RESOURCE_TYPE_ID;
    }

    // Faithful port of X360 0x828A97D8. The serialised material-technique blob's tail
    // bytes describe the per-instance shader-parameter payload: byte[32]+byte[33] is the
    // parameter count, byte[34]/byte[35] are two trailing byte sizes. The whole-resource
    // size is (count+10) parameter words (4 bytes each) plus the two trailing bytes; the
    // remaining four descriptor entries are the empty {size 0, alignment 1} default. Slot 0
    // alignment is 16. The X360 reads each header byte with lbz + extsb (SIGN-extend to 32-bit),
    // so the blob bytes are read as signed (s8) -- matters only for byte values >= 0x80.
    ResourceDescriptor MaterialTechniqueResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // DWARF CgsMaterialTechniqueResourceType.cpp:98 / :100 (lpMaterial, luSize): the technique itself, one
        // ShaderConstantHandle per vertex / pixel internal constant and one byte per sampler index. The counts are the
        // signed bytes at +0x20..+0x23 (ARTIST reads each with lbz + extsb).
        const CgsGraphics::MaterialTechnique* lpMaterial = static_cast<const CgsGraphics::MaterialTechnique*>(lpResource);
        const u32 luSize = sizeof(CgsGraphics::MaterialTechnique)
                         + (lpMaterial->mi8NumPixelShaderInternalConstants + lpMaterial->mi8NumVertexShaderInternalConstants)
                           * sizeof(ShaderConstantHandle)
                         + lpMaterial->mi8NumExternalSamplers + lpMaterial->mi8NumInternalSamplers;

        // A returned temporary (resourcetarget.h:105): ARTIST seeds all five entries and replaces entry 0 with {size, 16}.
        return ResourceDescriptor(luSize, 16);
    }

    // The relocation delta is the leading word of the rw::Resource (the load base).
    void MaterialTechniqueResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        uintptr_t lRes = reinterpret_cast<uintptr_t>(lpResource);
        const u32 luDelta = CgsResource::GetLoadBase(lrResource);
        u32 lu28 = *reinterpret_cast<u32*>(lRes + 28) - luDelta;
        u32 lu36 = *reinterpret_cast<u32*>(lRes + 36) - luDelta;
        *reinterpret_cast<u32*>(lRes + 24) -= luDelta;
        *reinterpret_cast<u32*>(lRes + 28) = lu28;
        *reinterpret_cast<u32*>(lRes + 36) = lu36;
    }

    void MaterialTechniqueResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        uintptr_t lRes = reinterpret_cast<uintptr_t>(lpResource);
        const u32 luDelta = CgsResource::GetLoadBase(lrResource);
        u32 lu28 = *reinterpret_cast<u32*>(lRes + 28) + luDelta;
        u32 lu36 = *reinterpret_cast<u32*>(lRes + 36) + luDelta;
        *reinterpret_cast<u32*>(lRes + 24) += luDelta;
        *reinterpret_cast<u32*>(lRes + 28) = lu28;
        *reinterpret_cast<u32*>(lRes + 36) = lu36;
    }

    void MaterialTechniqueResourceType::GetImportPointer(const void*, uint32_t, uint32_t*, const void**) const
    {
        CGS_FAIL_AT(
            "This function should not be called at runtime",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\renderware\\cross/CgsMaterialTechniqueResourceType.cpp", 371 /* ARTIST 0x828A80BC */);

    }

    // ARTIST 0x828A7EC8. DWARF CgsMaterialTechniqueResourceType.cpp:263..:303 lists lpMaterial, lBlendParameters,
    // lpVertexProgramBuffer, lpPixelProgramBuffer, lu32MaterialNameCRC32, lu32FragmentCRC32, lu32VertexCRC32 and
    // luShaderTechniquePriority, and the calls Parameters::Parameters, ShaderTechnique::GetVertexProgramBuffer /
    // GetPixelProgramBuffer (inlined: GetBlendEnable, GetAlphaTestEnable, GetExternalObjectVertexShaderConstants,
    // GetExternalGlobalVertexShaderConstants, MaterialTechnique::GetNameHash, ShaderTechnique::GetName). The PS3 line
    // table gives the statement order: asserts :266 / :267, the parameter block :269/:270, GetParameters :271, the two
    // flag tests :273 / :275, the program buffers :280 / :281, the instancing test :283..:288, the three hash inputs
    // :293..:295, the three hashes :298..:300, the priority :303 / :304.
    void MaterialTechniqueResourceType::PostFixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        CgsGraphics::MaterialTechnique* lpMaterial = static_cast<CgsGraphics::MaterialTechnique*>(lpResource);

        CGS_ASSERT_AT(lpMaterial->mpMaterialState != 0, "lpMaterial->mpMaterialState", CGS_ARTIST_CGSMATERIALTECHNIQUERESOURCETYPE_FILE, 266);
        CGS_ASSERT_AT(lpMaterial->mpMaterialState->mpBlendState != 0, "lpMaterial->mpMaterialState->mpBlendState", CGS_ARTIST_CGSMATERIALTECHNIQUERESOURCETYPE_FILE, 267);

        renderengine::BlendState::Parameters lBlendParameters;
        lpMaterial->mpMaterialState->mpBlendState->GetParameters(lBlendParameters);

        if (lBlendParameters.GetBlendEnable())
        {
            lpMaterial->mu16StateFlags |= 1u;       // alpha blend (ARTIST 0x828A7FBC..0x828A7FC4)
        }
        if (lBlendParameters.GetAlphaTestEnable())
        {
            lpMaterial->mu16StateFlags |= 8u;       // alpha test (0x828A7FD4..0x828A7FDC)
        }

        const renderengine::ProgramBuffer* lpVertexProgramBuffer = lpMaterial->mpShaderTechnique->GetVertexProgramBuffer();
        const renderengine::ProgramBuffer* lpPixelProgramBuffer = lpMaterial->mpShaderTechnique->GetPixelProgramBuffer();

        if (lpVertexProgramBuffer != 0)
        {
            if (lpMaterial->mpShaderTechnique->GetExternalObjectVertexShaderConstants().HasShaderConstant("InstancingMatrixArray")
                || lpMaterial->mpShaderTechnique->GetExternalGlobalVertexShaderConstants().HasShaderConstant("InstancingMatrixArray"))
            {
                lpMaterial->mu16StateFlags |= 0x10u;    // hardware instancing (0x828A8030..0x828A8038)
            }
        }

        // DWARF types the three hash inputs uint32_t. ARTIST stores the name hash (+0x14) and the two program buffer
        // pointer words (0x828A8048 / 0x828A804C: r28 / r29 are the buffers read at 0x828A7FE4 / 0x828A7FE8) and hashes
        // each four-byte word through CgsHash16 / CgsHash12 (0x828A8054 / 0x828A8068 / 0x828A807C).
        uint32_t lu32MaterialNameCRC32 = lpMaterial->GetNameHash();
        uint32_t lu32FragmentCRC32 = reinterpret_cast<uintptr_t>(lpPixelProgramBuffer);
        uint32_t lu32VertexCRC32 = reinterpret_cast<uintptr_t>(lpVertexProgramBuffer);

        lpMaterial->mu16MaterialHash16 = static_cast<u16>(CgsContainers::CgsHash16::CalculateHash(
            // CgsHash16::CalculateHash is declared with a char* buffer in this tree (CgsHash16.cpp's definition, the
            // declaration above); the cast only adapts the four-byte local to that parameter type.
            reinterpret_cast<char*>(&lu32MaterialNameCRC32), 4));
        lpMaterial->mu16VertexProgramHash12 = static_cast<u16>(CgsContainers::CgsHash12::CalculateHash(
            &lu32VertexCRC32, sizeof(lu32VertexCRC32)));
        lpMaterial->mu16PixelProgramHash12 = static_cast<u16>(CgsContainers::CgsHash12::CalculateHash(
            &lu32FragmentCRC32, sizeof(lu32FragmentCRC32)));

        // The shader profile digit: the first byte of the technique's name minus '0' (lbz + extsb, ARTIST 0x828A808C..).
        uint32_t luShaderTechniquePriority = static_cast<s8>(lpMaterial->mpShaderTechnique->GetName()[0]) - '0';
        lpMaterial->mu16Flags2 = static_cast<u16>(luShaderTechniquePriority);
    }
}
