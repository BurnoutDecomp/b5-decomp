#pragma once

// CgsNumeric polynomial helpers. Home per the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameShared/GameClasses/Numeric/CgsPolynomial.h):
//     extern const MaskScalar SolveQuadratic(VecFloat, VecFloat, VecFloat, VecFloat &, VecFloat &); // :47
// with locals lDenominatorValid (:50), lfSqrtTerm (:53), lSqrtTermValid (:56) and
// lfRecipDenominator (:59) (dwarfdump _compile/BrnTrafficUnity.cpp:7041).
//
// No out-of-line body exists in either build: it is a header inline. The ARTIST instance this was
// read from is the one TrafficEntityModule::GeneratePotentialLeapedAndStompedCarsOutput inlines at
// 0x8271F3DC..0x8271F4C8 (IDA prints classic vmaddfp/vnmsubfp operands in raw field order
// D,A,B,C, i.e. D = A*C + B and D = -(A*C - B)):
//   v0 = vcfsx(splat 2)                      2.0 (GetVecFloat_Two)
//   v7 = ~(a == 0)                           lDenominatorValid   (vcmpeqfp v7,v11,v13 ; vnot)
//   v0 = b*b - ((2*2)*a)*c                   lfSqrtTerm          (vmulfp128 x4 ; vsubfp)
//   v6 = (lfSqrtTerm >= 0)                   lSqrtTermValid      (vcmpgefp v6,v0,v13)
//   v9 = recip(2*a)                          lfRecipDenominator  (vrefp + two Newton steps)
//   v10 = (-1)*b                             -b                  (GetVecFloat_NegativeOne * b)
//   Sqrt(t) = t * rsqrt(t), 0 where t == 0   (vrsqrtefp + two Newton steps ; vsel on t == 0)
//   out0 = (-b + Sqrt(t)) * recip ; out1 = (-b - Sqrt(t)) * recip   (computed unconditionally)
//   return lDenominatorValid & lSqrtTermValid                        (vand v7,v7,v6)
// The caller reduces the mask with MaskScalar::GetBool (`vcmpeqfp. ; mfocrf ; extrwi 1,24`).
//
#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/types.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero / _Two / _NegativeOne
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"      // Reciprocal, Sqrt, the VecFloat compares

namespace CgsNumeric
{
    // The body in the SDK's own operations, in the order DWARF's caller lists them (_compile/BrnTrafficUnity.cpp:7354: Reciprocal,
    // CompNotEqual, GetVecFloat_NegativeOne, Sqrt, And). The mask is vcmpeqfp 0x8271F430 and vnot 0x8271F444.
    // __forceinline: ARTIST expands every use (0x8271F3DC, and six times each in the two swept sphere tests 0x8283EF50 and 0x8283DD00)
    // and holds no copy.
    __forceinline const rw::math::vpu::MaskScalar SolveQuadratic(VecFloat::InParam lfA, VecFloat::InParam lfB, VecFloat::InParam lfC,
                                                          VecFloat& lfOutX0, VecFloat& lfOutX1)
    {
        const rw::math::vpu::MaskScalar lDenominatorValid = CompNotEqual(lfA, rw::math::vpu::GetVecFloat_Zero());   // :50
        VecFloat         lfSqrtTerm = lfB * lfB - rw::math::vpu::GetVecFloat_Two() * rw::math::vpu::GetVecFloat_Two() * lfA * lfC;   // :53
        const rw::math::vpu::MaskScalar lSqrtTermValid = CompGreaterEqual(lfSqrtTerm, rw::math::vpu::GetVecFloat_Zero());   // :56
        const VecFloat   lfRecipDenominator = Reciprocal(rw::math::vpu::GetVecFloat_Two() * lfA);   // :59
        lfSqrtTerm = Sqrt(lfSqrtTerm);   // one root serves both solutions (vrsqrtefp 0x8271F460, 0x8283F424)
        lfOutX0 = (rw::math::vpu::GetVecFloat_NegativeOne() * lfB + lfSqrtTerm) * lfRecipDenominator;
        lfOutX1 = (rw::math::vpu::GetVecFloat_NegativeOne() * lfB - lfSqrtTerm) * lfRecipDenominator;
        return And(lDenominatorValid, lSqrtTermValid);
    }

    // DWARF :93: SolveQuadratic on component registers.
    __forceinline const rw::math::vpu::VectorIntrinsic SolveQuadraticSOA(rw::math::vpu::VectorIntrinsic lfA, rw::math::vpu::VectorIntrinsic lfB,
                                                                  rw::math::vpu::VectorIntrinsic lfC,
                                                                  rw::math::vpu::VectorIntrinsic& lfOutX0, rw::math::vpu::VectorIntrinsic& lfOutX1)
    {
        VecFloat lResult0, lResult1;
        rw::math::vpu::MaskScalar lValid = SolveQuadratic(VecFloat(lfA), VecFloat(lfB), VecFloat(lfC), lResult0, lResult1);
        lfOutX0 = lResult0.mV;
        lfOutX1 = lResult1.mV;
        return lValid.mV;
    }
}
