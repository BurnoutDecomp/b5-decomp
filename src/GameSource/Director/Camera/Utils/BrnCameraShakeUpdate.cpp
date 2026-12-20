// ============================================================================
// GameSource/Director/Camera/Utils/BrnCameraShakeUpdate.cpp
//
// Compilation home for ONE function: BrnDirector::Camera::Utils::CameraShake::Update
// @0x82221310, together with the anonymous-namespace lane primitives it reduces to.
//
// ⭐⭐ WHY THIS FILE EXISTS -- IT IS A LINK-CLOSURE SPLIT, NOT A REORGANISATION.
// The body below lived in BrnCameraShake.cpp, which ALSO carries the three
// `CameraShake::Parameters::Serialise<S>` explicit instantiations. Mounting that TU therefore
// drags DebugMenuSerialiser / TextFileWriteSerialiser / TextFileReadSerialiser, whose
// `Serialise(const char*, f32&)` are all out-of-line in TUs that are not on the build list --
// so the whole-file mount opens three unresolved externals to close one; this file is that
// split. Same precedent as BrnCameraTweakerConstruct.cpp.
// ============================================================================

#include "GameSource/Director/Camera/Utils/BrnCameraShake.h"   // THE home: CameraShake + ::Parameters
#include "GameSource/Director/Camera/Utils/BrnCameraImpactEffect.h"   // CameraImpactEffect (Construct / Update)
#include "GameSource/Director/Camera/Camera.h"                 // Camera::mTransform (the impact effect shakes it in place)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"      // Utils::RotateMatrix44AffineByEulerAnglesZXY
#include "GameShared/GameClasses/Numeric/CgsRandom.h"          // Random::RandomFloat / ::RandomVector
#include "rw/math/vpu/types.h"                                 // Vector3 / Matrix44Affine (complete)
#include "rw/math/fpu/constants.h"                          // DEGREES_TO_RADIANS
#include <xtl.h>
#include <xboxmath.h>

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{
    // The shake's lane primitives use the original VMX operations directly (namespace-scope
    // typedefs, as BrnCameraShakeICEController.cpp declares them: one Utils::Vector3 in the unity).
    typedef rw::math::vpu::Vector3     Vector3;
    typedef rw::math::vpu::Matrix44Affine Matrix44Affine;
namespace
{


    // The .rdata scalar at 0x82001744, splatted at 0x8222166C. pi/180: the Parameters'
    // magnitudes are authored in DEGREES (all four serialiser labels say so) and
    // RotateMatrix44AffineByEulerAnglesZXY takes RADIANS.
    // KF_DEGREES_TO_RADIANS: rwmath's DEGREES_TO_RADIANS (fpu/constants.h:56; the unity's copy 0x82001744)

    Vector3 ShakeAdd(const Vector3& a, const Vector3& b)
    {
        return Vector3(__vaddfp(a.mV, b.mV));
    }

    Vector3 ShakeScale(const Vector3& v, f32 scale)
    {
        return Vector3(__vmulfp(v.mV, XMVectorReplicate(scale)));
    }

    Vector3 ShakeScaleAdd(const Vector3& v, f32 scale, const Vector3& addend)
    {
        return Vector3(__vmaddfp(v.mV, XMVectorReplicate(scale), addend.mV));
    }

    Vector3 TransformRow(const Vector3& row, const Matrix44Affine& right)
    {
        __vector4 result = __vmulfp(__vspltw(row.mV, 0), right.xAxis.mV);
        result = __vmaddfp(__vspltw(row.mV, 1), right.yAxis.mV, result);
        return Vector3(__vmaddfp(__vspltw(row.mV, 2), right.zAxis.mV, result));
    }

    Vector3 TransformPosition(const Vector3& row, const Matrix44Affine& right)
    {
        __vector4 result = __vmaddfp(__vspltw(row.mV, 0), right.xAxis.mV, right.wAxis.mV);
        result = __vmaddfp(__vspltw(row.mV, 1), right.yAxis.mV, result);
        return Vector3(__vmaddfp(__vspltw(row.mV, 2), right.zAxis.mV, result));
    }

}
// ============================================================================
// CameraShake::Update @0x82221310   (300 asm lines)
//
// Add one frame of camera shake to lrTransform: three independent random angular jitters
// (pitch/yaw from the XY magnitude, roll from the Z magnitude) plus a damped random-walk
// "wobble" that the shake carries between frames, converted from degrees to radians, scaled by
// the caller's amount, turned into a ZXY-Euler rotation and PRE-multiplied onto the transform
// (so the camera rotates about its own origin -- the rotation's wAxis is zero, so the position
// row comes through untouched).
//
// ---- ARITY / ORDER, RECOVERED FROM THE ASM (Hex-Rays types every one of them `int`) -------
//   r3  this               -> the four live wobble f32 (read/written at +0/+4/+8/+0xC)
//   r4  Matrix44Affine&    -> read+written at +0/+0x10/+0x20/+0x30 in the tail
//   r5  const Parameters&  -> read at +0/+4/+8/+0xC, i.e. all four tunables
//   r6  Random&            -> muSeed @+0x20, muOldestBufferIndex @+0x28, ring union @+0
//   f1  f32                -> multiplies the wobble VELOCITY into the wobble POSITION == dt
//   f2  f32                -> multiplies the final angle vector == the caller's shake amount
// The committed declaration in BrnCameraShake.h matches exactly; nothing was dropped.
//
// ---- THE PARAMETERS BLOCK IS FULLY RECOVERED -- the "four unrecovered field names" note that
//   earlier waves carried is STALE. Each DWARF name is corroborated twice over by this body:
//     +0x00 mfXYShakeMagnitudeDegs  -> drawn TWICE, into Euler lanes 0 and 1 (pitch + yaw);
//                                     serialiser label "Yaw/Pitch Angular shake in degrees"
//     +0x04 mfZShakeMagnitudeDegs   -> drawn ONCE, into Euler lane 2 (roll);
//                                     label "Roll Angular shake in degrees"
//     +0x08 mfXYWobbleMagnitudeDegs -> the wobble impulse range, x/y only (z of the range is 0)
//     +0x0C mfWobbleCenteringFactor -> the spring gain on (-wobble - wobbleVelocity)
//   ...and "Degs" is confirmed by the pi/180 the result is multiplied by before it reaches
//   RotateMatrix44AffineByEulerAnglesZXY, which takes radians.
//   CameraShake's own 0x10 is likewise NOT an opaque span: the body reads and writes exactly
//   the four named f32 at +0/+4/+8/+0xC and nothing else in the object.
//
// ---- the draws --------------------------------------------------------------
//   The three scalar angles are RandomFloat(-mag, +mag): the asm inlines the ring read
//   (buffer[muOldestBufferIndex]), the refill (0x3F800000 | (muSeed >> 32 >> 9), then
//   muSeed = muSeed * 0x5851F42D4C957F2D + 1), the index bump ((idx + 1) & 7), the -1.0f that
//   maps [1,2) onto [0,1), and finally `(max - min) * t + min` as one fmadds.
//   The wobble impulse is the bounded VECTOR draw (DWARF RandomVector(Vector3, Vector3)):
//   TWO LCG steps whose two high words are packed across THREE ring slots at the Vector slot
//   ((idx + 3) & 4), returning the quad primed by the PREVIOUS call. That packing
//   (insrwi 21,9 / insrwi 10,9 + srwi 19 / inslwi 23,9) is byte-identical to the already
//   committed BrnEffects::Utils::Vector3Randomiser::RandomiseXYZ @0x82277EC8, which is what
//   identifies it. Called BY NAME here; nothing is poked into the Random by offset.
// ============================================================================
void CameraShake::Update(Matrix44Affine& lrTransform, const Parameters& lrParams,
                         Random& lrRandom, f32 lfTimestep, f32 lfSpeedRatio)
{
    // ---- the per-frame angular jitter, in degrees ---------------------------
    // Three independent draws; the vrlimi128 masks put them in Euler lanes 0, 1 and 2 (the
    // ZXY convention's pitch, yaw and roll). The w lane is Vector3's don't-care.
    Vector3 lShakeAngles;
    lShakeAngles.mV.x = lrRandom.RandomFloat(-lrParams.mfXYShakeMagnitudeDegs,   // vrlimi128 v13, v0,  8, 0
                                           lrParams.mfXYShakeMagnitudeDegs);
    lShakeAngles.mV.y = lrRandom.RandomFloat(-lrParams.mfXYShakeMagnitudeDegs,   // vrlimi128 v13, v12, 4, 3
                                           lrParams.mfXYShakeMagnitudeDegs);
    lShakeAngles.mV.z = lrRandom.RandomFloat(-lrParams.mfZShakeMagnitudeDegs,    // vrlimi128 v13, v10, 2, 2
                                           lrParams.mfZShakeMagnitudeDegs);

    // ---- the carried wobble: a critically-ish damped random walk ------------
    // The four live f32 are lifted into two Vector3 temporaries with the z/w lanes zeroed
    // (the asm's stfs 0.0 into the third slot of each 16-byte stack block) -- the wobble only
    // ever has pitch and yaw, never roll.
    const Vector3 lWobble(mfCurrentWobbleX, mfCurrentWobbleY, 0.0f);
    const Vector3 lWobbleVel(mfCurrentWobbleXVel, mfCurrentWobbleYVel, 0.0f);

    // ARTIST flips all four sign bits, including the zero lanes.
    const Vector3 lWobbleMax(lrParams.mfXYWobbleMagnitudeDegs,
                             lrParams.mfXYWobbleMagnitudeDegs, 0.0f);
    const __vector4 lvOnes = __vspltisw(-1);
    const __vector4 lvSign = __vslw(lvOnes, lvOnes);
    const Vector3 lWobbleMin(__vxor(lWobbleMax.mV, lvSign));
    const Vector3 lImpulse = lrRandom.RandomVector(lWobbleMin, lWobbleMax);
    const Vector3 lRestoring(__vsubfp(__vxor(lWobble.mV, lvSign), lWobbleVel.mV));
    const Vector3 lAcceleration = ShakeScaleAdd(lRestoring, lrParams.mfWobbleCenteringFactor, lImpulse);

    // The velocity takes the acceleration WHOLE (no timestep on this edge -- the console's
    // `vaddfp v0, v10, v0`); only the position integrates over lfTimestep.
    const Vector3 lNewWobbleVel = ShakeAdd(lWobbleVel, lAcceleration);
    const Vector3 lNewWobble    = ShakeScaleAdd(lNewWobbleVel, lfTimestep, lWobble);   // vmaddfp v0, v0, v9, v5

    mfCurrentWobbleXVel = lNewWobbleVel.mV.x;   // stfs f13, 8(r10)
    mfCurrentWobbleYVel = lNewWobbleVel.mV.y;   // stfs f0, 0xC(r10)
    mfCurrentWobbleX    = lNewWobble.mV.x;      // stfs f0, 0(r10)
    mfCurrentWobbleY    = lNewWobble.mV.y;      // stfs f0, 4(r10)

    // ---- degrees -> radians, scaled by the caller's amount ------------------
    // ⚠️ lfSpeedRatio is the COMMITTED parameter name and is INFERRED, not attested: the asm
    // only shows it multiplying the final angle. The two call sites that were read
    // (BehaviourGameplayBumper::Update @0x82227134 passes a behaviour f32 * 3.0f;
    // ImpactShakeController::Update @0x822438AC passes *this * 15.0f) both read as a shake
    // AMOUNT rather than a speed ratio. Left alone rather than churned.
    const Vector3 lEulerAnglesRads = ShakeScale(ShakeAdd(lShakeAngles, lNewWobble),
                                           rw::math::fpu::DEGREES_TO_RADIANS * lfSpeedRatio);

    // ---- build the rotation and pre-multiply --------------------------------
    // The console materialises an IDENTITY on the stack (three 1.0f from flt_82001C98 on the
    // diagonal, a zero wAxis) and rotates it IN PLACE -- r3 is both the argument and the
    // buffer it reads back from afterwards.
    Matrix44Affine lShakeRotation;
    lShakeRotation.SetIdentity();
    RotateMatrix44AffineByEulerAnglesZXY(lShakeRotation, lEulerAnglesRads);

    // lrTransform = lShakeRotation * lrTransform (row-vector convention). Only the wAxis row
    // picks up the transform's own translation, which is why a pure rotation leaves the camera
    // position exactly where it was.
    const Matrix44Affine lOriginal = lrTransform;
    lrTransform.xAxis = TransformRow(lShakeRotation.xAxis, lOriginal);
    lrTransform.yAxis = TransformRow(lShakeRotation.yAxis, lOriginal);
    lrTransform.zAxis = TransformRow(lShakeRotation.zAxis, lOriginal);
    lrTransform.wAxis = TransformPosition(lShakeRotation.wAxis, lOriginal);
}

// DWARF BrnCameraShake.h:111. No X360 symbol -- BehaviourAftertouchCrash::Construct @0x822461F8
// inlines it on its +0x370 member: `stfs f0(0.0)` at 4/8/0xC/0x10(r10) (the embedded shake's own
// Construct, @0x82246488..0x82246494) and then at 0(r10) (@0x82246498).
void CameraImpactEffect::Construct()
{
    mCameraShake.Construct();
    mfImpactFactor = 0.0f;
}

// DWARF BrnCameraShake.h:118, PS3 @0x28074 (the out-of-line body):
//   0x28088  addi  this, this, 4                 ; &mCameraShake
//   0x28090  lfs   f0, 0x18(lParameters)         ; mfShakeFrequencyScale
//   0x28098  lfs   f2, 0x14(lParameters)         ; mfShakeMagnitude
//   0x2809C  fmuls f1, f0, f1                    ; frequency scale * timestep
//   0x280A0  fmuls f2, f13(mfImpactFactor), f2   ; impact * magnitude
//   0x280AC  bl    CameraShake::Update(transform, lParameters.mShakeParams, random, f1, f2)
//   0x280B8  fsubs f13, 0.0, impact ; 0x280CC fmadds f0, decay(+0x10), f13, impact
// The X360 inlines it into BehaviourAftertouchCrash::Update (0x8222921C..0x82229280) with the
// rig's constant block folded in: f1 is the bare timestep (its frequency scale is 1.0, and
// x * 1.0 == x for every x), f2 = impact * 60.0 (`fmuls f2, f13, f0` @0x8222926C), and the decay
// is `fneg f13, impact ; fmadds f0, f13, 0.06, impact` (@0x82229278/0x8222927C) -- the same
// value as the PS3's `0.0 - impact` for every input (the two differ only in the sign of a zero
// intermediate, and x + (+-0) with x == +-0 rounds to the same result).
// ⭐ The decay is ONE fmadds on both consoles (X360 @0x8222927C, PS3 @0x280CC): -impact * decay + impact
// rounded once (ROUNDING_RULE 3, FX-GATE crash parity 2026-09-25). The PC's separate multiply and add
// missed it by an ulp on 583 of 20000 impact factors in [0, 1) at the rig's decay 0.06, and the factor
// carries into the next frame's shake scale.
// The shake runs on the camera's transform in place (the rig passes the camera itself, r4 = r24,
// whose transform is its +0x00 member).
void CameraImpactEffect::Update(Camera& lrCamera, const Parameters& lrParameters, Random& lrRandom,
                                f32 lfTimestep)
{
    mCameraShake.Update(lrCamera.mTransform, lrParameters.mShakeParams, lrRandom,
                        lrParameters.mfShakeFrequencyScale * lfTimestep,
                        mfImpactFactor * lrParameters.mfShakeMagnitude);

    mfImpactFactor = (-mfImpactFactor) * lrParameters.mfShakeDecayFactor + mfImpactFactor;
}
}
}
}
