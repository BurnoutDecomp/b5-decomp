#pragma once

// rwmath 1.02.00 rw/math/vpu/constants.h: the constant generators the SDK builds in registers.
// Only the ones ARTIST shows are declared here; each body is in
// detail/constants_operation_inline.h at the SDK's own spelling.

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "rw/math/vpu/types.h"

namespace rw
{
namespace math
{
namespace vpu
{
    inline VecFloat GetVecFloat_Zero();
    inline VecFloat GetVecFloat_Half();
    inline VecFloat GetVecFloat_One();
    inline VecFloat GetVecFloat_Two();
    inline VecFloat GetVecFloat_NegativeOne();
    inline Vector4 GetVector4_Zero();
    __forceinline Matrix44 GetMatrix44_Identity();
}
}
}

#include "SDKs/EATech/include/rw/math/vpu/detail/constants_operation_inline.h"
