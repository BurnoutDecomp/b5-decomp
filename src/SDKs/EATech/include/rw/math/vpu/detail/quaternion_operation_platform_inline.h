#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/quaternion_operation_platform_inline.h: the Quaternion bodies the SDK keeps per
// platform (DecFIGS lists Lerp :39 and SLerp :66 of the PS3 file; LegacySrc rwmath 1.02.00 vpu/detail/
// quaternion_operation_platform_inline.h holds SLerpNoCheck :99 and CompressRotation :176 beside them). They are the
// non-template bodies that name QUATERNION_SLERP_DOT_TOLERANCE (:113), ZERO_FLOAT (:220) and HALF_PI (:219 / :239 /
// :247), three of the 13 words of ARTIST's per-unit rwmath run (0x820DE388). Nothing in the tree calls them yet.

#include "SDKs/EATech/include/rw/math/vpu/detail/quaternion_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "rw/math/fpu/trig.h"
#include "rw/math/fpu/constants.h"

namespace rw
{
namespace math
{
namespace vpu
{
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
