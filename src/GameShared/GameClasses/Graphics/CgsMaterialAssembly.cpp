// CgsGraphics::MaterialAssembly accessors.
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte-match):
// Layout from the DecFIGS DWARF (CgsMaterialAssembly.h:54).

#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsTextureScopeTable.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialAnimation.h"
#include <cstdlib>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // the one-shot boot-gate log

namespace CgsGraphics
{
    // ARTIST 0x827E6790 queries the shared texture-state parameter record.
    bool MaterialAssembly::UsesTexture(const renderengine::Texture* lpTexture) const
    {
        renderengine::TextureState::Parameters lParameters;
        for (s8 liSamplerIndex = 0;
             liSamplerIndex < mi8NumInternalSamplers + mi8NumExternalSamplers;
             ++liSamplerIndex)
        {
            const renderengine::TextureState* lpState = mpaSamplers.Get()[liSamplerIndex].state;
            if (lpState != 0)
            {
                lpState->GetParameters(lParameters);
                if (lParameters.mpTexture == lpTexture)
                    return true;
            }
        }
        return false;
    }

    // ARTIST 827FBA00..BB90: absent constants default to zero; duration zero
    // leaves a material static. Otherwise select the original CPU shader, mark
    // every technique animated, and attach it to the serialized CPU block.
    void MaterialAssembly::FixupAnimatedMaterial()
    {
        const ShaderConstantsCPU* lpCPUParams = GetCPUShaderConstants();   // DWARF CgsMaterialAssembly.cpp:143 type
        if (!lpCPUParams) return;

        // ARTIST 0x827FBA38-0x827FBA40 seeds the three scalars with 0.0f before the lookups; each
        // GetValue hit copies lane 0 through the vector temporary (0x827FBA54-0x827FBA64).
        // Local names are DecFIGS CgsMaterialAssembly.cpp's.
        Vector4 lValue;
        f32 lAnimationLength = 0.0f;
        f32 lAnimationStepsU = 0.0f;
        f32 lAnimationStepsV = 0.0f;
        bool lConstantFound = lpCPUParams->GetValue(MATERIAL_ANIMATION_LENGTH, lValue);
        if (lConstantFound) lAnimationLength = lValue[0];
        lConstantFound = lpCPUParams->GetValue(MATERIAL_ANIMATION_STEPS_U, lValue);
        if (lConstantFound) lAnimationStepsU = lValue[0];
        lConstantFound = lpCPUParams->GetValue(MATERIAL_ANIMATION_STEPS_V, lValue);
        if (lConstantFound) lAnimationStepsV = lValue[0];
        ICPUShader* pShader = MaterialAnimationFactory::Instance().Create(lAnimationLength, lAnimationStepsU, lAnimationStepsV);
        if (!pShader) return;

        for (u32 luIndex = 0; luIndex < mu8NumMaterials; ++luIndex)
            mappMaterials[luIndex]->mu16StateFlags |= 6u;
        mpCPUShaderConstants->SetCPUShader(pShader, this);   // ARTIST 0x827FBB70 reloads +0x18 after the loop's stores

        // Passive load-time witness; does not change authored animation values.
    }
}
