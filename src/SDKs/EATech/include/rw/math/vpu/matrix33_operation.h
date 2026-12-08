#pragma once

#include "SDKs/EATech/include/rw/math/vpu/matrix33.h"

// rwmath vpu/matrix33_operation.h: the Matrix33 product. DecFIGS declares
// `Matrix33 Mult(Matrix33, Matrix33)` in detail/matrix33_operation_platform_inline.h:65 (the platform body) and
// `Matrix33 operator*(Matrix33, Matrix33)` in detail/matrix33_operation_inline.h:571 (a forward to Mult); LegacySrc
// rwmath 1.02.00 vpu/matrix33_operation.h:49 declares the operator `inline __attribute__ ((always_inline))`, the GCC
// spelling of a forced inline, so both are `__forceinline` here as Matrix44's Mult / operator* are
// (detail/matrix44_operation_platform_inline.h).

namespace rw
{
namespace math
{
namespace vpu
{

// Each row of the result is the rows of b weighted by the lanes of the matching row of m: the first product a vmulfp
// (the XDK does not fold vmaddfp(a, b, +0)), the other two vmaddfp, the splats taken from m. LegacySrc rwmath 1.02.00
// vpu/detail/matrix33_operation_platform_inline.h (Mult(Matrix33, Matrix33): bX/bY/bZ, then xSplat/ySplat/zSplat of
// each row of m). ARTIST OnlineSelectRoute::PlaceCursorOnLandmark 0x8248F4D0 multiplies the rect space it just built
// (m, three lvx128 from the callee's result) by smm33DeviceSpace 0x82FB3050 (b) at 0x8248F598..0x8248F604: six vspltw
// from m's rows, three vmulfp128 of b's first row, then vmaddfp of b's second and third rows over the running row
// (D = A*C + B with A the row of b), the same block again at 0x8248F77C..0x8248F808.
__forceinline Matrix33 Mult(Matrix33::InParam m, Matrix33::InParam b)
{
    const VectorIntrinsic bX = b.xAxis.mV;
    const VectorIntrinsic bY = b.yAxis.mV;
    const VectorIntrinsic bZ = b.zAxis.mV;
    VectorIntrinsic row0, row1, row2;

    {
        const VectorIntrinsic xSplat = __vspltw(m.xAxis.mV, 0);
        const VectorIntrinsic ySplat = __vspltw(m.xAxis.mV, 1);
        const VectorIntrinsic zSplat = __vspltw(m.xAxis.mV, 2);
        row0 = __vmulfp(bX, xSplat);
        row0 = __vmaddfp(bY, ySplat, row0);
        row0 = __vmaddfp(bZ, zSplat, row0);
    }
    {
        const VectorIntrinsic xSplat = __vspltw(m.yAxis.mV, 0);
        const VectorIntrinsic ySplat = __vspltw(m.yAxis.mV, 1);
        const VectorIntrinsic zSplat = __vspltw(m.yAxis.mV, 2);
        row1 = __vmulfp(bX, xSplat);
        row1 = __vmaddfp(bY, ySplat, row1);
        row1 = __vmaddfp(bZ, zSplat, row1);
    }
    {
        const VectorIntrinsic xSplat = __vspltw(m.zAxis.mV, 0);
        const VectorIntrinsic ySplat = __vspltw(m.zAxis.mV, 1);
        const VectorIntrinsic zSplat = __vspltw(m.zAxis.mV, 2);
        row2 = __vmulfp(bX, xSplat);
        row2 = __vmaddfp(bY, ySplat, row2);
        row2 = __vmaddfp(bZ, zSplat, row2);
    }
    return Matrix33(row0, row1, row2);
}

__forceinline Matrix33 operator*(Matrix33::InParam a, Matrix33::InParam b)
{
    return Mult(a, b);
}

// Transpose: DecFIGS detail/matrix33_operation_platform_inline.h:78 (locals x / y / z at :80, temp0..temp3 at :81;
// _compile/BrnMathUnity.cpp:413). The reference header's matrix33_operation_platform_inline.h:50 is the body: two
// high and two low word merges (xAxis with zAxis, yAxis with itself), then one merge per output row.
// always_inline in the SDK.
__forceinline Matrix33 Transpose(Matrix33::InParam m)
{
    VectorIntrinsic x, y, z;
    {
        const VectorIntrinsic temp0 = __vmrghw(m.xAxis.mV, m.zAxis.mV);
        const VectorIntrinsic temp1 = __vmrghw(m.yAxis.mV, m.yAxis.mV);
        const VectorIntrinsic temp2 = __vmrglw(m.xAxis.mV, m.zAxis.mV);
        const VectorIntrinsic temp3 = __vmrglw(m.yAxis.mV, m.yAxis.mV);
        x = __vmrghw(temp0, temp1);
        y = __vmrglw(temp0, temp1);
        z = __vmrghw(temp2, temp3);
    }
    return Matrix33(x, y, z);
}

// IsValid(Matrix33): DecFIGS detail/matrix33_operation_inline.h:32 (no locals; the _compile entry
// BrnPhysicsUnity2.cpp:14828 lists it with none). The reference header's body tests the three rows through
// IsValid(Vector3) and is always_inline in the SDK; ARTIST keeps no out-of-line copy.
__forceinline bool IsValid(Matrix33::InParam a)
{
    return IsValid(a.xAxis) && IsValid(a.yAxis) && IsValid(a.zAxis);
}

// Subtract / SelfSubtract: DecFIGS detail/matrix33_operation_inline.h:145 / :159 (always_inline in the SDK; each row
// goes through Subtract(Vector3, Vector3)).
__forceinline Matrix33 Subtract(Matrix33::InParam a, Matrix33::InParam b)
{
    return Matrix33(Subtract(a.xAxis, b.xAxis),
                    Subtract(a.yAxis, b.yAxis),
                    Subtract(a.zAxis, b.zAxis));
}

// DecFIGS matrix33_operation_inline.h:159; always_inline in the SDK (the reference header's :180), ARTIST keeps no
// out-of-line copy.
__forceinline void SelfSubtract(Matrix33& a, Matrix33::InParam b)
{
    a = Subtract(a, b);
}

// GetNormalError: DecFIGS detail/matrix33_operation_platform_inline.h:39 (locals one :41, errorVec :42, error :45;
// _compile/BrnMathUnity.cpp:538): the squared length error of the three rows, `one` the splat 1.0f (vspltisw 1 then
// vcfsx 0; ARTIST DeformableObject::UpdateWheels 0x82625FA0.. builds it that way). always_inline in the SDK.
__forceinline VecFloat GetNormalError(Matrix33::InParam matrix)
{
    VecFloat one(__vcfsx(__vspltisw(1), 0));
    Vector3 errorVec(MagnitudeSquared(matrix.xAxis) - one,
                     MagnitudeSquared(matrix.yAxis) - one,
                     MagnitudeSquared(matrix.zAxis) - one);
    VecFloat error = MagnitudeSquared(errorVec);
    return error;
}

// GetOrthogonalError: DecFIGS detail/matrix33_operation_inline.h:51 (locals identity :53, result :56, errorVec :59,
// error :63; _compile/BrnMathUnity.cpp:392): the squared error of matrix * transpose(matrix) against the identity.
// always_inline in the SDK. ARTIST UpdateWheels 0x82625E40..0x82625F30: the transpose merges, the three-row product
// (vmulfp / vmaddfp), vsubfp against the identity rows, three vmsum3fp128 and one more over the packed result.
__forceinline VecFloat GetOrthogonalError(Matrix33::InParam matrix)
{
    Matrix33 identity;
    identity.SetIdentity();

    Matrix33 result = Mult(matrix, Transpose(matrix));
    SelfSubtract(result, identity);

    Vector3 errorVec(MagnitudeSquared(result.XAxis()),
                     MagnitudeSquared(result.YAxis()),
                     MagnitudeSquared(result.ZAxis()));

    VecFloat error = MagnitudeSquared(errorVec);
    return error;
}

}
}
}
