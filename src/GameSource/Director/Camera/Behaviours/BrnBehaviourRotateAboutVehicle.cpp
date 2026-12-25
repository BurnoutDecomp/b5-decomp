// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourRotateAboutVehicle.cpp
//
// Compilation home for the whole BrnDirector::Camera::BehaviourRotateAboutVehicle slice:
//   * GetCollisionPolicy  @0x821FB410  (inline in the header; anchored out-of-line below)
//   * GetName             @0x821FB488  (inline in the header)
//   * SetParameters       @0x821F55B8  (inline in the header -- its assert cites the .h)
//   * Parameters::Construct @0x821FB300 (inline in the header)
//   * Construct           @0x8222BEC0  (BODIED HERE, completed 2026-08-01)
//   * Update              @0x822493C0  (BODIED HERE, 2026-08-01 -- 995 asm lines)
//   * BecomeSimilarTo     @0x8224A350  (BODIED HERE, 2026-08-01)
// Three DWARF virtuals (Prepare / GetParameters / SetupTweaker) are absent from the X360
// export and are therefore NOT declared -- see the ⛔⛔ block in the header.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourRotateAboutVehicle.cpp"
#define CGS_ARTIST_FILE_BRNBEHAVIOURROTATEABOUTVEHICLE_H "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourRotateAboutVehicle.h"
#include <cmath>                                 // sqrtf / sinf / cosf / fabsf
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameSource/Director/Camera/Behaviours/BrnBehaviourRotateAboutVehicle.h"
#include "GameSource/Director/Camera/Camera.h"   // Camera::mTransform / mfFOV / RequestMotionBlur / SetFOV
#include "GameSource/Director/Camera/Utils/CameraUtils.h"  // CreateLookAt / CreateAdjustedLookAt /
                                                           //   GetSizeOnScreen / GetFOVDegsToFitObjectToScreenSize
#include "GameSource/Director/Utils/BrnDirectorTimestep.h"  // Timestep::E_GAME
#include "rw/math/vpu/matrix44affine_operation.h"           // TransformVector / TransformPoint / Mult / SLerp
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"  // NewtonRaphsonReciprocal3
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"  // Matrix33FromXRotationAngle / Y, Mult(Vector3, Matrix33)
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44affine_operation_inline.h"  // IsSimilar(Matrix44Affine)

namespace BrnDirector
{
namespace Camera
{
// DWARF defines BehaviourRotateAboutVehicle::Parameters::Construct in the .cpp (not the header) and ARTIST keeps a standalone copy.
void BehaviourRotateAboutVehicle::Parameters::Construct()
{
    // `stw 0x12, 0(r8)` / `stw 0, 4(r8)` -- the Behaviour::Parameters head. 18 is
    // eBehaviourRotateAboutVehicle, the tag SetParameters' tripwire compares.
    mfShakeBlending0to1 = 0.0f;  // 0x821FB328
    Behaviour::Parameters::Construct();
    mType = 18u;

    // ---- CameraShake::Parameters::Construct(this + 0x6C), inlined by the console --
    // The compiler emitted the sub-block's four defaults and this function's three
    // overrides interleaved (0x821FB328..0x821FB370); the overrides win because they
    // are the later store to each address -- +0x6C is written 0.06 then 0.0, +0x74
    // 1.15 then 1.0, +0x78 0.11 then 0.25.
    mShakeParams.Construct();
    mShakeParams.mfXYShakeMagnitudeDegs  = 0.0f;   // stfs 0.0  @0x6C  (default 0.06)
    mShakeParams.mfWobbleCenteringFactor = 0.25f;  // stfs 0.25 @0x78  (default 0.11)
    mShakeParams.mfXYWobbleMagnitudeDegs = 1.0f;   // stfs 1.0  @0x74  (default 1.15)
    //   mfZShakeMagnitudeDegs is left at the sub-block's own 0.0 (`stfs 0.0 @0x70`).

    // ---- Looker::Parameters::Construct(this + 8), a real `bl` @0x821FB374 ---------
    mLookerParams.Construct();

    // ---- then thirteen re-tunes, @0x821FB37C..0x821FB3E0 -------------------------
    // (displacements are off the OUTER block; subtract 8 for the Looker-local offset)
    mLookerParams.mfTargetSubjectXSize             = 1.0f;   // +0x18 -> Looker +0x10
    mLookerParams.mfTargetSubjectYSize             = 1.0f;   // +0x1C -> +0x14
    mLookerParams.mfTargetSubjectXScreenOffset     = 0.0f;   // +0x20 -> +0x18
    mLookerParams.mfTargetSubjectYScreenOffset     = 0.0f;   // +0x24 -> +0x1C
    mLookerParams.mfTrackingTolerance              = 0.1f;   // +0x28 -> +0x20
    mLookerParams.mfTrackingSpeed                  = 0.9f;   // +0x2C -> +0x24
    mLookerParams.mfMinFOVVelocity                 = 60.0f;  // +0x34 -> +0x2C
    mLookerParams.mfMaxFOVVelocity                 = 130.0f; // +0x38 -> +0x30
    mLookerParams.mfToleranceForDistanceFromIdeal  = 10.0f;  // +0x44 -> +0x3C
    mLookerParams.mfToleranceForDistanceFromTarget = 0.1f;   // +0x48 -> +0x40
    mLookerParams.mfOvershootFactor                = 1.05f;  // +0x4C -> +0x44
    mLookerParams.mbUseZoom                        = true;   // +0x67 -> +0x5F (stb 1)
    mLookerParams.meZoomType =
        Utils::Looker::Parameters::E_ZOOM_SCREEN_REGION;     // +0x68 -> +0x60 (stw 2)

}


// ----------------------------------------------------------------------------
// The six file-scope constants the DWARF names for this .cpp
// (BrnBehaviourRotateAboutVehicle.cpp:21..:32). Their VALUES are read out of the X360 .data
// block at 0x82CDA768..0x82CDA780, whose ADDRESS ORDER matches the DWARF's SOURCE-LINE ORDER
// one for one -- seven consecutive words, seven consecutive declarations. Every one is
// loaded by address somewhere in this TU's asm except KF_BLUR_SCALE (see its note).
// ----------------------------------------------------------------------------

// 0x82CDA768. The "close enough" band for the frame-to-frame hold at the end of Update: when
// both the transform and the FOV move by less than this, last frame's values are re-published
// instead. KVF_ (the DWARF's companion at cpp:22) is its VecFloat splat, lazily built into
// .bss @0x82FAA6E0 -- the same value, used for the per-lane vector compare.
// DWARF :21 / :22: `float32_t KF_GENEROUS_EPSILON` (not const: Update reads it from .data) and `VecFloat
// KVF_GENEROUS_EPSILON`, whose _cinit initializer (slot 0x82CD01D4, thunk 0x82C49708: `lvewx` of 0x82CDA768,
// `vspltw`, `stvx128` into 0x82FAA6E0) splats the float straight from its .data cell.
namespace
{
f32 KF_GENEROUS_EPSILON      = 0.0015f;
::VecFloat KVF_GENEROUS_EPSILON(KF_GENEROUS_EPSILON);
}

// 0x82CDA76C / 0x82CDA770. The pitch band handed to the free-look controller. NOTE THE SIGN:
// the minimum is -1 deg, i.e. the orbit is allowed barely below the car's horizontal.
f32 KF_MIN_PITCH             = -1.0f;
f32 KF_MAX_PITCH             = 40.0f;

// 0x82CDA774 / 0x82CDA778. The FOV eases toward the fitted value by these fractions -- once
// before the screen-offset adjust and once after. Identical values, two named constants.
f32 KF_PRE_ADJUST_BLEND_RATE  = 0.1f;
f32 KF_POST_ADJUST_BLEND_RATE = 0.1f;

// 0x82CDA77C. ⚠️ THE ONE CONSTANT WHOSE USE IS INFERRED, NOT READ. It has ZERO addressed
// readers anywhere in the X360 image; the two motion-blur amounts Update requests are loaded
// from the generic 1.0f literal pool entry (flt_82001C98) instead, because the compiler
// folded this file-scope const to its value. The attribution rests on three things: the
// DWARF places it in THIS file between KF_POST_ADJUST_BLEND_RATE and KF_STEP_BACK_DISTANCE
// (so it is at 0x82CDA77C), its value is exactly the amount requested, and a "blur scale" has
// no other candidate use in this behaviour. Using the name here is value-identical either way.
f32 KF_BLUR_SCALE            = 1.0f;

// 0x82CDA780. How far past the car's bounding ellipsoid the eye is pushed -- as a MULTIPLE of
// the current car-to-eye offset, not a distance in metres (see Update's banner). With the eye
// seated on the ellipsoid, this is what turns a ~1-2.5 m half-extent into a sane orbit radius.
f32 KF_STEP_BACK_DISTANCE    = 4.0f;

// Out-of-line anchor: forces the +0x50 accessor to be emitted in this TU.
// ⭐ RENAMED 2026-08-01: the accessor is GetCollisionPolicy(), and the "unrecoverable opaque
// sub-object" it returned is the embedded CollisionPolicyAttachedToVehicle -- pinned by
// BehaviourRotateAboutVehicle::Construct @0x8222BEDC, which calls that policy's Construct on
// this+0x50. See the header.
CollisionPolicyAttachedToVehicle*
BehaviourRotateAboutVehicle_GetCollisionPolicyAnchor(BehaviourRotateAboutVehicle& lrBehaviour)
{
    return lrBehaviour.GetCollisionPolicy();   // addi r3, r3, 0x50 ; blr
}

// ============================================================================
// BehaviourRotateAboutVehicle::Construct @0x8222BEC0   (113 asm lines -- vtable slot 0)
//
// Seed the whole rig. BehaviourManager::BehaviourHelper::Prepare dispatches this on every
// freshly pooled behaviour, so it runs exactly once per allocation, on memory the pool's
// `new (slot) T()` has already value-initialised to zero.
//
// ⭐ COMPLETED 2026-08-01 (orbit-camera wave). The previous version stopped after the
// collision policy, the rotation controller, the vehicle ref and the orbit direction, behind
// a FLAG that said the rest of the block's field NAMES were unrecovered. They are all
// recovered now (see the header): the four post-Construct policy flag re-tunes, the Looker
// seed and the identity shake transform are the rest of this function.
//
// ---- asm walk (r31 = this, r30 = 0, f31 = 0.0f) ----------------------------
//   0x8222BEE0..0x8222BEF8  the six Behaviour base stores (== Behaviour::Construct, inlined)
//   0x8222BEDC/BEFC         addi r3, r31, 0x50 ; li r4, 0 ; bl CollisionPolicyAttachedToVehicle
//                             ::Construct                       -- mbDoVehicleCollision = false
//   0x8222BF14..0x8222BF54  stb 0,+0x298 / stb 1,+0x299 / stb 1,+0x29C / stb 1,+0x29D
//                             -- policy +0x248/+0x249/+0x24C/+0x24D, i.e. the four flag setters
//   0x8222BF5C..0x8222BF64  the +0x2A0 VehicleRef seeded to THE PLAYER CAR (0 / -1 / 0 / 1)
//   0x8222BF68..0x8222BF90  the ten mRotationController stores (== that class's own Construct)
//   0x8222BF98..0x8222BFAC  the six mLooker stores (== Utils::Looker::Construct, inlined)
//   0x8222BFCC/0x8222C04C   XMMatrixRotationY(-pi/2 * 0.5 * 0.5) -> its zAxis row into +0x360
//   0x8222BFD4..0x8222C070  an identity Matrix44Affine built on the stack and stored to +0x2E0
//   0x8222C074              stw 0, 0x374(r31)                    -- mpParameters = NULL
//
// ⚠️ THE ANGLE IS BUILT AT RUNTIME, NOT FOLDED: `vcfsx 0.5` twice against flt_82005560
//   (-1.5707964 == -pi/2), i.e. -pi/2 * 0.5 * 0.5 == -pi/8 == -22.5 degs. The old version
//   short-circuited this to the two literals its zAxis row produces (-0.38268343, 0,
//   0.92387953); the multiply chain is written out here because that is what the console does
//   and because the seed then reads better as what it is -- a 22.5-degree offset from the
//   car's own forward.
// ⚠️ mShake (+0x2D0) and mLastTransform (+0x320) are NOT written by Construct. That is
//   deliberate, not a gap: no store in the 113 lines lands in either range. The pool's
//   placement-new has already zeroed both, which for mShake is exactly what
//   CameraShake::Construct writes, and mLastTransform is latched by Update's own first frame.
// ============================================================================
void BehaviourRotateAboutVehicle::Construct()
{
    // The six base stores the console emits inline at the head.
    Behaviour::Construct();

    // `addi r3, r31, 0x50 ; li r4, 0` -- the embedded policy, with vehicle collision OFF.
    mCollisionPolicy.Construct(false);

    // stb 0, 0x298 / stb 1, 0x29C / stb 1, 0x29D / stb 1, 0x299 (policy +0x248..+0x24D): the orbit neither elevates
    // over the car nor lets its radius snap.
    mCollisionPolicy.SetTestAgainstWorldOnly(true);
    mCollisionPolicy.SetUseFrustrumResolver(true);
    mCollisionPolicy.SetSmoothRadiusChanges(true);
    mCollisionPolicy.SetAutoElevate(false);

    mAttachedTo.Construct();
    mAttachedTo.SetToPlayer();                        // +0x2AC = 1, +0x2A0 = 0, +0x2A8 = 0, +0x2A4 = -1

    mRotationController.Construct();
    mLooker.Construct();

    // The un-rotated orbit seed: 22.5 degrees off the car's forward, the "at" row of a Y rotation.
    const VecFloat lDefaultOffsetAngle = rw::math::vpu::GetVecFloat_Half() * -rw::math::fpu::HALF_PI
                                       * rw::math::vpu::GetVecFloat_Half();                                   // DWARF :102
    mNormalisedOffsetDir = Vector3(::XMMatrixRotationY(static_cast<f32>(lDefaultOffsetAngle)).r[2]);

    mLastShakeTransform.SetIdentity();

    mpParameters = 0;
}

// ============================================================================
// BehaviourRotateAboutVehicle::Update @0x822493C0 (DWARF .cpp:134) -- vtable slot 2. The eye orbits the car on the free-look
// controller's angles: on the box's ellipsoid, then stepped back, aimed at the car with the field of view fitted to it, and
// shaken. A change under KF_GENEROUS_EPSILON is dropped.
// ============================================================================
bool BehaviourRotateAboutVehicle::Update(Camera& lCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    CGS_ASSERT_AT(mpParameters != 0, "mpParameters != NULL", CGS_ARTIST_FILE, 136);

    if (!HasFailed())
    {
        lCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);
    }

    mRotationController.Update(lrSharedInfo.GetTimestep().Get(BrnDirector::Timestep::E_GAME), lrSharedInfo.mSphericalRotationController.GetRawStickVector(),
                               false, true, KF_MIN_PITCH, KF_MAX_PITCH);

    static const VecFloat kRootThree = rw::math::vpu::Sqrt(rw::math::vpu::GetVecFloat_Two() + rw::math::vpu::GetVecFloat_One());   // 0x82FAAD60

    Vector3 lAngles(mRotationController.GetPitchRotationAngleRads(), mRotationController.GetYawRotationAngleRads(), 0.0f);
    Vector3 lRotatedOffset;
    lRotatedOffset = rw::math::vpu::GetVector3_ZAxis() * -kRootThree;
    lRotatedOffset = rw::math::vpu::Mult(lRotatedOffset, rw::math::vpu::Matrix33FromXRotationAngle(lAngles.X()));
    lRotatedOffset = rw::math::vpu::Mult(lRotatedOffset, rw::math::vpu::Matrix33FromYRotationAngle(lAngles.Y()));
    lRotatedOffset = rw::math::vpu::TransformVector(lRotatedOffset, Utils::CreateLookAt(mNormalisedOffsetDir, rw::math::vpu::GetVector3_Zero()));

    // On the ellipsoid of the car's box in that direction.
    Vector3 lDimensions = mAttachedTo.GetVehicle(lrSharedInfo).mRaceCarState.mHalfExtent;
    Vector3 lRotatedAndScaledOffset;
    lRotatedAndScaledOffset = rw::math::vpu::Mult(rw::math::vpu::Normalize(rw::math::vpu::Mult(lRotatedOffset, CgsNumeric::NewtonRaphsonReciprocal3(lDimensions))), lDimensions);

    Vector3       lEyePos       = rw::math::vpu::TransformPoint(lRotatedAndScaledOffset, mAttachedTo.GetTransform(lrSharedInfo));
    const Vector3 lMovedBackPos = lEyePos - (mAttachedTo.GetTransform(lrSharedInfo).Pos() - lEyePos) * KF_STEP_BACK_DISTANCE;
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lMovedBackPos), "IsValid(lMovedBackPos)", CGS_ARTIST_FILE, 171);
    lCamera.mTransform.Pos() = lMovedBackPos;

    const Matrix44Affine lLookAtCarTransform = Utils::CreateLookAt(lMovedBackPos, mAttachedTo.GetTransform(lrSharedInfo).Pos());
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lLookAtCarTransform), "IsValid(lLookAtCarTransform)", CGS_ARTIST_FILE, 183);
    lCamera.SetTransform(lLookAtCarTransform);
    lCamera.ValidateTransformWithDebugInfo();

    // The field of view that fits the car, before and after the authored offset moves it off the centre.
    Vector2 lScreenSize;
    lScreenSize = Utils::GetSizeOnScreen(lCamera.GetTransform(), lCamera.GetFOV(), lCamera.GetAspectRatio(),
                                         mAttachedTo.GetTransform(lrSharedInfo), mAttachedTo.GetVehicle(lrSharedInfo).mAABB);
    f32 lfDesiredFOV;
    lfDesiredFOV = Utils::GetFOVDegsToFitObjectToScreenSize(lCamera.GetFOV(), lScreenSize,
                                                            Vector2(mpParameters->mLookerParams.mfTargetSubjectXSize, mpParameters->mLookerParams.mfTargetSubjectYSize));
    lCamera.SetFOV(rw::math::fpu::Lerp<f32>(lCamera.GetFOV(), lfDesiredFOV, KF_PRE_ADJUST_BLEND_RATE));

    const Matrix44Affine lAdjustedLookAt = Utils::CreateAdjustedLookAt(lCamera.GetTransform(), lCamera.GetFOV(), lCamera.GetAspectRatio(),
                                                                       Vector2(mpParameters->mLookerParams.mfTargetSubjectXScreenOffset, mpParameters->mLookerParams.mfTargetSubjectYScreenOffset));
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lAdjustedLookAt), "IsValid(lAdjustedLookAt)", CGS_ARTIST_FILE, 201);
    lCamera.SetTransform(lAdjustedLookAt);
    lCamera.ValidateTransformWithDebugInfo();

    lScreenSize = Utils::GetSizeOnScreen(lCamera.GetTransform(), lCamera.GetFOV(), lCamera.GetAspectRatio(),
                                         mAttachedTo.GetTransform(lrSharedInfo), mAttachedTo.GetVehicle(lrSharedInfo).mAABB);
    lfDesiredFOV = Utils::GetFOVDegsToFitObjectToScreenSize(lCamera.GetFOV(), lScreenSize,
                                                            Vector2(mpParameters->mLookerParams.mfTargetSubjectXSize, mpParameters->mLookerParams.mfTargetSubjectYSize));
    lCamera.SetFOV(rw::math::fpu::Lerp<f32>(lCamera.GetFOV(), lfDesiredFOV, KF_POST_ADJUST_BLEND_RATE));
    lCamera.SetFOV(rw::math::fpu::Clamp(lCamera.GetFOV(), 10.0f, 85.0f));   // 0x82004A20, 0x8200A038

    lCamera.GetEffects().mMotionBlurData.Set(true, true, 1.0f, 1.0f);

    Matrix44Affine lNewShakeTransform = rw::math::vpu::GetMatrix44Affine_Identity();
    f32            lfTimestep         = lrSharedInfo.GetTimestep().Get(GetTimestepType());
    mShake.Update(lNewShakeTransform, mpParameters->mShakeParams, *lrSharedInfo.mpRandom, lfTimestep, 1.0f);
    VecFloat lUnused;
    mLastShakeTransform = rw::math::vpu::SLerp(mLastShakeTransform, lNewShakeTransform, mpParameters->mfShakeBlending0to1, lUnused);

    const Matrix44Affine lShakenCamera = mLastShakeTransform * lCamera.GetTransform();
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lShakenCamera), "IsValid(lShakenCamera)", CGS_ARTIST_FILE, 234);
    lCamera.SetTransform(lShakenCamera);
    lCamera.ValidateTransformWithDebugInfo();

    if (!IsPrepared())
    {
        mLastTransform = lCamera.GetTransform();
        mfLastFOV      = lCamera.GetFOV();
        SetPrepared();
    }

    if (rw::math::fpu::IsSimilar(mfLastFOV, lCamera.GetFOV(), KF_GENEROUS_EPSILON))
    {
        lCamera.SetFOV(mfLastFOV);
    }
    if (rw::math::vpu::IsSimilar(mLastTransform, lCamera.GetTransform(), KVF_GENEROUS_EPSILON))
    {
        lCamera.SetTransform(mLastTransform);
        lCamera.ValidateTransformWithDebugInfo();
    }

    mfLastFOV      = lCamera.GetFOV();
    mLastTransform = lCamera.GetTransform();

    return true;
}

// ============================================================================
// BehaviourRotateAboutVehicle::BecomeSimilarTo @0x8224A350   (116 asm lines)
//
// Re-seat the orbit-about-car camera so that it picks up where ANOTHER behaviour's camera
// currently is: take that camera's world position, express it in the anchored car's local
// frame, flatten it onto the car's horizontal plane, and adopt that as the orbit direction.
// Then wipe the free-look rotation state so the re-seated orbit starts un-rotated.
// This is the call the junkyard / car-select states make every frame while an ICE movie is
// driving the shot, so that the later interpolation ONTO the car has no discontinuity
// (BrnArbStateCarSelect::Update @0x8226F5D0, four PC call sites).
//
// ---- asm walk (r31 = this, r30 = the source camera) ------------------------
//   0x8224A370  addi r3, r31, 0x2A0 ; bl VehicleRef::Get      -> r3 = the VehicleInfo
//   0x8224A37C  addi r11, r3, 0x1F0                            -> &mRaceCarState.mTransform
//   0x8224A38C  lvx128 v0, r30, 0x30    the SOURCE CAMERA's mTransform.wAxis (its position)
//   0x8224A39C  lvx128 v11, r11, 0      \
//   0x8224A3A8  lvx128 v10, r11, 0x10    | the vehicle's world basis + position
//   0x8224A3B0  lvx128 v12, r11, 0x20    |
//   0x8224A390  lvx128  v9, r11, 0x30   /
//   0x8224A3A4  vsubfp v0, v13, v9                             -> -vehiclePos  (v13 == 0)
//   0x8224A3B4..0x8224A3D8   SIX vmrghw/vmrglw == the 4x4 (really 3x3) TRANSPOSE:
//                            v12 = {x.x, y.x, z.x, 0}   (column 0)
//                            v9  = {x.y, y.y, z.y, 0}   (column 1)
//                            v10 = {x.z, y.z, z.z, 0}   (column 2)
//   0x8224A3E8..0x8224A3F0   v0 = col2*(-pos).z + col1*(-pos).y + col0*(-pos).x
//   0x8224A3F8..0x8224A404   v0 += col0*cam.x + col1*cam.y + col2*cam.z
//                            => v0 = {dot(cam-pos, xAxis), dot(.., yAxis), dot(.., zAxis)}
//   0x8224A410..0x8224A41C   vperm(mask @0x82CDA350) + vrlimi128 lane 2 == the standard rw
//                            `Vector3(x, y, z)` construction codegen: Vector3(local.x, 0, local.z)
//   0x8224A420..0x8224A450   vmsum3fp128 dot3 + vrsqrtefp + TWO Newton-Raphson refinements,
//                            then v11 = flat * rsqrt(|flat|^2)   -- the NORMALISE
//   0x8224A454..0x8224A4A4   three `vcmpeqfp. vN,vN,vN` self-compares on lanes 0/1/2 of the
//                            NORMALISED vector, short-circuiting to false on the first NaN
//   0x8224A4B8  stvx128 v12, r31, 0x360     <-- stores v12, the UN-normalised flat vector
//   0x8224A4C4  else: mNormalisedOffsetDir = *(Vector3*)0x82181520 == (0, 0, 1, 0)
//   0x8224A4D8..0x8224A508  the ten-store reset of mRotationController (see the header)
//
// ⚠️⚠️ SHIPPED-CONSOLE QUIRK, REPRODUCED VERBATIM -- READ BEFORE "FIXING" THIS.
//   The console computes the normalised direction into v11, validates THAT, and then stores
//   v12 -- the UN-normalised flattened offset, whose length is the current orbit RADIUS (tens
//   of metres). The value it falls back to when the test fails is the exact unit vector
//   (0, 0, 1), and Construct @0x8222C04C seeds this same member from XMMatrixRotationY's
//   at-row, which is also unit. So the two "authored" seeds are unit and the re-seat path's is
//   not: the normalise result is computed, tested, and then discarded. This is a real defect in
//   the shipped X360 code, not a transcription gap -- v12 is provably untouched between the
//   `vmulfp128 v11, v12, v0` that produces the normalised copy and the `stvx128 v12` that
//   stores the raw one.
//   IT IS BENIGN TODAY, which is why it shipped: the ONLY consumer is Update @0x822495E0,
//   which passes mNormalisedOffsetDir to Utils::CreateLookAt as the eye against a zero target and
//   then reads back only rows 0..2 of the result (the ROTATION). CreateLookAt normalises
//   internally, so the magnitude is discarded before anything uses it.
//   DO NOT "correct" this to store the normalised vector: it would change nothing visible and
//   would break parity. If a future reader of mNormalisedOffsetDir needs a unit vector, normalise
//   AT THAT READER and note it there.
// ============================================================================
void BehaviourRotateAboutVehicle::BecomeSimilarTo(const Camera& lCamera,
                                                  const AllVehicleData& lAllVehicleData)
{
    const Matrix44Affine lWorldToVehicle = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
        mAttachedTo.Get(&lAllVehicleData)->mRaceCarState.mTransform);                                        // DWARF :343
    const Vector3 lCarSpaceOffset = rw::math::vpu::TransformPoint(lCamera.GetTransform().GetW(), lWorldToVehicle);   // :344
    const Vector3 lFlatCarSpaceOffset(lCarSpaceOffset.X(), rw::math::vpu::GetVecFloat_Zero(), lCarSpaceOffset.Z());   // :345
    const Vector3 lNormalizedFlatCarSpaceOffset = rw::math::vpu::Normalize(lFlatCarSpaceOffset);              // :346

    if (rw::math::vpu::IsValid(lNormalizedFlatCarSpaceOffset))
    {
        // The raw flattened offset, not the normalised one (see the banner above).
        mNormalisedOffsetDir = lFlatCarSpaceOffset;
    }
    else
    {
        mNormalisedOffsetDir = rw::math::vpu::GetVector3_ZAxis();                                             // 0x82181520
    }

    mRotationController.Construct();
}

// ----------------------------------------------------------------------------
// SetParameters(const Behaviour::Parameters*) -- this class's own virtual slot 8. The whole
// function: the tag-18 tripwire (quoting this .cpp, line 299), then the single store into
// mpParameters (+0x374). Distinct from the typed header overload, which quotes the .h.
// ----------------------------------------------------------------------------
void BehaviourRotateAboutVehicle::SetParameters(const Behaviour::Parameters* lpParameters)
{
    CGS_ASSERT_AT(lpParameters->GetType() == 18u,
               "lpParameters->GetType() == eBehaviourRotateAboutVehicle", CGS_ARTIST_FILE, 299 /* ARTIST 0x821FB450 */);

    mpParameters = static_cast<const Parameters*>(lpParameters);
}

// ----------------------------------------------------------------------------
// GetParameters -- this class's own virtual slot 9: one load of mpParameters (+0x374), returned.
// ----------------------------------------------------------------------------
const Behaviour::Parameters* BehaviourRotateAboutVehicle::GetParameters() const
{
    return mpParameters;
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNBEHAVIOURROTATEABOUTVEHICLE_H
