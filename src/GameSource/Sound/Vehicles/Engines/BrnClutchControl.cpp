#include "GameSource/Sound/Vehicles/Engines/BrnClutchControl.h"

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Clamp
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnHybridExhaustControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"
#include "GameSource/Sound/BrnDebugComponent.h"

#include <algorithm>
#include <cmath>
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_CLUTCHCONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnClutchControl.cpp"

extern s32 KI_DEBUG_PRINT_ENGINE_INFO; // X360 dword_82FFB854
extern s32 gDebugAIDriverPlayer;       // DWARF BrnSoundLogicModule.cpp:84, ARTIST .bss 0x82FFB81C

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// DWARF BrnClutchControl.cpp:26..:68: the tuning floats are external-linkage globals (`extern float32_t`), read from
// memory at each use. ARTIST .data 0x82F2CC88..0x82F2CCC8 holds the seventeen non-zero ones in this order; the two zero
// high-damage window limits (:60 / :61) sit in .bss (0x82FFB87C / 0x82FFB880: GenerateDamagedWindow is their only reader
// and nothing writes them).
f32 KF_DELTA_THROTTLE_THRESHOLD = 0.1f;                                   // :26
f32 KF_RPM_DROP_FOR_BOOST = 3000.0f;                                      // :28
f32 KF_CLUTCH_FROM_IDLE_RPM_SPIKE = 7000.0f;                              // :30
f32 KF_CLUTCH_FROM_IDLE_RPM_SPIKE_TIME = 350.0f;                          // :31
f32 KF_CLUTCH_FROM_IDLE_RPM_RESUME_TIME = 700.0f;                         // :33
f32 KF_MIN_DRIFTING_FACTOR_FOR_SHIFT = 1.0f;                              // :35
f32 KF_MIN_TIME_BETWEEN_UPSHIFTS = 3.0f;                                  // :37
f32 KF_CLIMB_TIME_DURING_BOOST = 0.08f;                                   // :39
f32 KF_DAMAGE_THROTTLE_OFF_TIME_MIN = 0.01f;                              // :44
f32 KF_DAMAGE_THROTTLE_OFF_TIME_MAX = 0.1f;                               // :45
f32 KF_DAMAGE_THROTTLE_ON_TIME_MIN = 0.01f;                               // :47
f32 KF_DAMAGE_THROTTLE_ON_TIME_MAX = 0.2f;                                // :48
f32 KF_DAMAGE_THROTTLE_WINDOW_ON_TIME_MIN = 1.0f;                         // :52
f32 KF_DAMAGE_THROTTLE_WINDOW_ON_TIME_MAX = 2.0f;                         // :53
f32 KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MIN_LOWDAMAGE = 5.0f;              // :56
f32 KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MAX_LOWDAMAGE = 7.0f;              // :57
f32 KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MIN_HIGHDAMAGE = 0.0f;             // :60
f32 KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MAX_HIGHDAMAGE = 0.0f;             // :61
f32 KF_DAMAGE_DEBUG = -1.0f;                                              // :68

// ARTIST 0x82F2F5C8: {0x10030, "ClutchControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> ClutchControl::sTypeInfo(
    0x10030, "ClutchControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &ClutchControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* ClutchControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* ClutchControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* ClutchControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

ClutchControl::ClutchControl()
    : mpPhysicsControl(0)
    , mpEngineControl(0)
    , mpShiftControl(0)
    , mpHybridExhaustControl(0)
    , mpWheelControl(0)
    , mVehicleEngineAttributes()
    , meClutchState(E_CLUTCH_STATE_NONE)
    , mfLastClutchAttack(0.0f)
    , mfLastIdleClutch(0.0f)
    , mfElapsedTimeOfInfiniteGears(0.0f)
    , meDrivingState(E_DRIVING_STATE_REGULAR)
    , mfMaxIncrement(0.0f)
    , mfRandomTarget(0.0f)
    , mfRPMBeforeShift(0.0f)
    , mfDamageEngineAmount(0.0f)
{
    // PS3 BrnClutchControl.cpp:114 / ARTIST 0x826CD4D0: the member-init list zeroes 0xC0 and 0x100..0x10C and never touches
    // mfDamageThrottleAmount (0x110); Attach sets it to 1.0.
    mRandom.Construct();
}

ClutchControl::~ClutchControl() {}

CgsSound::Logic::EffectControl* ClutchControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) ClutchControl();
    else
        return new (sTypeInfo.typeName, true) ClutchControl();
}

s32 ClutchControl::GetController(s32 aiSlot)
{
    // ARTIST 0x82684C78: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 4;
    case 2:
        return 2;
    case 3:
        return 5;
    case 4:
        return 1;
    default:
        return -1;
    }
}

void ClutchControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82684CE0: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<PhysicsControl*>(apController);
        break;
    case 4:
        mpEngineControl = static_cast<EngineControl*>(apController);
        break;
    case 2:
        mpShiftControl = static_cast<ShiftControl*>(apController);
        break;
    case 5:
        mpHybridExhaustControl = static_cast<HybridExhaustControl*>(apController);
        break;
    case 1:
        mpWheelControl = static_cast<BrnSound::Vehicles::Wheels::WheelControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_CLUTCHCONTROL_CPP_FILE, 262);
        break;
    }
}

bool ClutchControl::Attach()
{
    // PS3 BrnClutchControl.cpp:148..:176; ARTIST 0x826E4020 inlines EffectBase::Attach (the attach count and the +0x24
    // state), dereferences the physics control with no null test, and ends in the two damage generators.
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    const u64 luKey = mpPhysicsControl->GetEngineComponentKey(
        BrnSound::Vehicles::VehicleState::E_EXHAUST);
    mVehicleEngineAttributes.Change(Attrib::FindCollectionWithDefault(
        0x7F161D94482CB3BFull, luKey));

    mfRPMBeforeShift = 0.0f;
    mfDamageEngineAmount = 0.0f;
    mfDamageThrottleAmount = 1.0f;
    // DWARF luiSeed: two draws of the sound module's own generator (ARTIST 0x826E407C..0x826E4110), the first as the high word.
    u64 luiSeed = static_cast<u64>(static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
        ->GetRandomGenerator().RandomUInt()) << 32;
    luiSeed |= static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetRandomGenerator().RandomUInt();
    mDamagedThrottle.Construct(luiSeed,
        CgsSound::Utils::MinMax(KF_DAMAGE_THROTTLE_ON_TIME_MIN, KF_DAMAGE_THROTTLE_ON_TIME_MAX),
        CgsSound::Utils::MinMax(KF_DAMAGE_THROTTLE_OFF_TIME_MIN, KF_DAMAGE_THROTTLE_OFF_TIME_MAX));
    GenerateDamagedWindow();
    return true;
}

// DWARF BrnClutchControl.cpp:748 / :779 / :818 / :864. ARTIST 0x82699CD0..0x82699F60: the effect's state id gates all four
// (lhz 0x18 / clrlwi 24), the physics and shift controls are dereferenced without a null test, the throttle threshold is
// the extern KF_DELTA_THROTTLE_THRESHOLD (read from .data 0x82F2CC88), and each early exit is its own `return false`.
bool ClutchControl::ShouldBeginClutchAttack()
{
    if (GetStateId() != 1)
        return false;
    if (mpPhysicsControl->GetPhysicsData().mDeltaThrottle.GetAverage() < KF_DELTA_THROTTLE_THRESHOLD)
        return false;
    if (mpShiftControl->IsActive())
        return false;
    if (mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent() < 3000.0f)
        return false;
    if (mfRunningTime - mfLastClutchAttack < 2.0f)
        return false;
    return true;
}

bool ClutchControl::ShouldBeginIdleClutch()
{
    if (GetStateId() != 1)
        return false;
    if (mpPhysicsControl->GetPhysicsData().mDeltaThrottle.GetAverage() < KF_DELTA_THROTTLE_THRESHOLD)
        return false;
    if (mpShiftControl->IsActive())
        return false;
    if (mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent() > 3000.0f)
        return false;
    if (mfRunningTime - mfLastIdleClutch < 2.0f)
        return false;
    return true;
}

// DWARF BrnSoundLogicModule.cpp:84 `extern int32_t gDebugAIDriverPlayer` (ARTIST .bss 0x82FFB81C): a debug switch that
// hands the player's car to the AI driver; ARTIST's boost-attack test refuses while it is set.
bool ClutchControl::ShouldBeginBoostAttack()
{
    if (GetStateId() != 1)
        return false;
    if (gDebugAIDriverPlayer != 0)
        return false;
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    if (!lrPhysics.IsBoosting.GetCurrent() || lrPhysics.IsBoosting.GetPrevious()
        || lrPhysics.mDeltaThrottle.GetAverage() > KF_DELTA_THROTTLE_THRESHOLD
        || lrPhysics.mNormalizedRpm.GetCurrent() < 3000.0f)
        return false;
    return !mpShiftControl->IsActive();
}

bool ClutchControl::ShouldBeginInfiniteGearRise()
{
    // The authored per-driving-state limit is selected with the runtime index (ARTIST lvsl / vperm over the Vector4).
    if (mVehicleEngineAttributes.INF_MaxRpmBeforeStart()[meDrivingState]
        > mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent())
        return false;
    if (!mpPhysicsControl->GetPhysicsData().mIsAccelerating.GetCurrent())
        return false;
    if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() < 5)
        return false;
    if (mpShiftControl->IsActive() && !IsInfiniteGears())
        return false;
    return true;
}

void ClutchControl::UpdateParams(f32 lf32TimeStep)
{
    // ARTIST 0x826FC448.
    meDrivingState = mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent() ? E_DRIVING_STATE_BOOST : E_DRIVING_STATE_REGULAR;

    SetMixerInputValue(0, 0);
    SetMixerInputValue(1, 0);
    SetMixerInputValue(2, IsInfiniteGears() ? 0x7FFF : 0);

    if (meClutchState == E_CLUTCH_STATE_NONE)
    {
        if (ShouldBeginClutchAttack())
        {
            meClutchState = E_CLUTCH_STATE_ATTACK_BEGIN;
            SetMixerInputValue(1, 0x7FFF);
            if (KI_DEBUG_PRINT_ENGINE_INFO && GetStateId() == 1)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "<----- meClutchState: E_CLUTCH_STATE_ATTACK_BEGIN   ----->\n";
            }
        }
        else if (ShouldBeginIdleClutch())
        {
            meClutchState = E_CLUTCH_STATE_IDLE_BEGIN;
            if (KI_DEBUG_PRINT_ENGINE_INFO && GetStateId() == 1)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "<----- meClutchState: E_CLUTCH_STATE_IDLE_BEGIN   ----->\n";
            }
        }
    }

    if (ShouldBeginBoostAttack())
    {
        meClutchState = E_CLUTCH_STATE_BOOST;
        mpShiftControl->BeginDownShift(this);
        SetMixerInputValue(0, 0x7FFF);
        if (KI_DEBUG_PRINT_ENGINE_INFO && GetStateId() == 1)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "<----- meClutchState: E_CLUTCH_STATE_BOOST   ----->\n";
        }
    }

    if (ShouldBeginInfiniteGearRise() && meClutchState == E_CLUTCH_STATE_NONE)
    {
        meClutchState = E_CLUTCH_STATE_INIFINITE_GEAR;

        f32 lfTimeMultiplier = mRandom.RandomFloat(1.0f, mVehicleEngineAttributes.INF_TimeMulti()[meDrivingState]);
        f32 lfRpmTimeBeforeReachingMaxSpeed = mVehicleEngineAttributes.INF_TimeBeforeReachingMaxSpeed()[meDrivingState];
        mfMaxIncrement = lfTimeMultiplier * lfRpmTimeBeforeReachingMaxSpeed * 3000.0f;   // ARTIST 0x82058954

        f32 lfCurrentRPM = mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent();
        mInterpRPM.Initialize(lfCurrentRPM, lfCurrentRPM, 10.0f, CgsSound::Utils::Curve::E_LINEAR);
        mfRPMBeforeShift = mVehicleEngineAttributes.INF_MaxRpmBeforeShift()[meDrivingState];

        if (KI_DEBUG_PRINT_ENGINE_INFO && GetStateId() == 1)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "<----- meClutchState: E_CLUTCH_STATE_INIFINITE_GEAR ----->\n";
        }
    }
    else if (!ShouldBeginInfiniteGearRise() && meClutchState == E_CLUTCH_STATE_INIFINITE_GEAR)
    {
        meClutchState = E_CLUTCH_STATE_NONE;
    }

    UpdateClutchState(lf32TimeStep);
    UpdateDamagedEngine(lf32TimeStep);
}

void ClutchControl::UpdateClutchState(f32 lf32TimeStep)
{
    // ARTIST 0x826CD830. Every arm but NONE stores its own state first; ATTACK_BEGIN, IDLE_BEGIN and IDLE_REVING run on
    // into the next arm.
    if (meClutchState == E_CLUTCH_STATE_NONE)
    {
        return;
    }

    switch (meClutchState)
    {
    case E_CLUTCH_STATE_ATTACK_BEGIN:
    {
        meClutchState = E_CLUTCH_STATE_ATTACK_BEGIN;
        mfLastClutchAttack = mfRunningTime;
        mInterpThrottle.Initialize(1.0f, 1.0f, 10.0f, CgsSound::Utils::Curve::E_LINEAR);
        f32 lfRpmToStart = rw::math::vpu::Clamp(mpEngineControl->GetAudioRPM().GetCurrent() + 1000.0f, 1000.0f, 10000.0f);
        mInterpRPM.Initialize(lfRpmToStart, mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent(), 190.0f,
                              CgsSound::Utils::Curve::E_POWER);
        mInterpVol.Initialize(1.4f, 1.0f, 190.0f, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
    }
    case E_CLUTCH_STATE_ATTACK_UPDATE:
        meClutchState = E_CLUTCH_STATE_ATTACK_UPDATE;
        mInterpRPM.Update(lf32TimeStep, mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent());
        mInterpThrottle.Update(lf32TimeStep);
        mInterpVol.Update(lf32TimeStep);
        if (mInterpRPM.IsFinished() && mInterpThrottle.IsFinished() && mInterpVol.IsFinished())
        {
            meClutchState = E_CLUTCH_STATE_NONE;
        }
        break;

    case E_CLUTCH_STATE_IDLE_BEGIN:
    {
        meClutchState = E_CLUTCH_STATE_IDLE_BEGIN;
        mInterpThrottle.Initialize(mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 1.0f, 200.0f,
                                   CgsSound::Utils::Curve::E_LINEAR);
        f32 lfRpmToTarget = rw::math::vpu::Clamp(mpEngineControl->GetAudioRPM().GetCurrent() + KF_CLUTCH_FROM_IDLE_RPM_SPIKE,
                                                 1000.0f, 10000.0f);
        mInterpRPM.Initialize(mpEngineControl->GetAudioRPM().GetCurrent(), lfRpmToTarget, KF_CLUTCH_FROM_IDLE_RPM_SPIKE_TIME,
                              CgsSound::Utils::Curve::E_EQ_PWR_SQ);
        mInterpVol.Initialize(1.0f, 1.3f, 100.0f, CgsSound::Utils::Curve::E_LINEAR);
    }
    case E_CLUTCH_STATE_IDLE_REVING:
        meClutchState = E_CLUTCH_STATE_IDLE_REVING;
        mInterpRPM.Update(lf32TimeStep);
        mInterpThrottle.Update(lf32TimeStep);
        mInterpVol.Update(lf32TimeStep);
        if (!mInterpRPM.IsFinished() || !mInterpThrottle.IsFinished() || !mInterpVol.IsFinished())
        {
            break;
        }
        mInterpThrottle.Initialize(1.0f, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 100.0f,
                                   CgsSound::Utils::Curve::E_LINEAR);
        mInterpRPM.Initialize(mInterpRPM.GetValueFloat(), mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent(),
                              KF_CLUTCH_FROM_IDLE_RPM_RESUME_TIME, CgsSound::Utils::Curve::E_EQ_PWR_SQ);
        mInterpVol.Initialize(mInterpVol.GetValueFloat(), 1.0f, 100.0f, CgsSound::Utils::Curve::E_LINEAR);

    case E_CLUTCH_STATE_IDLE_DISENGAGE:
        meClutchState = E_CLUTCH_STATE_IDLE_DISENGAGE;
        mInterpRPM.Update(lf32TimeStep, mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent());
        mInterpThrottle.Update(lf32TimeStep, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent());
        mInterpVol.Update(lf32TimeStep);
        if (mInterpRPM.IsFinished() && mInterpThrottle.IsFinished() && mInterpVol.IsFinished())
        {
            meClutchState = E_CLUTCH_STATE_NONE;
        }
        break;

    case E_CLUTCH_STATE_INTERRUPT:
        meClutchState = E_CLUTCH_STATE_INTERRUPT;
        break;

    case E_CLUTCH_STATE_INIFINITE_GEAR:
    {
        meClutchState = E_CLUTCH_STATE_INIFINITE_GEAR;

        f32 lfNewRpm;
        if (mpShiftControl->IsActive())
        {
            lfNewRpm = mpShiftControl->GetShiftingRPM();
        }
        else
        {
            f32 lfIncrementToUse = (1.0f - mpPhysicsControl->GetPhysicsData().mDrifting.GetCurrent()) * mfMaxIncrement;
            // The limit of EngineControl::UpdateRPM (rise, then fall), written out: the new value stands in it without brackets, so
            // the fall reads `current - current + increment`, and ARTIST compares the bare increment with 999 (0x826CDCF8).
            // 999.0f is ARTIST 0x820AF234.
            lfNewRpm = ((mInterpRPM.GetValueFloat() + lfIncrementToUse * lf32TimeStep - mInterpRPM.GetValueFloat() > lfIncrementToUse * lf32TimeStep)
                ? (mInterpRPM.GetValueFloat() + lfIncrementToUse * lf32TimeStep)
                : ((mInterpRPM.GetValueFloat() - mInterpRPM.GetValueFloat() + lfIncrementToUse * lf32TimeStep > 999.0f)
                    ? (mInterpRPM.GetValueFloat() - 999.0f)
                    : mInterpRPM.GetValueFloat() + lfIncrementToUse * lf32TimeStep));
        }

        mInterpRPM.Initialize(lfNewRpm, lfNewRpm, 10.0f, CgsSound::Utils::Curve::E_LINEAR);
        mInterpThrottle.Initialize(mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(),
                                   mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent(), 10.0f, CgsSound::Utils::Curve::E_LINEAR);
        mInterpVol.Initialize(1.0f, 1.0f, 10.0f, CgsSound::Utils::Curve::E_LINEAR);

        if (lfNewRpm > mfRPMBeforeShift &&
            !mpShiftControl->IsActive() &&
            mpShiftControl->GetLastUpShiftTime() + KF_MIN_TIME_BETWEEN_UPSHIFTS < mfRunningTime &&
            mpPhysicsControl->GetPhysicsData().mDrifting.GetCurrent() < KF_MIN_DRIFTING_FACTOR_FOR_SHIFT)
        {
            f32 lfTimeMultiplier = mRandom.RandomFloat(1.0f, mVehicleEngineAttributes.INF_TimeMulti()[meDrivingState]);
            f32 lfRpmTimeBeforeReachingMaxSpeed = meDrivingState == E_DRIVING_STATE_REGULAR
                ? static_cast<f32>(mVehicleEngineAttributes.INF_TimeBeforeReachingMaxSpeed()[meDrivingState])
                : KF_CLIMB_TIME_DURING_BOOST;
            mfMaxIncrement = lfRpmTimeBeforeReachingMaxSpeed * lfTimeMultiplier * 3000.0f;   // ARTIST 0x82058954

            f32 lfDropToRPM = mVehicleEngineAttributes.INF_MaxRpmBeforeShift()[meDrivingState]
                            - mVehicleEngineAttributes.INF_RpmDrop()[meDrivingState];
            mfRandomTarget = mRandom.RandomFloat(lfDropToRPM,
                mVehicleEngineAttributes.INF_RpmDrop()[meDrivingState] * mVehicleEngineAttributes.INF_RpmDropPercentage()[meDrivingState] + lfDropToRPM);
            mfRandomTarget += mpWheelControl->GetAudioRPM();
            mfRPMBeforeShift = mRandom.RandomFloat(mVehicleEngineAttributes.INF_MaxRpmBeforeShift()[meDrivingState],
                mVehicleEngineAttributes.INF_MaxRpmBeforeShift()[meDrivingState]
                    - mVehicleEngineAttributes.INF_RpmDropPercentage()[meDrivingState + E_MAX_DRIVING_STATES] * mVehicleEngineAttributes.INF_RpmDrop()[meDrivingState]);
            mInterpRPM.Reset(mfRandomTarget);
            mpShiftControl->BeginUpShift(this);
        }
        break;
    }

    case E_CLUTCH_STATE_BOOST:
        meClutchState = E_CLUTCH_STATE_BOOST;
        if (!mpShiftControl->IsActive())
        {
            meClutchState = E_CLUTCH_STATE_NONE;
        }
        break;
    }
}

f32 ClutchControl::GetStartRPM()
{
    // ARTIST 0x82699F68 reads the engine's audio RPM with no null test.
    return mpEngineControl->GetAudioRPM().GetCurrent();
}

f32 ClutchControl::GetTargetRPM()
{
    if (IsInfiniteGears())
        return mfRandomTarget;
    // ARTIST 0x82684E18 tail-calls the engine control's slot with no null test and no fallback value.
    return mpEngineControl->GetTargetRPM();
}

f32 ClutchControl::GetRiseFromRPM()
{
    // ARTIST 0x82699F78 reads the engine's audio RPM directly (no virtual GetStartRPM call; DWARF lists no call
    // here, as for WheelControl::GetRiseFromRPM) and subtracts the literal 3000.0f at 0x82F2CC8C.
    return mpEngineControl->GetAudioRPM().GetCurrent() - 3000.0f;
}

// DWARF BrnClutchControl.cpp:676..:698; PS3 0x839260 (:682 / :688 two Slopes over the damage amount, :696 the window):
// the window stays open for KF_DAMAGE_THROTTLE_WINDOW_ON_TIME_MIN..MAX and closes for a time that slopes from the low-damage
// range to the high-damage range as mfDamageEngineAmount goes from 0 to 1.
void ClutchControl::GenerateDamagedWindow()
{
    CgsSound::Utils::Slope lDamageOffTimeMin(0.0f, 1.0f, KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MIN_LOWDAMAGE,
                                             KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MIN_HIGHDAMAGE);   // DWARF :678
    CgsSound::Utils::Slope lDamageOffTimeMax(0.0f, 1.0f, KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MAX_LOWDAMAGE,
                                             KF_DAMAGE_THROTTLE_WINDOW_OFF_TIME_MAX_HIGHDAMAGE);   // :684
    // DWARF :690 luiSeed: two draws of the sound module's own generator, the first as the high word (ARTIST 0x826CE17C..
    // 0x826CE1A4 advances module+0x13590 twice; the module is re-read for each draw, as in SweetenersEffect::Attach).
    u64 luiSeed = static_cast<u64>(static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
        ->GetRandomGenerator().RandomUInt()) << 32;
    luiSeed |= static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetRandomGenerator().RandomUInt();
    mDamagedWindow.Construct(luiSeed,                                                                // :696
        CgsSound::Utils::MinMax(KF_DAMAGE_THROTTLE_WINDOW_ON_TIME_MIN, KF_DAMAGE_THROTTLE_WINDOW_ON_TIME_MAX),
        CgsSound::Utils::MinMax(lDamageOffTimeMin.GetValue(mfDamageEngineAmount),
                                lDamageOffTimeMax.GetValue(mfDamageEngineAmount)));
}

// DWARF BrnClutchControl.cpp:623..:676 (_compile/BrnSoundUnity.cpp:27055: lpGameModeInterface :633, lResult :646, lMessage
// :654); ARTIST 0x826F1348: a change of the game mode's state clears the accumulated damage; while there is damage, no gear
// shift is running and the car is accelerating, the damage window is stepped and, on the frame it opens, the sound module
// is told (message 22, state manager 1, effect object 16, payload true). The throttle square wave is not stepped here.
void ClutchControl::UpdateDamagedEngine(f32 lfTimeStep)
{
    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =   // :633
        GetBrnLogicModule()->GetBrnInputStructure()->GetGameModeInterface();
    CGS_ASSERT_AT(lpGameModeInterface, "lpGameModeInterface", BRN_CLUTCHCONTROL_CPP_FILE, 634);
    if (lpGameModeInterface->GetCurrentState()->GetGameModeState() != lpGameModeInterface->GetPreviousState()->GetGameModeState())
        mfDamageEngineAmount = 0.0f;
    if (mfDamageEngineAmount > 0.0f)
    {
        if (!mpShiftControl->IsActive())
        {
            if (mpPhysicsControl->GetPhysicsData().mIsAccelerating.GetCurrent())
            {
                CgsSound::Utils::DataPoint<bool> lResult = mDamagedWindow.Update(lfTimeStep);   // :646
                if (lResult.GetCurrent() && lResult.HasChanged())
                {
                    CgsSound::Io::Message<bool> lMessage;                                          // :654
                    lMessage.Construct(22, 1, 0, 16, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
                    lMessage.mData = true;
                    GetBrnLogicModule()->PostMessage(lMessage);
                }
            }
        }
    }
}

void ClutchControl::Notify(const CgsSound::Io::MessageHeader* apkMessage)
{
    // ARTIST 0x826CE340 reads the event id with no null test of the message, tests 20 then 21 and lays the
    // id-21 reset first, the damage arm (id 20, 0x826CE370) after it: a switch with case 21 written first.
    switch (apkMessage->GetEventId())
    {
    case 21:
        mfDamageEngineAmount = 0.0f;
        GenerateDamagedWindow();
        break;
    case 20:
        {
            const CgsSound::Io::Message<f32>* lpDamage =
                static_cast<const CgsSound::Io::Message<f32>*>(apkMessage);
            mfDamageEngineAmount = lpDamage->mData;
            GenerateDamagedWindow();
        }
        break;
    }
}

// ARTIST 0x82F2F5D8: {0x20030, "AIClutchControl", ClutchControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> AIClutchControl::sTypeInfo(
    0x20030, "AIClutchControl", &BrnSound::Vehicles::Engines::ClutchControl::sTypeInfo, &AIClutchControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* AIClutchControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* AIClutchControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* AIClutchControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

AIClutchControl::AIClutchControl() : ClutchControl() {}
// (~AIClutchControl is implicit: see the header.)

CgsSound::Logic::EffectControl* AIClutchControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) AIClutchControl();
    else
        return new (sTypeInfo.typeName, true) AIClutchControl();
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
