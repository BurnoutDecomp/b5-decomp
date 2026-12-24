#pragma once

// Canonical RenderWare SDK home for the rw::math::vpu Matrix44Affine operation
// vocabulary (EARenderWare rwmath 1.02.00, rw/math/vpu/matrix44affine_operation.h --
// sibling to types.h and vector3_operation.h). The free-function names and the
// member spellings (xAxis/yAxis/zAxis/wAxis, Pos()) are locked from the public
// rwmath headers and the DecFIGS DWARF call lists (BrnPositionLag.cpp attests live
// instances of InverseOfMatrixWithOrthonormal3x3 / TransformPoint / TransformVector
// adjacent to the Matrix44Affine type).
//
// The console SDK implements these over AltiVec/VMX SIMD on the 16-byte
// `VectorIntrinsic` rows: the affine point/vector transforms are a lane-broadcast
// (vspltw128 of each source component) FMA cascade (vmaddfp) over the four 16-byte
// matrix rows; InverseOfMatrixWithOrthonormal3x3 builds the rotation transpose with
// vmrglw/vmrghw lane-merge permutes and computes the inverse translation as the
// transpose applied to the negated position (a vsubfp against zero then the same
// FMA cascade). The PC reconstruction operates on the named float lanes of the flat
// Matrix44Affine / Vector3 aggregates in types.h; per-lane f32 math gives exact
// semantic parity with the vspltw128 + vmaddfp accumulation.
//
// gen-tool note: tools/renderware/generate_headers.py only writes rwcore_*.h under
// include/rw/; it never touches rw/math/vpu/, so this hand-maintained header (like
// its siblings types.h / vector3_operation.h) is immune to regeneration.

#include <cmath>
#include "SDKs/XboxMath/XMVectorSinCos.h"                           // std::fmaf / std::sqrt (SLerp's console arithmetic)
#include <limits>                          // SLerpDetail::Dot3's QNaN (ROUNDING_RULE 1 overflow)
#include "SDKs/XboxMath/XMVectorACos.h"    // XboxMath::XMVectorACos (X360 0x821F0980), SLerp's endpoint angle
#include "SDKs/XboxMath/XMVectorATan.h"    // XboxMath::XMVectorATan (X360 0x821F0A70), SLerp's rotation angle
#include "SDKs/XboxMath/XMVectorSinCos.h"  // XboxMath::XMVectorSinCos (inlined in SLerp @0x82216BB8), the arc
#include "rw/math/vpu/types.h"             // rw::math::vpu::Matrix44Affine / Vector3
#include "rw/math/vpu/vector3_operation.h" // Vector3 operator+/-, Mult, Lerp
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/trig_operation_inline.h"   // SinCos

namespace rw
{
namespace math
{
namespace vpu
{
    // DecFIGS rw/math/vpu/detail/constants_operation_inline.h:248 (always_inline in the SDK; the text is
    // Matrix44Affine(gIVector, gJVector, gKVector, vspltisw(0))): ARTIST PropManager::GetPropInertia
    // 0x826126EC..0x8261274C builds its `lIdentity` from the three unit-axis registers 0x82181500 / 0x82181510 /
    // 0x82181520 and a vspltisw 0 row. Declared here beside the Matrix44Affine operations; the DWARF home is the
    // constants header, which does not see Matrix44Affine in this tree.
    __forceinline Matrix44Affine GetMatrix44Affine_Identity()
    {
        return Matrix44Affine(detail::gIVector, detail::gJVector, detail::gKVector, __vspltisw(0));
    }

    // DecFIGS rw/math/vpu/detail/constants_operation_inline.h:253 (the constants header's next function after the
    // identity above, same declaration shape; _compile/CgsGraphicsUnity.cpp:7931 lists the out-of-line copy of the
    // PS3 build). ARTIST keeps no out-of-line copy: Model::SetupShaderConstantsForInstancing 0x827FBCEC / 0x827FBD00..
    // 0x827FBD10 expands it once, `vspltisw v0,0` then four `stvx128 v0` per element of the unused tail of its
    // Matrix44Affine[5] (DWARF CgsModel.cpp:572 / :577 loops, the assignment through Matrix44Affine::operator=).
    __forceinline Matrix44Affine GetMatrix44Affine_Zero()
    {
        return Matrix44Affine(__vspltisw(0), __vspltisw(0), __vspltisw(0), __vspltisw(0));
    }

    // DecFIGS rw/math/vpu/detail/matrix44affine_operation_inline.h:614 (locals row0..row3 at :620..:623 and `one`
    // at :625, _compile/CgsSceneManagerUnity.cpp:17481); always_inline in the SDK (LegacySrc rwmath 1.02.00
    // matrix44affine_operation_inline.h:586 spells it `inline __attribute__ ((always_inline))`, the same keyword
    // as Mult and IsValid below), so ARTIST keeps no out-of-line copy and expands it in every caller. ARTIST
    // SceneManagerModule::ProcessSphereTestFast 0x828D41A0..0x828D41E8: `vspltisw v13,1 ; vcfsx v13,v13,0` (one),
    // the translation row stored whole, and `vrlimi128` with masks 8 / 4 / 2 over the zero rows (one's lane
    // into X / Y / Z).
    __forceinline Matrix44Affine Matrix44AffineFromTranslation(Vector3::InParam trans)
    {
        VectorIntrinsic row0 = __vspltisw(0);
        VectorIntrinsic row1 = __vspltisw(0);
        VectorIntrinsic row2 = __vspltisw(0);
        VectorIntrinsic row3 = trans.mV;

        VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);

        row0 = _asmSwizzleStore<VectorAxisX, VectorAxisX>(row0, one);
        row1 = _asmSwizzleStore<VectorAxisY, VectorAxisY>(row1, one);
        row2 = _asmSwizzleStore<VectorAxisZ, VectorAxisZ>(row2, one);
        return Matrix44Affine(Vector3(row0), Vector3(row1), Vector3(row2), Vector3(row3));
    }

    // -- 3x3 orthonormality tripwires ---------------------------------------------------
    // DecFIGS rw/math/vpu/detail/matrix44affine_operation_inline.h: GetNormalError3x3 :906, IsNormal3x3 :911,
    // GetOrthogonalError3x3 :916, IsOrthogonal3x3 :931. Each is always_inline in the SDK (the reference header's
    // matrix44affine_operation_inline.h:865-893 spells them `inline __attribute__ ((always_inline))`), so ARTIST
    // keeps no out-of-line copy and expands them at every caller (UpdateWheels 0x82625E40.., DetachWheel
    // 0x8260E430..): the 3x3 error is the Matrix33 error over the affine's first three rows, tested with
    // IsZero(VecFloat, tolerance). The Matrix33 reads of a Matrix44Affine are the SDK's own reinterpret of the
    // affine (its first three rows are a Matrix33 in memory: xAxis / yAxis / zAxis at +0 / +0x10 / +0x20).
    __forceinline VecFloat GetNormalError3x3(Matrix44Affine::InParam matrix)
    {
        return GetNormalError(*reinterpret_cast<const Matrix33*>(&matrix));
    }

    // DecFIGS matrix44affine_operation_inline.h:911; always_inline in the SDK (the reference header :870), ARTIST
    // keeps no out-of-line copy (see the block comment above).
    __forceinline bool IsNormal3x3(Matrix44Affine::InParam matrix, VecFloat::InParam tolerance)
    {
        return IsZero(GetNormalError3x3(matrix), tolerance);
    }

    // DecFIGS matrix44affine_operation_inline.h:916; always_inline in the SDK (the reference header :875), ARTIST
    // keeps no out-of-line copy. The cast is the SDK's own reinterpret of the affine as its leading Matrix33
    // (reference header :877), the same as GetNormalError3x3 above.
    __forceinline VecFloat GetOrthogonalError3x3(Matrix44Affine::InParam matrix)
    {
        return GetOrthogonalError(*reinterpret_cast<const Matrix33*>(&matrix));
    }

    // DecFIGS matrix44affine_operation_inline.h:931; always_inline in the SDK (the reference header :890), ARTIST
    // keeps no out-of-line copy.
    __forceinline bool IsOrthogonal3x3(Matrix44Affine::InParam matrix, VecFloat::InParam tolerance)
    {
        return IsZero(GetOrthogonalError3x3(matrix), tolerance);
    }

    // -- affine transforms --------------------------------------------------------------

    // TransformVector(m, v): rotate the vector by the affine's upper 3x3 (rows
    // xAxis/yAxis/zAxis); the translation row (wAxis) is NOT added -- a direction
    // transform. X360 shape: vspltw128(v.x/y/z) broadcast + vmaddfp cascade over the
    // three rotation rows (xAxis*v.x + yAxis*v.y + zAxis*v.z).
    inline Vector3 TransformVector(const Matrix44Affine& lrMatrix, Vector3 lvVector)
    {
        const f32 lfX = lvVector.mV.x;
        const f32 lfY = lvVector.mV.y;
        const f32 lfZ = lvVector.mV.z;

        Vector3 lvResult;
        lvResult.mV.x = lrMatrix.xAxis.mV.x * lfX + lrMatrix.yAxis.mV.x * lfY + lrMatrix.zAxis.mV.x * lfZ;
        lvResult.mV.y = lrMatrix.xAxis.mV.y * lfX + lrMatrix.yAxis.mV.y * lfY + lrMatrix.zAxis.mV.y * lfZ;
        lvResult.mV.z = lrMatrix.xAxis.mV.z * lfX + lrMatrix.yAxis.mV.z * lfY + lrMatrix.zAxis.mV.z * lfZ;
        lvResult.mV.w = 0.0f;
        return lvResult;
    }

    // TransformPoint(m, p): transform the point by the full affine -- rotate by the
    // 3x3 (rows xAxis/yAxis/zAxis) and add the translation row (wAxis). X360 shape:
    // vspltw128(p.x/y/z) broadcast + vmaddfp cascade over all four rows
    // (xAxis*p.x + yAxis*p.y + zAxis*p.z + wAxis).
    inline Vector3 TransformPoint(const Matrix44Affine& lrMatrix, Vector3 lvPoint)
    {
        const f32 lfX = lvPoint.mV.x;
        const f32 lfY = lvPoint.mV.y;
        const f32 lfZ = lvPoint.mV.z;

        Vector3 lvResult;
        lvResult.mV.x = lrMatrix.xAxis.mV.x * lfX + lrMatrix.yAxis.mV.x * lfY + lrMatrix.zAxis.mV.x * lfZ + lrMatrix.wAxis.mV.x;
        lvResult.mV.y = lrMatrix.xAxis.mV.y * lfX + lrMatrix.yAxis.mV.y * lfY + lrMatrix.zAxis.mV.y * lfZ + lrMatrix.wAxis.mV.y;
        lvResult.mV.z = lrMatrix.xAxis.mV.z * lfX + lrMatrix.yAxis.mV.z * lfY + lrMatrix.zAxis.mV.z * lfZ + lrMatrix.wAxis.mV.z;
        lvResult.mV.w = 0.0f;
        return lvResult;
    }

    // rwmath 1.02.00 TransformVector / TransformPoint (DecFIGS matrix44affine_operation_platform_inline.h
    // :32 / :48, the lines of rwmath 1.02.00's PPU header): the three splats, then the matrix ROW first in
    // every multiply, `vmaddfp(matrix.xAxis, xSplat, ...)`. ARTIST: Brn3DUserSpaceEffectControl::
    // AttachEmitterPosition 0x82696C08 (row * xSplat + T3) and rw::collision::TriangleVolume::GetPoints
    // 0x82BB1230 (exact only row-first). The PPU's first TransformVector step multiplies-adds against
    // vspltisw 0; the Xenon body multiplies (the XDK does not fold vmaddfp(a, b, +0)).
    // The splat-first order seen in rw::collision's GetBBox functions is Mult(Matrix44Affine,
    // Matrix44Affine) below, not a second TransformPoint (CapsuleVolume::GetBBox 0x82BAF9C8).
    inline Vector3 TransformVector(Vector3::InParam vec, Matrix44Affine::InParam matrix)
    {
        const VectorIntrinsic tmp = vec.mV;
        const VectorIntrinsic xSplat = __vspltw(tmp, 0);
        const VectorIntrinsic ySplat = __vspltw(tmp, 1);
        const VectorIntrinsic zSplat = __vspltw(tmp, 2);
        VectorIntrinsic result = __vmulfp(matrix.xAxis.mV, xSplat);
        result = __vmaddfp(matrix.yAxis.mV, ySplat, result);
        result = __vmaddfp(matrix.zAxis.mV, zSplat, result);
        return Vector3(result);
    }

    inline Vector3 TransformPoint(Vector3::InParam pt, Matrix44Affine::InParam matrix)
    {
        const VectorIntrinsic tmp = pt.mV;
        const VectorIntrinsic xSplat = __vspltw(tmp, 0);
        const VectorIntrinsic ySplat = __vspltw(tmp, 1);
        const VectorIntrinsic zSplat = __vspltw(tmp, 2);
        VectorIntrinsic result = __vmaddfp(matrix.xAxis.mV, xSplat, matrix.wAxis.mV);
        result = __vmaddfp(matrix.yAxis.mV, ySplat, result);
        result = __vmaddfp(matrix.zAxis.mV, zSplat, result);
        return Vector3(result);
    }

    // -- composition --------------------------------------------------------------------

    // Mult(m, b): the affine matrix product `m * b` (row-major), rwmath 1.02.00's body (DecFIGS
    // matrix44affine_operation_platform_inline.h:82, `Matrix44Affine Mult(Matrix44Affine,
    // Matrix44Affine)`): each element of m's rows is splatted (sp0..sp3) and multiplies b's rows
    // SPLAT FIRST, `vmaddfp(sp0, bx, zero)` .. `vmaddfp(sp3, bx, b.wAxis)`, accumulated over by and
    // bz. Xenon multiplies where the PPU adds zero (the XDK does not fold vmaddfp(a, b, +0)):
    // ARTIST rw::collision::CapsuleVolume::GetBBox 0x82BAFA08 `vmulfp128 v8(sp2), v12(bx)`, then
    // 0x82BAFA10 `vmaddfp sp3 * bx + b.wAxis`; the rows the caller drops are dead code there.
    // The SDK declares it `inline __attribute__ ((always_inline))` (LegacySrc rwmath 1.02.00
    // ps3/ppu/matrix44affine_operation_platform_inline.h), the GCC spelling of a forced inline, as
    // for IsValid(Matrix44Affine) below; ARTIST inlines it into the /Os rwcollision GetBBox.
    // operator*(a, b) is Mult(a, b) (matrix44affine_operation_inline.h).
    __forceinline Matrix44Affine Mult(Matrix44Affine::InParam m, Matrix44Affine::InParam b)
    {
        VectorIntrinsic sp0, sp1, sp2, sp3;
        VectorIntrinsic ma0, ma1, ma2, ma3;
        VectorIntrinsic bx = b.xAxis.mV;
        VectorIntrinsic by = b.yAxis.mV;
        VectorIntrinsic bz = b.zAxis.mV;

        sp0 = __vspltw(m.xAxis.mV, 0);
        sp1 = __vspltw(m.yAxis.mV, 0);
        sp2 = __vspltw(m.zAxis.mV, 0);
        sp3 = __vspltw(m.wAxis.mV, 0);

        ma0 = __vmulfp(sp0, bx);
        ma1 = __vmulfp(sp1, bx);
        ma2 = __vmulfp(sp2, bx);
        ma3 = __vmaddfp(sp3, bx, b.wAxis.mV);

        sp0 = __vspltw(m.xAxis.mV, 1);
        sp1 = __vspltw(m.yAxis.mV, 1);
        sp2 = __vspltw(m.zAxis.mV, 1);
        sp3 = __vspltw(m.wAxis.mV, 1);

        ma0 = __vmaddfp(sp0, by, ma0);
        ma1 = __vmaddfp(sp1, by, ma1);
        ma2 = __vmaddfp(sp2, by, ma2);
        ma3 = __vmaddfp(sp3, by, ma3);

        sp0 = __vspltw(m.xAxis.mV, 2);
        sp1 = __vspltw(m.yAxis.mV, 2);
        sp2 = __vspltw(m.zAxis.mV, 2);
        sp3 = __vspltw(m.wAxis.mV, 2);

        sp0 = __vmaddfp(sp0, bz, ma0);
        sp1 = __vmaddfp(sp1, bz, ma1);
        sp2 = __vmaddfp(sp2, bz, ma2);
        sp3 = __vmaddfp(sp3, bz, ma3);

        return Matrix44Affine(
            Vector3(sp0),
            Vector3(sp1),
            Vector3(sp2),
            Vector3(sp3)
            );
    }
    __forceinline Matrix44Affine operator*(Matrix44Affine::InParam a, Matrix44Affine::InParam b)
    {
        return Mult(a, b);
    }
    // The compound form (DWARF lists `operator*=` in PhysicalBodyPart::PostVehicleUpdate, BrnPhysicalBodyPart.cpp:646;
    // ARTIST expands it at 0x825BA938..0x825BA9C4).
    __forceinline Matrix44Affine& operator*=(Matrix44Affine::InOutParam a, Matrix44Affine::InParam b)
    {
        a = Mult(a, b);
        return a;
    }

    // -- elementary rotation builders ----------------------------------------------------

    // MakeRotationX/Y/Z(rads): the affine of a right-handed rotation of `lfAngleRads` about
    // one axis, row-major, with a ZERO translation row (NOT (0,0,0,1) -- the SDK leaves the
    // affine's fourth row at zero, which is what makes Mult(rot, m) leave m's position alone
    // and Mult(m, rot) swing it about the origin).
    //
    // ADDITIVE GROW 2026-08-02 (rotate-helper wave). These are the console SDK's own three
    // inlines -- DecFIGS attributes them to matrix44affine_operation_platform_inline.h
    // :239/:240 (X), :253 (Y) and :269 (Z) -- and the assignment of line to axis is not a
    // guess: it falls straight out of which builders each caller uses.
    //     BehaviourGameplayExternal::CalculateCameraTransform  -> :239/:240 ONLY, and its asm
    //         builds exactly one X rotation (from the authored down-angle).
    //     BehaviourGameplayExternal::ApplyJumpEffects          -> :253 and :269 ONLY, and its
    //         asm builds exactly one Y (yaw drift) and one Z (dutch drift).
    //     Camera::Utils::RotateMatrix44AffineByEulerAnglesZXY  -> ALL THREE, and its asm
    //         builds all three.
    // The row contents below were read off the console's vperm/vrlimi128 packing in those
    // functions, and they independently reproduce the two hand-de-inlined `XMMatrixRotationX`
    // / `XMMatrixRotationY` that BrnBehaviourRotateAboutVehicle.cpp has carried since
    // 2026-07 -- whose comment already said "DELETE-WHEN: an rw/math home for the rotation
    // builders lands". This is that home.
    //
    // Use the native paired SinCos polynomial for the rotation basis.
    inline Matrix44Affine MakeRotationX(f32 lfAngleRads)
    {
        f32 lfSin, lfCos;
        XboxMath::XMVectorSinCos(&lfSin, &lfCos, lfAngleRads);

        Matrix44Affine lResult;
        const VectorIntrinsic lXAxisIntrinsic = { 1.0f,    0.0f,   0.0f, 0.0f }; const Vector3 lXAxis(lXAxisIntrinsic);
        lResult.xAxis = lXAxis;
        const VectorIntrinsic lYAxisIntrinsic = { 0.0f,  lfCos, lfSin, 0.0f }; const Vector3 lYAxis(lYAxisIntrinsic);
        lResult.yAxis = lYAxis;
        const VectorIntrinsic lZAxisIntrinsic = { 0.0f, -lfSin, lfCos, 0.0f }; const Vector3 lZAxis(lZAxisIntrinsic);
        lResult.zAxis = lZAxis;
        const VectorIntrinsic lWAxisIntrinsic = { 0.0f,    0.0f,   0.0f, 0.0f }; const Vector3 lWAxis(lWAxisIntrinsic);
        lResult.wAxis = lWAxis;
        return lResult;
    }

    inline Matrix44Affine MakeRotationY(f32 lfAngleRads)
    {
        f32 lfSin, lfCos;
        XboxMath::XMVectorSinCos(&lfSin, &lfCos, lfAngleRads);

        Matrix44Affine lResult;
        const VectorIntrinsic lXAxisIntrinsic = { lfCos, 0.0f, -lfSin, 0.0f }; const Vector3 lXAxis(lXAxisIntrinsic);
        lResult.xAxis = lXAxis;
        const VectorIntrinsic lYAxisIntrinsic = {  0.0f, 1.0f,    0.0f, 0.0f }; const Vector3 lYAxis(lYAxisIntrinsic);
        lResult.yAxis = lYAxis;
        const VectorIntrinsic lZAxisIntrinsic = { lfSin, 0.0f,  lfCos, 0.0f }; const Vector3 lZAxis(lZAxisIntrinsic);
        lResult.zAxis = lZAxis;
        const VectorIntrinsic lWAxisIntrinsic = {  0.0f, 0.0f,    0.0f, 0.0f }; const Vector3 lWAxis(lWAxisIntrinsic);
        lResult.wAxis = lWAxis;
        return lResult;
    }

    inline Matrix44Affine MakeRotationZ(f32 lfAngleRads)
    {
        f32 lfSin, lfCos;
        XboxMath::XMVectorSinCos(&lfSin, &lfCos, lfAngleRads);

        Matrix44Affine lResult;
        const VectorIntrinsic lXAxisIntrinsic = {  lfCos, lfSin, 0.0f, 0.0f }; const Vector3 lXAxis(lXAxisIntrinsic);
        lResult.xAxis = lXAxis;
        const VectorIntrinsic lYAxisIntrinsic = { -lfSin, lfCos, 0.0f, 0.0f }; const Vector3 lYAxis(lYAxisIntrinsic);
        lResult.yAxis = lYAxis;
        const VectorIntrinsic lZAxisIntrinsic = {   0.0f,  0.0f, 1.0f, 0.0f }; const Vector3 lZAxis(lZAxisIntrinsic);
        lResult.zAxis = lZAxis;
        const VectorIntrinsic lWAxisIntrinsic = {   0.0f,  0.0f, 0.0f, 0.0f }; const Vector3 lWAxis(lWAxisIntrinsic);
        lResult.wAxis = lWAxis;
        return lResult;
    }

    // DecFIGS detail/ps3/ppu/matrix44affine_operation_platform_inline.h:229 / :246 / :261 (always_inline there): the SDK's own
    // rotation builders, one paired SinCos and the four rows from VecFloat lanes. ARTIST expands them in
    // BehaviourGameplayExternal::CalculateCameraTransform (X, 0x8220E8B4..0x8220EA78) and ApplyJumpEffects (Y and Z).
    __forceinline Matrix44Affine Matrix44AffineFromXRotationAngle(VecFloat::InParam angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero = GetVecFloat_Zero();
        const VecFloat one  = GetVecFloat_One();
        return Matrix44Affine(
            Vector3(one,  zero, zero),
            Vector3(zero, c,    s),
            Vector3(zero, -s,   c),
            Vector3(zero, zero, zero));
    }

    // DecFIGS :246, always_inline; ARTIST expands it at 0x822250F0 (ApplyJumpEffects).
    __forceinline Matrix44Affine Matrix44AffineFromYRotationAngle(VecFloat::InParam angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero = GetVecFloat_Zero();
        const VecFloat one  = GetVecFloat_One();
        return Matrix44Affine(
            Vector3(c,    zero, -s),
            Vector3(zero, one,  zero),
            Vector3(s,    zero, c),
            Vector3(zero, zero, zero));
    }

    // DecFIGS :261, always_inline; ARTIST expands it at 0x82246BBC (BehaviourLooseAttachment::Update).
    __forceinline Matrix44Affine Matrix44AffineFromZRotationAngle(VecFloat::InParam angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero = GetVecFloat_Zero();
        const VecFloat one  = GetVecFloat_One();
        return Matrix44Affine(
            Vector3(c,    s,    zero),
            Vector3(-s,   c,    zero),
            Vector3(zero, zero, one),
            Vector3(zero, zero, zero));
    }

    // -- general axis-angle rotation builder ---------------------------------------------

    // Matrix44AffineFromAxisRotationAngle(axis, angle): the Rodrigues rotation of `angle`
    // radians about an arbitrary (unit) `axis`, row-major, with a ZERO translation row --
    // the general form of the three MakeRotation{X,Y,Z} above.
    //
    // ADDITIVE GROW 2026-08-19 (wave Q6 / the jointed lean+tilt prop response).
    //
    // ⭐ SIGNATURE IS SDK-EXACT, and the row contents are ASM-VERIFIED -- neither is inferred.
    //   * The declaration is copied from the shipped rwmath public header,
    //     references/LegacySrc/BrnEntityModuleUnity/EARenderWare/stable/external/rwmath/
    //     1.02.00/include/rw/math/vpu/matrix44affine_operation.h:116
    //         Matrix44Affine Matrix44AffineFromAxisRotationAngle(Vector3::InParam inputAxis,
    //                                                            VecFloat::InParam angle);
    //     (VecFloat is Vector4 in this tree -- BrnCommonTypes.h:23 -- hence the type below.)
    //   * The BODY is the SDK's own, detail/ps3/ppu/matrix44affine_operation_platform_inline.h
    //     :177-208: SinCos(angle) -> s,c ; t = 1 - c ; then the twelve products below.
    //   * And the X360 build AGREES INSTRUCTION FOR INSTRUCTION. PropManager::
    //     HandleContactWithLeanProp inlines this builder at 0x82610140..0x82610370 and every
    //     term is readable, with v127/v0/v13 the broadcast axis lanes ax/ay/az
    //     (`vspltw128 v127, v125, 0` @0x82610060, `vspltw128 v0, v125, 1` and
    //     `vspltw128 v13, v125, 2` @0x826102C4/C8):
    //         vsubfp128 v11, v122, v12   @0x826102D8   t   = 1 - c        (v122 == 1.0f)
    //         vmulfp128 v9,  v11, v127                 tx  = t * ax
    //         vmulfp128 v10, v11, v0                   ty  = t * ay
    //         vmulfp128 v11, v11, v13                  tz  = t * az
    //         vmulfp128 v8,  v11, v127   @0x826102BC   sx  = s * ax   (v11 == s at that pt)
    //         vmulfp128 v6,  v11, v0                   sy  = s * ay
    //         vmulfp128 v7,  v11, v13                  sz  = s * az
    //         vmaddfp128 v1, v9,  v127, v1  @0x826102F8   xAxis.x = tx*ax + c
    //         vmaddfp    v2, v9,  v7,   v0  @0x826102F4   xAxis.y = tx*ay + sz
    //         vsubfp     v5, v3,  v6        @0x8261030C   xAxis.z = tx*az - sy
    //         vsubfp     v7, v5,  v7        @0x82610308   yAxis.x = ty*ax - sz
    //         vmaddfp    v9, v10, v12,  v0  @0x826102FC   yAxis.y = ty*ay + c
    //         vmaddfp    v10,v10, v8,   v13 @0x82610300   yAxis.z = ty*az + sx
    //         vmaddfp128 v6, v11, v127, v6  @0x82610310   zAxis.x = tz*ax + sy
    //         vmulfp128  v7, v11, v0        @0x8261031C   zAxis.y = tz*ay - sx
    //         vmaddfp    v13,v11, v12,  v13 @0x82610304   zAxis.z = tz*az + c
    //     (Operand order per the split documented in scratchpad/waveQ2/parked/
    //      PropManager_07_HandleContactWithLeanProp.cpp §B: plain `vmaddfp vD,vA,vB,vC` is
    //      vA*vC+vB while VMX128 `vmaddfp128` is vA*vB+vC. Both readings are used above and
    //      both land on the same twelve SDK terms.)
    //
    // FLAG (PC-platform, numeric) -- the same de-optimisation MakeRotationX/Y/Z above already
    // carry: the console evaluates s and c with ONE inlined SinCos minimax over a 2*pi-reduced
    // argument (the range-reduction register unk_82000C60 == {pi, 2pi, 1/pi, 1/2pi} loaded at
    // 0x82610140 and the coefficient blocks unk_82000BD0/BE0/BF0 and C00/C10/C20). std::sin /
    // std::cos are the exact forms -- numerically tighter than the console's approximation,
    // never a placeholder. The BRANCH-FREE structure and every sign below are transcribed.
    //
    // The angle arrives as a broadcast VecFloat (all four lanes equal, `vspltw`-seeded); lane
    // .x is read, exactly as the console's own scalar extraction does.
    //
    // ⚠️ SPELLED `float`, NOT `f32`, ON PURPOSE. `f32` is `typedef float f32` from
    // b5-decomp/src/types.hpp -- a GAME header this VENDOR header does not (and should not)
    // include. Every pre-existing function in this file that takes an `f32` therefore only
    // parses because the including TU happened to pull types.hpp first; including this header
    // standalone is a wall of C2146/C2065 on `f32` (measured 2026-08-19 while probing this
    // addition). The two types are identical, so the pre-existing signatures are left alone --
    // but nothing new is added to that debt. REPORTED to the conductor as a separate finding.
    inline Matrix44Affine Matrix44AffineFromAxisRotationAngle(Vector3 lvAxis, Vector4 lvfAngle)
    {
        const float lfSin = std::sin(lvfAngle.mV.x);
        const float lfCos = std::cos(lvfAngle.mV.x);
        const float lfT   = 1.0f - lfCos;

        const float lfTx = lfT * lvAxis.mV.x;
        const float lfTy = lfT * lvAxis.mV.y;
        const float lfTz = lfT * lvAxis.mV.z;
        const float lfSx = lfSin * lvAxis.mV.x;
        const float lfSy = lfSin * lvAxis.mV.y;
        const float lfSz = lfSin * lvAxis.mV.z;

        Matrix44Affine lResult;
        const VectorIntrinsic lXAxisIntrinsic = { lfTx * lvAxis.mV.x + lfCos,
                                 lfTx * lvAxis.mV.y + lfSz,
                                 lfTx * lvAxis.mV.z - lfSy, 0.0f }; const Vector3 lXAxis(lXAxisIntrinsic);
        lResult.xAxis = lXAxis;
        const VectorIntrinsic lYAxisIntrinsic = { lfTy * lvAxis.mV.x - lfSz,
                                 lfTy * lvAxis.mV.y + lfCos,
                                 lfTy * lvAxis.mV.z + lfSx, 0.0f }; const Vector3 lYAxis(lYAxisIntrinsic);
        lResult.yAxis = lYAxis;
        const VectorIntrinsic lZAxisIntrinsic = { lfTz * lvAxis.mV.x + lfSy,
                                 lfTz * lvAxis.mV.y - lfSx,
                                 lfTz * lvAxis.mV.z + lfCos, 0.0f }; const Vector3 lZAxis(lZAxisIntrinsic);
        lResult.zAxis = lZAxis;
        const VectorIntrinsic lWAxisIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lWAxis(lWAxisIntrinsic);
        lResult.wAxis = lWAxis;
        return lResult;
    }

    // DecFIGS lists the SDK's own builder under Debug3DImmediateRender::DrawCircle / DrawCylinder / DrawCapsule: one paired
    // SinCos on the vector register, t = 1 - c, and the nine terms packed row by row. ARTIST expands it at
    // 0x8281DB18..0x8281DD64 (DrawCircle), with the zero translation row packed from the VecFloat zero (0x8281DCC8).
    __forceinline Matrix44Affine Matrix44AffineFromAxisRotationAngle(Vector3::InParam inputAxis, VecFloat::InParam angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        VecFloat t = GetVecFloat_One() - c;
        VecFloat tx = t * inputAxis.X();
        VecFloat ty = t * inputAxis.Y();
        VecFloat tz = t * inputAxis.Z();
        VecFloat sx = s * inputAxis.X();
        VecFloat sy = s * inputAxis.Y();
        VecFloat sz = s * inputAxis.Z();
        const VecFloat zero = GetVecFloat_Zero();
        return Matrix44Affine(
            Vector3(tx * inputAxis.X() + c,  tx * inputAxis.Y() + sz, tx * inputAxis.Z() - sy),
            Vector3(ty * inputAxis.X() - sz, ty * inputAxis.Y() + c,  ty * inputAxis.Z() + sx),
            Vector3(tz * inputAxis.X() + sy, tz * inputAxis.Y() - sx, tz * inputAxis.Z() + c),
            Vector3(zero, zero, zero));
    }

    // -- orthonormalisation -------------------------------------------------------------

    // OrthoNormalize3x3(m): rebuild the three rotation rows (xAxis/yAxis/zAxis) as a genuinely
    // ORTHONORMAL right-handed basis, leaving the translation row untouched.
    //
    // ⭐⭐⭐ CORRECTED 2026-09-07 (issue #15). Until this commit the body here was three
    // independent Normalize() calls, with a comment claiming that was enough "because the caller
    // feeds three mutually-orthogonal axes". ONE OF THE CALLERS DOES NOT:
    // ExternalPhysicsBody::IntegrateTransform @0x825A7930 -- the only place a car's pose advances
    // -- feeds it the result of the first-order spin step `row += (omega*dt) x row`, whose rows
    // are NOT mutually orthogonal. For rows a,b that step leaves a.b == (omega x a).(omega x b)
    // dt^2 exactly, i.e. a SHEAR proportional to the product of two DIFFERENT angular-velocity
    // components. Normalisation cannot remove a shear, so with the rebuild missing the vehicle
    // basis sheared without bound and was only ever repaired by a path that overwrote the
    // transform outright (a crash reset, PlaceCarOnTrack, flydebug). Measured on the jump ladder
    // before the fix: |cos| between rows reached 0.106 (6.1 deg) with the car in the air, against
    // < 2e-4 on the ground, and the console has no such term at all.
    //
    // THE CONSOLE'S ALGORITHM, read off X360 0x82203B28 instruction by instruction (868 bytes;
    // the raw words were re-decoded with tools/re/vmx128.py rather than trusted from IDA's text,
    // and the vperm control word at 0x82CDA350 -- 00 01 02 03 | 14 15 16 17 | 00 01 02 03 |
    // 00 01 02 03 -- was read out of the image with tools/re/x360rd.py):
    //
    //   1. NORMALISE ALL THREE ROWS into three stack slots (0x82203B2C..0x82203C44). Each is
    //      vmsum3fp128 for the magnitude-squared, vrsqrtefp refined by two Newton-Raphson steps,
    //      then a 4-lane vmulfp128; a zero-length row is selected to ZERO by vcmpeqfp/vsel
    //      (0x82203C64/0x82203C88/0x82203CB0). Normalize() below already reproduces exactly that,
    //      exact-1/sqrt in place of the estimate+refinement, zero guard included.
    //   2. CHOOSE A PIVOT ROW -- the one row that is kept, and from which the other two are
    //      rebuilt (0x82203CBC..0x82203DB8). First on LENGTH: a row of length <= 0 is never the
    //      pivot (len0 dead -> pivot row1; len1 dead -> pivot row2; len2 dead -> pivot row0). If
    //      all three have length, on the pairwise |cos| of the normalised rows
    //          a = |n1.n2|,  b = |n2.n0|,  c = |n0.n1|          (0x82203D0C..0x82203D34, the
    //                                                            vandc against the 0x80000000
    //                                                            splat is the absolute value)
    //      the pivot is the FIRST row of the most orthogonal pair: a smallest -> row1,
    //      b smallest -> row2, c smallest -> row0. The console's own branch order is reproduced
    //      literally below so the ties fall the same way it does.
    //   3. REBUILD THE OTHER TWO BY CROSS PRODUCT (0x82203DBC..0x82203E68), with the pivot i:
    //          row[i+2] = normalize( cross( row[i],   row[i+1] ) )
    //          row[i+1] = normalize( cross( row[i+2], row[i]   ) )
    //      Both are the VMX shifted-cross idiom -- `B*A.yzx - B.yzx*A` followed by one more
    //      `vpermwi128 ..., 0x63` -- and each result is put through the same rsqrt pipeline.
    //      For a right-handed input (z == x cross y) this reproduces the input exactly: with
    //      pivot 0 it is z = cross(x,y) then y = cross(z,x).
    //   4. The translation row is copied through unchanged (`lvx128 v8, r0, r8` where r8 is
    //      src+0x30, `stvx128 v8, r3, 0x30`), and slots 0/1/2 are written to xAxis/yAxis/zAxis
    //      (0x82203E6C..0x82203E8C).
    //
    // FLAG (VMX -> portable, this vendor home's standing convention): the vrsqrtefp estimate plus
    // two Newton steps is reconstructed as an exact 1/sqrt inside Normalize, exactly as Normalize
    // / SLerp / Inverse already are. Numerically tighter, never a placeholder.
    //
    // FLAG (degenerate inputs only): the console's zero guard sits on the LENGTHS the pivot test
    // reads (the vcmpeqfp/vsel at 0x82203C64/C88/CB0 force an exactly-zero length), NOT on the
    // three inline normalisations themselves and not on the two cross-product normalisations
    // (0x82203DDC..0x82203E0C, 0x82203E34..0x82203E64 have no vsel at all). So on the console a
    // zero-length row normalises to NaN -- harmlessly, because the length test routes that row
    // into the write-only slot and it is rebuilt before it is ever read -- while TWO dead rows, or
    // two parallel live ones, make the whole result NaN. Routing through the vendor Normalize
    // below substitutes ZERO for those NaNs. The two agree on every input with three independent
    // non-zero rows, i.e. on everything a caller can reach without already being broken; they
    // differ only in which flavour of garbage a broken basis produces.
    //
    // The decode above was re-derived a second time, blind, from the raw words alone (a fresh
    // reader given only the address and the VMX rules, told nothing of this reconstruction). It
    // returned the same two cross products, the same cyclic keep/rebuild rule, the same
    // slot-to-row map for all three branch targets and the same argmin pivot with the same tie
    // order (C, then B) -- which is the order the branch structure below reproduces literally.
    inline Matrix44Affine OrthoNormalize3x3(const Matrix44Affine& lrMatrix)
    {
        // ---- 1. the three normalised rows (zero-length -> zero, the console's vsel) ----------
        Vector3 laRows[3];
        laRows[0] = Normalize(lrMatrix.xAxis);
        laRows[1] = Normalize(lrMatrix.yAxis);
        laRows[2] = Normalize(lrMatrix.zAxis);

        const float lafLength[3] = { Magnitude(lrMatrix.xAxis),
                                     Magnitude(lrMatrix.yAxis),
                                     Magnitude(lrMatrix.zAxis) };

        // ---- 2. the pivot row -----------------------------------------------------------------
        int liPivot;
        if (!(lafLength[0] > 0.0f))        // 0x82203CC0 vcmpgtfp. len0 > 0  -> 0x82203DB0
        {
            liPivot = 1;
        }
        else if (!(lafLength[1] > 0.0f))   // 0x82203CDC vcmpgtfp. len1 > 0  -> 0x82203DA0
        {
            liPivot = 2;
        }
        else if (!(lafLength[2] > 0.0f))   // 0x82203CF8 vcmpgtfp. len2 > 0  -> 0x82203D7C
        {
            liPivot = 0;
        }
        else
        {
            // the vandc against the 0x80000000 splat == std::fabs
            const float lfA = std::fabs(Dot(laRows[1], laRows[2]));   // 0x82203D14 |n1.n2|
            const float lfB = std::fabs(Dot(laRows[2], laRows[0]));   // 0x82203D0C |n2.n0|
            const float lfC = std::fabs(Dot(laRows[0], laRows[1]));   // 0x82203D1C |n0.n1|

            if (lfB > lfA)                          // 0x82203D4C / 0x82203D64
            {
                liPivot = (lfC > lfA) ? 1 : 0;      // 0x82203D68 / 0x82203D78
            }
            else
            {
                liPivot = (lfC > lfB) ? 2 : 0;      // 0x82203D8C / 0x82203D9C
            }
        }

        // ---- 3. rebuild the other two by cross product ----------------------------------------
        const int liNext = (liPivot + 1) % 3;
        const int liPrev = (liPivot + 2) % 3;
        laRows[liPrev] = Normalize(Cross(laRows[liPivot], laRows[liNext]));
        laRows[liNext] = Normalize(Cross(laRows[liPrev], laRows[liPivot]));

        // ---- 4. publish ------------------------------------------------------------------------
        Matrix44Affine lResult;
        lResult.xAxis = laRows[0];
        lResult.yAxis = laRows[1];
        lResult.zAxis = laRows[2];
        lResult.wAxis = lrMatrix.wAxis;
        return lResult;
    }

    // -- transpose ----------------------------------------------------------------------

    // Transpose(m): DecFIGS matrix44affine_operation_platform_inline.h:131 (locals temp0..temp3 :133..:136,
    // _compile/BrnDirectorUnity.cpp:9400): two high and two low word merges, one merge per output row, and a zero wAxis.
    // ARTIST expands it in ICE::ICEMath::InvertTransformationMatrix (merges 0x8252CB44..0x8252CBA4, zero wAxis 0x8252CB08).
    inline Matrix44Affine Transpose(Matrix44Affine::InParam m)
    {
        VectorIntrinsic temp0 = __vmrghw(m.xAxis.mV, m.zAxis.mV);
        VectorIntrinsic temp1 = __vmrghw(m.yAxis.mV, m.wAxis.mV);
        VectorIntrinsic temp2 = __vmrglw(m.xAxis.mV, m.zAxis.mV);
        VectorIntrinsic temp3 = __vmrglw(m.yAxis.mV, m.wAxis.mV);

        return Matrix44Affine(__vmrghw(temp0, temp1), __vmrglw(temp0, temp1), __vmrghw(temp2, temp3), __vspltisw(0));
    }

    // -- inverse ------------------------------------------------------------------------

    // InverseOfMatrixWithOrthonormal3x3(m): the affine inverse when the upper 3x3 is
    // orthonormal (a pure rotation): the transposed 3x3 and the transpose applied to the
    // negated position. DecFIGS matrix44affine_operation_platform_inline.h:200; the SDK body
    // (rwmath 1.02.00 detail/ps3/ppu/matrix44affine_operation_platform_inline.h) builds the
    // transpose with vmrghw/vmrglw against a zero register and accumulates the translation Z
    // first. ARTIST inlines it in Brn3DUserSpaceEffectControl::AttachEmitterPosition
    // (0x82696BA0..0x82696C04): vspltisw 0, vsubfp(zero, w), the four tempT merges, the three
    // transposed rows, then `vmulfp128 v13,v10(Z),v12(T2)`, `vmaddfp v13,v9(Y),...,v11(T1)`,
    // `vmaddfp v13,v3(X),...,v0(T0)`: splat first, and the first step a vmulfp (the XDK does not
    // fold the PPU form's vmaddfp against the +0 seed).
    inline Matrix44Affine InverseOfMatrixWithOrthonormal3x3(Matrix44Affine::InParam in)
    {
        VectorIntrinsic zero = __vspltisw(0);

        VectorIntrinsic negatePos = __vsubfp(zero, in.wAxis.mV);

        VectorIntrinsic tempT[4];
        tempT[2] = __vmrghw(in.xAxis.mV, in.zAxis.mV);
        tempT[3] = __vmrghw(in.yAxis.mV, zero);
        tempT[0] = __vmrglw(in.xAxis.mV, in.zAxis.mV);
        tempT[1] = __vmrglw(in.yAxis.mV, zero);

        VectorIntrinsic transposedTransform[4];
        transposedTransform[0] = __vmrghw(tempT[2], tempT[3]);
        transposedTransform[1] = __vmrglw(tempT[2], tempT[3]);
        transposedTransform[2] = __vmrghw(tempT[0], tempT[1]);

        VectorIntrinsic Z = __vspltw(negatePos, 2);
        VectorIntrinsic Y = __vspltw(negatePos, 1);
        VectorIntrinsic X = __vspltw(negatePos, 0);

        transposedTransform[3] = __vmulfp(Z, transposedTransform[2]);
        transposedTransform[3] = __vmaddfp(Y, transposedTransform[1], transposedTransform[3]);
        transposedTransform[3] = __vmaddfp(X, transposedTransform[0], transposedTransform[3]);
        return Matrix44Affine(transposedTransform[0], transposedTransform[1], transposedTransform[2], transposedTransform[3]);
    }

    // Inverse(m, determinant): the GENERAL affine inverse -- the adjugate of the upper 3x3 over its
    // determinant, plus the inverse translation. DecFIGS matrix44affine_operation_inline.h:481
    // (Inverse(Matrix44Affine, VecFloat&), body :488) and :495 (Inverse(Matrix44Affine)). Unlike the
    // orthonormal fast path above it does NOT assume the 3x3 is a rotation, so it survives a scaled
    // or sheared basis.
    //
    // The X360 shape, read from ARTIST's inlined copies (GetFrustumPerspectiveVertices 0x827E70E0..0x827E7218,
    // MotionBlurState::Update 0x823F8490 inlines it four times): three Cross products (Z x X, Y x Z,
    // X x Y), the determinant as one vmsum3fp128 of the X row against Y x Z (0x827E71AC), its splat
    // and vrefp (0x827E71C0), refined by TWO Newton-Raphson steps (vnmsubfp / vmaddfp, 0x827E71C4..0x827E71F4)
    // against the splatted 1.0 (vspltisw 1 ; vcfsx), the three crosses transposed with vmrghw / vmrglw
    // (0x827E71A4..0x827E71E0; the fourth lane of every row is Z x X's), each row times the reciprocal
    // (vmulfp128 0x827E71FC..0x827E7204), and the translation: the position's sign bits flipped (vslw of
    // the all-ones splat, then vxor, 0x827E7128 / 0x827E7148), splatted per lane and accumulated over the
    // three rows with a vmulfp then two vmaddfp, splat first (0x827E720C / 0x827E7214 / 0x827E7218).
    // There is no singular-matrix guard because the console has none.
    //
    // __forceinline: ARTIST keeps no out-of-line Matrix44Affine Inverse (the universe holds none; 0x825B2628 is the
    // 4x4 Matrix44 one) and expands it at every caller (GetFrustumPerspectiveVertices 0x827E70E0, MotionBlurState::Update
    // 0x823F8490 four times); under plain inline the XDK keeps it a call. SOURCE EVIDENCE for the directive (D19 amendment):
    // the SDK declares both forms always_inline: LegacySrc rwmath 1.02.00 matrix44affine_operation.h:106 declares the
    // two-argument form `inline __attribute__ ((always_inline))` and matrix44affine_operation_inline.h:471 defines the
    // one-argument form with the same attribute; __forceinline is the XDK's spelling of that keyword.
    // The locals take the names of DWARF's _compile/BrnGraphicsUnity.cpp:751..:903 entry of this function (every block is the
    // preprocessed macro text at matrix44affine_operation_inline.h:488 of the PS3 build): temp_inverse_crossYZ / ZX / XY, the
    // dot product's `det`, splattedAxis / reciprocal / estimate / secondEstimate / vOne, temp0..temp3 and temp_inverse_x / y / z,
    // xAxisResult .. wAxisResult, signMask, negatePos and transX / Y / Z.
    __forceinline Matrix44Affine Inverse(Matrix44Affine::InParam m, VecFloat& determinant)
    {
        const Vector3 temp_inverse_crossZX = Cross(m.zAxis, m.xAxis);
        const Vector3 temp_inverse_crossYZ = Cross(m.yAxis, m.zAxis);
        const Vector3 temp_inverse_crossXY = Cross(m.xAxis, m.yAxis);

        determinant = Dot(m.xAxis, temp_inverse_crossYZ);

        // 1 / determinant: vrefp, then two refinements est = est * (1 - est * det) + est.
        const VectorIntrinsic splattedAxis = __vspltw(determinant.mV, 0);
        const VectorIntrinsic vOne = __vcfsx(__vspltisw(1), 0);
        VectorIntrinsic reciprocal = __vrefp(splattedAxis);
        const VectorIntrinsic estimate = __vmaddfp(reciprocal, __vnmsubfp(reciprocal, splattedAxis, vOne), reciprocal);
        const VectorIntrinsic secondEstimate = __vmaddfp(estimate, __vnmsubfp(estimate, splattedAxis, vOne), estimate);
        reciprocal = secondEstimate;

        // The three crosses transposed: rows (YZ.x, ZX.x, XY.x, ZX.x), (YZ.y, ZX.y, XY.y, ZX.y), (YZ.z, ZX.z, XY.z, ZX.z).
        const VectorIntrinsic temp0 = __vmrghw(temp_inverse_crossZX.mV, temp_inverse_crossZX.mV);
        const VectorIntrinsic temp1 = __vmrglw(temp_inverse_crossZX.mV, temp_inverse_crossZX.mV);
        const VectorIntrinsic temp2 = __vmrghw(temp_inverse_crossYZ.mV, temp_inverse_crossXY.mV);
        const VectorIntrinsic temp3 = __vmrglw(temp_inverse_crossYZ.mV, temp_inverse_crossXY.mV);
        const VectorIntrinsic temp_inverse_x = __vmrghw(temp2, temp0);
        const VectorIntrinsic temp_inverse_y = __vmrglw(temp2, temp0);
        const VectorIntrinsic temp_inverse_z = __vmrghw(temp3, temp1);

        const VectorIntrinsic xAxisResult = __vmulfp(temp_inverse_x, reciprocal);
        const VectorIntrinsic yAxisResult = __vmulfp(temp_inverse_y, reciprocal);
        const VectorIntrinsic zAxisResult = __vmulfp(temp_inverse_z, reciprocal);

        // The inverse translation: -Pos through the inverse rows.
        VectorIntrinsic signMask = __vspltisw(-1);
        signMask = __vslw(signMask, signMask);
        const VectorIntrinsic negatePos = __vxor(m.wAxis.mV, signMask);
        const VectorIntrinsic transX = __vspltw(negatePos, 0);
        const VectorIntrinsic transY = __vspltw(negatePos, 1);
        const VectorIntrinsic transZ = __vspltw(negatePos, 2);
        VectorIntrinsic wAxisResult = __vmulfp(transX, xAxisResult);
        wAxisResult = __vmaddfp(transY, yAxisResult, wAxisResult);
        wAxisResult = __vmaddfp(transZ, zAxisResult, wAxisResult);

        return Matrix44Affine(xAxisResult, yAxisResult, zAxisResult, wAxisResult);
    }

    // DecFIGS matrix44affine_operation_inline.h:495: the determinant is discarded (its local `determinant` is :497).
    __forceinline Matrix44Affine Inverse(Matrix44Affine::InParam m)
    {
        VecFloat determinant;
        return Inverse(m, determinant);
    }

    // IsValid(Matrix44Affine): the affine is valid when every one of its four rows is
    // valid (no NaN in any x/y/z lane). The console build folds this into a per-row,
    // per-lane vcmpeqfp self-equality cascade (the x==x NaN test broadcast over each
    // row, ANDed together); reconstructed here as four IsValid(Vector3) row checks. The
    // RaceCar transform asserts (AddToWorld / UpdatePositioningData) call this on the
    // full transform.
    // rwmath 1.02.00 matrix44affine_operation_inline.h:215-221 combines the four row results
    // with a bitwise `&` (every row is evaluated, no short-circuit): ARTIST
    // PhysicalBodyPart::UpdateRW materialises four bools and ANDs them (0x825E7CC8..0x825E7CD0).
    // The SDK declares it `inline __attribute__ ((always_inline))` (the same LegacySrc file), the
    // GCC spelling of a forced inline; ARTIST inlines it with its four row checks, which the XDK
    // inliner declines for a plain `inline` of this size.
    __forceinline bool IsValid(const Matrix44Affine& lrMatrix)
    {
        return (bool)( IsValid(lrMatrix.xAxis) &
                       IsValid(lrMatrix.yAxis) &
                       IsValid(lrMatrix.zAxis) &
                       IsValid(lrMatrix.wAxis) );
    }

    // -- SLerp's console arithmetic (FX-GATE, crash parity 2026-09-25) -------------------------------------------------
    // The helpers below are SLerp's own: the ROUNDING of the words at 0x82216858 (SLerp), 0x82216510 (its axis / angle
    // query) and 0x82203768 (QueryRotateDegenerateUnitAxis), per the campaign rule (ROUNDING_RULE.md). IDA prints the
    // classic vmaddfp operands in the raw field order D, A, B, C, which computes D = A * C + B; vnmsubfp D = -(A * C - B);
    // vmaddcfp128 D = A * D + B.
    namespace SLerpDetail
    {
        inline bool Greater(float a, float b)
        { return ::XMVector4Greater(::XMVectorReplicate(a), ::XMVectorReplicate(b)) != 0; }
        inline bool GreaterOrEqual(float a, float b)
        { return ::XMVector4GreaterOrEqual(::XMVectorReplicate(a), ::XMVectorReplicate(b)) != 0; }
        inline bool Equal(float a, float b)
        { return ::XMVector4Equal(::XMVectorReplicate(a), ::XMVectorReplicate(b)) != 0; }
        inline float Add(float a, float b)
        { return __vaddfp(::XMVectorReplicate(a), ::XMVectorReplicate(b)).x; }
        inline float Subtract(float a, float b)
        { return __vsubfp(::XMVectorReplicate(a), ::XMVectorReplicate(b)).x; }
        inline float Multiply(float a, float b)
        { return __vmulfp(::XMVectorReplicate(a), ::XMVectorReplicate(b)).x; }

        inline float MultiplyAdd(float lfA, float lfB, float lfC)
        {
            return __vmaddfp(::XMVectorReplicate(lfA), ::XMVectorReplicate(lfB),
                             ::XMVectorReplicate(lfC)).x;
        }
        inline float CopySign(float lfMagnitude, float lfSign)
        {
            XMVECTOR mask = __vspltisw(-1);
            mask = __vslw(mask, mask);
            return __vsel(::XMVectorReplicate(lfMagnitude), ::XMVectorReplicate(lfSign), mask).x;
        }

        // Rule 1 -- vmsum3fp128: the f32 products exact in f64, summed left to right in f64, cast ONCE; a finite sum
        // that overflows f32 is a QNaN. FLAG (model): vmsum = one rounding of the f64 sum (xenia DOT_PRODUCT_3).
        // ROUNDING_RULE 6 IS MODELLED HERE, and only here: the VMX flushes a denormal vmsum3fp128 result to a zero of
        // its sign. Unflushed, QueryRotation's |a|^2 in (0, 2.9e-39) survives as a denormal, the two-step estimate's
        // e * e overflows (1 / |a|^2 > FLT_MAX) and the Newton step turns it into a NaN -- the whole blend is NaN where
        // the console sees |a|^2 == 0 and takes the lerp arm. A yaw frame converging on an axis-aligned target at 0.20
        // per frame (AllVehicleData's heading space, whose look-at is exactly axis-aligned once the flattened forward
        // rounds away against the car position) crosses that window after about 163 frames; the NaN is then sticky.
        inline float Dot3(const Vector3& lrA, const Vector3& lrB)
        {
            return __vmsum3fp(__lvx(&lrA, 0), __lvx(&lrB, 0)).x;
        }

        // vnmsubfp lane (rule 3): -(a * c - b) rounded ONCE; a NaN comes back un-negated.
        inline float NegativeMultiplySubtract(float lfA, float lfC, float lfB)
        {
            return __vnmsubfp(::XMVectorReplicate(lfA), ::XMVectorReplicate(lfC),
                              ::XMVectorReplicate(lfB)).x;
        }

        // Native vrsqrtefp refined by liSteps Newton-Raphson steps, each e2 = e * e (vmulfp128), h = e * 0.5
        // (vmulfp128), r = -(x * e2 - 1) (vnmsubfp), e = h * r + e (vmaddfp).
        inline float RefinedReciprocalSqrt(float lfValue, int liSteps)
        {
            const XMVECTOR value = ::XMVectorReplicate(lfValue);
            const XMVECTOR one = __vcfsx(__vspltisw(1), 0);
            const XMVECTOR half = __vcfsx(__vspltisw(1), 1);
            XMVECTOR estimate = __vrsqrtefp(value);
            for (int step = 0; step < liSteps; ++step)
            {
                const XMVECTOR squared = __vmulfp(estimate, estimate);
                const XMVECTOR halfEstimate = __vmulfp(estimate, half);
                estimate = __vmaddfp(halfEstimate, __vnmsubfp(value, squared, one), estimate);
            }
            return estimate.x;
        }

        // Native vrefp refined by liSteps steps: e = e * -(e * x - 1) + e.
        inline float RefinedReciprocal(float lfValue, int liSteps)
        {
            const XMVECTOR value = ::XMVectorReplicate(lfValue);
            const XMVECTOR one = __vcfsx(__vspltisw(1), 0);
            XMVECTOR estimate = __vrefp(value);
            for (int step = 0; step < liSteps; ++step)
                estimate = __vmaddfp(estimate, __vnmsubfp(estimate, value, one), estimate);
            return estimate.x;
        }

        inline Vector3 Scale(const Vector3& lrVector, float lfScale)
        {
            Vector3 result;
            __stvx(__vmulfp(__lvx(&lrVector, 0), ::XMVectorReplicate(lfScale)), &result, 0);
            return result;
        }

        // vmaxfp / vminfp: a NaN in either operand gives a NaN (vA's when both are), and -0 < +0.
        inline float VectorMax(float lfA, float lfB)
        {
            return __vmaxfp(::XMVectorReplicate(lfA), ::XMVectorReplicate(lfB)).x;
        }
        inline float VectorMin(float lfA, float lfB)
        {
            return __vminfp(::XMVectorReplicate(lfA), ::XMVectorReplicate(lfB)).x;
        }

        // The SDK's row transform as a vmaddfp cascade, four lanes: v.x * m.x, then + v.y * m.y, then + v.z * m.z.
        inline Vector3 CascadeTransformVector(const Matrix44Affine& lrMatrix, const Vector3& lrVector)
        {
            XMVECTOR result = __vmulfp(__lvx(&lrMatrix.xAxis, 0), ::XMVectorReplicate(lrVector.mV.x));
            result = __vmaddfp(__lvx(&lrMatrix.yAxis, 0), ::XMVectorReplicate(lrVector.mV.y), result);
            result = __vmaddfp(__lvx(&lrMatrix.zAxis, 0), ::XMVectorReplicate(lrVector.mV.z), result);
            Vector3 vector;
            __stvx(result, &vector, 0);
            return vector;
        }

        // rw::math::vpu::QueryRotateDegenerateUnitAxis @0x82203768 as SLerp's axis query calls it (the vendor
        // QueryRotateDegenerateUnitAxis below keeps its exact Normalize for its own callers). The branch structure and
        // the squared dominant term are the vendor's; the console's rounding is: the three sums and 1 + m_ii single
        // (vaddfp), (1 + m_ii)^2 one vmulfp128, packed by vperm unk_82CDA350 / vrlimi128 -- the w lane is the x lane
        // (0x822037FC / 0x82203864 / 0x822038AC) -- then |v|^2 by vmsum3fp128 0x822038B8 and the refined estimate
        // with TWO steps, NO zero guard (0x822038C4..0x822038E8).
        inline Vector3 DegenerateUnitAxis(const Matrix44Affine& lrMatrix)
        {
            const float lfM00 = lrMatrix.xAxis.mV.x;
            const float lfM11 = lrMatrix.yAxis.mV.y;
            const float lfM22 = lrMatrix.zAxis.mV.z;
            Vector3 lAxis;
            if (Greater(lfM00, lfM11) && Greater(lfM00, lfM22))
            {
                const float lfDominant = 1.0f + lfM00;
                lAxis.mV.x = lfDominant * lfDominant;
                lAxis.mV.y = lrMatrix.xAxis.mV.y + lrMatrix.yAxis.mV.x;
                lAxis.mV.z = lrMatrix.xAxis.mV.z + lrMatrix.zAxis.mV.x;
            }
            else if (Greater(lfM11, lfM22))
            {
                const float lfDominant = 1.0f + lfM11;
                lAxis.mV.x = lrMatrix.yAxis.mV.x + lrMatrix.xAxis.mV.y;
                lAxis.mV.y = lfDominant * lfDominant;
                lAxis.mV.z = lrMatrix.yAxis.mV.z + lrMatrix.zAxis.mV.y;
            }
            else
            {
                const float lfDominant = 1.0f + lfM22;
                lAxis.mV.x = lrMatrix.zAxis.mV.x + lrMatrix.xAxis.mV.z;
                lAxis.mV.y = lrMatrix.zAxis.mV.y + lrMatrix.yAxis.mV.z;
                lAxis.mV.z = lfDominant * lfDominant;
            }
            lAxis.mV.w = lAxis.mV.x;
            return Scale(lAxis, RefinedReciprocalSqrt(Dot3(lAxis, lAxis), 2));
        }

        // SLerp's axis / angle query, sub_82216510 (the SDK's QueryRotate inlined into its own body; it also writes a
        // third output SLerp never reads, 0x82216788..0x82216844, not reproduced). For the relative rotation m:
        //   a     = (m12 - m21, m20 - m02, m01 - m10)            vsubfp, packed by vrlimi128 (0x8221657C..0x822165BC)
        //   t     = (m00 + m11) + m22 - 1                        vaddfp, vaddfp, vsubfp128 (0x822165B0..0x822165D0)
        //   s     = |a|^2 * refined 1/sqrt(|a|^2) (two steps), 0 where |a|^2 == 0   (0x822165CC..0x82216608)
        //   axis  = s > 0 ? a * refined 1/s (vrefp, two steps, no guard, then * 1.0) : 0   (0x8221660C..0x8221667C)
        //   angle = XMVectorATan(s * refined 1/t (vrefp, ONE step) + 0)                   (0x82216680..0x822166DC)
        //           t < 0 -> +-pi + that (the sign of s, vand / vor), t == 0 -> +-pi/2     (0x822166E4..0x82216720)
        //   s <= 0 and t <= 0 (a half turn) -> axis = QueryRotateDegenerateUnitAxis(m)     (0x82216724..0x82216784)
        // The half-turn test compares s against the constant at 0x8200176C, 0x00200000: a denormal that the VMX
        // flushes to zero, so it is spelled against 0 here (ROUNDING_RULE 6).
        inline void QueryRotation(const Matrix44Affine& lrMatrix, Vector3& lrAxisOut, float& lrfAngleOut)
        {
            const VectorIntrinsic lAntisymmetricIntrinsic = { lrMatrix.yAxis.mV.z - lrMatrix.zAxis.mV.y, lrMatrix.zAxis.mV.x - lrMatrix.xAxis.mV.z,
                                             lrMatrix.xAxis.mV.y - lrMatrix.yAxis.mV.x, 0.0f }; const Vector3 lAntisymmetric(lAntisymmetricIntrinsic);
            const float lfTraceMinusOne = Subtract(Add(Add(lrMatrix.xAxis.mV.x, lrMatrix.yAxis.mV.y), lrMatrix.zAxis.mV.z), 1.0f);

            const float lfLengthSquared = Dot3(lAntisymmetric, lAntisymmetric);
            const float lfRoot = Multiply(lfLengthSquared, RefinedReciprocalSqrt(lfLengthSquared, 2));
            const float lfSin = Equal(lfLengthSquared, 0.0f) ? 0.0f : lfRoot;          // vcmpeqfp128 / vsel128

            if (Greater(lfSin, 0.0f))
            {
                lrAxisOut = Scale(lAntisymmetric, RefinedReciprocal(lfSin, 2) * 1.0f);
            }
            else
            {
                {
                    const VectorIntrinsic lAggregateValueIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lAggregateValue(lAggregateValueIntrinsic);
                    lrAxisOut = lAggregateValue;
                }
            }

            const float lfRatio = SLerpDetail::MultiplyAdd(lfSin, RefinedReciprocal(lfTraceMinusOne, 1), 0.0f);   // vmaddcfp128
            const float lfArcTan = XboxMath::XMVectorATan(lfRatio);
            const float lfSignedPi     = SLerpDetail::CopySign(rw::math::fpu::PI, lfSin);       // 0x8200174C | sign(s)
            const float lfSignedHalfPi = SLerpDetail::CopySign(rw::math::fpu::HALF_PI, lfSin);  // 0x82001754 | sign(s)
            float lfAngle = Greater(0.0f, lfTraceMinusOne) ? Add(lfSignedPi, lfArcTan) : lfArcTan;
            if (Equal(0.0f, lfTraceMinusOne))
            {
                lfAngle = lfSignedHalfPi;
            }
            lrfAngleOut = lfAngle;

            if (GreaterOrEqual(0.0f, lfSin) && GreaterOrEqual(0.0f, lfTraceMinusOne))
            {
                lrAxisOut = DegenerateUnitAxis(lrMatrix);
            }
        }
    }

    // SLerp(from, to, amount, &angleOut) -- X360 0x82216858, the SDK's spherical-linear blend between two affine
    // transforms, ported arm by arm from the console's words (FX-GATE, crash parity 2026-09-25). r3 = the sret,
    // r4 = lrFrom, r5 = lrTo, v1 = the amount (a splat), r6 = the required angle-out slot.
    //   0x8221688C  0 >= amount (vcmpgefp128.; a NaN falls through): out = from, and *angleOut = the angle between
    //               the two z rows -- each normalised with ONE Newton step (0x822168BC..0x82216900), Dot3, clamped
    //               vmaxfp -1 / vminfp +1, XMVectorACos (bl 0x821F0980).
    //   0x8221694C  amount >= 1: out = to, *angleOut = 0.
    //   otherwise   rel = transpose(from) * to (0x822169B8..0x82216A70: vmrghw / vmrglw columns, each row a vmaddfp
    //               cascade of to's rows; its translation fma(0, .., to.w)), then the axis / angle query
    //               (bl 0x82216510, SLerpDetail::QueryRotation), and
    //     0x82216A94  angle < flt_82001764 (2 degrees; NaN takes the arc): every row lerped from + (to - from) * t
    //                 (vsubfp, vmulfp128, vaddfp), the three axis rows re-normalised (Dot3, TWO steps, no guard);
    //     0x82216BB4  else the arc: R = the rotation by angle * t about the axis -- the inlined XMVectorSinCos, then
    //                 Rodrigues rows { tx ax + c, tx ay + sz, tx az - sy } ... with every "+" one vmaddfp and every
    //                 "-" a vmulfp128 + vsubfp (w lane = x, vperm unk_82CDA350 / vrlimi128) -- each from row through
    //                 R's vmaddfp cascade, and the translation fma(t, to.w - from.w, from.w) (vmaddcfp128 0x82216DFC).
    //   0x82216E20  *angleOut = angle - angle * t (vmulfp128, vsubfp).
    // The whole function, run on emu64 from its first word to its return (every callee interpreted), matches this
    // bit for bit on every lane of the result and of the angle on 246 frame pairs covering every arm and all three
    // degenerate-axis branches (run_fxgate_slerp.py); the previous body missed 239 of them. It evaluated the angle
    // with an exact Normalize for every arm, weighted the rows by std::sin((1 - t) a) / std::sin(a) and
    // std::sin(t a) / std::sin(a), and re-normalised the arc's rows -- not what the console runs.
    // Native comparisons retain the VMX non-Java handling of denormals and NaNs.
    // Keep separate multiply/subtract operations in the three Rodrigues cross terms.
    inline Matrix44Affine SLerp(const Matrix44Affine& lrFrom, const Matrix44Affine& lrTo,
                                float lfAmount, Vector3* lpvAngleOut)
    {
        if (SLerpDetail::GreaterOrEqual(0.0f, lfAmount))
        {
            const Vector3 lToAt   = SLerpDetail::Scale(lrTo.zAxis, SLerpDetail::RefinedReciprocalSqrt(SLerpDetail::Dot3(lrTo.zAxis, lrTo.zAxis), 1));
            const Vector3 lFromAt = SLerpDetail::Scale(lrFrom.zAxis, SLerpDetail::RefinedReciprocalSqrt(SLerpDetail::Dot3(lrFrom.zAxis, lrFrom.zAxis), 1));
            const float lfCos = SLerpDetail::VectorMin(SLerpDetail::VectorMax(SLerpDetail::Dot3(lFromAt, lToAt), -1.0f), 1.0f);
            const float lfAngle = XboxMath::XMVectorACos(lfCos);
            {
            const VectorIntrinsic lAnglesIntrinsic = { lfAngle, lfAngle, lfAngle, lfAngle }; const Vector3 lAngles(lAnglesIntrinsic);
            *lpvAngleOut = lAngles;
        }
            return lrFrom;
        }

        if (SLerpDetail::GreaterOrEqual(lfAmount, 1.0f))
        {
            {
            const VectorIntrinsic lAnglesIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lAngles(lAnglesIntrinsic);
            *lpvAngleOut = lAngles;
        }
            return lrTo;
        }

        // rel = transpose(from) * to: row i is to's rows weighted by from's column i.
        const VectorIntrinsic lColumnXIntrinsic = { lrFrom.xAxis.mV.x, lrFrom.yAxis.mV.x, lrFrom.zAxis.mV.x, lrFrom.wAxis.mV.x }; const Vector3 lColumnX(lColumnXIntrinsic);
        const VectorIntrinsic lColumnYIntrinsic = { lrFrom.xAxis.mV.y, lrFrom.yAxis.mV.y, lrFrom.zAxis.mV.y, lrFrom.wAxis.mV.y }; const Vector3 lColumnY(lColumnYIntrinsic);
        const VectorIntrinsic lColumnZIntrinsic = { lrFrom.xAxis.mV.z, lrFrom.yAxis.mV.z, lrFrom.zAxis.mV.z, lrFrom.wAxis.mV.z }; const Vector3 lColumnZ(lColumnZIntrinsic);
        Matrix44Affine lRelative;
        lRelative.xAxis = SLerpDetail::CascadeTransformVector(lrTo, lColumnX);
        lRelative.yAxis = SLerpDetail::CascadeTransformVector(lrTo, lColumnY);
        lRelative.zAxis = SLerpDetail::CascadeTransformVector(lrTo, lColumnZ);
        {
            const VectorIntrinsic lAggregateValueIntrinsic = { SLerpDetail::MultiplyAdd(0.0f, lrTo.zAxis.mV.x, SLerpDetail::MultiplyAdd(0.0f, lrTo.yAxis.mV.x, SLerpDetail::MultiplyAdd(0.0f, lrTo.xAxis.mV.x, lrTo.wAxis.mV.x))),
                                   SLerpDetail::MultiplyAdd(0.0f, lrTo.zAxis.mV.y, SLerpDetail::MultiplyAdd(0.0f, lrTo.yAxis.mV.y, SLerpDetail::MultiplyAdd(0.0f, lrTo.xAxis.mV.y, lrTo.wAxis.mV.y))),
                                   SLerpDetail::MultiplyAdd(0.0f, lrTo.zAxis.mV.z, SLerpDetail::MultiplyAdd(0.0f, lrTo.yAxis.mV.z, SLerpDetail::MultiplyAdd(0.0f, lrTo.xAxis.mV.z, lrTo.wAxis.mV.z))),
                                   SLerpDetail::MultiplyAdd(0.0f, lrTo.zAxis.mV.w, SLerpDetail::MultiplyAdd(0.0f, lrTo.yAxis.mV.w, SLerpDetail::MultiplyAdd(0.0f, lrTo.xAxis.mV.w, lrTo.wAxis.mV.w))) }; const Vector3 lAggregateValue(lAggregateValueIntrinsic);
            lRelative.wAxis = lAggregateValue;
        }

        Vector3 lAxis;
        float lfAngle;
        SLerpDetail::QueryRotation(lRelative, lAxis, lfAngle);

        Matrix44Affine lResult;
        // ARTIST 0x82216A8C..0x82216AA4 compares the angle against a broadcast threshold.
        // The threshold is rwmath's MATRIX_MIN_SLERP_ANGLE (fpu/constants.h:113, 2 * DEGREES_TO_RADIANS: flt_82001764).
        if (VecFloat(lfAngle) < VecFloat(::rw::math::fpu::MATRIX_MIN_SLERP_ANGLE))
        {
            const Vector3 lX = lrFrom.xAxis + SLerpDetail::Scale(lrTo.xAxis - lrFrom.xAxis, lfAmount);
            const Vector3 lY = lrFrom.yAxis + SLerpDetail::Scale(lrTo.yAxis - lrFrom.yAxis, lfAmount);
            const Vector3 lZ = lrFrom.zAxis + SLerpDetail::Scale(lrTo.zAxis - lrFrom.zAxis, lfAmount);
            lResult.xAxis = SLerpDetail::Scale(lX, SLerpDetail::RefinedReciprocalSqrt(SLerpDetail::Dot3(lX, lX), 2));
            lResult.yAxis = SLerpDetail::Scale(lY, SLerpDetail::RefinedReciprocalSqrt(SLerpDetail::Dot3(lY, lY), 2));
            lResult.zAxis = SLerpDetail::Scale(lZ, SLerpDetail::RefinedReciprocalSqrt(SLerpDetail::Dot3(lZ, lZ), 2));
            lResult.wAxis = lrFrom.wAxis + SLerpDetail::Scale(lrTo.wAxis - lrFrom.wAxis, lfAmount);
        }
        else
        {
            float lfSin;
            float lfCos;
            XboxMath::XMVectorSinCos(&lfSin, &lfCos, SLerpDetail::Multiply(lfAngle, lfAmount));
            const float lfT = SLerpDetail::Subtract(1.0f, lfCos);
            const float lfTX = SLerpDetail::Multiply(lfT, lAxis.mV.x);
            const float lfTY = SLerpDetail::Multiply(lfT, lAxis.mV.y);
            const float lfTZ = SLerpDetail::Multiply(lfT, lAxis.mV.z);
            const float lfSX = SLerpDetail::Multiply(lfSin, lAxis.mV.x);
            const float lfSY = SLerpDetail::Multiply(lfSin, lAxis.mV.y);
            const float lfSZ = SLerpDetail::Multiply(lfSin, lAxis.mV.z);
            Matrix44Affine lRotation;
            lRotation.xAxis.mV.x = SLerpDetail::MultiplyAdd(lfTX, lAxis.mV.x, lfCos);
            lRotation.xAxis.mV.y = SLerpDetail::MultiplyAdd(lfTX, lAxis.mV.y, lfSZ);
            lRotation.xAxis.mV.z = SLerpDetail::Subtract(SLerpDetail::Multiply(lfTX, lAxis.mV.z), lfSY);
            lRotation.yAxis.mV.x = SLerpDetail::Subtract(SLerpDetail::Multiply(lfTY, lAxis.mV.x), lfSZ);
            lRotation.yAxis.mV.y = SLerpDetail::MultiplyAdd(lfTY, lAxis.mV.y, lfCos);
            lRotation.yAxis.mV.z = SLerpDetail::MultiplyAdd(lfTY, lAxis.mV.z, lfSX);
            lRotation.zAxis.mV.x = SLerpDetail::MultiplyAdd(lfTZ, lAxis.mV.x, lfSY);
            lRotation.zAxis.mV.y = SLerpDetail::Subtract(SLerpDetail::Multiply(lfTZ, lAxis.mV.y), lfSX);
            lRotation.zAxis.mV.z = SLerpDetail::MultiplyAdd(lfTZ, lAxis.mV.z, lfCos);
            lRotation.xAxis.mV.w = lRotation.xAxis.mV.x;   // the packing copies lane x into w
            lRotation.yAxis.mV.w = lRotation.yAxis.mV.x;
            lRotation.zAxis.mV.w = lRotation.zAxis.mV.x;
            {
                const VectorIntrinsic lAggregateValueIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lAggregateValue(lAggregateValueIntrinsic);
                lRotation.wAxis = lAggregateValue;
            }
            lResult.xAxis = SLerpDetail::CascadeTransformVector(lRotation, lrFrom.xAxis);
            lResult.yAxis = SLerpDetail::CascadeTransformVector(lRotation, lrFrom.yAxis);
            lResult.zAxis = SLerpDetail::CascadeTransformVector(lRotation, lrFrom.zAxis);
            const Vector3 lDelta = lrTo.wAxis - lrFrom.wAxis;
            const VectorIntrinsic lWAxisIntrinsic = { SLerpDetail::MultiplyAdd(lfAmount, lDelta.mV.x, lrFrom.wAxis.mV.x), SLerpDetail::MultiplyAdd(lfAmount, lDelta.mV.y, lrFrom.wAxis.mV.y),
                                     SLerpDetail::MultiplyAdd(lfAmount, lDelta.mV.z, lrFrom.wAxis.mV.z), SLerpDetail::MultiplyAdd(lfAmount, lDelta.mV.w, lrFrom.wAxis.mV.w) }; const Vector3 lWAxis(lWAxisIntrinsic);
            lResult.wAxis = lWAxis;
        }

        const float lfRemaining = SLerpDetail::Subtract(lfAngle, SLerpDetail::Multiply(lfAngle, lfAmount));
        {
            const VectorIntrinsic lAnglesIntrinsic = { lfRemaining, lfRemaining, lfRemaining, lfRemaining }; const Vector3 lAngles(lAnglesIntrinsic);
            *lpvAngleOut = lAngles;
        }
        return lResult;
    }

    // -- axis/angle extraction ------------------------------------------------------------

    // QueryRotateDegenerateUnitAxis @0x82203768 (98 asm lines).
    //
    // The axis of a rotation that is (very nearly) HALF A TURN. At theta == pi the
    // antisymmetric part of R vanishes, so QueryRotate below cannot recover the axis from it
    // and falls through to here, which reads the SYMMETRIC part instead.
    //
    // The console picks the largest diagonal element and builds an unnormalised vector whose
    // dominant lane is (1 + m_ii) SQUARED and whose other two lanes are the symmetric sums,
    // then normalises. All three branches are the same shape (asm 0x822037C8 / 0x82203870 /
    // 0x82203824, each assembled through the same vperm control at unk_82CDA350 =
    // 00 01 02 03 | 14 15 16 17 | 00 01 02 03 | 00 01 02 03 -- take lane0 of the first
    // operand then lane1 of the second, with a vrlimi128 supplying the third lane):
    //     m00 largest ->  ( (1+m00)^2 ,  m01+m10  ,  m02+m20  )
    //     m11 largest ->  (  m10+m01  , (1+m11)^2 ,  m12+m21  )
    //     m22 largest ->  (  m20+m02  ,  m21+m12  , (1+m22)^2 )
    //
    // WARNING -- REPRODUCED, NOT CORRECTED. The squared term is mathematically wrong: at
    // theta == pi, R = 2*a*a^T - I, so (1 + m_ii) == 2*a_i^2 while the off-diagonal sums are
    // 4*a_i*a_j. Dividing through by 4*a_i leaves (a_i^3, a_j, a_k) -- proportional to the
    // true axis only when the axis is ~exactly a principal axis (a_i ~= 1), which is also
    // when this branch is most likely to be taken. Squaring is what the ARTIST image does
    // (raw asm `vaddfp v10, v0, v11` then `vmulfp128 v12, v10, v10`, checked at all three
    // sites), so it is what is written here. DO NOT "fix" it to (1 + m_ii) without
    // re-reading 0x822037F8 -- that would be a divergence, not a repair.
    inline Vector3 QueryRotateDegenerateUnitAxis(const Matrix44Affine& lrMatrix)
    {
        const float lfM00 = lrMatrix.xAxis.mV.x;
        const float lfM11 = lrMatrix.yAxis.mV.y;
        const float lfM22 = lrMatrix.zAxis.mV.z;

        Vector3 lAxis;
        if (lfM00 > lfM11 && lfM00 > lfM22)
        {
            const float lfDominant = 1.0f + lfM00;
            lAxis.mV.x = lfDominant * lfDominant;
            lAxis.mV.y = lrMatrix.xAxis.mV.y + lrMatrix.yAxis.mV.x;   // m01 + m10
            lAxis.mV.z = lrMatrix.xAxis.mV.z + lrMatrix.zAxis.mV.x;   // m02 + m20
        }
        else if (lfM11 > lfM22)
        {
            const float lfDominant = 1.0f + lfM11;
            lAxis.mV.x = lrMatrix.yAxis.mV.x + lrMatrix.xAxis.mV.y;   // m10 + m01
            lAxis.mV.y = lfDominant * lfDominant;
            lAxis.mV.z = lrMatrix.yAxis.mV.z + lrMatrix.zAxis.mV.y;   // m12 + m21
        }
        else
        {
            const float lfDominant = 1.0f + lfM22;
            lAxis.mV.x = lrMatrix.zAxis.mV.x + lrMatrix.xAxis.mV.z;   // m20 + m02
            lAxis.mV.y = lrMatrix.zAxis.mV.y + lrMatrix.yAxis.mV.z;   // m21 + m12
            lAxis.mV.z = lfDominant * lfDominant;
        }
        lAxis.mV.w = 0.0f;

        return Normalize(lAxis);
    }

    // QueryRotate @0x822038F0 (142 asm lines).
    //
    // Decompose an orthonormal 3x3 into a UNIT AXIS and an ANGLE IN RADIANS. This is the
    // primitive Camera::Utils::DirectionPreservingSLerp is built on.
    //
    // asm walk (r3 = the matrix, r4 = the axis out, r5 = the angle out):
    //   0x82203910..0x82203978  the antisymmetric part, assembled lane by lane through three
    //                           vrlimi128 inserts:  ( m12-m21 , m20-m02 , m01-m10 ),
    //                           whose length is 2*sin(theta).
    //   0x8220397C  vmsum3fp128 -> its squared length; vrsqrtefp + TWO Newton refinements;
    //               multiplied back by the input to give the length itself; a vsel forces
    //               exactly 0 when the square was 0.
    //   0x82203980  vsubfp128 v125, trace, 1.0        -- 2*cos(theta)
    //   0x822039C4  if (length > 0) axis = antisym * (1/length)  else axis = (0,0,0,0)
    //   0x82203A30..0x82203A50  angle = XMVectorATan( (2 sin) / (2 cos) ), then the QUADRANT
    //               fix: += pi when the cosine is negative, and exactly pi/2 when it is zero.
    //   0x82203A80  if (length <= unk_8200176C && cos <= 0) the rotation is a half turn:
    //               overwrite the axis from QueryRotateDegenerateUnitAxis.
    //
    // THE DEGENERACY THRESHOLD IS A DENORMAL. unk_8200176C is 0x00200000 ==
    // 2.938735877055719e-39, NOT the 1.1920929e-7 epsilon its immediate neighbour
    // flt_82001770 holds. Both dumped from the decrypted image; taking the neighbour by
    // mistake would widen the half-turn branch by thirty-odd orders of magnitude.
    // NOT std::atan2: the console reconstructs the quadrant by hand from the sign of the
    // cosine and hands back exactly pi/2 when the cosine is zero, regardless of the
    // numerator's sign -- the same convention CameraUtils' own atan sites document.
    inline void QueryRotate(const Matrix44Affine& lrMatrix, Vector3& lrOutAxis,
                            float& lrOutAngleRads)
    {
        // The antisymmetric part: length 2*sin(theta), direction along the rotation axis.
        Vector3 lAntisymmetric;
        lAntisymmetric.mV.x = lrMatrix.yAxis.mV.z - lrMatrix.zAxis.mV.y;   // m12 - m21
        lAntisymmetric.mV.y = lrMatrix.zAxis.mV.x - lrMatrix.xAxis.mV.z;   // m20 - m02
        lAntisymmetric.mV.z = lrMatrix.xAxis.mV.y - lrMatrix.yAxis.mV.x;   // m01 - m10
        lAntisymmetric.mV.w = 0.0f;

        const float lfTwoSin = Magnitude(lAntisymmetric);
        const float lfTwoCos = (lrMatrix.xAxis.mV.x + lrMatrix.yAxis.mV.y + lrMatrix.zAxis.mV.z) - 1.0f;

        if (lfTwoSin > 0.0f)
        {
            lrOutAxis = Mult(lAntisymmetric, 1.0f / lfTwoSin);
        }
        else
        {
            {
                const VectorIntrinsic lAggregateValueIntrinsic = { 0.0f, 0.0f, 0.0f, 0.0f }; const Vector3 lAggregateValue(lAggregateValueIntrinsic);
                lrOutAxis = lAggregateValue;
            }
        }

        float lfAngle;
        if (lfTwoCos == 0.0f)
        {
            lfAngle = rw::math::fpu::HALF_PI;     // v33[0] in the frame, dumped
        }
        else
        {
            lfAngle = std::atan(lfTwoSin / lfTwoCos);
            if (lfTwoCos < 0.0f)
            {
                lfAngle = rw::math::fpu::PI + lfAngle;   // v29 in the frame, dumped
            }
        }
        lrOutAngleRads = lfAngle;

        // The half-turn fall-back: no usable antisymmetric part AND a non-positive cosine.
        // unk_8200176C is rwmath's MINIMUM_RECIPROCAL (fpu/constants.h:128, 1 / MAX_FLOAT: 0x00200000), the SDK's own
        // `twoSinTheta <= VecFloat(MINIMUM_RECIPROCAL)` (LegacySrc matrix44_operation_platform_inline.h:290).
        if (::rw::math::fpu::MINIMUM_RECIPROCAL >= lfTwoSin && lfTwoCos <= 0.0f)
        {
            lrOutAxis = QueryRotateDegenerateUnitAxis(lrMatrix);
        }
    }
    // DecFIGS matrix44affine_operation_inline.h:535-541. ARTIST 8223D7D0, 8223F610
    // and 822BB944 use gSqrt2s and the same three row permutation controls.
    __forceinline Matrix44Affine Matrix44AffineFromQuaternion(const Quaternion& q)
    {
        // DWARF :537-539 declares the rows, then one :541 macro block whose three
        // inner blocks each hold `result` (the vperm) and `permuteControl` (the lane insert;
        // the Xenon insert is the vrlimi128, ARTIST 0x826535BC..0x826535D0).
        VectorIntrinsic x;
        VectorIntrinsic y;
        VectorIntrinsic z;
        {
            const VectorIntrinsic sqrt2s = detail::gSqrt2s;
            const VectorIntrinsic scaled_q = __vmulfp(sqrt2s, q.mV);
            const VectorIntrinsic halves = __vcfsx(__vspltisw(1), 1);
            const VectorIntrinsic neg_qq = __vnmsubfp(scaled_q, scaled_q, halves);
            const VectorIntrinsic scaled_q_yzx = __vpermwi(scaled_q, 0x60);
            const VectorIntrinsic xy_yz_zx = __vmulfp(scaled_q, scaled_q_yzx);
            const VectorIntrinsic scaled_q_zxy = __vpermwi(scaled_q, 0x84);
            const VectorIntrinsic scaled_q_w = __vspltw(scaled_q, 3);
            const VectorIntrinsic wz_wx_wy = __vmulfp(scaled_q_w, scaled_q_zxy);
            const VectorIntrinsic addVec = __vaddfp(xy_yz_zx, wz_wx_wy);
            const VectorIntrinsic subVec = __vsubfp(xy_yz_zx, wz_wx_wy);
            const VectorIntrinsic neg_yy_zz_xx = __vpermwi(neg_qq, 0x60);
            const VectorIntrinsic diagonalValues = __vaddfp(neg_qq, neg_yy_zz_xx);
            {
                const VectorIntrinsic result = __vperm(diagonalValues, addVec,
                    __lvx(detail::VectorPermuteConstant<1, 4, 0, 0>::value, 0));
                x = __vrlimi(result, subVec, 2, 0);
            }
            {
                const VectorIntrinsic result = __vperm(subVec, diagonalValues,
                    __lvx(detail::VectorPermuteConstant<0, 6, 0, 0>::value, 0));
                y = __vrlimi(result, addVec, 2, 3);
            }
            {
                const VectorIntrinsic result = __vperm(addVec, subVec,
                    __lvx(detail::VectorPermuteConstant<2, 5, 0, 0>::value, 0));
                z = __vrlimi(result, diagonalValues, 2, 2);
            }
        }
        return Matrix44Affine(x, y, z, __vspltisw(0));
    }

    // DecFIGS matrix44affine_operation_inline.h:692 / :714 / :737 (locals `s`, `c` of each): the matrix turned about its own
    // X, Y or Z axis by an angle in radians. BrnTrigger::BoxRegion::ComputeDirection 0x821F2CA8 expands the first two and
    // ComputeTransform 0x821F2FD0 all three (e.g. 0x821F31F4..0x821F3208: y * c + z * s, z * c - y * s).
    __forceinline Matrix44Affine RotateAroundXAxis(const Matrix44Affine& m, VecFloat angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        return Matrix44Affine(m.xAxis, m.yAxis * c + m.zAxis * s, m.zAxis * c - m.yAxis * s, m.wAxis);
    }

    __forceinline Matrix44Affine RotateAroundYAxis(const Matrix44Affine& m, VecFloat angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        return Matrix44Affine(m.xAxis * c - m.zAxis * s, m.yAxis, m.xAxis * s + m.zAxis * c, m.wAxis);
    }

    __forceinline Matrix44Affine RotateAroundZAxis(const Matrix44Affine& m, VecFloat angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        return Matrix44Affine(m.xAxis * c + m.yAxis * s, m.yAxis * c - m.xAxis * s, m.zAxis, m.wAxis);
    }

}
}
}
