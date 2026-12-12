#pragma once

#include "GameShared/GameClasses/Graphics/CgsSerialisedPtr.h"
#include <cstddef>

// MaterialTechnique is a streamed, 40-byte resource image. Names are from
// DecFIGS CgsMaterialTechnique.h; widths/offsets are attested by ARTIST
// 827E9740, 827FBA00 and MaterialTechniqueResourceType::FixUp @828A8770.
struct ShaderConstantHandle
{
    u16 muProgramIndex;
    u8 muValueIndex;
    u8 muNumConstants;
};
CGS_STATIC_ASSERT((sizeof(ShaderConstantHandle) == 4), "Serialized constant binding");

namespace CgsGraphics
{
    struct ShaderTechnique;
    struct MaterialState;

    struct MaterialTechnique
    {
        // DecFIGS CgsMaterialTechnique.h:132, inlined at ARTIST 0x827E975C.
        const ShaderConstantHandle* GetVertexShaderConstantsHandles() const
        {
            return mpaVertexShaderInternalConstantsHandles;
        }

        // DWARF CgsMaterialTechnique.h:76; ARTIST PostFixUp reads it at 0x828A8040 (lwz 0x14).
        u32 GetNameHash() const { return mNameHash; }

        // DWARF CgsMaterialTechnique.h:194..:214 declares these as plain pointers. On the console they are the
        // streamed 32-bit slots (the sizeof / offset asserts below pin them); a plain pointer is what ARTIST tests
        // (PostFixUp's `lpMaterial->mpMaterialState` assert at 0x828A7EDC is an unsigned compare of the loaded word).
        ShaderTechnique* mpShaderTechnique;
        MaterialState* mpMaterialState;
        u16 mu16StateFlags;
        u16 mu16VertexProgramHash12;
        u16 mu16PixelProgramHash12;
        u16 mu16MaterialHash16;
        u16 mu16Flags2;
        u16 mu16Padding;
        u32 mNameHash;
        ShaderConstantHandle* mpaVertexShaderInternalConstantsHandles;
        ShaderConstantHandle* mpaPixelShaderInternalConstantsHandles;
        s8 mi8NumVertexShaderInternalConstants;
        s8 mi8NumPixelShaderInternalConstants;
        s8 mi8NumInternalSamplers;
        s8 mi8NumExternalSamplers;
        s8* mpai8SamplersIndex;
    };
    CGS_STATIC_ASSERT((sizeof(MaterialTechnique) == 40), "Serialized material technique");
    CGS_STATIC_ASSERT((offsetof(MaterialTechnique, mu16StateFlags) == 8), "Technique flags");
    CGS_STATIC_ASSERT((offsetof(MaterialTechnique, mpaVertexShaderInternalConstantsHandles) == 24),
                  "Technique vertex constant bindings");
}
