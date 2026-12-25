#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/trig_operation_inline.h (LegacySrc ps3/ppu/trig_operation_inline.h:48 returns
// VecFloat(acosf4(a.mV)); DecFIGS trig_operation_inline.h:48 declares ACos(VecFloat)). The Xenon platform maths
// function for the same four-lane arc cosine is the XDK's XMVectorACos: ARTIST BehaviourFailsafe::Update clamps the
// dot product with vmaxfp128 / vminfp128 into v1 and branches `bl XMVectorACos` (0x821F0980) with no float round trip,
// then keeps the VecFloat result in a vector register (vmr128 at 0x822297F4, negated by vxor128 at 0x82229814).
// The SDK declares the operation always_inline.

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"   // Mult(VecFloat, VecFloat) (DegToRad / RadToDeg)
#include "rw/math/fpu/constants.h"   // rw::math::fpu::PI / HALF_PI (the quadrant corrections), DEGREES_TO_RADIANS

// The XDK's own function (xboxmath.h:1872, `XMVECTOR XMVectorACos(XMVECTOR V)`, XMVECTOR == __vector4). <xboxmath.h>
// itself needs <xtl.h> ahead of it (UINT), which this header, reached from every rwmath includer, must not pull in
// (DECISIONS D11); declaring the function is the same declaration the XDK header makes.
__vector4 XMVectorACos(__vector4 V);
__vector4 XMVectorCos(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorCos(XMVECTOR V)`
__vector4 XMVectorSin(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorSin(XMVECTOR V)`
__vector4 XMVectorTan(__vector4 V);   // xboxmath.h, `XMVECTOR XMVectorTan(XMVECTOR V)` (ARTIST 0x821F0788)
__vector4 XMVectorATan(__vector4 V);  // xboxmath.h, `XMVECTOR XMVectorATan(XMVECTOR V)` (ARTIST 0x821F0A70)
__vector4 XMVectorASin(__vector4 V);  // xboxmath.h, `XMVECTOR XMVectorASin(XMVECTOR V)` (ARTIST 0x821F08B0)
// xboxmath.h:1860, `VOID XMVectorSinCos(XMVECTOR*, XMVECTOR*, XMVECTOR)`. The body is XMINLINE
// (xmvector.inl:3546), which xboxmath.h:52-:57 defines as __inline or __forceinline. ARTIST expands the paired routine at
// every site and keeps no out-of-line copy (DrawAngleRad 0x8281D678, DrawCircle 0x8281DB18, DrawCylinder 0x8281EC60, DrawCapsule
// 0x8281F484, Draw2DLineAtAngle 0x8282B358, CameraRig::Construct 0x8220B0E8), while XMVectorSin / Cos / Tan stay calls.
// A source that reaches SinCos includes <xboxmath.h>.
__forceinline void XMVectorSinCos(__vector4* pSin, __vector4* pCos, __vector4 V);

namespace rw
{
namespace math
{
namespace vpu
{
    // rwmath 1.02.00 vpu/detail/ps3/ppu/trig_operation_inline.h:18 / :23 (LegacySrc; the :18 / :23 declarations are
    // rw::math::vpu::DegToRad / RadToDeg, `Mult(angle, DEGREES_TO_RADIANS)` / `Mult(angle, RADIANS_TO_DEGREES)`, always_inline
    // in trig_operation_inline.h's own declarations). Non-template bodies that name the two constants: every unit that
    // parses rwmath emits DEGREES_TO_RADIANS and RADIANS_TO_DEGREES for them (ARTIST's 13-word run, e.g. 0x820DE388).
    __forceinline VecFloat DegToRad(VecFloat::InParam angle_degrees)   // always_inline in the SDK (DecFIGS trig_operation_inline.h:20-:85 and LegacySrc trig.h declare these always_inline)
    {
        return Mult(angle_degrees, ::rw::math::fpu::DEGREES_TO_RADIANS);
    }

    __forceinline VecFloat RadToDeg(VecFloat::InParam angle_radians)   // always_inline in the SDK (DecFIGS trig_operation_inline.h:20-:85 and LegacySrc trig.h declare these always_inline)
    {
        return Mult(angle_radians, ::rw::math::fpu::RADIANS_TO_DEGREES);
    }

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

    // DecFIGS trig_operation_inline.h:85 `extern void SinCos(VecFloat, VecFloat &, VecFloat &)` (the PS3 text is sincosf4 into
    // the two outputs): the XDK's own paired routine on the vector register, XMVectorSinCos (xboxmath.h:1860), which
    // ARTIST's callers expand inline (CameraRig::Construct 0x8220B0E8, Matrix44Affine SLerp 0x82216BB8). The two results are
    // vector registers first and VecFloats after: with the VecFloat outputs passed by pointer the XDK evaluates the cosine
    // tables first, where ARTIST's DrawCircle loads the sine tables first (0x82000BD0 / 0x82000BE0 at 0x8281DB4C / 0x8281DB68).
    // DWARF describes the PS3 body only (a, s_out, c_out, no locals), so the two registers' names are not attested.
    __forceinline void SinCos(VecFloat::InParam a, VecFloat& s_out, VecFloat& c_out)   // always_inline in the SDK (DecFIGS trig_operation_inline.h:20-:85 and LegacySrc trig.h declare these always_inline)
    {
        VectorIntrinsic s, c;
        ::XMVectorSinCos(&s, &c, a.GetVector());
        s_out = VecFloat(s);
        c_out = VecFloat(c);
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
