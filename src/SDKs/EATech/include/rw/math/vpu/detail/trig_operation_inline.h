#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/trig_operation_inline.h (LegacySrc ps3/ppu/trig_operation_inline.h:48 returns
// VecFloat(acosf4(a.mV)); DecFIGS trig_operation_inline.h:48 declares ACos(VecFloat)). The Xenon platform maths
// function for the same four-lane arc cosine is the XDK's XMVectorACos: ARTIST BehaviourFailsafe::Update clamps the
// dot product with vmaxfp128 / vminfp128 into v1 and branches `bl XMVectorACos` (0x821F0980) with no float round trip,
// then keeps the VecFloat result in a vector register (vmr128 at 0x822297F4, negated by vxor128 at 0x82229814).
// The SDK declares the operation always_inline.

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"
#include "rw/math/fpu/constants.h"   // rw::math::fpu::PI / HALF_PI (the quadrant corrections)

// The XDK's own function (xboxmath.h:1872, `XMVECTOR XMVectorACos(XMVECTOR V)`, XMVECTOR == __vector4). <xboxmath.h>
// itself needs <xtl.h> ahead of it (UINT), which this header, reached from every rwmath includer, must not pull in
// (DECISIONS D11); declaring the function is the same declaration the XDK header makes.
__vector4 XMVectorACos(__vector4 V);
__vector4 XMVectorCos(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorCos(XMVECTOR V)`
__vector4 XMVectorSin(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorSin(XMVECTOR V)`
__vector4 XMVectorTan(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorTan(XMVECTOR V)` (ARTIST 0x821F0788)
__vector4 XMVectorATan(__vector4 V);  // xboxmath.h, `XMVECTOR XMVectorATan(XMVECTOR V)` (ARTIST 0x821F0A70)
__vector4 XMVectorASin(__vector4 V);  // xboxmath.h, `XMVECTOR XMVectorASin(XMVECTOR V)` (ARTIST 0x821F08B0)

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

    // DWARF rw::math::vpu::ASin(VecFloat) (TakedownManager::UpdatePlayerResetStatus's call list), a header-inline wrapper
    // like ACos: ARTIST reaches XMVectorASin (0x821F08B0, the XDK's own function) at 0x82388C00 straight from the vector
    // register and keeps no out-of-line ASin.
    __forceinline VecFloat ASin(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorASin(a.mV));
    }

    __forceinline VecFloat Cos(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorCos(a.mV));
    }

    __forceinline VecFloat Sin(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorSin(a.mV));
    }

    // DecFIGS trig_operation_inline.h:38 `Tan(VecFloat)` and :53 `ATan(VecFloat)`: the XDK's XMVectorTan (0x821F0788) and
    // XMVectorATan (0x821F0A70) applied to the vector register. ARTIST CgsGraphics::Camera::SetFovHorizontal 0x821F13B0
    // calls them with no float round trip (vspltw to v1, `bl 0x821F0788` at 0x821F13F4 / 0x821F1470, `bl 0x821F0A70` at
    // 0x821F1484) and keeps the results in vector registers.
    __forceinline VecFloat Tan(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorTan(a.mV));
    }

    // DecFIGS trig_operation_inline.h:53 ATan(VecFloat), a header-inline wrapper like ACos above (always_inline in the SDK;
    // ARTIST keeps no out-of-line copy: 0x821F1484 reaches XMVectorATan straight from the vector register).
    __forceinline VecFloat ATan(VecFloat::InParam a)
    {
        return VecFloat(::XMVectorATan(a.mV));
    }

    // DecFIGS vpu/detail/ps3/ppu/trig_operation_inline.h:58 `extern VecFloat ATan2(VecFloat, VecFloat)`: the four-lane
    // arc tangent of a / b with the quadrant of b, built from vector operations around the platform arc tangent. ARTIST
    // inlines it (EffectsDebugComponent::OnJunkyardEffectIndexChange 0x8227F37C..0x8227F3D0, the network angle encoder
    // 0x82881748..0x828817E4): one reciprocal estimate with a single Newton step (vrefp, vnmsubfp, vmaddfp), the ratio
    // a * (1 / b) + 0, `bl XMVectorATan` (0x821F0A70), the sign bit of a (vspltisw -1 shifted by itself, vand) or-ed
    // into pi and half pi (read from the rwmath constant table), then two selects: b < 0 takes the angle plus the
    // signed pi, b == 0 takes the signed half pi.
    __forceinline VecFloat ATan2(VecFloat::InParam a, VecFloat::InParam b)
    {
        VectorIntrinsic result;
        {
            const VectorIntrinsic halfPiLane = { ::rw::math::fpu::HALF_PI };
            const VectorIntrinsic piLane = { ::rw::math::fpu::PI };
            const VectorIntrinsic zeroVec = __vspltisw(0);
            VectorIntrinsic signBit = __vspltisw(-1);
            signBit = __vslw(signBit, signBit);
            const VectorIntrinsic a_signBit = __vand(a.mV, signBit);
            const VectorIntrinsic bNeg = __vcmpgtfp(zeroVec, b.mV);
            const VectorIntrinsic bZero = __vcmpeqfp(zeroVec, b.mV);
            const VectorIntrinsic res1 = __vor(__vspltw(halfPiLane, 0), a_signBit);
            VectorIntrinsic bRecip;
            {
                const VectorIntrinsic estimate = __vrefp(b.mV);
                const VectorIntrinsic vOne = __vcfsx(__vspltisw(1), 0);
                bRecip = __vmaddfp(estimate, __vnmsubfp(estimate, b.mV, vOne), estimate);
            }
            VectorIntrinsic res2 = ::XMVectorATan(__vmaddfp(a.mV, bRecip, zeroVec));
            const VectorIntrinsic b_signBit = __vand(a.mV, signBit);
            const VectorIntrinsic newRes = __vaddfp(__vor(__vspltw(piLane, 0), b_signBit), res2);
            res2 = __vsel(res2, newRes, bNeg);
            result = __vsel(res2, res1, bZero);
        }
        return VecFloat(result);
    }
}
}
}
