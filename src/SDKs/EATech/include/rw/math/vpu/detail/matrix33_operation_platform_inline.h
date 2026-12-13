#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/matrix33_operation_platform_inline.h: the Matrix33 rotation builders and the axis /
// angle query. DecFIGS declares Matrix33FromAxisRotationAngle :173, Matrix33FromXRotationAngle :203,
// Matrix33FromYRotationAngle :216, QueryRotateDegenerateUnitAxis :240 and QueryRotate :286 in this header (the
// Mult / Transpose / GetNormalError members of the same file are in vpu/matrix33_operation.h); the bodies are the SDK's
// own (LegacySrc rwmath 1.02.00 vpu/detail/matrix33_operation_platform_inline.h :145 / :175 / :188 / :212 / :258, and
// SLerp / SLerpByAngle after them).
//
// Constants they name: QueryRotate compares the sine against MINIMUM_RECIPROCAL (the degenerate half-turn test),
// SLerp the angle against MATRIX_MIN_SLERP_ANGLE (below it the rows are lerped and re-normalised), and SLerpByAngle
// calls IsZero(axis) on its default tolerance EPSILON; all three are among the 13 words of the rwmath run ARTIST
// holds at the start of every unit's .rdata (0x820DE388). Included at the end of rw/math/vpu/types.h.

#include "SDKs/EATech/include/rw/math/vpu/matrix33.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "rw/math/fpu/constants.h"

namespace rw
{
namespace math
{
namespace vpu
{
    // matrix33_operation_platform_inline.h:173 (DWARF): Rodrigues' rotation about a unit axis.
    __forceinline Matrix33 Matrix33FromAxisRotationAngle(Vector3::InParam axis, VecFloat::InParam angle)   // always_inline in the SDK (LegacySrc matrix33_operation_platform_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VecFloat s, c;

        SinCos(angle, s, c);
        VecFloat t = GetVecFloat_One() - c;
        VecFloat tx = t * axis.X();
        VecFloat ty = t * axis.Y();
        VecFloat tz = t * axis.Z();
        VecFloat sx = s * axis.X();
        VecFloat sy = s * axis.Y();
        VecFloat sz = s * axis.Z();

        return Matrix33(

            tx * axis.X() + c,
            tx * axis.Y() + sz,
            tx * axis.Z() - sy,

            ty * axis.X() - sz,
            ty * axis.Y() + c,
            ty * axis.Z() + sx,

            tz * axis.X() + sy,
            tz * axis.Y() - sx,
            tz * axis.Z() + c

            );
    }

    // matrix33_operation_platform_inline.h:203 (DWARF)
    __forceinline Matrix33 Matrix33FromXRotationAngle(VecFloat::InParam angle)   // always_inline in the SDK (LegacySrc matrix33_operation_platform_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero(0.0f);
        const VecFloat one(1.0f);
        return Matrix33(
            one, zero, zero,
            zero, c, s,
            zero, -s, c
            );
    }

    // matrix33_operation_platform_inline.h:216 (DWARF)
    __forceinline Matrix33 Matrix33FromYRotationAngle(VecFloat::InParam angle)   // always_inline in the SDK (LegacySrc matrix33_operation_platform_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero(0.0f);
        const VecFloat one(1.0f);
        return Matrix33(
            c, zero, -s,
            zero, one, zero,
            s, zero, c);
    }

    __forceinline Matrix33 Matrix33FromZRotationAngle(VecFloat::InParam angle)   // always_inline in the SDK (LegacySrc matrix33_operation_platform_inline.h: `inline __attribute__ ((always_inline))`)
    {
        VecFloat s, c;
        SinCos(angle, s, c);
        const VecFloat zero(0.0f);
        const VecFloat one(1.0f);
        return Matrix33(
            c, s, zero,
            -s, c, zero,
            zero, zero, one);
    }

    // matrix33_operation_platform_inline.h:240 (DWARF): the axis of a half-turn rotation, read from the symmetric part.
    inline Vector3 QueryRotateDegenerateUnitAxis(Matrix33::InParam matrix)
    {
        if (matrix.xAxis.X() > matrix.yAxis.Y())
        {
            if (matrix.xAxis.X() > matrix.zAxis.Z())
            {
                VecFloat xVal = GetVecFloat_One() + matrix.xAxis.X();
                return Normalize(Vector3(
                    xVal * xVal,
                    matrix.xAxis.Y() + matrix.yAxis.X(),
                    matrix.xAxis.Z() + matrix.zAxis.X()
                    ));
            }
            else
            {
                VecFloat zVal = GetVecFloat_One() + matrix.zAxis.Z();
                return Normalize(Vector3(
                    matrix.zAxis.X() + matrix.xAxis.Z(),
                    matrix.zAxis.Y() + matrix.yAxis.Z(),
                    zVal * zVal
                    ));
            }
        }
        else
        {
            if (matrix.yAxis.Y() > matrix.zAxis.Z())
            {
                VecFloat yVal = GetVecFloat_One() + matrix.yAxis.Y();
                return Normalize(Vector3(
                    matrix.yAxis.X() + matrix.xAxis.Y(),
                    yVal * yVal,
                    matrix.yAxis.Z() + matrix.zAxis.Y()
                    ));
            }
            else
            {
                VecFloat zVal = GetVecFloat_One() + matrix.zAxis.Z();
                return Normalize(Vector3(
                    matrix.zAxis.X() + matrix.xAxis.Z(),
                    matrix.zAxis.Y() + matrix.yAxis.Z(),
                    zVal * zVal
                    ));
            }
        }
    }

    // matrix33_operation_platform_inline.h:286 (DWARF): the unit axis and the angle of a rotation matrix.
    inline void QueryRotate(Matrix33::InParam matrix, Vector3& unitAxis, VecFloat& angle)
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
    }

    // matrix33_operation_platform_inline.h: the spherical-linear blend of two rotation matrices (LegacySrc :286).
    inline Matrix33 SLerp(Matrix33::InParam lFrom, Matrix33::InParam lTo, VecFloat::InParam lrParam, VecFloat& lprAngle)
    {
        Matrix33 lReturnmatrix;
        Matrix33 lScratch;
        Vector3 axis;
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

        QueryRotate(lScratch, axis, lrAngle);

        if (lrAngle < VecFloat(::rw::math::fpu::MATRIX_MIN_SLERP_ANGLE))
        {
            Matrix33 lLerpmat;

            lLerpmat.xAxis = (lTo.xAxis - lFrom.xAxis) * lrParam;
            lLerpmat.yAxis = (lTo.yAxis - lFrom.yAxis) * lrParam;
            lLerpmat.zAxis = (lTo.zAxis - lFrom.zAxis) * lrParam;

            lReturnmatrix.xAxis = Normalize(lFrom.xAxis + lLerpmat.xAxis);
            lReturnmatrix.yAxis = Normalize(lFrom.yAxis + lLerpmat.yAxis);
            lReturnmatrix.zAxis = Normalize(lFrom.zAxis + lLerpmat.zAxis);
        }
        else
        {
            Matrix33 lRotatematrix;

            lReturnmatrix = lFrom;

            lRotatematrix = Matrix33FromAxisRotationAngle(axis, (lrAngle * lrParam));
            lReturnmatrix = Mult(lReturnmatrix, lRotatematrix);
        }

        lprAngle = lrAngle - (lrAngle * lrParam);
        return lReturnmatrix;
    }

    // The same blend limited to a largest angle (LegacySrc, after SLerp): a zero axis, no rotation between the two
    // matrices, returns lTo with no angle left.
    inline Matrix33 SLerpByAngle(Matrix33::InParam lFrom, Matrix33::InParam lTo, VecFloat::InParam lrMaxAngle, VecFloat& lprAngle)
    {
        Matrix33 lReturnmatrix;
        Matrix33 lRotatematrix;
        Vector3 axis;
        VecFloat lrAngle;
        VecFloat lrDeltaAngle;

        Matrix33 lScratch = Transpose(lFrom);
        lScratch = Mult(lScratch, lTo);

        QueryRotate(lScratch, axis, lrAngle);
        if (IsZero(axis))
        {
            lprAngle = VecFloat(__vspltisw(0));
            return lTo;
        }

        lReturnmatrix = lFrom;

        lrDeltaAngle = Min(lrAngle, lrMaxAngle);

        lRotatematrix = Matrix33FromAxisRotationAngle(axis, lrDeltaAngle);
        lReturnmatrix = Mult(lReturnmatrix, lRotatematrix);

        lprAngle = lrAngle - lrDeltaAngle;

        return lReturnmatrix;
    }
    // matrix33_operation_platform_inline.h:24 (DWARF _compile/BrnPhysicsUnity2.cpp: `Mult(const Vector3 v, const Matrix33& m)`,
    // locals tmp / xSplat / ySplat / zSplat / result, VectorIntrinsic, header lines :25 / :26): the row vector v times m, the
    // three lanes of v broadcast over the rows of m, a vmulfp then two vmaddfp. ARTIST CalculateWeightTransfer inlines it at
    // 0x825F9EF8..0x825F9F0C (vspltw 0 / 1 / 2 of the acceleration, vmulfp128 of the first row, vmaddfp of the second and
    // third); the PS3 line table gives matrix33_operation_platform_inline.h:28..:34 for it. The rows come first in each product.
    __forceinline Vector3 Mult(Vector3::InParam v, Matrix33::InParam m)
    {
        VectorIntrinsic tmp, xSplat, ySplat, zSplat, result;

        xSplat = __vspltw(v.mV, 0);
        ySplat = __vspltw(v.mV, 1);
        zSplat = __vspltw(v.mV, 2);
        tmp = __vmulfp(m.xAxis.mV, xSplat);
        tmp = __vmaddfp(m.yAxis.mV, ySplat, tmp);
        result = __vmaddfp(m.zAxis.mV, zSplat, tmp);
        return Vector3(result);
    }

    // DWARF `rw::math::vpu::Mult3x3(const Vector3 v, const Matrix44Affine& m)` (_compile/BrnPhysicsUnity2.cpp, no locals, called by
    // VehiclePhysics::CalculateWeightTransfer): Mult by the leading 3x3 of the affine. The affine's first three rows are a
    // Matrix33 in memory (xAxis / yAxis / zAxis at +0 / +0x10 / +0x20), the SDK's own reinterpret as GetNormalError(Matrix44Affine)
    // does (matrix44affine_operation.h:92); ARTIST keeps no out-of-line copy and reads the three rows directly.
    __forceinline Vector3 Mult3x3(Vector3::InParam v, const Matrix44Affine& m)
    {
        return Mult(v, *reinterpret_cast<const Matrix33*>(&m));
    }
}
}
}
