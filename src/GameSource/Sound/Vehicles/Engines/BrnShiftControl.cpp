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

// DWARF BrnShiftControl.cpp:26..29 (extern const members of ShiftControl): ARTIST's .rdata holds the four consecutively;
// the values are read from the image (BeginUpShift's rpm floor loads 0x820AA4F0 at 0x826B31B8).
// 0x820AA4F0 holds 2000.0
const f32 ShiftControl::KF_MIN_RPM_FOR_SHIFT_FX = 2000.0f;
// 0x820AA4F4 holds 215.0
const f32 ShiftControl::KF_DOWN_SHIFTING_REV_RAMP_TIME = 215.0f;
// 0x820AA4F8 holds 0.3
const f32 ShiftControl::KF_DOWN_SHFT_REATTACH_SCALE = 0.3f;
// 0x820AA4FC holds 800.0
const f32 ShiftControl::KF_UP_SHIFTING_ENGAGING_REATTACH_MAX_TIME = 800.0f;

// DWARF BrnShiftControl.cpp:31: extern, non-const, initialised at 0x82F2CC58 (.data, 0.3f).
f32 KF_BOOSTING_SHIFT_SPEED_FACTOR = 0.3f;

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
    // DWARF local leShiftType (:164, EeShiftTypes) and call list burnoutglobaldata::ShiftPatterns / shiftpattern::
    // ChangeWithDefault. ARTIST 0x82699594..0x826995D0 reads the module and the vehicle attributes with no null test and
    // stores neither shift state (the constructor's values stand).
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    EeShiftTypes leShiftType = mpPhysicsControl->GetVehicleEngineAttributes().ShiftPatternType();
    mShiftingPatternData.ChangeWithDefault(GetBrnLogicModule()->GetGlobalData().ShiftPatterns(leShiftType));
    miRaceCarIndex = static_cast<s32>(mpPhysicsControl->GetAttachInfo().miVehicleIndex);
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
    // PS3 BrnShiftControl.cpp:373 calls EndShifting first (ARTIST inlines its stores, 0x826B3178..0x826B31AC), :375 stores
    // the activator, :377 leaves below 2000 rpm; no null tests (ARTIST 0x826B318C..0x826B31C0), no mfLastUpShift store.
    EndShifting();
    mpShiftingActivator = lpShiftingActivator;
    if (mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent() < KF_MIN_RPM_FOR_SHIFT_FX)
        return;

    meShiftState = E_SHFT_UP_DISENGAGE;
    meShiftStageChanged = E_SHFT_UP_DISENGAGE;
    mfRPMAtShift = lpShiftingActivator->GetStartRPM();

    // DWARF local lfUpDisengageFallTime (:387); PS3 :388 tests IsBoosting, :390 scales by KF_BOOSTING_SHIFT_SPEED_FACTOR
    // (ARTIST 0x826B31F4..0x826B3208), :394 is the unscaled arm.
    f32 lfUpDisengageFallTime;
    if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent())
        lfUpDisengageFallTime = mShiftingPatternData.UpDisengageFallTime() * KF_BOOSTING_SHIFT_SPEED_FACTOR;
    else
        lfUpDisengageFallTime = mShiftingPatternData.UpDisengageFallTime();
    mInterpShiftRPM.Initialize(mfRPMAtShift,
        mfRPMAtShift - mShiftingPatternData.UpDisengageFallRpm(),
        lfUpDisengageFallTime, CgsSound::Utils::Curve::E_LINEAR);
    // PS3 :397 passes the same constant three times; ARTIST stores 1.0 (0x82001C98) as the finish value (0x826B3278).
    mInterpShiftVol.Initialize(1.0f, 1.0f, 1.0f, CgsSound::Utils::Curve::E_LINEAR);
    mInterpShiftThrottle.Initialize(
        mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 0.0f, 100.0f,
        CgsSound::Utils::Curve::E_LINEAR);
    mbNeed_DisengageSnd = true;
}

void ShiftControl::BeginDownShift(IShiftingActivator* lpShiftingActivator)
{
    // PS3 :417 leaves in gear 0, :422 while a down shift runs (ARTIST 0x826B32E8..0x826B32FC compares 4, 5, 6 in turn),
    // :430 EndShifting (inlined), :432 the activator, :434 / :435 the stage, :437 the start rpm, :438 the time stamp,
    // :439 DWARF local lfTargetRPM; no null tests (ARTIST 0x826B32D4..0x826B32DC).
    if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() == 0)
        return;
    if (meShiftState == E_SHFT_DOWN_DISENGAGE || meShiftState == E_SHFT_DOWN_ENGAGING_RISE ||
        meShiftState == E_SHFT_DOWN_ENGAGING_FALL)
        return;

    EndShifting();
    mpShiftingActivator = lpShiftingActivator;
    meShiftState = E_SHFT_DOWN_DISENGAGE;
    meShiftStageChanged = E_SHFT_DOWN_DISENGAGE;
    mfRPMAtShift = lpShiftingActivator->GetStartRPM();
    mfLastUpShift = mfRunningTime;
    // The call is vtable slot 2 (ARTIST 0x826B3360 `lwz r11,8(r11)`; PS3 0x82F704 `lwz r10,8(r9)`), the interface's third
    // member GetRiseFromRPM, not slot 1 (GetTargetRPM).
    // PS3 :440 subtracts DownDisengageFallRpm (+0xEC) in the same statement (ARTIST 0x826B3350 loads the pattern pointer
    // before the call, 0x826B3370 reads +0xEC after it).
    f32 lfTargetRPM = mpShiftingActivator->GetRiseFromRPM() - mShiftingPatternData.DownDisengageFallRpm();

    // The clamp bounds are 1000.0 (0x82009E10) and 10000.0 (0x82005D9C).
    mInterpShiftRPM.Initialize(mfRPMAtShift, rw::math::vpu::Clamp(lfTargetRPM, 1000.0f, 10000.0f),
        mShiftingPatternData.DownDisengageFallTime(), CgsSound::Utils::Curve::E_LINEAR);
    // PS3 :448 passes the same constant three times (ARTIST stores 1.0 as the finish value, 0x826B33FC).
    mInterpShiftVol.Initialize(1.0f, 1.0f, 1.0f, CgsSound::Utils::Curve::E_LINEAR);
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
            f32 lfEngageFactor = CgsSound::Utils::GetValueFromSpline(lfTVal, mShiftingPatternData.UpEngageCurve());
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
    // DWARF locals :761 liCurrentGear, :763 lfRPMAmp, :764 lfGainAmp. PS3 :763 / :764 start from the first-gear amplitudes
    // (ARTIST 0x82699618..0x82699620 loads 0xB4 / 0xD4 before the compare); :766 / :771 / :776 / :781 / :786 compare the gear
    // with 2, 3, 4, 5 and 6 in turn and each arm sets the rpm amplitude of its gear and the SECOND gear's gain amplitude
    // (ARTIST 0x82699670 loads 0xD0 for every arm); :793 switches the LFO on, :794 / :795 start the two decays from the
    // amplitudes, :797 / :798 store the two frequencies. The amplitudes themselves are not stored here (no 0x68 / 0x70
    // store in ARTIST): PostShiftFX_Update copies them from the decays.
    s32 liCurrentGear = mpPhysicsControl->GetPhysicsData().mGear.GetCurrent();
    f32 lfRPMAmp = mShiftingPatternData.LfoRpmAmplitude1stGear();
    f32 lfGainAmp = mShiftingPatternData.LfoGainAmplitude1stGear();
    if (liCurrentGear == 2)
    {
        lfRPMAmp = mShiftingPatternData.LfoRpmAmplitude2ndGear();
        lfGainAmp = mShiftingPatternData.LfoGainAmplitude2ndGear();
    }
    else if (liCurrentGear == 3)
    {
        lfRPMAmp = mShiftingPatternData.LfoRpmAmplitude3rdGear();
        lfGainAmp = mShiftingPatternData.LfoGainAmplitude2ndGear();
    }
    else if (liCurrentGear == 4)
    {
        lfRPMAmp = mShiftingPatternData.LfoRpmAmplitude4thGear();
        lfGainAmp = mShiftingPatternData.LfoGainAmplitude2ndGear();
    }
    else if (liCurrentGear == 5)
    {
        lfRPMAmp = mShiftingPatternData.LfoRpmAmplitude5thGear();
        lfGainAmp = mShiftingPatternData.LfoGainAmplitude2ndGear();
    }
    else if (liCurrentGear == 6)
    {
        lfRPMAmp = mShiftingPatternData.LfoRpmAmplitude6thGear();
        lfGainAmp = mShiftingPatternData.LfoGainAmplitude2ndGear();
    }
    meShift_LFO = E_SHIFT_LFO_ON;
    mInterpRPM_LFODecay.Initialize(lfRPMAmp, 0.0f, mShiftingPatternData.LfoRpmDecayTime(), CgsSound::Utils::Curve::E_LINEAR);
    mInterpVol_LFODecay.Initialize(lfGainAmp, 0.0f, mShiftingPatternData.LfoGainDecayTime(), CgsSound::Utils::Curve::E_LINEAR);
    mfVOL_LFO_FRQ = mShiftingPatternData.LfoGainFrequency();
    mfRPM_LFO_FRQ = mShiftingPatternData.LfoRpmFrequency();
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
    // The PS3 line table (BrnShiftControl.cpp:671..681) runs PostShiftFX_End first (:673), then the stage (:675), the state
    // (:676), mfRPMAtShift (:678) and the activator (:679); ARTIST's inlined copies store in that order (0x826B3190..0x826B31B0).
    PostShiftFX_End();
    meShiftStageChanged = E_SHFT_NONE;
    meShiftState = E_SHFT_NONE;
    mfRPMAtShift = 0.0f;
    mpShiftingActivator = 0;
}

void ShiftControl::UpdateGearShiftState(f32 lfDeltaTime)
{
    if (meShiftState == E_SHFT_NONE)
        return;
    UpdateRPM(lfDeltaTime);
    UpdateThrottle(lfDeltaTime);
    mInterpShiftVol.Update(lfDeltaTime);
    PostShiftFX_Update(lfDeltaTime);

    // ARTIST 0x826E386C..0x826E3890 is a jump table over the stage (1..7, default leaves); each arm below starts at its
    // table entry (0x826E3894..0x826E38AC). The PS3 line table orders the arms :485 switch, :497..:540 up, :549 LFO, :558
    // down-disengage, :589 down-rise, :622 fall, :648 reattach. One break per case label keeps the table.
    switch (meShiftState)
    {
    case E_SHFT_UP_DISENGAGE:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = E_SHFT_UP_ENGAGING;
            meShiftStageChanged = E_SHFT_UP_ENGAGING;
            // DWARF locals :497 lfStartRPM, :500 lfTVal, :501 lfEngageFactor, :505 lfEngageDuration. ARTIST evaluates the
            // curve at t = 0 (the zero Vector3 stored at 0x826E38E0..0x826E38F0, TransformPoint 0x826E3914..0x826E3934,
            // the Y lane read back at 0x826E394C), scales UpEngageRpm (+0x84) by it and adds the target rpm.
            f32 lfStartRPM;
            f32 lfTVal = 0.0f;
            f32 lfEngageFactor = CgsSound::Utils::GetValueFromSpline(lfTVal, mShiftingPatternData.UpEngageCurve());
            // The clamp bounds are 1000.0 (0x82009E10) and 10000.0 (0x82005D9C).
            lfStartRPM = rw::math::vpu::Clamp(mpShiftingActivator->GetTargetRPM() + lfEngageFactor * mShiftingPatternData.UpEngageRpm(), 1000.0f, 10000.0f);
            f32 lfEngageDuration = mShiftingPatternData.UpEngageTime();
            if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent())
                lfEngageDuration *= KF_BOOSTING_SHIFT_SPEED_FACTOR;
            mInterpShiftRPM.Initialize(lfStartRPM, lfStartRPM, lfEngageDuration, CgsSound::Utils::Curve::E_POWER);
            mInterpShiftThrottle.Initialize(mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(),
                                            mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 0.0f,
                                            CgsSound::Utils::Curve::E_LINEAR);
            mInterpShiftVol.Initialize(1.0f + mShiftingPatternData.UpEngageAttackGain(), 1.0f,
                                       mShiftingPatternData.UpEngageAttackTime(), CgsSound::Utils::Curve::E_LINEAR);
            PostShiftFX_Init();
            PostShiftFX_Update(lfDeltaTime);
        }
        break;
    case E_SHFT_UP_ENGAGING:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = E_SHFT_UP_LFO;
            meShiftStageChanged = E_SHFT_UP_LFO;
        }
        break;
    case E_SHFT_UP_LFO:
        // PS3 :549: both decay lines finished, or the LFO already off (ARTIST 0x826E3A88..0x826E3AB0).
        if ((mInterpRPM_LFODecay.IsFinished() && mInterpVol_LFODecay.IsFinished()) || meShift_LFO == E_SHIFT_LFO_NONE)
            EndShifting();
        break;
    case E_SHFT_DOWN_DISENGAGE:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = E_SHFT_DOWN_ENGAGING_RISE;
            meShiftStageChanged = E_SHFT_DOWN_ENGAGING_RISE;
            // DWARF locals :563 lfLength, :575 lfTargetRPM, :579 lfPreviousRPM.
            f32 lfLength = mShiftingPatternData.DownEngageRiseTime();
            if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() < 2)
                lfLength *= 0.7f; // 0.7 at 0x82004C68
            f32 lfTargetRPM = mpShiftingActivator->GetTargetRPM() + mShiftingPatternData.DownEngageRiseRpm();
            f32 lfPreviousRPM = mInterpShiftRPM.GetValueFloat();
            // The clamp bounds are 1000.0 (0x82009E10) and 10000.0 (0x82005D9C).
            mInterpShiftRPM.Initialize(lfPreviousRPM, rw::math::vpu::Clamp(lfTargetRPM, 1000.0f, 10000.0f), lfLength,
                                       CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            // 215.0 is a literal here (folded with 0.001 into 0x820B5A28, 0.215); ARTIST's 0x820AA4F4 is the constant member.
            mInterpShiftThrottle.Initialize(0.0f, 1.0f, 215.0f, CgsSound::Utils::Curve::E_LINEAR);
        }
        break;
    case E_SHFT_DOWN_ENGAGING_RISE:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = E_SHFT_DOWN_ENGAGING_FALL;
            meShiftStageChanged = E_SHFT_DOWN_ENGAGING_FALL;
            // DWARF locals :595 lfLength, :607 lfPreviousRPM, :610 lfFallTimeToUse, :611 lfPreviousThrottle. PS3 :608 and
            // :612 both read the pattern value at +0xE8 (ARTIST 0x826E3C08 / 0x826E3C58).
            f32 lfLength = mShiftingPatternData.DownEngageFallTime();
            if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() < 2)
                lfLength *= 0.7f; // 0.7 at 0x82004C68
            f32 lfPreviousRPM = mInterpShiftRPM.GetValueFloat();
            mInterpShiftRPM.Initialize(lfPreviousRPM, lfPreviousRPM - mShiftingPatternData.DownDisengageFallTime(), lfLength,
                                       CgsSound::Utils::Curve::E_LINEAR);
            f32 lfFallTimeToUse = rw::math::vpu::Min(mShiftingPatternData.DownDisengageFallTime(), KF_DOWN_SHIFTING_REV_RAMP_TIME);
            f32 lfPreviousThrottle = mInterpShiftThrottle.GetValueFloat();
            mInterpShiftThrottle.Initialize(lfPreviousThrottle, 0.0f, lfFallTimeToUse, CgsSound::Utils::Curve::E_LINEAR);
        }
        break;
    case E_SHFT_DOWN_ENGAGING_FALL:
        if (mInterpShiftRPM.IsFinished())
        {
            meShiftState = E_SHFT_DOWN_ENGAGING_REATTACH;
            meShiftStageChanged = E_SHFT_DOWN_ENGAGING_REATTACH;
            // DWARF locals :627 lfPreviousRPM, :630 lfTargetRPM, :636 lfAttachTime; the clamp runs 0 .. 800 (0x820AA4FC) after
            // the 0.3 scale (0x820AA4F8).
            f32 lfPreviousRPM = mInterpShiftRPM.GetValueFloat();
            f32 lfTargetRPM = mpShiftingActivator->GetTargetRPM();
            f32 lfAttachTime = rw::math::vpu::Clamp(rw::math::vpu::Abs(lfTargetRPM - lfPreviousRPM) * KF_DOWN_SHFT_REATTACH_SCALE,
                                                    0.0f, KF_UP_SHIFTING_ENGAGING_REATTACH_MAX_TIME);
            mInterpShiftRPM.Initialize(lfPreviousRPM, lfTargetRPM, lfAttachTime, CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            // 60.0 (0x82004C6C) folds with 0.001 into 0x820047B8 (0.06).
            mInterpShiftThrottle.Initialize(0.0f, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 60.0f,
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
