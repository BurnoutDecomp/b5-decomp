#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnShiftControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnClutchControl.h"
#include "GameSource/Sound/Vehicles/Brn3dCarPosition.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"

#include <algorithm>
#include <cmath>

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_ENGINECONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnEngineControl.cpp"

// =============================================================================
// BrnSound::Vehicles::Engines::EngineControl -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnEngineControl.h for the
// tri-base (BrnEffectControl + IShiftingActivator sub-object) shape rationale.
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// ARTIST menu backing cells (X360 dword/float addresses in OnActivate).
f32 KF_CLUTCH_MODEL_RPM_DELTA = 256.0f;          // flt_82F2CC28
f32 KF_CLUTCH_MODEL_RPM_THRESHOLD = 2500.0f;     // flt_82F2CC2C; read by ShouldTurnOnClutch
f32 KF_REDLINING_RPM = 11000.0f;                // flt_82F2CC3C
f32 KF_REDLINING_RPM_OFFSET = 200.0f;           // flt_82F2CC40
f32 KF_REDLINING_DUCK_DURATION_HIGH = 0.05f;    // flt_82F2CC44
f32 KF_REDLINING_DUCK_DURATION_LOW = 0.001f;    // flt_82F2CC48
f32 KF_REDLINING_VOLUME_BOOST = 1.2f;           // flt_82F2CC4C
f32 KF_REDLINING_VOLUME_DUCK = 0.9f;             // flt_82F2CC50
bool KB_TURN_ON_RPM_RAMPING = false;             // byte_82FFB84B

// ARTIST 0x82F2F588: {0x10040, "EngineControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> EngineControl::sTypeInfo(
    0x10040, "EngineControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &EngineControl::CreateObject);

CgsSound::Logic::EffectControl* EngineControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) EngineControl();
    else
        return new (sTypeInfo.typeName, true) EngineControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* EngineControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* EngineControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* EngineControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

EngineControl::EngineControl()
    : mpPhysicsControl(0)
    , mpShiftControl(0)
    , mpClutchControl(0)
    , mpCar3DControl(0)
    , mpWheelControl(0)
    , mfAudioRpm(0.0f)
    , mfAudioThrottle(0.0f)
    , mfAudioEngineVolume(0.0f)
    , mAudioPitch()
    , mAudioDistortion()
    , mbClutchStateOn(false)
    , mfVOL_LFO(0.0f)
    , mfRPM_LFO(0.0f)
    , mfAngleRPM_LFO(0.0f)
    , mfAngleVOL_LFO(0.0f)
    , meRedLiningState(E_REDLINING_STATE_OFF)
    , mfRedlingRPMOffset(0.0f)
    , mfRedlingVolumeScale(0.0f)
    , mfRedliningTime(0.0f)
{
    // ARTIST 0x826B2A98 leaves meDistortionState and mfRPMRamping (+0xC4/+0xC8) for Attach.
}

f32 EngineControl::GetStartRPM()
{
    // The console call enters through the IShiftingActivator sub-object at +0x38;
    // its +0x18 load is EngineControl::mfAudioRpm.mCurrentValue at full-object +0x50.
    return mfAudioRpm.GetCurrent();
}

// ---------------------------------------------------------------------------
// ~EngineControl  @ 0x826B2BA0  (the X360 `vector deleting destructor')
//
//   stw  off_820AF228, 0x38(r31)   ; IShiftingActivator sub-object vptr settle
//   stw  off_820AEA6C, 0(r31)      ; primary vptr (EffectControl path)
//   stw  off_820AEA38, 4(r31)      ; (transient) base-class IResourceRequester vptr
//   li   r6, 3 ; stw r6, 0x28(r31) ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  off_820AA820, 4(r31)      ; final IResourceRequester sub-object vptr
//   stb  0, 0x31(r31)              ; mbResourcesReady = false
//   stw  0, 0x24(r31)              ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { ... deallocate via off_82FFB954 (the MemBase allocator) }
//   return this
//
// Byte-identical to the committed BrnEffectControl vector-deleting-destructor @
// 0x826AEF68 (same off_820AEA6C / off_820AEA38 -> off_820AA820 progressive vptr
// settle and the same +0x24/+0x28/+0x31 member teardown) PLUS the one extra
// IShiftingActivator sub-object vptr store at +0x38 -- the same tri-base pattern
// already reconstructed for the sibling ClutchControl / WheelControl homes. All of
// the torn-down members (meAttachState/meDetachState/mbResourcesReady) are owned by
// the inherited BrnEffectControl base; EngineControl itself adds nothing to the
// teardown, so the leaf destructor body is empty (same treatment as WheelControl).
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to free
// the object; that allocator is not homed here, so operator-delete dispatch is left
// to the host toolchain (the `delete' half of the X360 vector deleting destructor).
// The host compiler reproduces the IShiftingActivator teardown through the declared
// base rather than through an explicit vptr store.
// ---------------------------------------------------------------------------
EngineControl::~EngineControl()
{
}

s32 EngineControl::GetController(s32 aiSlot)
{
    // ARTIST 0x826845C0: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 3;
    case 2:
        return 2;
    case 3:
        return 7;
    case 4:
        return 1;
    default:
        return -1;
    }
}

void EngineControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82684628: the case bodies sit in this order after the jump table (0, 2, 3, 7, 1,
    // then the default's assert on cpp:195).
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<PhysicsControl*>(apController);
        break;
    case 2:
        mpShiftControl = static_cast<ShiftControl*>(apController);
        break;
    case 3:
        mpClutchControl = static_cast<ClutchControl*>(apController);
        break;
    case 7:
        mpCar3DControl = static_cast<BrnSound::Vehicles::Car3DControl*>(apController);
        break;
    case 1:
        mpWheelControl = static_cast<BrnSound::Vehicles::Wheels::WheelControl*>(apController);
        break;
    default:
        CGS_ASSERT_AT(false, "false", BRN_ENGINECONTROL_CPP_FILE, 195);
        break;
    }
}

bool EngineControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    CGS_ASSERT(mpPhysicsControl != 0, "mpPhysicsControl");
    if (!mpPhysicsControl)
        return false;

    SetMixerInputValue(3, 0x7FFF);
    // ARTIST initializes the pitch line to a live unity ramp.  The line is read
    // directly by the Ginsu/loop players as the authored boost-pitch multiplier.
    mAudioPitch.mfElapsedTime = 0.0f;
    mAudioPitch.mfLength = 0.01f;
    mAudioPitch.mfStart = 1.0f;
    mAudioPitch.mfFinish = 1.0f;
    mAudioPitch.meCurveTypes = CgsSound::Utils::Curve::E_LINEAR;
    mAudioPitch.mfCurrentValue = 1.0f;
    mAudioPitch.mbComplete = false;
    mbClutchStateOn = false;
    mfVOL_LFO = 0.0f;
    mfRPM_LFO = 0.0f;
    mfAngleRPM_LFO = 0.0f;
    mfAngleVOL_LFO = 0.0f;
    meRedLiningState = E_REDLINING_STATE_OFF;
    mfRedlingRPMOffset = 0.0f;
    mfRedlingVolumeScale = 1.0f;
    mfRedliningTime = 0.0f;
    meDistortionState = E_DISTORTION_NONE;
    mfRPMRamping = 0.0f;
    return true;
}

void EngineControl::UpdateParams(f32 afTimeStep)
{
    if (!mpPhysicsControl)
        return;

    UpdateEngineLFO(afTimeStep);
    UpdateRedLiningRPM(afTimeStep);
    UpdateRPM(afTimeStep);
    UpdateThrottle(afTimeStep);
    UpdateVolume(afTimeStep);
    UpdateEnginePitch(afTimeStep);
    UpdateDistortion(afTimeStep);

    SetMixerInputValue(1, mfAudioThrottle.GetCurrent() > 0.2f ? 0x7FFF : 0);

    const BrnSound::Vehicles::VehicleData* lpRaw = mpPhysicsControl->GetRawPhysicsData();
    bool lbReverse = false;
    if (lpRaw)
    {
        const bool lbReverseControl = GetStateId() == 1
            ? lpRaw->mi8Gear == 0
            : (lpRaw->mfBrake == 1.0f && lpRaw->mfGas == 0.0f);
        lbReverse = lbReverseControl && lpRaw->mfSpeedMPH < 0.0f;
    }
    SetMixerInputValue(2, lbReverse ? 0x7FFF : 0);
}

bool EngineControl::ShouldTurnOnClutch(f32 /*afTargetRpm*/) const
{
    if (!mpClutchControl || !mpShiftControl || !mpPhysicsControl)
        return false;
    if (mpClutchControl->IsActive())
        return false;
    return (!mpShiftControl->IsActive() ||
            mpShiftControl->GetShiftingState() == ShiftControl::E_SHFT_DOWN_ENGAGING_REATTACH) &&
           mfAudioRpm.GetCurrent() <= KF_CLUTCH_MODEL_RPM_THRESHOLD &&
           mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() == 1;
}

f32 EngineControl::GetTargetRPM()
{
    // ARTIST 0x82699568: no null tests (PC-era guards removed).
    return mpWheelControl->GetAudioRPM() +
           mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent();
}

void EngineControl::UpdateRPM(f32 afTimeStep)
{
    f32 lfTargetRpm;
    if (mpWheelControl && mpWheelControl->IsActive())
        lfTargetRpm = mpWheelControl->GetModifiedRpm();
    else if (mpShiftControl && mpShiftControl->IsActive())
        lfTargetRpm = mpShiftControl->GetShiftingRPM();
    else if (mpClutchControl && mpClutchControl->IsActive())
        lfTargetRpm = mpClutchControl->GetClutchRPM() +
                      (mpWheelControl ? mpWheelControl->GetAudioRPM() : 0.0f);
    else if (meRedLiningState != E_REDLINING_STATE_OFF)
        lfTargetRpm = GetTargetRPM() + mfRedlingRPMOffset;
    else
        lfTargetRpm = GetTargetRPM();

    if (ShouldTurnOnClutch(lfTargetRpm))
    {
        mbClutchStateOn = true;
        const f32 lfCurrent = mfAudioRpm.GetCurrent();
        if (lfTargetRpm - lfCurrent > 999.0f)
            lfTargetRpm = lfCurrent + 999.0f;
        else if (lfCurrent - lfTargetRpm > KF_CLUTCH_MODEL_RPM_DELTA * afTimeStep)
            lfTargetRpm = lfCurrent - KF_CLUTCH_MODEL_RPM_DELTA * afTimeStep;
    }
    else
    {
        mbClutchStateOn = false;
    }

    lfTargetRpm = (std::max)(1000.0f, (std::min)(10000.0f,
        lfTargetRpm + mfRPM_LFO));

    // ARTIST byte_82FFB84B selects a six-second triangular RPM sweep, with a
    // three-second rising and falling half-cycle (flt_82F2CC54 == 3.0f).
    if (KB_TURN_ON_RPM_RAMPING)
    {
        mfRPMRamping += afTimeStep;
        const f32 lfHalfCycle = 3.0f;
        const f32 lfCycleDuration = lfHalfCycle * 2.0f;
        const s32 liCycle = static_cast<s32>(mfRPMRamping / lfCycleDuration);
        const f32 lfPhase = mfRPMRamping -
            (static_cast<f32>(liCycle) * lfCycleDuration);
        if (lfPhase >= lfHalfCycle)
            lfTargetRpm = 10000.0f -
                (((lfPhase - lfHalfCycle) / lfHalfCycle) * 9000.0f);
        else
            lfTargetRpm = ((lfPhase / lfHalfCycle) * 9000.0f) + 1000.0f;
    }
    mfAudioRpm.Update(lfTargetRpm);
}

void EngineControl::UpdateThrottle(f32 /*afTimeStep*/)
{
    f32 lfThrottle;
    if (mpWheelControl && mpWheelControl->IsActive())
        lfThrottle = mpWheelControl->GetModifiedThrottle();
    else if (mpShiftControl && mpShiftControl->IsActive())
        lfThrottle = mpShiftControl->GetShiftingThrottle();
    else if (mpClutchControl && mpClutchControl->IsActive())
        lfThrottle = mpClutchControl->GetClutchThrottle();
    else
        lfThrottle = mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent();

    if (meRedLiningState == E_REDLINING_STATE_LOW)
        lfThrottle = 0.0f;
    if (mpClutchControl)
        lfThrottle -= mpClutchControl->GetDamageThrottle();
    f32 lfFinalThrottle = (std::max)(0.0f, lfThrottle);
    if (KB_TURN_ON_RPM_RAMPING)
    {
        const f32 lfHalfCycle = 3.0f;
        const f32 lfCycleDuration = lfHalfCycle * 2.0f;
        const s32 liCycle = static_cast<s32>(mfRPMRamping / lfCycleDuration);
        const f32 lfPhase = mfRPMRamping -
            (static_cast<f32>(liCycle) * lfCycleDuration);
        if (lfPhase < lfHalfCycle)
        {
            mfAudioThrottle.Update(1.0f);
            return;
        }
        lfFinalThrottle = 0.0f;
    }
    mfAudioThrottle.Update(lfFinalThrottle);
}

void EngineControl::UpdateVolume(f32 /*afTimeStep*/)
{
    // DWARF local lfCurrentVolume (BrnEngineControl.cpp:792). ARTIST 0x826994D8..0x82699540 dereferences the three controls with no null test.
    f32 lfCurrentVolume = 1.0f;
    if (mpWheelControl->IsActive())
        lfCurrentVolume = mpWheelControl->GetModifiedVolume();
    else if (mpShiftControl->IsActive())
        lfCurrentVolume = mpShiftControl->GetShiftingVolume();
    else if (mpClutchControl->IsActive())
        lfCurrentVolume = mpClutchControl->GetClutchVolume();
    lfCurrentVolume *= mfRedlingVolumeScale;
    mfAudioEngineVolume.Update(lfCurrentVolume * (mfVOL_LFO + 1.0f));
}

void EngineControl::UpdateEnginePitch(f32 /*afTimeStep*/)
{
    // ARTIST 0x826992B8: two tail calls, one per branch.
    if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent())
        SetMixerInputValue(0, 0x7FFF);
    else
        SetMixerInputValue(0, 0);
}

void EngineControl::UpdateDistortion(f32 afTimeStep)
{
    const bool lbFastOn = mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent() ||
        (mpShiftControl && mpShiftControl->IsDownShifting());
    if (lbFastOn)
    {
        if (meDistortionState != E_DISTORTION_FAST_ON)
        {
            meDistortionState = E_DISTORTION_FAST_ON;
            mAudioDistortion.Initialize(mAudioDistortion.GetValueFloat(), 1.0f, 100.0f,
                CgsSound::Utils::Curve::E_LINEAR);
        }
    }
    else if (meRedLiningState == E_REDLINING_STATE_HIGH)
    {
        meDistortionState = E_DISTORTION_INSTANT_ON;
        mAudioDistortion.Reset(1.0f);
    }
    else if (meDistortionState != E_DISTORTION_NONE)
    {
        meDistortionState = E_DISTORTION_NONE;
        mAudioDistortion.Initialize(mAudioDistortion.GetValueFloat(), 0.0f, 300.0f,
            CgsSound::Utils::Curve::E_LINEAR);
    }
    mAudioDistortion.Update(afTimeStep);
}

void EngineControl::UpdateRedLiningRPM(f32 afTimeStep)
{
    mfRedlingRPMOffset = 0.0f;
    mfRedlingVolumeScale = 1.0f;

    if (meRedLiningState != E_REDLINING_STATE_OFF)
    {
        if ((meRedLiningState == E_REDLINING_STATE_LOW &&
             mfAudioRpm.GetCurrent() + KF_REDLINING_RPM_OFFSET < KF_REDLINING_RPM) ||
            (meRedLiningState == E_REDLINING_STATE_HIGH &&
             mfAudioRpm.GetCurrent() < KF_REDLINING_RPM))
        {
            meRedLiningState = E_REDLINING_STATE_OFF;
            return;
        }
    }
    else
    {
        if ((mfAudioRpm.GetCurrent() < KF_REDLINING_RPM &&
             mfAudioRpm.GetPrevious() < KF_REDLINING_RPM) ||
            mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() != 1 ||
            (mpShiftControl && mpShiftControl->IsActive()))
            return;
    }

    mfRedliningTime -= afTimeStep;
    if (meRedLiningState == E_REDLINING_STATE_OFF)
    {
        meRedLiningState = E_REDLINING_STATE_HIGH;
        mfRedliningTime = KF_REDLINING_DUCK_DURATION_HIGH;
    }
    if (meRedLiningState == E_REDLINING_STATE_HIGH)
    {
        if (mfRedliningTime >= 0.0f)
        {
            mfRedlingVolumeScale = KF_REDLINING_VOLUME_BOOST;
            return;
        }
        meRedLiningState = E_REDLINING_STATE_LOW;
        mfRedliningTime = KF_REDLINING_DUCK_DURATION_LOW;
    }
    if (meRedLiningState == E_REDLINING_STATE_LOW)
    {
        if (mfRedliningTime >= 0.0f)
        {
            mfRedlingRPMOffset = -KF_REDLINING_RPM_OFFSET;
            mfRedlingVolumeScale = KF_REDLINING_VOLUME_DUCK;
        }
        else
        {
            meRedLiningState = E_REDLINING_STATE_HIGH;
            mfRedliningTime = KF_REDLINING_DUCK_DURATION_HIGH;
        }
    }
}

void EngineControl::UpdateEngineLFO(f32 afTimeStep)
{
    if (!mpShiftControl || !mpShiftControl->IsActive())
    {
        mfVOL_LFO = mfRPM_LFO = mfAngleRPM_LFO = mfAngleVOL_LFO = 0.0f;
        return;
    }

    const f32 lfRpmFrequency = (std::max)(0.001f,
        (std::min)(100000.0f, mpShiftControl->GetRPM_LFO_Frequncy()));
    const f32 lfVolFrequency = (std::max)(0.001f,
        (std::min)(100000.0f, mpShiftControl->GetVolLFO_Frequency()));
    const f32 KF_TWO_PI = 6.2831855f;
    mfAngleRPM_LFO += afTimeStep / (lfRpmFrequency * 0.001f) * KF_TWO_PI;
    mfAngleVOL_LFO += afTimeStep / (lfVolFrequency * 0.001f) * KF_TWO_PI;
    if (mfAngleRPM_LFO > KF_TWO_PI) mfAngleRPM_LFO -= KF_TWO_PI;
    if (mfAngleVOL_LFO > KF_TWO_PI) mfAngleVOL_LFO -= KF_TWO_PI;
    mfRPM_LFO = std::sin(mfAngleRPM_LFO) * mpShiftControl->GetRPM_LFO_Amplitude();
    mfVOL_LFO = std::sin(mfAngleVOL_LFO) * mpShiftControl->GetVolLFO_Amplitude();
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
