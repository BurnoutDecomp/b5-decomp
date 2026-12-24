#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialAnimation.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <new>

#include "GameShared/GameClasses/Containers/CgsHash.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"

// The original function is inlined in FixupAnimatedMaterial @827FBB10..30.
ICPUShader* MaterialAnimationFactory::Create(f32 lAnimationPeriod, f32 lStepsU, f32 lStepsV)
{
    ICPUShader* pShader = 0;
    if (lAnimationPeriod != 0.0f)
    {
        // ARTIST 0x827FBB1C-0x827FBB30: r3 starts at the smooth shader and advances by 4 per non-zero step count.
        pShader = &mSmoothLoopShader;
        if (lStepsU != 0.0f)
        {
            pShader = &mSteppedLoopShader;
            if (lStepsV != 0.0f)
                pShader = &mSteppedGridLoopShader;
        }
    }
    return pShader;
}

MaterialAnimationFactory& MaterialAnimationFactory::Instance()
{
    // ARTIST 0x827FBAC8..0x827FBB0C lazily constructs the three shader members.
    static MaterialAnimationFactory instance;
    return instance;
}

void ShaderConstantsCPU::SetCPUShader(ICPUShader* lpShader,
                                     const CgsGraphics::MaterialAssembly* lpMaterial)
{
    mpCPUShader = lpShader;
    lpShader->Attach(lpMaterial);
}

void ShaderConstantsCPU::Dispatch(f32 lfTime, const CgsGraphics::MaterialAssembly* lpMaterial,
                                 CgsGraphics::MaterialTechnique* lpTechnique) const
{
    if (mpCPUShader) mpCPUShader->Execute(lfTime, lpMaterial, lpTechnique);
}

// ARTIST 827E9740..97FC: search the technique's VERTEX bindings by the
// material's constant-name hash, then write only the matching register range.
void ICPUShader::SetShaderConstant(const CgsGraphics::MaterialAssembly* lMaterial,
                                  CgsGraphics::MaterialTechnique* lpMaterialTechnique,
                                  const u32& lConstantNameHash, const Vector4& lValue) const
{
    const ShaderConstantsInternal* lpMaterialConsts = lMaterial->GetVertexShaderConstants();
    for (u32 luIndex2 = 0;
         luIndex2 < static_cast<u8>(lpMaterialTechnique->mi8NumVertexShaderInternalConstants); ++luIndex2)
    {
        const ShaderConstantHandle* lpShaderConstantHandle =
            lpMaterialTechnique->GetVertexShaderConstantsHandles() + luIndex2;
        if (lConstantNameHash == lpMaterialConsts->mpauNamesHash[lpShaderConstantHandle->muValueIndex])
        {
            // ARTIST 0x827E9788-0x827E97F8 marks the register range dirty, then copies the vectors into the device's
            // constant block (+0x780 + 16 * register) one lvx128 / stvx128 at a time.
            D3DVECTOR4* lpConstants;
            D3DDevice_BeginVertexShaderConstantF1(gpD3DDevice, lpShaderConstantHandle->muProgramIndex,
                                                  &lpConstants, lpShaderConstantHandle->muNumConstants);
            u32 luConstant = 0;
            do
            {
                *reinterpret_cast<Vector4*>(lpConstants) = (&lValue)[luConstant];
                ++luConstant;
                ++lpConstants;
            } while (luConstant < lpShaderConstantHandle->muNumConstants);
            return;
        }
    }
}

// ARTIST 0x827EC330 takes time in f1, material in r5 and technique in r6.
void UVOffsetAnimationShader::Execute(f32 lTime, const CgsGraphics::MaterialAssembly* lMaterial,
                                      CgsGraphics::MaterialTechnique* lpMaterialTechnique) const
{
    Vector4 lUVOffset;
    OnCalculateOffset(lMaterial, lTime, lUVOffset);
    SetShaderConstant(lMaterial, lpMaterialTechnique, MATERIAL_VERTEX_SHADER_CONSTANT_NAME_HASH, lUVOffset);
}

// ARTIST 0x827E98D8. Copy the first named instance into the caller's vector.
bool ShaderConstantsCPU::GetValue(const char* lpName, Vector4& lrOutValue) const
{
    bool lbFound = false;
    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        if (strcmp(lpName, mppacNames[luIndex]) == 0)
        {
            lrOutValue = *reinterpret_cast<const Vector4*>(mppaConstantsInstanceData[luIndex]);
            lbFound = true;
            break;
        }
    }
    return lbFound;
}

// ARTIST 827F0210: fmod is double, then frsp before the single-precision divide.

void SmoothLoopAnimation::OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                                            f32 lfTime, Vector4& lrOffset) const
{
    Vector4 lValue;
    lpMaterial->GetCPUShaderConstants()->GetValue(MATERIAL_ANIMATION_LENGTH, lValue);
    const f32 lfDuration = lValue.mV.x;
    const f32 lfRemainder = static_cast<f32>(std::fmod(static_cast<double>(lfTime),
                                                     static_cast<double>(lfDuration)));
    {
        const Vector4 lAggregateValue(lfRemainder / lfDuration, 0.0f, 0.0f, 0.0f);
        lrOffset = lAggregateValue;
    }
}

void SteppedLoopAnimation::OnCalculateOffset(const CgsGraphics::MaterialAssembly* lMaterial,
                                             f32 lTime, Vector4& lUVOffset) const
{
    const ShaderConstantsCPU* lpCPUParams = lMaterial->GetCPUParameters();
    Vector4 lValue;
    lpCPUParams->GetValue(MATERIAL_ANIMATION_LENGTH, lValue);
    const f32 lAnimationLength = lValue.GetX();
    lpCPUParams->GetValue(MATERIAL_ANIMATION_STEPS_U, lValue);
    const f32 lAnimationSteps = lValue.GetX();
    const f32 lStepLength = lAnimationLength / lAnimationSteps;
    const f32 lTimeSinceAnimationStart = std::fmod(lTime, lAnimationLength);
    const f32 lUOffset = std::floor(lTimeSinceAnimationStart / lStepLength) / lAnimationSteps;
    // ARTIST 0x82001CC0 supplies the zero components.
    lUVOffset.Set(lUOffset, 0.0f, 0.0f, 0.0f);
}

// ARTIST 827F0340..431: U loops over duration; V over framesV * duration.
// Preserve fdivs/fmuls rounding at every step instead of an integer frame index.
void SteppedGridLoopAnimation::OnCalculateOffset(const CgsGraphics::MaterialAssembly* lMaterial,
                                                 f32 lTime, Vector4& lUVOffset) const
{
    const ShaderConstantsCPU* lpCPUParams = lMaterial->GetCPUParameters();
    Vector4 lValue;
    lpCPUParams->GetValue(MATERIAL_ANIMATION_LENGTH, lValue);
    const f32 lAnimationLength = lValue.GetX();
    lpCPUParams->GetValue(MATERIAL_ANIMATION_STEPS_U, lValue);
    const f32 lAnimationStepsU = lValue.GetX();
    lpCPUParams->GetValue(MATERIAL_ANIMATION_STEPS_V, lValue);
    const f32 lAnimationStepsV = lValue.GetX();
    const f32 lUOffset = StepFunction(lTime, lAnimationLength, lAnimationStepsU);
    const f32 lVOffset = StepFunction(lTime, lAnimationStepsV * lAnimationLength, lAnimationStepsV);
    // ARTIST 0x82001CC0 supplies the zero components.
    lUVOffset.Set(lUOffset, lVOffset, 0.0f, 0.0f);
}
