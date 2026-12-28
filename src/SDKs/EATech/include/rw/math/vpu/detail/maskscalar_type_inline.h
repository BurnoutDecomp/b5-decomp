#pragma once

#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"

namespace rw { namespace math { namespace vpu {
inline MaskScalar::MaskScalar() {}
inline MaskScalar::MaskScalar(VectorIntrinsicInParam value) : mV(value) {}
inline MaskScalar::MaskScalar(bool value)
{
    mV = detail::gBooleanConstants[value ? 1 : 0];   // ARTIST 0x8327F240; the bool is tested, not used as the index (0x8261F7FC..0x8261F82C)
}
inline MaskScalar::MaskScalar(unsigned int value)
{
    __declspec(align(16)) unsigned int words[4] = {value, value, value, value};
    mV = __lvx(words, 0);
}
inline bool MaskScalar::GetBool() const
{
    // ARTIST821F0D78..98: not(all four FP lanes compare equal to zero).
    bool equalToFalse;
    equalToFalse = _asmIsEqualV4(mV, __vspltisw(0));
    return !equalToFalse;
}
inline unsigned int MaskScalar::ToUInt32() const
{
    __declspec(align(16)) unsigned int words[4];
    __stvx(mV, words, 0);
    return words[0];
}
inline void MaskScalar::SetTrue() { mV = __vspltisw(-1); }
inline void MaskScalar::SetFalse() { mV = __vspltisw(0); }
}}}
