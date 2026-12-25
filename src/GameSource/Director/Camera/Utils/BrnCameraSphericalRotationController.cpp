#include "GameSource/Director/Camera/Utils/BrnCameraSphericalRotationController.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT_STREAM_AT
#include "GameSource/Director/Camera/Utils/CameraUtils.h"    // GetSmallestDifferenceBetweenDegsAngles
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"          // rw::math::vpu::Abs

// ARTIST passes this path to its asserts (0x82009C88).
#undef CGS_ARTIST_FILE
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Utils/BrnCameraSphericalRotationController.cpp"
#include "rw/math/fpu/scalar_operation.h"                    // rw::math::fpu::{Abs, IsValid}

// BrnDirector::Camera::Utils::CameraSphericalRotationController -- reconstructed from
// BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (2 ledger functions):
//   CameraSphericalRotationController::Update    @0x8223F808
//   CameraSphericalRotationController::Construct (inlined on the console -- see its banner)
//

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{
namespace
{
    // DWARF lists the file constants, .cpp:38..:52, without their names; ARTIST holds them at 0x82001B24..0x82001B50.
    const f32 KF_DEAD_ZONE             = 0.1f;
    const f32 KF_YAW_SPEED             = 90.0f;
    const f32 KF_YAW_SPRING            = 750.0f;
    const f32 KF_PITCH_SPEED           = 45.0f;
    const f32 KF_YAW_RETURN_RATE       = 0.075f;
    const f32 KF_PITCH_CENTERING_RATE  = 0.05f;
    // DWARF .h:129 / :130 declare the yaw limits `extern`: Update loads them again at each use (0x82001B3C / 0x82001B40).
    extern const f32 KF_YAW_MAX        = 179.0f;
    extern const f32 KF_YAW_MIN        = -179.0f;
    const f32 KF_YAW_MAX_DAMPENING     = 10.0f;
    const f32 KF_YAW_MIN_DAMPENING     = -10.0f;
    const f32 KF_PITCH_DAMPENING_RANGE = 8.0f;
}

// ARTIST 0x8223F808, DWARF BrnCameraSphericalRotationController.cpp:83; the line numbers below are the PS3 line table's.
void CameraSphericalRotationController::Update(f32 lfTimestep, const Vector2 lStick,
                                               bool lbLookback, bool lbPaused,
                                               f32 lfMinPitch, f32 lfMaxPitch)
{
    SmoothMover::Parameters lPitchMoverParams;             // :85
    lPitchMoverParams.mbUseCentering       = false;        // :86
    lPitchMoverParams.mbUseLimits          = true;
    lPitchMoverParams.mfBrakingLag         = 0.5f;
    lPitchMoverParams.mfNormalLag          = 0.1f;
    lPitchMoverParams.mfCenteringRate      = KF_PITCH_CENTERING_RATE;
    lPitchMoverParams.mfCenteringRateBlend = KF_PITCH_CENTERING_RATE;
    lPitchMoverParams.mfDampeningRange     = KF_PITCH_DAMPENING_RANGE;
    lPitchMoverParams.mfMinValue           = lfMinPitch;
    lPitchMoverParams.mfMaxValue           = lfMaxPitch;
    lPitchMoverParams.mfMaxSpeed           = KF_PITCH_SPEED;
    lPitchMoverParams.mfDeadZoneHalfSize   = KF_DEAD_ZONE;  // :96

    CGS_ASSERT_STREAM_AT(rw::math::fpu::IsValid(lfMaxPitch), lfMaxPitch, CGS_ARTIST_FILE, 98);

    mStickVector = lStick;
    mbWasLookbackLastFrame = mbIsLookback;
    mbIsLookback = lbLookback;

    if (lbPaused)                                          // :106
    {
        // The stick drives the yaw velocity; the angle stays where it is left.
        const float lfYawControlLerpAmount = 0.1f;         // :110
        if (rw::math::vpu::Abs(lStick.X()) > KF_DEAD_ZONE)
        {
            mfYawVelocity = rw::math::fpu::Lerp(mfYawVelocity, lStick.X().GetFloat() * KF_YAW_SPEED, lfYawControlLerpAmount);
        }
        else
        {
            mfYawVelocity = rw::math::fpu::Lerp(mfYawVelocity, 0.0f, lfYawControlLerpAmount);
        }
        mfYawDegs += mfYawVelocity * lfTimestep;
        mfYawDegs = GetSmallestDifferenceBetweenDegsAngles(0.0f, mfYawDegs);

        lPitchMoverParams.mbUseCentering = false;
        mPitchMover.Update(lfTimestep, lStick.Y().GetFloat(), lPitchMoverParams);
        mfYawReturnRate = 0.0f;
    }
    else
    {
        // The yaw returns to the centre and the stick pushes it away, more weakly within ten degrees of its limits.
        f32 lfOldYawDegs = mfYawDegs;                      // :137
        static f32 lfReturnRateBlend = 0.05f;              // :138, 0x82CDAD50
        mfYawReturnRate = rw::math::fpu::Lerp(mfYawReturnRate, 0.075f, lfReturnRateBlend);
        mfYawDegs = rw::math::fpu::Lerp(mfYawDegs, 0.0f, mfYawReturnRate);
        if (rw::math::vpu::Abs(lStick.X()) > KF_DEAD_ZONE)
        {
            f32 lfAdjustedYawSpeed = 750.0f;        // :143
            if (mfYawDegs > 169.0f)
            {
                lfAdjustedYawSpeed = rw::math::fpu::Lerp(750.0f, 0.0f, 1.0f - rw::math::fpu::Abs(KF_YAW_MAX - mfYawDegs) * 0.1f);
            }
            else if (mfYawDegs < -169.0f)
            {
                lfAdjustedYawSpeed = rw::math::fpu::Lerp(750.0f, 0.0f, 1.0f - rw::math::fpu::Abs(KF_YAW_MIN - mfYawDegs) * 0.1f);
            }
            mfYawDegs += lStick.X() * lfAdjustedYawSpeed * lfTimestep;
            mfYawDegs = rw::math::fpu::Clamp(mfYawDegs, KF_YAW_MIN, KF_YAW_MAX);
        }
        mfYawVelocity = (mfYawDegs - lfOldYawDegs) / lfTimestep;

        lPitchMoverParams.mbUseCentering = true;
        mPitchMover.Update(lfTimestep, lStick.Y().GetFloat(), lPitchMoverParams);
    }

    if (!rw::math::fpu::IsZero(mfYawDegs))                 // :166
    {
        mfUnRotatedTime = 0.0f;
        mbIsRotated = true;
    }
    else
    {
        mbIsRotated = false;
        mfUnRotatedTime += lfTimestep;
    }
}

// ============================================================================
// CameraSphericalRotationController::Construct
//
// The console INLINES this into each owner, so there is no standalone body; the inlining is
// the body. Three owners emit the identical ten stores, which is three independent
// transcriptions of it. BehaviourRotateAboutVehicle::BecomeSimilarTo calls it on the LIVE
// car-select path to discard accumulated stick state.
//
// THE TEN STORES (identical in all three witnesses; displacements are controller-relative):
//   BehaviourRotateAboutVehicle::Construct   @0x8222BF68..0x8222BF90  (behaviour +0x20)
//   BehaviourRotateAboutVehicle::BecomeSimilarTo @0x8224A4D8..0x8224A508 (same member)
//   BehaviourGameplayExternal::Construct     @0x82224A18              (its own +0x20)
//     stvx128 0, +0x00                 -> mStickVector (all four lanes)
//     stfs    0, +0x10/+0x14/+0x18/+0x1C-> mfYawDegs / mfYawVelocity / mfYawReturnRate /
//                                          mfUnRotatedTime
//     stb     0, +0x20/+0x21/+0x22     -> mbIsLookback / mbWasLookbackLastFrame / mbIsRotated
//     stfs    0, +0x28/+0x2C           -> mPitchMover.mfCurrentSpeed / .mfCurrentValue
//
// ⚠️ mPitchMover.mfCenteringRate (+0x24) IS DELIBERATELY NOT WRITTEN -- it is the one
//   SmoothMover field absent from all three store sets, in the middle of a run that writes
//   its two neighbours, so its omission is a decision and not a transcription gap: a reset
//   keeps the centering rate the mover has eased to. Reproduced exactly.
// ============================================================================
void CameraSphericalRotationController::Construct()
{
    mStickVector.SetZero();
    mfYawDegs              = 0.0f;
    mbIsLookback           = false;
    mbWasLookbackLastFrame = false;
    mbIsRotated            = false;

    mfYawVelocity   = 0.0f;
    mfYawReturnRate = 0.0f;
    mfUnRotatedTime = 0.0f;

    mPitchMover.Construct(0.0f);
}
}
}
}
