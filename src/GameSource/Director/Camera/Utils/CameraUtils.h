#ifndef GAMESOURCE_DIRECTOR_CAMERA_UTILS_CAMERA_UTILS_H
#define GAMESOURCE_DIRECTOR_CAMERA_UTILS_CAMERA_UTILS_H

// BrnDirector::Camera::Utils -- shared camera math helpers + small value types.
//
// Provenance: declarations mirror the DecFIGS DWARF for
// GameSource/Director/Camera/Utils/CameraUtils.{h,cpp}. This header is the canonical
// home for the FOV / look-at / screen-fit free functions and the VersionNumber / FOV /
// AABBox value types the camera-utils family shares. BrnLooker.cpp is the first consumer;
// the helper BODIES land with CameraUtils.cpp's own TU (declaration-only here -- the
// per-TU `cl /c` gate does not link, so a real declaration is all a not-yet-done callee
// needs).

#define CGS_ARTIST_CAMERAUTILS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\camera\\Utils/CameraUtils.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT (SafeSLerp)
#include "rw/math/vpu/matrix44affine_operation.h"
#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector2/Vector3/Vector4(VecFloat)/Matrix44/Matrix44Affine aliases

// ⛔⛔ ADDED 2026-08-01 (orbit-camera wave) -- THIS INCLUDE IS LOad-BEARING, NOT A CONVENIENCE.
// The Director namespace imports the genuine SDK VecFloat value type.
#include "GameSource/Director/Utils/BrnDirectorTimestep.h"

namespace CgsSceneManager { namespace SceneManagerIO { class OutEventLineTestNearestResult; } }
namespace BrnDirector { template <class Type> class PostBox; }   // BrnPostBox.h (ResolveLineTestNearest...)

namespace BrnDirector
{
namespace Camera
{
    // Axis-aligned bounding box value (two Vector3 corners, 32 bytes). The engine's real
    // type is rw::collision::AABBoxTemplate<...> (EATech cmn/rw/collision/aabbox.h), not
    // yet reconstructed in a vendor home; the camera utils only need the 32-byte min/max
    // storage passed by value into GetSizeOnScreen. FLAG: a storage-only stand-in -- the
    // committed BrnPlayerInfo.h carries an identical BrnDirector::Camera::AABBox slice; a
    // future consolidation should unify both on the real vendor template.
    struct CGS_ALIGN(16) AABBox
    {
        // DWARF aabbox.h: AABBoxTemplate() and AABBoxTemplate(const Vector3&, const Vector3&).
        AABBox() {}
        AABBox(const Vector3& lMin, const Vector3& lMax) : mMin(lMin), mMax(lMax) {}

        // DWARF aabbox.h:173 (PS3 body :176 / :177), :213, :226.
        void Set(const Vector3& lMin, const Vector3& lMax)
        {
            mMin = lMin;
            mMax = lMax;
        }
        const Vector3& Min() const { return mMin; }
        const Vector3& Max() const { return mMax; }

        Vector3 mMin;   // aabbox.h: m_min
        Vector3 mMax;   // aabbox.h: m_max
    };

namespace Utils
{
    // ARTIST82222060; writes x/y only when homogeneous w exceeds0.01.
    bool ProjectWorldSpacePointToScreen(const Matrix44& lViewProjection,
        Vector3 lWorldPosition, Vector2& lvScreenPosition);
    // DWARF CameraUtils.h:59. A serialiser version tag (a single 32-bit count). Embedded
    // as the head member of every camera-utils Parameters block.
    struct VersionNumber
    {
        u32 muVersion;
    };

    // DWARF CameraUtils.h:65. A single FOV scalar wrapper.
    struct FOV
    {
        f32 mfFOV;
    };

    // ---- FOV <-> zoom / look-at math (DWARF CameraUtils.{h,cpp}; declaration-only) -------

    // DWARF CameraUtils.cpp:54. Map a "zoom" scalar to a field-of-view in degrees.
    f32 GetFOVDegsFromZoom(f32 lfZoom);

    // DWARF CameraUtils.h:60. Clamp an FOV (degrees) into the engine's sensible band.
    inline f32 ClampToSensibleFOVDegs(f32 lfFOVDegsIn)
    {
        return rw::math::fpu::Clamp(lfFOVDegsIn, 10.0f, 90.0f);   // 0x82004A20, 0x82004F64
    }

    // @0x8220C4F8 (DWARF CameraUtils.cpp:704) / @0x8220C960 (:767). Build a world look-at
    // frame from eye/target -- rows {xAxis, yAxis, zAxis, wAxis=eye} where zAxis is the
    // normalised eye->target direction, xAxis = Normalize(Cross(up, zAxis)) and yAxis =
    // Cross(zAxis, xAxis). The two-argument form uses the world up axis {0,1,0}. Parameter
    // names are the console's own (baked into the assert literals "IsValid(lEyePosition)" /
    // "IsValid(lTargetPosition)"). BODIED in CameraUtils.cpp.
    Matrix44Affine CreateLookAt(Vector3 lEyePosition, Vector3 lTargetPosition);
    Matrix44Affine CreateLookAt(Vector3 lEyePosition, Vector3 lTargetPosition, Vector3 lUpVector);

    // DWARF CameraUtils.cpp:56. Apply a screen-space (x,y) look offset to a look-at matrix
    // given the camera FOV / aspect. Used by Track.
    Matrix44Affine CreateAdjustedLookAt(Matrix44Affine::InParam lLookAt,
                                        VecFloat lvFOV,
                                        VecFloat lvAspect,
                                        Vector2 lScreenOffset);

    // @0x82204F98 / PS3 @0xA9780 (DWARF CameraUtils.h:423 -- the console keeps the body
    // inline in this header; the reconstruction puts it in CameraUtils.cpp's own TU like the
    // rest of the family). Rotate an affine in place by ZXY Euler angles in RADIANS, laid out
    // {x = pitch, y = yaw, z = roll}: post-multiplies lrMatrix by Rz*Rx*Ry (row-major), i.e.
    // roll is applied first and yaw last. Used by Track's fixed look offset, by
    // BehaviourDebugFlyWorld's rig, by PerlinShakeController and by CameraShake::Update.
    // ⚠️ It is the PLAIN affine product, so the TRANSLATION ROW IS ROTATED ABOUT THE WORLD
    // ORIGIN as well -- see the block comment at the definition. BODIED 2026-08-02.
    void RotateMatrix44AffineByEulerAnglesZXY(Matrix44Affine& lrMatrix, Vector3 lEulerAngles);

    // @0x82222180 (DWARF CameraUtils.cpp:453,
    // ._ZN11BrnDirector6Camera5Utils32EulerAnglesZXYFromMatrix44AffineEN2rw4math3vpu14Matrix44
    // AffineEPNS4_7Vector3Ef). The ZXY Euler angles (radians) of an affine's rotation -- the
    // inverse of RotateMatrix44AffineByEulerAnglesZXY. lpLastAngles (optional) disambiguates the
    // near-vertical gimbal-degenerate branch toward the previous frame's angles;
    // lfVerticalComparisonEpsilon is the near-vertical tolerance. Used by
    // TrafficLaneTruck::Update (the camera BANK) and BehaviourDebugFlyWorld::WarpToLookAt /
    // ::Update. BODIED in CameraUtils.cpp.
    Vector3 EulerAnglesZXYFromMatrix44Affine(const Matrix44Affine& lIn, Vector3* lpLastAngles = 0,
                                             f32 lfVerticalComparisonEpsilon = 0.0099999998f);

    // DWARF CameraUtils.cpp:44. The projected on-screen size (width/height in screen units)
    // of an AABB as seen by the camera transform. Used by Zoom.
    Vector2 GetSizeOnScreen(const Matrix44Affine& lCameraTransform,
                            VecFloat lvFOV,
                            VecFloat lvAspect,
                            const Matrix44Affine& lTargetTransform,
                            AABBox lAABB);

    // DWARF CameraUtils.cpp:50. The FOV (degrees) needed to make an object of the given
    // on-screen size occupy the requested screen AREA at the given distance. Used by Zoom.
    VecFloat GetFOVDegsToFitObjectToScreenArea(VecFloat lvDistance,
                                               Vector2 lSizeOnScreen,
                                               VecFloat lvTargetArea);

    // DWARF CameraUtils.cpp:53. The FOV (degrees) needed to fit an object of the given
    // on-screen size to a requested screen SIZE (x,y) at the given distance. Used by Zoom.
    VecFloat GetFOVDegsToFitObjectToScreenSize(VecFloat lvDistance,
                                               Vector2 lSizeOnScreen,
                                               Vector2 lTargetSize);

    // @0x821F23E8 (CameraUtils.h:559). Inverse of GetFOVDegsFromZoom: zoom = 1/tan(fov*pi/360).
    f32 GetZoomFromFOVDegs(f32 lfFOVDegs);

    // @0x821F2530. FOV (degrees) + film/sensor size -> 35mm-equivalent lens length (mm).
    // Used by BrnDirector::DebugComponent::RenderHUD.
    f32 ConvertFOVDegsToLensLength(f32 lfFOVDegs, f32 lfFilmSize);

    // @0x821F2378 (CameraUtils.h:340). Wrap a value into [lo, hi) after adding a step (unsigned).
    // Used by BrnDirector::ArbStateCarSelect::StartCarUnlockCam.
    u32 Cycle(u32 luValue, u32 luInclusiveLowerBound, u32 luExclusiveUpperBound, u32 luStep);

    // @0x82205A60 (CameraUtils.h:1205). Pitch angle (radians) of the centre->point direction:
    // asin(Normalize(point-centre).y). Used by the vehicle collision policy.
    const VecFloat GetPitchAboutPointRads(Vector3 lCentreOfRotation, Vector3 lRotatedPoint);

    // DWARF CameraUtils.cpp -- the signed smallest angular delta (degs) from lfFromDegs to
    // lfToDegs, wrapped into (-180, 180]. Used by the 2D / spherical rotation controllers to
    // ease their accumulated rotation angle along the shortest arc (declaration-only here;
    // the body lands with CameraUtils.cpp's own TU).
    f32 GetSmallestDifferenceBetweenDegsAngles(f32 lfFromDegs, f32 lfToDegs);

    // @0x821F8988 / PS3 @0x37EA4 -- the RADIANS sibling of the above: the signed smallest
    // angular delta from lfFromRads to lfToRads, wrapped into [-PI, PI].
    //
    // ⭐ ADDED 2026-08-02. This was the ONE link dependency of
    // BehaviourGameplayExternal::Update that lives OUTSIDE that file: Update calls the
    // Vector3 overload at BehaviourGameplayExternal.cpp:337 and NEITHER overload was
    // declared anywhere in the tree -- only the degrees scalar above. Verified by grep, and
    // now closed at the seam the console draws it at.
    f32 GetSmallestDifferenceBetweenRadAngles(f32 lfFromRads, f32 lfToRads);

    // PS3 @0x382E0 -- the per-component Vector3 overload (the one Update calls). The console
    // body is literally three calls to the scalar overload above, one per X/Y/Z lane,
    // permuted back into a vector; the W lane is NEVER written (the console `lvx`es the
    // uninitialised return buffer and only vperms lanes 0/1/2 into it).
    // ⚠️ NO X360 ADDRESS: this overload does not appear in the X360 ARTIST export at all --
    // it is fully inlined into its callers there. The PS3 build (which carries the DWARF)
    // keeps it out of line, so the shape below is read off @0x382E0 store-for-store.
    Vector3 GetSmallestDifferenceBetweenRadAngles(Vector3 lFromRads, Vector3 lToRads);

    // ------------------------------------------------------------------------------------
    // ⭐⭐ THE "TEND TO LIMIT" FAMILY -- ADDED 2026-08-02 (final-helpers wave).
    // Three scalar response curves BehaviourGameplayExternal::ApplySlideyEffects drives, and
    // NONE of the three was declared anywhere in the tree. Found by walking that helper's
    // callee set and grepping for a DEFINITION rather than a declaration -- the same check
    // that turned up Camera::SetRequestedTimeDilation and the CameraShake::Update stub.
    // SineLerp in particular is cited as a blocker by FOUR other committed camera TUs
    // (BrnBehaviourInterpolate, BrnBehaviourRoadRunner, BrnBehaviourManager, BrnReplayDirector).
    // Bodied here BEFORE their caller lands, deliberately -- the standing rule in this cluster
    // since the shake stub.
    // ------------------------------------------------------------------------------------

    // @0x821F8B78 / PS3 @0x1B410 (DWARF CameraUtils.cpp:616). A saturating response curve:
    // maps [0, inf) onto [0, lrLimit), reaching HALF of lrLimit exactly at
    // lrValueIn == lrValueForHalfway -- which is what names the second parameter and is the
    // cheapest check on the formula.
    //   x = lrValueIn / lrValueForHalfway ;  return (x / (x + 1)) * lrLimit
    // Three asserts, all non-gating (X360/DWARF lines 618 / 643 / 645).
    // ⚠️ PARAMETER NAMES ARE THE DWARF'S OWN (the PS3 export carries lrValueIn /
    //   lrValueForHalfway / lrLimit on f1/f2/f3), and so are the assert texts.
    f32 PositiveValueTendToLimit(f32 lrValueIn, f32 lrValueForHalfway, f32 lrLimit);

    // PS3 @0x1B53C (DWARF CameraUtils.cpp:660). The two-sided form: pick the NEGATIVE pair or
    // the POSITIVE pair by the sign of lrValueIn, take the absolute value, and tail-call the
    // helper above. Both console arms are literal tail branches into it.
    // ⚠️ NO X360 ADDRESS -- the X360 ARTIST export has no such symbol at all: it is inlined
    //   into every caller there (ApplySlideyEffects contains two expansions of it,
    //   @0x822262E4 and @0x822263EC, and reading THOSE is how each caller's five arguments
    //   were separated). The PS3 build keeps it out of line and carries the DWARF names.
    // ⚠️ THE ARGUMENT ORDER IS NEG-PAIR-FIRST and it is easy to get backwards: the console's
    //   `fmr f2, f4` / `fmr f3, f5` in the >= 0 arm is what says f2/f3 are the NEG pair and
    //   f4/f5 the POS pair.
    // FLAG (not transcribed): the DWARF also declares the per-lane Vector3 overload at
    //   CameraUtils.cpp:680 (PS3 @0x1B560). No caller needs it yet; left undeclared rather
    //   than guessed.
    f32 TendToLimits(f32 lrValueIn,
                     f32 lrNegValueForHalfway, f32 lrNegLimit,
                     f32 lrPosValueForHalfway, f32 lrPosLimit);

    // @0x8220CCB0 / PS3 @0x20AE4 (DWARF CameraUtils.cpp:808). A cosine-eased lerp: the
    // parameter is remapped through 1 - (cos(p * PI) + 1) / 2 (0 -> 0, 0.5 -> 0.5, 1 -> 1,
    // with zero slope at both ends) and then used as an ordinary lerp weight.
    // One non-gating assert that the parameter is in [0, 1] (line 810).
    f32 SineLerp(f32 lfFrom, f32 lfTo, f32 lfParameter);

    // @0x821F8C78 (DWARF CameraUtils.cpp:840 -- the assert line, 30 lines after SineLerp's).
    // The OTHER easing curve BehaviourInterpolate can select: a symmetric exponential
    // S-curve, remapping the parameter through
    //     p <= 0.5 :        pow(0.8, 50 - p*100) * 0.5
    //     p >  0.5 :  1.0 - pow(0.8, p*100 - 50) * 0.5
    // (0 -> ~7.1e-6, 0.5 -> exactly 0.5 from either arm, 1 -> ~1) and then using it as an
    // ordinary lerp weight. Same non-gating [0, 1] parameter assert as SineLerp.
    f32 ExponentialLerp(f32 lfFrom, f32 lfTo, f32 lfParameter);

    // @0x82205558 (DWARF CameraUtils.h:742 -- the assert line, so the DECLARATION lives in
    // the header even though the body is out of line). The direction-preserving orientation
    // slerp: interpolate lrFrom -> lrTo by lvT while REMEMBERING the rotation axis used last
    // frame, so successive frames never flip to the antipodal axis mid-blend. lrLastAxis and
    // lrbWasInvertedLastTime are that memory -- they are Utils::Interpolater's two members,
    // which is why the console passes them as two loose pointers 16 bytes apart.
    Matrix33 DirectionPreservingSLerp(const Matrix33& lFrom, const Matrix33& lTo, const VecFloat lT,
                                      Vector3& lLastAxis, bool* lpbWasInvertedLastTime);

    // @0x82217C08 (DWARF CameraUtils.h:821). The AFFINE overload: same axis memory, but it
    // also carries a translation row (a PLAIN LERP, never slerped) and it has NO
    // small-angle shortcut. This is the one CameraInterpolationController::Update selects
    // for interpolation method 0, the plain camera slerp.
    Matrix44Affine DirectionPreservingSLerp(const Matrix44Affine& lFrom, const Matrix44Affine& lTo, const VecFloat lT,
                                            Vector3& lLastAxis, bool* lpbWasInvertedLastTime);

    // @0x822183E0 (DWARF CameraUtils.h:87 / :1231). Pitch a transform about a world pivot by an
    // elevation (radians), in the pivot's own yaw frame: M = ((M - pivot) * Y^-1 * Rx(e)) * Y + pivot,
    // with Y = CreateLookAt(0, -(M.w - pivot) flattened). Used by CollisionPolicyAttachedToVehicle::
    // GenerateSceneQueries @0x82252734 (auto-elevate). BODIED 2026-09-28 (owner's list, lane L2) in
    // CameraUtils.cpp.
    // ⛔ SIGNATURE CORRECTED 2026-09-28: the DWARF's `void (Matrix44Affine&, Vector3, VecFloat)` --
    // the transform is IN/OUT through r3 (the console loads and stores its four rows there); the old
    // `Matrix44Affine (Vector3, VecFloat)` guess had no caller.
    void ApplyPitchAboutPointRads(Matrix44Affine& lTransformInOut, Vector3 lCentreOfRotation,
                                  VecFloat lElevationRads);

    // @0x8220CD58 (DWARF CameraUtils.cpp:74 / :944). Push a position out of the surface a nearest
    // line test hit: when the hit's normal . (position - hit) is below lfMinDistance, the position
    // becomes hit + normal * lfMinDistance. True when it moved. BODIED 2026-09-28 in CameraUtils.cpp.
    bool ResolveLineTestNearestUsingNormalStrict(
        PostBox<CgsSceneManager::SceneManagerIO::OutEventLineTestNearestResult>& lPostBox,
        Vector3& lPosition, f32 lfMinDistance);

    // @0x8220CEB0 (DWARF CameraUtils.cpp:83 / :1083). Push a position out of the surface a nearest line test hit,
    // measured at a TEST POINT (one of the frustum resolver's near-plane corners): when the test point is on the
    // plane the position moves lvMinDistance along the normal; when it is closer than lvMinDistance the position
    // moves either along lVector (when that is shorter than lVector itself and faces the surface) or along the
    // hit -> test point direction, far enough to put the test point lvMinDistance out. True when it moved. Used by
    // FrustrumCollisionResolver::ProcessSceneQueryResults @0x822242F8 (four calls). BODIED 2026-09-28 (owner's
    // list, lane L1, piece 6) in CameraUtils.cpp.
    bool ResolveLineTestNearestUsingDisplacementAndVector(
        PostBox<CgsSceneManager::SceneManagerIO::OutEventLineTestNearestResult>& lPostBox,
        Vector3 lTestPoint, Vector3& lPosition, Vector3 lVector, VecFloat lvMinDistance);

    // @0x821F25B8 (DWARF CameraUtils.h:1269): the four corners of the near clip plane of a camera transform.
    void CalcNearClipCorners(const Matrix44Affine& lTransform, const VecFloat lNearClipDistance, const VecFloat lHorizontalFovDegs,
                             const VecFloat lAspectRatioReciprocal, Vector3* lpNearTopLeft, Vector3* lpNearTopRight,
                             Vector3* lpNearBottomLeft, Vector3* lpNearBottomRight);

    // @0x822171B0. A fixed basis vector guaranteed non-parallel to lVector. Used by SafeSLerp.
    // FLAG (declaration-only): one of the two returned constants is the raw rodata sentinel
    // unk_82181510 (an unrecovered basis vector) -- not fabricated. Left unbodied.
    Vector3 FindNonParallelNormalisedVectorTo(Vector3 lVector);
    bool PointWillLeaveFrustrum(Vector3 lPoint, Vector3 lVelocity, const Matrix44Affine& lFustrumTransform,
                               f32 lfHorizontalFOVDegs, f32 lfVerticalFOVDegs, f32* lpfTimeBeforeLeavingSecs);

    // Will two points moving at constant velocity close on each other: true when the gap is
    // shrinking along the line between them, with lfEstimatedTimeOut the time until they meet
    // at that closing speed. The aftertouch camera's rival test. Body in CameraUtils.cpp.
    bool PointsWillPassEachOther(Vector3 lPointA, Vector3 lVelocityA, Vector3 lPointB,
                                 Vector3 lVelocityB, f32& lfEstimatedTimeOut);

    // ------------------------------------------------------------------------------------
    // The two range tests the bystander cam runs (DWARF CameraUtils.cpp:1376 / :1399). ADDED
    // 2026-09-24 (FX-DIRECTOR); bodies in CameraUtils.cpp, their DWARF home. Neither has an X360
    // symbol -- the console inlines both into BehaviourBystanderCam::Update.
    // ------------------------------------------------------------------------------------
    bool TargetOutsideRange(Vector3 lPosition, Vector3 lTarget, f32 lfRange);
    bool TargetWillExceedRangeInXSecs(Vector3 lPosition, Vector3 lTarget, Vector3 lTargetVelocity,
                                      f32 lfRange, f32 lfSecs);
// ----------------------------------------------------------------------------
// TransitionSmoother (ADDITIVE GROW: its class TU) -- a lerp-smoothed scalar
// with a self-smoothed lerp amount. Class shape / member names / method set
// verbatim from the DWARF (CameraUtils.h:112/:138-:143). This TU bodies Set;
// Get/GetRef/SetTarget/Update are their own ledger functions (declared-only).
// ----------------------------------------------------------------------------
struct TransitionSmoother
{
    f32        Get() const               { return mfData; }        // DWARF :116
    const f32& GetRef() const            { return mfData; }        // :119
    void       SetTarget(f32 lfTarget)   { mfTarget = lfTarget; }  // :130

    // DWARF :170, locals :172 / :173. The value chases its target; the further it still has to go, the nearer the blend amount
    // comes to the ideal one. The timestep is not read. ARTIST expands it in BehaviourRoadRunner::Update (0x82248088..0x82248108).
    void Update(f32 lfTimestep)
    {
        f32 lfIdealLerpFactorReciprocal = rw::math::fpu::Max(1.0f, rw::math::fpu::Abs(mfData - mfTarget) * mfSimilarityToleranceScale);
        f32 lfIdealLerpFactor           = 1.0f - 1.0f / lfIdealLerpFactorReciprocal;
        mfLerpAmount += (lfIdealLerpFactor * mfIdealLerpAmount - mfLerpAmount) * mfLerpAmountLerpAmount;

        mfData = rw::math::vpu::Lerp(mfData, mfTarget, mfLerpAmount);
    }

    // @0x821F22A0 (class TU; body in CameraUtils.cpp, DWARF :126) -- seed the
    // smoother: value/target snap to lfValue, the live lerp amount restarts at 0
    // and chases lfLerpAmount0to1 (itself smoothed by lfLerpAmountLerpAmount0to1).
    void Set(f32 lfValue, f32 lfLerpAmount0to1, f32 lfLerpAmountLerpAmount0to1,
             f32 lfSimilarityToleranceScale);

private:
    f32 mfData;                       // :138  +0x00
    f32 mfTarget;                     // :139  +0x04
    f32 mfIdealLerpAmount;            // :140  +0x08
    f32 mfLerpAmount;                 // :141  +0x0C
    f32 mfLerpAmountLerpAmount;       // :142  +0x10
    f32 mfSimilarityToleranceScale;   // :143  +0x14
};

    // The functions below are header inlines on the console (DWARF CameraUtils.h:737..:1278). RotateMatrix44AffineByEulerAnglesZXY
    // is one too: CameraShake::Update keeps its matrix pointer in r31 across the call although the callee leaves r4 alone
    // (0x82221324, 0x82221714), which the compiler does when the linker may pick another copy.
    // ARTIST 0x82204F98. The rotations about y, x and z are built in that order (0x82204F9C, 0x82205134, 0x82205328) and all
    // four rows of the matrix go through their product, so a position swings about the origin.
    inline void RotateMatrix44AffineByEulerAnglesZXY(Matrix44Affine& lMatrixInOut, Vector3 lAnglesIn)
    {
        lMatrixInOut = lMatrixInOut * (rw::math::vpu::Matrix44AffineFromZRotationAngle(lAnglesIn.Z())
                                       * (rw::math::vpu::Matrix44AffineFromXRotationAngle(lAnglesIn.X())
                                          * rw::math::vpu::Matrix44AffineFromYRotationAngle(lAnglesIn.Y())));
    }

    // ARTIST 0x822183E0 (DWARF CameraUtils.h:1234, :1235): the transform taken into the pivot's own yaw frame, pitched there
    // and brought back.
    inline void ApplyPitchAboutPointRads(Matrix44Affine& lTransformInOut, Vector3 lCentreOfRotation, VecFloat lElevationRads)
    {
        lTransformInOut.Pos() -= lCentreOfRotation;

        const Vector3        lFlatForward    = -Vector3(lTransformInOut.Pos().X(), rw::math::vpu::GetVecFloat_Zero(), lTransformInOut.Pos().Z());
        const Matrix44Affine lWorldYRotation = CreateLookAt(rw::math::vpu::GetVector3_Zero(), lFlatForward);

        lTransformInOut = lTransformInOut * rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lWorldYRotation);
        lTransformInOut = lTransformInOut * rw::math::vpu::Matrix44AffineFromXRotationAngle(lElevationRads);
        lTransformInOut = lTransformInOut * lWorldYRotation;

        lTransformInOut.Pos() += lCentreOfRotation;
    }

    // ARTIST 0x821F25B8 (DWARF CameraUtils.h:1271..:1278): the four corners of the near clip plane of a camera transform.
    inline void CalcNearClipCorners(const Matrix44Affine& lTransform, const VecFloat lNearClipDistance, const VecFloat lHorizontalFovDegs,
                             const VecFloat lAspectRatioReciprocal, Vector3* lpNearTopLeft, Vector3* lpNearTopRight,
                             Vector3* lpNearBottomLeft, Vector3* lpNearBottomRight)
    {
        const VecFloat lHorizontalHalfFOV  = lHorizontalFovDegs * rw::math::fpu::DEGREES_TO_RADIANS * rw::math::vpu::GetVecFloat_Half();
        const VecFloat lViewportHalfWidth  = rw::math::vpu::Tan(lHorizontalHalfFOV) * lNearClipDistance;
        const VecFloat lViewportHalfHeight = rw::math::vpu::Tan(lHorizontalHalfFOV) * lAspectRatioReciprocal * lNearClipDistance;

        const Vector3 lForward = lTransform.zAxis * lNearClipDistance;
        const Vector3 lUp      = lTransform.yAxis * lViewportHalfHeight;
        const Vector3 lLeft    = lTransform.xAxis * lViewportHalfWidth;
        const Vector3 lPos     = lTransform.wAxis;

        *lpNearTopLeft     = lPos + lForward + lLeft + lUp;
        *lpNearTopRight    = lPos + lForward - lLeft + lUp;
        *lpNearBottomLeft  = lPos + lForward + lLeft - lUp;
        *lpNearBottomRight = lPos + lForward - lLeft - lUp;
    }

    // ARTIST 0x82205558 (DWARF CameraUtils.h, locals :737..:740). The blend of two rotations that keeps turning about the axis
    // of the last frame: when the axis has flipped and the angle is past a quarter turn, it goes the long way round.
    inline Matrix33 DirectionPreservingSLerp(const Matrix33& lFrom, const Matrix33& lTo, const VecFloat lT, Vector3& lLastAxis,
                                      bool* lpbWasInvertedLastTime)
    {
        Matrix33 lReturnmatrix;
        Matrix33 lScratch;
        Vector3  lAxis;
        VecFloat lrAngle;

        CGS_ASSERT_AT(lpbWasInvertedLastTime != 0, "lpbWasInvertedLastTime != NULL", CGS_ARTIST_CAMERAUTILS_FILE, 742);

        if (lT <= 0.0f)
        {
            return lFrom;
        }
        else if (lT >= 1.0f)
        {
            return lTo;
        }

        lScratch = rw::math::vpu::Transpose(lFrom);
        lScratch = rw::math::vpu::Mult(lScratch, lTo);

        rw::math::vpu::QueryRotate(lScratch, lAxis, lrAngle);

        if (lrAngle < rw::math::fpu::MATRIX_MIN_SLERP_ANGLE)
        {
            Matrix33 lLerpmat(lTo.XAxis() - lFrom.XAxis(), lTo.YAxis() - lFrom.YAxis(), lTo.ZAxis() - lFrom.ZAxis());
            lLerpmat *= lT;

            lReturnmatrix.xAxis = rw::math::vpu::Normalize(lFrom.xAxis + lLerpmat.xAxis);
            lReturnmatrix.yAxis = rw::math::vpu::Normalize(lFrom.yAxis + lLerpmat.yAxis);
            lReturnmatrix.zAxis = rw::math::vpu::Normalize(lFrom.zAxis + lLerpmat.zAxis);

            lLastAxis = lAxis;
        }
        else
        {
            if (rw::math::vpu::Dot(lLastAxis, lAxis) < rw::math::vpu::GetVecFloat_Zero()
                && (lrAngle > rw::math::fpu::HALF_PI || *lpbWasInvertedLastTime))
            {
                lLastAxis     = -lAxis;
                lReturnmatrix = rw::math::vpu::Mult(lFrom, rw::math::vpu::Matrix33FromAxisRotationAngle(lAxis, (lrAngle - rw::math::fpu::TWO_PI) * lT));
                *lpbWasInvertedLastTime = true;
            }
            else
            {
                lLastAxis     = lAxis;
                lReturnmatrix = rw::math::vpu::Mult(lFrom, rw::math::vpu::Matrix33FromAxisRotationAngle(lAxis, lrAngle * lT));
                *lpbWasInvertedLastTime = false;
            }
        }

        return lReturnmatrix;
    }

    // ARTIST 0x82217C08 (DWARF CameraUtils.h, locals :815..:819). The same for a transform: no small-angle case, and the
    // position is lerped.
    inline Matrix44Affine DirectionPreservingSLerp(const Matrix44Affine& lFrom, const Matrix44Affine& lTo, const VecFloat lT,
                                            Vector3& lLastAxis, bool* lpbWasInvertedLastTime)
    {
        Matrix44Affine lReturnmatrix;
        Matrix44Affine lScratch;
        Vector3        lAxis;
        Vector3        lCentre;
        VecFloat       lrAngle;

        CGS_ASSERT_AT(lpbWasInvertedLastTime != 0, "lpbWasInvertedLastTime != NULL", CGS_ARTIST_CAMERAUTILS_FILE, 821);

        if (lT <= 0.0f)
        {
            return lFrom;
        }
        else if (lT >= 1.0f)
        {
            return lTo;
        }

        lScratch = rw::math::vpu::Mult(rw::math::vpu::Transpose(lFrom), lTo);

        rw::math::vpu::QueryRotate(lScratch, lAxis, lrAngle, lCentre);

        lReturnmatrix = lFrom;
        lReturnmatrix.wAxis.SetZero();

        if (rw::math::vpu::Dot(lLastAxis, lAxis) < rw::math::vpu::GetVecFloat_Zero()
            && (lrAngle > rw::math::fpu::HALF_PI || *lpbWasInvertedLastTime))
        {
            lLastAxis     = -lAxis;
            lReturnmatrix = rw::math::vpu::Mult(lReturnmatrix, rw::math::vpu::Matrix44AffineFromAxisRotationAngle(lAxis, (lrAngle - rw::math::fpu::TWO_PI) * lT));
            *lpbWasInvertedLastTime = true;
        }
        else
        {
            lLastAxis     = lAxis;
            lReturnmatrix = rw::math::vpu::Mult(lReturnmatrix, rw::math::vpu::Matrix44AffineFromAxisRotationAngle(lAxis, lrAngle * lT));
            *lpbWasInvertedLastTime = false;
        }

        lReturnmatrix.wAxis = lFrom.wAxis + (lTo.wAxis - lFrom.wAxis) * lT;

        return lReturnmatrix;
    }

    // DWARF CameraUtils.h:593.
    inline bool IsUnit(Vector3 lV)
    {
        return rw::math::vpu::IsSimilar(rw::math::vpu::MagnitudeSquared(lV), VecFloat(1.0f));
    }

    // ARTIST 0x82217270 (DWARF CameraUtils.h:653). The great circle between two unit vectors. Nearly opposed vectors have no
    // one circle, so the path is bent over a perpendicular: two offset arcs, blended by the same amount.
    inline Vector3 SafeSLerp(Vector3 lV0, Vector3 lV1, VecFloat lT)
    {
        CGS_ASSERT_STREAM_AT(IsUnit(lV0), "lV0 is not of unit length: " << lV0, CGS_ARTIST_CAMERAUTILS_FILE, 655);
        CGS_ASSERT_STREAM_AT(IsUnit(lV1), "lV1 is not of unit length: " << lV1, CGS_ARTIST_CAMERAUTILS_FILE, 656);

        lT = rw::math::vpu::Clamp(lT, VecFloat(0.0f), VecFloat(1.0f));

        VecFloat lDot = rw::math::vpu::Dot(lV0, lV1);
        if (lDot > rw::math::vpu::Cos(VecFloat(3.0543263f)))   // 0x82007C1C
        {
            return rw::math::vpu::SLerp(lV0, lV1, lT);
        }

        Vector3 lNonParallel            = FindNonParallelNormalisedVectorTo(lV0);
        Vector3 lNormalisedPerpendicular = rw::math::vpu::Normalize(rw::math::vpu::Cross(lV0, lNonParallel));

        VecFloat lGuaranteedToNotBeParallelT = rw::math::vpu::Cos(VecFloat(2.0f) * rw::math::fpu::VECTOR_MIN_SLERP_ANGLE);
        Vector3  lOffetV0 = rw::math::vpu::SLerp(lV0, lNormalisedPerpendicular, lGuaranteedToNotBeParallelT);
        Vector3  lOffetV1 = rw::math::vpu::SLerp(lV1, lNormalisedPerpendicular, lGuaranteedToNotBeParallelT);

        Vector3 lV2FromlOffetV1 = rw::math::vpu::SLerp(lV0, lOffetV1, lT);
        Vector3 lV2FromlOffetV0 = rw::math::vpu::SLerp(lOffetV0, lV1, lT);

        return rw::math::vpu::SLerp(lV2FromlOffetV1, lV2FromlOffetV0, lT);
    }

} // namespace Utils
} // namespace Camera
} // namespace BrnDirector

namespace BrnDirector { namespace Camera { namespace Utils {
// @ 0x821F22A0 -- CameraUtils.h:157/:160 range tripwires (both non-gating; the
// stores land in the asm order: data/target first, then the ideal amount and the
// zeroed live amount between the two guards).
inline void TransitionSmoother::Set(f32 lfValue, f32 lfLerpAmount0to1,
                             f32 lfLerpAmountLerpAmount0to1,
                             f32 lfSimilarityToleranceScale)
{
    mfData   = lfValue;
    mfTarget = lfValue;

    CGS_ASSERT_AT(lfLerpAmount0to1 >= 0.0f && lfLerpAmount0to1 <= 1.0f,
        "lfLerpAmount0to1 >= 0.0f && lfLerpAmount0to1 <= 1.0f",
            CGS_ARTIST_CAMERAUTILS_FILE, 157 /* ARTIST 0x821F2304 */);   // :157


    mfIdealLerpAmount = lfLerpAmount0to1;
    mfLerpAmount      = 0.0f;

    CGS_ASSERT_AT(lfLerpAmountLerpAmount0to1 >= 0.0f && lfLerpAmountLerpAmount0to1 <= 1.0f,
        "lfLerpAmountLerpAmount0to1 >= 0.0f && lfLerpAmountLerpAmount0to1 <= 1.0f",
            CGS_ARTIST_CAMERAUTILS_FILE, 160 /* ARTIST 0x821F2338 */);   // :160


    mfLerpAmountLerpAmount     = lfLerpAmountLerpAmount0to1;
    mfSimilarityToleranceScale = lfSimilarityToleranceScale;
}
}}}

#endif // GAMESOURCE_DIRECTOR_CAMERA_UTILS_CAMERA_UTILS_H
