#pragma once

#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"
#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h"
#include <cmath>

// DecFIGS CgsMaterialAnimation.h:16-18. ARTIST reads these pointers at
// 0x82F30F4C, 0x82F30F50 and 0x82F30F54 in the stepped animation overrides.
static const char* MATERIAL_ANIMATION_LENGTH = "AnimDuration";
static const char* MATERIAL_ANIMATION_STEPS_U = "AnimNumberOfFramesU";
static const char* MATERIAL_ANIMATION_STEPS_V = "AnimNumberOfFramesV";

// ARTIST vtables @820D6B68/78/88 establish all four slots, including the
// otherwise unnamed SteppedLoopAnimation::OnCalculateOffset @827F0290.
// Declaration shape: DecFIGS CgsShaderConstants.h and CgsMaterialAnimation.h.
class ICPUShader
{
public:
    void Attach(const CgsGraphics::MaterialAssembly* lpMaterial) { OnAttach(lpMaterial); }
    virtual u32 GetNumConstantInstances() const = 0;
    virtual void Execute(f32 lfTime, const CgsGraphics::MaterialAssembly* lpMaterial,
                         CgsGraphics::MaterialTechnique* lpTechnique) const = 0;
protected:
    virtual void OnAttach(const CgsGraphics::MaterialAssembly* lpMaterial) = 0;
    void SetShaderConstant(const CgsGraphics::MaterialAssembly* lpMaterial,
                           CgsGraphics::MaterialTechnique* lpTechnique,
                           const u32& luNameHash, const Vector4& lrValue) const;
};

class UVOffsetAnimationShader : public ICPUShader
{
public:
    u32 GetNumConstantInstances() const  { return 1; } // ICF @82C296C8
    void Execute(f32 lfTime, const CgsGraphics::MaterialAssembly* lpMaterial,
                 CgsGraphics::MaterialTechnique* lpTechnique) const ;
protected:
    void OnAttach(const CgsGraphics::MaterialAssembly*)  {} // ICF @8284CB38
    virtual void OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                                    f32 lfTime, Vector4& lrOffset) const = 0;
};

class SmoothLoopAnimation : public UVOffsetAnimationShader
{
protected:
    void OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                            f32 lfTime, Vector4& lrOffset) const ;
};
class SteppedLoopAnimation : public UVOffsetAnimationShader
{
protected:
    void OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                            f32 lfTime, Vector4& lrOffset) const ;
};
class SteppedGridLoopAnimation : public UVOffsetAnimationShader
{
protected:
    void OnCalculateOffset(const CgsGraphics::MaterialAssembly* lpMaterial,
                            f32 lfTime, Vector4& lrOffset) const ;
private:
    f32 StepFunction(f32 x, f32 lRepeatLength, f32 lNumSteps) const
    {
        const f32 lStepLength = lRepeatLength / lNumSteps;
        const f32 lTimeSinceAnimationStart = std::fmod(x, lRepeatLength);
        const f32 y = std::floor(lTimeSinceAnimationStart / lStepLength) / lNumSteps;
        return y;
    }
};

class MaterialAnimationFactory
{
public:
    static MaterialAnimationFactory& Instance();
    ICPUShader* Create(f32 lfPeriod, f32 lfStepsU, f32 lfStepsV);
private:
    SmoothLoopAnimation mSmoothLoopShader;
    SteppedLoopAnimation mSteppedLoopShader;
    SteppedGridLoopAnimation mSteppedGridLoopShader;
};
