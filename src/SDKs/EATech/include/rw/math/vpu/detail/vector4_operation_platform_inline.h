#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/vector4_operation_platform_inline.h: the Vector4 great-circle interpolation, the
// same body as the Vector3 one (LegacySrc rwmath 1.02.00 vpu/detail/vector4_operation_platform_inline.h:12) over four
// lanes: VECTOR_MIN_SLERP_ANGLE gates the NLerp, the arc weights are sin((1 - t) theta) / sin(theta) and
// sin(t theta) / sin(theta). Included at the end of rw/math/vpu/types.h (see vector3_operation_platform_inline.h).

#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "rw/math/fpu/constants.h"

namespace rw
{
namespace math
{
namespace vpu
{
    inline Vector4 SLerp(Vector4::InParam v0, Vector4::InParam v1, VecFloat::InParam t)
    {
        VecFloat dp = Dot(v0, v1);

        if (dp > Cos(VecFloat(::rw::math::fpu::VECTOR_MIN_SLERP_ANGLE)))
        {
            return NLerp(v0, v1, t);
        }

        VecFloat theta = ACos(dp);

        Vector4 a, b;
        a = Mult(v0, Sin((GetVecFloat_One() - t) * theta) / Sin(theta));
        b = Mult(v1, Sin(t * theta) / Sin(theta));
        return Add(a, b);
    }
}
}
}
