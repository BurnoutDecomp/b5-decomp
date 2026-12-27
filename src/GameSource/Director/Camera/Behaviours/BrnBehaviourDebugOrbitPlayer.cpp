// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourDebugOrbitPlayer.cpp
//
// Compilation home for the BrnDirector::Camera::BehaviourDebugOrbitPlayer slices.
// This TU bodies:
//   Construct (virtual; zero the rig head + cached param word + mpParameters)
//   GetName (virtual; the literal behaviour name)
//   LookAtFront (static dev-tweaker preset callback)
//   LookAtBack (static dev-tweaker preset callback)
//   LookAtLeftSide (static dev-tweaker preset callback)
//   LookAtRightSide (static dev-tweaker preset callback)
//   Prepare (virtual; seed the orbit rig, flag active)
//   SetupTweaker (virtual; wire the rig into the camera tweaker)
//   Update (virtual; produce this frame's orbit camera around the tracked car)
// The remaining behaviour (SetParameters / Parameters::Construct) lands with sibling waves.
// ============================================================================

#include "GameSource/Director/Camera/Behaviours/BrnBehaviourDebugOrbitPlayer.h"
#include "GameSource/Director/Camera/Behaviours/Behaviour.h"   // BehaviourSharedInfo (the canonical home)
#include "GameSource/Director/Camera/Camera.h"                 // BrnDirector::Camera::Camera (Update target)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"      // Utils::CreateLookAt / RotateMatrix44AffineByEulerAnglesZXY
#include "rw/math/vpu/matrix44affine_operation.h"              // TransformPoint / Mult
#include "rw/math/vpu/vector3_operation.h"                     // Vector3 operator+ / Mult / Lerp

namespace BrnDirector
{
namespace Camera
{

// ---- original-build rodata constants (out-of-line definitions) -----------------------
const f32 BehaviourDebugOrbitPlayer::KF_LOOK_AT_DISTANCE = 2.5f;
const f32 BehaviourDebugOrbitPlayer::KF_HALF_PI          = 1.5707964f;
const f32 BehaviourDebugOrbitPlayer::KF_DEFAULT_FOV      = 90.0f;

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::Construct
// ARTIST 0x821FB610 inlines the base Construct (Behaviour.cpp:28, unity TU) before
// clearing mpParameters (+0x30).
// ----------------------------------------------------------------------------
void BehaviourDebugOrbitPlayer::Construct()
{
    Behaviour::Construct();
    mpParameters = 0;
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::GetName
// ----------------------------------------------------------------------------
const char* BehaviourDebugOrbitPlayer::GetName() const
{
    return "DebugOrbitPlayer";
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::LookAtFront
// Tweaker "Look at front" preset: distance 2.5, yaw pi, pitch 0.
// ----------------------------------------------------------------------------
void BehaviourDebugOrbitPlayer::LookAtFront(void* lpData)
{
    BehaviourDebugOrbitPlayer* const lpThis = static_cast<BehaviourDebugOrbitPlayer*>(lpData);
    lpThis->mfDistance = KF_LOOK_AT_DISTANCE;
    lpThis->mfYaw      = rw::math::fpu::PI;
    lpThis->mfPitch    = 0.0f;
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::LookAtBack
// Tweaker "Look at back" preset: distance 2.5, yaw 0, pitch 0.
// ----------------------------------------------------------------------------
void BehaviourDebugOrbitPlayer::LookAtBack(void* lpData)
{
    BehaviourDebugOrbitPlayer* const lpThis = static_cast<BehaviourDebugOrbitPlayer*>(lpData);
    lpThis->mfDistance = KF_LOOK_AT_DISTANCE;
    lpThis->mfYaw      = 0.0f;
    lpThis->mfPitch    = 0.0f;
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::LookAtLeftSide
// D-pad left: orbit to the car's LEFT side. Yaw -pi/2.
// ----------------------------------------------------------------------------
void BehaviourDebugOrbitPlayer::LookAtLeftSide(void* lpData)
{
    BehaviourDebugOrbitPlayer* const lpThis = static_cast<BehaviourDebugOrbitPlayer*>(lpData);
    lpThis->mfDistance = KF_LOOK_AT_DISTANCE;
    lpThis->mfYaw      = -KF_HALF_PI;
    lpThis->mfPitch    = 0.0f;
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::LookAtRightSide
// D-pad right: orbit to the car's RIGHT side. Yaw +pi/2.
// ----------------------------------------------------------------------------
void BehaviourDebugOrbitPlayer::LookAtRightSide(void* lpData)
{
    BehaviourDebugOrbitPlayer* const lpThis = static_cast<BehaviourDebugOrbitPlayer*>(lpData);
    lpThis->mfDistance = KF_LOOK_AT_DISTANCE;
    lpThis->mfYaw      = KF_HALF_PI;
    lpThis->mfPitch    = 0.0f;
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::Prepare
// Seed the orbit rig: distance + FOV, flag the behaviour active (base byte +8), and
// zero every orbit angle; report readiness (true). Store order follows the original build exactly.
// ----------------------------------------------------------------------------
bool BehaviourDebugOrbitPlayer::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    mfDistance        = KF_LOOK_AT_DISTANCE;
    SetPrepared();
    mfYaw             = 0.0f;
    mfPitch           = 0.0f;
    mfSecondaryPitch  = 0.0f;
    mfSecondaryYaw    = 0.0f;
    mfFOV             = KF_DEFAULT_FOV;
    mfSecondaryRoll   = 0.0f;
    return true;
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::SetupTweaker
// Wire the orbit-player debug cam into the live camera tweaker: reset the tweaker,
// then bind FOV / distance / yaw / pitch to controller axes and the four "look at
// <side>" snap callbacks to the D-pad. The original-build inlines every AddMapping /
// AddJustPressedMapping body (the NULL-var / NULL-func asserts land INSIDE those
// helper bodies, not here); the faithful source form of SetupTweaker is just the calls.
// ----------------------------------------------------------------------------
void BehaviourDebugOrbitPlayer::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    lrTweaker.Construct();

    // Axis bindings (constant scale).
    lrTweaker.AddMapping("FOV",             &mfFOV,      -0.5f,  Utils::Tweaker::E_AXIS_LOWER_TRIGGERS, Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddMapping("Distance to car", &mfDistance, -0.05f, Utils::Tweaker::E_AXIS_LEFT_STICK_Y,  Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddMapping("Yaw",             &mfYaw,       0.02f, Utils::Tweaker::E_AXIS_RIGHT_STICK_X, Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddMapping("Pitch",           &mfPitch,     0.02f, Utils::Tweaker::E_AXIS_RIGHT_STICK_Y, Utils::Tweaker::E_MAP_NORMAL);

    // D-pad snap callbacks (just-pressed). userData is this behaviour instance.
    lrTweaker.AddJustPressedMapping("Look at front", &BehaviourDebugOrbitPlayer::LookAtFront,     this, Utils::DebugController::E_CONTROL_UP_DPAD,    Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddJustPressedMapping("Look at back",  &BehaviourDebugOrbitPlayer::LookAtBack,      this, Utils::DebugController::E_CONTROL_DOWN_DPAD,  Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddJustPressedMapping("Look at left",  &BehaviourDebugOrbitPlayer::LookAtLeftSide,  this, Utils::DebugController::E_CONTROL_LEFT_DPAD,  Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddJustPressedMapping("Look at right", &BehaviourDebugOrbitPlayer::LookAtRightSide, this, Utils::DebugController::E_CONTROL_RIGHT_DPAD, Utils::Tweaker::E_MAP_NORMAL);
}

// ----------------------------------------------------------------------------
// BehaviourDebugOrbitPlayer::Update
// Produce this frame's orbit camera around the tracked car:
//   - flag the produced camera as a live "following" camera (mState_uFlags |= 2),
//   - clamp the three tweakable rig values into their authored bands,
//   - build the orbit orientation from the primary pitch/yaw (no roll) and push the eye out
//     along its BACKWARD axis by distance SQUARED,
//   - look from that eye at the orbit centre, re-base the resulting frame onto the car (offset
//     by the car's world AABB centre, then compose with the car's world transform),
//   - apply the secondary pitch/yaw/roll on top, publish + validate the transform, publish the
//     clamped FOV. Always returns true.
//
// The original build splits this across an entry routine (the flag, the three clamps, the FOV
// publish) and an outlined vector-math tail that receives the already-clamped values, the car
// transform and the two AABB corners; the two are fused back into one function here, which is
// what the source shape was. Every constant below (the +/-1.5533431 pitch limit, the [0.1, 20]
// distance band, the [30, 120] FOV band, the -1 backward axis and the 0.5 AABB midpoint) is one
// the original build carries.
// ----------------------------------------------------------------------------
bool BehaviourDebugOrbitPlayer::Update(Camera& lrCamera, const BehaviourSharedInfo& lrInfo)
{
    lrCamera.GetState().SetFlag(BrnDirector::Camera::CameraState::E_FLAG_VALID, true);

    mfPitch    = rw::math::fpu::Clamp(mfPitch, -1.5533431f, 1.5533431f);   // 0x8200A0C4, 0x8200A0C0
    mfDistance = rw::math::fpu::Clamp(mfDistance, 0.1f, 20.0f);   // 0x82004014, 0x820054CC
    mfFOV      = rw::math::fpu::Clamp(mfFOV, 30.0f, 120.0f);   // 0x82004F5C, 0x82004A28

    Update(lrCamera, lrInfo.mPlayerInfo.mRaceCarState.mTransform, lrInfo.mPlayerInfo.mAABB, mfDistance * mfDistance, mfYaw, mfPitch);

    lrCamera.SetFOV(mfFOV);
    return true;
}

// The private overload (DWARF BrnBehaviourDebugOrbitPlayer.cpp:132), ARTIST 0x8222C208: the orbit about the centre of the
// box, in the space of the transform, with the second set of angles applied to the finished camera.
void BehaviourDebugOrbitPlayer::Update(Camera& lrCamera, Matrix44Affine lTransform, AABBox lAABB, f32 lfDistance, f32 lfYaw, f32 lfPitch)
{
    Vector3        lCameraPos(0.0f, 0.0f, -1.0f);
    Matrix44Affine lRotationMatrix;
    Vector3        lEulerRotationAngles(lfPitch, lfYaw, 0.0f);

    lRotationMatrix.SetIdentity();
    Utils::RotateMatrix44AffineByEulerAnglesZXY(lRotationMatrix, lEulerRotationAngles);
    lCameraPos = rw::math::vpu::TransformPoint(lCameraPos, lRotationMatrix);

    Vector3 lSize = lAABB.mMax - lAABB.mMin;
    Vector3 lShellExtents(lfDistance, lfDistance, lfDistance);
    lCameraPos = rw::math::vpu::Mult(lCameraPos, lShellExtents);

    Matrix44Affine lCameraTransform;
    lCameraTransform = Utils::CreateLookAt(lCameraPos, Vector3(0.0f, 0.0f, 0.0f));
    lCameraTransform.Pos() += lAABB.mMin + lSize * 0.5f;
    lCameraTransform = lCameraTransform * lTransform;

    Matrix44Affine lNewTransform;
    Vector3        lEulerRotationAnglesSecondary(mfSecondaryPitch, mfSecondaryYaw, mfSecondaryRoll);

    lNewTransform.SetIdentity();
    Utils::RotateMatrix44AffineByEulerAnglesZXY(lNewTransform, lEulerRotationAnglesSecondary);

    lrCamera.SetTransform(lNewTransform * lCameraTransform);
    lrCamera.ValidateTransformWithDebugInfo();
}

} // namespace Camera
} // namespace BrnDirector
