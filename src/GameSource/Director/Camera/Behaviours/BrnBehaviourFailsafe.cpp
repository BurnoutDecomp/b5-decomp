// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourFailsafe.cpp
//
// BrnDirector::Camera::BehaviourFailsafe -- all six of the failsafe camera's Behaviour overrides
// (Construct, Prepare, Update, GetCollisionPolicy, SetupTweaker, GetName).
//
// What the camera does: it plays the first take of the director resource manager's "Failsafe"
// ICE shot group around the player's car, then re-anchors that take to an upright, orientation-
// lagged copy of the car's frame and spins it slowly about the car's vertical axis (10 degrees a
// second), keeping the take's own dutch roll. The arbitrator testbed is what allocates it.
//
// Every vector operation below is the SDK's (rw::math::vpu): the rotations' sine and cosine are
// the XDK's XMVectorSinCos, the arc-cosine is XMVectorACos, the dot is rw::math::vpu::Dot and the
// matrix products and point/vector transforms are the SDK's inline Mult / TransformPoint /
// TransformVector.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourFailsafe.cpp"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourFailsafe.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameSource/Director/Camera/Camera.h"                     // Camera (Update publishes into it)
#include "GameSource/Director/Camera/BrnCameraState.h"             // CameraState::E_FLAG_VALID
#include "GameSource/Director/Camera/Utils/BrnCameraTweaker.h"     // Utils::Tweaker::Construct
#include "GameSource/Director/Camera/Utils/CameraUtils.h"          // Utils::CreateLookAt
#include "GameSource/Director/BrnDirectorResourceManager.h"        // GetFailsafe / GetKeyAnimFromGuid
#include "GameSource/Director/Shots/BrnShotController.h"           // ShotContext
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"      // Attrib::Gen::shotgroup::ShotList
#include "GameSource/AttribSys/Generated/classes/iceanim.h"        // Attrib::Gen::iceanim (the shot)
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"             // ICE::CameraSpaceHandler
#include "SDKs/XboxMath/XMVectorSinCos.h"                          // XboxMath::XMVectorSinCos
#include "SDKs/EATech/include/rw/math/vpu/trig.h"                  // rw::math::vpu::ACos (VecFloat)
#include "rw/math/vpu/matrix44affine_operation.h"                   // rw::math::vpu::MakeRotationY / MakeRotationZ
#include <cmath>
namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// Construct -- seed a freshly pooled instance.
//   the base head (the seven stores that are Behaviour::Construct), mpParameters = 0,
//   CollisionPolicyAttachedToVehicle::Construct(policy, false),
//   the key-anim controller's playback reset (timer 0, the four flags clear),
//   OrientationLag::Construct (no parameters, first frame), OrientationLag::Parameters::Construct
//   (0.05 / true) with the slerp spring then overwritten to 0.01, and the spin angle 0.
// ----------------------------------------------------------------------------
void BehaviourFailsafe::Construct()
{
    Behaviour::Construct();
    mpParameters = 0;

    mCollisionPolicy.Construct(false);

    mKeyAnimController.ResetPlayback();

    mOrientationLag.Construct();
    mOrientationLagParams.Construct();
    mOrientationLagParams.mfSlerpSpring = 0.01f;

    mfRotationOffset = 0.0f;

}

// ----------------------------------------------------------------------------
// Prepare -- bind the controller to the first take of the "Failsafe" shot group, name the
// behaviour after that take, point the orientation lag at its own tunables. Always true.
// ----------------------------------------------------------------------------
bool BehaviourFailsafe::Prepare(const BehaviourSharedPrepareReleaseInfo& lSharedInfo)
{
    CGS_ASSERT_AT(lSharedInfo.mpDirectorResourceManager != 0, "lSharedInfo.mpDirectorResourceManager", CGS_ARTIST_FILE, 73);   // :73
    const DirectorResourceManager& lrResources = *lSharedInfo.GetDirectorResourceManager();

    CGS_ASSERT_AT(lrResources.GetFailsafe().Num_ShotList() > 0,
               "lSharedInfo.mpDirectorResourceManager->GetFailsafe().Num_ShotList() > 0", CGS_ARTIST_FILE, 74);              // :74
    const Attrib::Gen::iceanim lShot(lrResources.GetFailsafe().ShotList(0), 0);

    const bool lbControllerPrepared = mKeyAnimController.Prepare(lrResources, lShot.GetAnimGuid());
    CGS_ASSERT_AT(lbControllerPrepared,
               "mKeyAnimController.Prepare(*lSharedInfo.mpDirectorResourceManager, lShot.Guid())", CGS_ARTIST_FILE, 76);     // :76
    (void)lbControllerPrepared;

    const ICE::ICETakeData* lpTakeData = lrResources.GetKeyAnimFromGuid(lShot.GetAnimGuid());
    CGS_ASSERT_AT(lpTakeData != 0, "lpTakeData != NULL", CGS_ARTIST_FILE, 80);                                                 // :80
    SetDebugParametersName(lpTakeData->GetName());

    mOrientationLag.SetParameters(&mOrientationLagParams);

    SetPrepared();

    return true;
}

// ----------------------------------------------------------------------------
// Update.
//   1. Mark the camera valid, then run the take: the controller resolves its reference spaces
//      through a copy of the shared handler whose CAR and CAR2 spaces are both the player's car.
//   2. The take's dutch: the angle between its up axis and the up axis of an upright look-at
//      along its view (Dot clamped to [0, 1], XMVectorACos, negated when the Dot is negative).
//   3. The take's eye and view direction in the car's frame (the car frame's orthonormal
//      inverse), the car's frame stood upright (a look-at along its nose) and lagged.
//   4. The spin: 10 degrees a second of the un-slowed world step, about the vertical.
//   5. The eye and view, spun and carried back out through the lagged upright frame, give an
//      upright look-at; the take's dutch rolls it, and the result is the camera.
// ----------------------------------------------------------------------------
bool BehaviourFailsafe::Update(Camera& lrCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    static f32 sfRotationRate = 10.0f;   // degrees per second

    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 102);                                             // :102

    lrCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);

    ICE::CameraSpaceHandler lSpaceHandler(*lrSharedInfo.GetCameraSpaceHandler());
    lSpaceHandler.SetCarToWorld(lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform);
    lSpaceHandler.SetCar2ToWorld(lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform);

    ShotContext lShotContext;
    lShotContext.mpAllVehicleData     = lrSharedInfo.GetWorld();
    lShotContext.mpCameraSpaceHandler = &lSpaceHandler;
    lShotContext.mpTimestep           = &lrSharedInfo.GetTimestep();
    mKeyAnimController.Update(lShotContext, &lrCamera);

    const rw::math::vpu::Matrix44Affine lTransform  = lrCamera.GetTransform();
    const rw::math::vpu::Matrix44Affine lCarToWorld = lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform;   // DWARF :121, read after the take (ARTIST 0x8222975C)
    const rw::math::vpu::Matrix44Affine lWorldToCar = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lCarToWorld);

    // The take's dutch.
    const rw::math::vpu::Matrix44Affine lUprightCamera = Utils::CreateLookAt(lTransform.wAxis, lTransform.wAxis + lTransform.zAxis);
    // ARTIST 0x822297E0/0x822297E4: vmaxfp(zero, dot) then vminfp(one, ..), rwmath's VecFloat Max / Min, straight
    // into rwmath's VecFloat ACos (`bl XMVectorACos` with the vector in v1, 0x822297E8), kept as a VecFloat and
    // negated in the register (vxor with the sign mask, 0x82229814). DWARF local `VecFloat lDutch` (:126).
    rw::math::vpu::VecFloat lDutch = rw::math::vpu::ACos(
        rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(),
                           rw::math::vpu::Max(rw::math::vpu::GetVecFloat_Zero(),
                                              rw::math::vpu::Dot(lUprightCamera.yAxis, lTransform.yAxis))));
    if (rw::math::vpu::Dot(lUprightCamera.yAxis, lTransform.yAxis) < rw::math::vpu::GetVecFloat_Zero())
    {
        lDutch = -lDutch;
    }
    const f32 lfDutch = lDutch.GetFloat();

    // The car's frame stood upright, then lagged.
    const rw::math::vpu::Matrix44Affine lUprightCarToWorld = Utils::CreateLookAt(lCarToWorld.wAxis, lCarToWorld.wAxis + lCarToWorld.zAxis);
    const f32 lfTimestep = lrSharedInfo.GetTimestep(BrnDirector::Timestep::E_WORLD_NO_SLOMO);
    mOrientationLag.Update(lfTimestep, lUprightCarToWorld);
    const rw::math::vpu::Matrix44Affine lLaggedCarToWorld = mOrientationLag.GetTransform();

    // The take's eye and view direction in the car's frame.
    const ::Vector3 lLocalEye       = rw::math::vpu::TransformPoint(lTransform.wAxis, lWorldToCar);
    const ::Vector3 lLocalDirection = rw::math::vpu::TransformVector(lTransform.zAxis, lWorldToCar);

    // The spin.
    mfRotationOffset = lfTimestep * sfRotationRate + mfRotationOffset;
    const rw::math::vpu::Matrix44Affine lSpin = rw::math::vpu::MakeRotationY(mfRotationOffset * rw::math::fpu::DEGREES_TO_RADIANS);

    const ::Vector3 lEye = rw::math::vpu::TransformPoint(
        rw::math::vpu::TransformPoint(lLocalEye, lSpin), lLaggedCarToWorld);
    const ::Vector3 lDirection = rw::math::vpu::TransformVector(
        rw::math::vpu::TransformVector(lLocalDirection, lSpin), lLaggedCarToWorld);
    const rw::math::vpu::Matrix44Affine lUprightTransform = Utils::CreateLookAt(lEye, lEye + lDirection);

    lrCamera.SetTransform(rw::math::vpu::Mult(rw::math::vpu::MakeRotationZ(lfDutch), lUprightTransform));
    lrCamera.ValidateTransformWithDebugInfo();

    return true;
}

// The vehicle-attached policy Construct seeded.
CollisionPolicy* BehaviourFailsafe::GetCollisionPolicy()
{
    return &mCollisionPolicy;
}

void BehaviourFailsafe::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    lrTweaker.Construct();
}

const char* BehaviourFailsafe::GetName() const
{
    return "BehaviourFailsafe";
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
