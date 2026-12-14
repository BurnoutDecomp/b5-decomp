#pragma once

// Portable PC reconstruction of EARenderWare rwmath (1.02.00)
// rw/math/vpu/detail/matrix44_operation_platform_inline.h -- the platform-level free
// matrix operations declared via matrix44.h.
//
// Per the project's vendor-SIMD rule, the AltiVec/VMX intrinsics each body uses are lowered
// to portable lane math, exactly as the committed VecFloat lane wrappers are. Each lowered
// intrinsic is named in a comment. The two reciprocal/permute building blocks here:
//   * vspltw(v, AXIS)      broadcast lane AXIS of v to all four lanes.
//   * vmaddfp(a, b, c)     per-lane  a*b + c   (fused multiply-add).
//
// FAITHFULLY RECONSTRUCTED (simple vec_float-op wrappers):
//   * Mult(Vector4, Matrix44)          row-combine via vspltw + vmaddfp chain.
//   * Mult(Matrix44, Matrix44)         four Mult(Vector4,Matrix44) row applications.
//   * Mult(Matrix44Affine, Matrix44)   provided by the shared matrix44_operation.h.
//
// LEFT DECLARATION-ONLY + FLAGGED (genuinely multi-stage hand-VMX that does NOT map onto
// the committed vec_float ops -- a scalar paraphrase would be a fabrication):
//   * Transpose(Matrix44)              vmrghw/vmrglw strided word-interleave transpose.
//   * Inverse(Matrix44, VecFloat&)     _asmInverse: an undecoded multi-stage VMX pipeline
//                                      (cross/permute/vrefp-Newton reciprocal block).
//   * Matrix44FromAxisRotationAngle    depends on SinCos + VecFloat arithmetic operators
//                                      (operator -,*,+) that are NOT committed in this
//                                      cluster, plus the 16-VecFloat Matrix44 ctor.

#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"
#include "rw/math/vpu/matrix44_operation.h"

namespace rw
{
namespace math
{
namespace vpu
{

// =====================================================================================
//  Mult -- FAITHFUL (vspltw broadcast + vmaddfp multiply-accumulate)
// =====================================================================================

// DWARF matrix44_operation_platform_inline.h:62 `Vector4 Mult(Vector4, Matrix44)` (locals x, y, z, w and
// result, VectorIntrinsic, :64): the four lanes of v are broadcast and multiply the matrix rows,
// the first product a vmulfp (the XDK does not fold vmaddfp(a, b, +0)), the rest vmaddfp.
// ARTIST: Im3dBase<BasicColouredTexturedVertex>::SetTransform(M, M) 0x827DC478 (vp.row0 * splat(m00),
// then vmaddfp vp.row1 * splat(m01) + acc ...), four of them inlined by Mult(Matrix44, Matrix44). The SDK declares
// both overloads `inline __attribute__ ((always_inline))` (LegacySrc rwmath 1.02.00 vpu/detail/
// matrix44_operation_platform_inline.h), the GCC spelling of a forced inline, as for Mult(Matrix44Affine,
// Matrix44Affine) in matrix44affine_operation.h.
__forceinline Vector4 Mult(Vector4::InParam v, Matrix44::InParam m)
{
    const VectorIntrinsic x = __vspltw(v.mV, 0);
    const VectorIntrinsic y = __vspltw(v.mV, 1);
    const VectorIntrinsic z = __vspltw(v.mV, 2);
    const VectorIntrinsic w = __vspltw(v.mV, 3);
    VectorIntrinsic result = __vmulfp(m.xAxis.mV, x);
    result = __vmaddfp(m.yAxis.mV, y, result);
    result = __vmaddfp(m.zAxis.mV, z, result);
    result = __vmaddfp(m.wAxis.mV, w, result);
    return Vector4(result);
}

// DWARF matrix44_operation_platform_inline.h:79 `Matrix44 Mult(Matrix44, Matrix44)`: each row of m
// through Mult(Vector4, Matrix44) (the three `Mult` entries in the DWARF call list of
// Im3dBase::SetTransform(M, M) are the inlined rows).
__forceinline Matrix44 Mult(Matrix44::InParam m, Matrix44::InParam b)
{
    return Matrix44(
        Mult(m.xAxis, b),
        Mult(m.yAxis, b),
        Mult(m.zAxis, b),
        Mult(m.wAxis, b));
}

// DWARF matrix44_operation_inline.h:23 / :98 `Vector4 operator*(Vector4, Matrix44)` (the variants at :152 / :167 are the
// same declaration for the other platform headers) is Mult(v, m); BrnSunCorona::ComputeSunPositionOnScreen's call
// list names `operator*` for it (world lane request, round 18).
__forceinline Vector4 operator*(Vector4::InParam v, Matrix44::InParam m)
{
    return Mult(v, m);
}

// DWARF matrix44_operation_inline.h:26/:95 `Matrix44 operator*(Matrix44, Matrix44)` is Mult(a, b); the SDK declares it
// always_inline too (LegacySrc rwmath 1.02.00 vpu/matrix44_operation.h:56).
__forceinline Matrix44 operator*(Matrix44::InParam a, Matrix44::InParam b)
{
    return Mult(a, b);
}

// Transpose -- FAITHFUL. The X360 vmrghw/vmrglw 4x4 word-interleave cascade is the standard
// matrix transpose: output row j, lane i = input row i, lane j (a deterministic lane shuffle,
// no undecoded permute constant). Rows are xAxis/yAxis/zAxis/wAxis.
inline Matrix44 Transpose(Matrix44::InParam m)
{
    const VectorIntrinsic* mRows[4] = { &m.xAxis.mV, &m.yAxis.mV, &m.zAxis.mV, &m.wAxis.mV };
    VectorIntrinsic result[4];
    for (int j = 0; j < 4; ++j)        // output row
    {
        for (int i = 0; i < 4; ++i)    // output lane
        {
            result[j].v[i] = mRows[i]->v[j];
        }
    }
    return Matrix44(result[0], result[1], result[2], result[3]);
}

// =====================================================================================
//  Inverse / Matrix44FromAxisRotationAngle -- DECLARATION-ONLY + FLAGGED
//
//  These are genuinely multi-stage hand-VMX (word-interleave transpose; the _asmInverse
//  cross-product + vrefp-Newton reciprocal pipeline; SinCos + uncommitted VecFloat
//  arithmetic). They do NOT collapse onto the committed vec_float ops, so per the
//  no-fabrication rule they are declared without bodies here. A reviewer/conductor that
//  homes the vec_float cross/transpose/reciprocal helpers can then supply faithful bodies.
// =====================================================================================

Matrix44 Inverse(Matrix44::InParam m, VecFloat& determinant);  // FLAGGED: _asmInverse VMX pipeline
Matrix44 Matrix44FromAxisRotationAngle(Vector3::InParam axis, VecFloat::InParam angle); // FLAGGED: SinCos + VecFloat ops

}
}
}
