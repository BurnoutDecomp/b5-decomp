#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/trig_operation_inline.h (LegacySrc ps3/ppu/trig_operation_inline.h:48 returns
// VecFloat(acosf4(a.mV)); DecFIGS trig_operation_inline.h:48 declares ACos(VecFloat)). The Xenon platform maths
// function for the same four-lane arc cosine is the XDK's XMVectorACos: ARTIST BehaviourFailsafe::Update clamps the
// dot product with vmaxfp128 / vminfp128 into v1 and branches `bl XMVectorACos` (0x821F0980) with no float round trip,
// then keeps the VecFloat result in a vector register (vmr128 at 0x822297F4, negated by vxor128 at 0x82229814).
// The SDK declares the operation always_inline.

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"

// The XDK's own function (xboxmath.h:1872, `XMVECTOR XMVectorACos(XMVECTOR V)`, XMVECTOR == __vector4). <xboxmath.h>
// itself needs <xtl.h> ahead of it (UINT), which this header, reached from every rwmath includer, must not pull in
// (DECISIONS D11); declaring the function is the same declaration the XDK header makes.
__vector4 XMVectorACos(__vector4 V);
__vector4 XMVectorCos(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorCos(XMVECTOR V)`
__vector4 XMVectorSin(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorSin(XMVECTOR V)`

namespace rw
{
namespace math
{
namespace vpu
{
    __forceinline VecFloat ACos(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorACos(a.mV));
    }

    __forceinline VecFloat Cos(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorCos(a.mV));
    }

    __forceinline VecFloat Sin(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorSin(a.mV));
    }
}
}
}
