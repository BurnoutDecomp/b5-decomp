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

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path (0x820B3BF0).
#define BRN_SHIFTCONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnShiftControl.cpp"

extern s32 KI_DEBUG_PRINT_ENGINE_INFO; // X360 dword_82FFB854

namespace BrnSound
{
namespace Vehicles
{
extern s32 KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX; // X360 dword_82F2CBD8
namespace Engines
{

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
    if (!mpPhysicsControl)
        return false;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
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
    // DWARF local lacPath (BrnShiftControl.cpp:185) and call list PhysicsControl::GetEngineComponentName (header-inline, its
    // assert expanded twice in ARTIST 0x826E3788 / 0x826E37D8), EngineControl::GenerateEngineBundlePath: no null tests.
    char lacPath[64];
    EngineControl::GenerateEngineBundlePath(mpPhysicsControl->GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_EXHAUST), lacPath);
    LoadAsset(lacPath, mpPhysicsControl->GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_EXHAUST),
              BrnSound::Logic::ResourceRegistrar::E_ATTRIBSYS);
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

void ShiftControl::UpdateThrottle(f32 lfDeltaTime)
{
    // ARTIST 0x826CC4B0..0x826CC4D0 is a jump table over the shift stage (states 1..7; stage 0 leaves) and the PS3 line
    // table (:817 switch, :825 / :834 the two arms) sorts the stages: UP_DISENGAGE, DOWN_DISENGAGE, DOWN_ENGAGING_RISE
    // and DOWN_ENGAGING_FALL ramp on (table 0x826CC4F0); UP_ENGAGING, UP_LFO and DOWN_ENGAGING_REATTACH ramp towards the
    // physics throttle (0x826CC4FC). One break per case label keeps the table (core r22).
    switch (meShiftState)
    {
    case E_SHFT_UP_DISENGAGE:
        mInterpShiftThrottle.Update(lfDeltaTime);
        break;
    case E_SHFT_UP_ENGAGING:
        mInterpShiftThrottle.Update(lfDeltaTime, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent());
        break;
    case E_SHFT_UP_LFO:
        mInterpShiftThrottle.Update(lfDeltaTime, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent());
        break;
    case E_SHFT_DOWN_DISENGAGE:
        mInterpShiftThrottle.Update(lfDeltaTime);
        break;
    case E_SHFT_DOWN_ENGAGING_RISE:
        mInterpShiftThrottle.Update(lfDeltaTime);
        break;
    case E_SHFT_DOWN_ENGAGING_FALL:
        mInterpShiftThrottle.Update(lfDeltaTime);
        break;
    case E_SHFT_DOWN_ENGAGING_REATTACH:
        mInterpShiftThrottle.Update(lfDeltaTime, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent());
        break;
    default:
        break;
    }
}

void ShiftControl::UpdateRPM(f32 lfDeltaTime)
{
    // ARTIST 0x826CC564..0x826CC588 is a jump table over the shift stage (1..7; stage 0 leaves), as UpdateThrottle's.
    // UP_DISENGAGE and the three DOWN stages ramp on (0x826CC5A8); UP_LFO and DOWN_ENGAGING_REATTACH ramp towards the
    // activator's target rpm (0x826CC6D8, PS3 :893); UP_ENGAGING asserts the ramp has a length (:871, 0x826CC5CC), and
    // while the ramp runs (:874) ramps towards the target plus the engage rpm scaled by the disengage curve at the
    // elapsed fraction (DWARF locals lfTVal :877, lfEngageFactor :878, lNewFinish :879; the curve is CgsSound::Utils::
    // GetValueFromSpline, DWARF CgsSoundUtils.cpp:783), clamped to 1000 (0x82009E10) .. 10000 (0x82005D9C).
    // The engage rpm is read after the virtual GetTargetRPM call (ARTIST 0x826CC680 bctrl, then 0x826CC688 lfs 0x84(r30)).
    // One break per case label keeps the table (core r22).
    switch (meShiftState)
    {
    case E_SHFT_UP_DISENGAGE:
        mInterpShiftRPM.Update(lfDeltaTime);
        break;
    case E_SHFT_UP_ENGAGING:
        CGS_ASSERT_AT(mInterpShiftRPM.GetTotalDuration() != 0.0f, "mInterpShiftRPM.GetTotalDuration() != 0.0f",
                      BRN_SHIFTCONTROL_CPP_FILE, 871);
        if (!mInterpShiftRPM.IsFinished())
        {
            f32 lfTVal = mInterpShiftRPM.GetElapsedTime() / mInterpShiftRPM.GetTotalDuration();
            f32 lfEngageFactor = CgsSound::Utils::GetValueFromSpline(lfTVal, mShiftingPatternData.UpDisengageFallCurve());
            f32 lNewFinish = mpShiftingActivator->GetTargetRPM() + lfEngageFactor * mShiftingPatternData.UpEngageRpm();
            // Clamp bounds: 1000.0f at 0x82009E10 and 10000.0f at 0x82005D9C (ARTIST 0x826CC6A0 / 0x826CC6B0).
            mInterpShiftRPM.Update(lfDeltaTime, rw::math::vpu::Clamp(lNewFinish, 1000.0f, 10000.0f));
        }
        break;
    case E_SHFT_UP_LFO:
        mInterpShiftRPM.Update(lfDeltaTime, mpShiftingActivator->GetTargetRPM());
        break;
    case E_SHFT_DOWN_DISENGAGE:
        mInterpShiftRPM.Update(lfDeltaTime);
        break;
    case E_SHFT_DOWN_ENGAGING_RISE:
        mInterpShiftRPM.Update(lfDeltaTime);
        break;
    case E_SHFT_DOWN_ENGAGING_FALL:
        mInterpShiftRPM.Update(lfDeltaTime);
        break;
    case E_SHFT_DOWN_ENGAGING_REATTACH:
        mInterpShiftRPM.Update(lfDeltaTime, mpShiftingActivator->GetTargetRPM());
        break;
    default:
        break;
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

void ShiftControl::UpdateParams(f32 lf32TimeStep)
{
    // ARTIST 0x826F1040: no mpPhysicsControl test. The debug print (DWARF local lpcDebugOutput :282) is a switch over the
    // shift stage (PS3 :284 switch, :286..:290 the arms, :300 the print): ARTIST's jump table covers stages 1..7 and
    // every arm ends in the same three `<<` calls (0x826F1134..0x826F115C), the other stages print nothing.
    if ((KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1) ||
        (GetStateId() == 2 && GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
    {
        const char* lpcDebugOutput;
        switch (meShiftStageChanged)
        {
        case E_SHFT_UP_DISENGAGE:
            lpcDebugOutput = "E_SHFT_UP_DISENGAGE\t\t\t\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        case E_SHFT_UP_ENGAGING:
            lpcDebugOutput = "E_SHFT_UP_ENGAGING\t\t\t\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        case E_SHFT_UP_LFO:
            lpcDebugOutput = "E_SHFT_UP_LFO\t\t\t\t\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        case E_SHFT_DOWN_DISENGAGE:
            lpcDebugOutput = "E_SHFT_DOWN_DISENGAGE\t\t\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        case E_SHFT_DOWN_ENGAGING_RISE:
            lpcDebugOutput = "E_SHFT_DOWN_ENGAGING_RISE\t\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        case E_SHFT_DOWN_ENGAGING_FALL:
            lpcDebugOutput = "E_SHFT_DOWN_ENGAGING_FALL\t\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        case E_SHFT_DOWN_ENGAGING_REATTACH:
            lpcDebugOutput = "E_SHFT_DOWN_ENGAGING_REATTACH\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "<------------------ " << lpcDebugOutput << "-------------------->\n";
            break;
        default:
            break;
        }
    }

    // PS3 :304 clears the stage, :306 / :307 / :308 the three need flags, one statement each (ARTIST stores 0x58 then 0x40,
    // 0x41, 0x42 in ascending order, 0x826F1168..0x826F1174).
    meShiftStageChanged = E_SHFT_NONE;
    mbNeed_ShiftGearSnd = false;
    mbNeed_DisengageSnd = false;
    mbNeed_EngageSnd = false;

    if (!IsActive())
    {
        const s32 liCurrentGear = mpPhysicsControl->GetPhysicsData().mGear.GetCurrent();
        const s32 liPreviousGear = mpPhysicsControl->GetPhysicsData().mGear.GetPrevious();
        if (liCurrentGear > liPreviousGear)
            BeginUpShift(mpEngineControl);
        else if (liCurrentGear < liPreviousGear)
            BeginDownShift(mpEngineControl);
    }

    UpdateGearShiftState(lf32TimeStep);
    SetMixerInputValue(0, meShiftState == E_SHFT_UP_DISENGAGE ? 0x7FFF : 0);
    SetMixerInputValue(1, meShiftStageChanged == E_SHFT_UP_ENGAGING ? 0x7FFF : 0);
    // The false value of mixer input 2 is 1: ARTIST 0x826F128C..0x826F1290 is `(-b & 0x7FFE) + 1`.
    SetMixerInputValue(2, IsDownShifting() ? 0x7FFF : 1);
    SetMixerInputValue(3, meShiftStageChanged == E_SHFT_DOWN_ENGAGING_RISE ? 0x7FFF : 0);
    SetMixerInputValue(4, meShiftStageChanged == E_SHFT_DOWN_ENGAGING_FALL ? 0x7FFF : 0);
}
} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
