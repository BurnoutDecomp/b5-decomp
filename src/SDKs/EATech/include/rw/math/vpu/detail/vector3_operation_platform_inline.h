#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/vector3_operation_platform_inline.h. DecFIGS declares the Vector3 great-circle
// interpolation at vector3_operation_platform_inline.h:12 (`extern Vector3 SLerp(Vector3, Vector3, VecFloat)`); the body is
// the SDK's own (LegacySrc rwmath 1.02.00 vpu/detail/vector3_operation_platform_inline.h:12): the cosine of the angle
// between the inputs is compared with the cosine of VECTOR_MIN_SLERP_ANGLE, a nearer pair is a NLerp, and otherwise the two
// inputs are weighted by sin((1 - t) theta) / sin(theta) and sin(t theta) / sin(theta). It names VECTOR_MIN_SLERP_ANGLE,
// one of the 13 rwmath constants ARTIST's units hold (the run at 0x820DE388).
// Included at the end of rw/math/vpu/types.h, once every vector type, Cos / ACos / Sin and GetVecFloat_One() exist.

#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "rw/math/fpu/constants.h"

namespace rw
{
namespace math
{
namespace vpu
{
    // ARTIST expands each of the seven calls in SafeSLerp (0x82217270) and holds no copy of this function.
    __forceinline Vector3 SLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t)
    {
        VecFloat dp = Dot(v0, v1);

        if (dp > Cos(VecFloat(::rw::math::fpu::VECTOR_MIN_SLERP_ANGLE)))
        {
            return NLerp(v0, v1, t);
        }

        VecFloat theta = ACos(dp);

        Vector3 a, b;
        a = Mult(v0, Sin((GetVecFloat_One() - t) * theta) / Sin(theta));
        b = Mult(v1, Sin(t * theta) / Sin(theta));
        return Add(a, b);
    }
}
}
}
