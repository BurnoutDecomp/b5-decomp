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

}
}
}
