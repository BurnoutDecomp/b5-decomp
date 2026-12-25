#ifndef SDKS_PACKAGES_ICE_ICEMATH_HPP
#define SDKS_PACKAGES_ICE_ICEMATH_HPP

#include "types.hpp"
#include "rw/math/vpu/types.h"   // rw::math::vpu::Vector3 / Vector4 / Matrix44
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"   // rw::math::vpu::Min / Max
#include "rw/core/stdc/stdc.h"   // rw::core::stdc::MemCompare (ICEMath::MemCmp)
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (SetFromVecFloat)

#define CGS_ARTIST_ICEMATH_HPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\ice\\ICEMath.hpp"

// ============================================================================
// SDKs/Packages/ICE/ICEMath.hpp
//
// ICE::ICEMath -- the ICE camera-take scalar/vector/angle math surface
// (rounding, clamping, int<->float conversion, trig over the fixed-point
// ICE::Angle, the 4x4 ICE Matrix4 identity/affine-inverse, and the printf-style
// StringPrintf formatter). The bodies live in the ICE math TU
// (SDKs/Packages/ICE/ICEMath.cpp); the per-TU `cl /c` gate does not link, so the
// non-trivial entry points are DECLARATION-ONLY here.
//
// HISTORY: grown in place from the keystone minimal slice (which declared exactly
// Round(f32) / Clamp(f32,f32,f32) inline / IntToFloat(s32), the surface the
// committed ICEData.cpp bodies call) to the full DWARF ICEMath API. The keystone
// call sites -- ICEMath::Round and ICEMath::Clamp(f32,f32,f32) -- keep their exact
// original signatures, so ICEData.cpp / ICEDataEnums.cpp still compile unchanged.
//
// The full free-function set, the ICE constants, and `struct ICE::Angle` come from
// references/DecFIGS/dwarfdump/SDKs/Packages/ICE/ICEMath.hpp (gated on the X360
// ledger). Only the entry points the X360 build attests are reconstructed with
// bodies in the sibling .cpp; the remaining DWARF declarations are surfaced so a
// using-TU can extend without re-homing ICEMath.
//
// `Matrix4` is ICE's own row-major 4x4 float matrix (64 bytes, four 16-byte rows),
// distinct from the renderware rw::math::vpu::Matrix44 the conversion helpers map
// to/from. We model it on the rwmath VPU vector lanes to keep the 16-byte SIMD
// row alignment the X360 asm relies on (lvx128/stvx128 on 16-aligned rows).
// ============================================================================

namespace ICE
{
    // ICE's row-major 4x4 float matrix: four 16-byte-aligned rows (Vector4 lanes).
    // Layout matches the X360 take-matrix the lvx128/stvx128 idiom walks at stride
    // 16. Named `Matrix4` per the DWARF (ICEMath::Identity / RotateX / ... take a
    // `Matrix4*`); kept distinct from rw::math::vpu::Matrix44.
    typedef rw::math::vpu::Vector3 Vector3;
    typedef rw::math::vpu::Vector4 Vector4;
    typedef rw::math::vpu::Matrix44 Matrix44;

    struct CGS_ALIGN(16) Matrix4
    {
        Vector4 maRows[4];

        // DWARF: ICECameraMover::Construct calls SetIdentity on its matrix. ARTIST builds the rows from four Vector3
        // temporaries there (0x8252B88C..0x8252B920), as in ICEMath::Identity.
        __forceinline void SetIdentity()   // always_inline in the SDK, as rw::math::vpu::Matrix44Affine's
        {
            const Vector3 lRow0(1.0f, 0.0f, 0.0f);
            const Vector3 lRow1(0.0f, 1.0f, 0.0f);
            const Vector3 lRow2(0.0f, 0.0f, 1.0f);
            const Vector3 lRow3(0.0f, 0.0f, 0.0f);
            maRows[0].mV = lRow0.mV;
            maRows[1].mV = lRow1.mV;
            maRows[2].mV = lRow2.mV;
            maRows[3].mV = lRow3.mV;
        }
    };

    // VecFloat: a scalar broadcast through a SIMD float register (DWARF ICEMath.hpp:101 names
    // rw::math::vpu::VecFloat). The X360 build passes it in a vector register (the asm splats lane 0).
    typedef rw::math::vpu::VecFloat VecFloat;

    // --- ICE angle/distance constants ---------------------------------------
    // DWARF ICEMath.hpp:51..:55: header constants, one internal copy per unit (this unit's: 0x8207A934, A938, A93C, A940).
    const f32 TWO_PI_ANGLE = 65536.0f;      // the full circle in the u16 fixed-point Angle unit
    const f32 TWO_PI_DEG   = 360.0f;
    const f32 TWO_PI       = 6.2831855f;
    const s32 ICE_FPS      = 30;
    const f32 MILE         = 1.609344f;     // kilometres

    // ------------------------------------------------------------------------
    // ICE::Angle -- a u16 fixed-point angle. The full circle is 65536, so the
    // unit is 2*pi/65536 radians. Stored as the raw u16; conversions are inline
    // where the rule is exact and owned here, out-of-line (SetFromVecFloat) where
    // the body lives in the TU.
    // ------------------------------------------------------------------------
    struct Angle
    {
    public:
        Angle() : mu16Angle(0) {}
        Angle(u16 lu16Angle) : mu16Angle(lu16Angle) {}
        // Construct from a float radians value (delegates to SetFromVecFloat,
        // defined in the TU). DECLARATION-ONLY.
        explicit Angle(f32 lfRadians);

        operator u16() const { return mu16Angle; }
        Angle operator-() const { return Angle((u16)(0u - mu16Angle)); }
        Angle& operator=(u16 lu16Angle) { mu16Angle = lu16Angle; return *this; }

        // mu16Angle * (2*pi/65536). Exact, owned here -> inline.
        f32 ConvertToFloatRad() const
        {
            return ((f32)mu16Angle / TWO_PI_ANGLE) * TWO_PI;
        }

        // Set this angle from a radians value carried in a VecFloat (x lane). DWARF ICEMath.hpp:101 declares it in
        // the class and its body (local lfTemp :103, assert :107) is in the header: ARTIST keeps one out-of-line
        // copy, 0x8252A948 (264 B), and expands it elsewhere. The header sees TWO_PI_ANGLE only as the extern
        // declaration above, so the bound is a memory load (0x8207A934) and the (1/360) * TWO_PI_ANGLE product is
        // not folded (fmuls by flt_82004920, then by the loaded bound).
        //   degrees = radians * 57.29578f   vmulfp128 against the splat of flt_8207A908 (0x42652EE1)
        //   revs    = degrees * (1/360)     flt_82004920 == 0x3B360B61
        //   angle   = revs * TWO_PI_ANGLE   asserted < TWO_PI_ANGLE, then wrapped by adding TWO_PI_ANGLE when the
        //                                   input is negative (vcmpgtfp128. 0 > radians), truncated by fctidz and
        //                                   stored through its low halfword (lhz +6 off the stfd).
        // The degrees factor is the image's word, not 180 / pi (which folds to 0x42652EE0, one ulp low).
        void SetFromVecFloat(VecFloat lVecFloatIn)
        {
            f32 lfTemp = (lVecFloatIn * rw::math::fpu::RADIANS_TO_DEGREES).GetFloat() / TWO_PI_DEG;
            lfTemp *= TWO_PI_ANGLE;
            CGS_ASSERT_AT(lfTemp < TWO_PI_ANGLE, "lfTemp<TWO_PI_ANGLE", CGS_ARTIST_ICEMATH_HPP_FILE, 107);
            if (0.0f > lVecFloatIn)
            {
                lfTemp += TWO_PI_ANGLE;
            }
            mu16Angle = static_cast<u16>(lfTemp);
        }

    private:
        u16 mu16Angle;
    };

namespace ICEMath
{
    // === Scalar conversion / rounding =======================================

    // Signed-int to float and back (DWARF ICEMath.hpp:154 / :143). Plain numeric casts -> inline.
    inline f32 IntToFloat(s32 liValue)
    {
        return (f32)liValue;
    }
    inline s32 FloatToInt(f32 lfValue)
    {
        return (s32)lfValue;
    }

    // DWARF ICEMath.hpp:270 / :271 (Floor's local t): toward zero, and the true floor on top of it. PS3 attributes the
    // `trunc > a -> - 1.0f` step of every rounding to :271; ARTIST has it inside Round (0x8252AAD0..0x8252AB04).
    inline f32 Truncate(f32 a)
    {
        return IntToFloat(FloatToInt(a));
    }
    inline f32 Floor(f32 a)
    {
        f32 t = Truncate(a);
        if (t > a)
            t -= 1.0f;
        return t;
    }

    // Round-to-nearest: truncate toward zero, bias down for an already-larger result (a true floor), then +1 when the
    // fractional part is >= 0.5. Keystone call site: ICEElementDescription::Prepare (0x8252F120, the only caller).
    // Header-defined: DWARF lists Round's local `floor` under ICEMath.hpp:273 (_compile/BrnICEUnity.cpp:1418), i.e. the
    // body lives in the header. ARTIST still keeps one out-of-line copy (0x8252AAD0); the XDK emits it from this
    // inline definition. A callee defined in a header has no usable register footprint for its caller, which is why
    // ARTIST's Prepare keeps lfSlotsTotal in the saved f31 across the call (0x8252F114).
    inline f32 Round(f32 a)
    {
        f32 floor = Floor(a);
        if ((a - floor) < 0.5f)
            return floor;
        return floor + 1.0f;
    }


    // ICEMath.hpp:274 (DWARF: parameter f, locals frac / ret; _compile/BrnICEUnity.cpp:1449). ARTIST
    // holds no out-of-line copy: the rounding sits inside every caller (ICETake::GetValueInt's two
    // overloads 0x8252C120 / 0x8252F8F0, ICEElementDescription::Prepare, ...), so it is header-inline.
    inline s32 RoundFloatToInt(f32 f)
    {
        f32 frac = f - Floor(f);
        s32 ret = FloatToInt(f);
        return (frac < 0.5f) ? ret : ret + 1;
    }
    inline u32 FloatToUInt(f32 lfValue)
    {
        return (u32)lfValue;
    }

    // === Absolute value / clamp / min-max ===================================

    inline s32 Abs(s32 liValue) { return liValue < 0 ? -liValue : liValue; }
    inline f32 Abs(f32 lfValue) { return lfValue < 0.0f ? -lfValue : lfValue; }

    // Clamp lfValue into [lfLo, lfHi]. KEYSTONE SIGNATURE: ICEData.cpp's Prepare asserts call this
    // exact overload; do not change it. DWARF ICEMath.hpp:264: the body calls rw::math::vpu::Max<float>
    // and Min<float> (SetFadeColor's call list, ICECamera.cpp:104, names both under ICEMath::Clamp);
    // ARTIST ICECamera::SetFadeColor 0x8252B500 clamps each channel with two fsels, `fsel(-x, 0, x)`
    // (Max(0, x)) then `fsel(255 - v, v, 255)` (Min(255, v)): the scalar.h specialisations
    // (detail/scalar_operation_platform_inline.h), as the s32 form below.
    inline f32 Clamp(f32 lfValue, f32 lfLo, f32 lfHi)
    {
        return rw::math::vpu::Min(lfHi, rw::math::vpu::Max(lfLo, lfValue));
    }
    // DWARF ICEMath.hpp:125 `int32_t Clamp(int32_t, int32_t, int32_t)`; ARTIST ICEChannel::IsHardCut 0x8252F5C8 inlines it
    // with the early-out for an empty range (DWARF lists rw::math::vpu::Min<int32_t> among IsHardCut's calls).
    inline s32 Clamp(s32 liValue, s32 liLo, s32 liHi)
    {
        if (liHi < liLo)
            return liValue;
        return rw::math::vpu::Min(liHi, rw::math::vpu::Max(liLo, liValue));
    }

    // Max @0x8252D658 / Min: simple comparisons. Max(s32) has a TU body (matched
    // to the X360 asm); Max/Min(f32) are declared from the DWARF surface.
    s32 Max(s32 liA, s32 liB);   // body in ICEMath.cpp
    f32 Max(f32 lfA, f32 lfB);
    f32 Min(f32 lfA, f32 lfB);

    // liA modulo liB in [0, liB), 0 for an empty range. ARTIST expands it in ICEController::JoyHandler (the interval menu's
    // discreet elements, 0x8253E9D8..0x8253EA10).
    inline s32 SignedMod(s32 liA, s32 liB)
    {
        if (liB > 0)
        {
            while (liA < 0)
                liA = liB + liA;
            return liA % liB;
        }
        return 0;
    }

    // === Trig over the fixed-point ICE::Angle ===============================
    // Sin @0x8252AA50 / Cos: angle -> revolutions (*1/65536) -> radians (*2*pi),
    // then the platform XMVectorSin/Cos polynomial. DECLARATION-ONLY (TU bodies).
    f32 Sin(Angle leAngle);
    f32 Cos(Angle leAngle);

    // SinCos @0x82531600: fills *lpfSin and *lpfCos for an Angle in one pass.
    // DECLARATION-ONLY (TU body).
    void SinCos(f32* lpfSin, f32* lpfCos, Angle leAngle);

    // ATan @0x8252ABD8: atan2(lfY, lfX) -> ICE::Angle. The divisor comes FIRST (f1) and the
    // dividend second (f2) -- the asm's order; see the TU body.
    Angle ATan(f32 lfX, f32 lfY);

    // Sqrt: inlined at every console call site (no standalone symbol). TU body.
    f32 Sqrt(f32 lfValue);

    // === String helpers =====================================================
    s32 StrLen(const char* lpcString);          // DECLARATION-ONLY

    // printf-style formatter -> writes into lpcBuffer. Forwards the va-list to the
    // rwcore Vsprintf. DECLARATION-ONLY (TU body).
    void StringPrintf(char* lpcBuffer, const char* lpcFormat, ...);

    // === Vector3 helpers (DECLARATION-ONLY; surfaced from the DWARF) =========
    void  Copy(Vector3* lpDst, const Vector3* lpSrc);
    // DWARF ICEMath.hpp:287, :297, :304, :313, :319: header inlines over rwmath's Vector3 operations; ARTIST expands them in
    // ICECameraMover::UpdateForwardVector (0x82533C60..0x82533D58) and keeps no copy.
    inline void Normalize(Vector3* lpDst, const Vector3* lpSrc) { *lpDst = rw::math::vpu::Normalize(*lpSrc); }
    inline f32  Dot(const Vector3* lpA, const Vector3* lpB) { return rw::math::vpu::Dot(*lpA, *lpB); }
    void  Cross(Vector3* lpDst, const Vector3* lpA, const Vector3* lpB);
    inline void Add(Vector3* lpDst, const Vector3* lpA, const Vector3* lpB) { *lpDst = *lpA + *lpB; }
    void  Sub(Vector3* lpDst, const Vector3* lpA, const Vector3* lpB);
    inline void Scale(Vector3* lpDst, const Vector3* lpSrc, f32 lfScale) { *lpDst = rw::math::vpu::Mult(*lpSrc, lfScale); }
    inline void ScaleAdd(Vector3* lpDst, const Vector3* lpA, const Vector3* lpB, f32 lfScale)
    {
        *lpDst = *lpA + rw::math::vpu::Mult(*lpB, lfScale);
    }
    f32   Length(const Vector3* lpVec);
    f32   DistBetween(const Vector3* lpA, const Vector3* lpB);
    // ICEMath.hpp:281: ARTIST calls rw::core::stdc::MemCompare itself (ICETakeData::operator== inlined in
    // ICETake::DataChanged, 0x825340E4) and holds no MemCmp of its own: a header-inline forwarder.
    inline s32 MemCmp(const void* lpA, const void* lpB, u32 luSize)
    {
        return rw::core::stdc::MemCompare(lpA, lpB, luSize);
    }
    void  Vector3ToVector4(Vector3 lvSrc, Vector4& lrDst, f32 lfW);

    // === Matrix4 (the ICE 4x4) ==============================================
    // Identity @0x8252AB30: write the 4x4 identity into *lpMatrix. TU body.
    void Identity(Matrix4* lpMatrix);

    // InvertTransformationMatrix @0x8252CAF0: invert an affine transform
    // (transpose the 3x3 rotation, negate-and-rotate the translation). TU body.
    void InvertTransformationMatrix(Matrix4* lpDst, const Matrix4* lpSrc);

    void RotateX(Matrix4* lpDst, const Matrix4* lpSrc, Angle leAngle);   // DECL-ONLY
    void RotateY(Matrix4* lpDst, const Matrix4* lpSrc, Angle leAngle);   // DECL-ONLY
    void RotateZ(Matrix4* lpDst, const Matrix4* lpSrc, Angle leAngle);   // DECL-ONLY

    // === Camera / lens ======================================================
    const f32 ASPECT_X  = 1.33f;   // DWARF ICEMath.hpp:376; 0x8207A944
    const f32 LENS_BASE = 12.0f;   // DWARF ICEMath.hpp:377; 0x8207A948
    // DWARF ICEMath.hpp:379, a header inline: ICECameraMover::UpdateLens expands it (0x8252E5C4 loads the folded product,
    // 0x8207B1F8 == 0x417F5C2A), and every unit with this header holds ASPECT_X and LENS_BASE (0x820C0E54, 0x820C0E58).
    inline Angle ConvertLensLengthToFovAngle(f32 lfLensLength)
    {
        return ATan(lfLensLength, LENS_BASE * ASPECT_X);
    }

    // === Angle <-> unit conversions =========================================
    namespace Angles
    {
        // DegToAng @0x8252D668: degrees -> the u16 Angle unit. TU body.
        Angle DegToAng(f32 lfDegrees);

        f32   RadToDeg(f32 lfRadians);   // DECL-ONLY
        f32   RevToRad(f32 lfRevs);      // DECL-ONLY
        Angle RevToAng(f32 lfRevs);      // DECL-ONLY
        f32   AngToDeg(Angle leAngle);   // TU body (the ICECameraMover::UpdateLens expansion)
        f32   AngToFloat(Angle leAngle); // DECL-ONLY
    }

    f32 FixToFloat(Angle leAngle);   // DECL-ONLY
}
}

#endif // SDKS_PACKAGES_ICE_ICEMATH_HPP
