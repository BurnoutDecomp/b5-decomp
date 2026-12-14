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

namespace
{
    // The authored height and start distances are in kilometres.
    const f32 KF_METRES_PER_KILOMETRE = 1000.0f;

    // The field of view the shot opens on.
    const f32 KF_START_FOV_DEGS = 50.0f;

    // The scale on the shake angle.
    // KF_SHAKE_SCALE: the literal at its uses: no DWARF name, ARTIST loads the value from the shared literal pool, and one name could not be defined in several unity members (0x82001C98)
}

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

    const VehicleInfo&    lrPlayer          = lrInfo.mPlayerInfo;
    const Matrix44Affine& lrPlayerTransform = lrPlayer.mRaceCarState.mTransform;
    const Vector3         lPlayerPosition   = lrPlayerTransform.wAxis;

    if (mbCalculatePosition)
    {
        const f32 lfDistanceX = mpParameters->mfInitialDistanceX * KF_METRES_PER_KILOMETRE;
        const f32 lfHeight    = mpParameters->mfHeight * KF_METRES_PER_KILOMETRE;
        const f32 lfDistanceZ = mpParameters->mfInitialDistanceZ * KF_METRES_PER_KILOMETRE;

        const rw::math::vpu::Vector3 lHeightOffset(0.0f, lfHeight, 0.0f);
        mPosition = ((lPlayerPosition + lHeightOffset) - lrPlayerTransform.xAxis * lfDistanceX)
                  - lrPlayerTransform.zAxis * lfDistanceZ;

        mVelocity   = lrPlayerTransform.xAxis + lrPlayerTransform.zAxis;
        mVelocity.SetY(0.0f);
        mTarget     = lPlayerPosition;
        mVelocity   = rw::math::vpu::Normalize(mVelocity) * mpParameters->mfVelocityMPS;

        lrCamera.SetFOV(KF_START_FOV_DEGS);
        mbCalculatePosition = false;
    }

    const f32 lfTimestep = lrInfo.GetTimestep(GetTimestepType());

    mPosition         = mVelocity * lrInfo.GetTimestep(GetTimestepType()) + mPosition;
    mTransform.wAxis  = mPosition;
    lrCamera.mTransform = mTransform;
    lrCamera.ValidateTransformWithDebugInfo();

    const AABBox lNoBounds = {};
    mLooker.Update(VecFloat(lfTimestep), mRandom, mpParameters->mLookerParams, lrCamera,
                   lrPlayerTransform, lrPlayer.mRaceCarState.mLinearVelocity, lNoBounds);
    mTransform = lrCamera.mTransform;

    Matrix44Affine lShakenTransform = mTransform;
    mCameraShake.Update(lShakenTransform, mpParameters->mShakeParams, mRandom, lfTimestep,
                        1.0f);
    lrCamera.mTransform = lShakenTransform;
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
