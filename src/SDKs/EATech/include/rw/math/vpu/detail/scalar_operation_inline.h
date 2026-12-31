#pragma once

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vec_float_operation_platform_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_platform_inline.h"

// xboxmath.h `XMVECTOR XMVectorPow(XMVECTOR V1, XMVECTOR V2)`, an XMFINLINE function: ARTIST expands it where Pow is used. The body
// is xmvector.inl's; a source that reaches Pow includes <xboxmath.h>.
__forceinline __vector4 XMVectorPow(__vector4 V1, __vector4 V2);
__inline __vector4 XMVectorExp(__vector4 V);   // two to the power of each lane

namespace rw { namespace math { namespace vpu {
inline VecFloat GetVecFloat_Half();   // constants.h
// Floor, DWARF scalar_operation_inline.h:22, local `result` (:24): one vrfim on the broadcast register. ARTIST expands it in the
// traffic lane samplers (BrnTraffic::Section::CalcTransformAtParameter 0x82207998, CalcPositionAtParameter 0x821F4BD8).
inline VecFloat Floor(VecFloat::InParam a)
{
    VectorIntrinsic result;
    result = __vrfim(a.mV);
    return VecFloat(result);
}
// DecFIGS scalar_operation_inline.h:25 (scalar.h:167 lists the overload): the floor of a + 0.5. ARTIST expands it in
// EffectsModule::HandleGlassSmashEventsForAllCars, 0x822979B4 / 0x822979B8 (vaddfp of the one-half splat, then vrfim128).
inline VecFloat Round(VecFloat::InParam a)
{
    return Floor(a + GetVecFloat_Half());
}
// DecFIGS scalar_operation_inline.h:90 (rwmath 1.02.00 :61): a - trunc(a / modulus) * modulus on the
// broadcast registers. DWARF (the BrnEntityModuleUnity dump's rw::math::vpu::Modulo) lists divResult, truncDivResult and result
// (:93) and, in a block of its own (:94), `reciprocal` with secondEstimate / vOne and, one level down, estimate / vOne: that
// block is the VecFloat divide's expansion (operator/'s vrefp, two Newton steps, vmulfp; vec_float_operation_inline.h),
// whose product is divResult. The truncation is vrfiz and the remainder one vnmsubfp. ARTIST inlines it at every site and
// holds no out-of-line copy: PropEntityModule::RenderPropAndCoronas 0x822DC010 at 0x822DC250..0x822DC274 (vrefp; vnmsubfp +
// vmaddfp twice against vcfsx(vspltisw 1, 0); vmulfp128; vrfiz; vnmsubfp), HUDMessageLogic::GenerateDistanceToFinishMessage
// 0x82395AE8..0x82395B44.
inline VecFloat Modulo(VecFloat::InParam a, VecFloat::InParam modulus)
{
    VectorIntrinsic divResult, truncDivResult, result;
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(modulus.mV); vOne = __vcfsx(__vspltisw(1), 0); secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (modulus.mV), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (modulus.mV), (vOne))), (secondEstimate)); }; divResult = __vmulfp((reciprocal), (a.mV)); };
    truncDivResult = __vrfiz(divResult);
    result = __vnmsubfp(truncDivResult, modulus.mV, a.mV);
    return VecFloat(result);
}
// DecFIGS scalar_operation_inline.h:112 (rwmath 1.02.00 :71): clear the sign bit of every lane
// with a vspltisw(-1) << itself mask (ARTIST AIAggression::GetAcrossSeparation 0x827711DC..0x8277122C).
template <>
inline VecFloat Abs<VecFloat>(const VecFloat& a)
{
    VectorIntrinsic ret;
    {
        const VectorIntrinsic mask = __vspltisw(-1);
        const VectorIntrinsic signBitMask = __vslw(mask, mask);
        ret = __vandc(a.mV, signBitMask);
    }
    return VecFloat(ret);
}
// DecFIGS scalar_operation_inline.h:120 (rwmath 1.02.00 :78): splat the referenced lane, then the sign-bit clear above
// (ARTIST PropManager::GetPropInertia 0x82612918..0x82612978: vspltw128 of each corner lane, vandc against the
// vspltisw(-1) << itself mask).
template <VectorAxis INDEX>
inline VecFloat Abs(const VecFloatRef<INDEX>& a)
{
    VectorIntrinsic ret;
    VectorIntrinsic aVI;
    { aVI = __vspltw(a.mV, (int)(INDEX)); }
    {
        const VectorIntrinsic mask = __vspltisw(-1);
        const VectorIntrinsic signBitMask = __vslw(mask, mask);
        ret = __vandc(aVI, signBitMask);
    }
    return VecFloat(ret);
}
// rwmath 1.02.00 detail/scalar_operation_inline.h:88..:111 (DecFIGS DWARF lists both): one vminfp /
// vmaxfp on the broadcast registers. ARTIST BrnTraffic ParamTransform::UpdateLerpedPosition 0x82712B78
// `vmaxfp v0,v0,v12` (Max(speed, GetVecFloat_Zero())).
template <>
inline VecFloat Min<VecFloat>(const VecFloat& a, const VecFloat& b)
{
    VectorIntrinsic result;
    result = __vminfp(a.mV, b.mV);
    return VecFloat(result);
}
template <>
inline VecFloat Max<VecFloat>(const VecFloat& a, const VecFloat& b)
{
    VectorIntrinsic result;
    result = __vmaxfp(a.mV, b.mV);
    return VecFloat(result);
}
// DecFIGS scalar_operation_inline.h:155, the three-operand form with the locals r0 and r1 (:157). DWARF writes its body for
// WorldEntityModule::OnWorldGraphicsLoadComplete (ARTIST 0x822D7828: two vmaxfp over the three row lengths).
template <typename T> inline T Max(const T& a, const T& b, const T& c);
template <>
inline VecFloat Max<VecFloat>(const VecFloat& a, const VecFloat& b, const VecFloat& c)
{
    VectorIntrinsic r0, r1;
    r0 = __vmaxfp(a.mV, b.mV);
    r1 = __vmaxfp(r0, c.mV);
    return VecFloat(r1);
}
// DecFIGS scalar_operation_inline.h:64 `VecFloat Ceil(VecFloat)`: the lane-0 float through the CRT ceil (the call
// reaches 0x82C0B878 with the value in f1, then a frsp and a fresh splat; ARTIST GripCurveDebugWindow::
// GetCoefficientRange 0x825B4D28..0x825B4D4C).
inline VecFloat Ceil(VecFloat::InParam a)
{
    float val = a.GetFloat();
    val = ceilf(val);
    return VecFloat(val);
}
// DecFIGS scalar_operation_inline.h:163.
inline VecFloat Lerp(VecFloat::InParam a, VecFloat::InParam b, VecFloat::InParam t)
{
    VecFloat r;
    r = Add(a, Mult(Subtract(b, a), t));
    return r;
}
// DecFIGS scalar_operation_inline.h:236: the VecFloat form of the clamp below, Min(max, Max(min, value)) on the
// broadcast registers: ARTIST VehicleAttribs::SetupAttribs 0x825F51EC / 0x825F51F4 is vmaxfp(min, value) then
// vminfp(max, result).
inline VecFloat Clamp(VecFloat::InParam value, VecFloat::InParam min, VecFloat::InParam max)
{
    return Min(max, Max(min, value));
}
// DecFIGS scalar_operation_inline.h:242: Min(max, Max(min, value)) through the float
// specialisations, every operand by reference.
inline float Clamp(const float& value, const float& min, const float& max)
{
    return Min(max, Max(min, value));
}
// DecFIGS scalar_operation_inline.h:303/311. Less-than is the native
// complement of >=, including unordered lanes; greater-than is a bare compare.
inline MaskScalar CompLessThan(VecFloat::InParam a, VecFloat::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgefp(a.mV, b.mV);
    result = __vnor(result, result);
    return MaskScalar(result);
}
inline MaskScalar CompGreaterThan(VecFloat::InParam a, VecFloat::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgtfp(a.mV, b.mV);
    return MaskScalar(result);
}
// rwmath 1.02.00 detail/scalar_operation_inline.h:257/:265/:272 (DecFIGS Engine::Update lists all three): less-equal
// is the complement of a bare greater-than, greater-equal and equal are bare compares (ARTIST Engine::Update
// 0x825CBE38/0x825CBE58 vcmpgtfp + vnot, 0x825CD3F0 vcmpgefp, 0x825CBE90 vcmpeqfp).
inline MaskScalar CompLessEqual(VecFloat::InParam a, VecFloat::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgtfp(a.mV, b.mV);
    result = __vnor(result, result);
    return MaskScalar(result);
}
inline MaskScalar CompGreaterEqual(VecFloat::InParam a, VecFloat::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgefp(a.mV, b.mV);
    return MaskScalar(result);
}
inline MaskScalar CompEqual(VecFloat::InParam a, VecFloat::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpeqfp(a.mV, b.mV);
    return MaskScalar(result);
}
// DecFIGS _compile/BrnTrafficUnity2.cpp lists CompNotEqual(VecFloat, VecFloat): the complement of the equal compare
// (ARTIST FindNearestLaneForPointInHull 0x82752428 / 0x82752438 vcmpeqfp + vnot).
inline MaskScalar CompNotEqual(VecFloat::InParam a, VecFloat::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpeqfp(a.mV, b.mV);
    result = __vnor(result, result);
    return MaskScalar(result);
}
// rwmath 1.02.00 detail/scalar_operation_inline.h:129 (declared vpu/scalar.h:62): two Newton steps on the vrefp
// estimate, each with its own one, and no final multiply (ARTIST BrnTraffic::FuzzyEnvelopeSet4::SetEnvelope
// 0x82752598: vcfsx(vspltisw 1, 0) 0x827526CC/0x827526E0, vrefp 0x8275270C/0x82752714, vnmsubfp + vmaddfp twice
// 0x82752724..0x82752740; world CR-32a, DWARF SetEnvelope cpp:60 lists Reciprocal).
inline VecFloat Reciprocal(VecFloat::InParam a)
{
    VectorIntrinsic result;
    {
        VectorIntrinsic secondEstimate;
        {
            VectorIntrinsic estimate, vOne;
            estimate = __vrefp(a.mV);
            vOne = __vcfsx(__vspltisw(1), 0);
            secondEstimate = __vmaddfp(estimate, __vnmsubfp(estimate, a.mV, vOne), estimate);
        }
        VectorIntrinsic vOne;
        vOne = __vcfsx(__vspltisw(1), 0);
        result = __vmaddfp(secondEstimate, __vnmsubfp(secondEstimate, a.mV, vOne), secondEstimate);
    }
    return VecFloat(result);
}
// rwmath 1.02.00 detail/scalar_operation_inline.h:136: one Newton step on the vrefp estimate,
// est + est * (1 - est * a) (ARTIST rw::collision::FeatureEdge::FeatureEdge 0x82BA8630..0x82BA8638:
// vrefp, vnmsubfp against vcfsx(vspltisw 1, 0), vmaddfp).
inline VecFloat ReciprocalFast(VecFloat::InParam a)
{
    VectorIntrinsic result;
    {
        VectorIntrinsic estimate, vOne;
        estimate = __vrefp(a.mV);
        vOne = __vcfsx(__vspltisw(1), 0);
        result = __vmaddfp(estimate, __vnmsubfp(estimate, a.mV, vOne), estimate);
    }
    return VecFloat(result);
}
// rwmath 1.02.00 detail/scalar_operation_inline.h:150: a * the once-refined vrsqrtefp estimate, zero for a
// zero input. Xenon refinement est + (est * 0.5) * (1 - a * est * est) as ARTIST FeatureEdge::FeatureEdge
// 0x82BA85FC..0x82BA8620 (vrsqrtefp; vmulfp est*est, est*half; vnmsubfp; vmaddfp; vmulfp a; vsel against
// the vcmpeqfp(zero, a) mask), the one-step form of Magnitude(Vector2)'s refinement (MainMapComponent::
// SnapToLocation 0x8245ECC4).
inline VecFloat SqrtFast(VecFloat::InParam a)
{
    VectorIntrinsic ret;
    {
        const VectorIntrinsic zero = __vspltisw(0);
        VectorIntrinsic isZeroMask;
        isZeroMask = __vcmpeqfp(zero, a.mV);
        VectorIntrinsic recipSqrt;
        {
            VectorIntrinsic estimate;
            estimate = __vrsqrtefp(a.mV);
            VectorIntrinsic vOne, vHalf;
            vOne = __vcfsx(__vspltisw(1), 0);
            vHalf = __vcfsx(__vspltisw(1), 1);
            recipSqrt = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(a.mV, __vmulfp(estimate, estimate), vOne), estimate);
        }
        VectorIntrinsic result;
        result = __vmulfp(a.mV, recipSqrt);
        ret = __vsel(result, zero, isZeroMask);
    }
    return VecFloat(ret);
}
// DecFIGS scalar_operation_inline.h:187 (the PS3 line table reads that line for every instruction of the square root
// in CollisionStateManager::SelectBin's distance message): the full-precision square root, SqrtFast's refinement
// applied twice to the estimate (ARTIST 0x826AA4FC..0x826AA54C: vrsqrtefp, then two rounds of vmulfp est*est /
// est*half, vnmsubfp, vmaddfp, and a * recipSqrt with the vsel against the vcmpeqfp(zero, a) mask), zero for a zero input.
// DWARF's block nests the first refinement (estimate, vZero, vOne, vHalf) inside the second (secondEstimate and its own three
// constants), as Magnitude's does; 0x822C54C0 and 0x825EDAB8 need both sets.
inline VecFloat Sqrt(VecFloat::InParam a)
{
    VectorIntrinsic ret;
    {
        const VectorIntrinsic zero = __vspltisw(0);
        VectorIntrinsic isZeroMask;
        isZeroMask = __vcmpeqfp(zero, a.mV);
        VectorIntrinsic recipSqrt;
        {
            VectorIntrinsic secondEstimate;
            VectorIntrinsic vZero, vOne, vHalf;
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vZero, vOne, vHalf;
                estimate = __vrsqrtefp(a.mV);
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                secondEstimate = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(a.mV, __vmulfp(estimate, estimate), vOne), estimate);
            }
            vZero = __vspltisw(0);
            vOne = __vcfsx(__vspltisw(1), 0);
            vHalf = __vcfsx(__vspltisw(1), 1);
            recipSqrt = __vmaddfp(__vmulfp(secondEstimate, vHalf), __vnmsubfp(a.mV, __vmulfp(secondEstimate, secondEstimate), vOne), secondEstimate);
        }
        VectorIntrinsic result;
        result = __vmulfp(a.mV, recipSqrt);
        ret = __vsel(result, zero, isZeroMask);
    }
    return VecFloat(ret);
}
// rwmath 1.02.00 detail/scalar_operation_inline.h:287: vsel(falseValue, trueValue, mask) (ARTIST
// FeatureEdge::FeatureEdge 0x82BA8624 vsel v0,v8(zero),v0(sqrt),v9(mask)).
inline VecFloat Select(MaskScalar::InParam mask, VecFloat::InParam trueValue, VecFloat::InParam falseValue)
{
    VectorIntrinsic result;
    result = __vsel(falseValue.mV, trueValue.mV, mask.mV);
    return VecFloat(result);
}
// DecFIGS scalar.h / scalar_operation_inline.h: IsValid is !IsNaN, and the platform IsNaN is
// !_asmIsEqualV4(value, value). ARTIST 0x8270DFB8 (Vehicle::SetWheelRot's "RwMath::IsValid( lfValue
// )"). The PS3's IsNaN stands in its own platform header (detail/ps3/ppu/scalar_operation_platform_inline.h); the Xenon one keeps
// the comparison in a `ret` as the SDK's other predicates do: the order of the row checks in ARTIST StartCatchupInterpolation
// 0x825FF464..0x825FF46C and PropZoneManager::UpdateInstance 0x822F0B10..0x822F0B18.
inline bool IsNaN(VecFloat::InParam value)
{
    bool ret = _asmIsEqualV4(value.mV, value.mV);
    return !ret;
}
inline bool IsValid(VecFloat::InParam value)
{
    return !IsNaN(value);
}
// DecFIGS scalar_operation_inline.h `VecFloat Pow(VecFloat, VecFloat)`: the platform's four-lane power. ARTIST
// VehiclePhysics::StabiliseAfterHardLanding 0x825D1A1C..0x825D1BC8.
__forceinline VecFloat Pow(VecFloat::InParam base, VecFloat::InParam exponent)
{
    return VecFloat(::XMVectorPow(base.mV, exponent.mV));
}
// DecFIGS scalar_operation_inline.h `VecFloat Exp(VecFloat)`: the platform's exponential is to the base two, so the exponent is
// scaled by log2(e) first (ARTIST 0x82181570). ARTIST VehiclePhysics::UpdateSteering 0x825D3C78..0x825D3D9C.
__forceinline VecFloat Exp(VecFloat::InParam exponent)
{
    // A static table: ARTIST loads the vector itself (0x825D3CA0) where a plain local is built on the stack.
    static const VectorIntrinsic log2e = { 1.4426950f, 1.4426950f, 1.4426950f, 1.4426950f };
    return VecFloat(::XMVectorExp(__vmulfp(exponent.mV, log2e)));
}
}}}
