#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialAnimation.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <new>

#include "GameShared/GameClasses/Containers/CgsHash.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"

// DecFIGS CgsMaterialAnimation.h:114. ARTIST 0x82C6BE80 hashes the
// 11-byte literal at 0x820D8754 and stores the result at 0x83011114.
static const u32 MATERIAL_VERTEX_SHADER_CONSTANT_NAME_HASH =
    CgsContainers::CgsHash::CalculateHash("AnimPrivate", sizeof("AnimPrivate") - 1);

// The original function is inlined in FixupAnimatedMaterial @827FBB10..30.
ICPUShader* MaterialAnimationFactory::Create(f32 lfPeriod, f32 lfStepsU, f32 lfStepsV)
{
    if (lfPeriod == 0.0f) return 0;
    if (lfStepsU == 0.0f) return &mSmoothLoopShader;
    if (lfStepsV == 0.0f) return &mSteppedLoopShader;
    return &mSteppedGridLoopShader;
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
        if (lpMaterialConsts->mpauNamesHash[lpShaderConstantHandle->muValueIndex] == lConstantNameHash)
        {
            // ARTIST 0x827E9788-0x827E97F8 writes these vertex registers and marks their dirty range.
            D3DDevice_SetVertexShaderConstantF(gpD3DDevice, lpShaderConstantHandle->muProgramIndex,
                                              lValue.mV.v, lpShaderConstantHandle->muNumConstants);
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

// The native animation methods read this name through the shader metadata pointer.
const char* gpcAnimationDurationName = "AnimDuration";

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
    lpMaterial->GetCPUShaderConstants()->GetValue(gpcAnimationDurationName, lValue);
    const f32 lfDuration = lValue.mV.x;
    const f32 lfRemainder = static_cast<f32>(std::fmod(static_cast<double>(lfTime),
                                                     static_cast<double>(lfDuration)));
    {
        const Vector4 lAggregateValue(lfRemainder / lfDuration, 0.0f, 0.0f, 0.0f);
        lrOffset = lAggregateValue;
    }
}

// ARTIST vtable entry 820D6B84 -> unnamed 827F0290..3338 (also DecFIGS AE07D4).
void SteppedLoopAnimation::OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                                             f32 lfTime, Vector4& lrOffset) const
{
    Vector4 lValue;
    const ShaderConstantsCPU* lpConstants = lpMaterial->GetCPUShaderConstants();
    lpConstants->GetValue("AnimDuration", lValue);
    const f32 lfDuration = lValue.mV.x;
    lpConstants->GetValue("AnimNumberOfFramesU", lValue);
    const f32 lfInvSteps = 1.0f / lValue.mV.x;
    const f32 lfRemainder = static_cast<f32>(std::fmod(static_cast<double>(lfTime),
                                                     static_cast<double>(lfDuration)));
    const f32 lfFrame = static_cast<f32>(std::floor(static_cast<double>(
        lfRemainder / (lfInvSteps * lfDuration))));
    {
        const Vector4 lAggregateValue(lfFrame * lfInvSteps, 0.0f, 0.0f, 0.0f);
        lrOffset = lAggregateValue;
    }
}

// ARTIST 827F0340..431: U loops over duration; V over framesV * duration.
// Preserve fdivs/fmuls rounding at every step instead of an integer frame index.
void SteppedGridLoopAnimation::OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                                                 f32 lfTime, Vector4& lrOffset) const
{
    Vector4 lValue;
    const ShaderConstantsCPU* lpConstants = lpMaterial->GetCPUShaderConstants();
    lpConstants->GetValue("AnimDuration", lValue);
    const f32 lfDuration = lValue.mV.x;
    lpConstants->GetValue("AnimNumberOfFramesU", lValue);
    const f32 lfInvU = 1.0f / lValue.mV.x;
    lpConstants->GetValue("AnimNumberOfFramesV", lValue);
    const f32 lfFramesV = lValue.mV.x;
    const f32 lfRemainderU = static_cast<f32>(std::fmod(static_cast<double>(lfTime),
                                                      static_cast<double>(lfDuration)));
    const f32 lfFrameU = static_cast<f32>(std::floor(static_cast<double>(
        lfRemainderU / (lfInvU * lfDuration))));
    const f32 lfOffsetU = lfFrameU * lfInvU;
    const f32 lfDurationV = lfFramesV * lfDuration;
    const f32 lfRemainderV = static_cast<f32>(std::fmod(static_cast<double>(lfTime),
                                                      static_cast<double>(lfDurationV)));
    const f32 lfInvV = 1.0f / lfFramesV;
    const f32 lfFrameV = static_cast<f32>(std::floor(static_cast<double>(
        lfRemainderV / (lfInvV * lfDurationV))));
    {
        const Vector4 lAggregateValue(lfOffsetU, lfFrameV * lfInvV, 0.0f, 0.0f);
        lrOffset = lAggregateValue;
    }
}
