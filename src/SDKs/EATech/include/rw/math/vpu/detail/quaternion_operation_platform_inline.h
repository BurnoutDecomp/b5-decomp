#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/quaternion_operation_platform_inline.h: the Quaternion bodies the SDK keeps per
// platform (DecFIGS lists Lerp :39 and SLerp :66 of the PS3 file; SLerpNoCheck and CompressRotation are beside
// them). They are the non-template bodies that name QUATERNION_SLERP_DOT_TOLERANCE (:113), ZERO_FLOAT (:220) and
// HALF_PI (:219 / :239 / :247), three of the 13 words of ARTIST's per-unit rwmath run (0x820DE388). Nothing in the
// tree calls them yet.

#include "SDKs/EATech/include/rw/math/vpu/detail/quaternion_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero / One
#include "rw/math/vpu/vector4_operation.h"               // Normalize(Quaternion)
#include "rw/math/fpu/trig.h"
#include "rw/math/fpu/constants.h"

namespace rw
{
namespace math
{
namespace vpu
{
    // DecFIGS quaternion_operation_platform_inline.h:39: the blend along the shorter arc on DWARF's six locals (:50 the dot product and its
    // sign, :55..:57 / :59..:60 the two blends, :62 the select), not normalised: the PS3 lines put the root of the length in NLerp. ARTIST
    // expands it in CameraShakeICEController::Update 0x8223F50C..0x8223F534, the PS3's four-term sum being one vmsum4fp there.
    __forceinline Quaternion Lerp(Quaternion::InParam q0, Quaternion::InParam q1, VecFloat::InParam t)
    {
        VectorIntrinsic dot_q0_q1, zero_vector, is_dot_q0_q1_gte_zero;
        zero_vector = __vspltisw(0);
        dot_q0_q1 = __vmsum4fp(q0.mV, q1.mV);
        VectorIntrinsic result_gt_zero, result_lt_zero, result;
        result_gt_zero = __vsubfp(q1.mV, q0.mV);
        result_gt_zero = __vmaddfp(result_gt_zero, t.mV, q0.mV);
        result_lt_zero = __vaddfp(q1.mV, q0.mV);
        result_lt_zero = __vnmsubfp(result_lt_zero, t.mV, q0.mV);
        is_dot_q0_q1_gte_zero = __vcmpgtfp(dot_q0_q1, zero_vector);
        result = __vsel(result_lt_zero, result_gt_zero, is_dot_q0_q1_gte_zero);
        return Quaternion(result);
    }

    // DecFIGS quaternion_operation_inline.h:205: Lerp, then the unit length (:209), on DWARF's locals. It stands here because it calls Lerp.
    // ARTIST 0x8223F538..0x8223F56C.
    __forceinline Quaternion NLerp(Quaternion::InParam q0, Quaternion::InParam q1, VecFloat::InParam t)
    {
        Quaternion l = Lerp(q0, q1, t);
        VectorIntrinsic ret;
        {
            VectorIntrinsic temp_one_over_rqrt_dot;
            {
                VectorIntrinsic dotproduct = __vmsum4fp(l.mV, l.mV);
                {
                    VectorIntrinsic secondEstimate;
                    VectorIntrinsic vZero, vOne, vHalf;
                    {
                        VectorIntrinsic estimate;
                        VectorIntrinsic vZero, vOne, vHalf;
                        estimate = __vrsqrtefp(dotproduct);
                        vZero = __vspltisw(0);
                        vOne = __vcfsx(__vspltisw(1), 0);
                        vHalf = __vcfsx(__vspltisw(1), 1);
                        secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
                    }
                    vZero = __vspltisw(0);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    vHalf = __vcfsx(__vspltisw(1), 1);
                    temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
                }
            }
            ret = __vmulfp(l.mV, temp_one_over_rqrt_dot);
        }
        return Quaternion(ret);
    }

    // DecFIGS quaternion_operation_platform_inline.h:66: the great-circle interpolation along the shorter arc, an NLerp (PS3 :86 and inline :209) when the
    // two are less than VECTOR_MIN_SLERP_ANGLE apart. ARTIST expands it in CameraShakeICEController::Update
    // 0x8223F4B4..0x8223F60C.
    __forceinline Quaternion SLerp(Quaternion::InParam quat1, Quaternion::InParam quat2, VecFloat::InParam t)
    {
        Quaternion v0temp = quat1;
        VecFloat dp = Dot(quat1, quat2);
        if (dp < GetVecFloat_Zero())
        {
            v0temp = Negate(v0temp);
            dp = -dp;
        }
        if (dp > Cos(VecFloat(::rw::math::fpu::VECTOR_MIN_SLERP_ANGLE)))
        {
            return NLerp(v0temp, quat2, t);
        }
        VecFloat theta = ACos(dp);
        return Add(Mult(v0temp, Sin((GetVecFloat_One() - t) * theta) / Sin(theta)), Mult(quat2, Sin(t * theta) / Sin(theta)));
    }

    // quaternion_operation_platform_inline.h:99: the interpolation without the shortest-arc and near-parallel tests of
    // SLerp: below QUATERNION_SLERP_DOT_TOLERANCE the weights are sin((1 - t) theta) / sin(theta) and sin(t theta) /
    // sin(theta), otherwise t and 1 - t as they are (a Lerp).
    inline Quaternion SLerpNoCheck(Quaternion::InParam quat1, Quaternion::InParam quat2, VecFloat::InParam t)
    {
        VecFloat alpha = t;
        VecFloat beta = VecFloat(__vcfsx(__vspltisw(1), 0)) - alpha;

        VecFloat cosTheta = Dot(quat1, quat2);

        if (cosTheta < VecFloat(::rw::math::fpu::QUATERNION_SLERP_DOT_TOLERANCE))
        {
            VecFloat lrTheta = ACos(cosTheta);
            VecFloat lrCosecTheta = Sin(lrTheta);
            lrCosecTheta = VecFloat(__vcfsx(__vspltisw(1), 0)) / lrCosecTheta;

            beta *= lrTheta;
            beta = Sin(beta);
            beta *= lrCosecTheta;

            alpha *= lrTheta;
            alpha = Sin(alpha);
            alpha *= lrCosecTheta;
        }

        return Quaternion(beta * quat1 + alpha * quat2);
    }

    // quaternion_operation_platform_inline.h:176: a unit quaternion in 32 bits: ten bits of |w|, four sign bits, and the
    // direction of the (x, y, z) axis as a cell of the (row, column) grid of the +x+y+z octant (row from acos(y), column
    // from asin(x), both in units of HALF_PI). A near-zero axis takes row HALF_PI, column ZERO_FLOAT.
    inline unsigned int CompressRotation(Quaternion::InParam quat)
    {
        unsigned int coord;
        unsigned int row;
        unsigned int col;
        unsigned int colCount;
        unsigned int result;
        float rowAngle;
        float colAngle;
        Vector4 absQuat(Abs(quat.X()), Abs(quat.Y()), Abs(quat.Z()), Abs(quat.W()));
        Vector3 axis;
        float length;
        const unsigned int wBits = 10;
        const unsigned int maxW = (1 << wBits) - 1;

        result = (unsigned int)((float)absQuat.W() * 1023.0f);
        if (result > maxW)
        {
            result = maxW;
        }

        if ((float)quat.X() < 0.0f) result |= (1 << 10);
        if ((float)quat.Y() < 0.0f) result |= (1 << 11);
        if ((float)quat.Z() < 0.0f) result |= (1 << 12);
        if ((float)quat.W() < 0.0f) result |= (1 << 13);

        axis.Set(absQuat.X(), absQuat.Y(), absQuat.Z());
        length = Magnitude(axis);
        if (length < 0.001f)
        {
            rowAngle = ::rw::math::fpu::HALF_PI;
            colAngle = ::rw::math::fpu::ZERO_FLOAT;
        }
        else
        {
            axis *= VecFloat(1.0f / length);

            axis.X() = rw::math::fpu::Clamp((float)axis.X(), -1.0f, 1.0f);
            axis.Y() = rw::math::fpu::Clamp((float)axis.Y(), -1.0f, 1.0f);
            axis.Z() = rw::math::fpu::Clamp((float)axis.Z(), -1.0f, 1.0f);

            rowAngle = rw::math::fpu::ACos((float)axis.Y());
            colAngle = rw::math::fpu::ASin((float)axis.X());
        }

        row = (unsigned int)((rowAngle / ::rw::math::fpu::HALF_PI) * 511.0f);

        colCount = row * 2;

        col = (unsigned int)((colAngle / ::rw::math::fpu::HALF_PI) * (float)colCount);

        coord = (row * row) + col;

        result |= (coord << 14);

        return result;
    }
}
}
}
