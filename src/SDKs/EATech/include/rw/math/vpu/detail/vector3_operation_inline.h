#pragma once

// VPU Vector3 operations on the single SDK class definition.
// Recovered VMX bodies retain all four stored lanes and native operation order.
// Scalar/ref overloads and declaration-only helpers that have not been recovered
// remain existing debt; this header is not an all-operation parity claim.

#include <cmath>

#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "SDKs/EATech/include/rw/math/vpu/mask3.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "rw/math/fpu/constants.h"   // rw::math::fpu::EPSILON (IsZero's default tolerance), TWO_PI

namespace rw
{
namespace math
{
namespace vpu
{

namespace detail
{
    // Native Xenon reciprocal-root operation order: ARTIST82600064..94 and
    // 822B1D7C..AC. This is private arithmetic, not an alternate value ABI.
    __forceinline VectorIntrinsic Vector3NativeReciprocalRoot(VectorIntrinsic squared, int refinements)
    {
        const VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
        const VectorIntrinsic half = __vcfsx(__vspltisw(1), 1);
        VectorIntrinsic estimate = __vrsqrtefp(squared);
        for (int i = 0; i < refinements; ++i)
        {
            const VectorIntrinsic error = __vnmsubfp(squared, __vmulfp(estimate, estimate), one);
            estimate = __vmaddfp(__vmulfp(estimate, half), error, estimate);
        }
        return estimate;
    }

    // ARTIST826C3D00..4C: retain the two fused reciprocal refinements.
    __forceinline VectorIntrinsic Vector3NativeReciprocal(VectorIntrinsic divisor)
    {
        const VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
        VectorIntrinsic estimate = __vrefp(divisor);
        for (int i = 0; i < 2; ++i)
            estimate = __vmaddfp(estimate, __vnmsubfp(estimate, divisor, one), estimate);
        return estimate;
    }
}


// =====================================================================================
//  Equality / validity / similarity
// =====================================================================================

// rwmath vector3_operation_inline.h:22 / :27 (DecFIGS the same): the three-lane predicate _asmIsEqualV3.
__forceinline bool operator == (Vector3::InParam a, Vector3::InParam b)
{
    return _asmIsEqualV3(a.mV, b.mV);
}

__forceinline bool operator != (Vector3::InParam a, Vector3::InParam b)
{
    return !_asmIsEqualV3(a.mV, b.mV);
}
// rwmath vector3_operation_inline.h:356 (DecFIGS IsZero(Vector3, VecFloat)): always_inline in the SDK. The tolerance
// defaults to VecFloat(EPSILON) (as the Vector4 form below).
__forceinline bool IsZero(Vector3::InParam v, VecFloat::InParam tolerance = VecFloat(::rw::math::fpu::EPSILON))
{
    return _asmIsZeroV3(v.mV, tolerance.mV);
}
// rwmath vector3_operation_inline.h:329 (DecFIGS IsSimilar(Vector3, Vector3, VecFloat)): always_inline in the SDK. The tolerance
// defaults to SMALL_FLOAT like the Vector2 form (ResetOnTrackManager::ResetNearRoutelessPlayer 0x827845D4 loads 0x820C3B40).
__forceinline bool IsSimilar(Vector3::InParam a, Vector3::InParam b, VecFloat::InParam epsilon = VecFloat(::rw::math::fpu::SMALL_FLOAT))
{
    return _asmIsSimilarV3(a.mV, b.mV, epsilon.mV);
}
// rwmath vector3_operation_inline.h:284 (DecFIGS): each lane splatted (VecFloat from VecFloatRef) and tested by the scalar
// predicate -- CgsBox::IsValid's 3 vspltw + 3 vcmpeqfp. in ARTIST. always_inline in the SDK (RW_MATH_VPU_ALWAYS_INLINE on
// this toolchain): ARTIST expands it at both endpoint tests of CgsGeometric::Line::IsValid 0x82812370 (0x82812378.. and
// 0x828123EC..) and keeps no out-of-line copy of it.
__forceinline bool IsValid(Vector3::InParam v)
{
    return (IsValid(v.X()) && IsValid(v.Y()) && IsValid(v.Z()));
}

// rwmath vector3_operation_inline.h:257: v against itself through _asmIsEqualV3's permute (lane X into W) and the
// all-equal predicate; a NaN lane fails its self-comparison.
__forceinline bool IsAnyNaN(Vector3::InParam v)
{
    bool equal;
    ::rw::math::vpu::VectorIntrinsic v0comp = __vrlimi(v.mV, v.mV, 1, 1); ::rw::math::vpu::VectorIntrinsic v1comp = __vrlimi(v.mV, v.mV, 1, 1); { unsigned int cr = 0; __vcmpeqfpR(v0comp, v1comp, &cr); equal = ((cr & 0x80) == 0x80); };
    return !equal;
}

// =====================================================================================
//  Add / Subtract / Mult / Divide / MultAdd -- core named arithmetic
// =====================================================================================

inline Vector3 Add(Vector3::InParam a, Vector3::InParam b)
{
    return Vector3(__vaddfp(a.mV, b.mV));
}

inline Vector3 Subtract(Vector3::InParam a, Vector3::InParam b)
{
    return Vector3(__vsubfp(a.mV, b.mV));
}

inline Vector3 Mult(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic ret;
    ret = __vmulfp(a.mV, b.mV);
    return Vector3(ret);
}

inline Vector3 MultAdd(Vector3::InParam a, Vector3::InParam b, Vector3::InParam c)
{
    VectorIntrinsic ret;
    ret = __vmaddfp(a.mV, b.mV, c.mV);
    return Vector3(ret);
}

// rwmath 1.02.00 detail/vector3_operation_inline.h: Xenon bodies through the macro expansions the VecFloat operator set
// attests (detail/vec_float_operation_inline.h header); Mult(v, float) is Initialise 0x82712DBC..0x82712DE0 (zfill splat,
// vmulfp(v, splat)), Mult(v, VecFloat) Initialise 0x82712DA0.
__forceinline Vector3 Mult(Vector3::InParam v, VecFloat::InParam s)
{
    VectorIntrinsic ret;
    ret = __vmulfp((v.mV), (s.mV));
    return Vector3( ret );
}

__forceinline Vector3 Mult(Vector3::InParam v, float s)
{
    VectorIntrinsic result;
    { ::rw::math::vpu::VectorIntrinsic floatVec; { ::rw::math::vpu::VectorIntrinsic u = { s }; floatVec = __vspltw(u, 0); }; result = __vmulfp((v.mV), (floatVec));; };
    return Vector3( result );
}

template<VectorAxis INDEX> Vector3 Mult(Vector3::InParam v, VecFloatRef<INDEX> s)
{
    VectorIntrinsic result;
    { ::rw::math::vpu::VectorIntrinsic splattedAxis = __vspltw(s.mV, (INDEX)); result = __vmulfp((v.mV), (splattedAxis)); };
    return Vector3(result);
}

__forceinline Vector3 Mult(Vector3::InParam v, VecFloatRefIndex::InParam s)
{
    VectorIntrinsic result;
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    result = __vmulfp((v.mV), (sVI));;
    return Vector3(result);
}

__forceinline Vector3 Divide(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic ret;
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(b.mV);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (b.mV), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (b.mV), (vOne))), (secondEstimate)); }; ret = __vmulfp((reciprocal), (a.mV)); };
    return Vector3( ret );
}

inline Vector3 Divide(Vector3::InParam v, VecFloat::InParam s)
{
    return Vector3(__vmulfp(detail::Vector3NativeReciprocal(s.mV), v.mV));
}

__forceinline Vector3 Divide(Vector3::InParam v, float s)
{
    VectorIntrinsic ret;
    { ::rw::math::vpu::VectorIntrinsic reciprocal; float floatRecip = 1.0f/(s); { ::rw::math::vpu::VectorIntrinsic u = { floatRecip }; reciprocal = __vspltw(u, 0); }; ret = __vmulfp((reciprocal), (v.mV)); };
    return Vector3( ret );
}

template<VectorAxis INDEX> Vector3 Divide(Vector3::InParam v, VecFloatRef<INDEX> s)
{
    VectorIntrinsic ret;
    { ::rw::math::vpu::VectorIntrinsic reciprocal; float floatRecip = 1.0f/(s); { ::rw::math::vpu::VectorIntrinsic u = { floatRecip }; reciprocal = __vspltw(u, 0); }; ret = __vmulfp((reciprocal), (v.mV)); };
    return Vector3( ret );
}

__forceinline Vector3 Divide(Vector3::InParam v, VecFloatRefIndex::InParam s)
{
    VectorIntrinsic result;
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(sVI);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (sVI), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (sVI), (vOne))), (secondEstimate)); }; result = __vmulfp((reciprocal), (v.mV)); };
    return Vector3(result);
}

// =====================================================================================
//  Dot / Cross
// =====================================================================================

inline VecFloat Dot(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic ret;
    ret = __vmsum3fp(a.mV, b.mV);
    return VecFloat(ret);
}

inline Vector3 Cross(Vector3::InParam a, Vector3::InParam b)
{
    // ARTIST8254081C..54: rounded first product, fused subtraction, then YZX.
    const VectorIntrinsic ayzx = __vpermwi(a.mV, 0x63);
    const VectorIntrinsic byzx = __vpermwi(b.mV, 0x63);
    const VectorIntrinsic product = __vmulfp(a.mV, byzx);
    VectorIntrinsic ret;
    ret = __vpermwi(__vnmsubfp(ayzx, b.mV, product), 0x63);
    return Vector3(ret);
}

// =====================================================================================
//  Magnitude family
// =====================================================================================

inline VecFloat MagnitudeSquared(Vector3::InParam v)
{
    VectorIntrinsic ret;
    ret = __vmsum3fp(v.mV, v.mV);
    return VecFloat(ret);
}

inline VecFloat MagnitudeRecip(Vector3::InParam v)
{
    // dotproduct = |v|^2 ; recipSqrt = 1/sqrt(dotproduct) (vrsqrtefp + Newton).
    const float lfDot = v.mV.v[0] * v.mV.v[0]
                      + v.mV.v[1] * v.mV.v[1]
                      + v.mV.v[2] * v.mV.v[2];
    return VecFloat(1.0f / sqrtf(lfDot));
}

// DecFIGS records the locals and nested blocks of these inline bodies (_compile/BrnMathUnity.cpp:89-154 under
// Magnitude, vector3_operation_inline.h:160-161; :326-382 under Normalize, :195-196; _compile/BrnPhysicsUnity2.cpp
// :12692 under NormalizeFast, :188-189): a `ret` (Magnitude's `result`, `zero`, `isZeroMask`, `recipSqrt` beside it),
// a block holding `dotproduct` (the PS3 dot product's xx_yy_zz / yy / zz block is not a Xenon construct, which
// is the single vmsum3fp), and one block per Newton step: the outer block holds `secondEstimate, vZero, vOne, vHalf`,
// the nested one `estimate, vZero, vOne, vHalf`. `vZero` is the PS3 expansion's zero addend, never read by the fused
// Xenon forms. The bodies below keep that scoping. ARTIST's inlined copies run the steps straight-line
// (DeformableObject::UpdateContacts 0x826478DC..0x82647934, GlobalIrradianceManager::ComputeFrameCoeffs
// 0x827C5310..0x827C5370: vrsqrtefp, vmulfp est*est and est*half, vnmsubfp, vmaddfp, twice), which the counted loop
// of detail::Vector3NativeReciprocalRoot does not reproduce (ComputeFrameCoeffs: the second step's est*half comes
// after its vnmsubfp).
inline VecFloat Magnitude(Vector3::InParam v)
{
    VectorIntrinsic ret;
    {
        VectorIntrinsic dotproduct = __vmsum3fp(v.mV, v.mV);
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

// =====================================================================================
//  Normalize family
// =====================================================================================

inline Vector3 NormalizeEstimate(Vector3::InParam v)
{
    const VectorIntrinsic squared = __vmsum3fp(v.mV, v.mV);
    const VectorIntrinsic reciprocal = detail::Vector3NativeReciprocalRoot(squared, 0);
    return Vector3(__vmulfp(v.mV, reciprocal));
}

// The estimate refined by one Newton step (DecFIGS _compile/BrnPhysicsUnity2.cpp:12692, vector3_operation_inline.h
// :188-189; scoping as under Magnitude).
inline Vector3 NormalizeFast(Vector3::InParam v)
{
    VectorIntrinsic ret;
    {
        VectorIntrinsic temp_one_over_rqrt_dot;
        {
            VectorIntrinsic dotproduct = __vmsum3fp(v.mV, v.mV);
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vZero, vOne, vHalf;
                estimate = __vrsqrtefp(dotproduct);
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
            }
        }
        ret = __vmulfp(v.mV, temp_one_over_rqrt_dot);
    }
    return Vector3(ret);
}

// Two Newton steps (DecFIGS vector3_operation_inline.h:195-196; scoping as under Magnitude).
inline Vector3 Normalize(Vector3::InParam v)
{
    VectorIntrinsic ret;
    {
        VectorIntrinsic temp_one_over_rqrt_dot;
        {
            VectorIntrinsic dotproduct = __vmsum3fp(v.mV, v.mV);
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
    return Vector3(ret);
}

// The locals of NormalizeReturnMagnitude's body (DecFIGS _compile/BrnPhysicsUnity2.cpp:4490, vector3_operation_inline
// .h:209-210: temp_dot, one_over_rqrt, result_mag, zero, input_is_zero beside the two-step block); this overload
// is the same computation with the magnitude as a reference.
inline Vector3 Normalize(Vector3::InParam v, VecFloat& magnitude)
{
    VectorIntrinsic ret;
    {
        VectorIntrinsic temp_dot = __vmsum3fp(v.mV, v.mV);
        VectorIntrinsic one_over_rqrt;
        VectorIntrinsic result_mag;
        VectorIntrinsic zero;
        VectorIntrinsic input_is_zero;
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
        ret = __vmulfp(v.mV, one_over_rqrt);
        zero = __vspltisw(0);
        input_is_zero = __vcmpeqfp(temp_dot, zero);
        magnitude = VecFloat(__vsel(result_mag, zero, input_is_zero));
    }
    return Vector3(ret);
}

inline VecFloat NormalizeReturnMagnitude(Vector3::InParam v, Vector3& result)
{
    VectorIntrinsic magnitude;
    {
        VectorIntrinsic temp_dot = __vmsum3fp(v.mV, v.mV);
        VectorIntrinsic one_over_rqrt;
        VectorIntrinsic result_mag;
        VectorIntrinsic zero;
        VectorIntrinsic input_is_zero;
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
        result.mV = __vmulfp(v.mV, one_over_rqrt);
        zero = __vspltisw(0);
        input_is_zero = __vcmpeqfp(temp_dot, zero);
        magnitude = __vsel(result_mag, zero, input_is_zero);
    }
    return VecFloat(magnitude);
}

// DecFIGS vector3_operation_inline.h:216..:224 (_compile/BrnPhysicsUnity2.cpp:17992, whose locals these are): the zero vector and a
// zero magnitude for a vector without length. ARTIST VehiclePhysics::ApplyShowtimeContactImpulse 0x825D4FDC..0x825D5018.
inline VecFloat CheckedNormalizeReturnMagnitude(Vector3::InParam v, Vector3& result)
{
    VectorIntrinsic normalized;
    VectorIntrinsic magnitude;
    VectorIntrinsic zero = __vspltisw(0);
    VectorIntrinsic minMagnitude = zero;
    VectorIntrinsic magnitudeSufficientMask;
    VectorIntrinsic magResult;
    {
        VecFloat result_mag;
        normalized = Normalize(v, result_mag).mV;
        magnitude = result_mag.mV;
    }
    magnitudeSufficientMask = __vcmpgtfp(magnitude, minMagnitude);
    result = Vector3(__vsel(zero, normalized, magnitudeSufficientMask));
    magResult = __vand(magnitude, magnitudeSufficientMask);   // ARTIST UpdateTargetAssist 0x826200C8, 0x82620228
    return VecFloat(magResult);
}

// DecFIGS vector3_operation_inline.h:229 (_compile/BrnGameStateScoringAndModesUnity.cpp:2947): the dot product of two
// normalised vectors clamped into [-1, 1]. Locals dotProduct / temp0 / result (:231) and one / negOne (:232); the dot is
// a nested block (:235, xx_yy_zz / yy / zz). ARTIST OnlineRaceMode::GetBestStartGridID 0x82330D70..0x82330E28: one
// vspltisw(1) -> vcfsx splat and one vspltisw(-1) -> vcfsx splat (the second is shared with Abs's sign mask), vmsum3fp128,
// vmaxfp128 against -1, vminfp128 against 1 into the register XMVectorACos reads.
inline VecFloat CosAngleBetweenNormalizedVectors(Vector3::InParam v0, Vector3::InParam v1)
{
    VectorIntrinsic dotProduct;
    VectorIntrinsic temp0;
    VectorIntrinsic result;
    const VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
    const VectorIntrinsic negOne = __vcfsx(__vspltisw(-1), 0);
    {
        dotProduct = __vmsum3fp(v0.mV, v1.mV);
    }
    temp0 = __vmaxfp(dotProduct, negOne);
    result = __vminfp(temp0, one);
    return VecFloat(result);
}

// DecFIGS vector3_operation_inline.h:332 (_compile/BrnGameStateScoringAndModesUnity.cpp:2865): both inputs go through
// the one-step normalisation (nv0 / nv1, :334; each block :335 / :336 is NormalizeFast's: temp_one_over_rqrt_dot with a
// single estimate / vZero / vOne / vHalf step), then the angle is ACos(CosAngleBetweenNormalizedVectors(nv0, nv1)).
// ARTIST OnlineRaceMode::GetBestStartGridID 0x82330D78..0x82330E38: vrsqrtefp, one vmaddfp refinement per vector, vmulfp,
// vmsum3fp128, vmaxfp128 / vminfp128, `bl XMVectorACos` (0x821F0980). The absolute value after it there is the caller's:
// BrnAI::AIDebugComponent::DrawChevrons scales this angle at 0x8278BEC0 with no vandc (its DWARF call list has one Abs, for
// the second angle, after the operator*).
inline VecFloat AngleBetweenVectors(Vector3::InParam v0, Vector3::InParam v1)
{
    VectorIntrinsic nv0;
    VectorIntrinsic nv1;
    {
        VectorIntrinsic temp_one_over_rqrt_dot;
        {
            VectorIntrinsic dotproduct = __vmsum3fp(v0.mV, v0.mV);
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vZero, vOne, vHalf;
                estimate = __vrsqrtefp(dotproduct);
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
            }
        }
        nv0 = __vmulfp(v0.mV, temp_one_over_rqrt_dot);
    }
    {
        VectorIntrinsic temp_one_over_rqrt_dot;
        {
            VectorIntrinsic dotproduct = __vmsum3fp(v1.mV, v1.mV);
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vZero, vOne, vHalf;
                estimate = __vrsqrtefp(dotproduct);
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
            }
        }
        nv1 = __vmulfp(v1.mV, temp_one_over_rqrt_dot);
    }
    return ACos(CosAngleBetweenNormalizedVectors(Vector3(nv0), Vector3(nv1)));
}

// The wind-axis overload (always_inline): the two inputs are normalised as above, the angle is
// ACos(CosAngleBetweenNormalizedVectors(nv0, nv1)), and the sign comes from the cross product's projection on the
// wind axis: a negative projection returns TWO_PI - angle. It names TWO_PI, one of the 13 rwmath constants every
// ARTIST unit holds (0x820DE388 run); no function of this tree calls it yet.
__forceinline VecFloat AngleBetweenVectors(Vector3::InParam v0, Vector3::InParam v1, Vector3::InParam windAxis)
{
    VectorIntrinsic nv0;
    VectorIntrinsic nv1;
    {
        VectorIntrinsic temp_one_over_rqrt_dot;
        {
            VectorIntrinsic dotproduct = __vmsum3fp(v0.mV, v0.mV);
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vZero, vOne, vHalf;
                estimate = __vrsqrtefp(dotproduct);
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
            }
        }
        nv0 = __vmulfp(v0.mV, temp_one_over_rqrt_dot);
    }
    {
        VectorIntrinsic temp_one_over_rqrt_dot;
        {
            VectorIntrinsic dotproduct = __vmsum3fp(v1.mV, v1.mV);
            {
                VectorIntrinsic estimate;
                VectorIntrinsic vZero, vOne, vHalf;
                estimate = __vrsqrtefp(dotproduct);
                vZero = __vspltisw(0);
                vOne = __vcfsx(__vspltisw(1), 0);
                vHalf = __vcfsx(__vspltisw(1), 1);
                temp_one_over_rqrt_dot = __vmaddfp(__vmulfp(estimate, vHalf), __vnmsubfp(dotproduct, __vmulfp(estimate, estimate), vOne), estimate);
            }
        }
        nv1 = __vmulfp(v1.mV, temp_one_over_rqrt_dot);
    }
    VecFloat angle = ACos(CosAngleBetweenNormalizedVectors(Vector3(nv0), Vector3(nv1)));
    VectorIntrinsic norm = Cross(Vector3(nv0), Vector3(nv1)).mV;
    VectorIntrinsic dotProduct = __vmsum3fp(norm, windAxis.mV);
    if (VecFloat(dotProduct) < VecFloat(__vspltisw(0)))
    {
        return VecFloat(::rw::math::fpu::TWO_PI) - angle;
    }
    return angle;
}

// =====================================================================================
//  Lerp / NLerp
// =====================================================================================

__forceinline Vector3 Lerp(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t)
{
    VectorIntrinsic ret;
    { ::rw::math::vpu::VectorIntrinsic temp_lerp_v; temp_lerp_v = __vsubfp( v1.mV, v0.mV ); ret = __vmaddfp((temp_lerp_v), (t.mV), (v0.mV));; };
    return Vector3(ret);
}

inline Vector3 NLerpEstimate(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t)
{
    // lerp = Lerp(v0,v1,t); then normalize-estimate (raw vrsqrtefp).
    return NormalizeEstimate(Lerp(v0, v1, t));
}

inline Vector3 NLerpFast(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t)
{
    // lerp = Lerp(v0,v1,t); then normalize-fast (one Newton step).
    return NormalizeFast(Lerp(v0, v1, t));
}

inline Vector3 NLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t)
{
    // lerp = Lerp(v0,v1,t); then normalize (two Newton steps).
    return Normalize(Lerp(v0, v1, t));
}

// =====================================================================================
//  Negate / Min / Max / Clamp / Abs
// =====================================================================================

inline Vector3 Negate(Vector3::InParam v)
{
    const VectorIntrinsic allOnes = __vspltisw(-1);
    const VectorIntrinsic sign = __vslw(allOnes, allOnes);
    return Vector3(__vxor(v.mV, sign));
}

// The named result of these bodies is DWARF's (Min `result` :305, Max `r` :312, Mult / MultAdd / Dot `ret`, Abs `ret`, `mask`, `signBitMask`).
// It counts: with a value returned in place TrafficEntityModule::RenderTrafficLightCoronas 0x8271EC80 orders one lwzx the other way.
inline Vector3 Min(Vector3::InParam v0, Vector3::InParam v1)
{
    VectorIntrinsic result;
    result = __vminfp(v0.mV, v1.mV);
    return Vector3(result);
}

inline Vector3 Max(Vector3::InParam v0, Vector3::InParam v1)
{
    VectorIntrinsic r;
    r = __vmaxfp(v0.mV, v1.mV);
    return Vector3(r);
}

inline Vector3 Clamp(Vector3::InParam v0, Vector3::InParam v1, Vector3::InParam v2)
{
    // DecFIGS :319 (one local, r). ARTIST BridgeInputSceneUpdateInterfaceToSubModules 0x828D3594..0x828D35C4 evaluates both steps where
    // the result is used, after the next call.
    VectorIntrinsic r;
    r = __vmaxfp(v0.mV, v1.mV);
    r = __vminfp(r, v2.mV);
    return Vector3(r);
}

inline Vector3 Abs(Vector3::InParam v)
{
    VectorIntrinsic ret;
    {
        const VectorIntrinsic mask = __vspltisw(-1);
        const VectorIntrinsic signBitMask = __vslw(mask, mask);
        ret = __vandc(v.mV, signBitMask);
    }
    return Vector3(ret);
}

// =====================================================================================
//  Comparison masks / Select -- DecFIGS vector3_operation_inline.h:727 CompLessThan, :735 CompGreaterThan,
//  :742 CompLessEqual, :750 CompGreaterEqual (each with a local `result`) and :779 Select(Mask3); the
//  CompEqual / CompNotEqual pair and the MaskScalar Select follow the same text. Each is always_inline in the
//  SDK and ARTIST keeps no out-of-line copy of any of them.
//
//  The Xenon forms are the SDK's own text with each platform builtin replaced by its VMX instruction, as the
//  Vector4 set (detail/vector4_operation_inline.h) does. Attested by ARTIST AxisAlignedBox::ContainsPoint
//  0x828AA398: `vcmpgtfp v0,v1,v0` (CompGreaterThan, 0x828AA3A0) and `vcmpgefp` followed by `vnot` = vnor
//  (CompLessThan, 0x828AA3B4 / 0x828AA3C8). CompLessEqual (vcmpgtfp + vnor), CompGreaterEqual (vcmpgefp) and
//  CompEqual / CompNotEqual (vcmpeqfp, + vnor) are the same primitives the SDK text applies.
// =====================================================================================

// DecFIGS :727; always_inline in the SDK, no out-of-line copy in ARTIST (inlined at 0x828AA3B4 / 0x828AA3C8).
__forceinline Mask3 CompLessThan(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgefp(a.mV, b.mV);
    result = __vnor(result, result);
    return Mask3(result);
}

// DecFIGS :735; always_inline in the SDK, no out-of-line copy in ARTIST (inlined at 0x828AA3A0).
__forceinline Mask3 CompGreaterThan(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgtfp(a.mV, b.mV);
    return Mask3(result);
}

// DecFIGS :742; always_inline in the SDK, no out-of-line copy in ARTIST.
__forceinline Mask3 CompLessEqual(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgtfp(a.mV, b.mV);
    result = __vnor(result, result);
    return Mask3(result);
}

// DecFIGS :750; always_inline in the SDK, no out-of-line copy in ARTIST.
__forceinline Mask3 CompGreaterEqual(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpgefp(a.mV, b.mV);
    return Mask3(result);
}

// always_inline in the SDK, no out-of-line copy in ARTIST.
__forceinline Mask3 CompEqual(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpeqfp(a.mV, b.mV);
    return Mask3(result);
}

// always_inline in the SDK, no out-of-line copy in ARTIST.
__forceinline Mask3 CompNotEqual(Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic result;
    result = __vcmpeqfp(a.mV, b.mV);
    result = __vnor(result, result);
    return Mask3(result);
}

// :779 (local `result`): vsel(falseValue, trueValue, mask), the order the SDK spells, as the Vector4 Select does.
__forceinline Vector3 Select(Mask3::InParam mask, Vector3::InParam trueValue, Vector3::InParam falseValue)
{
    VectorIntrinsic result;
    result = __vsel(falseValue.mV, trueValue.mV, mask.mV);
    return Vector3(result);
}

// =====================================================================================
//  IsZero / IsSimilar are defined above.
//  Compound assignment + operators (scalar / VecFloat / VecFloatRef / VecFloatRefIndex)
// =====================================================================================

__forceinline Vector3& operator *= (Vector3& v, VecFloat::InParam a)
{
    v.mV = __vmulfp((v.mV), (a.mV));;
    return v;
}

__forceinline Vector3& operator /= (Vector3& v, VecFloat::InParam a)
{
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(a.mV);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (a.mV), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (a.mV), (vOne))), (secondEstimate)); }; v.mV = __vmulfp((reciprocal), (v.mV)); };
    return v;
}

__forceinline Vector3& operator += (Vector3& v, VecFloat::InParam a)
{
    v.mV = __vaddfp(v.mV, a.mV);
    return v;
}

__forceinline Vector3& operator -= (Vector3& v, VecFloat::InParam a)
{
    v.mV = __vsubfp( v.mV, a.mV );
    return v;
}

__forceinline Vector3 operator * (Vector3::InParam v, VecFloat::InParam s)
{
    VectorIntrinsic ret;
    ret = __vmulfp((v.mV), (s.mV));
    return Vector3( ret );
}

__forceinline Vector3 operator * (VecFloat::InParam s, Vector3::InParam v)
{
    VectorIntrinsic ret;
    ret = __vmulfp((v.mV), (s.mV));
    return Vector3( ret );
}

__forceinline Vector3 operator / (Vector3::InParam v, VecFloat::InParam s)
{
    VectorIntrinsic ret;
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(s.mV);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (s.mV), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (s.mV), (vOne))), (secondEstimate)); }; ret = __vmulfp((reciprocal), (v.mV)); }
    return Vector3( ret );
}

__forceinline Vector3 operator + (Vector3::InParam v, VecFloat::InParam s)
{
    return Vector3(__vaddfp(v.mV, s.mV));
}

__forceinline Vector3 operator - (Vector3::InParam v, VecFloat::InParam s)
{
    return Vector3(__vsubfp( v.mV, s.mV ));
}

__forceinline Vector3 operator + (VecFloat::InParam s, Vector3::InParam v)
{
    return Vector3(__vaddfp(v.mV, s.mV));
}

__forceinline Vector3 operator - (VecFloat::InParam s, Vector3::InParam v)
{
    return Vector3(__vsubfp( s.mV, v.mV ));
}

__forceinline Vector3& operator *= (Vector3& v, float s)
{
    VectorIntrinsic ret;
    ret = __vmulfp((v.mV), (RW_MATH_VPU_CreateVectorFromScalar_R(s)));;
    v.mV = ret;
    return v;
}

__forceinline Vector3& operator /= (Vector3& v, float s)
{
    VectorIntrinsic result;
    VectorIntrinsic divisor;
    divisor = RW_MATH_VPU_CreateVectorFromScalar_R(s);
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(divisor);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (divisor), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (divisor), (vOne))), (secondEstimate)); }; result = __vmulfp((reciprocal), (v.mV)); };
    v.mV = result;
    return v;
}

__forceinline Vector3 operator * (Vector3::InParam v, float s)
{
    VectorIntrinsic ret;
    ret = __vmulfp((v.mV), (RW_MATH_VPU_CreateVectorFromScalar_R(s)));;
    return Vector3(ret);
}

__forceinline Vector3 operator * (float s, Vector3::InParam v)
{
    VectorIntrinsic ret;
    ret = __vmulfp((v.mV), (RW_MATH_VPU_CreateVectorFromScalar_R(s)));;
    return Vector3(ret);
}

__forceinline Vector3 operator / (Vector3::InParam v, float s)
{
    VectorIntrinsic result;
    VectorIntrinsic divisor;
    divisor = RW_MATH_VPU_CreateVectorFromScalar_R(s);
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(divisor);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (divisor), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (divisor), (vOne))), (secondEstimate)); }; result = __vmulfp((reciprocal), (v.mV)); };
    return Vector3(result);
}

__forceinline Vector3 operator + (Vector3::InParam v, float s)
{
    return Vector3(__vaddfp(v.mV, RW_MATH_VPU_CreateVectorFromScalar_R(s)));
}

__forceinline Vector3 operator - (Vector3::InParam v, float s)
{
    return Vector3(__vsubfp( v.mV, RW_MATH_VPU_CreateVectorFromScalar_R(s) ));
}

__forceinline Vector3 operator + (float s, Vector3::InParam v)
{
    return Vector3(__vaddfp(v.mV, RW_MATH_VPU_CreateVectorFromScalar_R(s)));
}

__forceinline Vector3 operator - (float s, Vector3::InParam v)
{
    return Vector3(__vsubfp( RW_MATH_VPU_CreateVectorFromScalar_R(s), v.mV ));
}

template<VectorAxis INDEX>
__forceinline Vector3& operator *= (Vector3& v, VecFloatRef<INDEX> a)
{
    { ::rw::math::vpu::VectorIntrinsic splattedAxis = __vspltw(a.mV, (INDEX)); v.mV = __vmulfp((v.mV), (splattedAxis)); };
    return v;
}

template<VectorAxis INDEX>
__forceinline Vector3& operator /= (Vector3& v, VecFloatRef<INDEX> a)
{
    { ::rw::math::vpu::VectorIntrinsic splattedAxis = __vspltw(a.mV, (INDEX)); { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(splattedAxis);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (splattedAxis), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (splattedAxis), (vOne))), (secondEstimate)); }; v.mV = __vmulfp((reciprocal), (v.mV)); }; };
    return v;
}

template<VectorAxis INDEX>
__forceinline Vector3& operator += (Vector3& v, VecFloatRef<INDEX> a)
{
    VectorIntrinsic aVI;
    { aVI = __vspltw(a.mV, (int)(INDEX)); };
    v.mV = __vaddfp(v.mV, aVI);
    return v;
}

template<VectorAxis INDEX>
__forceinline Vector3& operator -= (Vector3& v, VecFloatRef<INDEX> a)
{
    VectorIntrinsic aVI;
    { aVI = __vspltw(a.mV, (int)(INDEX)); };
    v.mV = __vsubfp( v.mV, aVI );
    return v;
}

template<VectorAxis INDEX>
__forceinline Vector3 operator * (Vector3::InParam v, VecFloatRef<INDEX> s)
{
    VectorIntrinsic result;
    { ::rw::math::vpu::VectorIntrinsic splattedAxis = __vspltw(s.mV, (INDEX)); result = __vmulfp((v.mV), (splattedAxis)); };
    return Vector3(result);
}

template<VectorAxis INDEX>
__forceinline Vector3 operator * (VecFloatRef<INDEX> s, Vector3::InParam v)
{
    VectorIntrinsic result;
    { ::rw::math::vpu::VectorIntrinsic splattedAxis = __vspltw(s.mV, (INDEX)); result = __vmulfp((v.mV), (splattedAxis)); };
    return Vector3(result);
}

template<VectorAxis INDEX>
__forceinline Vector3 operator / (Vector3::InParam v, VecFloatRef<INDEX> s)
{
    VectorIntrinsic result;
    { ::rw::math::vpu::VectorIntrinsic splattedAxis = __vspltw(s.mV, (INDEX)); { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(splattedAxis);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (splattedAxis), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (splattedAxis), (vOne))), (secondEstimate)); }; result = __vmulfp((reciprocal), (v.mV)); }; };
    return Vector3(result);
}

template<VectorAxis INDEX>
__forceinline Vector3 operator + (Vector3::InParam v, VecFloatRef<INDEX> s)
{
    VectorIntrinsic sVI;
    { sVI = __vspltw(s.mV, (int)(INDEX)); };
    VectorIntrinsic ret = __vaddfp(v.mV, sVI);
    return Vector3(ret);
}

template<VectorAxis INDEX>
__forceinline Vector3 operator - (Vector3::InParam v, VecFloatRef<INDEX> s)
{
    VectorIntrinsic sVI;
    { sVI = __vspltw(s.mV, (int)(INDEX)); };
    VectorIntrinsic ret = __vsubfp( v.mV, sVI );
    return Vector3(ret);
}

template<VectorAxis INDEX>
__forceinline Vector3 operator + (VecFloatRef<INDEX> s, Vector3::InParam v)
{
    VectorIntrinsic sVI;
    { sVI = __vspltw(s.mV, (int)(INDEX)); };
    VectorIntrinsic ret = __vaddfp(v.mV, sVI);
    return Vector3(ret);
}

template<VectorAxis INDEX>
__forceinline Vector3 operator - (VecFloatRef<INDEX> s, Vector3::InParam v)
{
    VectorIntrinsic sVI;
    { sVI = __vspltw(s.mV, (int)(INDEX)); };
    VectorIntrinsic ret = __vsubfp( sVI, v.mV );
    return Vector3(ret);
}

__forceinline Vector3& operator *= (Vector3& v, VecFloatRefIndex::InParam a)
{
    VectorIntrinsic aVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(a.mIndex))), 0); aVI = __vperm(a.mV, a.mV, permConstant); };
    v.mV = __vmulfp((v.mV), (aVI));;
    return v;
}

__forceinline Vector3& operator /= (Vector3& v, VecFloatRefIndex::InParam a)
{
    VectorIntrinsic aVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(a.mIndex))), 0); aVI = __vperm(a.mV, a.mV, permConstant); };
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(aVI);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (aVI), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (aVI), (vOne))), (secondEstimate)); }; v.mV = __vmulfp((reciprocal), (v.mV)); };
    return v;
}

__forceinline Vector3& operator += (Vector3& v, VecFloatRefIndex::InParam a)
{
    VectorIntrinsic aVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(a.mIndex))), 0); aVI = __vperm(a.mV, a.mV, permConstant); };
    v.mV = __vaddfp(v.mV, aVI);
    return v;
}

__forceinline Vector3& operator -= (Vector3& v, VecFloatRefIndex::InParam a)
{
    VectorIntrinsic aVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(a.mIndex))), 0); aVI = __vperm(a.mV, a.mV, permConstant); };
    v.mV = __vsubfp( v.mV, aVI );
    return v;
}

__forceinline Vector3 operator * (Vector3::InParam v, VecFloatRefIndex::InParam s)
{
    VectorIntrinsic result;
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    result = __vmulfp((v.mV), (sVI));;
    return Vector3(result);
}

__forceinline Vector3 operator * (VecFloatRefIndex::InParam s, Vector3::InParam v)
{
    VectorIntrinsic result;
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    result = __vmulfp((sVI), (v.mV));;
    return Vector3(result);
}

__forceinline Vector3 operator / (Vector3::InParam v, VecFloatRefIndex::InParam s)
{
    VectorIntrinsic result;
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(sVI);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (sVI), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (sVI), (vOne))), (secondEstimate)); }; result = __vmulfp((reciprocal), (v.mV)); };
    return Vector3(result);
}

__forceinline Vector3 operator + (Vector3::InParam v, VecFloatRefIndex::InParam s)
{
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    VectorIntrinsic ret = __vaddfp(v.mV, sVI);
    return Vector3(ret);
}

__forceinline Vector3 operator - (Vector3::InParam v, VecFloatRefIndex::InParam s)
{
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    VectorIntrinsic ret = __vsubfp( v.mV, sVI );
    return Vector3(ret);
}

__forceinline Vector3 operator + (VecFloatRefIndex::InParam s, Vector3::InParam v)
{
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    VectorIntrinsic ret = __vaddfp(v.mV, sVI);
    return Vector3(ret);
}

__forceinline Vector3 operator - (VecFloatRefIndex::InParam s, Vector3::InParam v)
{
    VectorIntrinsic sVI;
    { ::rw::math::vpu::VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(s.mIndex))), 0); sVI = __vperm(s.mV, s.mV, permConstant); };
    VectorIntrinsic ret = __vsubfp( sVI, v.mV );
    return Vector3(ret);
}

// =====================================================================================
//  Vector-Vector operators
// =====================================================================================

// The Xenon expansions of the VecFloat operator set.
__forceinline Vector3 operator * (Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic ret;
    ret = __vmulfp((a.mV), (b.mV));;
    return Vector3( ret );
}

__forceinline Vector3 operator / (Vector3::InParam a, Vector3::InParam b)
{
    VectorIntrinsic ret;
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(b.mV);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (b.mV), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (b.mV), (vOne))), (secondEstimate)); }; ret = __vmulfp((reciprocal), (a.mV)); };
    return Vector3( ret );
}

__forceinline Vector3 operator - (Vector3::InParam v)
{
    VectorIntrinsic result;
    { ::rw::math::vpu::VectorIntrinsic signMask; signMask = __vspltisw(-1); signMask = __vslw(signMask, signMask);; result = __vxor(v.mV, signMask); };
    return Vector3(result);
}

__forceinline Vector3& operator += (Vector3& v, Vector3::InParam b)
{
    v.mV = __vaddfp(v.mV, b.mV);
    return v;
}

__forceinline Vector3& operator -= (Vector3& v, Vector3::InParam b)
{
    v.mV = __vsubfp( v.mV, b.mV );
    return v;
}

__forceinline Vector3& operator *= (Vector3& v, Vector3::InParam b)
{
    v.mV = __vmulfp((v.mV), (b.mV));;
    return v;
}

__forceinline Vector3& operator /= (Vector3& v, Vector3::InParam b)
{
    { ::rw::math::vpu::VectorIntrinsic reciprocal; { ::rw::math::vpu::VectorIntrinsic secondEstimate; { ::rw::math::vpu::VectorIntrinsic estimate, vOne; estimate = __vrefp(b.mV);; vOne = __vcfsx(__vspltisw(1), 0); ; secondEstimate = __vmaddfp((estimate), (__vnmsubfp((estimate), (b.mV), (vOne))), (estimate)); }; ::rw::math::vpu::VectorIntrinsic vOne; vOne = __vcfsx(__vspltisw(1), 0); ; reciprocal = __vmaddfp((secondEstimate), (__vnmsubfp((secondEstimate), (b.mV), (vOne))), (secondEstimate)); }; v.mV = __vmulfp((reciprocal), (v.mV)); };
    return v;
}

__forceinline Vector3 operator - (Vector3::InParam a,Vector3::InParam b)
{
    return Vector3(__vsubfp( a.mV, b.mV ));
}

__forceinline Vector3 operator + (Vector3::InParam a, Vector3::InParam b)
{
    return Vector3( __vaddfp(a.mV, b.mV) );
}

// =====================================================================================
//  void out-param variants -- thin wrappers over the value-returning forms
// =====================================================================================

inline void Negate(Vector3::InParam vec, Vector3& result)             { result = Negate(vec); }
inline void Mult(Vector3::InParam vec, VecFloat::InParam scalar, Vector3& result) { result = Mult(vec, scalar); }
template<VectorAxis INDEX>
inline void Mult(Vector3::InParam vec, VecFloatRef<INDEX> scalar, Vector3& result) { result = Mult(vec, scalar); }
inline void Mult(Vector3::InParam vec, VecFloatRefIndex::InParam scalar, Vector3& result) { result = Mult(vec, scalar); }
inline void Divide(Vector3::InParam v, VecFloat::InParam s, Vector3& result) { result = Divide(v, s); }
template<VectorAxis INDEX>
inline void Divide(Vector3::InParam v, VecFloatRef<INDEX> s, Vector3& result) { result = Divide(v, s); }
inline void Divide(Vector3::InParam v, VecFloatRefIndex::InParam s, Vector3& result) { result = Divide(v, s); }
inline void Add(Vector3::InParam a, Vector3::InParam b, Vector3& result) { result = Add(a, b); }
inline void Subtract(Vector3::InParam a, Vector3::InParam b, Vector3& result) { result = Subtract(a, b); }
inline void Cross(Vector3::InParam a, Vector3::InParam b, Vector3& result) { result = Cross(a, b); }
inline void Mult(Vector3::InParam a, Vector3::InParam b, Vector3& result) { result = Mult(a, b); }
inline void Normalize(Vector3::InParam v, Vector3& result) { result = Normalize(v); }
inline void Lerp(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t, Vector3& result) { result = Lerp(v0, v1, t); }
template<VectorAxis INDEX>
inline void Lerp(Vector3::InParam v0, Vector3::InParam v1, VecFloatRef<INDEX> t, Vector3& result) { result = Lerp(v0, v1, VecFloat(t)); }
inline void Lerp(Vector3::InParam v0, Vector3::InParam v1, VecFloatRefIndex::InParam t, Vector3& result) { result = Lerp(v0, v1, VecFloat(t)); }
inline void NLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t, Vector3& result) { result = NLerp(v0, v1, t); }
template<VectorAxis INDEX>
inline void NLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloatRef<INDEX> t, Vector3& result) { result = NLerp(v0, v1, VecFloat(t)); }
inline void NLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloatRefIndex::InParam t, Vector3& result) { result = NLerp(v0, v1, VecFloat(t)); }
inline void Dot(Vector3::InParam a, Vector3::InParam b, VecFloat& r) { r = Dot(a, b); }

// SLerp (all overloads) -- DECLARATION-ONLY + FLAGGED: the value-returning SLerp(v0,v1,t)
// these forward to is a SinCos-driven great-circle interpolation; SinCos/ACos are not
// committed in this cluster.
void SLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloat::InParam t, Vector3& result);          // FLAGGED: SinCos
template<VectorAxis INDEX>
void SLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloatRef<INDEX> t, Vector3& result);          // FLAGGED: SinCos
void SLerp(Vector3::InParam v0, Vector3::InParam v1, VecFloatRefIndex::InParam t, Vector3& result);   // FLAGGED: SinCos

}
}
}
