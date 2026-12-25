// GameSource/Director/Camera/Behaviours/BehaviourRig.cpp
//
// BrnDirector::Camera::BehaviourRig -- the "rig" camera behaviour: a camera bolted to a car at an authored
// offset (a CameraRig preset), with an optional acceleration spring, orientation / position lag, a looker that can
// turn it toward a second car, and a depth-of-field band. The takedown look-back and the jump cutaway are rigs.
//
// [FX-DIRECTOR2 2026-09-25] RE-DERIVED FROM THE X360 IN FULL. Every body that stood here was a paraphrase:
// Parameters::Construct seeded invented tunings (a 0.05 acceleration factor, a 10..40 m DOF band, the spring on and
// the shake off, the shake's numbers in the orientation lag's fields, a zero rig block), Construct skipped half the
// members, and Update never composed the camera transform at all -- it looked up the cars and dropped the answers.
// The bodies below follow the console instruction for instruction; each banner carries the walk.
//
// Functions:
//   Parameters::Construct @0x821F9680   Construct @0x82242488   Prepare @0x821F9798   Update @0x822427C0
//   SetupTweaker @0x821F9870            GetName @0x821F99F0     GetCollisionPolicy @0x821FB588 (ICF-shared)
//   AttachToRaceCar / SetDetached       (DWARF BehaviourRig.cpp:415 / :429; the X360 inlines both, the PS3 keeps
//                                        them out of line @0x25054 / @0x15B40)
// The vtable (0x8200A5A0) also points slot 3 at 0x82C296C8 (`li r3, 1`, the base PostCollisionUpdate) and slot 4 at
// 0x8284CB38 (the empty base Release), so neither is overridden here.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BehaviourRig.cpp"
#include "GameSource/Director/Camera/Behaviours/BehaviourRig.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"
#include "GameSource/Director/Camera/BrnCameraState.h"                 // CameraState::E_FLAG_VALID
#include "GameSource/Director/Camera/BrnDepthOfField.h"                // DepthOfField::SetParams (the plane form)
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"         // Camera::VehicleInfo (the attached car, by value)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"              // Utils::CreateLookAt
#include "rw/math/vpu/matrix44affine_operation.h"                      // Mult / InverseOfMatrixWithOrthonormal3x3 / TransformVector
#include "rw/math/vpu/vector3_operation.h"                             // rw::math::vpu::Vector3 + / - / * and Mult
#include "rw/math/fpu/scalar_operation.h"                              // rw::math::fpu::IsZero / Clamp / Max

namespace BrnDirector
{
namespace Camera
{

namespace
{
    // BehaviourRig::Parameters::Construct @0x821F9680 -- the rig block's seed.
    // KF_DEFAULT_SHAKE_XY_MAGNITUDE_DEGS: the literal at its uses: no DWARF name, ARTIST loads the value from the shared literal pool, and one name could not be defined in several unity members (0x82004D00)
    // KF_DEFAULT_SHAKE_Z_MAGNITUDE_DEGS: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82001CC0)
    // KF_DEFAULT_SHAKE_XY_WOBBLE_DEGS: the literal at its uses: no DWARF name, ARTIST loads the value from the shared literal pool, and one name could not be defined in several unity members (0x820047BC)
    // KF_DEFAULT_SHAKE_WOBBLE_CENTERING: the literal at its uses: no DWARF name, ARTIST loads the value from the shared literal pool, and one name could not be defined in several unity members (0x820047C0)
    // KF_DEFAULT_SPRING_ACCEL_FACTOR: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82004A20)
    // KF_DEFAULT_SPRING_MASS: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82001C98)
    // KF_DEFAULT_SPRING_STIFFNESS: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82004D0C)
    // KF_DEFAULT_SPRING_DAMPENING: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x8200426C)
    // KF_DEFAULT_SPRING_MIN_STRETCH: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x820037C8)
    // KF_DEFAULT_SPRING_MAX_STRETCH: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82004D04)
    // KF_DEFAULT_DOF_NEAR: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82001CC0)
    // KF_DEFAULT_DOF_FAR: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82004D08)
    // KF_DEFAULT_DOF_BLUR_DEPTH: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82004A20)
    // KF_DEFAULT_DOF_INTENSITY: the literal at its uses (no DWARF name; ARTIST loads the value from the shared literal pool 0x82001CC0)

    // BehaviourRig::SetupTweaker @0x821F9870.
}

// ============================================================================
// BehaviourRig::Parameters::Construct @0x821F9680 (DWARF BehaviourRig.cpp:35)
//
// The console, store by store (a leaf; no call):
//     +0x00 = 2 (eBehaviourRig), +0x04 = 0 (the debug name)           Behaviour::Parameters::Construct + the tag
//     +0xD4 = 0.05, +0xD8 = 1                                         mOrientationLagParams.Construct (inlined)
//     +0xE0/+0xE4/+0xE8 = 1.0, +0xEC = 0.5                            mPositionLagParams.Construct (inlined)
//     +0x10..+0x4F <- 8 doublewords from 0x82CDA890                   mRigParams = ParamsFrontQuarterClose
//     +0x50..+0x5C = 0.6 / 0.0 / 1.15 / 0.11                          the shake block -- FOUR stores, one per field.
//                                                                     BehaviourBystanderCam's Construct shows this
//                                                                     compiler keeps the dead seed store when a
//                                                                     block is Constructed then re-tuned, so the
//                                                                     rig assigns them rather than calling
//                                                                     CameraShake::Parameters::Construct
//     +0xF0..+0x114                                                   the spring and DOF scalars (see the constants)
//     +0x118..+0x11C = 0, 1, 0, 0, 0                                  UseAccelSpring, UseShake, Reverse,
//                                                                     UseOrientationLag, UsePositionLag
// muVersion (+0x08) and mLookerParams (+0x60..+0xC3) are NOT touched. The PS3 build (0x1AB7C) calls the two lag
// Constructs out of line and names the rig preset.
// ============================================================================
void BehaviourRig::Parameters::Construct()
{
    Behaviour::Parameters::Construct();
    mType = eBehaviourRig;

    mOrientationLagParams.Construct();
    mPositionLagParams.Construct();

    mfSpringAccelFactor = 10.0f;
    mfSpringMass        = 1.0f;
    mfSpringStiffness   = 40.0f;
    mfSpringDampening   = 5.0f;
    mfSpringMinStretch  = -1.0f;
    mfSpringMaxStretch  = 1.5f;
    mfDOFNear           = 0.0f;
    mfDOFFar            = 2000.0f;
    mfDOFBlurDepth      = 10.0f;
    mfDOFIntensity      = 0.0f;

    mShakeParams.mfWobbleCenteringFactor = 0.11f;
    mShakeParams.mfZShakeMagnitudeDegs   = 0.0f;
    mShakeParams.mfXYWobbleMagnitudeDegs = 1.15f;
    mShakeParams.mfXYShakeMagnitudeDegs  = 0.6f;

    mRigParams          = Utils::CameraRig::ParamsFrontQuarterClose;
    mbUseOrientationLag = false;
    mbUsePositionLag    = false;
    mbUseAccelSpring    = false;
    mbUseShake          = true;
    mbReverse           = false;
}

// ============================================================================
// BehaviourRig::GetName @0x821F99F0
// ============================================================================
const char*
BehaviourRig::GetName() const
{
    return "BehaviourRig";
}

// ============================================================================
// BehaviourRig::Construct @0x82242488 (DWARF BehaviourRig.cpp:77) -- vtable slot 0
//
// One call (Spring1D::Construct) splits the console's stores into the part written before it and the part after
// it; the order of the calls below is the PS3 build's (0x1E7E4), which keeps every one of them out of line:
//   before the call   the base six stores (+0x04..+0x10); mShake +0x2B0..+0x2BC = 0.0; mLooker +0x3E4 = 0.0,
//                     +0x3F4 = 0.2, +0x400/+0x401/+0x402 = 1, +0x403 = 0; mRandom +0x410 -- the default seed
//                     0xC87CD8C91AD0891B, the 1.0f slot and seven more draws (CgsNumeric::Random::Construct)
//   bl Spring1D::Construct(+0x3C0)
//   after the call    mPositionLag +0x330/+0x331 = 1; mOrientationLag +0x300 = 0, +0x304 = 1; the whole inlined
//                     VisibilityCollisionPolicy::Construct over +0x20; `stb 1, 0x1C0` -- the policy's
//                     SetTestLookingAt(true), re-stored after its own Construct (as BehaviourFixedCam does);
//                     mLookingAtRef +0x45C = 0; mAttachedToRef +0x44C = 0, then SetToPlayer (+0x44C = 1, +0x440 = 0,
//                     +0x448 = 0, +0x444 = -1); the four latches = 0; then mpParameters = 0.
// mfLastMPH (+0x464) is NOT written: Update's first frame seeds it.
// ============================================================================
void
BehaviourRig::Construct()
{
    Behaviour::Construct();
    mShake.Construct();
    mLooker.Construct();
    mRandom.Construct();
    mAccelSpring.Construct();
    mPositionLag.Construct();
    mOrientationLag.Construct();
    mCollisionPolicy.Construct();
    mCollisionPolicy.SetTestLookingAt(true);
    mLookingAtRef.Construct();
    mAttachedToRef.Construct();
    mAttachedToRef.SetToPlayer();
    mbLookingLast = false;
    mbLooking     = false;
    mbDetached    = false;
    mbSnap        = false;
    mpParameters  = NULL;      // ARTIST 0x822427B0: the +0x460 store follows the latch stores (0x469 ...)
}

// ============================================================================
// BehaviourRig::Prepare @0x821F9798 (DWARF BehaviourRig.cpp:110) -- vtable slot 1
//     stb 0, 8(this)                                   mbIsPrepared = false (Update's first frame sets it)
//     assert "mAttachedToRef.HasBeenSet()"             (:115, lbz 0x44C)
//     assert "mpParameters != NULL"                    (:116)
//     Spring1D::Prepare(+0x3C0, 0.0, 0.0, mass, stiffness, dampening, min, max)   (f1..f7)
//     the inlined OrientationLag::SetParameters(&params->mOrientationLagParams): the store (+0x300), then ITS
//     own "mpParameters != NULL" (BrnOrientationLag.cpp:50)
//     return true
// [FX-DIRECTOR2 2026-09-25] the old body asserted the lag's parameters a second time, under this file's name.
// ============================================================================
bool
BehaviourRig::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    SetNotPrepared();

    CGS_ASSERT_AT(mAttachedToRef.IsValid(), "mAttachedToRef.HasBeenSet()", CGS_ARTIST_FILE, 115);     // :115
    CGS_ASSERT_AT(mpParameters != NULL, "mpParameters != NULL", CGS_ARTIST_FILE, 116);                // :116

    mAccelSpring.Prepare(0.0f, 0.0f,
                         mpParameters->mfSpringMass,
                         mpParameters->mfSpringStiffness,
                         mpParameters->mfSpringDampening,
                         mpParameters->mfSpringMinStretch,
                         mpParameters->mfSpringMaxStretch);

    mOrientationLag.SetParameters(&mpParameters->mOrientationLagParams);

    return true;
}

// ============================================================================
// BehaviourRig::SetupTweaker @0x821F9870 (DWARF BehaviourRig.cpp:366) -- vtable slot 6
//     Tweaker::Construct(lrTweaker) ; assert "mpParameters" (:372)
//     then four inlined AddMapping(name, &param, 0.05 (flt_820047C8), axis, E_MAP_NORMAL) -- each with only its
//     "lpfVariableToTweak != NULL" tripwire left (the rest fold on constants), writing the [0][axis] slot:
//       +0x14 "DOF Blur Near"  -> mfDOFNear       E_AXIS_LEFT_STICK_Y      (slot 1)
//       +0x3C "DOF Blur Far"   -> mfDOFFar        E_AXIS_RIGHT_STICK_Y     (slot 3)
//       +0x78 "DOF Blur Depth" -> mfDOFBlurDepth  E_AXIS_LOWER_TRIGGERS    (slot 6)
//       +0xA0 "DOF Intensity"  -> mfDOFIntensity  E_AXIS_BUTTONS_LEFT_RIGHT (slot 8)
// The tweaker edits the live parameter block, which is why it takes the address of the const block's fields.
// ============================================================================
void
BehaviourRig::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    lrTweaker.Construct();

    CGS_ASSERT_AT(mpParameters != NULL, "mpParameters", CGS_ARTIST_FILE, 372);                        // :372

    const f32   lfTranslationSpeed = 0.05f;   // 0x820047C8
    Parameters* lpParams           = const_cast<Parameters*>(mpParameters);
    lrTweaker.AddMapping("DOF Blur Near", &lpParams->mfDOFNear, lfTranslationSpeed,
                         Utils::Tweaker::E_AXIS_LEFT_STICK_Y, Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddMapping("DOF Blur Far", &lpParams->mfDOFFar, lfTranslationSpeed,
                         Utils::Tweaker::E_AXIS_RIGHT_STICK_Y, Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddMapping("DOF Blur Depth", &lpParams->mfDOFBlurDepth, lfTranslationSpeed,
                         Utils::Tweaker::E_AXIS_LOWER_TRIGGERS, Utils::Tweaker::E_MAP_NORMAL);
    lrTweaker.AddMapping("DOF Intensity", &lpParams->mfDOFIntensity, lfTranslationSpeed,
                         Utils::Tweaker::E_AXIS_BUTTONS_LEFT_RIGHT, Utils::Tweaker::E_MAP_NORMAL);
}

// ============================================================================
// BehaviourRig::GetCollisionPolicy @0x821FB588 -- `addi r3, r3, 0x20 ; blr` (ICF-shared with BehaviourFixedCam's).
// ============================================================================
CollisionPolicy*
BehaviourRig::GetCollisionPolicy()
{
    return &mCollisionPolicy;
}

// ============================================================================
// BehaviourRig::AttachToRaceCar (DWARF BehaviourRig.cpp:415; PS3 @0x25054) -- bind the rig to a race car and
// re-attach: the inlined VehicleRef::SetToRaceCar on mAttachedToRef (+0x440) with its index tripwire, then a
// tail call to SetDetached(false).
// ============================================================================
void
BehaviourRig::AttachToRaceCar(EActiveRaceCarIndex leIndex)
{
    mAttachedToRef.SetToRaceCar(leIndex);
    SetDetached(false);
}

// ============================================================================
// BehaviourRig::SetDetached (DWARF BehaviourRig.cpp:429; PS3 @0x15B40 `stb lbDetached, 1128(this)`). A detached rig
// keeps filming from where the car was (Update's mLastAttachedToTransform) instead of following it.
// ============================================================================
void
BehaviourRig::SetDetached(bool lbDetached)
{
    mbDetached = lbDetached;
}

// ============================================================================
// BehaviourRig::Update @0x822427C0 (DWARF BehaviourRig.cpp:134) -- vtable slot 2. The camera sits on the rig, the rig on the
// attached car: pushed by the acceleration spring, lagged, turned towards the looked-at car when there is one. With a tweaker
// attached the rig is rebuilt every frame and the two depth-of-field planes are drawn.
// ============================================================================
bool
BehaviourRig::Update(Camera& lCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != NULL, "mpParameters != NULL", CGS_ARTIST_FILE, 136);                // :136

    if (!HasFailed())
    {
        lCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);
    }

    VehicleInfo lVehicleInfo = mAttachedToRef.GetVehicle(lrSharedInfo);

    if (!IsPrepared())
    {
        AABBox lAABB = lVehicleInfo.mAABB;
        mRig.Construct(mpParameters->mRigParams, lAABB, mpParameters->mbReverse);
        mLastRigTransform        = mRig.GetRigTransform();
        mLastAttachedToTransform = lVehicleInfo.mRaceCarState.mTransform;
        mfLastMPH                = lVehicleInfo.mRaceCarState.mfSpeedMPH;

        if (IsTweakerAttached())
        {
            // Where the preset's target offset lands on the car.
            Matrix44Affine lAxis;
            lAxis.SetIdentity();
            lAxis.Pos() = rw::math::vpu::Mult(mpParameters->mRigParams.mOffsetFromTarget, lVehicleInfo.mAABB.mMax - lVehicleInfo.mAABB.mMin);
            lAxis       = lAxis * lVehicleInfo.mRaceCarState.mTransform;
            CgsDev::DebugInterface lDebug;
            lDebug.GetRender().DrawAxis(lAxis);

            const_cast<Parameters*>(mpParameters)->mRigParams.mfFOV = rw::math::fpu::Clamp(mpParameters->mRigParams.mfFOV, 5.0f, 120.0f);   // 0x8200426C, 0x82004A28
        }
        else
        {
            SetPrepared();
        }
    }

    f32 lfTimestep = lrSharedInfo.GetTimestep().Get(GetTimestepType());
    if (mpParameters->mbUseAccelSpring)
    {
        f32 lfAccel = rw::math::fpu::IsZero(lfTimestep) ? 0.0f : (lVehicleInfo.mRaceCarState.mfSpeedMPH - mfLastMPH) / lfTimestep;
        mAccelSpring.SetDesiredLength(-(mpParameters->mfSpringAccelFactor * lfAccel));
        mAccelSpring.Update(lfTimestep);
    }

    Matrix44Affine lAttachedToTransform;
    if (mbDetached)
    {
        lAttachedToTransform = mLastAttachedToTransform;
    }
    else
    {
        lAttachedToTransform = lVehicleInfo.mRaceCarState.mTransform;
        if (mpParameters->mbUseAccelSpring)
        {
            lAttachedToTransform.Pos() += lAttachedToTransform.At() * mAccelSpring.GetLength();
        }
        mLastAttachedToTransform = lAttachedToTransform;
    }

    if (mpParameters->mbUseOrientationLag)
    {
        mOrientationLag.Update(lfTimestep, lAttachedToTransform);
        lAttachedToTransform = mOrientationLag.GetTransform();
    }

    if (mpParameters->mbUsePositionLag)
    {
        mPositionLag.Update(mpParameters->mPositionLagParams, lfTimestep, lAttachedToTransform);
    }

    Matrix44Affine lRigMatrix;
    if (mbLooking)
    {
        // The looked-at car in the attached car's space.
        Matrix44Affine lInverseAttachedToTransform = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lAttachedToTransform);
        Matrix44Affine lLookingAt                  = mLookingAtRef.GetVehicle(lrSharedInfo).mRaceCarState.mTransform;
        lLookingAt = lLookingAt * lInverseAttachedToTransform;
        Vector3 lLookingAtVel = rw::math::vpu::TransformVector(mLookingAtRef.GetVehicle(lrSharedInfo).mRaceCarState.mLinearVelocity, lInverseAttachedToTransform);

        if (mbSnap && mbLooking != mbLookingLast)
        {
            Matrix44Affine lLookAt;
            lLookAt           = Utils::CreateLookAt(mLastRigTransform.Pos(), lLookingAt.Pos());
            mLastRigTransform = lLookAt;
        }
        else
        {
            lCamera.SetTransform(mLastRigTransform);
            mLooker.Update(lfTimestep, mRandom, mpParameters->mLookerParams, lCamera, lLookingAt, lLookingAtVel,
                           AABBox(rw::math::vpu::GetVector3_Zero(), rw::math::vpu::GetVector3_Zero()));
        }
        lRigMatrix = mLastRigTransform;
    }
    else
    {
        mLastRigTransform = mRig.GetRigTransform();
        lRigMatrix        = mLastRigTransform;
    }
    mbLookingLast = mbLooking;

    Matrix44Affine lTransform = lRigMatrix * lAttachedToTransform;
    lCamera.SetTransform(lTransform);
    lCamera.ValidateTransformWithDebugInfo();

    lCamera.SetFOV(mRig.GetFOV());

    if (IsTweakerAttached())
    {
        Parameters* lpParams = const_cast<Parameters*>(mpParameters);

        lpParams->mfDOFNear      = rw::math::fpu::Max(0.0f, mpParameters->mfDOFNear);
        lpParams->mfDOFFar       = rw::math::fpu::Max(mpParameters->mfDOFFar, mpParameters->mfDOFNear + 0.2f);    // 0x82004744
        lpParams->mfDOFBlurDepth = rw::math::fpu::Clamp(lpParams->mfDOFBlurDepth, 0.0f,
                                                        (mpParameters->mfDOFFar - mpParameters->mfDOFNear) * 0.5f - 0.05f);   // 0x820047C8
        lpParams->mfDOFIntensity = rw::math::fpu::Clamp(mpParameters->mfDOFIntensity, 0.0f, 1.0f);

        CgsDev::DebugInterface lDebug;
        f32       lfXScale = 8.0f;   // 0x82004C88
        f32       lfYScale = 8.0f;
        static u8 lu8Alpha = 7;      // 0x82CDAD6C

        lDebug.GetRender().DrawSolidQuad(
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFFar - lTransform.Right() * lfXScale + lTransform.Up() * lfYScale,
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFFar + lTransform.Right() * lfXScale + lTransform.Up() * lfYScale,
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFFar + lTransform.Right() * lfXScale - lTransform.Up() * lfYScale,
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFFar - lTransform.Right() * lfXScale - lTransform.Up() * lfYScale,
            rw::RGBA(0, 0, 255, lu8Alpha));
        lDebug.GetRender().DrawSolidQuad(
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFNear - lTransform.Right() * lfXScale + lTransform.Up() * lfYScale,
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFNear + lTransform.Right() * lfXScale + lTransform.Up() * lfYScale,
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFNear + lTransform.Right() * lfXScale - lTransform.Up() * lfYScale,
            lTransform.Pos() + lTransform.At() * mpParameters->mfDOFNear - lTransform.Right() * lfXScale - lTransform.Up() * lfYScale,
            rw::RGBA(255, 0, 0, lu8Alpha));
    }

    lCamera.GetDepthOfField().SetParams(mpParameters->mfDOFNear, mpParameters->mfDOFFar,
                                        mpParameters->mfDOFBlurDepth, mpParameters->mfDOFIntensity);

    if (mLookingAtRef.IsValid())
    {
        mCollisionPolicy.SetTarget(mLookingAtRef.GetTransform(lrSharedInfo), mLookingAtRef.GetVehicle(lrSharedInfo).mAABB,
                                   mLookingAtRef.GetVehicle(lrSharedInfo).mRaceCarState.mEntityId);
    }
    else
    {
        mCollisionPolicy.SetTarget(mAttachedToRef.GetTransform(lrSharedInfo), mAttachedToRef.GetVehicle(lrSharedInfo).mAABB,
                                   mAttachedToRef.GetVehicle(lrSharedInfo).mRaceCarState.mEntityId);
    }

    if (!HasFailed() && mCollisionPolicy.IsVisibilityInterrupted())
    {
        SetCantSwitchToMeNow(lCamera, ValidityAccount::E_NOCUTTO_SUBJECT_LEFT_FRAME);
    }

    mfLastMPH = lVehicleInfo.mRaceCarState.mfSpeedMPH;
    return true;
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
