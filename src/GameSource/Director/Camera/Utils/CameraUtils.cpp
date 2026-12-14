#include "GameSource/Director/Camera/Utils/CameraUtils.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Utils/CameraUtils.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "rw/math/fpu/scalar_operation.h"            // Tan / IsZero
#include "rw/math/vpu/vector3_operation.h"           // Subtract / Normalize / IsZero
#include "rw/math/vpu/vector2_operation.h"           // operator*= / operator- (GetSizeOnScreen, DWARF CameraUtils.cpp:110)
#include "rw/math/vpu/matrix44affine_operation.h"    // Mult / TransformPoint /
                                                     //   InverseOfMatrixWithOrthonormal3x3
#define CGS_ARTIST_CAMERAUTILS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\camera\\Utils/CameraUtils.h"
#include "GameSource/Director/Utils/BrnDirectorPostOfficeTypes.h"   // LineTestNearestPostBox (ResolveLineTestNearest...)
#include "SDKs/XboxMath/XMVectorSinCos.h"                        // XboxMath::XMVectorSinCos (ApplyPitchAboutPointRads)
#include "SDKs/EATech/include/rw/math/vpu/trig.h"                 // rw::math::vpu::ACos (GetPitchAboutPointRads)
#include "GameSource/Director/Camera/Utils/BrnConsoleVpu.h"       // ConsoleVpu::Dot3 / fused lanes (PointsWillPassEachOther)

#include <cmath>   // std::atan / std::acos / std::asin / std::sin / std::cos / std::fabs /
                   //   std::copysign

// BrnDirector::Camera::Utils -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (1 ledger function, class:BrnDirector::Camera::Utils::TransitionSmoother):
//   TransitionSmoother::Set @0x821F22A0
//
// Bodied here (5 ledger functions, class:BrnDirector::Camera::Utils -- FOV/zoom/pitch
// scalar math whose stores are cleanly recoverable):
//   GetZoomFromFOVDegs        @0x821F23E8
//   ConvertFOVDegsToLensLength@0x821F2530
//   Cycle                     @0x821F2378
//   GetFOVDegsFromZoom        @0x821F2490
//   GetPitchAboutPointRads    @0x82205A60
//
// Bodied here (2 ledger functions, class:BrnDirector::Camera::Utils -- the look-at basis
// builder, both overloads; see the KV_AXIS_* block below for the rodata attestation):
//   CreateLookAt(Vector3, Vector3)          @0x8220C4F8   (CameraUtils.cpp:704)
//   CreateLookAt(Vector3, Vector3, Vector3) @0x8220C960   (CameraUtils.cpp:767)
//
// Bodied here (3 ledger functions, class:BrnDirector::Camera::Utils -- the zoom/screen-fit
// trio the car-select orbit camera and Looker::Zoom both drive; ADDED 2026-08-01, all three
// were declaration-only and all three are on the live path):
//   GetSizeOnScreen                    @0x82221918   (360 asm lines)
//   GetFOVDegsToFitObjectToScreenSize  @0x8220C258   (80 asm lines)
//   CreateAdjustedLookAt               @0x82221EB8   (106 asm lines)
//
// Bodied here (1 ledger function, class:BrnDirector::Camera::Utils -- the Euler decomposition
// that feeds the fly-by camera's BANK; see the block comment at its definition for the
// branch-by-branch attestation):
//   EulerAnglesZXYFromMatrix44Affine        @0x82222180   (CameraUtils.cpp:453)
//
// Bodied here (1 ledger function, class:BrnDirector::Camera::Utils -- the ZXY Euler
// COMPOSER, i.e. the exact inverse of the decomposition above; ADDED 2026-08-02, it was
// declaration-only and it gated the whole chase-camera helper cluster plus BrnCameraShake.cpp):
//   RotateMatrix44AffineByEulerAnglesZXY    @0x82204F98   (CameraUtils.h:423)
//
// Bodied here (3 ledger functions, class:BrnDirector::Camera::Utils -- the scalar response
// curves BehaviourGameplayExternal::ApplySlideyEffects drives; ADDED 2026-08-02, and NONE of
// the three had a declaration anywhere in the tree before this. SineLerp alone is named as a
// blocker by four other committed camera TUs):
//   PositiveValueTendToLimit  @0x821F8B78 / PS3 @0x1B410   (CameraUtils.cpp:616)
//   TendToLimits(f32 x5)      NO X360 SYMBOL / PS3 @0x1B53C (CameraUtils.cpp:660) -- the
//                             X360 inlines it into every caller; see its own banner
//   SineLerp                  @0x8220CCB0 / PS3 @0x20AE4   (CameraUtils.cpp:808)
//
// DECLARATION-ONLY + FLAGGED (declared in CameraUtils.h, bodies not reconstructed --
// each is an inline VMX minimax / corner lattice / permute over UNATTESTED raw rodata
// coefficient constants; bodying them store-for-store would fabricate those
// tables, so they are left unbodied per the no-fabrication rule):
//   ApplyPitchAboutPointRads          @0x822183E0  -- BODIED 2026-09-28 (owner's list, lane L2), with
//       ResolveLineTestNearestUsingNormalStrict @0x8220CD58, at the end of this file. The entry below is kept as
//       the record of why it waited:
//   (was) ApplyPitchAboutPointRads    @0x822183E0  (Sin/Cos minimax, rodata 82000BD0..82000C60)
//       ⛔ ITS REASON IS THE ONE THAT JUST EXPIRED FOR ITS NEIGHBOUR -- DO NOT RE-QUOTE IT.
//       RotateMatrix44AffineByEulerAnglesZXY sat on this same list, citing this same rodata
//       range, and the coefficients turned out to be an implementation detail of sin and cos
//       that this file de-optimises to libm as a matter of course (see its definition below).
//       0x82000C60 is DUMPED as { pi, 2pi, 1/pi, 1/(2pi) } -- the range-reduction row, not a
//       coefficient table. What actually has to be recovered here is the pivot/compose order,
//       and nobody has tried. It stays on this list only because it has not been done, NOT
//       because it is blocked.
//   CalcNearClipCorners               @0x821F25B8  (XMVectorTan + VMX corner lattice)
//   FindNonParallelNormalisedVectorTo @0x822171B0  (the SECOND of its two returned constants
//                                                   is still unattested; unk_82181510 is now
//                                                   pinned -- see KV_AXIS_Y below)
//
// ⛔ CORRECTED 2026-08-01 -- CreateAdjustedLookAt and GetFOVDegsToFitObjectToScreenSize used
//   to sit in the list above, described as unbodiable "vrefp128 + vperm128 mask" and "two
//   vrefp128 Newton-refine reciprocals" blocks. THAT WAS A MISREADING OF WHAT THE VMX IS
//   DOING: neither reads a coefficient table. `vrefp128` + Newton-Raphson is a RECIPROCAL
//   (i.e. a divide, which the PC writes as `/`), and the `vperm` against unk_82CDA350 is the
//   tree's already-documented `Vector3(x, y, z)` construction mask, not data. There was
//   nothing to fabricate in either, and both are now bodied below.
//   THE LESSON GENERALISES: "unattested rodata" and "an addressing mode I have not decoded"
//   are different findings, and only the first one blocks a reconstruction. Anything still
//   on the list above should be re-read with that distinction in mind before it is trusted.

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{

namespace
{
    // Half a degree in radians (pi/360), for the two frustum helpers below (GetFrustum...: `lvFOV * KF_HALF_DEGS_TO_RADS`).
    // The FOV<->zoom conversions above them (GetZoomFromFOVDegs / GetFOVDegsFromZoom / ConvertFOVDegsToLensLength) write
    // `lfFOVDegs * DEGREES_TO_RADIANS * 0.5f` and `atan(..) * RADIANS_TO_DEGREES * 2.0f` at their uses (GetZoomFromFOVDegs's assert
    // text spells the first), which the XDK folds to the pooled literals ARTIST loads (0x82002518 = 0.0087266462,
    // 0x8200251C = 114.591559); a file-scope constant of either value is a symbol in .rdata and gets an anchor register,
    // which ARTIST's code there does not.
    const f32 KF_HALF_DEGS_TO_RADS = 0.0087266462f;

    // ConvertFOVDegsToLensLength floors the half-FOV tangent at 1e-4 before dividing, to
    // guard the reciprocal against a near-zero (very wide) FOV.
    const f32 KF_TAN_FLOOR = 1.0e-4f;

    // pi/2 -- GetPitchAboutPointRads returns (pi/2 - acos(dir.y)) == asin(dir.y).
    // Also the near-vertical gate and the den==0 arm of the Euler decomposition below;
    // DUMPED as flt_82001754 == 1.570796371 (and its negative flt_82005560).
    // KF_HALF_PI: rwmath's HALF_PI (fpu/constants.h:71; the unity's copy 0x82001754) at its uses

    // pi -- the den<0 arm of the Euler decomposition's atan2. DUMPED as
    // flt_8200174C == 3.141592741.
    // KF_PI: rwmath's PI (fpu/constants.h:65; the unity's copy 0x8200174C) at its uses

    // The +/-1 clamp band EulerAnglesZXYFromMatrix44Affine puts every source row through.
    // DUMPED as flt_820037C8 == -1 and flt_82001C98 == +1; the console's vmaxfp/vminfp
    // operands carry 0 in the fourth lane, which is why the w lane is pinned to 0 here.
    CGS_ALIGN(16) const f32 KA_KV_MINUS_ONE[4] = { -1.0f, -1.0f, -1.0f, 0.0f };
    CGS_ALIGN(16) const f32 KA_KV_PLUS_ONE[4] = { 1.0f, 1.0f, 1.0f, 0.0f };

    // ---- the identity-basis rodata block, DUMPED from the shipped image -----------------
    // Headless IDA 9.3 over BURNOUT_X360_ARTIST.XEX read 0x82181500..0x8218153F as four
    // consecutive 16-byte rows; only the first carries a symbol, and the other three are the
    // `unk_8218151x` sentinels several TUs in this tree still describe as "unattested":
    //
    //   0x82181500  rw::math::vpu::detail::gIVector   3F800000 00000000 00000000 00000000  {1,0,0,0}
    //   0x82181510  unk_82181510                      00000000 3F800000 00000000 00000000  {0,1,0,0}
    //   0x82181520  unk_82181520                      00000000 00000000 3F800000 00000000  {0,0,1,0}
    //   0x82181530  unk_82181530                      00000000 00000000 00000000 3F800000  {0,0,0,1}
    //
    // CreateLookAt reads exactly two of them: unk_82181510 lands where the three-argument
    // overload takes its explicit lUpVector (so it IS the default up axis), and unk_82181520
    // is the Z axis substituted when the eye->target direction is degenerate.
    CGS_ALIGN(16) const f32 KA_KV_AXIS_X[4] = { 1.0f, 0.0f, 0.0f, 0.0f };   // gIVector      @0x82181500
    CGS_ALIGN(16) const f32 KA_KV_AXIS_Y[4] = { 0.0f, 1.0f, 0.0f, 0.0f };   // unk_82181510  @0x82181510
    CGS_ALIGN(16) const f32 KA_KV_AXIS_Z[4] = { 0.0f, 0.0f, 1.0f, 0.0f };   // unk_82181520  @0x82181520

    // The tolerance every rw::math::vpu IsZero in this family is called with: the shipped
    // splat source flt_82001770 == 0x34000000 == 2^-23 == FLT_EPSILON. (The vendor header's
    // own default parameter is a looser 1e-6 placeholder, so the calls below pass this
    // explicitly rather than silently widening the degenerate band by ten times.)
    const f32 KF_VPU_EPSILON = 1.1920929e-07f;

    // ARTIST transplants the sign bit with VMX vand/vor.
    f32 CopyNativeSign(f32 lfMagnitude, f32 lfSign)
    {
        const __vector4 lvOnes = __vspltisw(-1);
        const __vector4 lvSignMask = __vslw(lvOnes, lvOnes);
        return __vsel(XMVectorReplicate(lfMagnitude), XMVectorReplicate(lfSign), lvSignMask).x;
    }

    // ---- the console's inlined vector atan2 --------------------------------------------
    // EulerAnglesZXYFromMatrix44Affine evaluates two quadrant-correct arctangents inline;
    // both expand to the SAME nine-instruction pattern (X360 0x82222374..0x822223E0 and
    // 0x82222404..0x82222438, and again in both degenerate arms at 0x82222534..0x8222255C).
    // The DecFIGS PS3 build attributes the identical block to the SDK's own vector arctan
    // (bits/atanf4.h + rw/math/vpu/detail/ps3/ppu/trig_operation_inline.h), so this is the
    // SDK helper, not hand-written code. Transcribed arm for arm:
    //
    //   base = XMVectorATan(num * Reciprocal(den))
    //   vcmpgtfp(0, den) -> vsel :  if (den <  0)  base += copysign(pi,   num)
    //   vcmpeqfp(0, den) -> vsel :  if (den == 0)  base  = copysign(pi/2, num)
    //
    // (the sign transplant is the literal `vand` of num against the 0x80000000 mask followed
    // by `vor` into the constant -- i.e. copysign, including for a negative zero numerator.)
    //
    // ⚠️ NOT std::atan2: for den == 0 the console hands back +/-pi/2 even when the numerator
    // is also zero, where std::atan2(0,0) is 0. That divergence is preserved deliberately --
    // it is the console's own degenerate answer.
    // FLAG (PC-platform, numeric): the console's `Reciprocal` is a vrefp estimate refined by
    // one Newton-Raphson step (`t = 1 - e*d ; e*t + e`, asm 0x82222364/0x82222368) and its
    // XMVectorATan is a minimax polynomial. Both are de-optimised here to the exact divide and
    // std::atan -- the standing convention of this tree (see rw/math/vpu/vector3_operation.h's
    // Normalize). Tighter than the console, never looser.
    f32 ATan2(f32 lfNumerator, f32 lfDenominator)
    {
        if (lfDenominator == 0.0f)
            return CopyNativeSign(rw::math::fpu::HALF_PI, lfNumerator);

        const f32 lfAngle = std::atan(lfNumerator / lfDenominator);

        if (lfDenominator < 0.0f)
            return lfAngle + CopyNativeSign(rw::math::fpu::PI, lfNumerator);

        return lfAngle;
    }
} // namespace

// @ 0x821F22A0 -- CameraUtils.h:157/:160 range tripwires (both non-gating; the
// stores land in the asm order: data/target first, then the ideal amount and the
// zeroed live amount between the two guards).
void TransitionSmoother::Set(f32 lfValue, f32 lfLerpAmount0to1,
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

// CameraUtils.h:130 -- aim the smoother at a new value WITHOUT snapping to it (Set() above is
// the snapping form: it assigns mfData as well). One store; the console inlines it everywhere,
// so there is no standalone symbol and nothing to transcribe. `Update(dt)` is what walks
// mfData toward mfTarget and is still its own (declared-only) ledger function -- until it
// lands, a smoother that has only been given a target holds its Set() value, which is the
// conservative direction (a target with no chase never overshoots).
void TransitionSmoother::SetTarget(f32 lfTarget)
{
    mfTarget = lfTarget;
}

// @ 0x821F2378 -- wrap a value into [lo, hi) after adding a step (unsigned modular cycle).
// Guards lo < hi (CameraUtils.h:340). The __twllei on (hi-lo)==0 is the compiler-inserted
// divide-by-zero trap for the modulo below, not a separate assert.
u32 Cycle(u32 luValue, u32 luInclusiveLowerBound, u32 luExclusiveUpperBound, u32 luStep)
{
    CGS_ASSERT_AT(luInclusiveLowerBound < luExclusiveUpperBound,
        "luInclusiveLowerBound < luExclusiveUpperBound",
            CGS_ARTIST_CAMERAUTILS_FILE, 340 /* ARTIST 0x821F23A4 */);


    return (luValue - luInclusiveLowerBound + luStep)
               % (luExclusiveUpperBound - luInclusiveLowerBound)
           + luInclusiveLowerBound;
}

// @ 0x821F23E8 -- map a field-of-view (degrees) to a zoom scalar: zoom = 1 / tan(fov*pi/360).
// Asserts the tangent is non-zero before dividing (CameraUtils.h:559). The console evaluates
// tan twice (once for the guard, once for the reciprocal); one value here is identical.
f32 GetZoomFromFOVDegs(f32 lfFOVDegs)
{
    // ARTIST evaluates the tangent twice (0x821F2408 for the guard, 0x821F2468 for the reciprocal), the
    // product held in f31 across both; the assert is CameraUtils.h:559.
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(rw::math::fpu::Tan(lfFOVDegs * rw::math::fpu::DEGREES_TO_RADIANS * 0.5f)),
                  "!rw::math::fpu::IsZero(rw::math::fpu::Tan(lfFOVDegs * rw::math::fpu::DEGREES_TO_RADIANS * 0.5f))",
                  CGS_ARTIST_CAMERAUTILS_FILE, 559 /* ARTIST 0x821F244C */);

    return 1.0f / rw::math::fpu::Tan(lfFOVDegs * rw::math::fpu::DEGREES_TO_RADIANS * 0.5f);
}

// @ 0x821F2490 -- map a zoom scalar to a field-of-view in degrees: fov = atan(1/zoom) * (2*180/pi).
// Asserts the zoom is non-zero (CameraUtils.h:577).
f32 GetFOVDegsFromZoom(f32 lfZoom)
{
    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lfZoom), "!rw::math::fpu::IsZero(lfZoom)",
        CGS_ARTIST_CAMERAUTILS_FILE, 577 /* ARTIST 0x821F24E0; DWARF CameraUtils.h:575 */);

    return std::atan(1.0f / lfZoom) * rw::math::fpu::RADIANS_TO_DEGREES * 2.0f;
}

// @ 0x821F2530 -- convert a field-of-view (degrees) to a 35mm-equivalent lens length.
//   lensLength = (filmSize * 12) / (2 * tan(fovDegs * pi/360)), with the tangent floored at
//   1e-4 to guard the divide. Used by BrnDirector::DebugComponent::RenderHUD.
f32 ConvertFOVDegsToLensLength(f32 lfFOVDegs, f32 lfFilmSize)
{
    f32 lfTanfOV = rw::math::vpu::Tan(VecFloat(lfFOVDegs * rw::math::fpu::DEGREES_TO_RADIANS * 0.5f));   // DWARF CameraUtils.h:1150 local lfTanfOV; ARTIST 0x821F2560 bl XMVectorTan
    if (lfTanfOV <= 0.0f)
        lfTanfOV = KF_TAN_FLOOR;

    return (lfFilmSize * 12.0f) / (lfTanfOV * 2.0f);
}

// @ 0x82205A60 -- DWARF CameraUtils.h:1204..1209 (declared `extern const VecFloat GetPitchAboutPointRads(Vector3, Vector3)`).
//   The elevation of the centre->point direction: pi/2 - acos(normalised.y). The result is a VecFloat splat
//   (ARTIST ends with a `vspltw` of the stored word); the arc-cosine is rwmath's VecFloat ACos (`bl XMVectorACos`
//   with the splatted y in v1, 0x82205B24). Asserts the direction is non-zero (CameraUtils.h:1205).
const VecFloat GetPitchAboutPointRads(Vector3 lCentreOfRotation, Vector3 lRotatedPoint)
{
    const Vector3 lCentreToPoint = rw::math::vpu::Subtract(lRotatedPoint, lCentreOfRotation);

    CGS_ASSERT_AT(!rw::math::vpu::IsZero(lCentreToPoint), "!IsZero(lCentreToPoint)", CGS_ARTIST_CAMERAUTILS_FILE, 1205);

    const Vector3 lCentreToPointNormalised = rw::math::vpu::Normalize(lCentreToPoint);
    const VecFloat lCentreToPointNormalisedDotUp = lCentreToPointNormalised.GetY();
    const VecFloat lElevation = rw::math::fpu::HALF_PI - rw::math::vpu::ACos(lCentreToPointNormalisedDotUp);
    return lElevation;
}
// ----------------------------------------------------------------------------------------
// @ 0x8220C4F8 -- CameraUtils.cpp:704. Build the world look-at frame for an eye looking at a
// target, using the world up axis. THE single gate inside
// TrafficLaneTruck::CalcTransformFromLanePosition, and the basis builder ~30 director call
// sites share (xrefs_to lists BehaviourRig / BehaviourDebugFlyWorld / BehaviourGyroCam /
// TrafficLaneTruck::Update + MoveAlongTrafficLane{Forwards,Backwards} / ArbStatePostEvent /
// RaceCarEntityModule::SpawnRaceCar ...).
//
// The console body is one straight-line VMX pipeline; it is transcribed here operation for
// operation from the raw instruction stream, not from the fused pseudocode:
//
//   v123 = lEyePosition (v1)      v127 = lTargetPosition (v2)      r28 = the sret pointer
//   0x8220C51C..0x8220C5A4  IsValid(lEyePosition)      -- 3x vspltw128+vcmpeqfp. (x==x NaN test)
//   0x8220C5A8..0x8220C628  IsValid(lTargetPosition)
//   0x8220C630  vsubfp128 v13, v127, v123              -- lDirection = target - eye
//   0x8220C648..0x8220C674  IsZero(lDirection, flt_82001770)
//                             vandc against vslw128(-1,-1)==0x80000000  == per-lane fabs;
//                             vrlimi128 v11,v0,1,1 copies lane x into lane w so the w lane
//                             cannot poison the vcmpgtfp. "none set" (CR6 bit 2) test;
//                           -> if none of |x|,|y|,|z| exceeds the tolerance, jump to the
//                              fallback at 0x8220C720.
//   0x8220C678..0x8220C6B8  vmsum3fp128 dot3 + vrsqrtefp + TWO Newton-Raphson refinements
//                             (vnmsubfp t = 1 - d*e^2 ; vmaddfp e' = e + 0.5*e*t), then
//                             vmulfp128 v127 = lDirection * e''      == Normalize(lDirection)
//   0x8220C6BC..0x8220C71C  IsValid(the normalised Z) -- and if it is NOT valid, fall through
//                             into the SAME fallback (this overload substitutes silently; the
//                             three-argument one below asserts instead).
//   0x8220C720  v127 = unk_82181520 == {0,0,1,0}
//   0x8220C72C..0x8220C750  lXaxis = Cross(unk_82181510 /*{0,1,0,0}*/, lZaxis)
//                             the SDK permute form: yzx(a*yzx(b) - yzx(a)*b).
//   0x8220C754..0x8220C7B0  IsZero -> gIVector {1,0,0,0}, else the same rsqrt+2NR Normalize.
//   0x8220C82C  assert IsValid(lXaxis)                                        (:741)
//   0x8220C848..0x8220C860  lYaxis = Cross(lZaxis, lXaxis)  -- NOT normalised: Z and X are
//                             already orthonormal, so their cross is unit by construction.
//   0x8220C8C8  assert IsValid(lYaxis)                                        (:745)
//   0x8220C914  assert !IsZero(lYaxis)                                        (:746)
//   0x8220C934..0x8220C94C  stvx128 rows: [+0x00]=lXaxis [+0x10]=lYaxis [+0x20]=lZaxis
//                                         [+0x30]=lEyePosition
//
// FLAG (PC-platform, numeric): the console's reciprocal square root is a vrsqrtefp estimate
// refined by exactly two Newton-Raphson steps; the vendor Normalize this calls is the
// de-optimised exact 1/sqrt (the standing convention of vendor/renderware/include/rw/math/vpu/
// vector3_operation.h). The result is a touch TIGHTER than the console's, never looser.
// FLAG: Cross() clears the w lane, where the console leaves the permute residue there; every
// consumer reads xyz only (the affine rows are direction rows).
Matrix44Affine CreateLookAt(Vector3 lEyePosition, Vector3 lTargetPosition)
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lEyePosition), "IsValid(lEyePosition)", CGS_ARTIST_FILE, 706);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTargetPosition), "IsValid(lTargetPosition)", CGS_ARTIST_FILE, 707);

    const Vector3 lDirection = rw::math::vpu::Subtract(lTargetPosition, lEyePosition);

    Vector3 lZaxis = Vector3(__lvx(KA_KV_AXIS_Z, 0));
    if (!rw::math::vpu::IsZero(lDirection, KF_VPU_EPSILON))
    {
        const Vector3 lNormalisedDirection = rw::math::vpu::Normalize(lDirection);
        if (rw::math::vpu::IsValid(lNormalisedDirection))
            lZaxis = lNormalisedDirection;
    }

    Vector3 lXaxis = rw::math::vpu::Cross(Vector3(__lvx(KA_KV_AXIS_Y, 0)), lZaxis);
    if (rw::math::vpu::IsZero(lXaxis, KF_VPU_EPSILON))
        lXaxis = Vector3(__lvx(KA_KV_AXIS_X, 0));
    else
        lXaxis = rw::math::vpu::Normalize(lXaxis);

    CGS_ASSERT_AT(rw::math::vpu::IsValid(lXaxis), "IsValid(lXaxis)", CGS_ARTIST_FILE, 741);

    const Vector3 lYaxis = rw::math::vpu::Cross(lZaxis, lXaxis);

    CGS_ASSERT_AT(rw::math::vpu::IsValid(lYaxis), "IsValid(lYaxis)", CGS_ARTIST_FILE, 745);
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(lYaxis, KF_VPU_EPSILON), "!IsZero(lYaxis)", CGS_ARTIST_FILE, 746);

    Matrix44Affine lLookAt;
    lLookAt.xAxis = lXaxis;
    lLookAt.yAxis = lYaxis;
    lLookAt.zAxis = lZaxis;
    lLookAt.wAxis = lEyePosition;
    return lLookAt;
}

// ----------------------------------------------------------------------------------------
// @ 0x8220C960 -- CameraUtils.cpp:767. The same builder with an explicit up axis (the exported
// symbol is `sub_8220C960`; it is this overload, pinned by its assert line numbers 0x30B/0x319/
// 0x31D == 779/793/797 and by the fact that its v3 argument occupies exactly the slot the
// two-argument form fills with unk_82181510).
//
//   v122 = lEyePosition (v1)   v2 = lTargetPosition   v123 = lUpVector (v3)   r25 = sret
//   0x8220C990  vsubfp128 v127, v2, v122            -- lDirection = target - eye
//   0x8220C998..0x8220C9C0  IsZero(lDirection) -> the unk_82181520 fallback at 0x8220CA08
//   0x8220C9C4..0x8220CA00  the rsqrt + 2x Newton-Raphson Normalize -> v126 = lZaxis
//   0x8220CA14..0x8220CAFC  assert IsValid(lZaxis) -- and unlike the two-argument overload
//                             there is NO silent substitution here: the failure path builds a
//                             CgsDev message stream, appends the PRE-normalised direction
//                             (`sub_82203F70` with v1 = v127) and fires at line :779.
//   0x8220CB00..0x8220CB24  lXaxis = Cross(lUpVector, lZaxis)
//   0x8220CB28..0x8220CB94  IsZero -> gIVector, else Normalize
//   0x8220CC00  assert IsValid(lXaxis)                                        (:793)
//   0x8220CC1C..0x8220CC3C  lYaxis = Cross(lZaxis, lXaxis)
//   0x8220CC64  assert !IsZero(lYaxis)                                        (:797)
//   0x8220CC84..0x8220CC9C  rows [+0x00]=lXaxis [+0x10]=lYaxis [+0x20]=lZaxis [+0x30]=eye
//
// (this overload does NOT re-check IsValid(lYaxis) -- only !IsZero.)
// FLAG: the :779 assert's console text is streamed ("Invalid Z Axis after normalisation,
// pre-normalised: " followed by the pre-normalise direction). CGS_ASSERT takes a plain literal,
// so the streamed vector is dropped from the message; the predicate is unchanged.
Matrix44Affine CreateLookAt(Vector3 lEyePosition, Vector3 lTargetPosition, Vector3 lUpVector)
{
    const Vector3 lDirection = rw::math::vpu::Subtract(lTargetPosition, lEyePosition);

    Vector3 lZaxis = Vector3(__lvx(KA_KV_AXIS_Z, 0));
    if (!rw::math::vpu::IsZero(lDirection, KF_VPU_EPSILON))
        lZaxis = rw::math::vpu::Normalize(lDirection);

    CGS_ASSERT(rw::math::vpu::IsValid(lZaxis),
               "Invalid Z Axis after normalisation, pre-normalised: ");

    Vector3 lXaxis = rw::math::vpu::Cross(lUpVector, lZaxis);
    if (rw::math::vpu::IsZero(lXaxis, KF_VPU_EPSILON))
        lXaxis = Vector3(__lvx(KA_KV_AXIS_X, 0));
    else
        lXaxis = rw::math::vpu::Normalize(lXaxis);

    CGS_ASSERT(rw::math::vpu::IsValid(lXaxis), "IsValid(lXaxis)");

    const Vector3 lYaxis = rw::math::vpu::Cross(lZaxis, lXaxis);

    CGS_ASSERT(!rw::math::vpu::IsZero(lYaxis, KF_VPU_EPSILON), "!IsZero(lYaxis)");

    Matrix44Affine lLookAt;
    lLookAt.xAxis = lXaxis;
    lLookAt.yAxis = lYaxis;
    lLookAt.zAxis = lZaxis;
    lLookAt.wAxis = lEyePosition;
    return lLookAt;
}

// ----------------------------------------------------------------------------------------
// ⭐ @0x82222180 -- CameraUtils.cpp:453. The ZXY Euler angles (radians) of an affine's
// rotation. THE gate that was holding the fly-by's camera BANK: TrafficLaneTruck::Update
// feeds it the frame-to-frame relative rotation and the road-runner behaviour rolls the
// camera by the resulting yaw rate.
//
// Read off the raw instruction stream (the pseudocode fuses the two degenerate arms):
//
//   0x822221A4..0x82222218  the three ROTATION rows are each clamped lane-wise into
//                             [-1, +1]: vmaxfp against {-1,-1,-1,0} (flt_820037C8) then
//                             vminfp against {+1,+1,+1,0} (flt_82001C98). The translation
//                             row is never loaded.
//   0x8222221C..0x82222264  the "keep last frame" arm: only when lpLastAngles is non-null
//                             AND | |zAxis.y| - 1 | < lfVerticalComparisonEpsilon, i.e. the
//                             frame is within epsilon of straight up/down, where the yaw and
//                             roll are not separable. Returns *lpLastAngles VERBATIM.
//   0x82222268..0x82222294  pitch = XMVectorASin(-zAxis.y)   -> lane x  (vrlimi128 mask 8)
//   0x822222BC / 0x822222FC the two-sided gate on that pitch: pi/2 > pitch > -pi/2
//                             (flt_82001754 / flt_82005560, both dumped).
//   0x8222232C..0x822223E8    normal arm, yaw : atan2(zAxis.x, zAxis.z) -> lane y (mask 4/3)
//   0x822223EC..0x8222243C    normal arm, roll: atan2(xAxis.y, yAxis.y) -> lane z (mask 2/2)
//   0x82222440 / 0x822224B0   the two DEGENERATE arms -- the compiler duplicated one body
//                             into two stack-slot allocations; both compute the identical
//                             pair: yaw = atan2(xAxis.z, xAxis.x) and roll = 0
//                             (flt_82001CC0). At the poles the roll is folded into the yaw,
//                             which is exactly what that substitution says.
//
// ⚠️ VMX128 OPERAND-ORDER NOTE (a correction to the rule this tree recorded with SLerp):
// IDA prints the PLAIN VMX `vnmsubfp` in architectural order, so 0x82222470's
// `vnmsubfp v13, v0, v13, v12` really is `vB - vA*vC`. The VMX128 forms are NOT the same
// shape -- `vnmsubfp128 vD, vA, vB` is `vD -= vA*vB` and `vmaddcfp128 vD, vA, vB` is
// `vD = vA*vD + vB`, with IDA printing the implied vD as an extra operand. Both are pinned
// by the reciprocal idiom at 0x82222364/0x8222236C, which only reads as `t = 1 - e*d` and
// `num * (1/den)` under that reading.
//
// FLAG (PC-platform, numeric): XMVectorASin is the console's minimax polynomial; std::asin
// is the exact form, the same de-optimisation the rest of this file already applies. The
// clamp above guarantees the argument is in range, so there is no domain risk.
// FLAG (lane w): the console never writes the fourth lane -- it loads the result register
// from an uninitialised stack slot and vrlimi128s only lanes x/y/z into it, so the w lane is
// whatever residue was there. Pinned to 0 here rather than propagating indeterminate bits;
// every consumer reads xyz only (IsValid / GetLocalAngularVelocity().y).
Vector3 EulerAnglesZXYFromMatrix44Affine(Matrix44Affine lIn, Vector3* lpLastAngles,
                                         f32 lfVerticalComparisonEpsilon)
{
    const Vector3 lXaxis = rw::math::vpu::Min(rw::math::vpu::Max(lIn.xAxis, Vector3(__lvx(KA_KV_MINUS_ONE, 0))),
                                              Vector3(__lvx(KA_KV_PLUS_ONE, 0)));
    const Vector3 lYaxis = rw::math::vpu::Min(rw::math::vpu::Max(lIn.yAxis, Vector3(__lvx(KA_KV_MINUS_ONE, 0))),
                                              Vector3(__lvx(KA_KV_PLUS_ONE, 0)));
    const Vector3 lZaxis = rw::math::vpu::Min(rw::math::vpu::Max(lIn.zAxis, Vector3(__lvx(KA_KV_MINUS_ONE, 0))),
                                              Vector3(__lvx(KA_KV_PLUS_ONE, 0)));

    if (lpLastAngles != 0
        && std::fabs(std::fabs(lZaxis.mV.y) - 1.0f) < lfVerticalComparisonEpsilon)
    {
        return *lpLastAngles;
    }

    Vector3 lEulerAngles;
    lEulerAngles.mV.x = std::asin(-lZaxis.mV.y);
    lEulerAngles.mV.w = 0.0f;

    if (rw::math::fpu::HALF_PI > lEulerAngles.mV.x && lEulerAngles.mV.x > -rw::math::fpu::HALF_PI)
    {
        lEulerAngles.mV.y = ATan2(lZaxis.mV.x, lZaxis.mV.z);
        lEulerAngles.mV.z = ATan2(lXaxis.mV.y, lYaxis.mV.y);
    }
    else
    {
        lEulerAngles.mV.y = ATan2(lXaxis.mV.z, lXaxis.mV.x);
        lEulerAngles.mV.z = 0.0f;
    }

    return lEulerAngles;
}

// ----------------------------------------------------------------------------
// RotateMatrix44AffineByEulerAnglesZXY  @0x82204F98 / PS3 @0xA9780   (368 asm lines)
//
// Callers: BehaviourGameplayExternal's CalculateCameraTransform (twice) and ApplyJumpEffects
// (once), BrnCameraShake.cpp, and BrnPerlinShakeController / BrnBehaviourDebugFlyWorld /
// BrnLooker.
//
// The console body is almost entirely an inlined XMVectorSinCos minimax polynomial. The
// coefficients are an implementation detail OF sin and cos, and de-optimising a console
// minimax to the exact libm form is the standing convention of this file -- already applied
// to XMVectorASin and XMVectorATan inside EulerAnglesZXYFromMatrix44Affine directly above,
// and to vrsqrtefp/vrefp in Normalize and OrthoNormalize3x3.
//
// WHAT THE ASM ACTUALLY IS, and how each claim below was settled:
//
//   * THE ANGLE LANES. Three SinCos evaluations, in source order Y, X, Z -- the console
//     splats lane 1 first (0x82204F9C), lane 0 second (0x82205134), lane 2 third
//     (0x82205328). So lEulerAngles is {x = pitch, y = yaw, z = roll}, which is also what
//     the two DebugFlyWorld call sites pass ({0, mfYaw, 0} and {mfPitch, mfYaw, mfRoll}).
//
//   * THE RANGE REDUCTION IS DUMPED, not inferred: v30/v29 are lanes 3 and 1 of the 16-byte
//     row at 0x82000C60, read out of the shipped image as
//         {3.1415927, 6.2831855, 0.31830987, 0.15915494} == {pi, 2pi, 1/pi, 1/(2pi)}
//     and the idiom at 0x82204FD0..0x82205024 is `x - 2pi * vrfin(x * (1/(2pi)))`. std::sin
//     and std::cos do their own (better) argument reduction, so this drops out.
//     ⚠️ Only the reduction row is attested; 0x82000BD0..0x82000C50 (the minimax
//     coefficients themselves) read as UNMAPPED in the .id1 -- which is exactly why they are
//     not transcribed and exactly why they do not need to be.
//
//   * THE THREE ELEMENTARY MATRICES, read off the vperm/vrlimi128 packing store-for-store:
//         Ry rows: ( cosY, 0, -sinY ) ( 0, 1, 0 ) ( sinY, 0, cosY )    0x82205190..0x822051B8
//         Rx rows: ( 1, 0, 0 ) ( 0, cosX, sinX ) ( 0, -sinX, cosX )    0x822052B0..0x822052F0
//         Rz rows: ( cosZ, sinZ, 0 ) ( -sinZ, cosZ, 0 ) ( 0, 0, 1 )    0x82205454..0x8220549C
//     Every one of the three has a ZERO fourth row (each is built by vperm-ing the zero
//     register), which is why the composed rotation contributes no translation below.
//
//   * THE COMPOSITION ORDER, which is the only thing in here that was ever real work:
//         lRotation = Mult(Rz, Mult(Rx, Ry))          [row-major, i.e. Z applied first]
//         lrMatrix  = Mult(lrMatrix, lRotation)
//     The inner product is at 0x822052EC..0x82205378 (Rx's rows broadcast against Ry's rows)
//     and the outer at 0x8220547C..0x822054E8 (Rz's rows against that product).
//
//   * ⭐ AND IT ROUND-TRIPS. EulerAnglesZXYFromMatrix44Affine directly above is this
//     function's exact inverse, so the order is TESTABLE rather than arguable. Composing the
//     three rows above in this order gives
//         zAxis = ( cosX*sinY, -sinX, cosX*cosY )
//         xAxis.y = sinZ*cosX ,  yAxis.y = cosZ*cosX
//     and the inverse reads back exactly pitch = asin(-zAxis.y), yaw = atan2(zAxis.x,
//     zAxis.z), roll = atan2(xAxis.y, yAxis.y) -- which is, line for line, what the
//     committed decomposition does. No other ordering of the three closes that loop.
//
// ⚠️ THE TRANSLATION ROW IS ROTATED TOO, AND THAT IS NOT A TRANSCRIPTION SLIP. The console
//   loads all FOUR rows (r3, r3+0x10, r3+0x20, r3+0x30 at 0x82205440..0x822054F4) and stores
//   all four back (0x822054F8..0x8220554C); the w row goes through the same
//   `row.x*R0 + row.y*R1 + row.z*R2 + R3` cascade as the other three, with R3 == 0. So this
//   is the plain affine product `lrMatrix * lRotation`, and a matrix with a non-zero
//   position has that position swung about the WORLD ORIGIN. Callers that want an in-place
//   re-orientation must hand it a matrix whose Pos() is zero (DebugFlyWorld does exactly
//   that: it SetIdentity()s a scratch frame first). Preserved deliberately -- it is the
//   console's own behaviour, and Looker's fixed-look-offset path depends on whatever it
//   produces.
//
// The implementation below uses the original SDK VMX SinCos and full four-lane row operations.
// ----------------------------------------------------------------------------
namespace
{
    struct NativeAffineRows { __vector4 x, y, z, w; };

    __vector4 RotateDirectionRow(__vector4 row, const NativeAffineRows& right)
    {
        __vector4 v = __vmulfp(__vspltw(row, 0), right.x);
        v = __vmaddfp(__vspltw(row, 1), right.y, v);
        return __vmaddfp(__vspltw(row, 2), right.z, v);
    }

    NativeAffineRows MultiplyNativeRows(const NativeAffineRows& left, const NativeAffineRows& right)
    {
        NativeAffineRows out;
        out.x = RotateDirectionRow(left.x, right);
        out.y = RotateDirectionRow(left.y, right);
        out.z = RotateDirectionRow(left.z, right);
        __vector4 v = __vmaddfp(__vspltw(left.w, 0), right.x, right.w);
        v = __vmaddfp(__vspltw(left.w, 1), right.y, v);
        out.w = __vmaddfp(__vspltw(left.w, 2), right.z, v);
        return out;
    }
}

// ARTIST 0x82204F98 uses three SDK VMX SinCos kernels, then multiplies
// the Y, X and Z rotation rows and the input in the observed fused order.
void RotateMatrix44AffineByEulerAnglesZXY(Matrix44Affine& lrMatrix, Vector3 lEulerAngles)
{
    __vector4 sy, cy, sx, cx, sz, cz;
    XMVectorSinCos(&sy, &cy, __vspltw(lEulerAngles.mV, 1));
    XMVectorSinCos(&sx, &cx, __vspltw(lEulerAngles.mV, 0));
    XMVectorSinCos(&sz, &cz, __vspltw(lEulerAngles.mV, 2));
    const __vector4 zero = __vspltisw(0);
    const __vector4 ones = __vspltisw(-1);
    const __vector4 sign = __vslw(ones, ones);
    const __vector4 one = __vcfsx(__vspltisw(1), 0);
    CGS_ALIGN(16) static const u32 sMask[4] = {
        0x00010203u, 0x14151617u, 0x00010203u, 0x00010203u
    };
    const __vector4 mask = __lvx(sMask, 0);

    NativeAffineRows y;
    y.x = __vrlimi(__vperm(cy, zero, mask), __vxor(sy, sign), 2, 0);
    y.y = __vrlimi(__vperm(zero, one, mask), zero, 2, 0);
    y.z = __vrlimi(__vperm(sy, zero, mask), cy, 2, 0);
    y.w = zero;

    NativeAffineRows x;
    x.x = __vrlimi(__vperm(one, zero, mask), zero, 2, 0);
    x.y = __vrlimi(__vperm(zero, cx, mask), sx, 2, 0);
    x.z = __vrlimi(__vperm(zero, __vxor(sx, sign), mask), cx, 2, 0);
    x.w = zero;

    NativeAffineRows z;
    z.x = __vrlimi(__vperm(cz, sz, mask), zero, 2, 0);
    z.y = __vrlimi(__vperm(__vxor(sz, sign), cz, mask), zero, 2, 0);
    z.z = __vrlimi(__vperm(zero, zero, mask), one, 2, 0);
    z.w = zero;

    const NativeAffineRows rotation = MultiplyNativeRows(z, MultiplyNativeRows(x, y));
    NativeAffineRows input;
    input.x = lrMatrix.xAxis.mV;
    input.y = lrMatrix.yAxis.mV;
    input.z = lrMatrix.zAxis.mV;
    input.w = lrMatrix.wAxis.mV;
    const NativeAffineRows out = MultiplyNativeRows(input, rotation);
    lrMatrix.xAxis.mV = out.x;
    lrMatrix.yAxis.mV = out.y;
    lrMatrix.zAxis.mV = out.z;
    lrMatrix.wAxis.mV = out.w;
}

// ============================================================================
// THE ZOOM / SCREEN-FIT TRIO -- BODIED 2026-08-01 (orbit-camera wave).
//
// All three were DECLARATION-ONLY, and all three are on the live car-select path:
// BehaviourRotateAboutVehicle::Update calls GetSizeOnScreen and
// GetFOVDegsToFitObjectToScreenSize twice each and CreateAdjustedLookAt once, per frame.
// (Looker::Zoom is the console's other caller of the first two.)
// ============================================================================

// ----------------------------------------------------------------------------
// GetSmallestDifferenceBetweenDegsAngles @0x821F8868   (71 asm lines)
//
// The signed shortest arc (degrees) from lfFromDegs to lfToDegs, wrapped into [-180, 180].
// BODIED 2026-08-01 (orbit-camera wave): it was declaration-only, and it is the last callee
// standing between CameraSphericalRotationController::Update (the car-select free-look stick)
// and a clean link.
//
//   0x821F8884  fsubs f31, f2, f1                       -- the raw delta, TO minus FROM
//   0x821F8894  the |delta| >= 360 gate; inside it, `* (1/360)` (flt_82004920) then
//               fctiwz/fcfid/frsp -- a TRUNCATION toward zero, not a round -- then
//               `fnmsubs f31, f0, f30, f31` == delta - trunc(delta/360) * 360
//   0x821F88D8  assert "(lrAngle < 360.0f) && (lrAngle > -360.0f)"   CameraUtils.cpp:535
//   0x821F890C  if (delta >  180) delta -= 360;  else if (delta < -180) delta += 360;
//   0x821F8938  assert "(lrAngle <= 180.0f) && (lrAngle >= -180.0f)" CameraUtils.cpp:546
//
// ⚠️ THE TWO ASSERTS ARE NOT REDUNDANT AND ARE NOT THE SAME TEST: the first is STRICT on both
//   ends (< 360 / > -360) and the second is INCLUSIVE (<= 180 / >= -180). Reproduced exactly.
// ⚠️ The half-open wrap is asymmetric on purpose: a delta of exactly +180 is left alone
//   (the test is `> 180`) while exactly -180 is also left alone (`< -180`), so both ends of
//   the band survive and the second assert passes either way.
// ----------------------------------------------------------------------------
f32 GetSmallestDifferenceBetweenDegsAngles(f32 lfFromDegs, f32 lfToDegs)
{
    const f32 KF_FULL_TURN_DEGS     = 360.0f;    // flt_82004928
    const f32 KF_NEG_FULL_TURN_DEGS = -360.0f;   // flt_82004924
    const f32 KF_RECIP_FULL_TURN    = 0.0027777778f;  // flt_82004920 == 1/360
    const f32 KF_HALF_TURN_DEGS     = 180.0f;    // flt_820025FC
    const f32 KF_NEG_HALF_TURN_DEGS = -180.0f;   // flt_820048B4

    f32 lfAngle = lfToDegs - lfFromDegs;

    if (lfAngle >= KF_FULL_TURN_DEGS || lfAngle <= KF_NEG_FULL_TURN_DEGS)
    {
        // `fctiwz` truncates toward zero, so this is the sign-preserving remainder.
        const f32 lfTurns = static_cast<f32>(static_cast<s32>(lfAngle * KF_RECIP_FULL_TURN));
        lfAngle -= lfTurns * KF_FULL_TURN_DEGS;
    }

    CGS_ASSERT_AT(lfAngle < KF_FULL_TURN_DEGS && lfAngle > KF_NEG_FULL_TURN_DEGS,
        "(lrAngle < 360.0f) && (lrAngle > -360.0f)",
            CGS_ARTIST_FILE, 535 /* ARTIST 0x821F88F8 */);            // .cpp:535


    if (lfAngle > KF_HALF_TURN_DEGS)
    {
        lfAngle -= KF_FULL_TURN_DEGS;
    }
    else if (lfAngle < KF_NEG_HALF_TURN_DEGS)
    {
        lfAngle += KF_FULL_TURN_DEGS;
    }

    CGS_ASSERT_AT(lfAngle <= KF_HALF_TURN_DEGS && lfAngle >= KF_NEG_HALF_TURN_DEGS,
        "(lrAngle <= 180.0f) && (lrAngle >= -180.0f)",
            CGS_ARTIST_FILE, 546 /* ARTIST 0x821F8950 */);          // .cpp:546


    return lfAngle;
}

// ----------------------------------------------------------------------------
// GetSmallestDifferenceBetweenRadAngles(f32, f32) @0x821F8988 / PS3 @0x37EA4  (75 asm lines)
//
// ⭐⭐ ADDED 2026-08-02 (chase-camera helper wave). This was named by the predecessor wave as
// THE one link dependency of BehaviourGameplayExternal::Update that does not live in that
// file -- Update calls the Vector3 overload at BehaviourGameplayExternal.cpp:337 and neither
// overload was declared anywhere in the tree. The only sibling that existed was the DEGREES
// scalar above.
//
// It is that sibling, term for term, with 2*PI where it has 360 and PI where it has 180 --
// which is itself the cross-check, since the two were transcribed from different asm four
// days apart and land on the same shape:
//   0x821F89B8  fsubs f31, f29, f30                      -- the raw delta, TO minus FROM
//   0x821F89BC  the |delta| >= 2*PI gate (>= flt_82001C94 == +6.2831855, or
//               <= flt_82004980 == -6.2831855)
//   0x821F89D8  `* flt_82001C90` (== 0.15915494 == 1/(2*PI)) then fctiwz/fcfid/frsp -- a
//               TRUNCATION toward zero, not a round -- then
//               `fnmsubs f31, f13, f0, f31` == delta - trunc(delta/2PI) * 2PI
//   0x821F8A00  the first assert, CameraUtils.cpp:578 (0x242). ⚠️ ITS TEXT IS NOT A LITERAL:
//               the console STREAMS it ("Angle: " << angle << " From: " << from << " To: "
//               << to << "\n") through gpcMessageBuffer and passes the built buffer to
//               FireAssert. The condition is the strict band, exactly as in the degs sibling.
//   0x821F8B04  if (delta >  PI /*flt_8200174C*/) delta -= 2PI;
//               else if (delta < -PI /*flt_82004964*/) delta += 2PI;
//   0x821F8B30  assert "(lrAngle <= rw::math::PI) && (lrAngle >= -rw::math::PI)"
//               CameraUtils.cpp:589 (0x24D) -- this one IS a literal, and it names the
//               constant, which is how we know flt_8200174C is rw::math::PI and not a
//               coincidental 3.14159.
// Every constant above was read out of the image with scratchpad\afw_id1b.py, not inferred.
//
// ⚠️ THE TWO ASSERTS ARE NOT THE SAME TEST (same trap as the degs sibling): the first is
// STRICT on both ends, the second INCLUSIVE. Reproduced exactly. Both non-gating.
// ----------------------------------------------------------------------------
f32 GetSmallestDifferenceBetweenRadAngles(f32 lfFromRads, f32 lfToRads)
{
    const f32 KF_FULL_TURN_RADS     =  6.2831855f;    // flt_82001C94 == 2*PI
    const f32 KF_NEG_FULL_TURN_RADS = -6.2831855f;    // flt_82004980
    const f32 KF_RECIP_FULL_TURN    =  0.15915494f;   // flt_82001C90 == 1/(2*PI)
    const f32 KF_PI                 =  3.1415927f;    // flt_8200174C == rw::math::PI
    const f32 KF_NEG_PI             = -3.1415927f;    // flt_82004964

    f32 lfAngle = lfToRads - lfFromRads;

    if (lfAngle >= KF_FULL_TURN_RADS || lfAngle <= KF_NEG_FULL_TURN_RADS)
    {
        // `fctiwz` truncates toward zero, so this is the sign-preserving remainder.
        const f32 lfTurns = static_cast<f32>(static_cast<s32>(lfAngle * KF_RECIP_FULL_TURN));
        lfAngle -= lfTurns * KF_FULL_TURN_RADS;
    }

    // .cpp:578 -- streamed message, strict band. Non-gating (the console's next instruction
    // reads lfAngle regardless).
    CGS_ASSERT(lfAngle < KF_FULL_TURN_RADS && lfAngle > KF_NEG_FULL_TURN_RADS, "Angle");

    if (lfAngle > KF_PI)
    {
        lfAngle -= KF_FULL_TURN_RADS;
    }
    else if (lfAngle < KF_NEG_PI)
    {
        lfAngle += KF_FULL_TURN_RADS;
    }

    CGS_ASSERT_AT(lfAngle <= KF_PI && lfAngle >= KF_NEG_PI,
               "(lrAngle <= rw::math::PI) && (lrAngle >= -rw::math::PI)", CGS_ARTIST_FILE, 589);   // .cpp:589

    return lfAngle;
}

// ----------------------------------------------------------------------------
// GetSmallestDifferenceBetweenRadAngles(Vector3, Vector3) PS3 @0x382E0   (60 asm lines)
//
// Three calls to the scalar overload, one per lane, permuted back into a vector.
// Store-for-store from the PS3 asm (this overload is fully inlined away in the X360 build,
// so DecFIGS is the only witness -- and it is an unambiguous one, because every one of the
// three `bl`s targets the scalar overload by name):
//   0x38348..0x38378  lane X: f1 = lFromRads.x, f2 = lToRads.x  -> call
//   0x38384..0x383EC  lane Y: same pair, vperm'd into result lane 1
//                             (VectorPermuteConstant<4,1,2,3> then <0,4,2,3>)
//   0x383F8..0x38464  lane Z: same pair, vperm'd into result lane 2
//                             (VectorPermuteConstant<0,1,4,3>)
//
// ⚠️ THE W LANE IS NEVER WRITTEN. The console `lvx v31, 0, r29` loads the (uninitialised)
// sret buffer and only ever vperms lanes 0/1/2 into it -- the three permute constants above
// each keep source lane 3. Reproduced by leaving lResult.w alone rather than zeroing it,
// which would be an invention. (Every caller in this cluster consumes X/Y/Z only.)
// ----------------------------------------------------------------------------
Vector3 GetSmallestDifferenceBetweenRadAngles(Vector3 lFromRads, Vector3 lToRads)
{
    Vector3 lResult;
    lResult.mV.x = GetSmallestDifferenceBetweenRadAngles(lFromRads.mV.x, lToRads.mV.x);
    lResult.mV.y = GetSmallestDifferenceBetweenRadAngles(lFromRads.mV.y, lToRads.mV.y);
    lResult.mV.z = GetSmallestDifferenceBetweenRadAngles(lFromRads.mV.z, lToRads.mV.z);
    return lResult;
}

// ----------------------------------------------------------------------------
// PositiveValueTendToLimit @0x821F8B78 / PS3 @0x1B410   (DWARF CameraUtils.cpp:616)
// ADDED 2026-08-02 (final-helpers wave). ~30 asm lines, of which ~20 are the three asserts.
//
// The saturating response curve the chase camera's slide/drift offsets are shaped by. It is
// a Michaelis-Menten / hyperbola: strictly increasing, asymptotic to lrLimit, and reaching
// exactly HALF of lrLimit at lrValueIn == lrValueForHalfway -- which is the whole point of
// the second parameter's name and the check that this decode is the right one.
//
// asm walk (f1 = lrValueIn, f2 = lrValueForHalfway, f3 = lrLimit):
//   0x821F8BAC  assert lrValueIn >= 0.0f                                 (.cpp:618)
//   0x821F8BD0  assert lrValueForHalfway > 0.0f                          (.cpp:643)
//   0x821F8BF4  fdivs f30, f31, f30            -- lrX = in / halfway
//   0x821F8C04  fadds f31, f30, 1.0f           -- lrX + 1
//   0x821F8C0C  the IsZero band test on that sum, then                   (.cpp:645)
//               assert "!rw::math::fpu::IsZero(lrX+1.0f)"
//   0x821F8C54  fdivs f0, f30, f31 ; fmuls f1, f0, f28
//
// ⚠️ THE THIRD ASSERT'S BAND *IS* rw::math::fpu::IsZero, not a hand-rolled epsilon: the two
// bounds it compares against are flt_82001770 == +1.1920929e-07 and flt_82002514 ==
// -1.1920929e-07, both DUMPED, and that is exactly the vendor header's KF_IS_ZERO_TOLERANCE.
// Spelled as the call the assert text names rather than as two literals.
// ⚠️ All three asserts are NON-GATING (the console falls straight through into the divide).
// ⚠️ PARAMETER NAMES are the DWARF's own (the PS3 export carries them on f1/f2/f3).
// ----------------------------------------------------------------------------
f32 PositiveValueTendToLimit(f32 lrValueIn, f32 lrValueForHalfway, f32 lrLimit)
{
    CGS_ASSERT_AT(lrValueIn >= 0.0f, "lrValueIn >= 0.0f", CGS_ARTIST_FILE, 618);                    // .cpp:618
    CGS_ASSERT_AT(lrValueForHalfway > 0.0f, "lrValueForHalfway > 0.0f", CGS_ARTIST_FILE, 643);      // .cpp:643

    const f32 lrX = lrValueIn / lrValueForHalfway;

    CGS_ASSERT_AT(!rw::math::fpu::IsZero(lrX + 1.0f),   // .cpp:645
               "!rw::math::fpu::IsZero(lrX+1.0f)",
               CGS_ARTIST_FILE, 645);

    return (lrX / (lrX + 1.0f)) * lrLimit;
}

// ----------------------------------------------------------------------------
// TendToLimits(f32 x5) PS3 @0x1B53C   (DWARF CameraUtils.cpp:660)
// ADDED 2026-08-02 (final-helpers wave). SIX instructions on PS3, both arms a TAIL BRANCH
// into PositiveValueTendToLimit -- so the whole function is "fold the sign away, then pick
// which of the two authored response pairs applies".
//
//   0x1B540  fcmpu cr7, lrValueIn, 0.0 ; cror eq = gt|eq ; bne -> the negative arm
//   0x1B54C  (>= 0)  fmr f2, f4 ; fmr f3, f5  -- swap the POS pair into the callee's slots
//   0x1B558  (<  0)  fneg f1, f1              -- and keep the NEG pair already in place
//
// ⚠️ NO X360 SYMBOL AT ALL: the X360 ARTIST build inlines this into every caller. That is
// not a gap, it is the corroboration -- BehaviourGameplayExternal::ApplySlideyEffects
// contains two verbatim expansions of exactly this shape (@0x822262E4 and @0x822263EC,
// each an `fcmpu`/`blt` around an `fneg` and two `fmr`/`lfs` pairs feeding one
// PositiveValueTendToLimit call), and reading those is how that helper's arguments were
// separated. Two builds, one function.
// ⚠️ THE NEG PAIR COMES FIRST in the signature and the two are easy to transpose. The
// console's own `fmr f2, f4` / `fmr f3, f5` in the >= 0 arm is what fixes it: f2/f3 are the
// slots PositiveValueTendToLimit reads, so f2/f3 must be the NEGATIVE pair and f4/f5 the
// POSITIVE one. DecFIGS names all five.
// ----------------------------------------------------------------------------
f32 TendToLimits(f32 lrValueIn,
                 f32 lrNegValueForHalfway, f32 lrNegLimit,
                 f32 lrPosValueForHalfway, f32 lrPosLimit)
{
    if (lrValueIn >= 0.0f)
    {
        return PositiveValueTendToLimit(lrValueIn, lrPosValueForHalfway, lrPosLimit);
    }

    return PositiveValueTendToLimit(-lrValueIn, lrNegValueForHalfway, lrNegLimit);
}

// ----------------------------------------------------------------------------
// SineLerp @0x8220CCB0 / PS3 @0x20AE4   (DWARF CameraUtils.cpp:808)
// ADDED 2026-08-02 (final-helpers wave). ~25 asm lines.
//
// A cosine-eased lerp: ordinary Lerp(from, to, t) with the parameter first pushed through
// the classic smooth-step-by-cosine remap, so the blend starts and ends with zero slope.
//
// asm walk (f1 = lfFrom, f2 = lfTo, f3 = lfParameter):
//   0x8220CCE0  assert lfParameter >= 0.0f && lfParameter <= 1.0f     (.cpp:810)
//   0x8220CD14  lfs flt_8200174C (PI, DUMPED 3.1415927) ; fmuls f1, f30, f0
//   0x8220CD1C  bl cos                       <- a REAL libm call in the shipped X360 image,
//                                               not an inlined XMVectorSinCos minimax
//   0x8220CD24  lfs flt_82001DA0 == 0.5      ; fsubs f13, f28, f29  == lfTo - lfFrom
//   0x8220CD30  fadds f12, f12, 1.0f
//   0x8220CD34  fnmsubs f0, f12, 0.5f, 1.0f  == 1 - (cos + 1) * 0.5
//   0x8220CD38  fmadds f1, f0, f13, f29      == lfFrom + t * (lfTo - lfFrom)
//
// ⭐ THE REMAP IS PINNED BY ITS ENDPOINTS, not by pattern-matching: p=0 -> 1-(1+1)/2 = 0,
// p=1 -> 1-(-1+1)/2 = 1, p=0.5 -> 1-(0+1)/2 = 0.5. Any sign slip breaks one of the three.
// ⚠️ The assert is NON-GATING, and its bound is INCLUSIVE at both ends.
// ⚠️ NOTE FOR CALLERS: an out-of-range parameter does not clamp -- it extrapolates through
// the cosine, which is why the assert exists at all.
// ----------------------------------------------------------------------------
f32 SineLerp(f32 lfFrom, f32 lfTo, f32 lfParameter)
{
    const f32 KF_PI = 3.1415927f;   // flt_8200174C == rw::math::PI

    CGS_ASSERT_AT(lfParameter >= 0.0f && lfParameter <= 1.0f,
        "lfParameter >= 0.0f && lfParameter <= 1.0f",
            CGS_ARTIST_FILE, 810 /* ARTIST 0x8220CCF8 */);               // .cpp:810

    const f32 lfEased = 1.0f - (std::cos(lfParameter * KF_PI) + 1.0f) * 0.5f;

    return lfFrom + lfEased * (lfTo - lfFrom);
}

// ----------------------------------------------------------------------------
// ExponentialLerp @0x821F8C78   (DWARF CameraUtils.cpp:840 -- the assert line)
//
// The second of BehaviourInterpolate's four blend mappings (linear / SineLerp /
// ExponentialLerp / the k^100 curve). A SYMMETRIC exponential S-curve: each half is a
// pow() ramp mirrored about (0.5, 0.5), so it starts and ends far flatter than SineLerp.
//
// asm walk (f1 = lfFrom stored at arg_14, f2 = lfTo stored at arg_1C, f31 = f3 = param):
//   0x821F8CAC  assert lfParameter >= 0.0f && lfParameter <= 1.0f      (.cpp:840)
//   0x821F8CE8  fcmpu f31, f30(=0.5)   ; bgt -> the upper arm
//   -- lower arm (param <= 0.5), 0x821F8D04 --
//     fnmsubs f2, f31, f0(=100.0), f13(=50.0)   == 50.0 - param*100.0
//     bl sub_82C09970                           == pow(dbl_820049D8, that)
//     frsp f0, f1 ; fmuls f0, f0, f30           == (f32)pow(...) * 0.5
//   -- upper arm (param > 0.5), 0x821F8D18 --
//     fmsubs  f2, f31, f0(=100.0), f13(=50.0)   == param*100.0 - 50.0
//     bl sub_82C09970
//     frsp f0, f1 ; fnmsubs f0, f0, f30, f29    == 1.0 - (f32)pow(...) * 0.5
//   -- the tail, 0x821F8D28..0x821F8D58 -- the lerp, done in VMX on splatted scalars:
//     vsubfp  v13, v13, v0     == lfTo - lfFrom
//     vmaddfp v0, v13, v0, v12 == lfFrom + eased * (lfTo - lfFrom)
//
// EVERY CONSTANT DUMPED from the decrypted ARTIST image, not read off the pseudocode's
// printed decimals (file_off = 0x3000 + vaddr - 0x82000000, big-endian):
//   flt_820049E0 = 0x42C80000 = 100.0f      flt_82001B04 = 0x42480000 = 50.0f
//   flt_82001DA0 = 0x3F000000 = 0.5f        flt_82001C98 = 0x3F800000 = 1.0f
//   dbl_820049D8 = 0x3FE99999A0000000 = 0.800000011920929 -- a DOUBLE, and exactly the
//                  double value of the float 0.8f, which is why it is spelled as a
//                  widened 0.8f below rather than as a decimal literal.
//
// ⚠ THE BASE IS RAISED IN DOUBLE PRECISION AND THE RESULT ROUNDED TO SINGLE (`frsp`)
//   BEFORE the 0.5 scale -- pow() is the double-precision libm one (sub_82C09970 takes the
//   base in f1 and the exponent in f2 and returns in f1). Doing the whole thing in f32
//   would drift at the flat ends where pow(0.8, 50) ~= 1.4e-5.
// ⚠ THE TWO ARMS MEET EXACTLY: at param == 0.5 both reduce to pow(0.8, 0) * 0.5 == 0.5
//   (the upper arm as 1.0 - 0.5). The <= / > split is the console's `bgt`, i.e. 0.5 itself
//   takes the LOWER arm.
// ⚠ The assert is NON-GATING and inclusive at both ends, exactly as in SineLerp; an
//   out-of-range parameter extrapolates rather than clamping.
// ----------------------------------------------------------------------------
f32 ExponentialLerp(f32 lfFrom, f32 lfTo, f32 lfParameter)
{
    const f64 KD_EXPONENTIAL_BASE = static_cast<f64>(0.8f);  // dbl_820049D8
    const f32 KF_EXPONENT_SCALE   = 100.0f;                  // flt_820049E0
    const f32 KF_EXPONENT_BIAS    = 50.0f;                   // flt_82001B04
    const f32 KF_HALF             = 0.5f;                    // flt_82001DA0
    const f32 KF_ONE              = 1.0f;                    // flt_82001C98

    CGS_ASSERT_AT(lfParameter >= 0.0f && lfParameter <= 1.0f,                 // .cpp:840
               "lfParameter >= 0.0f && lfParameter <= 1.0f", CGS_ARTIST_FILE, 840);

    f32 lfEased;
    if (lfParameter > KF_HALF)
    {
        const f32 lfExponent = lfParameter * KF_EXPONENT_SCALE - KF_EXPONENT_BIAS;
        const f32 lfPower    = static_cast<f32>(std::pow(KD_EXPONENTIAL_BASE,
                                                        static_cast<f64>(lfExponent)));
        lfEased = KF_ONE - lfPower * KF_HALF;
    }
    else
    {
        const f32 lfExponent = KF_EXPONENT_BIAS - lfParameter * KF_EXPONENT_SCALE;
        const f32 lfPower    = static_cast<f32>(std::pow(KD_EXPONENTIAL_BASE,
                                                        static_cast<f64>(lfExponent)));
        lfEased = lfPower * KF_HALF;
    }

    return lfFrom + lfEased * (lfTo - lfFrom);
}

// ----------------------------------------------------------------------------
// DirectionPreservingSLerp @0x82205558   (322 asm lines, DWARF CameraUtils.h:742)
//
// The orientation blend the whole camera-interpolation family sits on. An ordinary slerp
// re-derives the rotation axis every frame from the CURRENT pair of orientations; when the
// blend passes through a half turn that axis flips sign and the camera visibly snaps to the
// short way round. This one remembers the axis it used last frame and, when the freshly
// extracted one points the other way, deliberately takes the LONG way (angle - 2*pi) so the
// rotation keeps going in the same direction.
//
// asm walk (r3 = sret, r4 = lrFrom, r5 = lrTo, r6 = lrLastAxis, r7 = lrbWasInverted, v1 = t):
//   0x822055A8  assert lpbWasInvertedLastTime != NULL                  (CameraUtils.h:742)
//   0x822055D8  vcmpgefp128. 0, t   -> t <= 0: copy lrFrom's three rows out and return
//   0x82205618  vcmpgefp128. t, 1   -> t >= 1: copy lrTo's three rows out and return
//   0x82205660..0x822056D8  a vmrghw/vmrglw TRANSPOSE of lrFrom, then a row cascade against
//                           lrTo == R = lrFrom^T * lrTo, the relative rotation
//   0x822056E0  QueryRotate(R, &axis, &angle)
//   0x82205708  vcmpgtfp. 0.034906585, angle   -> the SMALL-ANGLE arm
//   ... otherwise the axis-memory arm, then out = lrFrom * RotationAxis(axis, angle')
//   0x822058xx  store the three result rows to the sret
//
// ⭐ THE ROUND TRIP IS THE PROOF OF THE DECODE, and it is exact at both ends:
//   t == 0 -> lrFrom (the early-out), and the general path also gives lrFrom * I.
//   t == 1 -> lrTo   (the early-out), and the general path gives
//             lrFrom * R == lrFrom * lrFrom^T * lrTo == lrTo.
// Getting the multiply order backwards (R = lrTo * lrFrom^T, or out = M * lrFrom) breaks
// one of those two, which is what pinned the order rather than pattern-matching.
//
// ⚠️ THE SMALL-ANGLE ARM IS NOT A SLERP AT ALL. Under ~2 degrees the console abandons the
// axis/angle form entirely and does a COMPONENTWISE LERP of the three basis rows, then
// re-normalises each one (three separate vmsum3fp128 + vrsqrtefp + two-Newton pipelines).
// That is cheaper and better conditioned than an axis extracted from a near-identity matrix,
// where the antisymmetric part is all rounding noise. It also means the axis memory is NOT
// consulted on this path.
// ⚠️ THE INVERSION TEST HAS TWO CLAUSES AND BOTH MATTER: the axis is only inverted when it
// has flipped relative to the remembered one (dot < 0) AND EITHER the rotation is more than
// a quarter turn OR it was already inverted last frame. The second disjunct is the latch
// that keeps a long blend consistent once it has committed to the long way round; dropping
// it makes the camera flip back mid-transition, which is exactly the artefact this function
// is named for.
// ⚠️ THE THREE ANGLE CONSTANTS ARE DUMPED, not derived: 0.034906585 (2 degrees in radians,
// the same threshold rw's own Matrix44Affine SLerp uses), 1.5707964 (pi/2) and 6.2831855
// (2*pi).
// ----------------------------------------------------------------------------
Matrix33 DirectionPreservingSLerp(const Matrix33& lrFrom, const Matrix33& lrTo,
                                  Vector3& lrLastAxis, bool& lrbWasInvertedLastTime,
                                  VecFloat lvT)
{
    const f32 KF_SMALL_ANGLE_RADS = 0.034906585f;   // 2 degrees
    const f32 KF_QUARTER_TURN     = 1.5707964f;     // pi/2
    const f32 KF_FULL_TURN        = 6.2831855f;     // 2*pi

    CGS_ASSERT_AT(&lrbWasInvertedLastTime != 0, "lpbWasInvertedLastTime != NULL", CGS_ARTIST_CAMERAUTILS_FILE, 742);   // h:742

    // The genuine SDK VecFloat exposes the broadcast scalar through operator f32().
    const f32 lfT = lvT;

    // 0x822055D8 / 0x82205618 -- the two early-outs, both plain three-row copies.
    if (0.0f >= lfT)
    {
        return lrFrom;
    }
    if (lfT >= 1.0f)
    {
        return lrTo;
    }

    // R = lrFrom^T * lrTo -- the rotation that carries lrFrom onto lrTo.
    Matrix44Affine lFromAffine;
    lFromAffine.xAxis = lrFrom.xAxis;
    lFromAffine.yAxis = lrFrom.yAxis;
    lFromAffine.zAxis = lrFrom.zAxis;
    {
        const Vector3 lAggregateValue(0.0f, 0.0f, 0.0f);
        lFromAffine.wAxis = lAggregateValue;
    }

    Matrix44Affine lToAffine;
    lToAffine.xAxis = lrTo.xAxis;
    lToAffine.yAxis = lrTo.yAxis;
    lToAffine.zAxis = lrTo.zAxis;
    {
        const Vector3 lAggregateValue(0.0f, 0.0f, 0.0f);
        lToAffine.wAxis = lAggregateValue;
    }

    // The console's transpose is the vmrghw/vmrglw lane merge; for an orthonormal basis the
    // SDK's orthonormal inverse is the same 3x3 (its translation lane is computed from a zero
    // position here and then never read).
    const Matrix44Affine lFromTranspose =
        rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lFromAffine);
    const Matrix44Affine lRelative = rw::math::vpu::Mult(lFromTranspose, lToAffine);

    Vector3 lAxis;
    f32     lfAngle = 0.0f;
    rw::math::vpu::QueryRotate(lRelative, lAxis, lfAngle);

    Matrix33 lResult;

    if (KF_SMALL_ANGLE_RADS > lfAngle)
    {
        // 0x82205720..0x822057F0 -- componentwise lerp of the three rows, each renormalised.
        lResult.xAxis = Normalize(Lerp(lrFrom.xAxis, lrTo.xAxis, lfT));
        lResult.yAxis = Normalize(Lerp(lrFrom.yAxis, lrTo.yAxis, lfT));
        lResult.zAxis = Normalize(Lerp(lrFrom.zAxis, lrTo.zAxis, lfT));

        // The console still refreshes the remembered axis on this path (`stvx128 v11, r0,
        // r22`), so a later frame that leaves the small-angle band has something to compare
        // against rather than a stale axis from before the blend.
        lrLastAxis = lAxis;
        return lResult;
    }

    // ---- the axis-memory arm -------------------------------------------------------------
    const f32 lfDotWithLast = rw::math::vpu::Dot(lrLastAxis, lAxis);

    f32 lfBlendedAngle;
    if (0.0f > lfDotWithLast &&
        (lfAngle > KF_QUARTER_TURN || lrbWasInvertedLastTime))
    {
        // Take the long way round, and remember that we did.
        lrLastAxis              = rw::math::vpu::Mult(lAxis, -1.0f);   // the vxor sign flip
        lfBlendedAngle          = (lfAngle - KF_FULL_TURN) * lfT;
        lrbWasInvertedLastTime  = true;
    }
    else
    {
        lrLastAxis              = lAxis;
        lfBlendedAngle          = lfAngle * lfT;
        lrbWasInvertedLastTime  = false;
    }

    const Matrix44Affine lStep = rw::math::vpu::Matrix44AffineFromAxisRotationAngle(
        lAxis, Vector4(lfBlendedAngle, lfBlendedAngle, lfBlendedAngle, lfBlendedAngle));

    const Matrix44Affine lRotated = rw::math::vpu::Mult(lFromAffine, lStep);

    lResult.xAxis = lRotated.xAxis;
    lResult.yAxis = lRotated.yAxis;
    lResult.zAxis = lRotated.zAxis;
    return lResult;
}

// ----------------------------------------------------------------------------
// DirectionPreservingSLerp(Matrix44Affine) @0x82217C08   (501 asm lines, CameraUtils.h:821)
//
// The AFFINE overload of the direction-preserving slerp -- the one
// CameraInterpolationController::Update selects for interpolation METHOD 0 (the plain camera
// slerp, as opposed to method 1's rotate-about-pivot). It is the same idea as the Matrix33
// overload above and shares its axis memory, but it differs in two ways that matter:
//
//   1. IT CARRIES A TRANSLATION. Four rows in, four rows out, and the fourth is a PLAIN
//      LERP -- never slerped, never normalised (asm 0x82218xxx tail:
//          lvx128 v11, From+0x30 ; lvx128 v10, To+0x30
//          vsubfp v0, v10, v11 ; vmaddcfp128 v0, t, v0, v11 ; stvx128 v0, out+0x30
//      i.e. From.wAxis + t * (To.wAxis - From.wAxis)).
//   2. THERE IS NO SMALL-ANGLE ARM. The Matrix33 overload drops to a componentwise row lerp
//      under ~2 degrees; this one has no such branch at all (the 0.034906585 constant does
//      not appear anywhere in the function). Every non-degenerate blend goes through
//      axis/angle. Adding the shortcut "for consistency" would be a divergence.
//
// Everything else matches the Matrix33 overload store for store: the same
// lpbWasInvertedLastTime assert (at :821 rather than :742), the same two early-outs (t <= 0
// copies From, t >= 1 copies To -- all FOUR rows in this overload), the same
// R = From^T * To relative rotation, and the same inversion latch (dot against the
// remembered axis < 0, AND either the angle exceeds pi/2 or we were already inverted, then
// take angle - 2*pi and remember it).
//
// ⚠️ THE CONSOLE REACHES THE AXIS/ANGLE EXTRACTION THROUGH sub_82216510 @0x82216510
// (210 asm lines), NOT through QueryRotate. That helper has the same two callees as
// QueryRotate (XMVectorATan and rw::math::vpu::QueryRotateDegenerateUnitAxis) and publishes
// THREE outputs -- the axis, the angle, and a third value this call site never reads (its
// other caller, rw::math::vpu::SLerp @0x82216858, is what consumes it). Since the two values
// this path does use are exactly QueryRotate's pair, the extraction is expressed through
// QueryRotate here rather than duplicating it. FLAG: if sub_82216510's third output is ever
// found to differ from QueryRotate's arithmetic on some input, this is the site to revisit.
//
// ⚠️ THE ROTATION MATRIX IS BUILT INLINE at the console (the vsubfp 1-cos / three T*axis
// multiplies / vperm+vrlimi assembly near the tail) rather than through a call. That is the
// standard axis-angle-to-matrix construction, which is what
// Matrix44AffineFromAxisRotationAngle already is; using it changes no arithmetic.
// ----------------------------------------------------------------------------
Matrix44Affine DirectionPreservingSLerp(const Matrix44Affine& lrFrom, const Matrix44Affine& lrTo,
                                        Vector3& lrLastAxis, bool& lrbWasInvertedLastTime,
                                        VecFloat lvT)
{
    const f32 KF_QUARTER_TURN = 1.5707964f;     // pi/2
    const f32 KF_FULL_TURN    = 6.2831855f;     // 2*pi

    CGS_ASSERT(&lrbWasInvertedLastTime != 0, "lpbWasInvertedLastTime != NULL");   // h:821

    const f32 lfT = lvT;

    // The two early-outs copy all FOUR rows (asm 0x82217C70 / 0x82217CC0).
    if (0.0f >= lfT)
    {
        return lrFrom;
    }
    if (lfT >= 1.0f)
    {
        return lrTo;
    }

    // R = lrFrom^T * lrTo, the relative rotation. (Only the 3x3 of R is consulted below;
    // the console computes a fourth row here too and then never reads it.)
    const Matrix44Affine lFromTranspose =
        rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lrFrom);
    const Matrix44Affine lRelative = rw::math::vpu::Mult(lFromTranspose, lrTo);

    Vector3 lAxis;
    f32     lfAngle = 0.0f;
    rw::math::vpu::QueryRotate(lRelative, lAxis, lfAngle);

    const f32 lfDotWithLast = rw::math::vpu::Dot(lrLastAxis, lAxis);

    f32 lfBlendedAngle;
    if (0.0f > lfDotWithLast &&
        (lfAngle > KF_QUARTER_TURN || lrbWasInvertedLastTime))
    {
        lrLastAxis             = rw::math::vpu::Mult(lAxis, -1.0f);
        lfBlendedAngle         = (lfAngle - KF_FULL_TURN) * lfT;
        lrbWasInvertedLastTime = true;
    }
    else
    {
        lrLastAxis             = lAxis;
        lfBlendedAngle         = lfAngle * lfT;
        lrbWasInvertedLastTime = false;
    }

    const Matrix44Affine lStep = rw::math::vpu::Matrix44AffineFromAxisRotationAngle(
        lAxis, Vector4(lfBlendedAngle, lfBlendedAngle, lfBlendedAngle, lfBlendedAngle));

    Matrix44Affine lResult = rw::math::vpu::Mult(lrFrom, lStep);

    // The fourth row is a PLAIN LERP -- see the banner. Mult above already wrote a wAxis
    // (lrFrom's translation put through lStep); this overwrites it, which is what the
    // console's separate tail store does.
    lResult.wAxis = Lerp(lrFrom.wAxis, lrTo.wAxis, lfT);

    return lResult;
}

// ----------------------------------------------------------------------------
// GetSizeOnScreen @0x82221918   (360 asm lines)
//
// The on-screen footprint of an oriented AABB, in NORMALISED SCREEN FRACTIONS: project all
// eight corners through the camera and return the width/height of their screen-space bounds.
//
// ---- asm walk (r30 = &lCameraTransform, r29 = &lTargetTransform, r5..r8 = the AABB) ----
//   0x82221970..0x82221998  lvFOV * (pi/180) * 0.5 -> XMVectorTan   == tan(half FOV)
//   0x8222199C..0x82221A40  vrefp128 + 2x Newton on lvAspect, times that tangent
//                             == tan(half FOV) / aspect, the vertical half-extent at unit depth
//   0x822219C8..0x82221AE0  six vmrghw/vmrglw (the 3x3 transpose) + `vsubfp v12, 0, camPos`
//                             + two vmaddfp cascades == the target transform expressed in
//                             CAMERA space, i.e. Mult(target, inverse(camera))
//   0x82221AD0..0x82221BB4  four vperm (mask @0x82CDA350 == {A.x, B.y, A.x, A.x}) each followed
//                             by a `vrlimi128 …, 2, 0` that drops in the z lane -- the eight
//                             Vector3(x, y, z) min/max combinations, stored to an 8x16 stack array
//   0x82221BF8..0x82221CA0  each corner run through the camera-space transform (vmaddfp cascade)
//   0x82221CB4..0x82221E90  the r9 = 8 loop: reject |z| <= FLT_EPSILON, perspective-divide,
//                             scale by 0.5, and fold into a running min/max
//   0x82221E94              `vsubfp v1, v29, v31` == max - min, returned in v1
//
// ⚠️⚠️ THE MAX ACCUMULATOR IS SEEDED WITH FLT_MIN (1.1754944e-38, `flt_82001738`), NOT
//   -FLT_MAX. That is the smallest positive normal, so an object whose entire screen
//   footprint lies at negative x (or negative y) never updates that axis's max and the
//   returned size is wrong -- for a centred subject it cannot happen (the bounds straddle
//   zero), which is why it shipped. REPRODUCED AS-IS: it is the console's behaviour, it is
//   benign for every caller in the image, and "fixing" it would break parity. The min
//   accumulator's FLT_MAX seed is correct.
// ⚠️ The `> FLT_EPSILON` test is on |z|, so a corner BEHIND the camera (negative z) is NOT
//   rejected -- it is projected with a negative divisor and lands mirrored through the
//   origin. Also the console's own behaviour; also reproduced.
// ----------------------------------------------------------------------------
Vector2 GetSizeOnScreen(Matrix44Affine lCameraToWorld,
                        VecFloat lHorizontalFOVDegs,
                        VecFloat lAspectRatio,
                        Matrix44Affine lAABBToWorld,
                        AABBox lAABB)
{
    // DWARF _compile/BrnDirectorUnity.cpp:7285..:7405 (CameraUtils.cpp:57..:110): lWidthToZRatio, lHeightToZRatio,
    // lWorldToCamera, lAABBToCamera, lScreenMin, lScreenMax, liLoop, lAABBPoints, lScreenPos, and the call list
    // operator*, operator/, GetVecFloat_Half, Tan, InverseOfMatrixWithOrthonormal3x3, Mult, Vector2::Vector2 x2,
    // Vector3::Vector3 x8, TransformPoint, Vector3::GetZ, VecFloat::VecFloat, IsZero<VectorAxisZ>, operator*<Z>,
    // operator/<X / Y>, operator*=, VecFloatRef<X / Y>::operator=, Min / Max<VecFloatRefX / Y>, operator-.
    // ARTIST 0x82221970..0x82221998: the half-angle is lHorizontalFOVDegs * DEGREES_TO_RADIANS (0x82001744) * 0.5 into XMVectorTan.
    const VecFloat lWidthToZRatio = rw::math::vpu::Tan(lHorizontalFOVDegs * rw::math::fpu::DEGREES_TO_RADIANS * rw::math::vpu::GetVecFloat_Half());
    const VecFloat lHeightToZRatio = lWidthToZRatio / lAspectRatio;

    const Matrix44Affine lWorldToCamera = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lCameraToWorld);
    const Matrix44Affine lAABBToCamera = rw::math::vpu::Mult(lAABBToWorld, lWorldToCamera);

    // The seeds are rwmath's own constants: ARTIST loads 0x8200173C (MAX_FLOAT) and 0x82001738 (MIN_FLOAT) into the two
    // Vector2 constructors (the max accumulator starts at MIN_FLOAT, the smallest positive normal: the console's own
    // behaviour, reproduced).
    Vector2 lScreenMin(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);
    Vector2 lScreenMax(rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT);
    int liLoop;   // DWARF CameraUtils.cpp:65, shared by both loops

    // The eight corners in ARTIST's order (PS3 CameraUtils.cpp:86..:93): bit 0 picks the x bound (set = min), bit 1 y,
    // bit 2 z: (max,max,max) (min,max,max) (max,min,max) (min,min,max) (max,max,min) (min,max,min) (max,min,min) (min,min,min).
    Vector3 lAABBPoints[8] =
    {
        Vector3(lAABB.mMax.X(), lAABB.mMax.Y(), lAABB.mMax.Z()),
        Vector3(lAABB.mMin.X(), lAABB.mMax.Y(), lAABB.mMax.Z()),
        Vector3(lAABB.mMax.X(), lAABB.mMin.Y(), lAABB.mMax.Z()),
        Vector3(lAABB.mMin.X(), lAABB.mMin.Y(), lAABB.mMax.Z()),
        Vector3(lAABB.mMax.X(), lAABB.mMax.Y(), lAABB.mMin.Z()),
        Vector3(lAABB.mMin.X(), lAABB.mMax.Y(), lAABB.mMin.Z()),
        Vector3(lAABB.mMax.X(), lAABB.mMin.Y(), lAABB.mMin.Z()),
        Vector3(lAABB.mMin.X(), lAABB.mMin.Y(), lAABB.mMin.Z())
    };

    for (liLoop = 0; liLoop < 8; ++liLoop)
    {
        lAABBPoints[liLoop] = rw::math::vpu::TransformPoint(lAABBPoints[liLoop], lAABBToCamera);
    }

    for (liLoop = 0; liLoop < 8; ++liLoop)
    {
        // The `> EPSILON` test is on |z| (0x82001770): a corner behind the camera is projected, not rejected.
        if (rw::math::vpu::IsZero(lAABBPoints[liLoop].GetZ(), VecFloat(rw::math::fpu::EPSILON)))
        {
            continue;
        }

        // DWARF lists operator*<VectorAxisZ>(VecFloat, VecFloatRef<Z>) and operator/<X / Y>(VecFloatRef, VecFloat) here, so the
        // product keeps the ratio first. ARTIST 0x82221CE4 / 0x82221D44 put the splatted z in vA (D18, recorded, 77.6 -> 78.1
        // with `Z() * ratio`, which is not the call DWARF names). The 0.5 scale is the one operator*= (GetVecFloat_Half).
        Vector2 lScreenPos;
        lScreenPos.X() = lAABBPoints[liLoop].X() / (lWidthToZRatio * lAABBPoints[liLoop].Z());
        lScreenPos.Y() = lAABBPoints[liLoop].Y() / (lHeightToZRatio * lAABBPoints[liLoop].Z());
        lScreenPos *= rw::math::vpu::GetVecFloat_Half();

        lScreenMin.X() = rw::math::vpu::Min(lScreenPos.X(), lScreenMin.X());
        lScreenMin.Y() = rw::math::vpu::Min(lScreenPos.Y(), lScreenMin.Y());
        lScreenMax.X() = rw::math::vpu::Max(lScreenPos.X(), lScreenMax.X());
        lScreenMax.Y() = rw::math::vpu::Max(lScreenPos.Y(), lScreenMax.Y());
    }

    return lScreenMax - lScreenMin;
}

// ----------------------------------------------------------------------------
// GetFOVDegsToFitObjectToScreenArea
//
// The AREA sibling of the function below: instead of fitting each screen axis separately it
// compares the SQUARE ROOTS of the two areas, so one isotropic ratio scales the zoom.
//   * lSizeOnScreen.x * lSizeOnScreen.y -- the area the subject currently occupies
//   * a reciprocal-square-root estimate with one Newton refinement, then area * (1/sqrt(area))
//     == sqrt(area); a compare/select against zero forces an exactly zero area to an exactly
//     zero size instead of a NaN
//   * a reciprocal (again estimate + Newton) of that size. NO zero guard on it -- a subject
//     that projects to nothing divides by zero, which is what the IsValid assert below is
//     watching for
//   * GetZoomFromFOVDegs(the first argument)
//   * the same rsqrt/select pipeline over lvTargetArea -> sqrt(targetArea)
//   * zoom * sqrt(targetArea) / sqrt(area) -> GetFOVDegsFromZoom
//   * assert IsValid(lDesiredFOV)
//
// AS IN THE SIBLING BELOW, THE FIRST PARAMETER IS NOT A DISTANCE despite the console's own
//   name for it: it is fed straight to GetZoomFromFOVDegs, so it is an FOV in degrees, and its
//   one caller (Looker::Zoom) passes the camera's current FOV.
//
// FLAG (SIMD -> portable, this tree's standing convention): the two reciprocal-square-root
// estimates and the reciprocal, each Newton-refined on the console, are reconstructed as the
// exact std::sqrt / divide -- exactly as Normalize and OrthoNormalize3x3 already are in this
// file. Numerically tighter, never a placeholder. The two zero-area selects and the ABSENCE of
// a guard on the divide are transcribed, not invented.
// ----------------------------------------------------------------------------
VecFloat GetFOVDegsToFitObjectToScreenArea(VecFloat lvDistance,
                                           Vector2 lSizeOnScreen,
                                           VecFloat lvTargetArea)
{
    const f32 lfAreaOnScreen = lSizeOnScreen.mV.x * lSizeOnScreen.mV.y;
    const f32 lfSizeOnScreen = (lfAreaOnScreen == 0.0f)
                                   ? 0.0f
                                   : std::sqrt(lfAreaOnScreen);   // the zero-area select

    const f32 lfTargetArea = lvTargetArea;
    const f32 lfTargetSize = (lfTargetArea == 0.0f)
                                 ? 0.0f
                                 : std::sqrt(lfTargetArea);     // the second such select

    const f32 lfZoom = GetZoomFromFOVDegs(lvDistance);

    const f32 lfDesiredFOV = GetFOVDegsFromZoom(lfZoom * (lfTargetSize / lfSizeOnScreen));

    CGS_ASSERT_AT(rw::math::fpu::IsValid(lfDesiredFOV), "IsValid(lDesiredFOV)", CGS_ARTIST_FILE, 223);

    return lfDesiredFOV;
}

// ----------------------------------------------------------------------------
// GetFOVDegsToFitObjectToScreenSize @0x8220C258   (80 asm lines)
//
// The FOV that would make an object currently occupying `lSizeOnScreen` occupy
// `lTargetSize` instead: scale the current zoom by whichever axis needs the tighter fit.
//   0x8220C290..0x8220C2D0  vrefp128 + Newton reciprocals of lSizeOnScreen.x / .y
//   0x8220C2D8              GetZoomFromFOVDegs(the first argument)
//   0x8220C2F0..0x8220C31C  a second Newton pass on each reciprocal, then * lTargetSize.{x,y}
//   0x8220C31C              vminfp -- the SMALLER of the two ratios wins (fit, not fill)
//   0x8220C320..0x8220C32C  zoom * that ratio -> GetFOVDegsFromZoom
//   0x8220C348..0x8220C378  assert IsValid(lRequiredFOV)   CameraUtils.cpp:191
//
// ⚠️ THE FIRST PARAMETER IS NAMED `lvDistance` IN THE DWARF AND IS NOT A DISTANCE -- it goes
//   straight into GetZoomFromFOVDegs, so it is an FOV in degrees, and both console callers
//   pass the camera's current FOV. The name is the console's own and is kept.
// ⚠️ NO GUARD ON A ZERO lSizeOnScreen. A subject that projects to nothing gives an infinite
//   ratio, an infinite zoom and an FOV of 0 -- which is exactly what the IsValid assert here
//   is watching for. Callers are expected to have a visible subject.
// ----------------------------------------------------------------------------
VecFloat GetFOVDegsToFitObjectToScreenSize(VecFloat lvDistance,
                                           Vector2 lSizeOnScreen,
                                           Vector2 lTargetSize)
{
    const f32 lfZoom = GetZoomFromFOVDegs(lvDistance);

    const f32 lfRatioX = lTargetSize.mV.x / lSizeOnScreen.mV.x;
    const f32 lfRatioY = lTargetSize.mV.y / lSizeOnScreen.mV.y;
    const f32 lfRatio  = (lfRatioX < lfRatioY) ? lfRatioX : lfRatioY;   // vminfp

    const f32 lfRequiredFOV = GetFOVDegsFromZoom(lfZoom * lfRatio);

    CGS_ASSERT_AT(rw::math::fpu::IsValid(lfRequiredFOV), "IsValid(lRequiredFOV)", CGS_ARTIST_FILE, 191);   // .cpp:191

    return lfRequiredFOV;
}

// ----------------------------------------------------------------------------
// CreateAdjustedLookAt @0x82221EB8   (106 asm lines)
//
// Re-aim a look-at frame so the subject sits at an authored SCREEN-SPACE offset instead of
// dead centre: build the small rotation that points at that offset on the unit-depth plane,
// and pre-multiply it onto the frame.
//   0x82221F00..0x82221F30  lvFOV * (pi/180) * 0.5 -> XMVectorTan
//   0x82221F44              * 2 -- the FULL width of the unit-depth plane, so a screen offset
//                             expressed as a 0..1 fraction maps onto it directly
//   0x82221F3C..0x82221F80  the aspect reciprocal (vrefp + 2x Newton) scales the Y offset
//   0x82221F84/F88          vperm (mask @0x82CDA350) + vrlimi128 lane 2 == Vector3(x, y, 1)
//   0x82221F8C              CreateLookAt(origin, that) -- the offset aim
//   0x82221F94..0x8222203C  the four-row vmaddfp cascade == Mult(offsetAim, lLookAt)
// ----------------------------------------------------------------------------
Matrix44Affine CreateAdjustedLookAt(Matrix44Affine lLookAt,
                                    VecFloat lvFOV,
                                    VecFloat lvAspect,
                                    Vector2 lScreenOffset)
{
    const f32 lfPlaneWidthAtUnitDepth = 2.0f * rw::math::fpu::Tan(lvFOV * KF_HALF_DEGS_TO_RADS);

    const Vector3 lOffsetTarget(lScreenOffset.mV.x * lfPlaneWidthAtUnitDepth,
                                lScreenOffset.mV.y * (lfPlaneWidthAtUnitDepth / lvAspect.GetFloat()), 1.0f);

    const Vector3 lOrigin(0.0f, 0.0f, 0.0f);

    return rw::math::vpu::Mult(CreateLookAt(lOrigin, lOffsetTarget), lLookAt);
}

// ARTIST 822171B0 / 82217270. Near-opposite vectors use the console's
// spherical quadratic curve through a perpendicular direction.
Vector3 FindNonParallelNormalisedVectorTo(Vector3 lVector)
{
    return std::fabs(lVector.mV.y) > std::fabs(lVector.mV.x) ? Vector3(1.0f,0.0f,0.0f) : Vector3(0.0f,1.0f,0.0f);
}

namespace {
Vector3 SphericalBlend(Vector3 a, Vector3 b, f32 t)
{
    using namespace rw::math::vpu;
    const f32 dot = Dot(a, b);
    if (dot > std::cos(0.087266468f)) return Normalize(a + (b - a) * t);
    const f32 angle = std::acos(dot);
    return a * (std::sin((1.0f - t) * angle) / std::sin(angle))
         + b * (std::sin(t * angle) / std::sin(angle));
}
}

Vector3 SafeSLerp(Vector3 lV0, Vector3 lV1, VecFloat lAmount)
{
    using namespace rw::math::vpu;
    CGS_ASSERT(std::fabs(MagnitudeSquared(lV0) - 1.0f) <= 1.5258789e-5f, "lV0 is not of unit length");
    CGS_ASSERT(std::fabs(MagnitudeSquared(lV1) - 1.0f) <= 1.5258789e-5f, "lV1 is not of unit length");
    const f32 t = __vminfp(XMVectorReplicate(1.0f), __vmaxfp(XMVectorReplicate(static_cast<f32>(lAmount)), XMVectorReplicate(0.0f))).x;
    if (Dot(lV0, lV1) > std::cos(3.0543263f)) return SphericalBlend(lV0, lV1, t);
    const ::Vector3 perpendicular = Normalize(Cross(lV0, FindNonParallelNormalisedVectorTo(lV0)));
    const f32 bend = std::cos(2.0f * 0.087266468f);
    const ::Vector3 fromControl = SphericalBlend(lV0, perpendicular, bend);
    const ::Vector3 toControl = SphericalBlend(lV1, perpendicular, bend);
    return SphericalBlend(SphericalBlend(lV0, toControl, t), SphericalBlend(fromControl, lV1, t), t);
}

// ARTIST 8220D150: project to the current eye-space cross section, then
// predict the first horizontal/vertical boundary crossing. Z velocity is not used.
bool PointWillLeaveFrustrum(const Matrix44Affine& lTransform, Vector3 lPoint,
                           Vector3 lVelocity, f32 lfHorizontalFOV, f32 lfVerticalFOV,
                           f32* lpfTimeBeforeLeavingSecs)
{
    using namespace rw::math::vpu;
    CGS_ASSERT_AT(lpfTimeBeforeLeavingSecs != 0, "lpfTimeBeforeLeavingSecs != NULL", CGS_ARTIST_FILE, 1196);
    CGS_ASSERT_AT(IsOrthogonal3x3(lTransform, 1.1920929e-7f), "IsOrthogonal3x3(lFustrumTransform)", CGS_ARTIST_FILE, 1197);
    const ::Vector3 offset = lPoint - lTransform.Pos();
    const ::Vector3 point(Dot(offset,lTransform.xAxis), Dot(offset,lTransform.yAxis), Dot(offset,lTransform.zAxis));
    const ::Vector3 vel(Dot(lVelocity,lTransform.xAxis), Dot(lVelocity,lTransform.yAxis), Dot(lVelocity,lTransform.zAxis));
    const f32 width = std::tan(lfHorizontalFOV * 0.0087266462f) * point.mV.z;
    const f32 height = std::tan(lfVerticalFOV * 0.0087266462f) * point.mV.z;
    if (std::fabs(point.mV.x) >= width || std::fabs(point.mV.y) >= height)
    {
        *lpfTimeBeforeLeavingSecs = 0.0f;
        return true;
    }
    if (std::fabs(vel.mV.x) <= 1.1920929e-7f && std::fabs(vel.mV.y) <= 1.1920929e-7f)
        return false;
    f32 xTime = 10000.0f, yTime = 10000.0f;
    if (vel.mV.x > 0.0f) xTime = (width - point.mV.x) / vel.mV.x;
    else if (vel.mV.x < 0.0f) xTime = (-width - point.mV.x) / vel.mV.x;
    if (vel.mV.y > 0.0f) yTime = (height - point.mV.y) / vel.mV.y;
    else if (vel.mV.y < 0.0f) yTime = (-height - point.mV.y) / vel.mV.y;
    *lpfTimeBeforeLeavingSecs = __vminfp(XMVectorReplicate(xTime), XMVectorReplicate(yTime)).x;
    return true;
}

// ----------------------------------------------------------------------------
// PointsWillPassEachOther -- called by BehaviourAftertouchCam::AssignIfBetterRival.
// DWARF _compile/BrnDirectorUnity.cpp (CameraUtils.cpp:334..341): lRelativeVelocityA :334, lAToB :335, and inside the
// closing block llAToBNormalized :339, lfDistanceAToB :340, lfSpeedAToB :341, through rwmath's operator-,
// NormalizeReturnMagnitude, Dot and VecFloat > float. ARTIST 0x821F8788: the gap is not closing (Dot(gap, relative
// velocity) > 0 fails, NaN included) -> false; else the gap's distance and unit vector (NormalizeReturnMagnitude),
// the closing speed Dot(relative velocity, unit gap) not above 9.99999975e-06 (0x82004884; NaN included) -> false;
// else the time out is the distance over the closing speed (fdivs) -> true.
// ----------------------------------------------------------------------------
bool PointsWillPassEachOther(Vector3 lPointA, Vector3 lVelocityA, Vector3 lPointB,
                             Vector3 lVelocityB, f32& lfEstimatedTimeOut)
{
    const Vector3 lRelativeVelocityA = lVelocityA - lVelocityB;   // :334
    const Vector3 lAToB              = lPointB - lPointA;         // :335

    if (rw::math::vpu::Dot(lAToB, lRelativeVelocityA) > 0.0f)
    {
        Vector3 llAToBNormalized;                                  // :339
        const f32 lfDistanceAToB = rw::math::vpu::NormalizeReturnMagnitude(lAToB, llAToBNormalized);   // :340
        const f32 lfSpeedAToB    = rw::math::vpu::Dot(lRelativeVelocityA, llAToBNormalized);           // :341

        if (lfSpeedAToB > 9.99999975e-06f)
        {
            lfEstimatedTimeOut = lfDistanceAToB / lfSpeedAToB;
            return true;
        }
    }
    return false;
}

// ============================================================================
// ApplyPitchAboutPointRads @0x822183E0 and ResolveLineTestNearestUsingNormalStrict @0x8220CD58 -- BODIED
// 2026-09-28 (owner's list, lane L2 CAMCOLLIDE): the two camera utils CollisionPolicyAttachedToVehicle's
// scene-query pair calls (GenerateSceneQueries @0x82252734, ResolveCollisions @0x82224990).
// Transcribed operation for operation from the raw instruction stream, the rounding chosen per instruction
// (scratch/CRASHPARITY_0922/ROUNDING_RULE.md): vmulfp / vsubfp / vaddfp round on their own (rule 4), vmaddfp /
// vmaddfp128 round ONCE (rule 3), vmsum3fp128 is one rounding of the f64 sum (rule 1). IDA prints the classic
// vmaddfp in field order D, A, B, C, which computes D = A * C + B.
// Native VMX operations retain their hardware rounding and non-Java behavior.
// ============================================================================
namespace
{
    Vector3 LaneVector(f32 x, f32 y, f32 z, f32 w)
    {
        return Vector3(XMVectorSet(x, y, z, w));
    }

    Vector3 LaneSplat(const Vector3& v, u32 lane)
    {
        if (lane == 0u) return Vector3(__vspltw(v.mV, 0));
        if (lane == 1u) return Vector3(__vspltw(v.mV, 1));
        if (lane == 2u) return Vector3(__vspltw(v.mV, 2));
        return Vector3(__vspltw(v.mV, 3));
    }

    Vector3 LaneMul(const Vector3& a, const Vector3& b) { return Vector3(__vmulfp(a.mV, b.mV)); }
    Vector3 LaneSub(const Vector3& a, const Vector3& b) { return Vector3(__vsubfp(a.mV, b.mV)); }
    Vector3 LaneAdd(const Vector3& a, const Vector3& b) { return Vector3(__vaddfp(a.mV, b.mV)); }
    Vector3 LaneMadd(const Vector3& a, const Vector3& c, const Vector3& b)
    { return Vector3(__vmaddfp(a.mV, c.mV, b.mV)); }
    Vector3 MergeHigh(const Vector3& a, const Vector3& b) { return Vector3(__vmrghw(a.mV, b.mV)); }
    Vector3 MergeLow(const Vector3& a, const Vector3& b) { return Vector3(__vmrglw(a.mV, b.mV)); }
    f32 Dot3OneRounding(const Vector3& a, const Vector3& b) { return __vmsum3fp(a.mV, b.mV).x; }

    // A row times the three direction rows of a basis (the row's w lane unread), the console's chain:
    //   vmulfp128 r.x * b0 ; vmaddfp r.y * b1 + . ; vmaddfp r.z * b2 + .
    Vector3 RowTimesBasis(const Vector3& lrRow, const Vector3& lrB0, const Vector3& lrB1, const Vector3& lrB2)
    {
        const Vector3 lv0 = LaneMul(LaneSplat(lrRow, 0u), lrB0);
        const Vector3 lv1 = LaneMadd(LaneSplat(lrRow, 1u), lrB1, lv0);
        return LaneMadd(LaneSplat(lrRow, 2u), lrB2, lv1);
    }

    // The translation row: vmaddfp r.x * b0 + t ; vmaddfp r.y * b1 + . ; vmaddfp r.z * b2 + .
    Vector3 PointTimesAffine(const Vector3& lrRow, const Vector3& lrB0, const Vector3& lrB1, const Vector3& lrB2,
                             const Vector3& lrT)
    {
        const Vector3 lv0 = LaneMadd(LaneSplat(lrRow, 0u), lrB0, lrT);
        const Vector3 lv1 = LaneMadd(LaneSplat(lrRow, 1u), lrB1, lv0);
        return LaneMadd(LaneSplat(lrRow, 2u), lrB2, lv1);
    }
}

// ----------------------------------------------------------------------------------------
// @ 0x822183E0 -- DWARF CameraUtils.h:87 (body :1231; locals lFlatForward :1234, lWorldYRotation :1235).
// Pitch lTransformInOut about lCentreOfRotation by lElevationRads, about the horizontal axis of the
// frame that looks from the pivot along the transform's flattened position:
//   0x82218420..0x82218428  M.w -= pivot (written back to the transform)
//   0x8221842C..0x82218448  lFlatForward = -(M.w.x, 0, M.w.z, M.w.x): the vperm128 against unk_82CDA350
//                           {A.x, B.y, A.x, A.x} of splat(M.w.x) and zero, lane z inserted from splat(M.w.z)
//                           (vrlimi128 mask 2), then vxor with vslw(-1,-1) == 0x80000000 (the sign flip)
//   0x8221844C              lWorldYRotation = CreateLookAt(0, lFlatForward)
//   0x82218450..0x822184C8  its inverse: the rotation transposed (vmrghw / vmrglw against zero, w lanes 0) and
//                           the translation (0 - t) * R^T (vmulfp128 z, vmaddfp y, vmaddfp x)
//   0x822184CC..0x82218534  M = M * inverse, every row stored
//   0x82218538..0x822186E0  the XDK XMVectorSinCos, inlined (XboxMath::XMVectorSinCos: the same range
//                           reduction, powers and eleven-term sums, instruction for instruction)
//   0x822186E4..0x82218754  the X rotation, rows (1,0,0,1) (0,cos,sin,0) (0,-sin,cos,0), translation 0
//                           (vperm128 against the same control, lane z by vrlimi128), and M = M * it
//   0x82218758..0x822187C4  M = M * lWorldYRotation, every row stored
//   0x822187C8..0x822187CC  M.w += pivot
// The w lanes are carried as the console computes them (the X rotation's first row has w = 1.0).
// FLAG (PC-platform): CreateLookAt on this build is the de-optimised form (exact normalise, the cross's w lane
// cleared -- see its banner), so the look-at rows may differ from the console's by an ulp; this body is exact
// given them.
void ApplyPitchAboutPointRads(Matrix44Affine& lTransformInOut, Vector3 lCentreOfRotation, VecFloat lElevationRads)
{
    const Vector3 lvZero = LaneVector(0.0f, 0.0f, 0.0f, 0.0f);                  // vspltisw128 v127, 0

    lTransformInOut.wAxis = LaneSub(lTransformInOut.wAxis, lCentreOfRotation);  // 0x82218424

    const Vector3& lrRelative = lTransformInOut.wAxis;
    const Vector3 lFlatForward = LaneVector(-lrRelative.mV.x, -0.0f, -lrRelative.mV.z, -lrRelative.mV.x);   // 0x82218448

    const Matrix44Affine lWorldYRotation = CreateLookAt(lvZero, lFlatForward);   // 0x8221844C

    // The inverse of lWorldYRotation (0x82218470..0x822184C8).
    const Vector3 lvLowXZ   = MergeLow(lWorldYRotation.xAxis, lWorldYRotation.zAxis);    // vmrglw    v11
    const Vector3 lvHighXZ  = MergeHigh(lWorldYRotation.xAxis, lWorldYRotation.zAxis);   // vmrghw    v9
    const Vector3 lvLowY    = MergeLow(lWorldYRotation.yAxis, lvZero);                   // vmrglw128 v10
    const Vector3 lvHighY   = MergeHigh(lWorldYRotation.yAxis, lvZero);                  // vmrghw128 v7
    const Vector3 lvInvRow2 = MergeHigh(lvLowXZ, lvLowY);                                // (x.z, y.z, z.z, 0)
    const Vector3 lvInvRow1 = MergeLow(lvHighXZ, lvHighY);                               // (x.y, y.y, z.y, 0)
    const Vector3 lvInvRow0 = MergeHigh(lvHighXZ, lvHighY);                              // (x.x, y.x, z.x, 0)
    const Vector3 lvNegT    = LaneSub(lvZero, lWorldYRotation.wAxis);                    // vsubfp128 v8
    Vector3 lvInvT = LaneMul(LaneSplat(lvNegT, 2u), lvInvRow2);                          // 0x822184AC
    lvInvT = LaneMadd(LaneSplat(lvNegT, 1u), lvInvRow1, lvInvT);                         // 0x822184C0
    lvInvT = LaneMadd(LaneSplat(lvNegT, 0u), lvInvRow0, lvInvT);                         // 0x822184C8

    // M = M * inverse (0x822184CC..0x82218534; every row read before the first store).
    Matrix44Affine lLocal;
    lLocal.xAxis = RowTimesBasis(lTransformInOut.xAxis, lvInvRow0, lvInvRow1, lvInvRow2);
    lLocal.yAxis = RowTimesBasis(lTransformInOut.yAxis, lvInvRow0, lvInvRow1, lvInvRow2);
    lLocal.zAxis = RowTimesBasis(lTransformInOut.zAxis, lvInvRow0, lvInvRow1, lvInvRow2);
    lLocal.wAxis = PointTimesAffine(lTransformInOut.wAxis, lvInvRow0, lvInvRow1, lvInvRow2, lvInvT);
    lTransformInOut = lLocal;

    // The elevation's sine and cosine (0x82218538..0x822186E0; the VecFloat is a splat).
    f32 lfSin = 0.0f;
    f32 lfCos = 0.0f;
    XboxMath::XMVectorSinCos(&lfSin, &lfCos, static_cast<f32>(lElevationRads));

    const Vector3 lvRot0 = LaneVector(1.0f, 0.0f, 0.0f, 1.0f);       // vperm128(1.0, 0), lane z <- 0   0x8221870C
    const Vector3 lvRot1 = LaneVector(0.0f, lfCos, lfSin, 0.0f);     // vperm128(0, cos), lane z <- sin 0x82218704
    const Vector3 lvRot2 = LaneVector(0.0f, -lfSin, lfCos, 0.0f);    // vperm128(0, -sin), lane z <- cos 0x82218710
    const Vector3 lvRot3 = lvZero;                                   // vperm128(0, 0), lane z <- 0     0x822186D0

    // M = M * the X rotation (0x8221871C..0x82218754).
    Matrix44Affine lPitched;
    lPitched.xAxis = RowTimesBasis(lLocal.xAxis, lvRot0, lvRot1, lvRot2);
    lPitched.yAxis = RowTimesBasis(lLocal.yAxis, lvRot0, lvRot1, lvRot2);
    lPitched.zAxis = RowTimesBasis(lLocal.zAxis, lvRot0, lvRot1, lvRot2);
    lPitched.wAxis = PointTimesAffine(lLocal.wAxis, lvRot0, lvRot1, lvRot2, lvRot3);

    // M = M * lWorldYRotation (0x82218758..0x822187C4), then back about the pivot (vaddfp128 0x822187C8).
    lTransformInOut.xAxis = RowTimesBasis(lPitched.xAxis, lWorldYRotation.xAxis, lWorldYRotation.yAxis,
                                          lWorldYRotation.zAxis);
    lTransformInOut.yAxis = RowTimesBasis(lPitched.yAxis, lWorldYRotation.xAxis, lWorldYRotation.yAxis,
                                          lWorldYRotation.zAxis);
    lTransformInOut.zAxis = RowTimesBasis(lPitched.zAxis, lWorldYRotation.xAxis, lWorldYRotation.yAxis,
                                          lWorldYRotation.zAxis);
    lTransformInOut.wAxis = LaneAdd(PointTimesAffine(lPitched.wAxis, lWorldYRotation.xAxis, lWorldYRotation.yAxis,
                                                     lWorldYRotation.zAxis, lWorldYRotation.wAxis),
                                    lCentreOfRotation);
}

// ----------------------------------------------------------------------------------------
// @ 0x8220CD58 -- DWARF CameraUtils.cpp:944 (locals lbHasResolvedAnything :944, lfLength :948,
// lIntersectionToPosition :949). Each inlined GetPackage carries its own "meState == E_STATE_GOT_PACKAGE"
// tripwire (0x8220CD84 / 0x8220CDC4 / 0x8220CDF0), as the PC GetPackage does.
//   0x8220CDB4  no intersection -> false
//   0x8220CDF8  lIntersectionToPosition = lPosition - hit            vsubfp128
//   0x8220CE24  lfLength = normal . lIntersectionToPosition          vmsum3fp128 (rule 1)
//   0x8220CE30  `fcmpu f0(length), f31(min) ; bge 0x8220CE98`: bge is TAKEN on an unordered compare, so only an
//               ORDERED length < lfMinDistance moves the position (a NaN length leaves it, false)
//   0x8220CE7C  lPosition = normal * splat(lfMinDistance) + hit       vmaddfp128, one rounding per lane
// ----------------------------------------------------------------------------------------
bool ResolveLineTestNearestUsingNormalStrict(LineTestNearestPostBox& lPostBox, Vector3& lPosition, f32 lfMinDistance)
{
    bool lbHasResolvedAnything = false;                                                  // li r27, 0

    if (lPostBox.GetPackage().mbIntersection)
    {
        const Vector3 lIntersectionToPosition = LaneSub(lPosition, lPostBox.GetPackage().mPosition);
        const f32 lfLength = Dot3OneRounding(lPostBox.GetPackage().mNormal, lIntersectionToPosition);
        if (lfLength < lfMinDistance)
        {
            lPosition = LaneMadd(lPostBox.GetPackage().mNormal,
                                 LaneVector(lfMinDistance, lfMinDistance, lfMinDistance, lfMinDistance),
                                 lPostBox.GetPackage().mPosition);
            lbHasResolvedAnything = true;
        }
    }
    return lbHasResolvedAnything;
}

// ----------------------------------------------------------------------------------------
// @ 0x8220CEB0 -- DWARF CameraUtils.cpp:83 / :1083 `bool (LineTestNearestPostBox&, Vector3, Vector3&, Vector3, VecFloat)`.
// BODIED 2026-09-28 (owner's list, lane L1, piece 6): the frustum resolver's corner resolve (FrustrumCollisionResolver::
// ProcessSceneQueryResults @0x822242F8 calls it once per near-plane corner). Did not exist on the PC.
//   0x8220CEDC  GetPackage tripwire #1 ("meState == E_STATE_GOT_PACKAGE", BrnPostBox.h:110) ; 0x8220CF10 no
//               intersection -> false
//   0x8220CF1C / 0x8220CF44  tripwires #2 / #3 (the package's position and normal reads)
//   0x8220CF50  lHitToTest = lTestPoint - hit                                                    vsubfp128
//   0x8220CF8C  lDistance = normal . lHitToTest                                                  vmsum3fp128 (rule 1)
//   0x8220CFB8..0x8220CFD0  |lDistance| > FLT_EPSILON (flt_82001770 == 0x34000000; vandc of the sign, vcmpgtfp, the
//               lanes gathered by vperm 0x0004080C and tested as one word: ANY lane) -- else the test point is ON
//               the plane: GetPackage #4 (the out-of-line copy, 0x8220CFD8) and
//               lPosition = normal * lvMinDistance + lPosition (vmaddfp128, one rounding per lane) -> true
//   0x8220D008  lvMinDistance > lDistance (vcmpgtfp128., ALL lanes: a NaN fails) else -> false
//   0x8220D020  GetPackage #5 (out-of-line) ; lNormalDotVector = lVector . normal (vmsum3fp128)
//   0x8220D030..0x8220D0B4  1 / lDistance and 1 / lNormalDotVector: vrefp e, then TWO unguarded Newton-Raphson steps
//               e' = e * (1 - x e) + e (vnmsubfp / vmaddfp, fused);
//               lAlongTest   = lHitToTest * ((lvMinDistance - lDistance) * (1 / lDistance))       (vmulfp128 x2)
//               lAlongVector = lVector    * ((lvMinDistance - lDistance) * (1 / lNormalDotVector))
//   0x8220D09C..0x8220D0F4  |lNormalDotVector| > FLT_EPSILON (ANY lane, as above) && lNormalDotVector > 0 (ALL
//               lanes) && |lVector|^2 > |lAlongVector|^2 (vmsum3fp128 twice, ALL lanes) -> lPosition += lAlongVector,
//               else lPosition += lAlongTest (vaddfp) -> true
// The VecFloat is taken lane by lane (its callers pass a splat, so the all / any lane tests are the scalar tests).
// FLAG (estimate model, rule 5): vrefp is the correctly rounded 1 / x (the tree's convention). FLAG (rule 6): the VMX
// Native VMX operations retain their hardware denormal behavior.
// ----------------------------------------------------------------------------------------
bool ResolveLineTestNearestUsingDisplacementAndVector(LineTestNearestPostBox& lPostBox, Vector3 lTestPoint,
                                                      Vector3& lPosition, Vector3 lVector, VecFloat lvMinDistance)
{
    const f32 KF_ON_PLANE_EPSILON = 1.1920929e-07f;       // flt_82001770 == 0x34000000 (FLT_EPSILON)
    const Vector3 lvMin(lvMinDistance.mV);

    if (!lPostBox.GetPackage().mbIntersection)                                                   // #1
        return false;

    const Vector3 lHit    = lPostBox.GetPackage().mPosition;                                     // #2
    const Vector3 lNormal = lPostBox.GetPackage().mNormal;                                       // #3
    const Vector3 lHitToTest = LaneSub(lTestPoint, lHit);
    const f32 lfDistance = Dot3OneRounding(lNormal, lHitToTest);

    if (!(std::fabs(lfDistance) > KF_ON_PLANE_EPSILON))
    {
        lPosition = LaneMadd(lPostBox.GetPackage().mNormal, lvMin, lPosition);                   // #4
        return true;
    }

    if (!(lvMin.mV.x > lfDistance && lvMin.mV.y > lfDistance && lvMin.mV.z > lfDistance && lvMin.mV.w > lfDistance))
        return false;

    const f32 lfNormalDotVector = Dot3OneRounding(lVector, lPostBox.GetPackage().mNormal);       // #5

    // ARTIST 0x8220D030..D098: hardware reciprocal estimate and two VMX refinements.
    __vector4 lvDistance = XMVectorReplicate(lfDistance);
    __vector4 lvDot = XMVectorReplicate(lfNormalDotVector);
    __vector4 lvInverseDistance = __vrefp(lvDistance);
    __vector4 lvInverseDot = __vrefp(lvDot);
    const __vector4 lvOne = XMVectorReplicate(1.0f);
    for (s32 li = 0; li < 2; ++li)
    {
        lvInverseDistance = __vmaddfp(lvInverseDistance,
            __vnmsubfp(lvInverseDistance, lvDistance, lvOne), lvInverseDistance);
        lvInverseDot = __vmaddfp(lvInverseDot,
            __vnmsubfp(lvInverseDot, lvDot, lvOne), lvInverseDot);
    }
    const f32 lfInverseDistance = lvInverseDistance.x;
    const f32 lfInverseDot = lvInverseDot.x;

    const Vector3 lvShortfall   = LaneSub(lvMin, LaneVector(lfDistance, lfDistance, lfDistance, lfDistance));
    const Vector3 lvTestScale   = LaneMul(LaneVector(lfInverseDistance, lfInverseDistance, lfInverseDistance,
                                                     lfInverseDistance), lvShortfall);
    const Vector3 lvVectorScale = LaneMul(LaneVector(lfInverseDot, lfInverseDot, lfInverseDot, lfInverseDot),
                                          lvShortfall);
    const Vector3 lAlongTest    = LaneMul(lHitToTest, lvTestScale);
    const Vector3 lAlongVector  = LaneMul(lVector, lvVectorScale);

    if (std::fabs(lfNormalDotVector) > KF_ON_PLANE_EPSILON && lfNormalDotVector > 0.0f
        && Dot3OneRounding(lVector, lVector) > Dot3OneRounding(lAlongVector, lAlongVector))
    {
        lPosition = LaneAdd(lPosition, lAlongVector);
        return true;
    }
    lPosition = LaneAdd(lPosition, lAlongTest);
    return true;
}

// ============================================================================
// The two range tests BehaviourBystanderCam::Update runs (DWARF CameraUtils.cpp:1376 / :1399).
// ADDED 2026-09-24 (FX-DIRECTOR). Neither has an X360 symbol: the console inlines both into
// BehaviourBystanderCam::Update @0x82243C80, and these are read off those expansions.
// ============================================================================

// Is lTarget further than lfRange from lPosition? A squared compare, no square root:
//   vsubfp d = lPosition - lTarget ; vmsum3fp128 d.d ; fmuls range*range ; vcmpgtfp. d.d > range^2
// (0x82243F5C..0x82243F84 and 0x82244194..0x822441BC).
bool TargetOutsideRange(Vector3 lPosition, Vector3 lTarget, f32 lfRange)
{
    return rw::math::vpu::MagnitudeSquared(lPosition - lTarget) > lfRange * lfRange;
}

// Will lTarget, moving at lTargetVelocity, be further than lfRange from lPosition lfSecs from now?
//   vmaddfp p = lTargetVelocity * lfSecs + lTarget ; vsubfp d = p - lPosition ;
//   vmsum3fp128 d.d > range^2 (0x8224424C..0x822442C0).
bool TargetWillExceedRangeInXSecs(Vector3 lPosition, Vector3 lTarget, Vector3 lTargetVelocity,
                                  f32 lfRange, f32 lfSecs)
{
    const Vector3 lFutureTarget = lTarget + lTargetVelocity * lfSecs;
    return rw::math::vpu::MagnitudeSquared(lFutureTarget - lPosition) > lfRange * lfRange;
}

}
}
}

// ARTIST82222060. DecFIGS CameraUtils.cpp:298 and BrnDirectorUnity locals.
// Matrix in r3, Vector3 by-value in v1, Vector2 output in r4; bool in r3.
bool BrnDirector::Camera::Utils::ProjectWorldSpacePointToScreen(
    const Matrix44& lViewProjMatrix, Vector3 lWorldSpacePosition, Vector2& lv2OutScreenSpacePosition)
{
    const ::Vector4& lx = lViewProjMatrix.xAxis;
    const ::Vector4& ly = lViewProjMatrix.yAxis;
    const ::Vector4& lz = lViewProjMatrix.zAxis;
    const ::Vector4& lw = lViewProjMatrix.wAxis;
    __vector4 lvProjected = __vmaddfp(__vspltw(lWorldSpacePosition.mV, 0), lx.mV, lw.mV);
    lvProjected = __vmaddfp(__vspltw(lWorldSpacePosition.mV, 1), ly.mV, lvProjected);
    lvProjected = __vmaddfp(__vspltw(lWorldSpacePosition.mV, 2), lz.mV, lvProjected);
    if (!(lvProjected.w > 0.01f))
        return false;
    const f32 lfInvZ = 1.0f / lvProjected.w;
    const __vector4 lvInverse = XMVectorReplicate(lfInvZ);
    const __vector4 lvX = __vmulfp(__vspltw(lvProjected, 0), lvInverse);
    const __vector4 lvY = __vmulfp(__vspltw(lvProjected, 1), lvInverse);
    __vector4 lvOut = __vrlimi(lv2OutScreenSpacePosition.mV, lvX, 8, 0);
    lv2OutScreenSpacePosition.mV = __vrlimi(lvOut, lvY, 4, 0);
    return true;
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_CAMERAUTILS_FILE
