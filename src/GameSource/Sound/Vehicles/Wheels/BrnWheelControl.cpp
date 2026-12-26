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
    , meInAirRevState(E_IN_AIR_REV_STATE_NONE)
    , mIsOnGround(false)
    , mfAudioRPM(0.0f)
    , mfRPMDueToDrift(0.0f)
    , mfDriftingRPMFactor(0.0f)
    , mfDriftingShiftOccured(0.0f)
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
    // ARTIST 0x826CFE1C..0x826CFED4 stores the tuning in this order.
    mWheelAttribs.mBrakeSlow = rw::math::fpu::Vector2Template<f32>(0.1f, 0.5f);
    mWheelAttribs.mBrakeFast = rw::math::fpu::Vector2Template<f32>(0.1f, 0.5f);
    mWheelAttribs.mPeelSlow = rw::math::fpu::Vector2Template<f32>(0.2f, 4.0f);      // 0x82004744, 0x82004EF4
    mWheelAttribs.mPeelFast = rw::math::fpu::Vector2Template<f32>(0.2f, 4.0f);      // 0x82004744, 0x82004EF4
    mWheelAttribs.mLateralSlow = rw::math::fpu::Vector2Template<f32>(1.0f, 7.0f);   // 0x82001C98, 0x820054D0
    mWheelAttribs.mLateralFast = rw::math::fpu::Vector2Template<f32>(2.5f, 13.0f);  // 0x82005548, 0x820139EC
    mWheelAttribs.mfSlowFastThreshold = 35.0f;
    mWheelAttribs.mafSideLeftLateralMultipler[0] = 1.2f;
    mWheelAttribs.mafSideLeftLateralMultipler[1] = 0.95f;
    mWheelAttribs.mafSideRightLateralMultipler[0] = 0.8f;
    mWheelAttribs.mafSideRightLateralMultipler[1] = 1.1f;
    mRandomGenerator.Construct();
    mbPerformedDriftShift = false;                                                          // 0x826D0088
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
        // ARTIST shifts, then masks (0x826B76BC / 0x826B76C0), which CollisionTag::GetSurfaceId's mask-then-shift body does not
        // give; the PS3 dump lists GetSurfaceId among this unit's inlines, so the original spelling is open.
        mWheelStatus[lCnt].mSurfaceType.Update((lWheels[liWheelIndex].mRoadContact.mCollisionTag.GetMaterialTag() >> 4) & 0x3F);   // :635
    }
    SetMixerInputValue(2, luTotalWheelsOnGround == 0 ? 0x7FFF : 0);      // :639
    SetMixerInputValue(5, luTotalAttachedWheels == 4 ? 0x7FFF : 0);      // :640
    mIsOnGround.Update(luTotalWheelsOnGround > 0);                   // :642
}

// DWARF BrnWheelControl.cpp:708..905 (locals in _compile/BrnSoundUnity.cpp, calls: GetRawPhysicsData, the DataPoint
// conversions, fpu IsZero / Abs / Clamp / Min / Max / Sgn / Lerp, StrStreamBase::operator<<, LerpedNormalise x3).
// ARTIST 0x826B78A0. Every function static below is a non-const float in .data (0x82F2FD10..0x82F2FD28), read where it is used.
void WheelControl::UpdateSkidValues(f32 lf32timeStep)
{
    using namespace rw::math::fpu;
    static f32 KF_VEHICLE_SPEED_ZERO_TOLERANCE = 0.1f;     // :715, 0x82F2FD28
    CGS_ASSERT_AT(mpPhysicsControl != 0, "mpPhysicsControl", BRN_WHEELCONTROL_CPP_FILE, 717);
    // The assert at BrnPhysicsControl.h line 475 (ARTIST 0x826B78FC, string 0x820ABA78) is GetRawPhysicsData's own, header-inline.
    const BrnSound::Vehicles::VehicleData* lpRawPhysics = mpPhysicsControl->GetRawPhysicsData();   // :719
    bool lbCrashing = mpPhysicsControl->GetPhysicsData().IsCrashing;                  // :722
    f32 lfVehicleSpeedMPS = mpPhysicsControl->GetPhysicsData().mSpeedMPS.GetCurrent();   // :724
    if (IsZero(lfVehicleSpeedMPS, KF_VEHICLE_SPEED_ZERO_TOLERANCE))                   // :725
    {
        lfVehicleSpeedMPS = 0.0f;
    }
    lfVehicleSpeedMPS = Abs(lfVehicleSpeedMPS);                                       // one fabs, before the print branch (0x826B7974)
    if (KI_WHEEL_SPEW != 0)                                                           // :728
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "[Sp-MPS: " << lfVehicleSpeedMPS << "]\t";
    }
    mWheelData.mbReverse = lfVehicleSpeedMPS > 0.0f &&
                           mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() == 0;   // :731
    f32 lfToleranceSpeedMultipler =
        Clamp(lfVehicleSpeedMPS, 0.0f, mWheelAttribs.mfSlowFastThreshold) /
        mWheelAttribs.mfSlowFastThreshold;                                            // :733..:735
    for (u32 i = 0; i < E_MAX_SIDES; ++i)                                             // :737
    {
        f32 lfBrakeSide = 0.0f;                                                       // :739
        f32 lfPeelSide = 0.0f;                                                        // :740
        f32 lfLateralSide = 0.0f;                                                     // :741
        u32 luSideWheelsOnGround = 0;                                                 // :742
        for (u32 luWheelIndex = i; luWheelIndex < 4; luWheelIndex += 2)               // :745
        {
            f32 lfLongSlipRatio = 0.0f;                                               // :749
            f32 lfLateralSlipRatio = 0.0f;                                            // :750
            f32 lfBrake = 0.0f;                                                       // :751
            f32 lfPeel = 0.0f;                                                        // :752
            u32 luRealWheelIndex = KAE_FLIPPED_WHEELS_LOOKUP[luWheelIndex];           // :755
            const BrnPhysics::Vehicle::WheelLite& lWheel = lpRawPhysics->maWheels[luRealWheelIndex];   // :757
            if (lWheel.mRoadContact.mbIsOnGround)                                     // :759
            {
                static f32 KF_MIN_VELOCITY = 1.0f;                                    // :761, 0x82F2FD24
                f32 lfLongRoadSpeedMax = Max(Abs(lWheel.mfRoadLongSpeed), KF_MIN_VELOCITY);   // :764
                lfLongSlipRatio = Abs((lWheel.mfWheelLongSpeed - lWheel.mfRoadLongSpeed) / lfLongRoadSpeedMax);   // :765
                if (!lbCrashing)                                                      // :768
                {
                    // PS3 :775 / :777 / :781: the absolute speed, then an if / else that scales it in place.
                    lfLateralSlipRatio = Abs(lWheel.mfRoadLatSpeed);
                    if (lWheel.mfRoadLatSpeed >= 0.0f)
                    {
                        lfLateralSlipRatio *= mWheelAttribs.mafSideRightLateralMultipler[i];
                    }
                    else
                    {
                        lfLateralSlipRatio *= mWheelAttribs.mafSideLeftLateralMultipler[i];
                    }
                }
                ++luSideWheelsOnGround;                                               // :785
                // Two tests, not one: ARTIST numbers lfPeel ahead of lfBrake (f29 / f28, 0x826B7B0C..0x826B7BE4), as when it is set in two arms.
                if (IsZero(Sgn(lWheel.mfWheelLongSpeed) - Sgn(lWheel.mfRoadLongSpeed)))   // :788
                {
                    if (lWheel.mfWheelLongSpeed < lWheel.mfRoadLongSpeed)             // :791
                    {
                        lfBrake = lfLongSlipRatio;
                    }
                    else
                    {
                        lfPeel = lfLongSlipRatio;
                    }
                }
                else
                {
                    lfPeel = lfLongSlipRatio;
                }
            }
            lfLateralSide = Max(lfLateralSide, lfLateralSlipRatio);
            lfBrakeSide = Max(lfBrakeSide, lfBrake);
            lfPeelSide = Max(lfPeelSide, lfPeel);
            if (KI_WHEEL_SPEW != 0)                                                   // :812
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "Lat(" << KAPC_WHEEL_NAMES[luWheelIndex] << "):" << lfLateralSlipRatio << "\t";
                BrnSound::Debug::DebugComponent::mLogCombined << "Brake(" << KAPC_WHEEL_NAMES[luWheelIndex] << "):" << lfBrake << "\t";
                BrnSound::Debug::DebugComponent::mLogCombined << "Peel(" << KAPC_WHEEL_NAMES[luWheelIndex] << "):" << lfPeel << "\t";
            }
        }
        mWheelData.maSide[i].mbIsOnGround = (luSideWheelsOnGround != 0);
        static f32 KF_LONG_DOWN_LAG = 100.0f;                                         // :821, 0x82F2FD1C
        static f32 KF_LONG_UP_LAG = 100.0f;                                           // :822, 0x82F2FD20
        static f32 KF_LAT_DOWN_LAG = 100.0f;                                          // :823, 0x82F2FD10
        static f32 KF_LAT_UP_LAG = 100.0f;                                            // :824, 0x82F2FD14
        static f32 KF_LAT_LAG_MAX_THRESHOLD = 1.0f;                                   // :826, 0x82F2FD18
        // ARTIST joins the three arms before one store (0x826B7EDC / 0x826B7F10): a conditional expression.
        mWheelData.maSide[i].mfBrake =
            (lfBrakeSide - mWheelData.maSide[i].mfBrake > KF_LONG_UP_LAG) ? mWheelData.maSide[i].mfBrake + KF_LONG_UP_LAG :  // :829
            (mWheelData.maSide[i].mfBrake - lfBrakeSide > KF_LONG_DOWN_LAG) ? mWheelData.maSide[i].mfBrake - KF_LONG_DOWN_LAG :
            lfBrakeSide;
        mWheelData.maSide[i].mfPeel =
            (lfPeelSide - mWheelData.maSide[i].mfPeel > KF_LONG_UP_LAG) ? mWheelData.maSide[i].mfPeel + KF_LONG_UP_LAG :   // :833
            (mWheelData.maSide[i].mfPeel - lfPeelSide > KF_LONG_DOWN_LAG) ? mWheelData.maSide[i].mfPeel - KF_LONG_DOWN_LAG :
            lfPeelSide;
        if (lfLateralSide < KF_LAT_LAG_MAX_THRESHOLD)                                 // :837
        {
            mWheelData.maSide[i].mfLateral =
                (lfLateralSide - mWheelData.maSide[i].mfLateral > KF_LAT_UP_LAG) ? mWheelData.maSide[i].mfLateral + KF_LAT_UP_LAG :   // :840
                (mWheelData.maSide[i].mfLateral - lfLateralSide > KF_LAT_DOWN_LAG) ? mWheelData.maSide[i].mfLateral - KF_LAT_DOWN_LAG :
                lfLateralSide;
        }
        else
        {
            mWheelData.maSide[i].mfLateral = lfLateralSide;                           // :845
        }
        mWheelData.maSide[i].mfBrakeNormalized = LerpedNormalise(
            mWheelAttribs.mBrakeSlow, mWheelAttribs.mBrakeFast, mWheelData.maSide[i].mfBrake, lfToleranceSpeedMultipler);   // :856
        mWheelData.maSide[i].mfPeelNormalized = LerpedNormalise(
            mWheelAttribs.mPeelSlow, mWheelAttribs.mPeelFast, mWheelData.maSide[i].mfPeel, lfToleranceSpeedMultipler);      // :863
        mWheelData.maSide[i].mfLateralNormalized = LerpedNormalise(
            mWheelAttribs.mLateralSlow, mWheelAttribs.mLateralFast, mWheelData.maSide[i].mfLateral, lfToleranceSpeedMultipler);   // :870
        switch (i)                                                                    // :873
        {
        case 0:
            SetMixerInputValue(0, luSideWheelsOnGround == 0 ? 0x7FFF : 0);            // :877
            break;
        case 1:
            SetMixerInputValue(1, luSideWheelsOnGround == 0 ? 0x7FFF : 0);            // :883
            break;
        default:
            CGS_FAIL_AT("Shouldn't get here", BRN_WHEELCONTROL_CPP_FILE, 889);
            break;
        }
        if (KI_WHEELSIDE_SPEW != 0)                                                   // :894
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "SideLat(" << KAPC_SIDE_NAMES[i] << "):" << lfLateralSide << "\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "SideBrake(" << KAPC_SIDE_NAMES[i] << "):" << lfBrakeSide << "\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "SidePeel(" << KAPC_SIDE_NAMES[i] << "):" << lfPeelSide << "\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "SideLatNorm(" << KAPC_SIDE_NAMES[i] << "):"
                                                          << mWheelData.maSide[i].mfLateralNormalized << "\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "SideBrakeNorm(" << KAPC_SIDE_NAMES[i] << "):"
                                                          << mWheelData.maSide[i].mfBrakeNormalized << "\t";
            BrnSound::Debug::DebugComponent::mLogCombined << "SidePeelNorm(" << KAPC_SIDE_NAMES[i] << "):"
                                                          << mWheelData.maSide[i].mfPeelNormalized << "\t";
        }
    }
    if (KI_WHEELSIDE_SPEW != 0)                                                       // :903
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "\n";
    }
    if (KI_WHEEL_SPEW != 0)                                                           // :904
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "\n";
    }
}

void WheelControl::UpdateDriftingRPM()
{
    // DWARF cpp:193..; locals lfOriginalPhysicsRPM (cpp:196) and lfPhysicRPM (cpp:197). The
    // shift timer runs on the owning state's delta time (ARTIST 0x826B7414: mpState+0x50).
    mfDriftingShiftOccured -= mpState->GetDeltaTime();
    f32 lfOriginalPhysicsRPM = mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent();
    f32 lfPhysicRPM = lfOriginalPhysicsRPM;
    mfDriftingRPMFactor = 1.0f -
        (1.0f - KF_DRIFT_DRIFT_RPM_SCALE_FACTOR) * mpPhysicsControl->GetPhysicsData().mDrifting.GetCurrent();
    if (mbPerformedDriftShift)
        mfDriftingRPMFactor *= KF_DRIFT_RPM_POST_SHIFT_FACTOR;

    if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() >= 4)
    {
        lfPhysicRPM = mfDriftingRPMFactor * lfOriginalPhysicsRPM;
        // ARTIST 0x826B7494 / 0x826B74C0 / 0x826B74D4: any failed test goes on to the up-shift test.
        if (mfDriftingRPMFactor < KF_DRIFT_RPM_SHIFT_FACTOR && !mpShiftControl->IsActive() && mfDriftingShiftOccured < 0.0f)
        {
            mbIsDriftUpShift = false;
            mpShiftControl->BeginDownShift(this);
            mbPerformedDriftShift = true;
            mfDriftingShiftOccured = KF_DRIFT_TIME_BETWEEN_SHIFTS;
            if ((::KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1) ||
                (GetStateId() == 2 && GetStateBase()->GetInstanceID() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "<-------------Drift Shift Down----------------->\n";
            }
        }
        else if (mfDriftingRPMFactor > KF_DRIFT_RPM_UP_SHIFT_FACTOR && mbPerformedDriftShift)
        {
            if ((::KI_DEBUG_PRINT_ENGINE_INFO != 0 && GetStateId() == 1) ||
                (GetStateId() == 2 && GetStateBase()->GetInstanceID() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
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

void WheelControl::UpdateWheelsInAirRPM(f32 lf32TimeStep)
{
    switch (meInAirRevState)
    {
    case E_IN_AIR_REV_STATE_NONE:
        // PS3 :273 has two GetRawPhysicsData inlines (0x849BFC / 0x849C20); ARTIST calls it out of line twice
        // (0x826D01D0 / 0x826D01E4). The 5.0f is 0x820ABCD8.
        if (!mIsOnGround.GetCurrent() &&
            ((mpPhysicsControl->GetPhysicsData().mSpeedMPH.GetCurrent() > 5.0f && !mpPhysicsControl->GetRawPhysicsData()->mbCrashing) ||
             mpPhysicsControl->GetRawPhysicsData()->mbCrashing))
        {
            meInAirRevState = E_IN_AIR_REV_STATE_ASCENDING;
            // PS3 :281/:282: the subtraction, then a plain `< 0` clamp (no scalar.h inline at 0x849C3C..0x849C5C).
            f32 lfThrottleHighTime = KF_IN_AIR_ASCENDING_TIME - KF_IN_AIR_THROTTLE_TRANSITION;
            if (lfThrottleHighTime < 0.0f)
                lfThrottleHighTime = 0.0f;
            mInAirRevThrottlePath.ClearStages();
            mInAirRevThrottlePath.AddStage(mpEngineControl->GetAudioThrottle().GetCurrent(),
                1.0f, KF_IN_AIR_THROTTLE_TRANSITION, CgsSound::Utils::Curve::E_LINEAR);
            mInAirRevThrottlePath.AddStage(1.0f, 1.0f, lfThrottleHighTime,
                CgsSound::Utils::Curve::E_LINEAR);
            mInAirRevThrottlePath.AddStage(1.0f, 0.0f, KF_IN_AIR_THROTTLE_TRANSITION,
                CgsSound::Utils::Curve::E_LINEAR);
            // The clamp bounds are 1000.0 (0x82009E10) and 10000.0 (0x82005D9C).
            f32 lfInAirMaxRpm = Clamp(mpEngineControl->GetAudioRPM().GetCurrent() + KF_IN_AIR_RPM_BOOST, 1000.0f, 10000.0f);
            mInAirRevRpmInterpolate.Initialize(mpEngineControl->GetAudioRPM().GetCurrent(),
                lfInAirMaxRpm,
                KF_IN_AIR_ASCENDING_TIME, CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInAirRevVolumeInterpolate.Initialize(
                mpEngineControl->GetAudioEngVolume().GetCurrent(), KF_IN_AIR_MAX_VOLUME,
                KF_IN_AIR_ASCENDING_TIME, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
        }
        break;

    case E_IN_AIR_REV_STATE_ASCENDING:
        mInAirRevThrottlePath.Update(lf32TimeStep);
        mInAirRevRpmInterpolate.Update(lf32TimeStep);
        mInAirRevVolumeInterpolate.Update(lf32TimeStep);
        if (mInAirRevRpmInterpolate.IsFinished())
        {
            meInAirRevState = E_IN_AIR_REV_STATE_DESCENDING;
            // 1000.0 is 0x82009E10.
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
            // 1000.0 is 0x82009E10 (the ms conversion, 0x826D03F0).
            f32 lfElapsedTimeMilliSecs = mInAirRevRpmInterpolate.GetElapsedTime() * 1000.0f;
            mInAirRevRpmInterpolate.Initialize(mInAirRevRpmInterpolate.GetValueFloat(),
                mpEngineControl->GetTargetRPM(), lfElapsedTimeMilliSecs,
                CgsSound::Utils::Curve::E_EQ_PWR_SQ);
            mInAirRevVolumeInterpolate.Initialize(mInAirRevVolumeInterpolate.GetValueFloat(),
                1.0f, lfElapsedTimeMilliSecs, CgsSound::Utils::Curve::E_POWER);
        }
        break;

    case E_IN_AIR_REV_STATE_DESCENDING:
        mInAirRevThrottlePath.Update(lf32TimeStep);
        mInAirRevRpmInterpolate.Update(lf32TimeStep);
        mInAirRevVolumeInterpolate.Update(lf32TimeStep);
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
        mInAirRevThrottlePath.Update(lf32TimeStep, mpPhysicsControl->GetPhysicsData().mThrottle.GetCurrent());
        mInAirRevRpmInterpolate.Update(lf32TimeStep, mpEngineControl->GetTargetRPM());
        mInAirRevVolumeInterpolate.Update(lf32TimeStep);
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

// AIWheelControl::GetController @ 0x82685CD0 (PS3 line table BrnWheelControl.cpp:1022): an AI car attaches the physics and
// the engine control only.
s32 AIWheelControl::GetController(s32 aiSlot)
{
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 4;
    default:
        return -1;
    }
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
