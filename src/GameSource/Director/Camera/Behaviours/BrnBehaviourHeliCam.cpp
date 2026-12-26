// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourHeliCam.cpp
//
// BrnDirector::Camera::BehaviourHeliCam -- the helicopter camera's Behaviour overrides.
// ============================================================================

#include "GameSource/Director/Camera/Behaviours/BrnBehaviourHeliCam.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Camera/Camera.h"                        // Camera::SetFOV / ValidateTransformWithDebugInfo
#include "GameSource/Director/Camera/BrnCameraState.h"                // CameraState::E_FLAG_VALID
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"        // VehicleInfo (the player car)
#include "GameSource/Director/Camera/Utils/BrnCameraTweaker.h"        // Utils::Tweaker::Construct
#include "rw/math/vpu/vector3_operation.h"                            // Normalize / the Vector3 operators

namespace BrnDirector
{
namespace Camera
{

void BehaviourHeliCam::Construct()
{
    Behaviour::Construct();
    mCameraShake.Construct();
    mLooker.Construct();
    mRandom.Construct();
}

bool BehaviourHeliCam::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    mTransform.SetIdentity();
    mbCalculatePosition = true;
    SetPrepared();
    return true;
}

// ----------------------------------------------------------------------------
// Update. On the first frame after Prepare the camera is placed above and behind-left of the
// player car (the authored height and the two start distances along the car's right and forward
// axes), aimed to fly level along the car's right+forward diagonal at the authored speed, and the
// FOV is opened. Every frame the position advances along the velocity, the looker turns the rig
// onto the car, and the shake is applied to the produced camera only (the rig keeps the
// unshaken look).
// ----------------------------------------------------------------------------
bool BehaviourHeliCam::Update(Camera& lrCamera, const BehaviourSharedInfo& lrInfo)
{
    CGS_ASSERT_AT(mpParameters, "mpParameters", "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BehaviourHeliCam.cpp", 105);

    lrCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);

    Matrix44Affine lTransform;
    Vector3        lTargetPos = lrInfo.mPlayerInfo.mRaceCarState.mTransform.Pos();

    if (mbCalculatePosition)
    {
        // The authored height and distances are in kilometres (1000.0f, 0x82009E10).
        mPosition = lTargetPos + Vector3(0.0f, mpParameters->mfHeight * 1000.0f, 0.0f)
                  - lrInfo.mPlayerInfo.mRaceCarState.mTransform.xAxis * (mpParameters->mfInitialDistanceX * 1000.0f)
                  - lrInfo.mPlayerInfo.mRaceCarState.mTransform.zAxis * (mpParameters->mfInitialDistanceZ * 1000.0f);

        mVelocity     = lrInfo.mPlayerInfo.mRaceCarState.mTransform.xAxis + lrInfo.mPlayerInfo.mRaceCarState.mTransform.zAxis;
        mVelocity.Y() = 0.0f;
        mVelocity     = rw::math::vpu::Normalize(mVelocity) * mpParameters->mfVelocityMPS;
        mTarget       = lTargetPos;

        lrCamera.SetFOV(50.0f);   // 0x82001B04
        mbCalculatePosition = false;
    }

    f32 lfTimestep = lrInfo.mTimestep.Get(GetTimestepType());

    mPosition       += mVelocity * lrInfo.mTimestep.Get(GetTimestepType());
    mTransform.Pos() = mPosition;
    lrCamera.SetTransform(mTransform);
    lrCamera.ValidateTransformWithDebugInfo();

    mLooker.Update(lfTimestep, mRandom, mpParameters->mLookerParams, lrCamera,
                   lrInfo.mPlayerInfo.mRaceCarState.mTransform, lrInfo.mPlayerInfo.mRaceCarState.mLinearVelocity, AABBox(rw::math::vpu::GetVector3_Zero(), rw::math::vpu::GetVector3_Zero()));
    mTransform = lrCamera.mTransform;

    // The shake moves the produced camera only; the rig keeps the unshaken look.
    lTransform = mTransform;
    mCameraShake.Update(lTransform, mpParameters->mShakeParams, mRandom, lfTimestep, 1.0f);
    lrCamera.SetTransform(lTransform);
    lrCamera.ValidateTransformWithDebugInfo();

    return true;
}

void BehaviourHeliCam::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    lrTweaker.Construct();
}

const char* BehaviourHeliCam::GetName() const
{
    return "BehaviourHeliCam";
}

} // namespace Camera
} // namespace BrnDirector

// FOLDED FROM BrnBehaviourHeliCam_wS34_05.cpp
// BrnDirector::Camera::BehaviourHeliCam::Parameters::Construct -- the heli-cam parameter block's
// seed, which the camera parameter bank runs over its "HeliCam Default" block.

#include "GameSource/Director/Camera/Behaviours/BrnBehaviourHeliCam.h"

namespace BrnDirector
{
namespace Camera
{

void BehaviourHeliCam::Parameters::Construct()
{
    Behaviour::Parameters::Construct();
    mType = eBehaviourHeliCam;

    mShakeParams.Construct();
    mShakeParams.mfZShakeMagnitudeDegs   = 0.0f;
    mfInitialDistanceX                   = 0.0f;
    mShakeParams.mfXYShakeMagnitudeDegs  = 0.006f;
    mShakeParams.mfXYWobbleMagnitudeDegs = 0.15f;
    mShakeParams.mfWobbleCenteringFactor = 0.01f;
    mfHeight                             = 0.25f;
    mfInitialDistanceZ                   = 0.25f;
    mfVelocityMPS                        = 40.0f;
    mFOV.mfFOV                           = 15.0f;

    mLookerParams.Construct();
    mLookerParams.mfDesiredPerceivedDistance       = 40.0f;
    mLookerParams.mfMinFOV                         = 5.0f;
    mLookerParams.mfToleranceForDistanceFromIdeal  = 0.5f;
    mLookerParams.mfToleranceForDistanceFromTarget = 0.1f;
}

} // namespace Camera
} // namespace BrnDirector
