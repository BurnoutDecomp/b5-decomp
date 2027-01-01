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

    // DecFIGS matrix44affine_operation_inline.h:600 (locals row0 .. row3, :602 .. :605): the scale's lanes on the diagonal of a
    // zero matrix. ARTIST expands both calls in BrnTraffic::TrafficEntityModule::RenderTrafficCar (0x8272B294 on, vrlimi128
    // masks 8, 4 and 2) and in MainDirector::ProcessInputQueue (0x82238C38..0x82238C60, 0x82238D68..0x82238D88), and keeps no copy.
    __forceinline Matrix44Affine Matrix44AffineFromScale(Vector3::InParam scale)
    {
        VectorIntrinsic row0 = __vspltisw(0);
        VectorIntrinsic row1 = __vspltisw(0);
        VectorIntrinsic row2 = __vspltisw(0);
        VectorIntrinsic row3 = __vspltisw(0);
        row0 = _asmSwizzleStore<VectorAxisX, VectorAxisX>(row0, scale.mV);
        row1 = _asmSwizzleStore<VectorAxisY, VectorAxisY>(row1, scale.mV);
        row2 = _asmSwizzleStore<VectorAxisZ, VectorAxisZ>(row2, scale.mV);
        return Matrix44Affine(row0, row1, row2, row3);
    }

    // DecFIGS rw/math/vpu/detail/matrix44affine_operation_inline.h:614 (locals row0..row3 at :620..:623 and `one`
    // at :625, _compile/CgsSceneManagerUnity.cpp:17481); always_inline in the SDK (`inline __attribute__
    // ((always_inline))`, the same keyword as Mult and IsValid below), so ARTIST keeps no out-of-line copy and
    // expands it in every caller. ARTIST SceneManagerModule::ProcessSphereTestFast 0x828D41A0..0x828D41E8:
    // `vspltisw v13,1 ; vcfsx v13,v13,0` (one), the translation row stored whole, and `vrlimi128` with masks 8 /
    // 4 / 2 over the zero rows (one's lane into X / Y / Z).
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
    // GetOrthogonalError3x3 :916, IsOrthogonal3x3 :931. Each is always_inline in the SDK (`inline __attribute__
    // ((always_inline))`), so ARTIST keeps no out-of-line copy and expands them at every caller (UpdateWheels
    // 0x82625E40.., DetachWheel 0x8260E430..): the 3x3 error is the Matrix33 error over the affine's first three
    // rows, tested with IsZero(VecFloat, tolerance). The Matrix33 is built from the affine's rows (the PS3 line table gives
    // matrix44affine_type_inline.h:392..394 and matrix33_type_inline.h:75..77 for it; ARTIST Box::IsValid 0x825BEB80).
    // The rows are read as members, as IsValid(Matrix44Affine) does: none of the twelve DWARF bodies that expand the two checks lists
    // XAxis() (IsPointInsideBox lists YAxis() and ZAxis(), its own). Each accessor counts for the inliner: with them RenderRaceCar 0x822CF6A0 calls an assert stream's constructor (0x822D0DD8).
    __forceinline VecFloat GetNormalError3x3(Matrix44Affine::InParam matrix)
    {
        return GetNormalError(Matrix33(matrix.xAxis, matrix.yAxis, matrix.zAxis));
    }

    // DecFIGS matrix44affine_operation_inline.h:911; always_inline in the SDK, ARTIST keeps no out-of-line copy
    // (see the block comment above).
    __forceinline bool IsNormal3x3(Matrix44Affine::InParam matrix, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::EPSILON))
    {
        return IsZero(GetNormalError3x3(matrix), tolerance);
    }

    // DecFIGS matrix44affine_operation_inline.h:916; always_inline in the SDK, ARTIST keeps no out-of-line copy.
    __forceinline VecFloat GetOrthogonalError3x3(Matrix44Affine::InParam matrix)
    {
        return GetOrthogonalError(Matrix33(matrix.xAxis, matrix.yAxis, matrix.zAxis));
    }

    // DecFIGS matrix44affine_operation_inline.h:931; always_inline in the SDK, ARTIST keeps no out-of-line copy.
    // The tolerance defaults as IsZero's own does: ARTIST StartCatchupInterpolation 0x825FFA04 reads the library's EPSILON after the
    // error is worked out, where a written argument is converted before it (DetachWheel 0x8260E4C0).
    __forceinline bool IsOrthogonal3x3(Matrix44Affine::InParam matrix, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::EPSILON))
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
    // The three splats read the vector in place: the PS3's `tmp` belongs to its own platform header (ps3/ppu :34), and with that copy
    // PropManager::ReadUpdatedBodies loads the rows of the updated transform in another order than ARTIST (0x82632C50..0x82632CC0).
    inline Vector3 TransformVector(Vector3::InParam vec, Matrix44Affine::InParam matrix)
    {
        const VectorIntrinsic xSplat = __vspltw(vec.mV, 0);
        const VectorIntrinsic ySplat = __vspltw(vec.mV, 1);
        const VectorIntrinsic zSplat = __vspltw(vec.mV, 2);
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

    // DecFIGS matrix44affine_operation_platform_inline.h:65 `Vector4 Mult(Vector4, Matrix44Affine)`: the row vector times the affine, whose
    // rows hold no w, so the vector keeps its own (always_inline in the SDK). ARTIST expands it in ICE::ICEAuthor::TransformSpace
    // (0x82538410..0x8253844C: four splats, vmaddfp row * splat onto zero, then the vector's w lane by vrlimi128).
    __forceinline Vector4 Mult(Vector4::InParam v, Matrix44Affine::InParam m)
    {
        const VectorIntrinsic x = __vspltw(v.mV, 0);
        const VectorIntrinsic y = __vspltw(v.mV, 1);
        const VectorIntrinsic z = __vspltw(v.mV, 2);
        const VectorIntrinsic w = __vspltw(v.mV, 3);
        VectorIntrinsic result = __vmaddfp(m.xAxis.mV, x, __vspltisw(0));
        result = __vmaddfp(m.yAxis.mV, y, result);
        result = __vmaddfp(m.zAxis.mV, z, result);
        result = __vmaddfp(m.wAxis.mV, w, result);
        return Vector4(__vrlimi(result, v.mV, 1, 0));
    }

    // DecFIGS matrix44affine_operation_inline.h:503 (local `int point`): the array form. ARTIST
    // TrafficEntityModule::CreateTrafficAIEntity 0x82718B44..0x82718CB8 expands it over the eight box corners.
    inline void TransformPoints(const Vector3* const pts, int numPoints, Matrix44Affine::InParam matrix, Vector3* transformedPts)
    {
        for (int point = 0; point < numPoints; ++point)
        {
            transformedPts[point] = TransformPoint(pts[point], matrix);
        }
    }

    // -- composition --------------------------------------------------------------------

    // Mult(m, b): the affine matrix product `m * b` (row-major), rwmath 1.02.00's body (DecFIGS
    // matrix44affine_operation_platform_inline.h:82, `Matrix44Affine Mult(Matrix44Affine,
    // Matrix44Affine)`): each element of m's rows is splatted (sp0..sp3) and multiplies b's rows
    // SPLAT FIRST, `vmaddfp(sp0, bx, zero)` .. `vmaddfp(sp3, bx, b.wAxis)`, accumulated over by and
    // bz. Xenon multiplies where the PPU adds zero (the XDK does not fold vmaddfp(a, b, +0)):
    // ARTIST rw::collision::CapsuleVolume::GetBBox 0x82BAFA08 `vmulfp128 v8(sp2), v12(bx)`, then
    // 0x82BAFA10 `vmaddfp sp3 * bx + b.wAxis`; the rows the caller drops are dead code there.
    // The SDK declares it `inline __attribute__ ((always_inline))`, the GCC spelling of a forced
    // inline, as for IsValid(Matrix44Affine) below; ARTIST inlines it into the /Os rwcollision
    // GetBBox. operator*(a, b) is Mult(a, b) (matrix44affine_operation_inline.h).
    // The DWARF locals bx / by / bz / zero belong to the PS3's own file (detail/ps3/ppu/matrix44affine_operation_platform_inline.h
    // :86..:90). ARTIST reads b's rows in place: with a register copy of the first row, ApplyJumpEffects (`vmr v6,v8` at 0x82225260)
    // and ResolveVehicleCollisions (0x82224038) lose the second copy they keep of it.
    __forceinline Matrix44Affine Mult(Matrix44Affine::InParam m, Matrix44Affine::InParam b)
    {
        VectorIntrinsic sp0, sp1, sp2, sp3;
        VectorIntrinsic ma0, ma1, ma2, ma3;

        sp0 = __vspltw(m.xAxis.mV, 0);
        sp1 = __vspltw(m.yAxis.mV, 0);
        sp2 = __vspltw(m.zAxis.mV, 0);
        sp3 = __vspltw(m.wAxis.mV, 0);

        ma0 = __vmulfp(sp0, b.xAxis.mV);
        ma1 = __vmulfp(sp1, b.xAxis.mV);
        ma2 = __vmulfp(sp2, b.xAxis.mV);
        ma3 = __vmaddfp(sp3, b.xAxis.mV, b.wAxis.mV);

        sp0 = __vspltw(m.xAxis.mV, 1);
        sp1 = __vspltw(m.yAxis.mV, 1);
        sp2 = __vspltw(m.zAxis.mV, 1);
        sp3 = __vspltw(m.wAxis.mV, 1);

        ma0 = __vmaddfp(sp0, b.yAxis.mV, ma0);
        ma1 = __vmaddfp(sp1, b.yAxis.mV, ma1);
        ma2 = __vmaddfp(sp2, b.yAxis.mV, ma2);
        ma3 = __vmaddfp(sp3, b.yAxis.mV, ma3);

        sp0 = __vspltw(m.xAxis.mV, 2);
        sp1 = __vspltw(m.yAxis.mV, 2);
        sp2 = __vspltw(m.zAxis.mV, 2);
        sp3 = __vspltw(m.wAxis.mV, 2);

        sp0 = __vmaddfp(sp0, b.zAxis.mV, ma0);
        sp1 = __vmaddfp(sp1, b.zAxis.mV, ma1);
        sp2 = __vmaddfp(sp2, b.zAxis.mV, ma2);
        sp3 = __vmaddfp(sp3, b.zAxis.mV, ma3);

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

    // DecFIGS matrix44affine_operation_inline.h:337, every row scaled, and its compound form. ARTIST expands both in
    // PropManager::UpdateJointedProps (0x82631A28..0x82631A34) and keeps no copy.
    __forceinline Matrix44Affine Mult(Matrix44Affine::InParam a, VecFloat::InParam b)
    {
        return Matrix44Affine(a.xAxis * b, a.yAxis * b, a.zAxis * b, a.wAxis * b);
    }
    // DecFIGS matrix44affine_operation_inline.h:25; ARTIST 0x82631A28 expands it.
    __forceinline Matrix44Affine& operator*=(Matrix44Affine::InOutParam a, VecFloat::InParam b)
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
        Vector3 lRow0(one,  zero, zero);
        Vector3 lRow1(zero, c,    s);
        Vector3 lRow2(zero, -s,   c);
        Vector3 lRow3(zero, zero, zero);
        return Matrix44Affine(lRow0, lRow1, lRow2, lRow3);
    }

    // DecFIGS :246, always_inline; ARTIST expands it at 0x822250F0 (ApplyJumpEffects).
    __forceinline Matrix44Affine Matrix44AffineFromYRotationAngle(VecFloat::InParam angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero = GetVecFloat_Zero();
        const VecFloat one  = GetVecFloat_One();
        Vector3 lRow0(c,    zero, -s);
        Vector3 lRow1(zero, one,  zero);
        Vector3 lRow2(s,    zero, c);
        Vector3 lRow3(zero, zero, zero);
        return Matrix44Affine(lRow0, lRow1, lRow2, lRow3);
    }

    // DecFIGS :261, always_inline; ARTIST expands it at 0x82246BBC (BehaviourLooseAttachment::Update).
    __forceinline Matrix44Affine Matrix44AffineFromZRotationAngle(VecFloat::InParam angle)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero = GetVecFloat_Zero();
        const VecFloat one  = GetVecFloat_One();
        Vector3 lRow0(c,    s,    zero);
        Vector3 lRow1(-s,   c,    zero);
        Vector3 lRow2(zero, zero, one);
        Vector3 lRow3(zero, zero, zero);
        return Matrix44Affine(lRow0, lRow1, lRow2, lRow3);
    }

    // DecFIGS matrix44affine_operation_inline.h:549 Matrix44AffineFromEulerXYZ(Vector3) (locals ci, cj, ch, si, sj, sh :549, cc / cs /
    // sc / ss :555..:558, zero :560): Matrix44FromEulerXYZ's affine form through the twelve-float constructor. ARTIST expands it in
    // TriangleCollisionDebugComponent::TestPolySoupBoxCollision (0x828BFF08..0x828C03EC).
    __forceinline Matrix44Affine Matrix44AffineFromEulerXYZ(Vector3::InParam euler)
    {
        VecFloat ci, cj, ch, si, sj, sh;
        SinCos(euler.GetX(), si, ci);
        SinCos(euler.GetY(), sj, cj);
        SinCos(euler.GetZ(), sh, ch);

        VecFloat cc = ci * ch;
        VecFloat cs = ci * sh;
        VecFloat sc = si * ch;
        VecFloat ss = si * sh;

        const VecFloat zero(0.0f);
        return Matrix44Affine(static_cast<float>(cj * ch), static_cast<float>(cj * sh), static_cast<float>(-sj),
                              static_cast<float>(sj * sc - cs), static_cast<float>(sj * ss + cc), static_cast<float>(cj * si),
                              static_cast<float>(sj * cc + ss), static_cast<float>(sj * cs - sc), static_cast<float>(cj * ci),
                              static_cast<float>(zero), static_cast<float>(zero), static_cast<float>(zero));
    }

    // -- general axis-angle rotation builder ---------------------------------------------

    // Matrix44AffineFromAxisRotationAngle(axis, angle): the Rodrigues rotation of `angle`
    // radians about an arbitrary (unit) `axis`, row-major, with a ZERO translation row --
    // the general form of the three MakeRotation{X,Y,Z} above.
    //
    // ADDITIVE GROW 2026-08-19 (wave Q6 / the jointed lean+tilt prop response).
    //
    // ⭐ SIGNATURE IS SDK-EXACT, and the row contents are ASM-VERIFIED -- neither is inferred.
    //   * The declaration:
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
        Vector3 lRow0(tx * inputAxis.X() + c,  tx * inputAxis.Y() + sz, tx * inputAxis.Z() - sy);
        Vector3 lRow1(ty * inputAxis.X() - sz, ty * inputAxis.Y() + c,  ty * inputAxis.Z() + sx);
        Vector3 lRow2(tz * inputAxis.X() + sy, tz * inputAxis.Y() - sx, tz * inputAxis.Z() + c);
        Vector3 lRow3(zero, zero, zero);
        return Matrix44Affine(lRow0, lRow1, lRow2, lRow3);
    }

    // -- orthonormalisation -------------------------------------------------------------

    // OrthoNormalize3x3(m): the three rows normalised, then the pair of them closest to a right angle kept and the
    // other row and its partner rebuilt by cross product; a row of zero length is rebuilt from the other two. The
    // translation passes through. DWARF matrix44affine_operation_platform_inline.h:413, locals :415..:432 (vpU, vpV,
    // vpW, right, up, at, pos, vInner, vOuter). ARTIST 0x82203B28.
    inline Matrix44Affine OrthoNormalize3x3(Matrix44Affine::InParam matrix)
    {
        Vector3 *vpU, *vpV, *vpW;

        Vector3 right = Normalize(matrix.xAxis);
        Vector3 up    = Normalize(matrix.yAxis);
        Vector3 at    = Normalize(matrix.zAxis);
        const Vector3& pos = matrix.wAxis;

        Vector3 vInner(Magnitude(matrix.xAxis), Magnitude(matrix.yAxis), Magnitude(matrix.zAxis));

        if (vInner.X() > GetVecFloat_Zero())
        {
            if (vInner.Y() > GetVecFloat_Zero())
            {
                if (vInner.Z() > GetVecFloat_Zero())
                {
                    Vector3 vOuter(Abs(Dot(up, at)), Abs(Dot(at, right)), Abs(Dot(right, up)));

                    if (vOuter.X() < vOuter.Y())
                    {
                        if (vOuter.X() < vOuter.Z())
                        {
                            vpU = &up;
                            vpV = &at;
                            vpW = &right;
                        }
                        else
                        {
                            vpU = &right;
                            vpV = &up;
                            vpW = &at;
                        }
                    }
                    else
                    {
                        if (vOuter.Y() < vOuter.Z())
                        {
                            vpU = &at;
                            vpV = &right;
                            vpW = &up;
                        }
                        else
                        {
                            vpU = &right;
                            vpV = &up;
                            vpW = &at;
                        }
                    }
                }
                else
                {
                    vpU = &right;
                    vpV = &up;
                    vpW = &at;
                }
            }
            else
            {
                vpU = &at;
                vpV = &right;
                vpW = &up;
            }
        }
        else
        {
            vpU = &up;
            vpV = &at;
            vpW = &right;
        }

        *vpW = Normalize(Cross(*vpU, *vpV));
        *vpV = Normalize(Cross(*vpW, *vpU));

        return Matrix44Affine(right, up, at, pos);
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
    // MotionBlurState::Update 0x823F8490 inlines it four times): three cross products (Y x Z, Z x X,
    // X x Y, each expanded on the row registers: crossV1 / crossV2 the YZX swizzles, crossV3 the rounded product), the determinant as one vmsum3fp128 of the X row against Y x Z (0x827E71AC), its splat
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
    // 0x823F8490 four times); under plain inline the XDK keeps it a call. SOURCE EVIDENCE for the directive (D19 amendment): the
    // SDK declares both forms always_inline: the two-argument form is declared `inline __attribute__ ((always_inline))` and the
    // one-argument form is defined with the same attribute; __forceinline is the XDK's spelling of that keyword. The locals take
    // the names of DWARF's _compile/BrnGraphicsUnity.cpp:751..:903 entry of this function (every block is the preprocessed macro
    // text at matrix44affine_operation_inline.h:488 of the PS3 build): temp_inverse_crossYZ / ZX / XY, the dot product's `det`,
    // splattedAxis / reciprocal / estimate / secondEstimate / vOne, temp0..temp3 and temp_inverse_x / y / z, xAxisResult ..
    // wAxisResult, signMask, negatePos and transX / Y / Z.
    __forceinline Matrix44Affine Inverse(Matrix44Affine::InParam m, VecFloat& determinant)
    {
        // DWARF's order (_compile/BrnGraphicsUnity.cpp:751): det and the four rows at :487, then the block of :488.
        VectorIntrinsic det, xAxisResult, yAxisResult, zAxisResult, wAxisResult;
        {
            VectorIntrinsic negatePos, transX, transY, transZ;
            {
                VectorIntrinsic signMask;
                signMask = __vspltisw(-1);
                signMask = __vslw(signMask, signMask);
                negatePos = __vxor(m.wAxis.mV, signMask);
            }
            {
                VectorIntrinsic temp_inverse_crossYZ, temp_inverse_crossZX, temp_inverse_crossXY;
                VectorIntrinsic temp_inverse_x, temp_inverse_y, temp_inverse_z;
                {
                    VectorIntrinsic crossV2, crossV1, crossV3;
                    crossV2 = __vpermwi(m.zAxis.mV, 0x63);
                    crossV1 = __vpermwi(m.yAxis.mV, 0x63);
                    crossV3 = __vmulfp(m.yAxis.mV, crossV2);
                    temp_inverse_crossYZ = __vpermwi(__vnmsubfp(crossV1, m.zAxis.mV, crossV3), 0x63);
                }
                {
                    VectorIntrinsic crossV2, crossV1, crossV3;
                    crossV2 = __vpermwi(m.xAxis.mV, 0x63);
                    crossV1 = __vpermwi(m.zAxis.mV, 0x63);
                    crossV3 = __vmulfp(m.zAxis.mV, crossV2);
                    temp_inverse_crossZX = __vpermwi(__vnmsubfp(crossV1, m.xAxis.mV, crossV3), 0x63);
                }
                {
                    VectorIntrinsic crossV2, crossV1, crossV3;
                    crossV2 = __vpermwi(m.yAxis.mV, 0x63);
                    crossV1 = __vpermwi(m.xAxis.mV, 0x63);
                    crossV3 = __vmulfp(m.xAxis.mV, crossV2);
                    temp_inverse_crossXY = __vpermwi(__vnmsubfp(crossV1, m.yAxis.mV, crossV3), 0x63);
                }
                det = __vmsum3fp(m.xAxis.mV, temp_inverse_crossYZ);
                {
                    VectorIntrinsic temp0, temp1, temp2, temp3;
                    temp0 = __vmrghw(temp_inverse_crossYZ, temp_inverse_crossXY);
                    temp1 = __vmrghw(temp_inverse_crossZX, temp_inverse_crossZX);
                    temp2 = __vmrglw(temp_inverse_crossYZ, temp_inverse_crossXY);
                    temp3 = __vmrglw(temp_inverse_crossZX, temp_inverse_crossZX);
                    temp_inverse_x = __vmrghw(temp0, temp1);
                    temp_inverse_y = __vmrglw(temp0, temp1);
                    temp_inverse_z = __vmrghw(temp2, temp3);
                }
                {
                    VectorIntrinsic splattedAxis = __vspltw(det, 0);
                    {
                        VectorIntrinsic reciprocal;
                        {
                            VectorIntrinsic secondEstimate;
                            {
                                VectorIntrinsic estimate, vOne;
                                estimate = __vrefp(splattedAxis);
                                vOne = __vcfsx(__vspltisw(1), 0);
                                secondEstimate = __vmaddfp(estimate, __vnmsubfp(estimate, splattedAxis, vOne), estimate);
                            }
                            VectorIntrinsic vOne;
                            vOne = __vcfsx(__vspltisw(1), 0);
                            reciprocal = __vmaddfp(secondEstimate, __vnmsubfp(secondEstimate, splattedAxis, vOne), secondEstimate);
                        }
                        xAxisResult = __vmulfp(temp_inverse_x, reciprocal);
                        yAxisResult = __vmulfp(temp_inverse_y, reciprocal);
                        zAxisResult = __vmulfp(temp_inverse_z, reciprocal);
                    }
                }
            }
            transX = __vspltw(negatePos, 0);
            transY = __vspltw(negatePos, 1);
            transZ = __vspltw(negatePos, 2);
            wAxisResult = __vmulfp(transX, xAxisResult);
            wAxisResult = __vmaddfp(transY, yAxisResult, wAxisResult);
            wAxisResult = __vmaddfp(transZ, zAxisResult, wAxisResult);
        }
        determinant.mV = det;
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
    // The rows are read as members, not through XAxis()..WAxis(): DWARF lists those accessors in the bodies that use them, and in none
    // that expands this check; the PS3 lines matrix44affine_type_inline.h:392..395 beside it are the copy constructor of its by-value
    // parameter. The accessors would give ARTIST's order of the four ANDs in SolvePenetration (0x82621E94), which lacks one temporary
    // of its own before its first check; they break RenderInertiaBoxes 0x822DC520.
    // The SDK declares it `inline __attribute__ ((always_inline))`, the GCC spelling of a forced
    // inline; ARTIST inlines it with its four row checks, which the XDK inliner declines for a
    // plain `inline` of this size.
    __forceinline bool IsValid(const Matrix44Affine& lrMatrix)
    {
        return (bool)( IsValid(lrMatrix.xAxis) &
                       IsValid(lrMatrix.yAxis) &
                       IsValid(lrMatrix.zAxis) &
                       IsValid(lrMatrix.wAxis) );
    }

    // -- the axis, angle and centre of an affine rotation, and the blend of two transforms ------------------------------

    // DWARF matrix44affine_operation_inline.h: the Matrix33 query over the affine's three rotation rows (ARTIST copies
    // the three rows to the stack for it, 0x82216758..0x82216780).
    __forceinline Vector3 QueryRotateDegenerateUnitAxis(Matrix44Affine::InParam matrix)
    {
        return QueryRotateDegenerateUnitAxis(Matrix33(matrix.xAxis, matrix.yAxis, matrix.zAxis));
    }

    // DWARF matrix44affine_operation_platform_inline.h:276, locals :278..:298. ARTIST 0x82216510: the unit axis, the angle
    // and the point of the axis nearest the origin.
    inline void QueryRotate(Matrix44Affine::InParam matrix, Vector3& unitAxis, VecFloat& angle, Vector3& centre)
    {
        Vector3 twoSinThetaAxis;
        VecFloat twoCosTheta = matrix.xAxis.X() + matrix.yAxis.Y() + matrix.zAxis.Z() - GetVecFloat_One();
        twoSinThetaAxis.X() = matrix.yAxis.Z() - matrix.zAxis.Y();
        twoSinThetaAxis.Y() = matrix.zAxis.X() - matrix.xAxis.Z();
        twoSinThetaAxis.Z() = matrix.xAxis.Y() - matrix.yAxis.X();
        VecFloat twoSinTheta = Magnitude(twoSinThetaAxis);
        if (twoSinTheta > GetVecFloat_Zero())
        {
            const VecFloat lrRecipLength = GetVecFloat_One() / twoSinTheta;
            unitAxis = twoSinThetaAxis * lrRecipLength;
        }
        else
        {
            unitAxis = Vector3(0.0f, 0.0f, 0.0f);
        }
        angle = ATan2(twoSinTheta, twoCosTheta);
        if ((twoSinTheta <= VecFloat(::rw::math::fpu::MINIMUM_RECIPROCAL)) && (twoCosTheta <= GetVecFloat_Zero()))
        {
            unitAxis = QueryRotateDegenerateUnitAxis(matrix);
        }

        Vector3 axisXpos = Cross(unitAxis, matrix.wAxis);
        centre = Cross(axisXpos, unitAxis) * VecFloat(0.5f);
        centre += axisXpos * ((VecFloat(0.5f) * twoSinTheta) / (VecFloat(2.0f) - twoCosTheta));
    }

    // DWARF matrix44affine_operation_platform_inline.h:303, locals :305..:309. ARTIST 0x82216858. The angle left after the
    // blend goes to lprAngle; the translation is lerped.
    inline Matrix44Affine SLerp(Matrix44Affine::InParam lFrom, Matrix44Affine::InParam lTo, VecFloat::InParam lrParam,
                                VecFloat& lprAngle)
    {
        Matrix44Affine lReturnmatrix;
        Matrix44Affine lScratch;
        Vector3 axis;
        Vector3 lCentre;
        VecFloat lrAngle;

        if (lrParam <= GetVecFloat_Zero())
        {
            lprAngle = AngleBetweenVectors(lFrom.zAxis, lTo.zAxis);
            return lFrom;
        }
        else if (lrParam >= GetVecFloat_One())
        {
            lprAngle = GetVecFloat_Zero();
            return lTo;
        }

        lScratch = Mult(Transpose(lFrom), lTo);

        QueryRotate(lScratch, axis, lrAngle, lCentre);

        if (lrAngle < VecFloat(::rw::math::fpu::MATRIX_MIN_SLERP_ANGLE))
        {
            Matrix44Affine lLerpmat(lTo.xAxis - lFrom.xAxis, lTo.yAxis - lFrom.yAxis, lTo.zAxis - lFrom.zAxis,
                                    lTo.wAxis - lFrom.wAxis);

            lLerpmat = Mult(lLerpmat, lrParam);

            lReturnmatrix.xAxis = Normalize(lFrom.xAxis + lLerpmat.xAxis);
            lReturnmatrix.yAxis = Normalize(lFrom.yAxis + lLerpmat.yAxis);
            lReturnmatrix.zAxis = Normalize(lFrom.zAxis + lLerpmat.zAxis);
            lReturnmatrix.wAxis = lFrom.wAxis + lLerpmat.wAxis;
        }
        else
        {
            Matrix44Affine lRotatematrix;
            Vector3 lStartPos = lFrom.wAxis;
            Vector3 lEndPos = lTo.wAxis;

            lReturnmatrix = lFrom;
            lReturnmatrix.wAxis = GetVector3_Zero();

            lRotatematrix = Matrix44AffineFromAxisRotationAngle(axis, (lrAngle * lrParam));
            lReturnmatrix = Mult(lReturnmatrix, lRotatematrix);
            lReturnmatrix.wAxis = lStartPos + (lEndPos - lStartPos) * lrParam;
        }

        lprAngle = lrAngle - (lrAngle * lrParam);
        return lReturnmatrix;
    }

    // DecFIGS matrix44affine_operation_inline.h:535-541. ARTIST 8223D7D0, 8223F610
    // and 822BB944 use gSqrt2s and the same three row permutation controls.
    // The parameter is the quaternion InParam, by value here as in every other quaternion operation (KeyAnimShakeController::Update 0x8223D488).
    __forceinline Matrix44Affine Matrix44AffineFromQuaternion(Quaternion::InParam q)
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
        return Matrix44Affine(m.xAxis, m.zAxis * s + m.yAxis * c, m.zAxis * c - m.yAxis * s, m.wAxis);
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
        return Matrix44Affine(m.yAxis * s + m.xAxis * c, m.yAxis * c - m.xAxis * s, m.zAxis, m.wAxis);
    }

}
}
}
