#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/vec_float_operation_platform_inline.h: the platform
// bodies of the VecFloat arithmetic (DecFIGS DWARF: Add(VecFloat, VecFloat) :517,
// Subtract(VecFloat, VecFloat) :662, Mult(VecFloat, VecFloat) :807). Each is one VMX
// operation on the broadcast registers; the Xenon forms are read from ARTIST's inlined
// copies (see the callers named at each body).

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"

namespace rw
{
namespace math
{
namespace vpu
{
    inline VecFloat Add(VecFloat::InParam a, VecFloat::InParam b)
    {
        VectorIntrinsic ret;
        ret = __vaddfp(a.mV, b.mV);
        return VecFloat(ret);
    }

    // ARTIST 0x82771684 (Lerp in AIAggression::GetMaxOvertakeSpeed): vsubfp b, a.
    inline VecFloat Subtract(VecFloat::InParam a, VecFloat::InParam b)
    {
        VectorIntrinsic ret;
        ret = __vsubfp(a.mV, b.mV);
        return VecFloat(ret);
    }

    // DWARF _compile/CgsNetworkUnity.cpp:2778 `Subtract(const float &, const float &)` (called by IsSimilar(const float &,
    // const float &, VecFloat)): the difference is formed in the float registers and widened to a VecFloat.
    inline VecFloat Subtract(const float& lfA, const float& lfB)
    {
        return VecFloat(lfA - lfB);
    }

    // rwmath 1.02.00 vec_float_operation_platform_inline.h:688 `Subtract(VecFloat, const float&)`: the float operand is
    // splatted into a vector and subtracted with vsubfp. The Xenon splat is the one operator-(VecFloat, const float&)
    // uses (the PS3 union fill `u.scalarFloat[0..3] = b`): `{ b }` stored with three zero words, lvx128, vspltw 0.
    // ARTIST BehaviourGyroCam::SetWorldSpaceNormalizedVectorFromCar 0x822067D0 (IsSimilar(MagnitudeSquared, 1.0f)):
    // stfs 0x82206840, stw 0 x3 0x8220684C..0x82206858, lvx128 0x8220687C, vspltw 0x82206884, vsubfp 0x82206888.
    inline VecFloat Subtract(VecFloat::InParam a, const float& b)
    {
        VectorIntrinsic bVec;
        { VectorIntrinsic u = { b }; bVec = __vspltw(u, 0); };
        VectorIntrinsic ret;
        ret = __vsubfp(a.mV, bVec);
        return VecFloat(ret);
    }

    // DWARF _compile/CgsGraphicsUnity.cpp:707 `Subtract(VecFloatRefIndex, const float &)`: the referenced lane broadcast (aVF, through
    // permConstant), the float splatted (bVec), then vsubfp. ARTIST Camera::GetViewProjectionMatrixModified 0x827EC8A8..0x827EC8E8.
    inline VecFloat Subtract(VecFloatRefIndex::InParam a, const float& b)
    {
        VectorIntrinsic ret;
        VectorIntrinsic aVF;
        VectorIntrinsic bVec;
        { VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(a.mIndex))), 0); aVF = __vperm(a.mV, a.mV, permConstant); }
        { VectorIntrinsic u = { b }; bVec = __vspltw(u, 0); }
        ret = __vsubfp(aVF, bVec);
        return VecFloat(ret);
    }

    inline VecFloat Mult(VecFloat::InParam a, VecFloat::InParam b)
    {
        VectorIntrinsic ret;
        ret = __vmulfp(a.mV, b.mV);
        return VecFloat(ret);
    }

    // DWARF `Mult(VecFloat, const float &)`: the float operand is splatted as in Subtract(VecFloat, const float&) above.
    // ARTIST 0x82C5CA28 (DegToRad of a file constant): stfs 0x82C5CA3C, stw 0 x3 0x82C5CA4C..0x82C5CA54,
    // lvx128 0x82C5CA64, vspltw 0x82C5CA6C, vmulfp128 0x82C5CA74.
    inline VecFloat Mult(VecFloat::InParam a, const float& b)
    {
        VectorIntrinsic ret;
        { VectorIntrinsic floatVec; { VectorIntrinsic u = { b }; floatVec = __vspltw(u, 0); } ret = __vmulfp(a.mV, floatVec); }
        return VecFloat(ret);
    }
}
}
}
