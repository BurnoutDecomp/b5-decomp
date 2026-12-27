#pragma once

#include "SDKs/EATech/include/rw/math/vpu/mask4.h"

namespace rw { namespace math { namespace vpu {
inline Mask4::Mask4() {}
inline Mask4::Mask4(VectorIntrinsicInParam value) : mV(value) {}
inline void Mask4::SetFalse() { mV = __vspltisw(0); }

// DecFIGS mask4_type_inline.h:43 (xVec..wVec :45, temp0 / temp1 :50): one row of the {all zeros, all ones} pair per
// bool, merged two by two. ARTIST BrnCrashTriangleCache::InsertTriangleIntoCache 0x8227B32C..0x8227B360 (four lvx128
// from 0x8327F240, vmrghw x/z, vmrghw y/w, vmrghw of both).
__forceinline Mask4::Mask4(bool x, bool y, bool z, bool w)
{
    VectorIntrinsic xVec, yVec, zVec, wVec;
    xVec = detail::gBooleanConstants[x ? 1 : 0];
    yVec = detail::gBooleanConstants[y ? 1 : 0];
    zVec = detail::gBooleanConstants[z ? 1 : 0];
    wVec = detail::gBooleanConstants[w ? 1 : 0];
    {
        VectorIntrinsic temp0 = __vmrghw(xVec, zVec);
        VectorIntrinsic temp1 = __vmrghw(yVec, wVec);
        mV = __vmrghw(temp0, temp1);
    }
}

// DecFIGS :73 / :80 / :87 / :94 (local `result`): one lane splatted across the register, as Mask3's. ARTIST
// BrnCrashTriangleCache::AddTriangles 0x8228D0E0 / 0x8228D128 / 0x8228D170 / 0x8228D1B8 (vspltw 0..3).
inline MaskScalar Mask4::GetX() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 0);
    return MaskScalar(result);
}
inline MaskScalar Mask4::GetY() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 1);
    return MaskScalar(result);
}
inline MaskScalar Mask4::GetZ() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 2);
    return MaskScalar(result);
}
inline MaskScalar Mask4::GetW() const
{
    VectorIntrinsic result;
    result = __vspltw(mV, 3);
    return MaskScalar(result);
}

// DWARF's Mask4::SetX / SetY / SetZ / SetW (call list of CgsGeometric::TestLinePolygonSoupDoubleSided): one lane insert each. ARTIST
// IntersectLinePolySoupTriangleDoubleSided4 0x82839A9C..0x82839AA8 (vrlimi128 with the masks 8, 4, 2, 1; the rotations 0, 3, 2, 1 bring lane x into place).
inline void Mask4::SetX(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 8, 0); }
inline void Mask4::SetY(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 4, 3); }
inline void Mask4::SetZ(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 2, 2); }
inline void Mask4::SetW(MaskScalar::InParam value) { mV = __vrlimi(mV, value.mV, 1, 1); }
}}}
