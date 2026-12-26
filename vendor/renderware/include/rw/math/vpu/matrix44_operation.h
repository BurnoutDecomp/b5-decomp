#pragma once

// Canonical RenderWare SDK home for the rw::math::vpu **Matrix44** (full 4x4, non-affine)
// operation vocabulary (EARenderWare rwmath 1.02.00, rw/math/vpu/matrix44_operation.h --
// sibling to types.h, vector4_operation.h and matrix44affine_operation.h).
//
// gen-tool note: tools/renderware/generate_headers.py only writes rwcore_enums.h /
// rwcore_structs.h / rwcore.h under include/rw/; it never touches rw/math/vpu/, so this
// hand-maintained header (like its siblings) is immune to regeneration.
//

#include "rw/math/vpu/types.h"   // rw::math::vpu::Matrix44 / Vector4
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"   // detail::VectorPermuteConstant

namespace rw
{
namespace math
{
namespace vpu
{
    // Inverse(m, det) @ X360 0x825B2628 -- the GENERAL 4x4 inverse (no affine/orthonormal
    // fast path; every one of the 16 elements participates). Returns adj(m)/det and writes
    // the determinant, broadcast to all four lanes, through `determinant`.
    // The reciprocal has two unconditional Newton refinements: singular matrices
    // retain the original NaN result, without an identity/affine/zero fallback.
    //
    // For an affine matrix with an orthonormal 3x3 prefer
    // InverseOfMatrixWithOrthonormal3x3 (matrix44affine_operation.h) -- that is the cheap
    // transpose-based path the SDK offers alongside this one.
    // DecFIGS matrix44_operation_platform_inline.h:135 (local r :137). The body stands in the header: ARTIST's callers know which
    // registers and locals it touches (ShadowMap::ComputeTSMMatrix 0x827C1200..0x827C1258).
    inline Matrix44 Inverse(Matrix44::InParam m, VecFloat& determinant)
    {
        Matrix44 r;
        _asmInverse(determinant.mV, r.xAxis.mV, r.yAxis.mV, r.zAxis.mV, r.wAxis.mV, m.xAxis.mV, m.yAxis.mV, m.zAxis.mV, m.wAxis.mV);
        return r;
    }

    // The one-argument form discards the determinant, as Inverse(Matrix44Affine) does: ShadowMap::ComputeBoundingBoxMatrix lists the call
    // and no determinant local in DWARF, and ARTIST passes a scratch slot (0x827DA460).
    __forceinline Matrix44 Inverse(Matrix44::InParam m)
    {
        VecFloat determinant;
        return Inverse(m, determinant);
    }

    // Mult(view, projection) / operator* -- the AFFINE x FULL-4x4 product, i.e. the
    // world-view-projection build. Row-major, row-vector: the three rotation rows of the affine
    // are transformed by the projection's first three rows alone, and the translation row
    // additionally picks up the projection's fourth row, because an affine's implicit fourth
    // COLUMN puts a 1 in that row's w lane.
    //
    // ADDITIVE GROW 2026-08-15 (post-fx step-6 producers wave). ATTESTED: MotionBlurState::Update
    // @0x823F8490 emits it twice, inlined, once per arm (asm 0x823F8A40-0x823F8ACC for
    // `mCurrentWVP = lView * lProjection`, 0x823F893C-0x823F898C for the constructed previous
    // pair); the DWARF hint listing for that function names `rw::math::vpu::Mult` three times --
    // twice in the lfTimeStep == 0 arm, once in the other. The X360 shape is the standard
    // vspltw128 broadcast of each source lane plus a vmaddfp cascade over the projection's four
    // rows, with the translation row seeded from projection.wAxis (`vmaddfp v5, v4, v2, v0` at
    // 0x823F8A84 == view.wAxis.x * projection.xAxis + projection.wAxis).
    // The body is rwmath's (DecFIGS matrix44_operation_platform_inline.h:94..:122, the lines the PS3 expands in
    // CgsGraphics::Camera::UpdateViewProjectionMatrix): one lane splatted from all four rows (vs), then the four multiplies (temp, then result), per lane, as in
    // Mult(Matrix44Affine, Matrix44Affine). Xenon multiplies where the PPU adds zero (ARTIST 0x827E7070, 0x827E707C, 0x827E7088).
    // Always inlined, as the affine Mult: ARTIST keeps no copy and expands it at every caller (0x827E7030, 0x823F8A40..0x823F8ACC).
    __forceinline Matrix44 Mult(Matrix44Affine::InParam m, Matrix44::InParam b)
    {
        VectorIntrinsic vs[4];
        VectorIntrinsic temp[4];
        VectorIntrinsic result[4];

        vs[0] = __vspltw(m.xAxis.mV, 0);
        vs[1] = __vspltw(m.yAxis.mV, 0);
        vs[2] = __vspltw(m.zAxis.mV, 0);
        vs[3] = __vspltw(m.wAxis.mV, 0);

        temp[0] = __vmulfp(vs[0], b.xAxis.mV);
        temp[1] = __vmulfp(vs[1], b.xAxis.mV);
        temp[2] = __vmulfp(vs[2], b.xAxis.mV);
        temp[3] = __vmaddfp(vs[3], b.xAxis.mV, b.wAxis.mV);

        vs[0] = __vspltw(m.xAxis.mV, 1);
        vs[1] = __vspltw(m.yAxis.mV, 1);
        vs[2] = __vspltw(m.zAxis.mV, 1);
        vs[3] = __vspltw(m.wAxis.mV, 1);

        temp[0] = __vmaddfp(vs[0], b.yAxis.mV, temp[0]);
        temp[1] = __vmaddfp(vs[1], b.yAxis.mV, temp[1]);
        temp[2] = __vmaddfp(vs[2], b.yAxis.mV, temp[2]);
        temp[3] = __vmaddfp(vs[3], b.yAxis.mV, temp[3]);

        vs[0] = __vspltw(m.xAxis.mV, 2);
        vs[1] = __vspltw(m.yAxis.mV, 2);
        vs[2] = __vspltw(m.zAxis.mV, 2);
        vs[3] = __vspltw(m.wAxis.mV, 2);

        result[0] = __vmaddfp(vs[0], b.zAxis.mV, temp[0]);
        result[1] = __vmaddfp(vs[1], b.zAxis.mV, temp[1]);
        result[2] = __vmaddfp(vs[2], b.zAxis.mV, temp[2]);
        result[3] = __vmaddfp(vs[3], b.zAxis.mV, temp[3]);

        return Matrix44(Vector4(result[0]), Vector4(result[1]), Vector4(result[2]), Vector4(result[3]));
    }
    // Always inlined too (ARTIST MotionBlurState::Update 0x823F88A4..0x823F898C).
    __forceinline Matrix44 operator*(Matrix44Affine::InParam lrAffine, Matrix44::InParam lrMatrix)
    {
        return Mult(lrAffine, lrMatrix);
    }

    // DecFIGS matrix44_operation_inline.h:768 `Matrix44FromScaleQuaternionTranslation(Vector3 scale, Quaternion q, Vector3 trans)` and :1165 (the
    // out-parameter form). The locals are those of _compile/CgsGraphicsUnity.cpp:1365-1448: xRow..wRow, xScale..zScale, one (:770-772), and the
    // inner block of :776 (vZero, sqrt2s, scaled_q, halves, neg_qq, scaled_q_yzx, xy_yz_zx, scaled_q_zxy, scaled_q_w, wz_wx_wy, addVec, subVec,
    // neg_yy_zz_xx, diagonalValues, then one `result` + `permuteControl` block per row). The sqrt(2) strength reduction is the rwmath
    // Matrix33FromQuaternion's (q' = sqrt2 * q, so q'_i q'_j = 2 q_i q_j and (0.5 - q'_i^2) + (0.5 - q'_j^2) = 1 - 2 (q_i^2 + q_j^2)); the rows are the
    // vperm / vrlimi lane routing ARTIST shows in PackedOobb::ToMatrix 0x827EE3B8..0x827EE46C: control 0x82CDA3D0 (A.y, B.x), 0x82CDA450 (A.x, B.z) and
    // 0x82CDA410 (A.z, B.y) for the x / y / z rows, then each row scaled by its splat and masked to xyz by gXYZMask (0x8327F130); the translation row
    // takes w = 1 by vrlimi128.
    // Always inlined: ARTIST has no out-of-line copy (expanded in PackedOobb::ToMatrix 0x827EE300..0x827EE474, DWARF _compile/CgsGraphicsUnity.cpp:1365).
    __forceinline void Matrix44FromScaleQuaternionTranslation(Vector3::InParam scale, Quaternion::InParam q, Vector3::InParam trans, Matrix44& result)
    {
        VectorIntrinsic xRow, yRow, zRow, wRow;
        VectorIntrinsic xScale, yScale, zScale;
        VectorIntrinsic one;
        xScale = __vspltw(scale.mV, 0);
        yScale = __vspltw(scale.mV, 1);
        zScale = __vspltw(scale.mV, 2);
        one = __vcfsx(__vspltisw(1), 0);
        {
            VectorIntrinsic vZero;
            VectorIntrinsic sqrt2s;
            VectorIntrinsic scaled_q;
            VectorIntrinsic halves;
            VectorIntrinsic neg_qq;
            VectorIntrinsic scaled_q_yzx;
            VectorIntrinsic xy_yz_zx;
            VectorIntrinsic scaled_q_zxy;
            VectorIntrinsic scaled_q_w;
            VectorIntrinsic wz_wx_wy;
            VectorIntrinsic addVec;
            VectorIntrinsic subVec;
            VectorIntrinsic neg_yy_zz_xx;
            VectorIntrinsic diagonalValues;
            vZero = __vspltisw(0);
            sqrt2s = detail::gSqrt2s;
            scaled_q = __vmulfp(sqrt2s, q.mV);
            halves = __vcfsx(__vspltisw(1), 1);
            neg_qq = __vnmsubfp(scaled_q, scaled_q, halves);
            scaled_q_yzx = __vpermwi(scaled_q, 0x60);
            xy_yz_zx = __vmulfp(scaled_q, scaled_q_yzx);
            scaled_q_zxy = __vpermwi(scaled_q, 0x84);
            scaled_q_w = __vspltw(scaled_q, 3);
            wz_wx_wy = __vmulfp(scaled_q_w, scaled_q_zxy);
            addVec = __vaddfp(xy_yz_zx, wz_wx_wy);
            subVec = __vsubfp(xy_yz_zx, wz_wx_wy);
            neg_yy_zz_xx = __vpermwi(neg_qq, 0x60);
            diagonalValues = __vaddfp(neg_qq, neg_yy_zz_xx);
            {
                VectorIntrinsic permuteControl = __lvx(detail::VectorPermuteConstant<1, 4, 0, 0>::value, 0);
                VectorIntrinsic result;
                result = __vperm(diagonalValues, addVec, permuteControl);
                xRow = __vrlimi(result, subVec, 2, 0);
            }
            {
                VectorIntrinsic permuteControl = __lvx(detail::VectorPermuteConstant<0, 6, 0, 0>::value, 0);
                VectorIntrinsic result;
                result = __vperm(subVec, diagonalValues, permuteControl);
                yRow = __vrlimi(result, addVec, 2, 3);
            }
            {
                VectorIntrinsic permuteControl = __lvx(detail::VectorPermuteConstant<2, 5, 0, 0>::value, 0);
                VectorIntrinsic result;
                result = __vperm(addVec, subVec, permuteControl);
                zRow = __vrlimi(result, diagonalValues, 2, 2);
            }
        }
        wRow = __vrlimi(trans.mV, one, 1, 0);
        result.wAxis.mV = wRow;
        result.xAxis.mV = __vand(__vmulfp(xRow, xScale), detail::gXYZMask);
        result.yAxis.mV = __vand(__vmulfp(yRow, yScale), detail::gXYZMask);
        result.zAxis.mV = __vand(__vmulfp(zRow, zScale), detail::gXYZMask);
    }

    // The by-value form (DWARF :768) is the out-parameter form's inlined caller: ARTIST has no out-of-line copy of either (PackedOobb::ToMatrix
    // 0x827EE300 expands both, _compile/CgsGraphicsUnity.cpp:1365 / :1369 list them as inlined bodies).
    __forceinline Matrix44 Matrix44FromScaleQuaternionTranslation(Vector3::InParam scale, Quaternion::InParam q, Vector3::InParam trans)
    {
        Matrix44 result;
        Matrix44FromScaleQuaternionTranslation(scale, q, trans, result);
        return result;
    }

    // DecFIGS matrix44_operation_inline.h:304 `extern Vector3 TransformVector(Vector3, Matrix44)` (always_inline in the SDK): the vector's lanes
    // splat and multiply-add the matrix rows. ARTIST expands it in cParticleEmitter::ParticleBuild (0x82910A80..0x82910AB0) and in DrawPolySoupPoly (0x828B42B0..0x828B42C4); the first product is a vmulfp.
    __forceinline Vector3 TransformVector(Vector3::InParam vec, Matrix44::InParam matrix)
    {
        __vector4 result, xSplat, ySplat, zSplat;
        const __vector4 inVec = vec.mV;
        xSplat = __vspltw(inVec, 0);
        ySplat = __vspltw(inVec, 1);
        zSplat = __vspltw(inVec, 2);
        result = __vmulfp(matrix.xAxis.mV, xSplat);
        result = __vmaddfp(matrix.yAxis.mV, ySplat, result);
        result = __vmaddfp(matrix.zAxis.mV, zSplat, result);
        return Vector3(result);
    }

    // DecFIGS matrix44_operation_inline.h:278 `Vector3 TransformPoint(Vector3, Matrix44)`, beside TransformVector (:304): the point's
    // lanes splat and multiply-add the rows onto the translation row (the PS3 line table :287 / :288 / :289 splats and :290 / :291 the
    // accumulation; ARTIST CgsSound::Utils::GetValueFromSpline's expansion in ShiftControl::UpdateRPM 0x826CC66C..0x826CC674:
    // vmaddfp row0 * x + row3, then row1 * y, then row2 * z).
    __forceinline Vector3 TransformPoint(Vector3::InParam pt, Matrix44::InParam m)
    {
        // DWARF locals v (:280), mat_x / mat_y / mat_z / mat_w (:281..:284), ret and xSplat / ySplat / zSplat (:286).
        const __vector4 v = pt.mV;
        const __vector4 mat_x = m.xAxis.mV;
        const __vector4 mat_y = m.yAxis.mV;
        const __vector4 mat_z = m.zAxis.mV;
        const __vector4 mat_w = m.wAxis.mV;
        __vector4 ret;
        __vector4 xSplat;
        __vector4 ySplat;
        __vector4 zSplat;
        xSplat = __vspltw(v, 0);
        ySplat = __vspltw(v, 1);
        zSplat = __vspltw(v, 2);
        ret = __vmaddfp(mat_x, xSplat, mat_w);
        ret = __vmaddfp(mat_y, ySplat, ret);
        ret = __vmaddfp(mat_z, zSplat, ret);
        return Vector3(ret);
    }

    // DecFIGS matrix44_operation_inline.h:372 `extern Matrix44 Matrix44FromEulerXYZ(Vector3)` (always_inline in the SDK). ARTIST's expansion
    // (cParticleEmitter::ParticleBuild 0x829104E8..0x82910AB0 and the tip's 0x82910ABC..0x82910F84) is the rwmath scalar form: three SinCos on
    // the splatted angles (three `vrfin` range reductions per matrix), the four products cc / cs / sc / ss, and the sixteen elements written
    // through the stack. Element formulas measured from that block: xAxis = (cj*ch, cj*sh, -sj), yAxis = (sj*sc - cs, sj*ss + cc, cj*si),
    // zAxis = (sj*cc + ss, sj*cs - sc, cj*ci). The inline XMVectorSinCos behind SinCos needs XM_NO_MISALIGNED_VECTOR_ACCESS (XMINLINE =
    // __forceinline); the Lion library sets it in build_x360.py PATH_FLAGS. The body is Matrix44AffineFromEulerXYZ's (DWARF locals cc, cs, sc,
    // ss, zero there); the DWARF of this one lists the PS3's vector form. Each element is read in place from its stack slot
    // (0x82910964..0x82910A64), which is VecFloat::GetFloat and not the union copy of operator float.
    __forceinline Matrix44 Matrix44FromEulerXYZ(Vector3::InParam euler)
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
        const VecFloat one(1.0f);
        return Matrix44((cj * ch).GetFloat(), (cj * sh).GetFloat(), (-sj).GetFloat(), zero.GetFloat(),
                        (sj * sc - cs).GetFloat(), (sj * ss + cc).GetFloat(), (cj * si).GetFloat(), zero.GetFloat(),
                        (sj * cc + ss).GetFloat(), (sj * cs - sc).GetFloat(), (cj * ci).GetFloat(), zero.GetFloat(),
                        zero.GetFloat(), zero.GetFloat(), zero.GetFloat(), one.GetFloat());
    }
} // namespace vpu
} // namespace math
} // namespace rw
