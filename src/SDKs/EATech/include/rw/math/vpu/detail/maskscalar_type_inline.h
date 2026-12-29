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
// DecFIGS maskscalar.h `uint32_t ToUInt32() const`: the four lanes' first bytes gathered into one word by a vperm whose control
// {0x0004080C x4} is built on the stack, and the packed register read back in place, by its own address: ARTIST Box::Set
// 0x825E6B0C / 0x825E6B7C gives each of its two results a slot of its own (0x80(r1), 0x90(r1)), apart from the pattern's 0x70(r1),
// and tests them only when they are printed (0x825E6C44, 0x825E6C94). The control pattern and the packed result are two objects:
// ARTIST CgsNetwork::Message::GetAnglesFromVector reuses ONE 16-byte slot (0x60(r1)) for the pattern (0x82881A00..0x82881A18), the
// Magnitude's float conversion (stvx 0x82881A48, lfs 0x82881A50) and this result (0x82881A78, lwz 0x82881A7C), which the XDK pools
// only across separate objects with disjoint lifetimes, never inside a single array that stays live from the pattern's stores to
// the read-back.
inline unsigned int MaskScalar::ToUInt32() const
{
    __declspec(align(16)) int lacBuffer[4] = { 0x0004080C, 0x0004080C, 0x0004080C, 0x0004080C };
    const VectorIntrinsic lPacked = __vperm(mV, mV, __lvx(lacBuffer, 0));
    return *reinterpret_cast<const unsigned int*>(&lPacked);
}
inline void MaskScalar::SetTrue() { mV = __vspltisw(-1); }
inline void MaskScalar::SetFalse() { mV = __vspltisw(0); }
}}}
