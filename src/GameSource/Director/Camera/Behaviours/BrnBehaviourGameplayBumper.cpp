// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourGameplayBumper.cpp
//
// Compilation home for the BrnDirector::Camera::BehaviourGameplayBumper slices this TU set
// owns:
//   - BehaviourGameplayBumper::Construct    @0x82242418   (vtable slot 0)
//   - BehaviourGameplayBumper::Prepare      @0x821F9640   (vtable slot 1)
//   - BehaviourGameplayBumper::GetName      @0x821F9670   (vtable slot 9)
//   - BehaviourGameplayBumper::SetParameters @0x821F39C0  (inline in the header; the
//     out-of-line anchor below forces its emission)
//   - BehaviourGameplayBumper::Parameters::Set @0x821F94C8  (defined here)
//
// SetParameters is adopted by the replay director and the roaming arbitrator state when they
// install a bumper-cam parameter block; Parameters::Set is the seeding step the main director
// runs (ProcessNewVehicleEvents / UpdateAttribSys) to populate a bumper-cam block from the
// vehicle's attribute-system source block before installing it.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourGameplayBumper.cpp"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourGameplayBumper.h"
#include "GameSource/Director/Camera/Behaviours/Behaviour.h"        // BehaviourSharedInfo
#include "GameSource/Director/Camera/Camera.h"                      // Camera::SetFOV / mState
#include "GameSource/Director/Camera/BrnCameraState.h"              // CameraState::E_FLAG_* (the flag tail)
#include "GameSource/Director/Utils/BrnDirectorTimestep.h"          // Timestep::E_TIMESTEP_* (the shake tripwire)
#include <cmath>                                                   // sqrtf -- the console fsqrts
#include "GameSource/Director/Camera/Utils/CameraUtils.h"           // the Euler / rotate / angle-diff helpers
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"      // VehicleInfo (mAABB)
#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/fpu/scalar_operation.h"                         // Abs / Cos / Sin
#include "rw/math/vpu/vector3_operation.h"                        // operator+/-/* , Cross, Normalize, IsValid
#include "rw/math/vpu/matrix44affine_operation.h"                 // Mult(Matrix44Affine, Matrix44Affine)

// NOTE -- BehaviourGameplayBumper::Parameters::Serialise<S> (the field-walk visitor:
//   Serialise<DebugMenuSerialiser> @0x822308B8, <TextFileWriteSerialiser> @0x82230B68,
//   <TextFileReadSerialiser> @0x82214C70) moved out to the sibling TU file
//   BrnBehaviourGameplayBumperParameters.cpp when this TU was mounted in the game link
//   (2026-07-29, with the RE-BASE). It is the same split the external cam already had
//   (BrnBehaviourGameplayExternalParameters.cpp) and the aftertouch cam before that: the
//   visitor drags the three camera-tunings serialisers in, none of which is on the runtime
//   director path, so keeping it here would have forced them all into the exe.

namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// BrnDirector::Camera::BehaviourGameplayBumper::Parameters::Set @0x821F94C8
//
// Seeds this bumper-cam parameter block: stamps the type tag + debug name + the fixed default
// tunables, then copies the per-vehicle tunables out of the attribute-system source array
// (reached through lpSource->mpfValues, i.e. *(a2+4)). Finally asserts the two FOV tunables
// are positive. Store-for-store from the asm: the default-tunable stores are issued with the
// X360's intermediate overwrites (e.g. +0x44 is seeded 0.11f then overwritten 1.0f); the
// final committed values are 0.0f/0.0f/3.0f/1.0f at +0x38/+0x3C/+0x40/+0x44.
//
// Float constants (decoded from the rodata loaded by the asm):
//   flt_820047C0 = 0.11f   flt_820047BC = 1.15f   flt_820047B8 = 0.06f (0.059999999)
//   flt_82001CC0 = 0.0f    flt_82001C98 = 1.0f    flt_82004270 = 3.0f
// ----------------------------------------------------------------------------
void BehaviourGameplayBumper::Parameters::Set(const Attrib::Gen::camerabumperbehaviour& lrSource)
{
    mType = eBehaviourGameplayBumper;             // stw r9(=1), 0(r31)  (Behaviour::Parameters)

    // --- default tunables, in asm store order (intermediate values are overwritten) ---
    // ⭐ +0x38..+0x47 is the embedded CameraShake::Parameters (mImpactShakeParams); the four
    // stores below are its four fields, and their final values (0/0/3/1) are the SAME impact
    // shake BehaviourGameplayExternal::Parameters carries at its own +0x1C, where that
    // block's serialiser labels the quadruple "Impact Shake Params".
    mImpactShakeParams.Construct();                       // ARTIST 0x821F94F0..0x821F9524
    SetDebugName("Bumper Cam");                           // stw  "Bumper Cam", 0x04
    mImpactShakeParams.mfXYShakeMagnitudeDegs   = 0.0f;   // stfs flt_82001CC0, 0x38  (override)
    mbIsValid = true;                                     // stb  r9(=1), 0x34
    mImpactShakeParams.mfZShakeMagnitudeDegs    = 0.0f;   // stfs flt_82001CC0, 0x3C
    mImpactShakeParams.mfWobbleCenteringFactor  = 1.0f;   // stfs flt_82001C98, 0x44  (override)
    mImpactShakeParams.mfXYWobbleMagnitudeDegs  = 3.0f;   // stfs flt_82004270, 0x40  (override)

    // --- per-vehicle tunables copied from the attribute-system source array ---
    // Each field reads the instance's layout pointer afresh (ARTIST 0x821F954C.. `lwz r11,4(r4)` before every `lfs`).
    mfAccelerationDampening = lrSource.AccelerationDampening();
    mfAccelerationResponse  = lrSource.AccelerationResponse();
    mfBodyPitchScale        = lrSource.BodyPitchScale();
    mfBodyRollScale         = lrSource.BodyRollScale();
    mfBoostFOV              = lrSource.BoostFieldOfView();     // asserted > 0
    mfFOV                   = lrSource.FieldOfView();          // asserted > 0
    mfPitchSpring           = lrSource.PitchSpring();
    mfRollSpring            = lrSource.RollSpring();
    mfYawSpring             = lrSource.YawSpring();
    mfYOffset               = lrSource.YOffset();
    mfZOffset               = lrSource.ZOffset();

    CGS_ASSERT_AT(mfBoostFOV > 0.0f, "mfBoostFOV > 0.0f", CGS_ARTIST_FILE, 75);
    CGS_ASSERT_AT(mfFOV > 0.0f, "mfFOV > 0.0f", CGS_ARTIST_FILE, 76);
}

// ----------------------------------------------------------------------------
// BehaviourGameplayBumper::Construct @0x82242418  (vtable slot 0)
//
// asm, in issue order:
//   *(this+8)=0 *(this+9)=0 *(this+10)=0 *(this+11)=0 *(this+12)=0 *(this+4)=0 *(this+16)=0
//                                              <- the INLINED Behaviour::Construct (six fields
//                                                 + the debug-parameters name)
//   *(this+2088) = 0                            <- mpParameters
//   CameraShakeICEController::Construct(this+48)<- mBoostShake
//   *(this+32/36/40/44) = 0.0f                  <- mImpactShake's four wobble words (its own
//                                                 CameraShake::Construct, inlined)
//   *(this+20) = 0.0f                           <- mfImpactShakeFactor
//
// NOTE what Construct does NOT touch: mfTimeInJump, mbJumping, mLastCameraAngles, mfLastSpeed
// and mfDampenedAcceleration. The last three are Prepare's job; the first two are seeded by
// the (not-yet-transcribed) Update's jump machinery. Reproduced exactly -- no extra zeroing is
// invented.
// ----------------------------------------------------------------------------
void BehaviourGameplayBumper::Construct()
{
    Behaviour::Construct();          // the six base fields + mpcDebugParametersName

    mpParameters = 0;                // *(this + 2088) = 0
    mBoostShake.Construct();         // CameraShakeICEController::Construct(this + 48)
    mImpactShake.Construct();        // *(this + 32/36/40/44) = 0.0f
    mfImpactShakeFactor = 0.0f;      // *(this + 20) = 0.0f
}

// ----------------------------------------------------------------------------
// BehaviourGameplayBumper::Prepare @0x821F9640  (vtable slot 1)
//
// asm: stvx128 v0(=0), this+2064   -> mLastCameraAngles = (0,0,0)
//      *(this+2080) = 0.0f          -> mfLastSpeed
//      *(this+2084) = 0.0f          -> mfDampenedAcceleration
//      *(this+8)    = 1             -> mbIsPrepared
//      li r3,1; blr                 -> cannot fail
// The shared prepare/release block is not read (r4 is untouched).
// ----------------------------------------------------------------------------
bool BehaviourGameplayBumper::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    mLastCameraAngles.SetZero();                          // stvx128 v0(=0), this+2064
    mfLastSpeed            = 0.0f;                        // *(this + 2080)
    mfDampenedAcceleration = 0.0f;                        // *(this + 2084)

    SetPrepared();                                        // *(this + 8) = 1
    return true;
}

// @0x821F9670.
const char* BehaviourGameplayBumper::GetName() const
{
    return "GameplayBumper";
}

// ----------------------------------------------------------------------------
// BehaviourGameplayBumper::Parameters::Construct   (DWARF h:132)
//
// ⭐ BODIED 2026-08-02 (camera parameter-chain wave). It used to be declaration-only with the
// note "nothing on the live director path calls it, Set is what the attribute pump uses".
// That was true only while the parameter BANK had no layout: the console's
// BehaviourParameterBank::Construct @0x8223DC90 calls exactly this, INLINED, over its bumper
// block at bank+0x2538 -- and the bank is what SharedCameraContainer::Prepare binds the
// bumper camera to LONG BEFORE any car arrives.
//
// ⚠️⚠️ AND ONE OF ITS STORES IS LOAD-BEARING, MEASURED. The block's TYPE TAG is stamped HERE,
// not by Set. With the bank zero-filled instead (CAM_RUN2), BehaviourGameplayBumper::
// SetParameters' own tripwire `lpParameters->GetType() == eBehaviourGameplayBumper` fired
// four times per run, because a zeroed tag reads as the EXTERNAL camera's tag (0), not the
// bumper's (1). The external block gets away with it by accident -- its tag IS 0.
//
// The body is read straight off the bank's inlined copy (block base r10 = r31 + 0x2538):
//   0x8223DD38  stw  r30(=0), 4(r10)    -> mpcDebugName          = 0
//   0x8223DD3C  stw  r29(=1), 0(r10)    -> mType                 = eBehaviourGameplayBumper
//   0x8223DD50  stb  r30(=0), 0x34(r10) -> mbIsValid             = false
//   0x8223DD48  stfs f28,     0x38(r10) -> the inlined CameraShake::Parameters::Construct
//   0x8223DD4C  stfs f31,     0x3C(r10)    seed (0.06 / 0.0 / 1.15 / 0.11) over
//   0x8223DD44  stfs f22,     0x40(r10)    mImpactShakeParams @+0x38 ...
//   0x8223DD40  stfs f23,     0x44(r10)
//   0x8223DD5C  stfs f31(0.0f),  0x38(r10)  ... then the four overrides that leave it
//   0x8223DD60  stfs f31(0.0f),  0x3C(r10)      {0.0f, 0.0f, 3.0f, 1.0f} -- exactly the
//   0x8223DD58  stfs f0 (3.0f),  0x40(r10)      quadruple this header already identified as
//   0x8223DD54  stfs f27(1.0f),  0x44(r10)      one CameraShake::Parameters. Independent
//                                               confirmation of that identification.
// (rodata: flt_820047B8 0.06, flt_82001CC0 0.0, flt_820047BC 1.15, flt_820047C0 0.11,
//  flt_82001C98 1.0, flt_82004270 3.0.)
// Nothing else in the block is written -- the per-vehicle tunables are Set's job.
// ----------------------------------------------------------------------------
void BehaviourGameplayBumper::Parameters::Construct()
{
    Behaviour::Parameters::Construct();
    mType = eBehaviourGameplayBumper;                    // stw r29(=1), 0x00

    mImpactShakeParams.Construct();                      // the inlined CameraShake::Parameters::Construct

    mImpactShakeParams.mfWobbleCenteringFactor = 1.0f;   // stfs flt_82001C98, 0x44
    mImpactShakeParams.mfXYWobbleMagnitudeDegs = 3.0f;   // stfs flt_82004270, 0x40
    mImpactShakeParams.mfXYShakeMagnitudeDegs  = 0.0f;   // stfs flt_82001CC0, 0x38
    mImpactShakeParams.mfZShakeMagnitudeDegs   = 0.0f;   // stfs flt_82001CC0, 0x3C

    mbIsValid = false;                                   // stb r30(=0), 0x34
}

// Out-of-line anchor: forces BehaviourGameplayBumper::SetParameters (inline in the header) to
// be emitted in this TU.
void BehaviourGameplayBumper_SetParametersAnchor(
    BehaviourGameplayBumper& lrBehaviour,
    const BehaviourGameplayBumper::Parameters* lpParameters)
{
    lrBehaviour.SetParameters(lpParameters);
}

// ----------------------------------------------------------------------------
// BehaviourGameplayBumper::Update @0x82226778 (DWARF .cpp:85) -- vtable slot 2. The eye sits on the front bumper (the rear one
// while looking back) in a frame that stands on the front wheels' ground, and turns after it through one spring per angle.
// ----------------------------------------------------------------------------
bool BehaviourGameplayBumper::Update(Camera& lCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "Updating with no parameters", CGS_ARTIST_FILE, 115);
    if (!mpParameters->mbIsValid)
    {
        return true;
    }

    Matrix44Affine lWheelPlaneMatrix;
    Vector3        lvFrontAxle;   // DWARF :98. No build reads it.
    Vector3        lvGroundNormal(0.0f, 0.0f, 0.0f);

    // The ground under the front wheels, or the car's own up when both are off it.
    if (lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[0].mRoadContact.mbIsOnGround)
    {
        lvGroundNormal += lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[0].mRoadContact.mNormal;
    }
    if (lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[1].mRoadContact.mbIsOnGround)
    {
        lvGroundNormal += lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[1].mRoadContact.mNormal;
    }
    if (!lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[0].mRoadContact.mbIsOnGround
        && !lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[1].mRoadContact.mbIsOnGround)
    {
        lvGroundNormal = lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform.Up();
    }

    if (!rw::math::vpu::IsZero(lvGroundNormal))
    {
        lvGroundNormal = rw::math::vpu::Normalize(lvGroundNormal);
    }
    else
    {
        lvGroundNormal.Set(0.0f, 1.0f, 0.0f);
    }

    static const f32 KF_STEERING_LERP_FACTOR = 0.6f;   // 0x82008758
    VecFloat         lvfLerpAmount(KF_STEERING_LERP_FACTOR);
    lvGroundNormal = rw::math::vpu::Lerp(lvGroundNormal, lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform.Up(), lvfLerpAmount);

    lWheelPlaneMatrix.SetIdentity();
    lWheelPlaneMatrix.Up()    = lvGroundNormal;
    lWheelPlaneMatrix.Right() = rw::math::vpu::Normalize(rw::math::vpu::Cross(lWheelPlaneMatrix.Up(), lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform.At()));
    lWheelPlaneMatrix.At()    = rw::math::vpu::Cross(lWheelPlaneMatrix.Right(), lWheelPlaneMatrix.Up());
    lWheelPlaneMatrix.Pos()   = lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform.Pos();

    lCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);

    Matrix44Affine lCameraMatrix;
    lCameraMatrix.SetIdentity();

    Vector3 lTargetCameraAngles = Utils::EulerAnglesZXYFromMatrix44Affine(lWheelPlaneMatrix, &mLastCameraAngles);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTargetCameraAngles), "IsValid(lTargetCameraAngles)", CGS_ARTIST_FILE, 179);

    Vector3 lSpring;
    if (!lrSharedInfo.mPlayerInfo.mRaceCarState.mbResetCarTransform)
    {
        const f32 KF_STEERING_DAMPENING_FACTOR = 0.1f;   // 0x82004014
        lSpring.Set(mpParameters->mfPitchSpring, mpParameters->mfYawSpring, mpParameters->mfRollSpring * KF_STEERING_DAMPENING_FACTOR);
    }
    else
    {
        lSpring.Set(1.0f, 1.0f, 1.0f);
    }
    Vector3 lInverseSpring = Vector3(1.0f, 1.0f, 1.0f) - lSpring;

    Vector3 lCameraDiffAngles = Utils::GetSmallestDifferenceBetweenRadAngles(mLastCameraAngles, lTargetCameraAngles);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lCameraDiffAngles), "IsValid(lCameraDiffAngles)", CGS_ARTIST_FILE, 204);

    // The nose dips and lifts with the car's acceleration.
    f32 lfAcceleration     = lrSharedInfo.mPlayerInfo.mRaceCarState.mfSpeedMPH - mfLastSpeed;
    mfDampenedAcceleration = rw::math::fpu::Lerp(mfDampenedAcceleration, lfAcceleration, mpParameters->mfAccelerationDampening);
    lCameraDiffAngles.X() += mpParameters->mfAccelerationResponse * mfDampenedAcceleration;

    if (lrSharedInfo.mRotationController.IsLookback())
    {
        lCameraMatrix = rw::math::vpu::RotateAroundYAxis(lCameraMatrix, VecFloat(-rw::math::fpu::PI));   // 0x82004964
    }

    lCameraMatrix.Pos().SetY(mpParameters->mfYOffset);
    VecFloat lZOffsetDistanceFromFront = lrSharedInfo.mPlayerInfo.mRaceCarState.mHalfExtent.Z() - mpParameters->mfZOffset;
    if (lrSharedInfo.mRotationController.IsLookback())
    {
        VecFloat lMirroredOffset = lrSharedInfo.mPlayerInfo.mAABB.mMin.Z() + lZOffsetDistanceFromFront;
        lCameraMatrix.Pos().SetZ(lMirroredOffset);
    }
    else
    {
        VecFloat lOffset = lrSharedInfo.mPlayerInfo.mAABB.mMax.Z() - lZOffsetDistanceFromFront;
        lCameraMatrix.Pos().SetZ(lOffset);
    }

    mLastCameraAngles += rw::math::vpu::Mult(lCameraDiffAngles, lSpring);
    Utils::RotateMatrix44AffineByEulerAnglesZXY(lCameraMatrix, rw::math::vpu::Mult(-lCameraDiffAngles, lInverseSpring));

    lCamera.SetTransform(rw::math::vpu::Mult(lCameraMatrix, lWheelPlaneMatrix));
    lCamera.ValidateTransformWithDebugInfo();

    mfLastSpeed = lrSharedInfo.mPlayerInfo.mRaceCarState.mfSpeedMPH;

    f32 lfAdditionalBoostFOV = lrSharedInfo.mfTempFOVBoostAmount * 20.0f;   // 0x820054CC
    f32 lfFOV                = rw::math::fpu::Lerp(mpParameters->mfFOV, mpParameters->mfBoostFOV + lfAdditionalBoostFOV, lrSharedInfo.mfSpeedRatio);
    lCamera.SetFOV(lfFOV);

    // A landing shakes the camera by the time spent in the air.
    {
        bool lbAllWheelsOffGround = true;
        s32  liWheel;
        for (liWheel = 0; liWheel < 4; ++liWheel)
        {
            if (lrSharedInfo.mPlayerInfo.mRaceCarState.maWheels[liWheel].mRoadContact.mbIsOnGround)
            {
                lbAllWheelsOffGround = false;
            }
        }

        bool lbHighEnough = true;
        if (lrSharedInfo.mPlayerInfo.mRaceCarState.mAboveGroundTestResult.mbValid
            && lrSharedInfo.mPlayerInfo.mRaceCarState.mAboveGroundTestResult.mfVerticalDistance < 1.0f)
        {
            lbHighEnough = false;
        }

        if (lrSharedInfo.mPlayerInfo.mRaceCarState.mfTimeInAir > 0.0f && lbHighEnough && lbAllWheelsOffGround)
        {
            mbJumping = true;
        }
        else if (mbJumping)
        {
            mbJumping = false;

            static const f32 kfImpactScale = 3.0f;   // 0x82004270
            f32       lfImpactForce = rw::math::fpu::Min(lrSharedInfo.mPlayerInfo.mRaceCarState.mfTimeInAir, 2.0f) * kfImpactScale;
            mfImpactShakeFactor     = rw::math::fpu::Max(mfImpactShakeFactor, lfImpactForce);
        }
    }

    // So does the hardest impact of the frame, less at low speed.
    f32       lfImpactForce              = lrSharedInfo.mPlayerInfo.mfHardestImpact;
    const f32 kfScaleBumperImpact        = 0.0002f;   // 0x82008718
    const f32 kfMaxBumperImpactOutput    = 0.7f;      // 0x82004C68
    const f32 kfImpactDampeningSpeedRange = 40.0f;    // 0x82004D0C
    lfImpactForce = rw::math::fpu::Sqrt(lfImpactForce) * kfScaleBumperImpact;
    f32 lfAbsSpeed = rw::math::fpu::Abs(lrSharedInfo.mPlayerInfo.mRaceCarState.mfSpeedMPH);
    if (lfAbsSpeed < kfImpactDampeningSpeedRange)
    {
        lfImpactForce = lfImpactForce * lfAbsSpeed / kfImpactDampeningSpeedRange;
    }
    lfImpactForce       = rw::math::fpu::Clamp(lfImpactForce, 0.0f, kfMaxBumperImpactOutput);
    mfImpactShakeFactor = rw::math::fpu::Max(mfImpactShakeFactor, lfImpactForce);
    mfImpactShakeFactor = rw::math::fpu::Lerp(mfImpactShakeFactor, 0.0f, 0.06f);   // 0x820047B8

    mImpactShake.Update(lCamera.mTransform, mpParameters->mImpactShakeParams, *lrSharedInfo.mpRandom,
                        lrSharedInfo.mTimestep.Get(GetTimestepType()) * 8.0f, mfImpactShakeFactor * 3.0f);   // 0x82004C88, 0x82004270

    bool lbJustStartedOrEndedLookback = lrSharedInfo.mRotationController.IsStartingLookbackThisFrame()
                                     || lrSharedInfo.mRotationController.IsEndingLookbackThisFrame();
    lCamera.GetState().SetFlag(CameraState::E_FLAG_NEW_THIS_FRAME, lbJustStartedOrEndedLookback);
    lCamera.GetState().SetFlag(CameraState::E_FLAG_HIDE_PLAYER, true);
    lCamera.GetState().SetFlag(CameraState::E_FLAG_SMALL_NEAR_CLIP, true);
    lCamera.GetState().SetFlag(CameraState::E_FLAG_RACING_GAMEPLAY_CAMERA, true);
    lCamera.GetState().SetFlag(CameraState::E_FLAG_BUMPER_CAM, true);
    lCamera.GetEffects().mMotionBlurData.Set(true, false, 0.0f, 0.2f);   // 0x82004744

    return true;
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
