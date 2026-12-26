#pragma once

#include "SDKs/EATech/include/rw/math/vpu/mask2.h"

namespace rw { namespace math { namespace vpu {
// DecFIGS mask2_type_inline.h:21.
inline Mask2::Mask2() {}
inline Mask2::Mask2(VectorIntrinsicInParam value) : mV(value) {}

// DecFIGS :43 (locals xVec / yVec, :45): the two rows of gBooleanConstants merged. ARTIST 0x825FB934..0x825FBA10.
inline Mask2::Mask2(bool x, bool y)
{
    VectorIntrinsic xVec, yVec;
    xVec = detail::gBooleanConstants[x ? 1 : 0];
    yVec = detail::gBooleanConstants[y ? 1 : 0];
    mV = __vmrghw(xVec, yVec);
}

// DecFIGS :69 / :76 (local `result`): one lane splatted across the register. ARTIST 0x825FBE3C / 0x825FBF9C.
inline MaskScalar Mask2::GetX() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 0);
    return MaskScalar(result);
}
inline MaskScalar Mask2::GetY() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 1);
    return MaskScalar(result);
}
}}}
