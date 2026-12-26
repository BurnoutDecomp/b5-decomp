// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourGyroCam.cpp
//
// Compilation home for the BrnDirector::Camera::BehaviourGyroCam slices this TU owns:
//   Construct / Prepare / GetCollisionPolicy / GetName  (the declared vtable slots)
//   SetParameters / AttachToRaceCar / SetWorldSpaceNormalizedVectorFromCar
// Every one of them is header-inline (this class is re-based onto Camera::Behaviour and this
// .cpp is not on the build list, so an out-of-line body here would be a vtable slot no link
// could resolve). This .cpp is the translation-unit anchor that pulls the header into the
// compile gate and forces an emission of each. The rig's Update and SetupTweaker slots land
// with the gyro-cam rig TU.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourGyroCam.cpp"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourGyroCam.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#include "GameSource/Director/Camera/BrnCameraEffects.h"                  // KF_SLO_MO_FACTOR / KF_SUPER_SLO_MO_FACTOR (DWARF BrnCameraEffects.h:36 / :37)
#include "rw/math/vpu/matrix44affine_operation.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

namespace BrnDirector
{
namespace Camera
{
// DWARF BrnBehaviourGyroCam.h:54. No copy of its own in ARTIST: the stores at 0x821FA094 and 0x821FA0A0 are its body.
void AttachmentTruck::Parameters::Construct()
{
    mfInitialOffsetDistance = 4.0f;
    mfConvergenceTimeSecs = 0.5f;
}

// DWARF defines BehaviourGyroCam::Parameters::Construct in the .cpp (not the header) and ARTIST keeps a standalone copy.
void BehaviourGyroCam::Parameters::Construct()
{
    Behaviour::Parameters::Construct();
    mType = eBehaviourGyroCam;
    mLookerParams.Construct();
    mShakeParams.Construct();
    mLagParams.Construct();
    mAttachmentTruckParams.Construct();
    mfSlowDistance = 3.0f; mfSlowHeight = 0.2f; mfSlowPitch = 0.0f;
    mfFastDistance = 9.0f; mfFastHeight = 1.0f; mfFastPitch = 0.0f;
    mfFOV = 60.0f;
    mfBlendFactorBlendFactor = 0.01f;
    mfMinimumBlendFactor = 0.001f;
    mfMaximumBlendFactor = 0.01f;
    mfHeightDistanceBlendFactor = 0.1f;
    mfHeightDistanceVelocityRange = 40.0f;
    mbUseTruck = false;
    mbUseSideVector = false;
    mbInvertVector = false;
    mbStickToGround = true;
}


// ARTIST 821F9F10 / 8220EE08. The truck carries a fixed heading, a smoothed
// speed and a desired fraction of the subject's velocity along that heading.
void AttachmentTruck::Set(const VecFloat lSpeedRatio, const rw::math::vpu::Vector3 lVelocity, const rw::math::vpu::Vector3 lPosition)
{
    if (!rw::math::vpu::IsZero(lVelocity))
    {
        mSpeed             = rw::math::vpu::NormalizeReturnMagnitude(lVelocity, mDirection);
        mPosition          = lPosition;
        mDesiredSpeedRatio = lSpeedRatio;
        mbFirstFrame       = false;
    }
    else
    {
        mDirection.SetZero();
        mDesiredSpeedRatio = 0.0f;
        mPosition          = lPosition;
        mSpeed             = rw::math::vpu::GetVecFloat_Zero();
        mbFirstFrame       = false;
    }
}

rw::math::vpu::Vector3 AttachmentTruck::GetVelocity() const
{
    return mDirection * mSpeed;
}

void AttachmentTruck::Update(const rw::math::vpu::Vector3 lPosition, const rw::math::vpu::Vector3 lLinearVelocity,
                             const VecFloat lWorldTimestep, const Parameters& lParams)
{
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lParams.mfConvergenceTimeSecs),
               "!rw::math::fpu::IsZero(lParams.mfConvergenceTimeSecs)", CGS_ARTIST_FILE, 76);

    if (mbFirstFrame)
    {
        if (!rw::math::vpu::IsZero(lLinearVelocity))
        {
            // DWARF :82 / :83 / :95.
            VecFloat lSpeed         = rw::math::vpu::NormalizeReturnMagnitude(lLinearVelocity, mDirection);
            VecFloat lOriginalSpeed = lSpeed - VecFloat(lParams.mfInitialOffsetDistance / lParams.mfConvergenceTimeSecs);

            mSpeed = lOriginalSpeed;
            if (!rw::math::vpu::IsZero(lSpeed))
            {
                mDesiredSpeedRatio = lOriginalSpeed / lSpeed;
            }
            else
            {
                mDesiredSpeedRatio = 0.0f;
            }

            // The truck may settle at up to 1.25x the car's speed (a negative initial offset).
            const VecFloat kMaxRatio = rw::math::vpu::GetVecFloat_One()
                                     + rw::math::vpu::GetVecFloat_Half() * rw::math::vpu::GetVecFloat_Half();
            mDesiredSpeedRatio = rw::math::vpu::Clamp(mDesiredSpeedRatio, rw::math::vpu::GetVecFloat_Zero(), kMaxRatio);

            mPosition = lPosition + mDirection * lParams.mfInitialOffsetDistance;
        }
        else
        {
            mDirection.SetZero();
            mDesiredSpeedRatio = 0.0f;
            mPosition          = lPosition;
            mSpeed             = rw::math::vpu::GetVecFloat_Zero();
        }
        mbFirstFrame = false;
    }

    VecFloat lSpeed      = rw::math::vpu::Dot(lLinearVelocity, mDirection);
    VecFloat lIdealSpeed = lSpeed * mDesiredSpeedRatio;

    mSpeed        = rw::math::vpu::Lerp(mSpeed, lIdealSpeed, 0.1f);
    mPosition     = mPosition + mDirection * mSpeed * lWorldTimestep;
    mPosition.Y() = lPosition.Y();
}

// ARTIST 0x82244B20.
void BehaviourGyroCam::Construct()
{
    Behaviour::Construct();
    mpParameters = 0;
    mVisibilityCollisionPolicy.Construct();
    mVehicleAttachmentCollisionPolicy.Construct(false);
    mVehicleAttachmentCollisionPolicy.SetTestAgainstWorldOnly(true);
    mPositionLag.Construct();
    mRandom.Construct();
    mLooker.Construct();
    mShake.Construct();

    mAttachedTo.SetToPlayer();
    mAttachmentTruck.Construct();

    mbIsWorldSpaceVectorSet         = false;
    mbIsPlanted                     = false;
    mbIsFirstFrameOfPlanted         = false;
    mbUseVehicleAttachmentCollision = false;
}

// ARTIST 82244E40. Camera output is produced on every valid frame, even while
// the arbitrator is blending to this rig or deciding whether it can cut to it.
bool BehaviourGyroCam::Update(Camera& lrCamera, const BehaviourSharedInfo& lrInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 226);

    if (!mAttachedTo.IsValid(*lrInfo.mpAllVehicleData))
    {
        Fail(lrCamera, ValidityAccount::E_FAILED_INVALID_VEHICLE_REF);
        return true;
    }

    if (!HasFailed())
    {
        lrCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);
    }

    // DWARF .cpp:239..:242.
    Matrix44Affine lAttachedToTransform = mAttachedTo.GetTransform(lrInfo);
    Vector3        lNormalisedAttachedToVel;
    Vector3        lAttachedToVel;
    f32            lfAttachedToSpeed;

    if (mbIsPlanted && mbIsFirstFrameOfPlanted)
    {
        mAttachmentTruck.Construct();
        mAttachmentTruck.Set(rw::math::vpu::GetVecFloat_Half(), mAttachedTo.GetVehicle(lrInfo).mRaceCarState.mLinearVelocity,
                             lAttachedToTransform.Pos());
        mbIsFirstFrameOfPlanted = false;
    }

    if (mAttachedTo.GetType() == VehicleRef::E_PLAYER_CAR)
    {
        lAttachedToVel = lrInfo.mpPlayerTracker->GetImplicitVelocity();
    }
    else
    {
        lAttachedToVel = mAttachedTo.GetVehicle(lrInfo).mRaceCarState.mLinearVelocity;
    }
    lfAttachedToSpeed = rw::math::vpu::NormalizeReturnMagnitude(lAttachedToVel, lNormalisedAttachedToVel);

    // Trucking shares the subject's slow-motion world clock (0x82245084 reads timestep +0x580, E_WORLD).
    if (mpParameters->mbUseTruck || mbIsPlanted)
    {
        mAttachmentTruck.Update(lAttachedToTransform.Pos(), lAttachedToVel, lrInfo.mTimestep.Get(Timestep::E_WORLD),
                                mpParameters->mAttachmentTruckParams);
        lAttachedToTransform.Pos() = mAttachmentTruck.GetPosition();
    }

    f32 lfTimestep = lrInfo.mTimestep.Get(GetTimestepType());
    mPositionLag.Update(mpParameters->mLagParams, lfTimestep, lAttachedToTransform);

    mVisibilityCollisionPolicy.SetTarget(mAttachedTo.GetTransform(lrInfo), mAttachedTo.GetVehicle(lrInfo).mAABB,
                                         mAttachedTo.GetVehicle(lrInfo).mRaceCarState.mEntityId);
    mVehicleAttachmentCollisionPolicy.SetVehicleRef(mAttachedTo);

    CGS_ASSERT_AT(!rw::math::fpu::IsZero(mpParameters->mfHeightDistanceVelocityRange),
               "!rw::math::fpu::IsZero(mpParameters->mfHeightDistanceVelocityRange)", CGS_ARTIST_FILE, 289);
    f32 lfLerpParameter = lfAttachedToSpeed / mpParameters->mfHeightDistanceVelocityRange;
    if (lfLerpParameter > 1.0f)
    {
        lfLerpParameter = 1.0f;
    }

    if (!mbIsWorldSpaceVectorSet)
    {
        Vector3 l2dVelocity = lAttachedToVel;
        l2dVelocity.Y() = 0.0f;
        if (!rw::math::vpu::IsZero(l2dVelocity))
        {
            mDesiredWorldSpaceNormalizedVectorFromCar = rw::math::vpu::Normalize(l2dVelocity);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(mDesiredWorldSpaceNormalizedVectorFromCar),
                       "IsValid(mDesiredWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 305);
        }
        else
        {
            mDesiredWorldSpaceNormalizedVectorFromCar = lAttachedToTransform.zAxis;
        }

        if (mpParameters->mbUseSideVector)
        {
            mDesiredWorldSpaceNormalizedVectorFromCar = rw::math::vpu::Cross(rw::math::vpu::GetVector3_YAxis(), mDesiredWorldSpaceNormalizedVectorFromCar);
            mDesiredWorldSpaceNormalizedVectorFromCar = rw::math::vpu::Normalize(mDesiredWorldSpaceNormalizedVectorFromCar);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(mDesiredWorldSpaceNormalizedVectorFromCar),
                       "IsValid(mDesiredWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 317);
        }

        if (mpParameters->mbInvertVector)
        {
            mDesiredWorldSpaceNormalizedVectorFromCar = -mDesiredWorldSpaceNormalizedVectorFromCar;
        }
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mDesiredWorldSpaceNormalizedVectorFromCar),
                   "IsValid(mDesiredWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 325);

        mWorldSpaceNormalizedVectorFromCar = mDesiredWorldSpaceNormalizedVectorFromCar;
        mbIsWorldSpaceVectorSet            = true;
    }

    if (!IsPrepared())
    {
        mOriginalPoint    = lAttachedToTransform.Pos() + Vector3(0.0f, -1.0f, 0.0f);
        mCurrentTargetPos = mOriginalPoint;

        mfPitch    = mpParameters->mfSlowPitch + (mpParameters->mfFastPitch - mpParameters->mfSlowPitch) * lfLerpParameter;
        mfHeight   = mpParameters->mfSlowHeight + (mpParameters->mfFastHeight - mpParameters->mfSlowHeight) * lfLerpParameter;
        mfDistance = mpParameters->mfSlowDistance + (mpParameters->mfFastDistance - mpParameters->mfSlowDistance) * lfLerpParameter;
    }

    Vector3 lDesiredVector = mDesiredWorldSpaceNormalizedVectorFromCar;
    if (lfAttachedToSpeed > 1.0f)
    {
        mDesiredWorldSpaceNormalizedVectorFromCar = rw::math::vpu::Normalize(lDesiredVector);
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(mDesiredWorldSpaceNormalizedVectorFromCar),
                   "!IsZero(mDesiredWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 347);
    }

    mfPitch    += (mpParameters->mfSlowPitch + (mpParameters->mfFastPitch - mpParameters->mfSlowPitch) * lfLerpParameter - mfPitch)
                * mpParameters->mfHeightDistanceBlendFactor;
    mfHeight   += (mpParameters->mfSlowHeight + (mpParameters->mfFastHeight - mpParameters->mfSlowHeight) * lfLerpParameter - mfHeight)
                * mpParameters->mfHeightDistanceBlendFactor;
    mfDistance += (mpParameters->mfSlowDistance + (mpParameters->mfFastDistance - mpParameters->mfSlowDistance) * lfLerpParameter - mfDistance)
                * mpParameters->mfHeightDistanceBlendFactor;

    if (mpParameters->mbStickToGround)
    {
        mVisibilityCollisionPolicy.SetDesiredHeight(mfHeight);
        mVehicleAttachmentCollisionPolicy.SetDesiredHeight(mfHeight);
    }

    f32 lfDesiredVectorLength = rw::math::vpu::Magnitude(lDesiredVector);
    if (!rw::math::vpu::IsSimilar(mWorldSpaceNormalizedVectorFromCar, mDesiredWorldSpaceNormalizedVectorFromCar, rw::math::fpu::SMALL_FLOAT))
    {
        if (lfDesiredVectorLength < 5.0f)
        {
            mfBlendFactor += (mpParameters->mfMinimumBlendFactor - mfBlendFactor) * mpParameters->mfBlendFactorBlendFactor;
        }
        else
        {
            mfBlendFactor += (mpParameters->mfMaximumBlendFactor - mfBlendFactor) * mpParameters->mfBlendFactorBlendFactor;
        }

        mWorldSpaceNormalizedVectorFromCar = Utils::SafeSLerp(mWorldSpaceNormalizedVectorFromCar, mDesiredWorldSpaceNormalizedVectorFromCar, mfBlendFactor);
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(mWorldSpaceNormalizedVectorFromCar), "!IsZero(mWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 393);
        mWorldSpaceNormalizedVectorFromCar = rw::math::vpu::Normalize(mWorldSpaceNormalizedVectorFromCar);
    }

    CGS_ASSERT_AT(!rw::math::vpu::IsZero(mWorldSpaceNormalizedVectorFromCar), "!IsZero(mWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 399);
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(mfDistance), "!rw::math::fpu::IsZero(mfDistance)", CGS_ARTIST_FILE, 400);
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(mWorldSpaceNormalizedVectorFromCar * mfDistance), "!IsZero(mWorldSpaceNormalizedVectorFromCar * mfDistance)", CGS_ARTIST_FILE, 401);

    if (IsPrepared())
    {
        mTransform.Pos() = lAttachedToTransform.Pos() + mWorldSpaceNormalizedVectorFromCar * mfDistance;
    }
    else
    {
        mTransform = Utils::CreateLookAt(lAttachedToTransform.Pos() + mWorldSpaceNormalizedVectorFromCar * mfDistance, lAttachedToTransform.Pos());
        lrCamera.mTransform = mTransform;
    }

    if (mpParameters->mbStickToGround)
    {
        mTransform.Pos().Y() = lrCamera.mTransform.Pos().Y();
    }
    else
    {
        mTransform.Pos().Y() += mfHeight;
    }

    lrCamera.mTransform = mTransform;
    mLooker.Update(lfTimestep, mRandom, mpParameters->mLookerParams, lrCamera, lAttachedToTransform, lAttachedToVel, AABBox(rw::math::vpu::GetVector3_Zero(), rw::math::vpu::GetVector3_Zero()));
    mTransform = lrCamera.mTransform;

    mShake.Update(lrCamera.mTransform, mpParameters->mShakeParams, mRandom, lfTimestep, 1.0f);
    lrCamera.SetFOV(mpParameters->mfFOV);
    lrCamera.mTransform = rw::math::vpu::Matrix44AffineFromXRotationAngle(mfPitch * rw::math::fpu::DEGREES_TO_RADIANS) * lrCamera.mTransform;

    if (mpParameters->mbUseTruck)
    {
        mVisibilityCollisionPolicy.SetVelocity(mAttachmentTruck.GetVelocity());
    }
    else
    {
        mVisibilityCollisionPolicy.SetVelocity(lAttachedToVel);
    }

    if (mbIsPlanted)
    {
        lrCamera.SetRequestedTimeDilation(KF_SLO_MO_FACTOR);   // CameraEffects' header constant, 0x3E924925
        if (!HasFailed())
        {
            SetCantSwitchFromMeNow(lrCamera, ValidityAccount::E_NOCUTFROM_MONEY_SHOT);
        }
    }

    if (!HasFailed() && !mbUseVehicleAttachmentCollision)
    {
        if (mVisibilityCollisionPolicy.WillCollideWithGeometry() && mVisibilityCollisionPolicy.TimeUntilCollisionWithGeometry() < 1.0f)
        {
            SetCantSwitchToMeNow(lrCamera, ValidityAccount::E_NOCUTTO_ABOUT_TO_HIT_GEOMETRY);
        }
        if (mVisibilityCollisionPolicy.WillCollideWithVehicle() && mVisibilityCollisionPolicy.TimeUntilCollisionWithVehicle() < 1.0f)
        {
            SetCantSwitchToMeNow(lrCamera, ValidityAccount::E_NOCUTTO_ABOUT_TO_HIT_VEHICLE);
        }
        if (mpParameters->mbUseTruck)
        {
            f32  lfTimeBeforeLeavingFrustrum;
            bool lbPointWillLeaveFrustrum = Utils::PointWillLeaveFrustrum(mAttachedTo.GetTransform(lrInfo).Pos(),
                mAttachedTo.GetVehicle(lrInfo).mRaceCarState.mLinearVelocity - mAttachmentTruck.GetVelocity(),
                lrCamera.GetTransform(), lrCamera.GetFOV(), lrCamera.GetFOV(), &lfTimeBeforeLeavingFrustrum);
            if (lbPointWillLeaveFrustrum && lfTimeBeforeLeavingFrustrum < 1.0f)
            {
                SetCantSwitchToMeNow(lrCamera, ValidityAccount::E_NOCUTTO_SUBJECT_ABOUT_TO_LEAVE_FRAME);
            }
        }
        if (mVisibilityCollisionPolicy.IsVisibilityInterrupted())
        {
            SetCantSwitchToMeNow(lrCamera, ValidityAccount::E_NOCUTTO_SUBJECT_LEFT_FRAME);
        }
    }

    SetPrepared();
    return true;
}

// Out-of-line anchors: force the slice functions to be emitted in this TU. The moment/arbitrator
// code adopts a gyro-cam parameter block, attaches the rig to a race car, reads the active
// collision policy, and seeds the world-space from-car vector through these.
void BehaviourGyroCam_SetParametersAnchor(
    BehaviourGyroCam& lrBehaviour,
    const BehaviourGyroCam::Parameters* lpParameters)
{
    lrBehaviour.SetParameters(lpParameters);
}

CollisionPolicy* BehaviourGyroCam_GetCollisionPolicyAnchor(
    BehaviourGyroCam& lrBehaviour)
{
    return lrBehaviour.GetCollisionPolicy();
}

void BehaviourGyroCam_SetWorldSpaceNormalizedVectorFromCarAnchor(
    BehaviourGyroCam& lrBehaviour,
    rw::math::vpu::Vector3 lVectorFromCar)
{
    lrBehaviour.SetWorldSpaceNormalizedVectorFromCar(lVectorFromCar);
}

void BehaviourGyroCam_SetUseVehicleAttachmentCollisionAnchor(
    BehaviourGyroCam& lrBehaviour,
    bool lbUseVehicleAttachmentCollision)
{
    lrBehaviour.SetUseVehicleAttachmentCollision(lbUseVehicleAttachmentCollision);
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
