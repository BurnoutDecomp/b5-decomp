#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Sound/BrnDebugComponent.h" // mLogCombined == ARTIST off_82F2F9BC
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameSource/Sound/Vehicles/Brn3dCarPosition.h"

#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Clamp (DWARF `using namespace rw::math::fpu`)

#include <algorithm>
#include <cmath>
#define CGS_ARTIST_BRNPHYSICSCONTROL_H_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/Engines/BrnPhysicsControl.h"
// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_WHEELCONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Wheels/BrnWheelControl.cpp"

extern s32 KI_DEBUG_PRINT_ENGINE_INFO; // global ARTIST82FFB854; BrnPhysicsControl.cpp

namespace BrnSound
{
namespace Vehicles
{
extern s32 KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX; // dword_82F2CBD8; owned by AIVehicleStateManager
namespace Wheels
{

u32 KI_WHEEL_SPEW = 0;       // dword_82FFB8C0; ARTIST bool-tag alias
u32 KI_WHEELSIDE_SPEW = 0;   // dword_82FFB8C4; ARTIST bool-tag alias for side totals

// DWARF BrnWheelControl.cpp:31..56: tunable namespace floats (not const). Values read from
// ARTIST's .data, 0x82F2CD8C..0x82F2CDC4, in declaration order.
f32 KF_DRIFT_DRIFT_RPM_SCALE_FACTOR = 0.7f;        // 0x82F2CD8C
f32 KF_DRIFT_RPM_SHIFT_FACTOR = 0.8f;              // 0x82F2CD90
f32 KF_DRIFT_RPM_UP_SHIFT_FACTOR = 1.2f;           // 0x82F2CD94
f32 KF_DRIFT_RPM_POST_SHIFT_FACTOR = 1.3f;         // 0x82F2CD98
f32 KF_DRIFT_TIME_BETWEEN_SHIFTS = 3.0f;           // 0x82F2CD9C
f32 KF_DRIFT_SHIFT_RISE_FROM_RPM = 3000.0f;        // 0x82F2CDA0
f32 KF_DRIFT_UP_SHIFT_TARGET_RPM_OFFSET = 1000.0f; // 0x82F2CDA4
f32 KF_PEEL_RPM_SCALE_FACTOR = 0.7f;               // 0x82F2CDA8
f32 KF_PEEL_RPM_MULTIPLIER = 5.0f;                 // 0x82F2CDAC
f32 KF_PEEL_SMOOTHING = 0.4f;                      // 0x82F2CDB0
f32 KF_IN_AIR_RPM_BOOST = 3000.0f;                 // 0x82F2CDB4
f32 KF_IN_AIR_MAX_VOLUME = 1.4f;                   // 0x82F2CDB8
f32 KF_IN_AIR_ASCENDING_TIME = 150.0f;             // 0x82F2CDBC
f32 KF_IN_AIR_DESCENDING_TIME = 3500.0f;           // 0x82F2CDC0
f32 KF_IN_AIR_THROTTLE_TRANSITION = 100.0f;        // 0x82F2CDC4

// DWARF cpp:62 / :69 (`const char*[4]`, `const char*[2]`); ARTIST 0x82F2CDC8 / 0x82F2CDD8.
const char* KAPC_WHEEL_NAMES[4] =
{
    "FrontLeft", "FrontRight", "RearLeft", "RearRight",
};
const char* KAPC_SIDE_NAMES[2] = { "LeftSide", "RightSide" };

namespace
{
const s32 KAE_FLIPPED_WHEELS_LOOKUP[4] = { 1, 0, 3, 2 };

using rw::math::fpu::Clamp;

f32 Approach(f32 afCurrent, f32 afTarget, f32 afRise, f32 afFall)
{
    if (afTarget - afCurrent > afRise)
        return afCurrent + afRise;
    if (afCurrent - afTarget > afFall)
        return afCurrent - afFall;
    return afTarget;
}
}

// ARTIST 0x82F2F740: {0x10010, "WheelControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> WheelControl::sTypeInfo(
    0x10010, "WheelControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &WheelControl::CreateObject);

CgsSound::Logic::EffectControl* WheelControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) WheelControl();
    else
        return new (sTypeInfo.typeName, true) WheelControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* WheelControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* WheelControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* WheelControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

WheelControl::WheelControl()
    : mWheelAttribs()
    , mWheelData()
    , mWheelStatus()
    , mpPhysicsControl(0)
    , mpShiftControl(0)
    , mpEngineControl(0)
    , mpRight3dControl(0)
    , mpLeft3dControl(0)
    , meInAirRevState(E_IN_AIR_REV_STATE_NONE)
    , mIsOnGround(false)
    , mfAudioRPM(0.0f)
    , mfRPMDueToDrift(0.0f)
    , mfDriftingRPMFactor(0.0f)
    , mfDriftingShiftOccured(0.0f)
    , mbPerformedDriftShift(false)
    , mbIsDriftUpShift(false)
    , mfRPMDueToPeel(0.0f)
    , mfPeelingRPMFactor(0.0f)
    , mPeelOscillator()
    , mRandomGenerator()
    , mInAirRevThrottlePath()
    , mInAirRevRpmInterpolate()
    , mInAirRevVolumeInterpolate()
    , mfTimeInAir(0.0f)
    , mfTimeSinceLanding(0.0f)
{
    mWheelAttribs.mPeelSlow.X() = 0.2f;
    mWheelAttribs.mPeelSlow.Y() = 4.0f;
    mWheelAttribs.mPeelFast.X() = 0.2f;
    mWheelAttribs.mPeelFast.Y() = 4.0f;
    mWheelAttribs.mLateralSlow.X() = 1.0f;
    mWheelAttribs.mLateralSlow.Y() = 7.0f;
    mWheelAttribs.mLateralFast.X() = 2.5f;
    mWheelAttribs.mLateralFast.Y() = 13.0f;
    mWheelAttribs.mBrakeSlow.X() = 0.1f;
    mWheelAttribs.mBrakeSlow.Y() = 0.5f;
    mWheelAttribs.mBrakeFast.X() = 0.1f;
    mWheelAttribs.mBrakeFast.Y() = 0.5f;
    mWheelAttribs.mafSideRightLateralMultipler[0] = 0.8f;
    mWheelAttribs.mafSideRightLateralMultipler[1] = 1.1f;
    mWheelAttribs.mafSideLeftLateralMultipler[0] = 1.2f;
    mWheelAttribs.mafSideLeftLateralMultipler[1] = 0.95f;
    mWheelAttribs.mfSlowFastThreshold = 35.0f;
    mRandomGenerator.Construct();
}

WheelControl::~WheelControl()
{
}

s32 WheelControl::GetController(s32 aiSlot)
{
    // ARTIST 0x82685B68: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 2;
    case 2:
        return 4;
    case 3:
        return 8;
    case 4:
        return 9;
    default:
        return -1;
    }
}

void WheelControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685BD0: case bodies in the order 0, 4, 2, 8, 9, then the default's assert.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<Engines::PhysicsControl*>(apController);
        break;
    case 4:
        mpEngineControl = static_cast<Engines::EngineControl*>(apController);
        break;
    case 2:
        mpShiftControl = static_cast<Engines::ShiftControl*>(apController);
        break;
    case 8:
        mpLeft3dControl = static_cast<LeftSide3dControl*>(apController);
        break;
    case 9:
        mpRight3dControl = static_cast<RightSide3dControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Bad attach", BRN_WHEELCONTROL_CPP_FILE, 509);
        break;
    }
}

bool WheelControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    mfTimeInAir = 0.0f;
    mfTimeSinceLanding = 0.0f;
    for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        mWheelStatus[liWheel].mIsOnGround.Flush(true);
    mWheelData.Construct();
    mbPerformedDriftShift = false;
    return true;
}

// DWARF BrnWheelControl.cpp:599 (locals lWheels :603, luTotalWheelsOnGround :605, luTotalAttachedWheels :606, lCnt :608,
// liWheelIndex :611; calls GetRawPhysicsData, rw::math::fpu::IsSimilar, DataPoint<bool>::Update). The only assert is the
// inline GetRawPhysicsData's (BrnPhysicsControl.h:475, ARTIST 0x826B7610). The wheel is judged on the ground when its
// road contact says so and its suspension height is not within 0x820047C8 (0.05) of 0x820037C8 (-1.0).
void WheelControl::UpdateWheelStatus(f32 lf32TimeStep)
{
    const BrnPhysics::Vehicle::WheelLite* lWheels = mpPhysicsControl->GetRawPhysicsData()->maWheels;   // :603
    u32 luTotalWheelsOnGround = 0;      // :605
    u32 luTotalAttachedWheels = 0;      // :606
    for (int lCnt = 0; lCnt < 4; ++lCnt)    // :608
    {
        int32_t liWheelIndex = KAE_FLIPPED_WHEELS_LOOKUP[lCnt];     // :611
        // -1.0f is 0x820037C8 and 0.05f is 0x820047C8 (ARTIST 0x826B764C / 0x826B7658 load them).
        if (lWheels[liWheelIndex].mRoadContact.mbIsOnGround &&
            !rw::math::fpu::IsSimilar(lWheels[liWheelIndex].mfSuspensionHeight, -1.0f, 0.05f))   // :613
        {
            ++luTotalWheelsOnGround;                                // :620
            mWheelStatus[lCnt].mIsOnGround.Update(true);            // :621
        }
        else
        {
            mWheelStatus[lCnt].mIsOnGround.Update(false);
        }
        if (lWheels[lCnt].mbAttached)                               // :624
            ++luTotalAttachedWheels;                                // :626
        mWheelStatus[lCnt].mSurfaceType.Update(lWheels[liWheelIndex].mRoadContact.mCollisionTag.GetSurfaceId());   // :635
    }
    SetMixerInputValue(2, luTotalWheelsOnGround == 0 ? 0x7FFF : 0);      // :639
    SetMixerInputValue(5, luTotalAttachedWheels == 4 ? 0x7FFF : 0);      // :640
    mIsOnGround.Update(luTotalWheelsOnGround > 0);                   // :642
}

f32 WheelControl::LerpedNormalise(const rw::math::fpu::Vector2Template<f32>& arSlow,
                                  const rw::math::fpu::Vector2Template<f32>& arFast,
                                  f32 afValue, f32 afFraction) const
{
    const f32 lfMinimum = arSlow.X() + (arFast.X() - arSlow.X()) * afFraction;
    const f32 lfMaximum = arSlow.Y() + (arFast.Y() - arSlow.Y()) * afFraction;
    if (lfMaximum <= lfMinimum)
        return 0.0f;
    return Clamp((std::fabs(afValue) - lfMinimum) / (lfMaximum - lfMinimum), 0.0f, 1.0f);
}

void WheelControl::UpdateSkidValues(f32)
{
    CGS_ASSERT_AT(mpPhysicsControl != 0, "mpPhysicsControl", BRN_WHEELCONTROL_CPP_FILE, 717);
    const BrnSound::Vehicles::VehicleData* lpRaw = mpPhysicsControl->GetRawPhysicsData();
    CGS_ASSERT_AT(lpRaw != 0, "mpVehiclePhysicsData", CGS_ARTIST_BRNPHYSICSCONTROL_H_FILE, 475);
    const Engines::PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();

    f32 lfSpeedMPS = lrPhysics.mSpeedMPS.GetCurrent();
    if (lfSpeedMPS >= -0.1f && lfSpeedMPS <= 0.1f)
        lfSpeedMPS = 0.0f;
    const f32 lfAbsSpeed = std::fabs(lfSpeedMPS);
    if (KI_WHEEL_SPEW != 0)
        BrnSound::Debug::DebugComponent::mLogCombined
            << "[Sp-MPS: " << lfAbsSpeed << "]\t";

    mWheelData.mbReverse = lfAbsSpeed > 0.0f && lrPhysics.mGear.GetCurrent() == 0;
    const f32 lfSpeedFraction =
        Clamp(lfAbsSpeed, 0.0f, mWheelAttribs.mfSlowFastThreshold) /
        mWheelAttribs.mfSlowFastThreshold;

    for (s32 liSide = 0; liSide < E_MAX_SIDES; ++liSide)
    {
        f32 lfSidePeel = 0.0f;
        f32 lfSideBrake = 0.0f;
        f32 lfSideLateral = 0.0f;
        s32 liGrounded = 0;
        for (s32 liWheelSlot = liSide; liWheelSlot < 4; liWheelSlot += 2)
        {
            const BrnPhysics::Vehicle::WheelLite& lrWheel =
                lpRaw->maWheels[KAE_FLIPPED_WHEELS_LOOKUP[liWheelSlot]];
            f32 lfLongSlip = 0.0f;
            f32 lfLateral = 0.0f;
            f32 lfWheelBrake = 0.0f;
            f32 lfWheelPeel = 0.0f;
            if (lrWheel.mRoadContact.mbIsOnGround)
            {
                const f32 lfRoadLong = lrWheel.mfRoadLongSpeed;
                const f32 lfWheelLong = lrWheel.mfWheelLongSpeed;
                const f32 lfLongDenominator = (std::max)(std::fabs(lfRoadLong), 1.0f);
                lfLongSlip = std::fabs((lfWheelLong - lfRoadLong) / lfLongDenominator);
                if (!lrPhysics.IsCrashing.GetCurrent())
                {
                    const f32* lpMultiplier = lrWheel.mfRoadLatSpeed >= 0.0f
                        ? mWheelAttribs.mafSideRightLateralMultipler
                        : mWheelAttribs.mafSideLeftLateralMultipler;
                    lfLateral = lpMultiplier[liSide] * std::fabs(lrWheel.mfRoadLatSpeed);
                }

                ++liGrounded;
                const f32 lfWheelSign = lfWheelLong == 0.0f ? 0.0f : (lfWheelLong > 0.0f ? 1.0f : -1.0f);
                const f32 lfRoadSign = lfRoadLong == 0.0f ? 0.0f : (lfRoadLong > 0.0f ? 1.0f : -1.0f);
                if (std::fabs(lfWheelSign - lfRoadSign) <= 0.00000011920929f &&
                    lfWheelLong < lfRoadLong)
                {
                    lfWheelBrake = lfLongSlip;
                    lfSideBrake = (std::max)(lfSideBrake, lfLongSlip);
                }
                else
                {
                    lfWheelPeel = lfLongSlip;
                    lfSidePeel = (std::max)(lfSidePeel, lfLongSlip);
                }
                lfSideLateral = (std::max)(lfSideLateral, lfLateral);
            }

            // ARTIST 0x826B78A0 writes one TTY row for every wheel slot, including
            // airborne wheels (whose three measurements are zero).
            if (KI_WHEEL_SPEW != 0)
            {
                CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
                lrLog << "Lat(" << KAPC_WHEEL_NAMES[liWheelSlot] << "):" << lfLateral << "\t";
                lrLog << "Brake(" << KAPC_WHEEL_NAMES[liWheelSlot] << "):" << lfWheelBrake << "\t";
                lrLog << "Peel(" << KAPC_WHEEL_NAMES[liWheelSlot] << "):" << lfWheelPeel << "\t";
            }
        }

        WheelSide& lrSide = mWheelData.maSide[liSide];
        lrSide.mbIsOnGround.Update(liGrounded != 0);
        lrSide.mfBrake = Approach(lrSide.mfBrake, lfSideBrake, 100.0f, 100.0f);
        lrSide.mfPeel = Approach(lrSide.mfPeel, lfSidePeel, 100.0f, 100.0f);
        lrSide.mfLateral = lfSideLateral >= 1.0f
            ? lfSideLateral : Approach(lrSide.mfLateral, lfSideLateral, 100.0f, 100.0f);
        lrSide.mfBrakeNormalized = LerpedNormalise(
            mWheelAttribs.mBrakeSlow, mWheelAttribs.mBrakeFast, lrSide.mfBrake, lfSpeedFraction);
        lrSide.mfPeelNormalized = LerpedNormalise(
            mWheelAttribs.mPeelSlow, mWheelAttribs.mPeelFast, lrSide.mfPeel, lfSpeedFraction);
        lrSide.mfLateralNormalized = LerpedNormalise(
            mWheelAttribs.mLateralSlow, mWheelAttribs.mLateralFast, lrSide.mfLateral, lfSpeedFraction);

        if (KI_WHEELSIDE_SPEW != 0)
        {
            CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
            lrLog << "SideLat(" << KAPC_SIDE_NAMES[liSide] << "):" << lfSideLateral << "\t";
            lrLog << "SideBrake(" << KAPC_SIDE_NAMES[liSide] << "):" << lfSideBrake << "\t";
            lrLog << "SidePeel(" << KAPC_SIDE_NAMES[liSide] << "):" << lfSidePeel << "\t";
            lrLog << "SideLatNorm(" << KAPC_SIDE_NAMES[liSide] << "):"
                  << lrSide.mfLateralNormalized << "\t";
            lrLog << "SideBrakeNorm(" << KAPC_SIDE_NAMES[liSide] << "):"
                  << lrSide.mfBrakeNormalized << "\t";
            lrLog << "SidePeelNorm(" << KAPC_SIDE_NAMES[liSide] << "):"
                  << lrSide.mfPeelNormalized << "\t";
        }
        SetMixerInputValue(liSide, liGrounded == 0 ? 0x7FFF : 0);
    }

    if (KI_WHEELSIDE_SPEW != 0)
        BrnSound::Debug::DebugComponent::mLogCombined << "\n";
    if (KI_WHEEL_SPEW != 0)
        BrnSound::Debug::DebugComponent::mLogCombined << "\n";
}

void WheelControl::UpdateDriftingRPM()
{
    // DWARF cpp:193..; locals lfOriginalPhysicsRPM (cpp:196) and lfPhysicRPM (cpp:197). The
    // shift timer runs on the owning state's delta time (ARTIST 0x826B7414: mpState+0x50).
    const Engines::PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    mfDriftingShiftOccured -= mpState->GetDeltaTime();
    const f32 lfOriginalPhysicsRPM = lrPhysics.mNormalizedRpm.GetCurrent();
    f32 lfPhysicRPM = lfOriginalPhysicsRPM;
    mfDriftingRPMFactor = 1.0f -
        (1.0f - KF_DRIFT_DRIFT_RPM_SCALE_FACTOR) * lrPhysics.mDrifting.GetCurrent();
    if (mbPerformedDriftShift)
        mfDriftingRPMFactor *= KF_DRIFT_RPM_POST_SHIFT_FACTOR;

    if (lrPhysics.mGear.GetCurrent() >= 4)
    {
        lfPhysicRPM = mfDriftingRPMFactor * lfOriginalPhysicsRPM;
        if (mfDriftingRPMFactor < KF_DRIFT_RPM_SHIFT_FACTOR)
        {
            if (!mpShiftControl->IsActive() && mfDriftingShiftOccured < 0.0f)
            {
                mbIsDriftUpShift = false;
                mpShiftControl->BeginDownShift(this);
                mbPerformedDriftShift = true;
                mfDriftingShiftOccured = KF_DRIFT_TIME_BETWEEN_SHIFTS;
                if ((::KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1) ||
                    (GetStateId() == 2 && GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
                {
                    BrnSound::Debug::DebugComponent::mLogCombined
                        << "<-------------Drift Shift Down----------------->\n";
                }
            }
        }
        else if (mfDriftingRPMFactor > KF_DRIFT_RPM_UP_SHIFT_FACTOR && mbPerformedDriftShift)
        {
            if ((::KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1) ||
                (GetStateId() == 2 && GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "<-------------Drift Shift UP----------------->\n";
            }
            mbIsDriftUpShift = true;
            mbPerformedDriftShift = false;
            mpShiftControl->BeginUpShift(this);
        }
    }
    mfRPMDueToDrift = lfPhysicRPM - lfOriginalPhysicsRPM;
}

void WheelControl::UpdatePeelRPM(f32)
{
    // ARTIST/DecFIGS compile this method to a bare return.
}

void WheelControl::UpdateWheelsInAirRPM(f32 afTimeStep)
{
    const BrnSound::Vehicles::VehicleData* lpRaw = mpPhysicsControl->GetRawPhysicsData();
    const Engines::PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    switch (meInAirRevState)
    {
    case E_IN_AIR_REV_STATE_NONE:
        if (!mIsOnGround.GetCurrent() &&
            (lrPhysics.mSpeedMPH.GetCurrent() > 5.0f || lpRaw->mbCrashing))
        {
            meInAirRevState = E_IN_AIR_REV_STATE_ASCENDING;
            const f32 lfThrottleHighTime = (std::max)(
                KF_IN_AIR_ASCENDING_TIME - KF_IN_AIR_THROTTLE_TRANSITION, 0.0f);
            mInAirRevThrottlePath.ClearStages();
            mInAirRevThrottlePath.AddStage(mpEngineControl->GetAudioThrottle().GetCurrent(),
                1.0f, KF_IN_AIR_THROTTLE_TRANSITION, CgsSound::Utils::Curve::E_LINEAR);
            mInAirRevThrottlePath.AddStage(1.0f, 1.0f, lfThrottleHighTime,
                CgsSound::Utils::Curve::E_LINEAR);
            mInAirRevThrottlePath.AddStage(1.0f, 0.0f, KF_IN_AIR_THROTTLE_TRANSITION,
                CgsSound::Utils::Curve::E_LINEAR);
            const f32 lfRpm = mpEngineControl->GetAudioRPM().GetCurrent();
            mInAirRevRpmInterpolate.Initialize(lfRpm,
                Clamp(lfRpm + KF_IN_AIR_RPM_BOOST, 1000.0f, 10000.0f),
                KF_IN_AIR_ASCENDING_TIME, CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInAirRevVolumeInterpolate.Initialize(
                mpEngineControl->GetAudioEngVolume().GetCurrent(), KF_IN_AIR_MAX_VOLUME,
                KF_IN_AIR_ASCENDING_TIME, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
        }
        break;

    case E_IN_AIR_REV_STATE_ASCENDING:
        mInAirRevThrottlePath.Update(afTimeStep);
        mInAirRevRpmInterpolate.Update(afTimeStep);
        mInAirRevVolumeInterpolate.Update(afTimeStep);
        if (mInAirRevRpmInterpolate.IsFinished())
        {
            meInAirRevState = E_IN_AIR_REV_STATE_DESCENDING;
            mInAirRevRpmInterpolate.Initialize(mpEngineControl->GetAudioRPM().GetCurrent(),
                1000.0f, KF_IN_AIR_DESCENDING_TIME, CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInAirRevVolumeInterpolate.Initialize(
                mpEngineControl->GetAudioEngVolume().GetCurrent(), 1.0f,
                KF_IN_AIR_DESCENDING_TIME, CgsSound::Utils::Curve::E_POWER);
            break;
        }
        if (mIsOnGround.GetCurrent())
        {
            meInAirRevState = E_IN_AIR_REV_STATE_MERGING;
            const f32 lfMergeTimeMs = mInAirRevRpmInterpolate.GetElapsedTime() * 1000.0f;
            mInAirRevRpmInterpolate.Initialize(mInAirRevRpmInterpolate.GetValueFloat(),
                mpEngineControl->GetTargetRPM(), lfMergeTimeMs,
                CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInAirRevVolumeInterpolate.Initialize(mInAirRevVolumeInterpolate.GetValueFloat(),
                1.0f, lfMergeTimeMs, CgsSound::Utils::Curve::E_POWER);
        }
        break;

    case E_IN_AIR_REV_STATE_DESCENDING:
        mInAirRevThrottlePath.Update(afTimeStep);
        mInAirRevRpmInterpolate.Update(afTimeStep);
        mInAirRevVolumeInterpolate.Update(afTimeStep);
        if (mIsOnGround.GetCurrent())
        {
            meInAirRevState = E_IN_AIR_REV_STATE_MERGING;
            mInAirRevRpmInterpolate.Initialize(mInAirRevRpmInterpolate.GetValueFloat(),
                mpEngineControl->GetTargetRPM(), KF_IN_AIR_ASCENDING_TIME,
                CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInAirRevVolumeInterpolate.Initialize(mInAirRevVolumeInterpolate.GetValueFloat(),
                1.0f, KF_IN_AIR_ASCENDING_TIME, CgsSound::Utils::Curve::E_POWER);
        }
        break;

    case E_IN_AIR_REV_STATE_MERGING:
        mInAirRevThrottlePath.Update(afTimeStep, lrPhysics.mThrottle.GetCurrent());
        mInAirRevRpmInterpolate.Update(afTimeStep, mpEngineControl->GetTargetRPM());
        mInAirRevVolumeInterpolate.Update(afTimeStep);
        if (mInAirRevRpmInterpolate.IsFinished())
            meInAirRevState = E_IN_AIR_REV_STATE_NONE;
        break;
    }
}

void WheelControl::UpdateParams(f32 afTimeStep)
{
    UpdateWheelStatus(afTimeStep);
    UpdateWheelsInAirRPM(afTimeStep);
    if (GetStateId() == 1)
    {
        UpdateDriftingRPM();
        UpdateSkidValues(afTimeStep);
    }
    // ARTIST 0x826D06C0 / PS3 WheelControl::UpdateParams: the landing test goes through the
    // header accessor IsOnGround() (DWARF h:448, returns the DataPoint by value).
    mfAudioRPM = mfRPMDueToDrift + mfRPMDueToPeel;
    if (IsOnGround().GetCurrent())
    {
        mfTimeInAir = 0.0f;
        mfTimeSinceLanding += afTimeStep;
    }
    else
    {
        mfTimeSinceLanding = 0.0f;
        mfTimeInAir += afTimeStep;
    }
}

f32 WheelControl::GetStartRPM()
{
    return mpEngineControl->GetAudioRPM().GetCurrent();
}

f32 WheelControl::GetTargetRPM()
{
    // DWARF cpp:975 local lfTargetRPM; rw::math::fpu::Clamp (fsel pair, ARTIST 0x826B86F0).
    f32 lfTargetRPM = Clamp(mpEngineControl->GetTargetRPM(), 1000.0f, 10000.0f);
    if (mbIsDriftUpShift && mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() == 5)
        lfTargetRPM -= KF_DRIFT_UP_SHIFT_TARGET_RPM_OFFSET;
    return lfTargetRPM;
}

f32 WheelControl::GetRiseFromRPM()
{
    return mpEngineControl->GetAudioRPM().GetCurrent() - KF_DRIFT_SHIFT_RISE_FROM_RPM;
}

// ARTIST 0x82F2F750: {0x20010, "AIWheelControl", WheelControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> AIWheelControl::sTypeInfo(
    0x20010, "AIWheelControl", &BrnSound::Vehicles::Wheels::WheelControl::sTypeInfo, &AIWheelControl::CreateObject);

CgsSound::Logic::EffectControl* AIWheelControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) AIWheelControl();
    else
        return new (sTypeInfo.typeName, true) AIWheelControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* AIWheelControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* AIWheelControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* AIWheelControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

AIWheelControl::AIWheelControl()
    : WheelControl()
{
}

// (~AIWheelControl is implicit: see the header.)

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
