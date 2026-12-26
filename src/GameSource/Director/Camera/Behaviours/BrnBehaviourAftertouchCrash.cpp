// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourAftertouchCrash.cpp
//
// Compilation home for BrnDirector::Camera::BehaviourAftertouchCrash: all six of its vtable
// overrides (Construct, Prepare, Update, GetCollisionPolicy, SetupTweaker, GetName), the private
// bounce detector CheckForPlayerCarBouncing, and the class-scope tunables. The
// Parameters::Serialise<S> field-walk lives in the sibling *Parameters.cpp, out of the link.
// SetParameters and the small setters are defined inline in the header.
//
// SetParameters is adopted by the crash-mode / takedown arbitrator states and the arbitrator
// testbed when they install an aftertouch-crash parameter block. ArbStateCrashMode::Update copies
// this behaviour's produced camera every frame, so Update below IS the Showtime camera.
//
// ⭐ 2026-09-24 (FX-CAMRIG, crash-parity defect CC-4): Update @0x82228158 and
// CheckForPlayerCarBouncing @0x8220F340 are transcribed. Until then the class kept the base
// Update (`return true`, camera untouched), so crash mode and the takedown camera published a
// camera nothing had written: no follow, no orbit, no bounce shake, no close-up.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourAftertouchCrash.cpp"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourAftertouchCrash.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"      // CgsCore::K_V3D_YAXIS (0x83017FA0, read at 0x82228E74)

#include "GameSource/Director/Camera/Camera.h"                  // Camera (Update publishes into it)
#include "GameSource/Director/Camera/BrnCameraState.h"          // CameraState::E_FLAG_VALID
#include "GameSource/Director/Camera/Utils/CameraUtils.h"       // Utils::CreateLookAt / Utils::SineLerp
#include "GameSource/Director/Camera/Utils/BrnCameraTweaker.h"  // Utils::Tweaker::Construct (slot 6)
#include "rw/math/fpu/scalar_operation.h"                       // fpu::Clamp / Min / Abs / IsZero --
                                                                //   the console's fsel / fabs forms
#include "rw/math/vpu/vector2_operation.h"                      // Dot(Vector2, Vector2)
#include "rw/math/vpu/vector3_operation.h"                      // Normalize / Negate / Magnitude(Sq) ...
#include "rw/math/vpu/vector4_operation.h"                      // Splat (the VecFloat broadcast)
#include "rw/math/vpu/matrix44affine_operation.h"               // MakeRotationX/Y/Z, Mult,


namespace BrnDirector
{
namespace Camera
{
// DWARF defines BehaviourAftertouchCrash::Parameters::Construct in the .cpp (not the header) and ARTIST keeps a standalone copy.
// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::Parameters::Construct -- the block's authored defaults, a
// straight-line run of constant stores covering every word from +0x00 to +0x6C except the lag
// block's leading version word. This is what the parameter bank calls on the two aftertouch-crash
// blocks in its head run, and it is what makes SetParameters' type-tag tripwire pass.
// ----------------------------------------------------------------------------
void
BehaviourAftertouchCrash::Parameters::Construct()
{
    Behaviour::Parameters::Construct();         // stw 0,  +0x04
    mType = eBehaviourAftertouchCrash;          // stw 13, +0x00

    // The shake sub-block's four words are exactly its own Construct's seed.
    mShakeParams.Construct();                   // +0x08 .. +0x17

    // The lag sub-block: the console writes only its four response/smoothing words and leaves
    // muVersion (+0x18) alone -- it does NOT call PositionLag::Parameters::Construct here.
    mLagParams.mfXResponse = 1.0f;              // +0x1C
    mLagParams.mfYResponse = 1.0f;              // +0x20
    mLagParams.mfZResponse = 1.0f;              // +0x24
    mLagParams.mfSmoothing = 0.5f;              // +0x28

    mfSlowDistance              = 4.0f;         // +0x2C
    mfSlowHeight                = 1.75f;        // +0x30
    mfFastDistance              = 9.0f;         // +0x34
    mfFastHeight                = 2.0f;         // +0x38
    mfPitch                     = 0.0f;         // +0x3C
    mfFOV                       = 80.0f;        // +0x40

    // The rival-selection words come before the blend factors: ARTIST loads 91.67 (0x82004F60) and
    // 10.0 (0x82004A20) between FOV's 80.0 and the 0.01 blend factor (0x821FA808..0x821FA81C).
    mfTimeToRivalImpactUncertaintyPadding    = 1.0f;       // +0x5C
    mfMaximumDistanceForConsiderationOfRivals = 91.666664f; // +0x60
    mfTimingSimilarityThreshold              = 0.5f;       // +0x64
    mfDistanceSimilarityThreshold            = 10.0f;      // +0x68
    mfTimeBetweenDecisions                   = 1.0f;       // +0x6C

    mfBlendFactorBlendFactor    = 0.0099999998f; // +0x44
    mfMinimumBlendFactor        = 0.000099999997f; // +0x48
    mfMaximumBlendFactor        = 0.0099999998f; // +0x4C
    mfManualBlendFactor         = 0.94999999f;  // +0x50
    mfHeightDistanceBlendFactor = 0.1f;         // +0x54
    mfHeightDistanceVelocityRange = 25.0f;      // +0x58
}


// ----------------------------------------------------------------------------
// The class-scope tunables (DWARF BrnBehaviourAftertouchCrash.cpp:22..:38). Every value is read
// out of the image, not chosen:
//   * the eleven scalars are a contiguous .data run at 0x82CDA718, in declaration order -- each
//     one's ROLE is independently pinned by its reader in Update / CheckForPlayerCarBouncing
//     (quoted per line);
//   * the five VecFloats are .bss splats written at startup by the CRT thunks
//     0x82C494B8 .. 0x82C49558 (`lfs f0, <rodata>; stfs; lvlx; vspltw 0; stvx128`), which run in
//     declaration order; each role is again pinned by its reader.
// KF_CRASHBREAKER_SHAKE_MAGNITUDE and the two KF_CRASHBREAKER_BLEND_OUT_* have no reader in this
// build's Update (their slots sit between the ones Update reads); they are defined with the
// image's values because the DWARF declares them.
// ----------------------------------------------------------------------------
f32 BehaviourAftertouchCrash::KF_CAMERA_X_ROTATION_SPEED       = -0.05f;  // 0x82CDA718 (orbit yaw per stick x)
f32 BehaviourAftertouchCrash::KF_CAMERA_Y_ROTATION_SPEED       = 0.08f;   // 0x82CDA71C (height per stick y)
f32 BehaviourAftertouchCrash::KF_CAMERA_RESET_SPEED            = 0.99f;   // 0x82CDA720 (height tweak decay)
f32 BehaviourAftertouchCrash::KF_TIME_UNTIL_CAMERA_RESET       = 3.0f;    // 0x82CDA724
f32 BehaviourAftertouchCrash::KF_CAMERA_RESET_MIN_SPEED        = 3.0f;    // 0x82CDA728
f32 BehaviourAftertouchCrash::KF_CRASHBREAKER_SHAKE_MAGNITUDE  = 1.0f;    // 0x82CDA72C
f32 BehaviourAftertouchCrash::KF_BOUNCE_SHAKE_MAGNITUDE        = 0.3f;    // 0x82CDA730
f32 BehaviourAftertouchCrash::KF_MIN_SPEED_FOR_CAMERA_BOUNCE   = 2.3f;    // 0x82CDA734
f32 BehaviourAftertouchCrash::KF_CRASHBREAKER_BLEND_OUT_SIM_SPEED = 0.33f; // 0x82CDA738
f32 BehaviourAftertouchCrash::KF_RECIPROCAL_CRASHBREAKER_BLEND_OUT_SIM_SPEED_BLEND_TIME = 10.0f; // 0x82CDA73C
f32 BehaviourAftertouchCrash::KF_LOOK_DOWN_SCALE               = 0.6f;    // 0x82CDA740

::VecFloat BehaviourAftertouchCrash::KF_MIN_CAMERA_LOOK_TAN_SQ_ANGLE   = ::VecFloat(0.1f);  // 0x82FAA960 <- flt_82004014 (thunk 0x82C494B8)
::VecFloat BehaviourAftertouchCrash::KF_MAX_CAMERA_LOOK_TAN_SQ_ANGLE   = ::VecFloat(0.6f);  // 0x82FAA8F0 <- flt_82004D00 (thunk 0x82C494E0)
::VecFloat BehaviourAftertouchCrash::KF_SMOOTHING_FACTOR               = ::VecFloat(0.5f);  // 0x82FAA7F0 <- flt_82001DA0 (thunk 0x82C49508)
::VecFloat BehaviourAftertouchCrash::KF_SMOOTHING_STOP_DISTANCE_SQ     = ::VecFloat(25.0f); // 0x82FAA9C0 <- flt_82004FD8 (thunk 0x82C49530)
::VecFloat BehaviourAftertouchCrash::KF_MIN_CAMERA_MANUAL_HEIGHT_TWEAK = ::VecFloat(2.0f);  // 0x82FAA710 <- flt_82001D9C (thunk 0x82C49558)

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::Construct @0x822461F8 -- seed a freshly pooled instance.
//
//   li     r5, 0 / li r4, 0
//   addi   r3,  r6, 0x60      ; &mCollisionPolicy
//   stb    r5,  +0x008(r6)    ; \
//   stb    r5,  +0x009(r6)    ;  |
//   stb    r5,  +0x00A(r6)    ;  |- the base head: these seven stores ARE Behaviour::Construct,
//   stb    r5,  +0x00B(r6)    ;  |  inlined (meTimestepType, the five flag bytes and the debug
//   stb    r5,  +0x00C(r6)    ;  |  parameters name, all zero)
//   stw    r5,  +0x004(r6)    ;  |
//   stw    r5,  +0x010(r6)    ; /
//   bl     CollisionPolicyAttachedToVehicle::Construct   ; with r4 == 0
//   stb    r5,  +0x2A8(r6)    ; policy +0x248 mbAutoElevate         = false
//   stb    r9,  +0x2A9(r6)    ; policy +0x249 mbSmoothRadiusChanges = true   (r9 == 1)
//   stb    r9,  +0x2AC(r6)    ; policy +0x24C mbTestAgainstWorldOnly = true
//   stb    r9,  +0x2AD(r6)    ; policy +0x24D mbUseFrustrumResolver  = true
//   stb    r9,  +0x320(r6) / +0x321(r6)      ; mPositionLag: PositionLag::Construct (both flags)
//   std/stw/stw +0x330..    ; mRandom: Random::Construct -- the default seed 0xC87CD8C91AD0891B
//                             (lis/ori/insrdi @0x82246234..0x8224624C), index 0, slot 0 = 1.0f,
//                             seven AddRandomFloatToBuffer steps, then index = (index + 1) & 7
//   stfs   f0(0.0), +0x360..+0x36C(r6)       ; mShake: CameraShake::Construct
//   stfs   f0(0.0), +0x374..+0x380, +0x370   ; mImpactEffect: CameraImpactEffect::Construct
//   stvx128 v0,  r6, 0x2F0    ; mCameraPositionLastFrame = zero (v0 == vspltisw 0)
//   stb    r5,  +0x3C0(r6) .. stb r5, +0x3C4(r6)   ; the five flag bytes
//   stvx128 v13, r6, 0x3B0    ; mfManualHeightAdjustment = splat(0.0f)
//   stfs   f13, +0x3CC(r6)    ; mfBounceShakeMultiplier = 1.0f
//   stfs   f0,  +0x3D0(r6)    ; mfRollAngleRads     = 0.0f
//   stfs   f0,  +0x3D4(r6)    ; mfCloseupAmount0To1 = 0.0f
//
// The read-only constants were read out of the flat image, not guessed: f0 is 0.0f and f13 is
// 1.0f (big-endian 00000000 / 3f800000 at flt_82001CC0 / flt_82001C98).
//
// NOT written here, faithfully: mfDebugCrashCameraParam0to1 (Prepare seeds it) and mpParameters
// (SetParameters adopts it, and Prepare asserts it was adopted). mPositionLag's two carried
// vectors are not written either -- its first-frame flag makes its own Update seed them.
// ----------------------------------------------------------------------------
void BehaviourAftertouchCrash::Construct()
{
    Behaviour::Construct();

    // The embedded vehicle-attached policy, then the four authored flag overrides the console
    // applies to it immediately after its own Construct returns -- by named setter, not by
    // offset (the same shape the rotate-about-vehicle behaviour uses on the same four bools).
    mCollisionPolicy.Construct(false);                  // bl ..., r4 == 0
    mCollisionPolicy.SetAutoElevate(false);             // policy +0x248
    mCollisionPolicy.SetTestAgainstWorldOnly(true);     // policy +0x24C
    mCollisionPolicy.SetUseFrustrumResolver(true);      // policy +0x24D
    mCollisionPolicy.SetSmoothRadiusChanges(true);      // policy +0x249

    // The four rig sub-objects, each through its own (console-inlined) Construct.
    mPositionLag.Construct();                           // +0x320 / +0x321 = 1
    mRandom.Construct();                                // +0x330 .. +0x35F
    mShake.Construct();                                 // +0x360 .. +0x36C = 0
    mImpactEffect.Construct();                          // +0x370 .. +0x380 = 0

    mbManualCameraControl               = false;        // stb 0, +0x3C0
    mbWasFallingDownwards               = false;        // stb 0, +0x3C1
    mbDisableCollision                  = false;        // stb 0, +0x3C2
    mbIsTempDebugCrashCamera            = false;        // stb 0, +0x3C3
    mbIsRandomStartTempDebugCrashCamera = false;        // stb 0, +0x3C4
    mCameraPositionLastFrame.SetZero();                 // stvx128 of a zero vector
    mfManualHeightAdjustment = 0.0f;                        // stvx128 v13 (vspltw of 0.0f), +0x3B0
    mfBounceShakeMultiplier = 1.0f;                     // stfs +0x3CC
    mfRollAngleRads         = 0.0f;                     // stfs +0x3D0
    mfCloseupAmount0To1     = 0.0f;                     // stfs +0x3D4
}

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::Prepare
//   li     r11, 0
//   lwz    r10, +0x3D8(r31)   ; mpParameters
//   stb    r11, +0x008(r31)   ; SetNotPrepared()
//   cmplwi r10, 0
//   bne    ...                ; assert mpParameters != NULL
//   lwz    r11, +0x3D8(r31)
//   li     r3,  1             ; the return value: it cannot fail
//   lfs    f13, +0x48(r11)    ; mpParameters->mfMinimumBlendFactor
//   stfs   f13, +0x38C(r31)   ; mfBlendFactor
//   lfs    f13, +0x38(r11)    ; mpParameters->mfFastHeight
//   stfs   f13, +0x384(r31)   ; mfHeight
//   lfs    f13, +0x34(r11)    ; mpParameters->mfFastDistance
//   lfs    f0,  <rodata>      ; 0.5f
//   stfs   f13, +0x388(r31)   ; mfDistance
//   stfs   f0,  +0x3C8(r31)   ; mfDebugCrashCameraParam0to1
//
// The shared prepare/release info block is not read: this behaviour seeds entirely from its own
// adopted parameter block. Dropping the prepared latch here is the same first-frame idiom the
// road-runner and interpolate behaviours use -- Update re-seeds the rig on the frame after.
// ----------------------------------------------------------------------------
bool BehaviourAftertouchCrash::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    SetNotPrepared();                                       // stb 0, +0x08

    CGS_ASSERT_AT(mpParameters != 0,
        "mpParameters != NULL",
            CGS_ARTIST_FILE, 140 /* ARTIST 0x821FA8A0 */);


    mfBlendFactor = mpParameters->mfMinimumBlendFactor;     // +0x48 -> +0x38C
    mfHeight      = mpParameters->mfFastHeight;             // +0x38 -> +0x384
    mfDistance    = mpParameters->mfFastDistance;           // +0x34 -> +0x388

    // The authored midpoint the debug crash camera restarts from (a 0.5f in read-only data).
    mfDebugCrashCameraParam0to1 = 0.5f;                     // stfs +0x3C8

    return true;                                            // li r3, 1
}

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::Update, ARTIST 0x82228158 (DWARF .cpp:161, locals :165..:444; the statements follow the PS3
// line table). The camera sits behind the car's velocity (or the player's stick), at a height and distance blended by
// speed, and is blended toward a close-up while mfCloseupAmount0To1 is raised.
// ----------------------------------------------------------------------------
bool BehaviourAftertouchCrash::Update(Camera& lrCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 163);

    Matrix44Affine lPlayerTransform = lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform;
    Vector3        lPlayerVel       = lrSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity;
    Vector3        lNormalisedPlayerVel;
    f32            lfPlayerSpeed    = rw::math::vpu::NormalizeReturnMagnitude(lPlayerVel, lNormalisedPlayerVel);

    mPositionLag.Update(mpParameters->mLagParams, lrSharedInfo.mTimestep.Get(BrnDirector::Timestep::E_WORLD), lPlayerTransform);

    if (!IsPrepared())
    {
        if (mbIsTempDebugCrashCamera)
        {
            mImpactEffect.RegisterImpact(KF_BOUNCE_SHAKE_MAGNITUDE);

            if (mbIsRandomStartTempDebugCrashCamera)
            {
                mManualCameraDirection = rw::math::vpu::Matrix44AffineFromYRotationAngle(VecFloat(lrSharedInfo.mpRandom->RandomFloat())).GetZ();
            }
        }

        if (!rw::math::vpu::IsZero(lrSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity))
        {
            mDesiredWorldSpaceNormalizedVectorFromCar     = -lNormalisedPlayerVel;
            mDesiredWorldSpaceNormalizedVectorFromCar.Y() = rw::math::vpu::Abs(mDesiredWorldSpaceNormalizedVectorFromCar.Y());
            mWorldSpaceNormalizedVectorFromCar = mDesiredWorldSpaceNormalizedVectorFromCar;
        }
        else
        {
            mDesiredWorldSpaceNormalizedVectorFromCar = lPlayerTransform.GetZ();
            mWorldSpaceNormalizedVectorFromCar = mDesiredWorldSpaceNormalizedVectorFromCar;
        }

        mCrashPoint       = lPlayerTransform.Pos() + Vector3(0.0f, -1.0f, 0.0f);
        mCurrentTargetPos = mCrashPoint;

        mfTimeSinceLastDecision = mpParameters->mfTimeBetweenDecisions;
        SetPrepared();
    }

    bool lbManualCameraControl = rw::math::vpu::MagnitudeSquared(lrSharedInfo.mRotationController.GetRawStickVector()) > 0.01f;   // 0x82002138
    if (lbManualCameraControl)
    {
        if (!mbManualCameraControl)
        {
            mfTimeSinceLastManualControl = 0.0f;
            mManualCameraDirection       = -mWorldSpaceNormalizedVectorFromCar;
        }
    }
    else
    {
        mfTimeSinceLastManualControl += lrSharedInfo.mTimestep.Get(BrnDirector::Timestep::E_WORLD_NO_SLOMO);
    }

    if (mbManualCameraControl)
    {
        if (mfTimeSinceLastManualControl < KF_TIME_UNTIL_CAMERA_RESET
            || rw::math::vpu::MagnitudeSquared(lrSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity) < KF_CAMERA_RESET_MIN_SPEED)
        {
            lbManualCameraControl = true;
        }
    }

    if (mbIsRandomStartTempDebugCrashCamera)
    {
        lbManualCameraControl = true;
    }

    mbManualCameraControl = lbManualCameraControl;

    Vector3 lDesiredVector = lrSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity;

    if (lbManualCameraControl)
    {
        Matrix33 lmRotation = rw::math::vpu::Matrix33FromYRotationAngle(
            lrSharedInfo.mSphericalRotationController.GetRawStickVector().X() * KF_CAMERA_X_ROTATION_SPEED);
        mManualCameraDirection = rw::math::vpu::Mult(mManualCameraDirection, lmRotation);

        mfManualHeightAdjustment = rw::math::vpu::Clamp(
            mfManualHeightAdjustment + lrSharedInfo.mSphericalRotationController.GetRawStickVector().Y() * KF_CAMERA_Y_ROTATION_SPEED,
            -KF_MIN_CAMERA_MANUAL_HEIGHT_TWEAK, KF_MIN_CAMERA_MANUAL_HEIGHT_TWEAK);

        lDesiredVector = mManualCameraDirection;
    }
    else
    {
        mfManualHeightAdjustment *= KF_CAMERA_RESET_SPEED;
    }

    // The camera looks down between two slopes of the horizontal direction.
    {
        const VecFloat lfXPlusZSquared = lDesiredVector.X() * lDesiredVector.X() + lDesiredVector.Z() * lDesiredVector.Z();
        const VecFloat lfMinYSq        = KF_MIN_CAMERA_LOOK_TAN_SQ_ANGLE * lfXPlusZSquared;
        const VecFloat lfMaxYSq        = KF_MAX_CAMERA_LOOK_TAN_SQ_ANGLE * lfXPlusZSquared;
        VecFloat       lfYSquared      = lDesiredVector.Y() * lDesiredVector.Y();

        lfYSquared = rw::math::vpu::Clamp(lfYSquared, lfMinYSq, lfMaxYSq);
        lDesiredVector.SetY(rw::math::vpu::Sqrt(lfYSquared) * -KF_LOOK_DOWN_SCALE);
    }

    if (!rw::math::vpu::IsZero(lDesiredVector))
    {
        mDesiredWorldSpaceNormalizedVectorFromCar = -rw::math::vpu::Normalize(lDesiredVector);
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(mDesiredWorldSpaceNormalizedVectorFromCar),
                      "!IsZero(mDesiredWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 276);
    }

    if (mbIsTempDebugCrashCamera)
    {
        static f32 sfDeadzone       = 0.2f;   // 0x82CDAD3C
        static f32 sfAdjustmentRate = 1.0f;   // 0x82CDAD38

        f32 lfStickAdjustmentAmount = lrSharedInfo.mSphericalRotationController.GetRawStickVector().Y();
        if (rw::math::fpu::Abs(lfStickAdjustmentAmount) < sfDeadzone)
        {
            lfStickAdjustmentAmount = 0.0f;
        }

        mfDebugCrashCameraParam0to1 -= lrSharedInfo.mTimestep.Get(BrnDirector::Timestep::E_GAME) * lfStickAdjustmentAmount * sfAdjustmentRate;
        mfDebugCrashCameraParam0to1 = rw::math::fpu::Clamp(mfDebugCrashCameraParam0to1, 0.0f, 1.0f);

        mfHeight   += (((mpParameters->mfFastHeight - mpParameters->mfSlowHeight) * mfDebugCrashCameraParam0to1
                        + mpParameters->mfSlowHeight) - mfHeight) * mpParameters->mfHeightDistanceBlendFactor;
        mfDistance += (((mpParameters->mfFastDistance - mpParameters->mfSlowDistance) * mfDebugCrashCameraParam0to1
                        + mpParameters->mfSlowDistance) - mfDistance) * mpParameters->mfHeightDistanceBlendFactor;
    }
    else
    {
        f32 lfDelta = rw::math::fpu::Min(lfPlayerSpeed / mpParameters->mfHeightDistanceVelocityRange, 1.0f);

        mfHeight   += (((mpParameters->mfFastHeight - mpParameters->mfSlowHeight) * lfDelta
                        + mpParameters->mfSlowHeight) - mfHeight) * mpParameters->mfHeightDistanceBlendFactor;
        mfDistance += (((mpParameters->mfFastDistance - mpParameters->mfSlowDistance) * lfDelta
                        + mpParameters->mfSlowDistance) - mfDistance) * mpParameters->mfHeightDistanceBlendFactor;
    }

    f32 lfDesiredVectorLength = rw::math::vpu::Magnitude(lDesiredVector);
    if (!rw::math::vpu::IsSimilar(mWorldSpaceNormalizedVectorFromCar, mDesiredWorldSpaceNormalizedVectorFromCar))
    {
        f32 lfBlendFactor = mpParameters->mfManualBlendFactor;
        if (!lbManualCameraControl)
        {
            mfBlendFactor = lfDesiredVectorLength < 2.0f ? mpParameters->mfMinimumBlendFactor : mpParameters->mfMaximumBlendFactor;
        }
        mfBlendFactor += (lfBlendFactor - mfBlendFactor) * mpParameters->mfBlendFactorBlendFactor;

        VecFloat lT = mfBlendFactor;
        VecFloat lUnused;

        Matrix44Affine lFrom = Utils::CreateLookAt(lPlayerTransform.Pos(),
                                                   lPlayerTransform.Pos() + mWorldSpaceNormalizedVectorFromCar * mfDistance);
        Matrix44Affine lTo   = Utils::CreateLookAt(lPlayerTransform.Pos(),
                                                   lPlayerTransform.Pos() + mDesiredWorldSpaceNormalizedVectorFromCar * mfDistance);
        mWorldSpaceNormalizedVectorFromCar = rw::math::vpu::SLerp(lFrom, lTo, lT, lUnused).GetZ();

        if (rw::math::vpu::IsZero(mWorldSpaceNormalizedVectorFromCar))
        {
            mWorldSpaceNormalizedVectorFromCar = rw::math::vpu::GetVector3_ZAxis();
        }
        mWorldSpaceNormalizedVectorFromCar = rw::math::vpu::Normalize(mWorldSpaceNormalizedVectorFromCar);
    }

    CGS_ASSERT_AT(rw::math::vpu::IsValid(mWorldSpaceNormalizedVectorFromCar),
                  "IsValid(mWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 372);
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(mWorldSpaceNormalizedVectorFromCar),
                  "!IsZero(mWorldSpaceNormalizedVectorFromCar)", CGS_ARTIST_FILE, 373);
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(mfDistance), "!rw::math::fpu::IsZero(mfDistance)", CGS_ARTIST_FILE, 374);
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(mWorldSpaceNormalizedVectorFromCar * mfDistance),
                  "!IsZero(mWorldSpaceNormalizedVectorFromCar * mfDistance)", CGS_ARTIST_FILE, 375);

    Matrix44Affine lTransform;
    Vector3        lEyePosition = lPlayerTransform.Pos() + mWorldSpaceNormalizedVectorFromCar * mfDistance
                                + CgsCore::K_V3D_YAXIS * mfManualHeightAdjustment;

    lTransform = Utils::CreateLookAt(lEyePosition, lPlayerTransform.Pos());
    lTransform.Pos().Y() += mfHeight;
    lTransform = rw::math::vpu::Matrix44AffineFromXRotationAngle(mpParameters->mfPitch * rw::math::fpu::DEGREES_TO_RADIANS) * lTransform;

    // A small move is halved; a jump of more than KF_SMOOTHING_STOP_DISTANCE_SQ is taken whole.
    Vector3  lvFrameDisplacement = lTransform.Pos() - mCameraPositionLastFrame;
    VecFloat lfDistanceSquared   = rw::math::vpu::MagnitudeSquared(lvFrameDisplacement);
    if (lfDistanceSquared < KF_SMOOTHING_STOP_DISTANCE_SQ)
    {
        lTransform.SetW(mCameraPositionLastFrame + lvFrameDisplacement * KF_SMOOTHING_FACTOR);
    }
    mCameraPositionLastFrame = lTransform.Pos();

    mShake.Update(lTransform, mpParameters->mShakeParams, mRandom, lrSharedInfo.mTimestep.Get(BrnDirector::Timestep::E_WORLD), 1.0f);

    lrCamera.SetTransform(lTransform);
    lrCamera.ValidateTransformWithDebugInfo();

    if (CheckForPlayerCarBouncing(lrSharedInfo))
    {
        mImpactEffect.RegisterImpact(mfBounceShakeMultiplier * KF_BOUNCE_SHAKE_MAGNITUDE);
    }

    Utils::CameraImpactEffect::Parameters lImpactParams;
    lImpactParams.Construct();
    lImpactParams.mShakeParams.mfWobbleCenteringFactor = 1.0f;
    lImpactParams.mShakeParams.mfXYWobbleMagnitudeDegs = 3.0f;    // 0x82004270
    lImpactParams.mShakeParams.mfXYShakeMagnitudeDegs  = 0.0f;
    lImpactParams.mShakeParams.mfZShakeMagnitudeDegs   = 0.0f;
    lImpactParams.mfShakeDecayFactor    = 0.06f;   // 0x820047B8
    lImpactParams.mfShakeMagnitude      = 60.0f;   // 0x82004C6C
    lImpactParams.mfShakeFrequencyScale = 1.0f;
    mImpactEffect.Update(lrCamera, lImpactParams, *lrSharedInfo.mpRandom, lrSharedInfo.mTimestep.Get(BrnDirector::Timestep::E_WORLD));

    lrCamera.SetFOV(mpParameters->mfFOV);
    lrCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);

    Matrix44Affine lRoll = rw::math::vpu::Matrix44AffineFromZRotationAngle(VecFloat(mfRollAngleRads));
    lrCamera.SetTransform(lRoll * lrCamera.GetTransform());

    // The close-up: level with the car, two doubled units back along the held direction.
    {
        Vector3 lPosition;
        Vector3 lLookat = lPlayerTransform.Pos() - rw::math::vpu::GetVector3_YAxis() * rw::math::vpu::GetVecFloat_Half();
        Vector3 lOffset = GetWorldSpaceVectorFromCar();
        lOffset.Y() = rw::math::vpu::GetVecFloat_Zero();
        lPosition = lLookat + lOffset * rw::math::vpu::GetVecFloat_Two() * rw::math::vpu::GetVecFloat_Two();

        VecFloat       lUnused;
        Matrix44Affine lTransform = rw::math::vpu::SLerp(lrCamera.GetTransform(), Utils::CreateLookAt(lPosition, lLookat),
                                                         Utils::SineLerp(0.0f, 1.0f, mfCloseupAmount0To1), lUnused);
        lrCamera.SetTransform(lTransform);
        lrCamera.ValidateTransformWithDebugInfo();
    }

    return true;
}

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::CheckForPlayerCarBouncing @0x8220F340 (46 insns; DWARF .cpp:465)
//   0x8220F358  lvx128 v0, r4, 0x390 ; vspltw v0, v0, 1   ; splat(mLinearVelocity.y)
//   0x8220F37C  vcmpgefp. v13, v0, splat(0.0)            ; flt_82001CC0 -- a NaN fails it
//   0x8220F38C  beq -> 0x8220F3E8: stb 1, +0x3C1 ; return 0   (moving down: arm)
//   0x8220F390  lbz +0x3C1 ; beq -> return 0                 (not armed: nothing to report)
//   0x8220F3A0  stb 0, +0x3C1                                (disarm)
//   0x8220F3CC  vcmpgtfp. v0, v0, splat(flt_82CDA734)        ; KF_MIN_SPEED_FOR_CAMERA_BOUNCE
//   0x8220F3E0  li r3, 1 only when that holds
// ----------------------------------------------------------------------------
bool BehaviourAftertouchCrash::CheckForPlayerCarBouncing(const BehaviourSharedInfo& lrSharedInfo)
{
    // DWARF lCarVelocity (:467), then `VecFloatRef<Y> >= float` and `VecFloatRef<Y> > float`: the vector record
    // compares (vcmpgefp. / vcmpgtfp.) on the splatted lane (ARTIST 0x8220F358..0x8220F3CC).
    const Vector3 lCarVelocity = lrSharedInfo.mPlayerInfo.mRaceCarState.mLinearVelocity;

    if (lCarVelocity.Y() >= 0.0f)
    {
        if (mbWasFallingDownwards)
        {
            mbWasFallingDownwards = false;
            if (lCarVelocity.Y() > KF_MIN_SPEED_FOR_CAMERA_BOUNCE)
            {
                return true;
            }
        }
    }
    else
    {
        mbWasFallingDownwards = true;
    }

    return false;
}

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::GetCollisionPolicy
//   lbz    r11, +0x3C2(r3)    ; mbDisableCollision
//   addi   r3,  r3, 0x60      ; r3 = &this->mCollisionPolicy (the candidate return)
//   cmplwi r11, 0
//   beqlr                     ; flag clear -> return &mCollisionPolicy
//   li     r3, 0              ; flag set   -> return null
//   blr
//
// The `addi r3, r3, 0x60` is the derived-to-base adjustment folded into the return: on the
// console CollisionPolicyAttachedToVehicle's CollisionPolicy sub-object is at its own +0x00, so
// the policy's address and the interface pointer coincide. On the host the compiler emits
// whatever adjustment the real base sub-object needs; parity is by named member.
// ----------------------------------------------------------------------------
CollisionPolicy* BehaviourAftertouchCrash::GetCollisionPolicy()
{
    if (!mbDisableCollision)
    {
        return &mCollisionPolicy;
    }
    return 0;
}

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::SetupTweaker -- vtable slot 6, 0x821FAA70 (ICF-folded with
// BehaviourIceAnim::SetupTweaker): `mr r3, r4 ; b Tweaker::Construct` -- seed the supplied tweaker.
// ----------------------------------------------------------------------------
void BehaviourAftertouchCrash::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    lrTweaker.Construct();
}

// ----------------------------------------------------------------------------
// BehaviourAftertouchCrash::GetName -- returns the class's own literal.
// ----------------------------------------------------------------------------
const char* BehaviourAftertouchCrash::GetName() const
{
    return "BehaviourAftertouchCrash";
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
