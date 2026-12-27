#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/<platform>/scalar_operation_platform_inline.h: the float
// specialisations of Min/Max (DecFIGS DWARF :18/:27, `float Min<float>(const float&,
// const float&)`). The PPU form is `test = a - b; fsel test, b, a` (Min) / `fsel test, a, b`
// (Max); the Xenon body is the same select through the XDK __fsel intrinsic, with the difference passed
// straight to it as in rw/math/fpu/scalar_operation.h: ARTIST loads a by-reference operand once
// (CrashPlayManager::OnHitOverheadSign 0x822A8058, one lfs for the fneg and the fsel 0x822A806C).

#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
// The platform scalar header brings in the VecFloat operator set.
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"
#include "rw/math/fpu/constants.h"   // rw::math::fpu::EPSILON (IsZero's default tolerance)
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::SMALL_FLOAT (IsSimilar's default tolerance)
#include <ppcintrinsics.h>

namespace rw
{
namespace math
{
namespace vpu
{
    template <>
    inline float Min<float>(const float& a, const float& b)
    {
        return static_cast<float>(__fsel(a - b, b, a));
    }

    template <>
    inline float Max<float>(const float& a, const float& b)
    {
        return static_cast<float>(__fsel(a - b, a, b));
    }

    // rwmath 1.02.00 :56 (one `fabs`); the Xenon body is the XDK's __fabs (ppcintrinsics.h), the
    // `fabs` ARTIST inlines for DecFIGS's Abs<float> in RoadRageMode::UpdateMaxActiveCars
    // (0x82315F3C).
    template <>
    inline float Abs<float>(const float& a)
    {
        return static_cast<float>(__fabs(a));
    }

    // rwmath 1.02.00 ps3/ppu/scalar_operation_platform_inline.h:88 (DecFIGS Engine::Update lists Sgn): +1 / 0 / -1 through two
    // selects, negOne = zero - one. ARTIST Engine::Update 0x825CD2D0..0x825CD2DC (vcmpgtfp / vcmpgefp against zero, vsel(zero,
    // one), vsel(zero - one, ...)) and 0x825CD408..0x825CD414.
    inline VecFloat Sgn(VecFloat::InParam a)
    {
        VectorIntrinsic zero = __vspltisw(0);
        VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
        VectorIntrinsic negOne = __vsubfp(zero, one);

        VectorIntrinsic greaterThanZeroMask = __vcmpgtfp(a.mV, zero);
        VectorIntrinsic result0 = __vsel(zero, one, greaterThanZeroMask);
        VectorIntrinsic greaterEqualThanZeroMask = __vcmpgefp(a.mV, zero);
        return VecFloat(__vsel(negOne, result0, greaterEqualThanZeroMask));
    }

    // DecFIGS vpu/detail/ps3/ppu/scalar_operation_platform_inline.h: IsZero(VecFloat, VecFloat tolerance = VecFloat(EPSILON)),
    // true when |a| is not above the tolerance in the broadcast lane. The sign bit is cleared with Abs (vspltisw -1, vslw,
    // vandc), the lanes are compared (vcmpgtfp) and the four compare words are packed into one word by a vperm whose
    // control {0x0004080C x4} and result share ONE 16-byte stack slot, read back as a signed int and tested against zero
    // (stw x4, lvx128, vperm, stvx128, lwz, cmpwi): ARTIST Engine::GetMaxWheelAngularVelocity 0x825BFDB0..0x825BFE30,
    // whose assert tests !IsZero(gearRatio * differential) against stru_8208F620 (2^-23 == EPSILON).
    inline bool IsZero(VecFloat::InParam a, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::EPSILON))
    {
        const VectorIntrinsic lCompare = __vcmpgtfp(Abs(a).mV, tolerance.mV);
        // The packed register is read back in place, by its own address: ARTIST Box::Set 0x825E6B0C / 0x825E6B7C gives each of its two results a slot
        // of its own (0x80(r1), 0x90(r1)), apart from the pattern's 0x70(r1), and tests them only when they are printed (0x825E6C44, 0x825E6C94).
        // The control pattern and the packed result are two objects: ARTIST CgsNetwork::Message::GetAnglesFromVector reuses
        // ONE 16-byte slot (0x60(r1)) for the pattern (0x82881A00..0x82881A18), the Magnitude's float conversion (stvx 0x82881A48,
        // lfs 0x82881A50) and this result (0x82881A78, lwz 0x82881A7C), which the XDK pools only across separate objects
        // with disjoint lifetimes, never inside a single array that stays live from the pattern's stores to the read-back.
        __declspec(align(16)) int lacBuffer[4] = { 0x0004080C, 0x0004080C, 0x0004080C, 0x0004080C };
        const VectorIntrinsic lPacked = __vperm(lCompare, lCompare, __lvx(lacBuffer, 0));
        return *reinterpret_cast<const int*>(&lPacked) == 0;
    }

    // DecFIGS vpu/detail/ps3/ppu/scalar_operation_platform_inline.h:14, :17, :20 `IsZero<INDEX>(VecFloatRef<INDEX>, VecFloat)`: the
    // tolerance is built before the lane is read (ARTIST LionBlendRenderer::RenderQuads 0x82282C08 / 0x82282C30).
    template<VectorAxis INDEX>
    inline bool IsZero(VecFloatRef<INDEX> a, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::EPSILON))
    {
        return IsZero(VecFloat(a), tolerance);
    }

    // DecFIGS vpu/detail/ps3/ppu/scalar_operation_platform_inline.h:203 `IsSimilar(const float &, const float &, VecFloat)`, which
    // DWARF _compile/CgsNetworkUnity.cpp:2771 lists beside Subtract(const float &, const float &) and IsZero(VecFloat, VecFloat):
    // |a - b| is not above the tolerance. ARTIST CgsNetwork::Message::GetAnglesFromVector 0x82881A50..0x82881A84: the float
    // difference (a - 0.0f folds away) is stored to a stack temporary, loaded back through lvewx / vspltw (VecFloat(const
    // float&)), then vandc / vcmpgtfp / vperm as IsZero does.
    inline bool IsSimilar(const float& lfA, const float& lfB, VecFloat::InParam tolerance)
    {
        return IsZero(Subtract(lfA, lfB), tolerance);
    }

    // DecFIGS vpu/detail/ps3/ppu/scalar_operation_platform_inline.h:23 `IsSimilar(VecFloat, VecFloat, VecFloat)`: |a - b| is not above
    // the tolerance, the default being rwmath's SMALL_FLOAT (1/65536, ARTIST 0x820D16CC = 0x37800000, loaded by lvewx / vspltw in
    // Camera::GetViewProjectionMatrixModified 0x827EC8A0). The body is IsZero over the VecFloat difference: ARTIST 0x827EC8D8..0x827EC910
    // runs vperm (the element splat), vsubfp, vandc, vcmpgtfp, vperm, stvx128, lwz, cmpwi.
    inline bool IsSimilar(VecFloat::InParam a, VecFloat::InParam b, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::SMALL_FLOAT))
    {
        return IsZero(a - b, tolerance);
    }

    // DWARF _compile/BrnTrafficUnity2.cpp:2078 `IsSimilar<VectorAxisW>(VecFloatRef<VectorAxisW>, VecFloat, VecFloat)`: the lane is read
    // after the tolerance and the second value were built (ARTIST DebugComponent::DrawAxle 0x8275BD00..0x8275BD1C).
    template<VectorAxis INDEX>
    inline bool IsSimilar(VecFloatRef<INDEX> a, VecFloat::InParam b, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::SMALL_FLOAT))
    {
        return IsZero(VecFloat(a) - b, tolerance);
    }

    // DWARF _compile/CgsGraphicsUnity.cpp:703 `IsSimilar(VecFloatRefIndex, const float &, VecFloat)`: the element minus the float,
    // then IsZero. ARTIST Camera::GetViewProjectionMatrixModified 0x827EC8A8..0x827EC910, once per assert.
    inline bool IsSimilar(VecFloatRefIndex::InParam a, const float& b, VecFloat::InParam epsilon = VecFloat(::rw::math::fpu::SMALL_FLOAT))
    {
        return IsZero(Subtract(a, b), epsilon);
    }

    // rwmath 1.02.00 vpu/scalar.h:108 / ps3/ppu/scalar_operation_platform_inline.h:137 `IsSimilar(VecFloat, const float&,
    // VecFloat)`: IsZero(Subtract(a, b), epsilon). ARTIST BehaviourGyroCam::SetWorldSpaceNormalizedVectorFromCar
    // 0x822067D0 asserts IsSimilar(MagnitudeSquared(v), 1.0f) (BrnBehaviourGyroCam.h:287): the 1.0f is splatted by
    // Subtract(VecFloat, const float&) (stfs, three zero words, lvx128 / vspltw, 0x82206840..0x82206884), the
    // SMALL_FLOAT default (0x82001740) by lvewx / vspltw, then vsubfp, vandc, vcmpgtfp, vperm, stvx128, lwz, cmpwi
    // (0x82206888..0x822068A8) with the magnitude kept in its register.
    inline bool IsSimilar(VecFloat::InParam a, const float& b, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::SMALL_FLOAT))
    {
        return IsZero(Subtract(a, b), tolerance);
    }
}
}
}
