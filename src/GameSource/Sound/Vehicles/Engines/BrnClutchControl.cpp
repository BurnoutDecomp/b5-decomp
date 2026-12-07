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

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

namespace
{

f32 Component(const Vector4& lrValue, s32 liIndex)
{
    switch (liIndex)
    {
    case 1: return lrValue.mV.y;
    case 2: return lrValue.mV.z;
    case 3: return lrValue.mV.w;
    default: return lrValue.mV.x;
    }
}
}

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
    , mfDamageThrottleAmount(1.0f)
{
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
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    CGS_ASSERT(mpPhysicsControl && mpEngineControl && mpShiftControl,
               "mpPhysicsControl && mpEngineControl && mpShiftControl");
    if (!mpPhysicsControl || !mpEngineControl || !mpShiftControl)
        return false;

    const u64 luKey = mpPhysicsControl->GetEngineComponentKey(
        BrnSound::Vehicles::VehicleState::E_EXHAUST);
    mVehicleEngineAttributes.Change(Attrib::FindCollectionWithDefault(
        0x7F161D94482CB3BFull, luKey));

    meClutchState = E_CLUTCH_STATE_NONE;
    mfDamageEngineAmount = 0.0f;
    mfDamageThrottleAmount = 0.0f;
    mfRPMBeforeShift = 0.0f;
    mDamagedThrottle.Construct(0xC87CD8C91AD0891Bull,
        CgsSound::Utils::MinMax(0.01f, 0.2f),
        CgsSound::Utils::MinMax(0.01f, 0.1f));
    GenerateDamagedWindow();
    return true;
}

bool ClutchControl::ShouldBeginClutchAttack() const
{
    if (GetInstanceId() != 1 || !mpPhysicsControl || !mpShiftControl)
        return false;
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    return lrPhysics.mDeltaThrottle.GetAverage() >= 0.1f &&
           !mpShiftControl->IsActive() &&
           lrPhysics.mNormalizedRpm.GetCurrent() >= 3000.0f &&
           mfRunningTime - mfLastClutchAttack >= 2.0f;
}

bool ClutchControl::ShouldBeginIdleClutch() const
{
    if (GetInstanceId() != 1 || !mpPhysicsControl || !mpShiftControl)
        return false;
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    return lrPhysics.mDeltaThrottle.GetAverage() >= 0.1f &&
           !mpShiftControl->IsActive() &&
           lrPhysics.mNormalizedRpm.GetCurrent() <= 3000.0f &&
           mfRunningTime - mfLastIdleClutch >= 2.0f;
}

bool ClutchControl::ShouldBeginBoostAttack() const
{
    if (GetInstanceId() != 1 || !mpPhysicsControl || !mpShiftControl)
        return false;
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    return lrPhysics.IsBoosting.GetCurrent() && !lrPhysics.IsBoosting.GetPrevious() &&
           lrPhysics.mDeltaThrottle.GetAverage() <= 0.1f &&
           lrPhysics.mNormalizedRpm.GetCurrent() >= 3000.0f &&
           !mpShiftControl->IsActive();
}

bool ClutchControl::ShouldBeginInfiniteGearRise() const
{
    if (!mpPhysicsControl || !mpShiftControl)
        return false;
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    const f32 lfStart = Component(mVehicleEngineAttributes.INF_MaxRpmBeforeStart(),
                                  static_cast<s32>(meDrivingState));
    if (lrPhysics.mNormalizedRpm.GetCurrent() < lfStart ||
        !lrPhysics.mIsAccelerating.GetCurrent() ||
        lrPhysics.mGear.GetCurrent() < 5)
        return false;
    return !mpShiftControl->IsActive() || IsInfiniteGears();
}

void ClutchControl::UpdateParams(f32 afTimeStep)
{
    if (!mpPhysicsControl || !mpEngineControl || !mpShiftControl)
        return;

    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    meDrivingState = lrPhysics.IsBoosting.GetCurrent()
        ? E_DRIVING_STATE_BOOST : E_DRIVING_STATE_REGULAR;
    SetMixerInputValue(0, 0);
    SetMixerInputValue(1, 0);
    SetMixerInputValue(2, IsInfiniteGears() ? 0x7FFF : 0);

    if (meClutchState == E_CLUTCH_STATE_NONE)
    {
        if (ShouldBeginClutchAttack())
        {
            meClutchState = E_CLUTCH_STATE_ATTACK_BEGIN;
            SetMixerInputValue(1, 0x7FFF);
            if (KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1)
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "<----- meClutchState: E_CLUTCH_STATE_ATTACK_BEGIN   ----->\n";
            }
        }
        else if (ShouldBeginIdleClutch())
        {
            meClutchState = E_CLUTCH_STATE_IDLE_BEGIN;
            if (KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1)
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "<----- meClutchState: E_CLUTCH_STATE_IDLE_BEGIN   ----->\n";
            }
        }
    }

    if (ShouldBeginBoostAttack())
    {
        meClutchState = E_CLUTCH_STATE_BOOST;
        mpShiftControl->BeginDownShift(this);
        SetMixerInputValue(0, 0x7FFF);
        if (KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "<----- meClutchState: E_CLUTCH_STATE_BOOST   ----->\n";
        }
    }

    const bool lbInfinite = ShouldBeginInfiniteGearRise();
    if (lbInfinite && meClutchState == E_CLUTCH_STATE_NONE)
    {
        meClutchState = E_CLUTCH_STATE_INIFINITE_GEAR;
        const s32 liDrive = static_cast<s32>(meDrivingState);
        const f32 lfTimeMultiplier = mRandom.RandomFloat(1.0f,
            Component(mVehicleEngineAttributes.INF_TimeMulti(), liDrive));
        const f32 lfReachTime = Component(
            mVehicleEngineAttributes.INF_TimeBeforeReachingMaxSpeed(), liDrive);
        mfMaxIncrement = lfTimeMultiplier * lfReachTime * 3000.0f;
        mfRandomTarget = Component(mVehicleEngineAttributes.INF_MaxRpmBeforeShift(), liDrive);
        const f32 lfRpm = lrPhysics.mNormalizedRpm.GetCurrent();
        mInterpRPM.Initialize(lfRpm, lfRpm, 10.0f, CgsSound::Utils::Curve::E_LINEAR);
        mfElapsedTimeOfInfiniteGears = 0.0f;
        if (KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "<----- meClutchState: E_CLUTCH_STATE_INIFINITE_GEAR ----->\n";
        }
    }
    else if (!lbInfinite && IsInfiniteGears())
    {
        meClutchState = E_CLUTCH_STATE_NONE;
    }

    UpdateClutchState(afTimeStep);
    UpdateDamagedEngine(afTimeStep);
}

void ClutchControl::UpdateClutchState(f32 afTimeStep)
{
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    switch (meClutchState)
    {
    case E_CLUTCH_STATE_ATTACK_BEGIN:
        mfLastClutchAttack = mfRunningTime;
        mInterpThrottle.Initialize(1.0f, 0.0f, 10.0f, CgsSound::Utils::Curve::E_LINEAR);
        mInterpRPM.Initialize(rw::math::fpu::Clamp(mpEngineControl->GetAudioRPM().GetCurrent() + 1000.0f, 1000.0f, 10000.0f),
            lrPhysics.mNormalizedRpm.GetCurrent(), 190.0f, CgsSound::Utils::Curve::E_POWER);
        mInterpVol.Initialize(1.4f, 1.0f, 190.0f, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
        meClutchState = E_CLUTCH_STATE_ATTACK_UPDATE;
        // ARTIST deliberately falls through and advances the newly-created ramps.
    case E_CLUTCH_STATE_ATTACK_UPDATE:
        mInterpRPM.Update(afTimeStep, lrPhysics.mNormalizedRpm.GetCurrent());
        mInterpThrottle.Update(afTimeStep);
        mInterpVol.Update(afTimeStep);
        if (mInterpRPM.IsFinished() && mInterpThrottle.IsFinished() && mInterpVol.IsFinished())
            meClutchState = E_CLUTCH_STATE_NONE;
        break;

    case E_CLUTCH_STATE_IDLE_BEGIN:
        mfLastIdleClutch = mfRunningTime;
        mInterpThrottle.Initialize(lrPhysics.mThrottle.GetCurrent(), 1.0f, 200.0f,
            CgsSound::Utils::Curve::E_LINEAR);
        mInterpRPM.Initialize(mpEngineControl->GetAudioRPM().GetCurrent(),
            rw::math::fpu::Clamp(mpEngineControl->GetAudioRPM().GetCurrent() + 7000.0f, 1000.0f, 10000.0f),
            350.0f, CgsSound::Utils::Curve::E_EQ_PWR_SQ);
        mInterpVol.Initialize(1.3f, 1.0f, 100.0f, CgsSound::Utils::Curve::E_LINEAR);
        meClutchState = E_CLUTCH_STATE_IDLE_REVING;
        // fall through
    case E_CLUTCH_STATE_IDLE_REVING:
        mInterpRPM.Update(afTimeStep);
        mInterpThrottle.Update(afTimeStep);
        mInterpVol.Update(afTimeStep);
        if (mInterpRPM.IsFinished() && mInterpThrottle.IsFinished() && mInterpVol.IsFinished())
        {
            mInterpThrottle.Initialize(1.0f, lrPhysics.mThrottle.GetCurrent(), 100.0f,
                CgsSound::Utils::Curve::E_LINEAR);
            mInterpRPM.Initialize(mInterpRPM.GetValueFloat(),
                lrPhysics.mNormalizedRpm.GetCurrent(), 700.0f,
                CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInterpVol.Initialize(mInterpVol.GetValueFloat(), 1.0f, 100.0f,
                CgsSound::Utils::Curve::E_LINEAR);
            meClutchState = E_CLUTCH_STATE_IDLE_DISENGAGE;
        }
        break;

    case E_CLUTCH_STATE_IDLE_DISENGAGE:
        mInterpRPM.Update(afTimeStep, lrPhysics.mNormalizedRpm.GetCurrent());
        mInterpThrottle.Update(afTimeStep, lrPhysics.mThrottle.GetCurrent());
        mInterpVol.Update(afTimeStep);
        if (mInterpRPM.IsFinished() && mInterpThrottle.IsFinished() && mInterpVol.IsFinished())
            meClutchState = E_CLUTCH_STATE_NONE;
        break;

    case E_CLUTCH_STATE_INTERRUPT:
        break;

    case E_CLUTCH_STATE_INIFINITE_GEAR:
    {
        mfElapsedTimeOfInfiniteGears += afTimeStep;
        f32 lfRpm = mInterpRPM.GetValueFloat();
        if (mpShiftControl->IsActive())
        {
            lfRpm = mpShiftControl->GetShiftingRPM();
        }
        else
        {
            const f32 lfIncrement = (1.0f - lrPhysics.mDrifting.GetCurrent()) *
                                    mfMaxIncrement * afTimeStep;
            lfRpm += (std::min)(999.0f, (std::max)(0.0f, lfIncrement));
        }
        mInterpRPM.Reset(lfRpm);
        mInterpThrottle.Reset(lrPhysics.mThrottle.GetCurrent());
        mInterpVol.Reset(1.0f);

        if (lfRpm > mfRandomTarget && !mpShiftControl->IsActive() &&
            mpShiftControl->GetLastUpShiftTime() + 3.0f < mfRunningTime &&
            lrPhysics.mDrifting.GetCurrent() < 1.0f)
        {
            const s32 liDrive = static_cast<s32>(meDrivingState);
            const f32 lfTimeMultiplier = mRandom.RandomFloat(1.0f,
                Component(mVehicleEngineAttributes.INF_TimeMulti(), liDrive));
            const f32 lfReachTime = meDrivingState == E_DRIVING_STATE_BOOST
                ? 0.08f
                : Component(mVehicleEngineAttributes.INF_TimeBeforeReachingMaxSpeed(), liDrive);
            mfMaxIncrement = lfTimeMultiplier * lfReachTime * 3000.0f;

            const f32 lfDropPercent = Component(
                mVehicleEngineAttributes.INF_RpmDropPercentage(), liDrive);
            const f32 lfDropRpm = Component(mVehicleEngineAttributes.INF_RpmDrop(), liDrive);
            const f32 lfMaxRpm = Component(
                mVehicleEngineAttributes.INF_MaxRpmBeforeShift(), liDrive);

            // ARTIST @ 0x826CDEE4..0x826CE084.  The artificial upshift falls to
            // a randomized point in the authored drop band, then starts the next
            // rise at another randomized point near INF_MaxRpmBeforeShift.  Wheel
            // audio RPM is added to the fall point exactly as in the original.
            const f32 lfDropToMin = lfMaxRpm - lfDropRpm;
            const f32 lfDropToMax = lfDropToMin + lfDropRpm * lfDropPercent;
            const f32 lfWheelRpm = mpWheelControl ? mpWheelControl->GetAudioRPM() : 0.0f;
            mfRPMBeforeShift = lfWheelRpm +
                mRandom.RandomFloat(lfDropToMin, lfDropToMax);
            mfRandomTarget = mRandom.RandomFloat(
                lfMaxRpm - lfDropRpm * lfDropPercent, lfMaxRpm);
            mInterpRPM.Reset(mfRPMBeforeShift);
            mpShiftControl->BeginUpShift(this);
        }
        break;
    }

    case E_CLUTCH_STATE_BOOST:
        if (!mpShiftControl->IsActive())
            meClutchState = E_CLUTCH_STATE_NONE;
        break;
    default:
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

void ClutchControl::GenerateDamagedWindow()
{
    const f32 lfDamage = (std::max)(0.0f, (std::min)(1.0f, mfDamageEngineAmount));
    const f32 lfUp = 5.0f + (0.2f - 5.0f) * lfDamage;
    const f32 lfDown = 7.0f + (0.1f - 7.0f) * lfDamage;
    mDamagedWindow.Construct(0xD1B54A32D192ED03ull,
        CgsSound::Utils::MinMax(lfUp, lfUp),
        CgsSound::Utils::MinMax(lfDown, lfDown));
}

void ClutchControl::UpdateDamagedEngine(f32 afTimeStep)
{
    if (mfDamageEngineAmount <= 0.0f || mpShiftControl->IsActive() ||
        !mpPhysicsControl->GetPhysicsData().mIsAccelerating.GetCurrent())
    {
        mfDamageThrottleAmount = 0.0f;
        return;
    }

    const CgsSound::Utils::DataPoint<bool> lWindow = mDamagedWindow.Update(afTimeStep);
    if (lWindow.GetCurrent())
    {
        const CgsSound::Utils::DataPoint<bool> lThrottle = mDamagedThrottle.Update(afTimeStep);
        mfDamageThrottleAmount = lThrottle.GetCurrent() ? mfDamageEngineAmount : 0.0f;
    }
    else
    {
        mfDamageThrottleAmount = 0.0f;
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
