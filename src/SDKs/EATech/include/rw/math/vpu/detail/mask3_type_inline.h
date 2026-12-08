#pragma once

#include "SDKs/EATech/include/rw/math/vpu/mask3.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"

namespace rw { namespace math { namespace vpu {
// DecFIGS mask3_type_inline.h:21 / :38.
inline Mask3::Mask3() {}
inline Mask3::Mask3(VectorIntrinsicInParam value) : mV(value) {}

// DecFIGS :71 / :78 / :85 (local `result`): one lane splatted across the register. ARTIST
// AxisAlignedBox::ContainsPoint 0x828AA398 (vspltw 0 / 1 / 2 of each mask, 0x828AA3BC..0x828AA3D4).
inline MaskScalar Mask3::GetX() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 0);
    return MaskScalar(result);
}
inline MaskScalar Mask3::GetY() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 1);
    return MaskScalar(result);
}
inline MaskScalar Mask3::GetZ() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 2);
    return MaskScalar(result);
}

// DecFIGS :92 / :97 / :102. The PS3 body builds a vperm control (`permuteControl`); the Xenon body is the
// lane insert, as Vector3's lane stores are (_asmSwizzleStore): vrlimi128 mask 8 >> DEST, rotate
// (SRC - DEST) & 3 with SRC = x. ARTIST AxisAlignedBox::ContainsPoint 0x828AA398: vrlimi128 8,0 (x),
// 4,3 (y), 2,2 (z) at 0x828AA3E4 / 0x828AA3E8 / 0x828AA3F0.
inline void Mask3::SetX(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 8, 0); }
inline void Mask3::SetY(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 4, 3); }
inline void Mask3::SetZ(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 2, 2); }

// DecFIGS mask3.h:55 / :56, the Mask4 / MaskScalar bodies (all ones / all zeros: vspltisw -1 / 0).
inline void Mask3::SetTrue() { mV = __vspltisw(-1); }
inline void Mask3::SetFalse() { mV = __vspltisw(0); }
}}}
