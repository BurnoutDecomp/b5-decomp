// ============================================================================
// SDKs/Packages/ICE/ICEMath.cpp
//
// ICE::ICEMath -- the ICE camera-take math TU. Reconstructed per-function from the
// X360 ARTIST 2007-02 build (class:ICE::ICEMath / ICE::ICEMath::Angles /
// ICE::Angle, plus the StringPrintf body in this source's DecFIGS TU) for semantic
// parity (not byte-matching). The header was grown to the full DWARF surface; the
// bodies for the attested entry points land here.
//
// FIXED-POINT ANGLE MODEL: ICE::Angle is a u16 where the full circle is 65536, so
// 1 unit == 2*pi/65536 radians == 360/65536 degrees. The console build does the
// trig in SIMD lanes (the value broadcast through a vector register); the parity
// reconstruction performs the identical scalar arithmetic, since only lane 0 is
// observed at the call sites.
//
// PLATFORM TRIG NOTE: Sin / Cos / SinCos route the angle (after scaling to
// radians) through the X360 XMVector{Sin,Cos} polynomial approximations, whose
// coefficient tables live in .rodata that is NOT in the per-function exports (see
// the FLAGs below). Those tables cannot be recovered, so the polynomial is modelled
// with the C library's sin/cos -- semantically equivalent to the intended result,
// flagged where it diverges from a byte-exact reproduction.
// ============================================================================

#include "SDKs/Packages/ICE/ICEMath.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "rw/core/stdc/stdc.h"                        // rw::core::stdc::Vsprintf

#include "SDKs/EATech/include/rw/math/vpu/trig.h"     // rw::math::vpu::ATan2
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero
#include "rw/math/vpu/matrix44affine_operation.h"   // Transpose / Mult of Matrix44Affine
#include "SDKs/XboxMath/XMVectorSinCos.h"             // xboxmath.h
#include <cmath>     // std::sin / std::cos / std::sqrt / std::fma (XMVector stand-ins; the ATan refinement)
#include <cstdarg>   // va_list (StringPrintf)

namespace ICE
{
// ICE::Angle::SetFromVecFloat @0x8252A948 is defined in ICEMath.hpp (DWARF ICEMath.hpp:101 / :103).
// Angle(f32 radians) ctor: same path as SetFromVecFloat.
Angle::Angle(f32 lfRadians)
{
    // ARTIST 0x8252D690 broadcasts the input scalar before converting it.
    SetFromVecFloat(VecFloat(__vspltw(__lvlx(&lfRadians, 0), 0)));
}

namespace ICEMath
{
// Round @0x8252AAD0 is header-inline in ICEMath.hpp (DWARF ICEMath.hpp:273); its out-of-line copy is emitted from there.

// ===========================================================================
// Max  @0x8252D658  -- integer max: (a > b) ? a : b.
// ===========================================================================
s32 Max(s32 liA, s32 liB)
{
    return (liA > liB) ? liA : liB;
}

// ===========================================================================
// Sin  @0x8252AA50
//
// Sine of a fixed-point ICE::Angle. Zero selects 0 radians. Otherwise:
//   revs    = angle * (1/65536)     (flt_8207ACF0 = 0.000015258789)
//   radians = revs  * TWO_PI        (flt_82001C94 = 6.2831855)
//   result  = XMVectorSin(radians)
//
// ===========================================================================
f32 Sin(Angle leAngle)
{
    const u16 lu16Angle = (u16)leAngle;
    const f32 lfRadians = lu16Angle == 0 ? 0.0f :
        ((f32)lu16Angle * (1.0f / 65536.0f)) * 6.2831855f;   // the literal pool, 0x82001C94
    return ::XMVectorSin(::XMVectorReplicate(lfRadians)).x;
}

// ===========================================================================
// Cos  @ (companion to Sin; same angle->radians scaling, XMVectorCos).
//
// Not in the per-function export scope of this slice, but declared in the surface
// and trivially the cosine companion. FLAG: same un-recovered XMVectorCos table.
// ===========================================================================
f32 Cos(Angle leAngle)
{
    const u16 lu16Angle = (u16)leAngle;
    const f32 lfRadians = ((f32)lu16Angle * (1.0f / 65536.0f)) * 6.2831855f;   // the literal pool, 0x82001C94
    return std::cos(lfRadians);   // FLAG: XMVectorCos poly table un-recovered
}

// ===========================================================================
// SinCos  @0x82531600
//
// Compute sine and cosine of an ICE::Angle in one pass, writing *lpfSin / *lpfCos.
// The angle is scaled to radians exactly as in Sin (zero short-circuits the scale
// to 0 radians), then rwmath's paired SinCos (XMVectorSinCos, expanded at 0x82531650..0x825317EC); the two
// results are packed into one vector (0x825317F0..0x825317F8) and read back as floats.
// ===========================================================================
void SinCos(f32* lpfSin, f32* lpfCos, Angle leAngle)
{
    const u16 lu16Angle = (u16)leAngle;
    const f32 lfRadians = lu16Angle == 0 ? 0.0f :
        ((f32)lu16Angle * (1.0f / 65536.0f)) * 6.2831855f;   // the literal pool, 0x82001C94
    VecFloat lSin, lCos;
    rw::math::vpu::SinCos(lfRadians, lSin, lCos);
    const Vector4 lSinCos(lSin, lCos, rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero());
    *lpfSin = lSinCos.GetX();
    *lpfCos = lSinCos.GetY();
}

// ===========================================================================
// ATan  @0x8252ABD8
//
// The four-quadrant arctangent of (lfY / lfX) into an ICE::Angle -- atan2(lfY, lfX). The FIRST
// argument (f1) is the divisor, the SECOND (f2) the dividend; the DWARF's signature is the bare
// `ATan(float32_t, float32_t)` (ICEMath.hpp:461), so the order is the asm's:
//   0x8252ABFC..0x8252AC2C  x = splat(f1), y = splat(f2); 1.0 = vcfsx(vspltisw 1); the sign mask
//                           0x80000000 = vslw(vspltisw -1, itself)
//   0x8252AC38  e  = vrefp(x)                            (rule 5: modelled as the rounded 1 / x)
//   0x8252AC70  t  = -(e * x - 1)                        vnmsubfp, one rounding
//   0x8252AC74  r  = e * t + e                           vmaddfp, one rounding (ONE refinement step)
//   0x8252AC78  q  = y * r + 0                           vmaddcfp128 against vspltisw128 0
//   0x8252AC7C  a  = XMVectorATan(q)                     bl 0x821F0A70 (SDKs/XboxMath/XMVectorATan.h)
//   0x8252AC84  s  = y & 0x80000000
//   0x8252ACA0  a1 = (pi | s) + a                        vor, vaddfp (pi = flt_8207A90C == 0x40490FDB)
//   0x8252ACB4  a  = (0 > x) ? a1 : a                    vcmpgtfp128 / vsel
//   0x8252ACB8  a  = (0 == x) ? (pi/2 | s) : a           vcmpeqfp128 / vsel (flt_8207A914 == 0x3FC90FDB)
//   0x8252ACBC  Angle::SetFromVecFloat(a)
// Every lane carries the same splat, so this is the one lane.
//
// ⭐ REWRITTEN 2026-09-27 (OWNERLIST lane L5). The body was `std::atan2(lfY, lfX)` under a FLAG
// that the XMVectorATan table was unrecoverable; SDKs/XboxMath/XMVectorATan.h has since been read
// out of the image and validated against the console's words, and std::atan2 is not it. The
// parameter names were also the wrong way round for the asm (a caller writing ATan(y, x) got
// atan2(x, y)): the only live caller, ICECameraMover::UpdateLens via ConvertLensLengthToFovAngle,
// passes the lens length first and the lens base second (0x8252E5C4..0x8252E5D8), which is
// atan(base / length) -- the half-angle -- only in this order.
// ===========================================================================
Angle ATan(f32 lfX, f32 lfY)
{
    // DWARF ICEMath.hpp:463 (the local; BrnICEUnity.cpp:1811). ARTIST expands rwmath's ATan2 (0x8252AC04..0x8252ACB8).
    Angle lReturnTemp;
    lReturnTemp.SetFromVecFloat(rw::math::vpu::ATan2(lfY, lfX));
    return lReturnTemp;
}

// ===========================================================================
// ConvertLensLengthToFovAngle (DWARF ICEMath.hpp:379; a header inline with no ARTIST symbol)
//
// Its one expansion is ICECameraMover::UpdateLens @0x8252E548: `lfs f2, flt_8207B1F8 ; bl ATan`
// with the (clamped) lens length in f1 -- so the FOV angle is ATan(lens, 15.960001f). The word is
// flt_8207B1F8 == 0x417F5C2A, which is exactly 12.0f * 1.33f rounded to float (the literal 15.96f
// would be 0x417F5C29) -- consistent with the DWARF's LENS_BASE and ASPECT_X constants
// (ICEMath.hpp :16 / :19), whose split the image does not show, so the product is used as read.
// ===========================================================================
Angle ConvertLensLengthToFovAngle(f32 lfLensLength)
{
    const f32 KF_LENS_BASE_TIMES_ASPECT = 15.960001f;   // flt_8207B1F8 == 0x417F5C2A
    return ATan(lfLensLength, KF_LENS_BASE_TIMES_ASPECT);
}

// ===========================================================================
// Sqrt
//
// Square root of a non-negative scalar. Both call sites (ICEController::ToBubble's
// horizontal and full bubble radii) guard the argument with `> 0.0f` before calling,
// so the body has no domain check of its own.
//
// FLAG: no standalone symbol -- the console emits the platform square-root
// instruction inline at every call site, so there is nothing to reconstruct
// per-instruction. Modelled with the C library sqrt, the same mathematical function,
// exactly as Sin / Cos / ATan above model their inlined XMVector polynomials.
// ===========================================================================
f32 Sqrt(f32 lfValue)
{
    return (f32)std::sqrt(lfValue);
}

// ===========================================================================
// Identity  @0x8252AB30
//
// Write the 4x4 identity matrix into *lpMatrix. The asm stores four 16-byte rows
// built from the literals 1.0 (flt_82001C98) on the diagonal and 0.0
// (flt_82001CC0) elsewhere.
// ===========================================================================
void Identity(Matrix4* lpMatrix)
{
    const Vector3 row0(1.0f, 0.0f, 0.0f);
    const Vector3 row1(0.0f, 1.0f, 0.0f);
    const Vector3 row2(0.0f, 0.0f, 1.0f);
    const Vector3 row3(0.0f, 0.0f, 0.0f);
    lpMatrix->maRows[0].mV = row0.mV;
    lpMatrix->maRows[1].mV = row1.mV;
    lpMatrix->maRows[2].mV = row2.mV;
    lpMatrix->maRows[3].mV = row3.mV;
}

// ===========================================================================
// InvertTransformationMatrix  @0x8252CAF0
//
// Invert a rigid transform: the inverse translation times the transposed rotation, through rwmath's
// Transpose (0x8252CB44..0x8252CBA4) and Mult (0x8252CB94..0x8252CC20) of Matrix44Affine.
// ===========================================================================
void InvertTransformationMatrix(Matrix4* lpDst, const Matrix4* lpSrc)
{
    using namespace rw::math::vpu;
    Matrix44Affine lRotation;
    lRotation.xAxis.mV = lpSrc->maRows[0].mV;
    lRotation.yAxis.mV = lpSrc->maRows[1].mV;
    lRotation.zAxis.mV = lpSrc->maRows[2].mV;
    lRotation.wAxis.Set(0.0f, 0.0f, 0.0f);
    lRotation = Transpose(lRotation);

    Matrix44Affine lTranslation;
    lTranslation.SetIdentity();
    lTranslation.wAxis = -Vector3(lpSrc->maRows[3].mV);

    const Matrix44Affine lInverse = lTranslation * lRotation;
    lpDst->maRows[0].mV = lInverse.xAxis.mV;
    lpDst->maRows[1].mV = lInverse.yAxis.mV;
    lpDst->maRows[2].mV = lInverse.zAxis.mV;
    lpDst->maRows[3].mV = lInverse.wAxis.mV;
}

// ===========================================================================
// StringPrintf  @0x8252CC38
//
// printf-style formatter: spill the variadic args and forward to the rwcore
// vsprintf wrapper writing into lpcBuffer. The X360 body manually copies the GPR
// register-save area into a contiguous frame slot and passes its address as the
// va_list; on PC the standard va_start/va_end captures the same argument run.
//
// FLAG: rw::core::stdc::Vsprintf is the homed rwcore vararg entry point, declared
// in rw/core/stdc/stdc.h but its BODY is not yet reconstructed (rwcore stdc TU) --
// the per-TU `cl /c` gate compiles against the declaration; the forward is the
// faithful structure.
// ===========================================================================
void StringPrintf(char* lpcBuffer, const char* lpcFormat, ...)
{
    va_list lvaArgs;
    va_start(lvaArgs, lpcFormat);
    rw::core::stdc::Vsprintf(lpcBuffer, lpcFormat, lvaArgs);   // FLAG: Vsprintf body un-homed
    va_end(lvaArgs);
}

namespace Angles
{
// ===========================================================================
// DegToAng  @0x8252D668
//
// Convert degrees to the u16 Angle unit. The asm first scales degrees to radians
// (flt_8207A904 = 0.017453292 = pi/180), then hands the radians to
// Angle::SetFromVecFloat (which re-derives degrees->revs->angle units). So this is
// just: build a radians VecFloat from the degrees and delegate.
// ===========================================================================
Angle DegToAng(f32 lfDegrees)
{
    const f32 lfRadians = lfDegrees * (3.1415927f / 180.0f);
    return Angle(lfRadians);
}
// ===========================================================================
// AngToDeg (DWARF ICEMath.hpp:231; a header inline with no ARTIST symbol)
//
// Its expansion in ICECameraMover::UpdateLens (0x8252E5DC..0x8252E630): a zero angle is 0.0
// (`cmplwi ; bne`, flt_82001CC0), otherwise the u16 goes through extsw / fcfid / frsp and three
// separately rounded multiplies -- by 2^-16 (flt_8207ACF0 == 0x37800000), by 2pi (flt_82001C94 ==
// 0x40C90FDB) and by 180/pi (flt_8207A908 == 0x42652EE1). The zero test is an if / else with the
// 0.0f in the `==` arm (ARTIST's `bne` to the multiply arm, `fmr` of the preloaded zero in the other):
// the initialise-then-overwrite form puts the branch the other way round.
// ===========================================================================
f32 AngToDeg(Angle leAngle)
{
    const f32 KF_ANGLE_TO_REVS = 1.5258789e-05f;   // flt_8207ACF0 == 0x37800000 == 2^-16

    const u16 lu16Angle = static_cast<u16>(leAngle);
    f32 lfRadians;
    if (lu16Angle == 0)
    {
        lfRadians = 0.0f;
    }
    else
    {
        lfRadians = (static_cast<f32>(lu16Angle) * KF_ANGLE_TO_REVS) * 6.2831855f;   // the literal pool, 0x82001C94
    }
    return lfRadians * rw::math::fpu::RADIANS_TO_DEGREES;
}
} // namespace Angles

} // namespace ICEMath
} // namespace ICE
