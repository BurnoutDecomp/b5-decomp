#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Clamp
#include "GameSource/Sound/Vehicles/Engines/BrnShiftControl.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnHybridExhaustControl.h"
#include "GameSource/Sound/BrnDebugComponent.h"

#include <algorithm>
#include <cstdio>

extern s32 KI_DEBUG_PRINT_ENGINE_INFO; // X360 dword_82FFB854

namespace BrnSound
{
namespace Vehicles
{
extern s32 KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX; // X360 dword_82F2CBD8
namespace Engines
{

namespace
{

f32 EvaluateCurveY(const Matrix44& lrCurve, f32 lfX)
{
    const f32 lfX2 = lfX * lfX;
    return lrCurve.xAxis.mV.y * (lfX2 * lfX) +
           lrCurve.yAxis.mV.y * lfX2 + lrCurve.zAxis.mV.y * lfX + lrCurve.wAxis.mV.y;
}
}

// ARTIST 0x82F2F598: {0x10020, "ShiftControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> ShiftControl::sTypeInfo(
    0x10020, "ShiftControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &ShiftControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* ShiftControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* ShiftControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* ShiftControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// DWARF BrnShiftControl.h:310. ARTIST 0x826AF010 leaves mpEngineControl, mpHybridControl, miRaceCarIndex,
// meShift_LFO and mfLastUpShift unset (set by Attach / the shift logic).
ShiftControl::ShiftControl()
    : mpPhysicsControl(0)
    , mbNeed_ShiftGearSnd(false)
    , mbNeed_DisengageSnd(false)
    , mbNeed_EngageSnd(false)
    , mShiftingPatternData(0, 0)
    , meShiftState(E_SHFT_NONE)
    , meShiftStageChanged(E_SHFT_NONE)
    , mfVOL_LFO_AMP(0.0f)
    , mfVOL_LFO_FRQ(0.0f)
    , mfRPM_LFO_AMP(0.0f)
    , mfRPM_LFO_FRQ(0.0f)
    , mfRPMAtShift(0.0f)
    , mpShiftingActivator(0)
{
}

ShiftControl::~ShiftControl() {}

CgsSound::Logic::EffectControl* ShiftControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) ShiftControl();
    else
        return new (sTypeInfo.typeName, true) ShiftControl();
}

s32 ShiftControl::GetController(s32 aiSlot)
{
    // ARTIST 0x826848F0: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 4;
    case 2:
        return 5;
    default:
        return -1;
    }
}

void ShiftControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    switch (apController->GetEffectID())
    {
    case 0: mpPhysicsControl = static_cast<PhysicsControl*>(apController); break;
    case 4: mpEngineControl = static_cast<EngineControl*>(apController); break;
    case 5: mpHybridControl = static_cast<HybridExhaustControl*>(apController); break;
    default: break;
    }
}

bool ShiftControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    CGS_ASSERT(mpPhysicsControl != 0, "mpPhysicsControl");
    if (!mpPhysicsControl)
        return false;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    CGS_ASSERT(lpModule != 0, "mpLogicModule");
    if (!lpModule)
        return false;

    mShiftingPatternData.ChangeWithDefault(lpModule->GetGlobalData().ShiftPatterns(
        static_cast<u32>(mpPhysicsControl->GetVehicleEngineAttributes().ShiftPatternType())));
    miRaceCarIndex = static_cast<s32>(mpPhysicsControl->GetAttachInfo().miVehicleIndex);
    meShiftState = E_SHFT_NONE;
    meShiftStageChanged = E_SHFT_NONE;
    return true;
}

void ShiftControl::SetupLoadData()
{
    if (!mpPhysicsControl)
        return;
    const char* lpcComponent = mpPhysicsControl->GetEngineComponentName(
        BrnSound::Vehicles::VehicleState::E_EXHAUST);
    if (!lpcComponent)
        return;
    const u32 luHash = static_cast<u32>(CgsResource::ID::HashString(
        reinterpret_cast<const u8*>(lpcComponent)));
    char lacBundle[64];
    CgsCore::SPrintf(lacBundle, sizeof(lacBundle), "Engines\\%08x.bundle", luHash);
    LoadAsset(lacBundle, lpcComponent, BrnSound::Logic::ResourceRegistrar::E_ATTRIBSYS);
}

void ShiftControl::BeginUpShift(IShiftingActivator* lpShiftingActivator)
{
    meShift_LFO = E_SHIFT_LFO_NONE;
    mfVOL_LFO_AMP = mfVOL_LFO_FRQ = mfRPM_LFO_AMP = mfRPM_LFO_FRQ = 0.0f;
    meShiftStageChanged = E_SHFT_NONE;
    mfRPMAtShift = 0.0f;
    meShiftState = E_SHFT_NONE;
    mpShiftingActivator = lpShiftingActivator;
    if (!mpPhysicsControl || !lpShiftingActivator ||
        mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent() < 2000.0f)
        return;

    meShiftState = E_SHFT_UP_DISENGAGE;
    meShiftStageChanged = E_SHFT_UP_DISENGAGE;
    mfLastUpShift = mfRunningTime;
    mfRPMAtShift = lpShiftingActivator->GetStartRPM();

    f32 lfFallTime = mShiftingPatternData.UpDisengageFallTime();
    if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent())
        lfFallTime *= 0.7f;
    mInterpShiftRPM.Initialize(mfRPMAtShift,
        mfRPMAtShift - mShiftingPatternData.UpDisengageFallRpm(),
        lfFallTime, CgsSound::Utils::Curve::E_LINEAR);
    mInterpShiftVol.Initialize(1.0f, 0.0f, 1.0f, CgsSound::Utils::Curve::E_LINEAR);
    mInterpShiftThrottle.Initialize(
        mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 0.0f, 100.0f,
        CgsSound::Utils::Curve::E_LINEAR);
    mbNeed_DisengageSnd = true;
}

void ShiftControl::BeginDownShift(IShiftingActivator* lpShiftingActivator)
{
    if (!mpPhysicsControl || !lpShiftingActivator ||
        mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() == 0)
        return;
    if (meShiftState >= E_SHFT_DOWN_DISENGAGE &&
        meShiftState <= E_SHFT_DOWN_ENGAGING_FALL)
        return;

    mpShiftingActivator = lpShiftingActivator;
    meShift_LFO = E_SHIFT_LFO_NONE;
    mfVOL_LFO_AMP = mfVOL_LFO_FRQ = mfRPM_LFO_AMP = mfRPM_LFO_FRQ = 0.0f;
    meShiftState = E_SHFT_DOWN_DISENGAGE;
    meShiftStageChanged = E_SHFT_DOWN_DISENGAGE;
    mfRPMAtShift = lpShiftingActivator->GetStartRPM();
    mfLastUpShift = mfRunningTime;

    const f32 lfFinish = rw::math::fpu::Clamp(lpShiftingActivator->GetTargetRPM() -
                                  mShiftingPatternData.DownDisengageFallRpm(), 1000.0f, 10000.0f);
    mInterpShiftRPM.Initialize(mfRPMAtShift, lfFinish,
        mShiftingPatternData.DownDisengageFallTime(), CgsSound::Utils::Curve::E_LINEAR);
    mInterpShiftVol.Initialize(1.0f, 0.0f, 1.0f, CgsSound::Utils::Curve::E_LINEAR);
    mInterpShiftThrottle.Initialize(
        mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 0.0f, 50.0f,
        CgsSound::Utils::Curve::E_LINEAR);
}

void ShiftControl::UpdateThrottle(f32 afTimeStep)
{
    if (!IsActive())
        return;
    if (meShiftState == E_SHFT_UP_ENGAGING ||
        meShiftState == E_SHFT_DOWN_ENGAGING_REATTACH)
    {
        mInterpShiftThrottle.Update(afTimeStep,
            mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent());
    }
    else
    {
        mInterpShiftThrottle.Update(afTimeStep);
    }
}

void ShiftControl::UpdateRPM(f32 afTimeStep)
{
    if (!IsActive())
        return;

    if (meShiftState == E_SHFT_UP_ENGAGING && !mInterpShiftRPM.IsFinished())
    {
        const f32 lfProgress = mInterpShiftRPM.GetTotalDuration() > 0.0f
            ? mInterpShiftRPM.GetElapsedTime() / mInterpShiftRPM.GetTotalDuration() : 1.0f;
        const f32 lfCurve = EvaluateCurveY(mShiftingPatternData.UpDisengageFallCurve(),
            (std::max)(0.0f, (std::min)(1.0f, lfProgress)));
        mInterpShiftRPM.Update(afTimeStep, rw::math::fpu::Clamp(
            mpShiftingActivator->GetTargetRPM() +
            mShiftingPatternData.UpEngageRpm() * lfCurve, 1000.0f, 10000.0f));
    }
    else if (meShiftState == E_SHFT_UP_LFO ||
             meShiftState == E_SHFT_DOWN_ENGAGING_REATTACH)
    {
        mInterpShiftRPM.Update(afTimeStep, mpShiftingActivator->GetTargetRPM());
    }
    else
    {
        mInterpShiftRPM.Update(afTimeStep);
    }
}

void ShiftControl::PostShiftFX_Init()
{
    const s32 liGear = mpPhysicsControl->GetPhysicsData().mGear.GetCurrent();
    mfRPM_LFO_AMP = mShiftingPatternData.RpmLfoAmplitude(liGear);
    mfRPM_LFO_FRQ = mShiftingPatternData.RpmLfoFrequency();
    mfVOL_LFO_AMP = mShiftingPatternData.VolLfoAmplitude(liGear);
    mfVOL_LFO_FRQ = mShiftingPatternData.VolLfoFrequency();
    meShift_LFO = E_SHIFT_LFO_ON;
    mInterpRPM_LFODecay.Initialize(mfRPM_LFO_AMP, 0.0f,
        mShiftingPatternData.RpmLfoDecayTime(), CgsSound::Utils::Curve::E_LINEAR);
    mInterpVol_LFODecay.Initialize(mfVOL_LFO_AMP, 0.0f,
        mShiftingPatternData.VolLfoDecayTime(), CgsSound::Utils::Curve::E_LINEAR);
}

void ShiftControl::PostShiftFX_Update(f32 afTimeStep)
{
    if (meShift_LFO == E_SHIFT_LFO_NONE)
        return;
    mInterpRPM_LFODecay.Update(afTimeStep);
    mInterpVol_LFODecay.Update(afTimeStep);
    if (mInterpRPM_LFODecay.IsFinished() && mInterpVol_LFODecay.IsFinished())
        PostShiftFX_End();
    else
    {
        mfRPM_LFO_AMP = mInterpRPM_LFODecay.GetValueFloat();
        mfVOL_LFO_AMP = mInterpVol_LFODecay.GetValueFloat();
    }
}

void ShiftControl::PostShiftFX_End()
{
    // The PS3 line table (BrnShiftControl.cpp:736..742) gives five separate statements, not a chained assignment:
    // 736 the state, 738 mfVOL_LFO_AMP (+0x68), 739 mfVOL_LFO_FRQ (+0x6C), 741 mfRPM_LFO_AMP (+0x70), 742 mfRPM_LFO_FRQ (+0x74).
    meShift_LFO = E_SHIFT_LFO_NONE;
    mfVOL_LFO_AMP = 0.0f;
    mfVOL_LFO_FRQ = 0.0f;
    mfRPM_LFO_AMP = 0.0f;
    mfRPM_LFO_FRQ = 0.0f;
}

void ShiftControl::EndShifting()
{
    mfRPMAtShift = 0.0f;
    mpShiftingActivator = 0;
    meShiftState = E_SHFT_NONE;
    meShiftStageChanged = E_SHFT_NONE;
    PostShiftFX_End();
}

void ShiftControl::UpdateGearShiftState(f32 afTimeStep)
{
    if (meShiftState == E_SHFT_NONE)
        return;
    UpdateRPM(afTimeStep);
    UpdateThrottle(afTimeStep);
    mInterpShiftVol.Update(afTimeStep);
    PostShiftFX_Update(afTimeStep);

    switch (meShiftState)
    {
    case E_SHFT_UP_DISENGAGE:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = meShiftStageChanged = E_SHFT_UP_ENGAGING;
            const f32 lfTarget = rw::math::fpu::Clamp(mpShiftingActivator->GetTargetRPM(), 1000.0f, 10000.0f);
            f32 lfTime = mShiftingPatternData.UpEngageTime();
            if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent())
                lfTime *= 0.7f;
            mInterpShiftRPM.Initialize(lfTarget, lfTarget, lfTime,
                CgsSound::Utils::Curve::E_POWER);
            const f32 lfThrottle = mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent();
            mInterpShiftThrottle.Initialize(lfThrottle, lfThrottle, 10.0f,
                CgsSound::Utils::Curve::E_LINEAR);
            mInterpShiftVol.Initialize(1.0f + mShiftingPatternData.UpEngageAttackGain(),
                1.0f, mShiftingPatternData.UpEngageAttackTime(),
                CgsSound::Utils::Curve::E_LINEAR);
            PostShiftFX_Init();
        }
        break;
    case E_SHFT_UP_ENGAGING:
        if (mInterpShiftRPM.IsFinished())
            meShiftState = meShiftStageChanged = E_SHFT_UP_LFO;
        break;
    case E_SHFT_UP_LFO:
        if (meShift_LFO == E_SHIFT_LFO_NONE)
            EndShifting();
        break;
    case E_SHFT_DOWN_DISENGAGE:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = meShiftStageChanged = E_SHFT_DOWN_ENGAGING_RISE;
            f32 lfTime = mShiftingPatternData.DownEngageRiseTime();
            if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() < 2)
                lfTime *= 0.7f;
            mInterpShiftRPM.Initialize(mInterpShiftRPM.GetValueFloat(),
                rw::math::fpu::Clamp(mpShiftingActivator->GetTargetRPM() +
                         mShiftingPatternData.DownEngageRiseRpm(), 1000.0f, 10000.0f),
                lfTime, CgsSound::Utils::Curve::E_POWER);
            mInterpShiftThrottle.Initialize(0.0f, 1.0f, 215.0f,
                CgsSound::Utils::Curve::E_LINEAR);
        }
        break;
    case E_SHFT_DOWN_ENGAGING_RISE:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = meShiftStageChanged = E_SHFT_DOWN_ENGAGING_FALL;
            f32 lfTime = mShiftingPatternData.DownEngageFallTime();
            if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() < 2)
                lfTime *= 0.7f;
            mInterpShiftRPM.Initialize(mInterpShiftRPM.GetValueFloat(),
                mInterpShiftRPM.GetValueFloat() - mShiftingPatternData.DownDisengageFallRpm(),
                lfTime, CgsSound::Utils::Curve::E_LINEAR);
            mInterpShiftThrottle.Initialize(mInterpShiftThrottle.GetValueFloat(), 0.0f,
                (std::max)(10.0f, mShiftingPatternData.DownDisengageFallTime() - 215.0f),
                CgsSound::Utils::Curve::E_LINEAR);
        }
        break;
    case E_SHFT_DOWN_ENGAGING_FALL:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = meShiftStageChanged = E_SHFT_DOWN_ENGAGING_REATTACH;
            const f32 lfTarget = mpShiftingActivator->GetTargetRPM();
            const f32 lfTime = (std::max)(10.0f,
                (std::min)(800.0f, std::fabs(lfTarget - mInterpShiftRPM.GetValueFloat()) * 0.3f));
            mInterpShiftRPM.Initialize(mInterpShiftRPM.GetValueFloat(), lfTarget, lfTime,
                CgsSound::Utils::Curve::E_POWER);
            mInterpShiftThrottle.Initialize(0.0f,
                mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 60.0f,
                CgsSound::Utils::Curve::E_LINEAR);
        }
        break;
    case E_SHFT_DOWN_ENGAGING_REATTACH:
        if (mInterpShiftRPM.IsFinished())
            EndShifting();
        break;
    default:
        break;
    }
}

void ShiftControl::UpdateParams(f32 afTimeStep)
{
    if (!mpPhysicsControl)
        return;

    // ARTIST @0x826F1040 prints the previous gear-shift stage before clearing it.
    // Player Engine Info is the first arm; the closest AI manager instance is the
    // independent second arm.
    if ((KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1) ||
        (GetStateId() == 2 && GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
    {
        static const char* const kpcShiftStageText[] =
        {
            "E_SHFT_UP_DISENGAGE\t\t\t\t",
            "E_SHFT_UP_ENGAGING\t\t\t\t",
            "E_SHFT_UP_LFO\t\t\t\t\t",
            "E_SHFT_DOWN_DISENGAGE\t\t\t",
            "E_SHFT_DOWN_ENGAGING_RISE\t\t",
            "E_SHFT_DOWN_ENGAGING_FALL\t\t",
            "E_SHFT_DOWN_ENGAGING_REATTACH\t",
        };
        const s32 liStage = static_cast<s32>(meShiftState);
        if (liStage >= E_SHFT_UP_DISENGAGE &&
            liStage <= E_SHFT_DOWN_ENGAGING_REATTACH)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "<------------------ " << kpcShiftStageText[liStage - 1]
                << "-------------------->\n";
        }
    }

    meShiftStageChanged = E_SHFT_NONE;
    mbNeed_ShiftGearSnd = mbNeed_DisengageSnd = mbNeed_EngageSnd = false;

    if (!IsActive())
    {
        const s32 liCurrentGear = mpPhysicsControl->GetPhysicsData().mGear.GetCurrent();
        const s32 liPreviousGear = mpPhysicsControl->GetPhysicsData().mGear.GetPrevious();
        if (liCurrentGear > liPreviousGear && mpEngineControl)
            BeginUpShift(mpEngineControl);
        else if (liCurrentGear < liPreviousGear && mpEngineControl)
            BeginDownShift(mpEngineControl);
    }

    UpdateGearShiftState(afTimeStep);
    SetMixerInputValue(0, meShiftState == E_SHFT_UP_DISENGAGE ? 0x7FFF : 0);
    SetMixerInputValue(1, meShiftStageChanged == E_SHFT_UP_ENGAGING ? 0x7FFF : 0);
    SetMixerInputValue(2, IsDownShifting() ? 0x7FFF : 0);
    SetMixerInputValue(3, meShiftStageChanged == E_SHFT_DOWN_ENGAGING_RISE ? 0x7FFF : 0);
    SetMixerInputValue(4, meShiftStageChanged == E_SHFT_DOWN_ENGAGING_FALL ? 0x7FFF : 0);
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
