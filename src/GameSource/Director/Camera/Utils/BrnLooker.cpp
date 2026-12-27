// BrnDirector::Camera::Utils::Looker -- the camera "look-at + zoom" post-process.
//
// Provenance: X360 ASM is the spine.
//   * Parameters::Construct @0x821F8D80 -- the ONLY goal-trace-executed function; its field
//     defaults are pinned store-for-store from the stfs/stb displacements off r3.
//   * Track  @0x82222680, Zoom @0x82222A78, Update @0x8223FBB8 -- not executed in the goal
//     trace; reconstructed from the (heavily VMX128-optimised) Hex-Rays + the DWARF local
//     hints, all members accessed BY NAME, all callees via their real CameraUtils.h / Camera
//     / DepthOfField declarations.
//
// Grounded constants: deg->rad = 0.017453292 (pi/180); the look-tolerance cos arg uses
// 0.0087266462 (pi/360, i.e. half a degree in radians); the FOV is clamped into [10,90]
// degrees (the fsel pair against 10.0 / 90.0 at Zoom LABEL_6); the assessment latch arms at
// 0.2s (Zoom). The depth-of-field static path forwards staticFocalLength*flt_820049E0 /
// staticDOF*10 (the DOF scale flt_82004A20 == 10.0; the focal-length scale flt_820049E0 is
// ungroundable -- see KF_STATIC_FOCAL_LENGTH_SCALE).
//
// ⭐ GROUNDED 2026-09-25 (FX-DIRECTOR2): the three depth-of-field blurriness ramp rates the Zoom blend reads
// (flt_82CDAD18 / flt_82CDAD1C / flt_82CDAD20) are 0.1 / 0.1 / 0.15 in the image (x360rd). Each is referenced by
// exactly one `lfs` in Zoom (0x82222F3C / 0x82222F30 / 0x82222F18) and nothing writes it: findinit finds no other
// site, no CRT init thunk and no debug-menu registration, and no data word points at it. They were 0.0f
// placeholders, which froze the camera's blurriness while a looker ran.
// (The static-DOF focal-length scale flt_820049E0 was grounded 2026-08-20, see KF_STATIC_FOCAL_LENGTH_SCALE.)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Utils/BrnLooker.cpp"
#include "GameSource/Director/Camera/Utils/BrnLooker.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"             // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"                     // Dot/Normalize/NormalizeFast/SqrtFast/operator-
#include "rw/math/vpu/vector4_operation.h"                     // VecFloat lane ops
#include "rw/math/vpu/matrix44affine_operation.h"              // SLerp / IsValid
#include "rw/math/fpu/scalar_operation.h"                      // Clamp/Abs/Min/Max/Cos/Tan/IsZero
#include <cmath>                                               // std::fmaf (the blurriness ramp's one fmadds)

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{
namespace
{
    // Degrees -> radians (pi/180). Pinned from the Track asm (0.017453292).
    // KF_DEGS_TO_RADS: rwmath's DEGREES_TO_RADIANS (fpu/constants.h:56; the unity's copy 0x82001744)

    // Half-degree -> radians (pi/360). The Track look-tolerance cosine argument multiplies
    // (mfTrackingTolerance * cameraFOV) by this. Pinned from the Track asm (0.0087266462).
    const f32 KF_HALF_DEG_TO_RADS = 0.0087266462f;

    // The sensible FOV clamp band (degrees) the Zoom LABEL_6 fsel pair enforces on the ideal
    // FOV before the velocity/overshoot band runs. Pinned from the Zoom asm (10.0 / 90.0).

    // The assessment window (seconds) the Zoom arms when the FOV first settles near target.
    // Pinned from the Zoom asm (0.2).

    // The static depth-of-field forward scales (Zoom static-DOF path): focal length is scaled
    // by flt_820049E0 == 100.0 and the DOF by flt_82004A20 == 10.0
    // (pinned: the same rodata const Construct stores into mfDesiredPerceivedDistance / mfMinFOV).

    // GROUNDED 2026-08-20 (DMV look-dev wave, retiring the old "ungroundable" 0.0f placeholder):
    // flt_820049E0 == 100.0f, witnessed three ways -- this tree's own BrnPostFx.cpp:225
    // (KF_DOF_FOCAL_PLANE_2 = 100.0f // flt_820049E0), the fnmsubs in ExponentialLerp
    // @0x821F8C78 (-((a11 * 100.0) - 50.0)), and MainDirector::Update's use of the same const.
    // A 0.0f here would centre the static-DOF band on the camera with a negative near plane the
    // day this TU mounts, with no assert (DepthOfField::SetParams(f32, f32) is the 0x82204528 body).

    // The three depth-of-field blurriness ramp rates, read from the image (x360rd; one `lfs` reader each, no writer).
} // namespace

// Parameters::Construct (DWARF BrnLooker.cpp:46, ARTIST 0x821F8D80, 232 B): an out-of-line member. The
// parameter-block seed, one store per member; mVersion (@0x00) is not written.
void Looker::Parameters::Construct()
{
    // The PS3 line table's order (BrnLooker.cpp:48..:81).
    mbInitialiseToLookingAtTarget   = true;          // stb 1     @0x5D
    mbInitialiseToZoomedToTarget    = true;          // stb 1     @0x5E
    mfTrackingTolerance             = 0.0f;          // stfs 0.0  @0x20
    mfTrackingSpeed                 = 0.2f;          // stfs 0.2  @0x24
    mfTrackingAcceleration          = 0.0099999998f; // stfs      @0x28
    mfInitialXLookOffsetRange       = 0.0f;          // stfs 0.0  @4
    mfInitialYLookOffsetRange       = 0.0f;          // stfs 0.0  @8
    mfTargetSubjectXSize            = 0.25f;         // stfs 0.25 @0x10
    mfTargetSubjectYSize            = 0.25f;         // stfs 0.25 @0x14
    mfTargetSubjectXScreenOffset    = 0.0f;          // stfs 0.0  @0x18
    mfTargetSubjectYScreenOffset    = 0.0f;          // stfs 0.0  @0x1C
    mfMinFOVVelocity                = 120.0f;        // stfs      @0x2C
    mfMaxFOVVelocity                = 250.0f;        // stfs      @0x30
    mfTargetSubjectSize             = 0.25f;         // stfs 0.25 @0xC
    mfDesiredPerceivedDistance      = 10.0f;         // stfs      @0x34
    mfDistanceToVelocityFactor      = 2.0f;          // stfs      @0x38
    mfToleranceForDistanceFromIdeal = 5.0f;          // stfs      @0x3C
    mfToleranceForDistanceFromTarget= 0.5f;          // stfs      @0x40
    mfOvershootFactor               = 1.1f;          // stfs      @0x44
    mfMinFOV                        = 10.0f;         // stfs      @0x48
    mfMaxFOV                        = 80.0f;         // stfs      @0x4C
    mfIdealFOVVelocityLerpAmount    = 0.5f;          // stfs      @0x50
    mfStaticDOF                     = 0.42500001f;   // stfs      @0x54
    mfStaticFocalLength             = 0.14f;         // stfs      @0x58
    mbUseStaticDOF                  = false;         // stb 0     @0x5C
    mbUseZoom                       = false;         // stb 0     @0x5F
    meZoomType                      = E_ZOOM_PERCEIVED_DISTANCE; // stw 0 @0x60
}

// ---------------------------------------------------------------------------------------
// Track @0x82222680 -- orientation follow.
//
// Build the world look-at toward the target, adjust it for the configured screen offset,
// then either (a) when a fixed look offset is configured -- mbInitialiseToZoomedToTarget /
// the +0x5D path in the asm -- rotate it by the explicit ZXY Euler offsets, or (b) SLerp
// the camera's current transform toward it, capped so the per-frame rotation never exceeds
// the cosine tolerance angle derived from mfTrackingTolerance * the camera FOV.
//
// The two branches share the look-at construction; the asm keys on the parameters' fixed-
// offset flag (lParams.mbInitialiseToLookingAtTarget at +0x5D, asm 0x822226C8) AND the
// looker's first-frame latch (mbFirstFrame at +0x1C, asm 0x822226D8).
// ---------------------------------------------------------------------------------------
void Looker::Track(const VecFloat lTimeStep,
                   Random lRandom,
                   const Parameters& lParams,
                   Camera& lCamera,
                   const Matrix44Affine& lTarget,
                   const Vector3 lTargetVel)
{
    Matrix44Affine lLookAt;
    VecFloat       lAngle;

    if (!(lParams.mbInitialiseToLookingAtTarget && mbFirstFrame))
    {
        const f32 lfCosAngleTolerance = rw::math::fpu::Cos(lParams.mfTrackingTolerance * lCamera.GetFOV() * KF_HALF_DEG_TO_RADS);

        lLookAt = CreateAdjustedLookAt(CreateLookAt(lCamera.GetTransform().Pos(), lTarget.Pos()),
                                       lCamera.GetFOV(), lCamera.GetAspectRatio(),
                                       Vector2(lParams.mfTargetSubjectXScreenOffset, lParams.mfTargetSubjectYScreenOffset));

        if (rw::math::vpu::Dot(lCamera.GetTransform().zAxis, lLookAt.zAxis) < lfCosAngleTolerance)
        {
            mfSlerpFactor += (lParams.mfTrackingSpeed - mfSlerpFactor) * lParams.mfTrackingAcceleration;
        }
        else
        {
            mfSlerpFactor += (-mfSlerpFactor) * lParams.mfTrackingAcceleration;
        }

        lCamera.GetTransform() = rw::math::vpu::SLerp(lCamera.GetTransform(), lLookAt, VecFloat(mfSlerpFactor), lAngle);
    }
    else
    {
        // The camera starts on the target, turned off it by a random angle inside the authored range.
        lCamera.GetTransform() = CreateAdjustedLookAt(CreateLookAt(lCamera.GetTransform().Pos(), lTarget.Pos()),
                                                      lCamera.GetFOV(), lCamera.GetAspectRatio(),
                                                      Vector2(lParams.mfTargetSubjectXScreenOffset, lParams.mfTargetSubjectYScreenOffset));

        const Vector3 lRotationAngles = lRandom.RandomVector(
            Vector3(lParams.mfInitialXLookOffsetRange * -rw::math::fpu::DEGREES_TO_RADIANS,
                    lParams.mfInitialYLookOffsetRange * -rw::math::fpu::DEGREES_TO_RADIANS, 0.0f),
            Vector3(lParams.mfInitialXLookOffsetRange * rw::math::fpu::DEGREES_TO_RADIANS,
                    lParams.mfInitialYLookOffsetRange * rw::math::fpu::DEGREES_TO_RADIANS, 0.0f));
        RotateMatrix44AffineByEulerAnglesZXY(lCamera.mTransform, lRotationAngles);
    }
}

// ---------------------------------------------------------------------------------------
// Zoom @0x82222A78 -- FOV follow.
//
// Compute the ideal FOV that fits the subject to the requested screen presence (perceived
// distance / screen area / screen region per meZoomType), clamp it sensible, then drive the
// stored target FOV toward it through an assessment + overshoot + velocity band, optionally
// ramping the depth-of-field blurriness, and finally write the FOV back to the camera.
// ---------------------------------------------------------------------------------------
void Looker::Zoom(const VecFloat lTimeStep,
                  Random lRandom,
                  const Parameters& lParams,
                  Camera& lCamera,
                  const Matrix44Affine& lTarget,
                  const Vector3 lTargetVel,
                  const AABBox lAABB)
{
    // Statements and scopes: the PS3 lines BrnLooker.cpp:197..:359; every local is DWARF's.
    const Matrix44Affine& lCameraInOut = lCamera.GetTransform();
    f32                   lfFOVInOut   = lCamera.GetFOV();

    Vector3 lToTarget           = lTarget.Pos() - lCameraInOut.Pos();
    Vector3 lToTargetNormalized = rw::math::vpu::NormalizeFast(lToTarget);
    f32     lDistanceToTarget   = rw::math::vpu::Dot(lToTarget, lToTargetNormalized);

    f32 lfIdealFOV;
    switch (lParams.meZoomType)
    {
    default:
        CGS_FAIL_AT("Unhandled case", CGS_ARTIST_FILE, 210);
    case Parameters::E_ZOOM_PERCEIVED_DISTANCE:
        lfIdealFOV = GetFOVDegsFromZoom(lDistanceToTarget / lParams.mfDesiredPerceivedDistance);
        break;

    case Parameters::E_ZOOM_SCREEN_AREA:
    {
        Vector2 lSizeOnScreen = GetSizeOnScreen(lCameraInOut, lCamera.GetFOV(), lCamera.GetAspectRatio(), lTarget, lAABB);
        lfIdealFOV = GetFOVDegsToFitObjectToScreenArea(lCamera.GetFOV(), lSizeOnScreen, lParams.mfTargetSubjectSize);
        break;
    }

    case Parameters::E_ZOOM_SCREEN_REGION:
    {
        Vector2 lSizeOnScreen = GetSizeOnScreen(lCameraInOut, lCamera.GetFOV(), lCamera.GetAspectRatio(), lTarget, lAABB);
        lfIdealFOV = GetFOVDegsToFitObjectToScreenSize(lCamera.GetFOV(), lSizeOnScreen,
                                                       Vector2(lParams.mfTargetSubjectXSize, lParams.mfTargetSubjectYSize));
        break;
    }
    }

    lfIdealFOV = ClampToSensibleFOVDegs(lfIdealFOV);

    if (mbFirstFrame)
    {
        if (lParams.mbInitialiseToZoomedToTarget)
        {
            mfTargetFOV = lfIdealFOV;
            lfFOVInOut  = lfIdealFOV;
        }
        else
        {
            mfLastIdealFOV             = lfIdealFOV;
            mfSmoothedIdealFOVVelocity = 0.0f;
            mbAssessingFOV             = true;

            mfTargetFOV = rw::math::fpu::Clamp((lfIdealFOV - lfFOVInOut) * lParams.mfOvershootFactor + lfFOVInOut,
                                               lParams.mfMinFOV, lParams.mfMaxFOV);

            // ARTIST 0x82222CC8..0x82222CF8 keeps both stores: the unclamped velocity, then the clamped one.
            mfMaxFOVVelocity = rw::math::fpu::Abs(mfTargetFOV - lfFOVInOut) * lParams.mfDistanceToVelocityFactor;
            mfMaxFOVVelocity = rw::math::fpu::Clamp(rw::math::fpu::Abs(mfTargetFOV - lfFOVInOut) * lParams.mfDistanceToVelocityFactor,
                                                    lParams.mfMinFOVVelocity, lParams.mfMaxFOVVelocity);
        }
    }

    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lTimeStep.GetFloat()), "!rw::math::fpu::IsZero(lTimeStep.GetFloat())", CGS_ARTIST_FILE, 273);

    mfSmoothedIdealFOVVelocity += ((lfIdealFOV - mfLastIdealFOV) / lTimeStep.GetFloat() - mfSmoothedIdealFOVVelocity) * lParams.mfIdealFOVVelocityLerpAmount;
    mfLastIdealFOV              = lfIdealFOV;

    if (mbForceZoomTargetUpdate)
    {
        f32 lfTargetIdealDifference = lfIdealFOV - mfTargetFOV;
        mfTargetFOV += lfTargetIdealDifference * lParams.mfOvershootFactor;
        mfTargetFOV  = rw::math::fpu::Clamp(mfTargetFOV, lParams.mfMinFOV, lParams.mfMaxFOV);

        mfMaxFOVVelocity = rw::math::fpu::Clamp(rw::math::fpu::Abs(mfTargetFOV - lfFOVInOut) * lParams.mfDistanceToVelocityFactor,
                                                lParams.mfMinFOVVelocity, lParams.mfMaxFOVVelocity);

        mbForceZoomTargetUpdate = false;
    }

    if (mbAssessingFOV)
    {
        mfAssessmentTime -= lTimeStep.GetFloat();
        if (mfAssessmentTime < 0.0f)
        {
            mbAssessingFOV = false;
        }
    }
    else
    {
        f32 lfTargetActualDifference = mfTargetFOV - lfFOVInOut;
        if (rw::math::fpu::Abs(lfTargetActualDifference) < lParams.mfToleranceForDistanceFromTarget)
        {
            mbAssessingFOV   = true;
            mfAssessmentTime = 0.2f;   // 0x82004744
        }
    }

    if (!mbAssessingFOV)
    {
        f32 lfTargetIdealDifference  = lfIdealFOV - mfTargetFOV;
        f32 lfTargetActualDifference = mfTargetFOV - lfFOVInOut;
        if (rw::math::fpu::Abs(lfTargetActualDifference) < lParams.mfToleranceForDistanceFromTarget
            && rw::math::fpu::Abs(lfTargetIdealDifference) > lParams.mfToleranceForDistanceFromIdeal)
        {
            mfTargetFOV += (mfSmoothedIdealFOVVelocity * 0.5f + lfTargetIdealDifference) * lParams.mfOvershootFactor;
            mfTargetFOV  = rw::math::fpu::Clamp(mfTargetFOV, lParams.mfMinFOV, lParams.mfMaxFOV);

            mfMaxFOVVelocity = rw::math::fpu::Clamp(rw::math::fpu::Abs(mfTargetFOV - lfFOVInOut) * lParams.mfDistanceToVelocityFactor,
                                                    lParams.mfMinFOVVelocity, lParams.mfMaxFOVVelocity);
        }

        if (lfFOVInOut != mfTargetFOV)
        {
            if (lfFOVInOut > mfTargetFOV)
            {
                lfFOVInOut += rw::math::fpu::Max(-mfMaxFOVVelocity * lTimeStep.GetFloat(), mfTargetFOV - lfFOVInOut);
            }
            else
            {
                lfFOVInOut += rw::math::fpu::Min(mfMaxFOVVelocity * lTimeStep.GetFloat(), mfTargetFOV - lfFOVInOut);
            }

            static f32 sfBlurRate = 0.15f;   // 0x82CDAD20
            lCamera.GetDepthOfField().SetBlurriness((1.0f - lCamera.GetDepthOfField().GetBlurriness()) * sfBlurRate
                                                    + lCamera.GetDepthOfField().GetBlurriness());
        }
        else
        {
            static f32 sfUnBlurRate = 0.1f;   // 0x82CDAD1C
            lCamera.GetDepthOfField().SetBlurriness((0.0f - lCamera.GetDepthOfField().GetBlurriness()) * sfUnBlurRate
                                                    + lCamera.GetDepthOfField().GetBlurriness());
        }
    }
    else
    {
        static f32 sfUnBlurRate = 0.1f;   // 0x82CDAD18
        lCamera.GetDepthOfField().SetBlurriness((0.0f - lCamera.GetDepthOfField().GetBlurriness()) * sfUnBlurRate
                                                + lCamera.GetDepthOfField().GetBlurriness());
    }

    if (lParams.mbUseStaticDOF)
    {
        lCamera.GetDepthOfField().SetParams(lParams.mfStaticFocalLength * 100.0f,   // 0x820049E0
                                            lParams.mfStaticDOF * 10.0f);   // 0x82004A20
    }

    // The "lfFOV > 0.0f" assert of 0x82222F7C..0x82222FA0 is SetFOV's own (Camera.h:424).
    lCamera.SetFOV(lfFOVInOut);
}

// ---------------------------------------------------------------------------------------
// Update @0x8223FBB8 -- the per-frame entry. Assert constructed, run Track, then -- when the
// parameters request zoom -- run Zoom over the target AABB, finally clearing the first-frame
// latch.
// ---------------------------------------------------------------------------------------
void Looker::Update(VecFloat lvTimeStep,
                    Random lRandom,
                    const Parameters& lrParams,
                    Camera& lrCamera,
                    Matrix44Affine::InParam lTarget,
                    Vector3 lTargetVel,
                    AABBox lAABB)
{
    CGS_ASSERT_AT(mbConstructed, "mbConstructed", CGS_ARTIST_FILE, 112);

    Track(lvTimeStep, lRandom, lrParams, lrCamera, lTarget, lTargetVel);

    if (lrParams.mbUseZoom)
    {
        Zoom(lvTimeStep, lRandom, lrParams, lrCamera, lTarget, lTargetVel, lAABB);
    }

    mbFirstFrame = false;
}

} // namespace Utils
} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
