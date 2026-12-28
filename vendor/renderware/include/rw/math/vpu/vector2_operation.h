#pragma once

// Canonical RenderWare SDK home for the rw::math::vpu Vector2 operation vocabulary
// (EARenderWare rwmath 1.02.00, rw/math/vpu/vector2_operation.h -- sibling to
// vector3_operation.h and types.h).
//
// PROVENANCE (2026-08-02, final-camera wave). Added because
// BehaviourGameplayExternal::UpdateLooking takes TWO 2-lane dot products against constant
// axes, and the DecFIGS DWARF charges both of them to the SDK's own
// `rw/math/vpu/detail/vector2_operation_inline.h:108` -- i.e. they are calls into this
// header, not open-coded arithmetic in the behaviour. The X360 emits each as
//   vmulfp128 v13, <lookDir>, <axis>      ; lane-wise product
//   vspltw    v10, v13, 1                 ; broadcast lane y
//   vspltw    v13, v13, 0                 ; broadcast lane x
//   vaddfp    v0,  v13, v10               ; x + y   (the w/z lanes are never read)
// -- X360 @0x82225CC0..0x82225CD0 and @0x82225DC8..0x82225DDC, the same four-instruction
// shape twice. The z/w lanes of the SDK's Vector2 are padding (types.h keeps all four so
// the 16-byte register layout matches the console); Dot therefore reads x and y ONLY, which
// is what the two `vspltw`s attest.
//
// DecFIGS vector2_operation_inline.h:143/173 declares by-value Vector2 inputs
// and a broadcast VecFloat result; X360 performs these operations in VMX.
//
// gen-tool note: tools/renderware/generate_headers.py never touches rw/math/vpu/, so this
// hand-maintained header is immune to regeneration (same as types.h / vector3_operation.h).

#include "rw/math/vpu/types.h"    // rw::math::vpu::Vector2
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "SDKs/EATech/include/rw/math/vpu/mask2.h"


namespace rw
{
namespace math
{
namespace vpu
{
    // SDK Dot(Vector2, Vector2) -- detail/vector2_operation_inline.h:108. x and y lanes only.
    // DWARF locals ret (:107), product, x_product and y_product (:108).
    inline VecFloat Dot(Vector2::InParam a, Vector2::InParam b)
    {
        VectorIntrinsic ret;
        {
            VectorIntrinsic product, x_product, y_product;
            product = __vmulfp(a.mV, b.mV);
            x_product = __vspltw(product, 0);
            y_product = __vspltw(product, 1);
            ret = __vaddfp(x_product, y_product);
        }
        return VecFloat(ret);
    }

    // DecFIGS vector2_operation_inline.h:112 `VecFloat Cross(Vector2, Vector2)`, locals :114. ARTIST inlines it in
    // TrafficEntityModule::Avoidance_CalculateDistancePosVelToOrigin (0x82708DD0..0x82708E00).
    inline VecFloat Cross(Vector2 a, Vector2 b)
    {
        const VectorIntrinsic a_x = __vspltw(a.mV, 0);
        const VectorIntrinsic a_y = __vspltw(a.mV, 1);
        const VectorIntrinsic b_x = __vspltw(b.mV, 0);
        const VectorIntrinsic b_y = __vspltw(b.mV, 1);
        const VectorIntrinsic prod1 = __vmulfp(a_x, b_y);
        const VectorIntrinsic prod2 = __vmulfp(a_y, b_x);
        return VecFloat(__vsubfp(prod1, prod2));
    }

    // ADDITIVE GROW 2026-08-27 (main-map slice): the TWO-lane Magnitude, under its SDK
    // name (sibling of the Vector4 full-4 Magnitude in vector4_operation.h). The X360
    // inlines it as
    //   vmulfp128 v0, v, v          ; lane-wise square
    //   vspltw    v13, v0, 1        ; broadcast lane y
    //   vspltw    v0,  v0, 0        ; broadcast lane x
    //   vaddfp    v0,  v0, v13      ; x^2 + y^2   (z/w lanes never read)
    //   vrsqrtefp + 2x Newton-Raphson, * dot      ; == sqrt(dot)
    //   vsel <0 guard>                            ; sqrt(0) == 0 exactly
    // -- MainMapComponent::SnapToLocation @0x8245ECC4..0x8245ED0C (the console's own
    // assert text names it: "RwMathVPU::Magnitude(mv2DesiredCentre) < 1000000.0f") and
    // twice more in MainMapComponent::ApplyZoom @0x8245EFF0 / @0x8245F25C. Scalar
    // result is a broadcast VecFloat; the VMX zero-dot select remains explicit.
    // DecFIGS vector2_operation_inline.h:168 / :169 give the locals and their scopes (Vector3's form with the two-lane dot): the second
    // estimate copies the dot product, ARTIST HardNoGoMap::SectionLength 0x82777F20..0x82777FE0.
    inline VecFloat Magnitude(Vector2::InParam v)
    {
        VectorIntrinsic ret;
        {
            VectorIntrinsic dotproduct;
            {
                VectorIntrinsic product, x_product, y_product;
                product = __vmulfp(v.mV, v.mV);
                x_product = __vspltw(product, 0);
                y_product = __vspltw(product, 1);
                dotproduct = __vaddfp(x_product, y_product);
            }
            {
                // The mask is vcmpeqfp(zero, dotproduct), unlike Normalize's (dot, zero); ARTIST keeps that operand
                // order, e.g. RaceCarEntityModuleDebugComponent::Update 0x822D5680 `vcmpeqfp v12, v12(zero), v0`.
                const VectorIntrinsic zero = __vspltisw(0);
                VectorIntrinsic isZeroMask;
                isZeroMask = __vcmpeqfp(zero, dotproduct);
                VectorIntrinsic recipSqrt;
                {
                    VectorIntrinsic secondEstimate;
                    VectorIntrinsic vZero, vOne, vHalf;
                    {
                        VectorIntrinsic estimate;
                        VectorIntrinsic vZero, vOne, vHalf;
                        estimate = __vrsqrtefp(dotproduct);
                        vZero = __vspltisw(0);
                        vOne = __vcfsx(__vspltisw(1), 0);
                        vHalf = __vcfsx(__vspltisw(1), 1);
                        secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
                    }
                    vZero = __vspltisw(0);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    vHalf = __vcfsx(__vspltisw(1), 1);
                    recipSqrt = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
                }
                VectorIntrinsic result;
                result = __vmulfp(dotproduct, recipSqrt);
                ret = __vsel(result, zero, isZeroMask);
            }
        }
        return VecFloat(ret);
    }

    // rwmath detail/vector2_operation_inline.h (DecFIGS DWARF: operator+ :700, operator- :695,
    // += :671, *= :344, * :372/:379, MagnitudeSquared :173). One VMX op per register, all four
    // lanes carried (z/w are padding).
    inline Vector2 operator + (Vector2::InParam a, Vector2::InParam b) { return Vector2(__vaddfp(a.mV, b.mV)); }
    inline Vector2 operator - (Vector2::InParam a, Vector2::InParam b) { return Vector2(__vsubfp(a.mV, b.mV)); }
    // DecFIGS vector2_operation_inline.h:664 (locals result :666, signMask :667): the sign bit of every lane, as Vector3's.
    // ARTIST LineTestSectionHNG 0x8277A788 / 0x8277A794 (vslw128, vxor).
    __forceinline Vector2 operator - (Vector2::InParam v)
    {
        VectorIntrinsic result;
        { VectorIntrinsic signMask; signMask = __vspltisw(-1); signMask = __vslw(signMask, signMask); result = __vxor(v.mV, signMask); }
        return Vector2(result);
    }
    inline Vector2& operator += (Vector2& v, Vector2::InParam b) { v.mV = __vaddfp(v.mV, b.mV); return v; }
    inline Vector2& operator -= (Vector2& v, Vector2::InParam b) { v.mV = __vsubfp(v.mV, b.mV); return v; }
    inline Vector2 operator * (Vector2::InParam v, VecFloat::InParam s)
    {
        VectorIntrinsic ret;
        ret = __vmulfp(v.mV, s.mV);
        return Vector2(ret);
    }
    // The lane-wise product: ARTIST EffectsModule::BurstAreaEmitParticles 0x82292534 (vmulfp128 of the pair with itself).
    inline Vector2 operator * (Vector2::InParam a, Vector2::InParam b)
    {
        VectorIntrinsic ret;
        ret = __vmulfp(a.mV, b.mV);
        return Vector2(ret);
    }
    // DecFIGS vector2_operation_inline.h:104 / :125 / :146 / :203 `Vector2 operator*(Vector2, float)`: the scalar goes
    // through the SDK's CreateVectorFromScalar (`{ f }` with three zero words, lvx, vspltw 0), as Vector3's does. ARTIST
    // VectorFont::Construct inlined in Debug2DImmediateRender::Construct 0x8281A258 (lfs 0x82004010, stfs, three stw 0,
    // lvx128, vspltw, vmulfp128 size * scale) and Debug2DImmediateRender::DrawText 0x82823FDC..0x82824030.
    inline Vector2 operator * (Vector2::InParam v, float s)
    {
        VectorIntrinsic ret;
        ret = __vmulfp(v.mV, RW_MATH_VPU_CreateVectorFromScalar_R(s));
        return Vector2(ret);
    }
    inline Vector2 operator * (VecFloat::InParam s, Vector2::InParam v)
    {
        VectorIntrinsic ret;
        ret = __vmulfp(v.mV, s.mV);
        return Vector2(ret);
    }
    // DecFIGS vector2_operation_inline.h:441 `Vector2 operator*(float, Vector2)` (the world AI unity's own copy; AIDebugComponent::
    // DrawAISectionEdge's call list): the same scalar path. ARTIST DrawAISectionEdge 0x8277F590..0x8277F5DC.
    inline Vector2 operator * (float s, Vector2::InParam v)
    {
        VectorIntrinsic ret;
        ret = __vmulfp(v.mV, RW_MATH_VPU_CreateVectorFromScalar_R(s));
        return Vector2(ret);
    }
    inline Vector2& operator *= (Vector2& v, VecFloat::InParam s) { v.mV = __vmulfp(v.mV, s.mV); return v; }
    // DecFIGS vector2_operation_inline.h:677: lane by lane (ARTIST VehiclePhysics::HandleWheelPairFriction 0x825FBB4C).
    inline Vector2& operator *= (Vector2& v, Vector2::InParam b) { v.mV = __vmulfp(v.mV, b.mV); return v; }

    // DecFIGS vector2_operation_inline.h:299 `Vector2 Min(Vector2, Vector2)` and :306 `Vector2 Max(Vector2, Vector2)`:
    // one vminfp / vmaxfp over the whole register (the SDK declares both always_inline, as every vpu operation here).
    // ARTIST OnlineSelectRoute::CalculateZoomFactor 0x8248F398 keeps the running bounds in v127 / v126 with `vminfp128
    // v127,v127,v0` / `vmaxfp128 v126,v126,v0` (0x8248F428 / 0x8248F42C); the DWARF call list of
    // BrnOnlineSelectRoute.cpp:1985..:1991 names Max and Min.
    __forceinline Vector2 Min(Vector2::InParam a, Vector2::InParam b)
    {
        VectorIntrinsic result;
        result = __vminfp(a.mV, b.mV);
        return Vector2(result);
    }
    __forceinline Vector2 Max(Vector2::InParam a, Vector2::InParam b)
    {
        VectorIntrinsic result;
        result = __vmaxfp(a.mV, b.mV);
        return Vector2(result);
    }

    // The SDK's Abs(Vector2) (DWARF call list of RouteRequestManager::ChooseDistanceFunction), the Vector3 form's body: the larger
    // of the vector and its negation. ARTIST 0x82788D38..0x82788D40 (vslw128, vxor128, vmaxfp128).
    inline Vector2 Abs(Vector2::InParam v)
    {
        VectorIntrinsic result;
        { VectorIntrinsic signMask; signMask = __vspltisw(-1); signMask = __vslw(signMask, signMask); result = __vmaxfp(v.mV, __vxor(v.mV, signMask)); }
        return Vector2(result);
    }

    // DecFIGS vector2_operation_inline.h:422 `Vector2& operator/=(Vector2&, float)`: the scalar is broadcast through
    // the SDK's CreateVectorFromScalar (vector_intrinsic_operation.h), reciprocated by vrefp plus two Newton steps
    // (vnmsubfp / vmaddfp pairs) and multiplied in: the same Xenon expansion as Vector3's operator/=(Vector3&, float)
    // (detail/vector3_operation_inline.h) and VecFloat's. ARTIST CalculateZoomFactor 0x8248F398 divides
    // (min + max) by 2.0f this way at 0x8248F458..0x8248F4A4 (lfs / stfs / three zero stw, lvx, vspltw 0,
    // vrefp, vnmsubfp, vmaddfp, vnmsubfp, vmaddfp, vmulfp128).
    __forceinline Vector2& operator /= (Vector2& v, float s)
    {
        VectorIntrinsic result;
        const VectorIntrinsic divisor = RW_MATH_VPU_CreateVectorFromScalar_R(s);
        {
            VectorIntrinsic reciprocal;
            {
                VectorIntrinsic secondEstimate;
                {
                    VectorIntrinsic estimate, vOne;
                    estimate = __vrefp(divisor);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    secondEstimate = __vmaddfp(estimate, __vnmsubfp(estimate, divisor, vOne), estimate);
                }
                VectorIntrinsic vOne;
                vOne = __vcfsx(__vspltisw(1), 0);
                reciprocal = __vmaddfp(secondEstimate, __vnmsubfp(secondEstimate, divisor, vOne), secondEstimate);
            }
            result = __vmulfp(reciprocal, v.mV);
        }
        v.mV = result;
        return v;
    }

    // DecFIGS vector2_operation_inline.h:602 `Vector2 operator/(Vector2, VecFloat)`: the Vector3 form's body (detail/
    // vector3_operation_inline.h:620): the divisor's reciprocal by vrefp plus two Newton steps (vnmsubfp / vmaddfp pairs),
    // multiplied INTO the vector (`vmulfp v, reciprocal`, the vector first: the assigning /= above multiplies reciprocal
    // first). A float divisor reaches it through VecFloat's `const float&` constructor (`vspltw(lvlx(&v), 0)`). ARTIST
    // Zone::CalculateCentre 0x822BACE8 (lvlx splat of the point count at 0x822BAD64, vmulfp128 vA = the summed centre).
    __forceinline Vector2 operator / (Vector2::InParam v, VecFloat::InParam s)
    {
        VectorIntrinsic ret;
        {
            VectorIntrinsic reciprocal;
            {
                VectorIntrinsic secondEstimate;
                {
                    VectorIntrinsic estimate, vOne;
                    estimate = __vrefp(s.mV);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    secondEstimate = __vmaddfp(estimate, __vnmsubfp(estimate, s.mV, vOne), estimate);
                }
                VectorIntrinsic vOne;
                vOne = __vcfsx(__vspltisw(1), 0);
                reciprocal = __vmaddfp(secondEstimate, __vnmsubfp(secondEstimate, s.mV, vOne), secondEstimate);
            }
            ret = __vmulfp(v.mV, reciprocal);
        }
        return Vector2(ret);
    }

    // DecFIGS vector2_operation_inline.h:446 `Vector2 operator/(Vector2, float)`: operator/=(Vector2&, float) above into a new
    // vector (the scalar's splat, vrefp and two Newton steps, the reciprocal first in the product). ARTIST MainMapComponent::
    // ApplyZoom 0x8245EF40..0x8245EF94 (by 4.0f) and 0x8245F074..0x8245F0F0 (by 1.0f).
    __forceinline Vector2 operator / (Vector2::InParam v, float s)
    {
        VectorIntrinsic result;
        const VectorIntrinsic divisor = RW_MATH_VPU_CreateVectorFromScalar_R(s);
        {
            const VectorIntrinsic reciprocal = _asmReciprocal(divisor);
            result = __vmulfp(reciprocal, v.mV);
        }
        return Vector2(result);
    }
    // The SDK's Lerp(Vector2, Vector2, VecFloat) (DWARF call lists of HardNoGoMap::GetHNGInterpXY and ConvertInterpToPosition), the
    // Vector3 form's body: ARTIST 0x827831C8 / 0x827831D4 (vsubfp v1 - v0, vmaddfp by the splatted t, + v0).
    __forceinline Vector2 Lerp(Vector2::InParam v0, Vector2::InParam v1, VecFloat::InParam t)
    {
        VectorIntrinsic ret;
        { VectorIntrinsic temp_lerp_v; temp_lerp_v = __vsubfp(v1.mV, v0.mV); ret = __vmaddfp(temp_lerp_v, t.mV, v0.mV); }
        return Vector2(ret);
    }

    // DecFIGS vector2_operation_inline.h:204 `Vector2 Normalize(Vector2)` (the PS3 line table charges GuiCursor::
    // FindClosestSnapIndexInDirection's two normalisations to it; _compile/BrnGuiComponentUnity.cpp lists
    // rw::math::vpu::Normalize in that body). The SDK's own Vector3 / Vector4 forms are the shape (detail/
    // vector3_operation_inline.h:295 Normalize = dot, vrsqrtefp, TWO Newton steps, multiply; vector4_operation_inline.h:287):
    // here the 2-lane dot is x * x + y * y (vmulfp, vspltw 0 / 1, vaddfp: the same dot as Magnitude above), and there is NO
    // zero-length guard (Magnitude's `vsel` is absent). ARTIST GuiCursor::FindClosestSnapIndexInDirection 0x82416AD0..0x82416B34
    // (the direction) and 0x82416B58..0x82416B98 (each candidate's offset): vmulfp128, vspltw x2, vaddfp, vmr x2, vrsqrtefp,
    // vmulfp128 x2, vnmsubfp, vmaddfp, vmulfp128 x2, vnmsubfp, vmaddfp, vmulfp128. Measured exact (416/416 B).
    __forceinline Vector2 Normalize(Vector2::InParam v)
    {
        VectorIntrinsic ret;
        {
            VectorIntrinsic temp_one_over_rqrt_dot;
            {
                VectorIntrinsic dotproduct;
                {
                    VectorIntrinsic product, x_product, y_product;
                    product = __vmulfp(v.mV, v.mV);
                    x_product = __vspltw(product, 0);
                    y_product = __vspltw(product, 1);
                    dotproduct = __vaddfp(x_product, y_product);
                }
                {
                    VectorIntrinsic secondEstimate;
                    VectorIntrinsic vZero, vOne, vHalf;
                    {
                        VectorIntrinsic estimate;
                        VectorIntrinsic vZero, vOne, vHalf;
                        estimate = __vrsqrtefp(dotproduct);
                        vZero = __vspltisw(0);
                        vOne = __vcfsx(__vspltisw(1), 0);
                        vHalf = __vcfsx(__vspltisw(1), 1);
                        secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
                    }
                    vZero = __vspltisw(0);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    vHalf = __vcfsx(__vspltisw(1), 1);
                    temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
                }
            }
            ret = __vmulfp(v.mV, temp_one_over_rqrt_dot);
        }
        return Vector2(ret);
    }

    // DecFIGS vector2_operation_inline.h `bool IsSimilar(Vector2, Vector2, VecFloat)`; the tolerance is SMALL_FLOAT (0x820C3B40
    // == 2^-16, the word RacingLineGenerator::GenerateInOutVectors loads at 0x82780690).
    __forceinline bool IsSimilar(Vector2::InParam a, Vector2::InParam b,
                                 VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::SMALL_FLOAT))
    {
        return _asmIsSimilarV2(a.mV, b.mV, tolerance.mV);
    }

    // DecFIGS vector2_operation_inline.h:284 `bool IsValid(Vector2)` (PS3 line table of RacingLineGenerator::GetSimpleHermite;
    // ARTIST 0x827767F0): x, then y, each through the scalar predicate, as IsValid(Vector3) (detail/vector3_operation_inline.h).
    __forceinline bool IsValid(Vector2::InParam v)
    {
        return (IsValid(v.X()) && IsValid(v.Y()));
    }

    // DecFIGS vector2_operation_inline.h:289 `bool IsZero(Vector2, VecFloat tolerance)` (PS3 line table:
    // GuiCursor::UpdateToSnapLocations; DWARF lists IsZero and the VecFloat(EPSILON) constructor first in that body). The SDK's
    // IsZero(Vector3, VecFloat) (detail/vector3_operation_inline.h:64, DecFIGS :356) is the sibling; the Vector2 form tests the two
    // lanes through the VecFloat IsZero (detail/scalar_operation_platform_inline.h: |a| not above the tolerance), X first and Y
    // only when X is zero, each lane taken with the explicit VecFloat constructor: that spelling puts the `vslw` sign mask and the
    // lane splat in ARTIST's registers (`IsZero(v.X(), tolerance)` swaps them). The default tolerance is EPSILON (flt_8204B630
    // == 0x34000000, the word ARTIST lvewx-loads). ARTIST GuiCursor::UpdateToSnapLocations 0x8242C3EC..0x8242C49C.
    // Measured exact (788/788 B).
    __forceinline bool IsZero(Vector2::InParam v, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::EPSILON))
    {
        return IsZero(VecFloat(v.X()), tolerance) && IsZero(VecFloat(v.Y()), tolerance);
    }

    // DecFIGS vector2_operation_inline.h:417 `Vector2& operator*=(Vector2&, float)` (PS3 line table; the call list of
    // GuiCursor::UpdateToSnapLocations pairs it with operator-=): the scalar goes through the SDK's CreateVectorFromScalar
    // ({ f, 0, 0, 0 } by stfs + three zero words, lvx128, vspltw 0), exactly as operator*(Vector2, float) and operator/=(Vector2&,
    // float) above (DecFIGS :104 / :125 / :146 / :203 and :422); the existing operator*=(Vector2&, VecFloat) is the broadcast form.
    // ARTIST UpdateToSnapLocations 0x8242C5A8..0x8242C5F8 (fdivs, stfs 0x50(r1), stw x3, lvx128, vspltw, vmulfp128, vsubfp).
    __forceinline Vector2& operator *= (Vector2& v, float s)
    {
        v.mV = __vmulfp(v.mV, RW_MATH_VPU_CreateVectorFromScalar_R(s));
        return v;
    }

    // vector2_operation_inline.h:678/683: the x/y compare (_asmIsEqualV2); ARTIST
    // CrashNavMapIcon::SetPosition 0x827DD568 inlines the != form.
    inline bool operator == (Vector2::InParam a, Vector2::InParam b) { return _asmIsEqualV2(a.mV, b.mV); }
    inline bool operator != (Vector2::InParam a, Vector2::InParam b) { return !_asmIsEqualV2(a.mV, b.mV); }

    inline VecFloat MagnitudeSquared(Vector2::InParam v)
    {
        VectorIntrinsic ret;
        ret = Dot(v, v).mV;
        return VecFloat(ret);
    }

    // DecFIGS _compile/CgsGeometricUnity.cpp lists NormalizeReturnMagnitude on the 2D edges of IntersectTriangleSweptSphere: the Vector3
    // form (detail/vector3_operation_inline.h:209) on the two-lane dot. ARTIST 0x8283E4E0..0x8283E578: the zero mask, two Newton steps,
    // the direction, and a zero magnitude for a vector without length.
    inline VecFloat NormalizeReturnMagnitude(Vector2::InParam v, Vector2& result)
    {
        VectorIntrinsic magnitude;
        {
            VectorIntrinsic temp_dot = Dot(v, v).mV;
            VectorIntrinsic one_over_rqrt;
            VectorIntrinsic result_mag;
            VectorIntrinsic zero;
            VectorIntrinsic input_is_zero;
            {
                VectorIntrinsic secondEstimate;
                VectorIntrinsic vOne, vHalf;
                {
                    VectorIntrinsic estimate;
                    VectorIntrinsic vOne, vHalf;
                    estimate = __vrsqrtefp(temp_dot);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    vHalf = __vcfsx(__vspltisw(1), 1);
                    secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(temp_dot, __vmulfp(estimate, estimate), vOne), estimate);
                }
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                one_over_rqrt = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(temp_dot, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
            }
            result_mag = __vmulfp(temp_dot, one_over_rqrt);
            result.mV = __vmulfp(v.mV, one_over_rqrt);
            zero = __vspltisw(0);
            input_is_zero = __vcmpeqfp(temp_dot, zero);
            magnitude = __vsel(result_mag, zero, input_is_zero);
        }
        return VecFloat(magnitude);
    }

    // DecFIGS vector2_operation_inline.h:210 `Vector2 Normalize(Vector2, VecFloat& magnitude)` (_compile/BrnGuiScreenUnity.cpp lists it in
    // CrashNavMap::UpdateMainMap): the direction, and the length through the reference. ARTIST 0x824D8E00..0x824D8E40 keeps only the length,
    // the caller drops the direction; its zero test reads (dot, zero), 0x824D8E18.
    inline Vector2 Normalize(Vector2::InParam v, VecFloat& magnitude)
    {
        VectorIntrinsic normalized;
        {
            VectorIntrinsic temp_dot, one_over_rqrt, result_mag, zero, input_is_zero;
            {
                VectorIntrinsic product, x_product, y_product;
                product = __vmulfp(v.mV, v.mV);
                x_product = __vspltw(product, 0);
                y_product = __vspltw(product, 1);
                temp_dot = __vaddfp(x_product, y_product);
            }
            {
                VectorIntrinsic secondEstimate;
                VectorIntrinsic vZero, vOne, vHalf;
                {
                    VectorIntrinsic estimate;
                    VectorIntrinsic vZero, vOne, vHalf;
                    estimate = __vrsqrtefp(temp_dot);
                    vZero = __vspltisw(0);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    vHalf = __vcfsx(__vspltisw(1), 1);
                    secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(temp_dot, __vmulfp(estimate, estimate), vOne), estimate);
                }
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                one_over_rqrt = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(temp_dot, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
            }
            result_mag = __vmulfp(temp_dot, one_over_rqrt);
            normalized = __vmulfp(v.mV, one_over_rqrt);
            zero = __vspltisw(0);
            input_is_zero = __vcmpeqfp(temp_dot, zero);
            magnitude = VecFloat(__vsel(result_mag, zero, input_is_zero));
        }
        return Vector2(normalized);
    }

    // DecFIGS vector2_operation_inline.h:197 `Vector2 NormalizeFast(Vector2)`: the estimate refined by one Newton step
    // (ARTIST Cgs3dEffectControl::GetPanningAngle 0x826DBF3C..0x826DBF80).
    inline Vector2 NormalizeFast(Vector2::InParam v)
    {
        VectorIntrinsic ret;
        {
            VectorIntrinsic temp_one_over_rqrt_dot;
            {
                const VectorIntrinsic product = __vmulfp(v.mV, v.mV);
                VectorIntrinsic dotproduct = __vaddfp(__vspltw(product, 0), __vspltw(product, 1));
                {
                    VectorIntrinsic estimate;
                    VectorIntrinsic vOne, vHalf;
                    estimate = __vrsqrtefp(dotproduct);
                    vOne = __vcfsx(__vspltisw(1), 0);
                    vHalf = __vcfsx(__vspltisw(1), 1);
                    temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
                }
            }
            ret = __vmulfp(v.mV, temp_one_over_rqrt_dot);
        }
        return Vector2(ret);
    }
    // DecFIGS constants_operation_inline.h:191 / :150 `Vector2 GetVector2_XAxis()` / `GetVector2_YAxis()`: the same basis registers as
    // the Vector3 forms (vector3_operation.h). ARTIST LoadingScreenRenderer::RenderBlackOverlay loads 0x82181500 and 0x82181510
    // (0x823E8828 / 0x823E8814) and scales each by one float.
    inline Vector2 GetVector2_XAxis() { return Vector2(detail::gIVector); }
    inline Vector2 GetVector2_YAxis() { return Vector2(detail::gJVector); }
    // DecFIGS `Vector2 GetVector2_One()` (first used by SatNavRenderer::RenderComponent, ARTIST 0x82466190).
    inline Vector2 GetVector2_One() { return Vector2(GetVecFloat_One().mV); }

    // DecFIGS `Vector2 GetVector2_Zero()` and `Vector2 Select(MaskScalar, Vector2, Vector2)` (the call list of
    // PVSModule::Update, BrnPVSModule.cpp:402): the zero register and vsel(falseValue, trueValue, mask), as the Vector4
    // forms. ARTIST PVSModule::Update 0x822EE478 / 0x822EE47C (vmulfp128, then vsel128 against the zero register).
    __forceinline Vector2 GetVector2_Zero() { return Vector2(__vspltisw(0)); }
    __forceinline Vector2 Select(MaskScalar::InParam mask, Vector2::InParam trueValue, Vector2::InParam falseValue)
    {
        VectorIntrinsic result;
        result = __vsel(falseValue.mV, trueValue.mV, mask.mV);
        return Vector2(result);
    }
    // DecFIGS vector2_operation_inline.h:768: the lane-by-lane form. ARTIST VehiclePhysics::HandleWheelPairFriction 0x825FBA2C.
    __forceinline Vector2 Select(Mask2::InParam mask, Vector2::InParam trueValue, Vector2::InParam falseValue)
    {
        VectorIntrinsic result;
        result = __vsel(falseValue.mV, trueValue.mV, mask.mV);
        return Vector2(result);
    }
}
}
}
