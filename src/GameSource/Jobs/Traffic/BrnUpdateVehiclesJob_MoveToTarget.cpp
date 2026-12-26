// GameSource/Jobs/Traffic/UpdateVehiclesJob.cpp:1341 -- BrnTraffic::UpdateVehiclesJob::
// MoveToTarget @0x8291BEE0. Kinematic mover: walk the front axle toward the target, shape the
// speed, filter steering / roll / pitch, spin the wheels, seat both axles, republish the matrix.
//
// TrafficEntityModule::UpdateVehicles_MoveToTarget's counterpart: no early exit (one epilogue, 0x8291CE34), a distance clamp
// in place of the small-error return, the pitch only clamped, PlaceVehicleOnRoad @0x82918A20 for the road collision and every
// KF_ constant a lane of the vectors Initialise @0x82919AD0 fills.

#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficRaceCarCache.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "GameSource/Jobs/Traffic/BrnUpdateVehiclesJob.h"
#include "SharedClasses/Traffic/BrnTrafficHull.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"

// The job-side assertion of this unit, as ARTIST expands it (GetHull 0x829177CC..0x82917820): PrintStringed(file, 0, line,
// message) and the MSR[SE] break of CgsJobAssertBuffer.h, twice, then on with the function.
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#define UPDATEVEHICLESJOB_CPP "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\Traffic\\UpdateVehiclesJob.cpp"
#define UPDATEVEHICLESJOB_ASSERT(expression, line, message)                 \
    {                                                                      \
        if (!(expression))                                                 \
        {                                                                  \
            CGS_JOB_ASSERT_LOG(UPDATEVEHICLESJOB_CPP, line, message);      \
            CGS_JOB_ASSERT_BREAK();                                        \
            CGS_JOB_ASSERT_LOG(UPDATEVEHICLESJOB_CPP, line, message);      \
            CGS_JOB_ASSERT_BREAK();                                        \
        }                                                                  \
    }

namespace BrnTraffic
{
// @0x8291BEE0 (:1341). lTargetPos arrives in v1, lbPartialUpdate in r4.
void UpdateVehiclesJob::MoveToTarget(Vector3 lTargetPos, bool lbPartialUpdate)
{
    Vehicle* lpVehicle = GetCurrentVehicle();
    VehicleAxles* lpVehicleAxles = GetCurrentVehicleAxles();
    Matrix44Affine lVehicleTransform = GetCurrentVehicleTransform();
    UPDATEVEHICLESJOB_ASSERT(lpVehicle->IsAlive(), 1341, "lpVehicle->IsAlive()");
    UPDATEVEHICLESJOB_ASSERT(lpVehicleAxles, 1342, "lpVehicleAxles");
    const Vector3 lOldUp = lVehicleTransform.Up();
    const Vector3 lOldAt = lVehicleTransform.At();
    const Vector3 lOldPos = lVehicleTransform.Pos();
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lVehicleTransform), 1343, "RwMath::IsValid( lVehicleTransform )");

    const VehicleTypeRuntime* lpVehicleTypeRuntime = GetCurrentVehicleTypeRuntime();
    UPDATEVEHICLESJOB_ASSERT(lpVehicleTypeRuntime, 1346, "lpVehicleTypeRuntime");

    const VecFloat lfBackAxleOffset = lpVehicleTypeRuntime->GetBackAxleOffset();
    const Vector3 lOldFrontAxlePos = lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetVector3();
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lOldFrontAxlePos), 1350, "RwMath::IsValid( lOldFrontAxlePos )");

    const Vector3 lMoveVector = lTargetPos - lOldFrontAxlePos;
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lMoveVector), 1353, "RwMath::IsValid( lMoveVector )");
    const VecFloat lfMaxDistanceToMove = rw::math::vpu::Magnitude(lMoveVector);

    Vector4 lPitch_Roll_Steering_WheelRot = lpVehicle->GetPitch_Roll_Steering_WheelRot();
    const Param* lpParam = GetCurrentParam();
    const ParamTransform* lpParamTransform = GetCurrentParamTransform();
    const Vector3 lParamDir = lpParamTransform->GetDirection();

    // 0x8291C48C: the pitch limit is 0.1 over the param's front distance.
    const VecFloat lfMaxPitch = 0.1f / lpParam->mfFrontDist;

    // 0x8291C464..0x8291C524: the distance error drives the speed through x + x^3.
    const VecFloat lfSpeedModifier = rw::math::vpu::Dot(lMoveVector, lOldAt) - VecFloat(mTuneSwerve[2]);
    const VecFloat lfSpeedBalance = VecFloat(mTuneSwerve[3]);
    VecFloat lfNewSpeed = lpVehicle->GetSpeed();
    lfNewSpeed += (lfSpeedModifier + lfSpeedModifier * lfSpeedModifier * lfSpeedModifier) * lfSpeedBalance * VecFloat(mTuneTime[2]);

    // 0x8291C528..0x8291C5A8: a vehicle and a param both below 0.15 m/s hold the vehicle still.
    const rw::math::vpu::MaskScalar lbVehicleStopped = rw::math::vpu::CompLessThan(lfNewSpeed, VecFloat(mTuneMove[0]));
    const rw::math::vpu::MaskScalar lbStopped =
        rw::math::vpu::And(lbVehicleStopped, rw::math::vpu::CompLessThan(lpParamTransform->GetSpeed(), VecFloat(mTuneMove[0])));
    VecFloat lfDistanceToMove = rw::math::vpu::Clamp(lfNewSpeed * VecFloat(mTuneTime[2]),
                                                     rw::math::vpu::GetVecFloat_Zero(),
                                                     rw::math::vpu::Select(lbStopped, rw::math::vpu::GetVecFloat_Zero(), lfMaxDistanceToMove));
    if (mpParams->mbDEBUGStopTrafficMoving)
    {
        lfDistanceToMove = rw::math::vpu::GetVecFloat_Zero();
    }

    Vector3 lAt = lOldAt;
    const Vector3 lAmortizedParamDir = lParamDir * (lfDistanceToMove * lfNewSpeed * VecFloat(mTuneLane[0])
                                                    * rw::math::vpu::Abs(rw::math::vpu::Dot(lParamDir, lOldAt)));
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lMoveVector), 1402, "RwMath::IsValid( lMoveVector )");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lAmortizedParamDir), 1403, "RwMath::IsValid( lAmortizedParamDir )");

    const Vector3 lNewVelocity = lMoveVector + lAmortizedParamDir;
    Vector3 lNewDirection = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lNewVelocity), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lNewVelocity), lParamDir);

    // 0x8291C7E4..0x8291C920: the sine of the angle to the new direction, its change limited to mTuneAngles.w a step and
    // itself to a limit that grows with the vehicle's half length.
    const Vector3 lCross = rw::math::vpu::Cross(lNewDirection, lAt);
    VecFloat lfSinTheta = rw::math::vpu::Magnitude(lCross) * rw::math::vpu::Sgn(lCross.GetY());
    const VecFloat lfOldSteering = lPitch_Roll_Steering_WheelRot.GetZ();
    const VecFloat lfSteeringDelta = rw::math::vpu::Clamp(lfSinTheta - lfOldSteering, -VecFloat(mTuneAngles[3]), VecFloat(mTuneAngles[3]));
    const VecFloat lfLength = GetCurrentVehicleTypeRuntime()->GetBBoxHalfSize().GetZ() * VecFloat(mTuneAngles[2]);
    const VecFloat lfMaxSinTheta = rw::math::vpu::Lerp(VecFloat(mTuneAngles[0]), VecFloat(mTuneAngles[1]), lfLength);
    lfSinTheta = rw::math::vpu::Clamp(lfOldSteering + lfSteeringDelta, -lfMaxSinTheta, lfMaxSinTheta);
    lPitch_Roll_Steering_WheelRot.SetZ(lfSinTheta);

    // 0x8291C930..0x8291C9CC: the heading turned by that angle in the XZ plane.
    const VecFloat lfCosTheta = rw::math::vpu::SqrtFast(rw::math::vpu::GetVecFloat_One() - lfSinTheta * lfSinTheta);
    lNewDirection.SetX(lAt.GetX() * lfCosTheta - lAt.GetZ() * lfSinTheta);
    lNewDirection.SetZ(lAt.GetX() * lfSinTheta + lAt.GetZ() * lfCosTheta);

    // 0x8291C988..0x8291C9F0: the roll follows the steering and the speed, filtered over the step.
    const VecFloat lfOldRoll = lPitch_Roll_Steering_WheelRot.GetY();
    VecFloat lfDesiredRoll = rw::math::vpu::Clamp(lfSinTheta * rw::math::vpu::GetVecFloat_Two(),
                                                  rw::math::vpu::GetVecFloat_NegativeOne(), rw::math::vpu::GetVecFloat_One());
    lfDesiredRoll = rw::math::vpu::Clamp(lfDesiredRoll * (lfNewSpeed * VecFloat(mTuneFilters[0])),
                                         rw::math::vpu::GetVecFloat_NegativeOne(), rw::math::vpu::GetVecFloat_One());
    lfDesiredRoll = lfDesiredRoll * VecFloat(mTuneFilters[1]);
    lPitch_Roll_Steering_WheelRot.SetY(lfOldRoll + (lfDesiredRoll - lfOldRoll) * VecFloat(mTuneFilters[2]));

    lPitch_Roll_Steering_WheelRot.SetX(rw::math::vpu::Clamp(VecFloat(lPitch_Roll_Steering_WheelRot.GetX()), -lfMaxPitch, lfMaxPitch));

    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lNewDirection), 1452, "RwMath::IsValid( lNewDirection )");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lfDistanceToMove), 1453, "RwMath::IsValid( lfDistanceToMove )");

    // 0x8291CB50..0x8291CBB0: a stopped vehicle keeps both axles.
    const Vector3 lBackAxlePos = rw::math::vpu::Select(lbStopped, lpVehicleAxles->mBackAxle.mPosAndWheelRadius.GetVector3(),
                                                       lOldPos + lOldAt * lfBackAxleOffset);
    const Vector3 lFrontAxlePos = rw::math::vpu::Select(lbStopped, lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetVector3(),
                                                        lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetVector3() + lNewDirection * lfDistanceToMove);
    lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.SetVector3(lFrontAxlePos);
    lpVehicleAxles->mBackAxle.mPosAndWheelRadius.SetVector3(lBackAxlePos);
    lpVehicleAxles->mFrontAxle.mUpAndDebug.SetPlus(rw::math::vpu::GetVecFloat_Zero());
    lpVehicleAxles->mBackAxle.mUpAndDebug.SetPlus(rw::math::vpu::GetVecFloat_Zero());

    if (!lbPartialUpdate)
    {
        PlaceVehicleOnRoad();
    }

    CGS_ASSERT_STREAM_AT(lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus() > 0.1f,
                         "Stupidly small wheels on traffic vehicle: " << lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus().GetFloat(),
                         UPDATEVEHICLESJOB_CPP, 1483);
    CGS_ASSERT_STREAM_AT(lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus() < 2.0f,
                         "Stupidly large wheels on traffic vehicle: " << lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus().GetFloat(),
                         UPDATEVEHICLESJOB_CPP, 1484);

    // 0x8291CDF8..0x8291CE0C: the wheels turn by distance over radius, wrapped once at TWO_PI.
    VecFloat lfWheelRot = lPitch_Roll_Steering_WheelRot.GetW()
                          + lfDistanceToMove * rw::math::vpu::ReciprocalFast(lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus());
    lfWheelRot = rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(lfWheelRot, VecFloat(mTuneLimits[1])),
                                       lfWheelRot - VecFloat(mTuneLimits[1]), lfWheelRot);
    lPitch_Roll_Steering_WheelRot.SetW(lfWheelRot);

    lpVehicle->UpdateMatrix(lpVehicleAxles, lVehicleTransform, lpVehicleTypeRuntime, lOldUp);
    SetCurrentVehicleTransform(lVehicleTransform);
    lpVehicle->SetPitch_Roll_Steering_WheelRot(lPitch_Roll_Steering_WheelRot);
}

} // namespace BrnTraffic
