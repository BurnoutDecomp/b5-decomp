#pragma once

#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"

namespace rw { namespace math { namespace vpu {
// DecFIGS maskscalar_operation_inline.h:22/29/36; full mask bits.
inline MaskScalar Not(MaskScalar::InParam value)
{
    VectorIntrinsic result;
    result = __vnor(value.mV, value.mV);
    return MaskScalar(result);
}
inline MaskScalar And(MaskScalar::InParam a, MaskScalar::InParam b)
{
    VectorIntrinsic result;
    result = __vand(a.mV, b.mV);
    return MaskScalar(result);
}
inline MaskScalar Or(MaskScalar::InParam a, MaskScalar::InParam b)
{
    VectorIntrinsic result;
    result = __vor(a.mV, b.mV);
    return MaskScalar(result);
}
}}}
