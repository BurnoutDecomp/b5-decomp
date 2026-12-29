#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnShiftControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnClutchControl.h"
#include "GameSource/Sound/Vehicles/Brn3dCarPosition.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"                  // VehicleListEntry::GetAIExhaustIndex (Attach)
#include "rw/math/fpu/constants.h"                                    // rw::math::fpu::TWO_PI (UpdateEngineLFO)
#include "rw/math/fpu/scalar_operation.h"                                // rw::math::fpu::Min (UpdateThrottle)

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
f32 KF_FAST_DISTORION_RAMP_TIME = 5000.0f;      // 0x82F2CC30 (DWARF BrnEngineControl.cpp:14, extern; no reader in the unit)
f32 KF_FAST_DISTORION_RAMP_FAST_TIME = 100.0f;  // 0x82F2CC34 (DWARF :17, extern; UpdateDistortion 0x826B2F8C)
f32 KF_FAST_DISTORION_RAMP_OFFTIME = 300.0f;    // 0x82F2CC38 (DWARF :20, extern; UpdateDistortion 0x826B2F34)
f32 KF_REDLINING_RPM = 11000.0f;                // flt_82F2CC3C
f32 KF_REDLINING_RPM_OFFSET = 200.0f;           // flt_82F2CC40
f32 KF_REDLINING_DUCK_DURATION_HIGH = 0.05f;    // flt_82F2CC44
f32 KF_REDLINING_DUCK_DURATION_LOW = 0.001f;    // flt_82F2CC48
f32 KF_REDLINING_VOLUME_BOOST = 1.2f;           // flt_82F2CC4C
f32 KF_REDLINING_VOLUME_DUCK = 0.9f;             // flt_82F2CC50
f32 KF_RAMP_TIME = 3.0f;                         // 0x82F2CC54 (DWARF BrnEngineControl.cpp:44, extern)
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

    // DWARF locals luiAICarIndex (:224) and KI_SMALL_BOOST_INTENSITY (:226, a function-local static: the PS3 symbol is
    // `_ZZN...EngineControl6AttachEvE...` and ARTIST holds 16000 at 0x82F2FD00 in .data, loaded at 0x82699044). The attach
    // record's vehicle asset gives the exhaust index byte at +0xE4 (ARTIST 0x82699018..0x8269901C, PS3 :224); the ids 2, 3 and
    // 5 (PS3 :228, 0x82699020..0x82699034) get the small-boost intensity on mixer input 3, every other car 0x7FFF (:230 / :234).
    // The pitch line starts as Initialize(1, 1, 0) (PS3 :239, ARTIST stores the 0.01 floor 0x82002138 as its length); the
    // function then clears the four LFO floats (:241 .. :245), the distortion state (:247) and the rpm ramping (:248) and nothing
    // else: no null test of mpPhysicsControl and none of the redlining fields.
    u8 luiAICarIndex = mpPhysicsControl->GetAttachInfo().mpVehicleAsset->GetAudioData()->GetAIExhaustIndex();
    static s32 KI_SMALL_BOOST_INTENSITY = 16000;
    if (luiAICarIndex == 2 || luiAICarIndex == 3 || luiAICarIndex == 5)
        SetMixerInputValue(3, KI_SMALL_BOOST_INTENSITY);
    else
        SetMixerInputValue(3, 0x7FFF);
    mAudioPitch.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);
    mfVOL_LFO = 0.0f;
    mfRPM_LFO = 0.0f;
    mfAngleRPM_LFO = 0.0f;
    mfAngleVOL_LFO = 0.0f;
    meDistortionState = E_DISTORTION_NONE;
    mfRPMRamping = 0.0f;
    return true;
}

void EngineControl::UpdateParams(f32 lf32TimeStep)
{
    UpdateEngineLFO(lf32TimeStep);
    UpdateRedLiningRPM(lf32TimeStep);
    UpdateRPM(lf32TimeStep);
    UpdateThrottle(lf32TimeStep);
    UpdateVolume(lf32TimeStep);
    UpdateEnginePitch(lf32TimeStep);
    UpdateDistortion(lf32TimeStep);

    if (mfAudioThrottle.GetCurrent() > 0.2f) // 0x82004744
        SetMixerInputValue(1, 0x7FFF);
    else
        SetMixerInputValue(1, 0);

    // DWARF locals lbGearSatisfied :390 / lbBrakeSatisfied :391 (both start true, ARTIST 0x826B2D48 / 0x826B2D50),
    // the reads through the header-inline GetRawPhysicsData (its mpVehiclePhysicsData assert, BrnPhysicsControl.h:475,
    // sits at 0x826B2D70 / 0x826B2DB0 with no null test of mpPhysicsControl).
    bool lbGearSatisfied = true;
    bool lbBrakeSatisfied = true;
    if (GetStateId() == 1)
    {
        lbGearSatisfied = mpPhysicsControl->GetRawPhysicsData()->mi8Gear == 0;
    }
    else
    {
        lbBrakeSatisfied = mpPhysicsControl->GetRawPhysicsData()->mfBrake == 1.0f &&
                           mpPhysicsControl->GetRawPhysicsData()->mfGas == 0.0f;
    }
    if (lbBrakeSatisfied && lbGearSatisfied && mpPhysicsControl->GetRawPhysicsData()->mfSpeedMPH < 0.0f)
        SetMixerInputValue(2, 0x7FFF);
    else
        SetMixerInputValue(2, 0);
}

bool EngineControl::ShouldTurnOnClutch(f32 /*afTargetRpm*/) const
{
    // ARTIST 0x82699238..0x826992AC dereferences the three controls with no null test.
    if (mpClutchControl->IsActive())
        return false;
    if (mpShiftControl->IsActive() &&
        mpShiftControl->GetShiftingState() != ShiftControl::E_SHFT_DOWN_ENGAGING_REATTACH)
        return false;
    if (mfAudioRpm.GetCurrent() > KF_CLUTCH_MODEL_RPM_THRESHOLD)
        return false;
    return mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() == 1;
}

f32 EngineControl::GetTargetRPM()
{
    // ARTIST 0x82699568: no null tests (PC-era guards removed).
    const f32 lfCurrentRpm = mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent();
    return lfCurrentRpm + mpWheelControl->GetAudioRPM();
}

void EngineControl::UpdateRPM(f32 lfTimeStep)
{
    // DWARF locals lfCurrentRpm :631, liRpmRamping :682, lfRampProgress :685. The controls are dereferenced with
    // no null test (ARTIST 0x826992FC..0x82699364; PS3 :633 / :637 / :642).
    f32 lfCurrentRpm;
    if (mpWheelControl->IsActive())
        lfCurrentRpm = mpWheelControl->GetModifiedRpm();
    else if (mpShiftControl->IsActive())
        lfCurrentRpm = mpShiftControl->GetShiftingRPM();
    else if (mpClutchControl->IsActive())
        lfCurrentRpm = mpClutchControl->GetClutchRPM() + mpWheelControl->GetAudioRPM();
    else if (meRedLiningState != E_REDLINING_STATE_OFF)
    {
        lfCurrentRpm = GetTargetRPM();
        lfCurrentRpm += mfRedlingRPMOffset;
    }
    else
        lfCurrentRpm = GetTargetRPM();

    if (ShouldTurnOnClutch(lfCurrentRpm))
    {
        mbClutchStateOn = true;
        // The PS3's line table has this whole limit on one line (:665). The two brackets around the differences are ours to choose:
        // they are what gives ARTIST's operand order in the fadds of mfRPMRamping (0x8269943C).
        if ((lfCurrentRpm - mfAudioRpm.GetCurrent()) > 999.0f)    // 0x820AF234
            lfCurrentRpm = mfAudioRpm.GetCurrent() + 999.0f;    // 0x820AF234
        else if ((mfAudioRpm.GetCurrent() - lfCurrentRpm) > KF_CLUTCH_MODEL_RPM_DELTA * lfTimeStep)
            lfCurrentRpm = mfAudioRpm.GetCurrent() - KF_CLUTCH_MODEL_RPM_DELTA * lfTimeStep;
    }
    else
    {
        mbClutchStateOn = false;
    }

    // DWARF call list rw::math::vpu::Clamp (PS3 :673 over scalar_operation_platform_inline.h Max :31 / Min :22).
    // 1000.0f at 0x82009E10, 10000.0f at 0x82005D9C.
    lfCurrentRpm = rw::math::vpu::Clamp(lfCurrentRpm + mfRPM_LFO, 1000.0f, 10000.0f);

    if (KB_TURN_ON_RPM_RAMPING)
    {
        // ARTIST 0x82699434..0x826994AC (PS3 :679..:693): KF_RAMP_TIME at 0x82F2CC54, 9000.0f at 0x8209D728.
        mfRPMRamping += lfTimeStep;
        s32 liRpmRamping = static_cast<s32>(mfRPMRamping / (KF_RAMP_TIME * 2.0f));
        f32 lfRampProgress = mfRPMRamping - (static_cast<f32>(liRpmRamping) * KF_RAMP_TIME) * 2.0f;
        if (lfRampProgress < KF_RAMP_TIME)
            lfCurrentRpm = (lfRampProgress / KF_RAMP_TIME) * 9000.0f + 1000.0f;    // 0x8209D728 / 0x82009E10
        else
            lfCurrentRpm = 10000.0f - ((lfRampProgress - KF_RAMP_TIME) / KF_RAMP_TIME) * 9000.0f;    // 0x82005D9C / 0x8209D728
    }
    mfAudioRpm.Update(lfCurrentRpm);
}

void EngineControl::UpdateThrottle(f32 lfTimeStep)
{
    // DWARF locals lfCurrentThrottle :722, liRpmRamping :755, lfRampProgress :758; the three controls are
    // dereferenced with no null test (ARTIST 0x826B2FE8..0x826B3050; PS3 :724 / :728 / :732 / :740).
    f32 lfCurrentThrottle;
    if (mpWheelControl->IsActive())
        lfCurrentThrottle = mpWheelControl->GetModifiedThrottle();
    else if (mpShiftControl->IsActive())
        lfCurrentThrottle = mpShiftControl->GetShiftingThrottle();
    else if (mpClutchControl->IsActive())
        lfCurrentThrottle = mpClutchControl->GetClutchThrottle();
    else
        lfCurrentThrottle = mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent();

    if (meRedLiningState == E_REDLINING_STATE_LOW)
        lfCurrentThrottle = 0.0f;
    // DWARF call list: ClutchControl::GetDamageThrottle and rw::math::fpu::Min<float> (PS3 :753,
    // scalar.h:157; ARTIST 0x826B3074..0x826B3084 `fsubs f12,f13,f0 ; fsel f0,f12,f0,f13`).
    lfCurrentThrottle = rw::math::fpu::Min(mpClutchControl->GetDamageThrottle(), lfCurrentThrottle);
    if (KB_TURN_ON_RPM_RAMPING)
    {
        // ARTIST 0x826B308C..0x826B30D8: KF_RAMP_TIME is the extern at 0x82F2CC54 (3.0f).
        const s32 liRpmRamping = static_cast<s32>(mfRPMRamping / (KF_RAMP_TIME * 2.0f));
        const f32 lfRampProgress = mfRPMRamping - (static_cast<f32>(liRpmRamping) * KF_RAMP_TIME) * 2.0f;
        if (lfRampProgress < KF_RAMP_TIME)
            lfCurrentThrottle = 1.0f;
        else
            lfCurrentThrottle = 0.0f;
    }
    mfAudioThrottle.Update(lfCurrentThrottle);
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

void EngineControl::UpdateDistortion(f32 lf32TimeStep)
{
    // PS3 BrnEngineControl.cpp:551 tests the boost flag, then the shift control's down-shift stages with no null test (ARTIST
    // 0x826B2E7C..0x826B2EC4); :555 / :557 / :558 switch the fast distortion on with KF_FAST_DISTORION_RAMP_FAST_TIME
    // (0x82F2CC34 = 100.0), :562 / :564 / :565 start the instant distortion with a zero-length line (ARTIST stores the 0.01
    // floor 0x82002138 as its length), :572 / :574 / :575 switch it off over KF_FAST_DISTORION_RAMP_OFFTIME (0x82F2CC38 = 300.0).
    if (mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent() || mpShiftControl->IsDownShifting())
    {
        if (meDistortionState != E_DISTORTION_FAST_ON)
        {
            meDistortionState = E_DISTORTION_FAST_ON;
            mAudioDistortion.Initialize(mAudioDistortion.GetValueFloat(), 1.0f, KF_FAST_DISTORION_RAMP_FAST_TIME,
                CgsSound::Utils::Curve::E_LINEAR);
        }
    }
    else if (meRedLiningState == E_REDLINING_STATE_HIGH)
    {
        meDistortionState = E_DISTORTION_INSTANT_ON;
        mAudioDistortion.Initialize(mAudioDistortion.GetValueFloat(), 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);
    }
    else if (meDistortionState != E_DISTORTION_NONE)
    {
        meDistortionState = E_DISTORTION_NONE;
        mAudioDistortion.Initialize(mAudioDistortion.GetValueFloat(), 0.0f, KF_FAST_DISTORION_RAMP_OFFTIME,
            CgsSound::Utils::Curve::E_LINEAR);
    }
    mAudioDistortion.Update(lf32TimeStep);
}

void EngineControl::UpdateRedLiningRPM(f32 afTimeStep)
{
    mfRedlingRPMOffset = 0.0f;
    mfRedlingVolumeScale = 1.0f;

    // The PS3 line table (BrnEngineControl.cpp:276..299) tests OFF first and the LOW / HIGH arms
    // (:278 / :286) inside it, the OFF arm last (:295): ARTIST 0x826990CC compares 0, 2, 1 in that
    // order. The shift control is read without a null test (ARTIST 0x8269915C..0x82699160, PS3
    // 0x82BE4C), and every leave-the-state path stores OFF (0x82699124, PS3 :299).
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
            mpShiftControl->IsActive())
        {
            meRedLiningState = E_REDLINING_STATE_OFF;
            return;
        }
    }

    // The second test is a switch over the state (PS3 :305, arms :309 / :314 / :331); ARTIST compiles it
    // as the compare chain `cmplwi 1; blt; beq; cmplwi 3; blt` (0x82699194..0x826991AC). The OFF arm
    // stores OFF (ARTIST 0x826991B4 `li r11,0; stw r11,0xb4(r3)`, PS3 :309) before the HIGH duration.
    mfRedliningTime -= afTimeStep;
    switch (meRedLiningState)
    {
    case E_REDLINING_STATE_OFF:
        meRedLiningState = E_REDLINING_STATE_OFF;
        mfRedliningTime = KF_REDLINING_DUCK_DURATION_HIGH;
    case E_REDLINING_STATE_HIGH:
        if (mfRedliningTime < 0.0f)
        {
            meRedLiningState = E_REDLINING_STATE_LOW;
            mfRedliningTime = KF_REDLINING_DUCK_DURATION_LOW;
        }
        else
        {
            meRedLiningState = E_REDLINING_STATE_HIGH;
            mfRedlingRPMOffset = 0.0f;
            mfRedlingVolumeScale = KF_REDLINING_VOLUME_BOOST;
            break;
        }
    case E_REDLINING_STATE_LOW:
        if (mfRedliningTime < 0.0f)
        {
            meRedLiningState = E_REDLINING_STATE_HIGH;
            mfRedliningTime = KF_REDLINING_DUCK_DURATION_HIGH;
        }
        else
        {
            meRedLiningState = E_REDLINING_STATE_LOW;
            mfRedlingRPMOffset = -KF_REDLINING_RPM_OFFSET;
            mfRedlingVolumeScale = KF_REDLINING_VOLUME_DUCK;
        }
        break;
    }
}

void EngineControl::UpdateEngineLFO(f32 lfTimeStep)
{
    // DWARF locals lfVolLFO_AMP / lfVolLFO_Freq / lfRPM_LFO_AMP / lfRPM_LFO_Freq (BrnEngineControl.cpp:483..487) and
    // the call list GetRPM_LFO_Frequncy / Clamp / GetVolLFO_Frequency / GetVolLFO_Amplitude / GetRPM_LFO_Amplitude /
    // VecFloat / Sin / operator*: ARTIST 0x82684728 dereferences mpShiftControl with no null test, clamps each
    // frequency to 0.001 (0x82013F90) .. 100000 (0x820080E8), advances each angle by dt / (freq * 0.001) * 2 pi
    // (0x820AA0F0), wraps it once, and evaluates the vector Sin (XMVectorSin 0x821F05E0, 0x82684818 / 0x82684888)
    // of the angle times the amplitude (the amplitude enters as a float operand: VecFloat * float, 0x82684800 zero-lane
    // stores). The wrap is a select of the angle or the angle less 2 pi stored unconditionally (ARTIST 0x826847F4 /
    // 0x82684864: the store follows the join; the if-without-else spelling stores inside the branch and measures 77.7).
    // TWO_PI is rw::math::fpu::TWO_PI, the unity's copy of constants.h at 0x820AA0F0. The PS3 line table (:502 / :503 /
    // :505 / :506) clears the four fields as four separate statements.
    f32 lfVolLFO_AMP;
    f32 lfVolLFO_Freq;
    f32 lfRPM_LFO_AMP;
    f32 lfRPM_LFO_Freq;

    if (mpShiftControl->IsActive())
    {
        // Clamp bounds: 0.001f at 0x82013F90 (ARTIST 0x826847A0), 100000.0f at 0x820080E8 (0x826847B4).
        lfRPM_LFO_Freq = rw::math::vpu::Clamp(mpShiftControl->GetRPM_LFO_Frequncy(), 0.001f, 100000.0f);
        lfVolLFO_Freq = rw::math::vpu::Clamp(mpShiftControl->GetVolLFO_Frequency(), 0.001f, 100000.0f);
        lfVolLFO_AMP = mpShiftControl->GetVolLFO_Amplitude();
        lfRPM_LFO_AMP = mpShiftControl->GetRPM_LFO_Amplitude();

        // The period scale is the same 0.001f at 0x82013F90 (fmuls 0x826847D0), TWO_PI at 0x820AA0F0.
        mfAngleRPM_LFO += lfTimeStep / (lfRPM_LFO_Freq * 0.001f) * rw::math::fpu::TWO_PI;
        mfAngleRPM_LFO = mfAngleRPM_LFO > rw::math::fpu::TWO_PI ? mfAngleRPM_LFO - rw::math::fpu::TWO_PI : mfAngleRPM_LFO;
        mfRPM_LFO = rw::math::vpu::Sin(rw::math::vpu::VecFloat(mfAngleRPM_LFO)) * lfRPM_LFO_AMP;

        // 0.001f at 0x82013F90 (fmuls 0x8268481C).
        mfAngleVOL_LFO += lfTimeStep / (lfVolLFO_Freq * 0.001f) * rw::math::fpu::TWO_PI;
        mfAngleVOL_LFO = mfAngleVOL_LFO > rw::math::fpu::TWO_PI ? mfAngleVOL_LFO - rw::math::fpu::TWO_PI : mfAngleVOL_LFO;
        mfVOL_LFO = rw::math::vpu::Sin(rw::math::vpu::VecFloat(mfAngleVOL_LFO)) * lfVolLFO_AMP;
    }
    else
    {
        mfVOL_LFO = 0.0f;
        mfRPM_LFO = 0.0f;
        mfAngleRPM_LFO = 0.0f;
        mfAngleVOL_LFO = 0.0f;
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
