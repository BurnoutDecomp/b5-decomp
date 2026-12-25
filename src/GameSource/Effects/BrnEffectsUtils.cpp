// =============================================================================
// BrnEffectsUtils.cpp: the file's start-up constants (DWARF BrnEffectsUtils.cpp:31..:43) and the bodies the header
// only declares. The per-lane randomisers (RandomiseXYZ 0x82277EC8, RandomiseXYZW 0x82277FB8) are header-inline
// (BrnEffectsUtils.h:121 / :163).
// =============================================================================

#include "GameSource/Effects/BrnEffectsUtils.h"
#include "GameShared/GameClasses/Numeric/CgsTrig.h"
#include "GameSource/Effects/BrnEffectsDebrisColourRandomiser.h"   // DebrisColourRandomiser (the five statics defined below)

#include <cmath>   // floorf -- the vrfim in the sin/cos fold

namespace BrnEffects
{
namespace Utils
{

// =============================================================================================
// Vector3Randomiser::Prepare / ::RandomInterpolate -- ⭐ BODIED 2026-09-06 (spark-producer wave).
//
// Both were declared-only ("owned by other TUs"), which is not quite the situation: the console
// emits NO out-of-line symbol for either (the ledger has exactly three Randomiser addresses, all
// of them the per-component RandomiseXYZ/XYZW/Randomise), so they are header inlines there and a
// caller could never have linked against the declaration. They are recovered from the site that
// inlines BOTH of them, BrnParticle::ParticleModule::HandleSpawnSparksAlongLineEvent @0x8229A138.
//
// PREPARE STORES BASE + RANGE, NOT THE TWO BOUNDS. That handler builds two randomisers on its own
// stack and the stores are unambiguous (0x8229A31C..0x8229A3B4):
//     vmulfp128 v11, v11, v10          ; v11 = minBound * speedScale
//     vmulfp128 v10, v9,  v10          ; v10 = maxBound * speedScale
//     stvx128   v11, r0, r11           ; -> var_150   == mVecA
//     vsubfp    v11, v10, v11          ; max*s - min*s
//     stvx128   v11, r0, r11           ; -> var_140   == mVecB
// and again, for the position jitter, mVecA = -K and mVecB = K - (-K) = 2K. So mVecA is the LOW
// bound and mVecB is (high - low) -- which is exactly what makes RandomiseXYZ's own
// `mVecA + mVecB * r` land inside [low, high). The two are one contract; neither can be read
// without the other, and reading either backwards silently changes both.
//
// RANDOMINTERPOLATE IS ONE DRAW FOR ALL THREE LANES (0x8229A49C..0x8229A4F8 + 0x8229A50C..0x8229A520),
// where RandomiseXYZ is one draw per lane. It uses the SAME Vector-slot scheme ((index + 3) & 4,
// read the quad primed last call, write ONE new float into the slot) and then splats lane 0:
//     lwz    r11, 0x28(r31) ; addi r11, r11, 3 ; rlwinm r11, r11, 0,29,29   ; slot = (i+3)&4
//     lvx128 v127, (slot<<2)&~0xF, r31                                       ; the PREVIOUS quad
//     std    seed' ; stwx bits, slot*4, r31 ; stw slot+1, 0x28(r31)
//     vspltw v0, v127, 0 ; vsubfp128 v0, v0, 1.0 ; vmaddfp128 v13, v122, v0, v13
// (the vspltw is spelled as an lvsl(0)+vperm128 pair, which is the same splat.) The accumulate is
// again raw field order D,A,B,C: v13 = v122 * (r - 1.0) + v123 == RANGE * r + BASE.
// =============================================================================================
// Vector3Randomiser::Prepare is header-inline now (BrnEffectsUtils.h, DWARF h:100).

// =============================================================================
// The named constants of the file (DWARF BrnEffectsUtils.cpp:31..:43; BrnEffectsUtils.h:43..:49). Each is a
// dynamically-initialised .bss splat on the console, recovered through its CRT init thunk --
// see the header for the address chain. Written as the image's exact floats.
// =============================================================================
// DWARF BrnEffectsUtils.cpp:31..:35: the five DebrisColourRandomiser statics (BrnEffectsUtils.h:215..:219), first in the
// file's table (CRT thunks 0x82C49FD8..0x82C4A088, in this order). Each value is the float its thunk loads; the first is
// 0x3EAAAA3B, not 1/3.
const Vector4  DebrisColourRandomiser::K_VECTOR4_ONETHIRD_ONETHIRD_ONETHIRD_ZERO(0.33333f, 0.33333f, 0.33333f, 0.0f);   // 0x82013F94
const VecFloat DebrisColourRandomiser::K_VECFLOAT_MINSATURATION(0.25f);   // 0x82003F40
const VecFloat DebrisColourRandomiser::K_VECFLOAT_MAXSATURATION(0.75f);   // 0x82004018
const VecFloat DebrisColourRandomiser::K_VECFLOAT_MINBRIGHTNESS(0.5f);   // 0x82001DA0
const VecFloat DebrisColourRandomiser::K_VECFLOAT_MAXBRIGHTNESS(0.9f);   // 0x82005450

const VecFloat K_VECFLOAT_255(255.0f);   // 0x82010C20
const Vector4  K_VECTOR4_511_511_511_255(511.0f, 511.0f, 511.0f, 255.0f);   // 0x82013F98, 0x82010C20
const VecFloat K_VECFLOAT_ONEOVER255(0.003921568859368563f);   // 0x82010C1C
// DWARF BrnEffectsUtils.cpp:40..:43, the four constants after them in ARTIST's table (slots 0x82CD02B8..0x82CD02C4).
const Vector3  K_VECTOR3_MINUS_ONE(VecFloat(-1.0f).mV);   // 0x82CD02B8, thunk 0x82C4A138: splat of flt_820037C8 (-1.0)
const Vector3  K_VECTOR3_TWO(VecFloat(2.0f).mV);        // 0x82CD02BC, thunk 0x82C4A160: splat of flt_82001D9C (2.0)
const Vector4  K_VECTOR4_0101(0.0f, 1.0f, 0.0f, 1.0f); // 0x82CD02C0, thunk 0x82C4A188: flt_82001CC0, flt_82001C98
const Vector4  K_VECTOR4_1010(1.0f, 0.0f, 1.0f, 0.0f); // 0x82CD02C4, thunk 0x82C4A1C0: flt_82001C98, flt_82001CC0

namespace
{
    // The sin/cos evaluation above, per lane. `lfPhase` is the angle already scaled into turns
    // and phase-shifted; the caller decides which lanes are sin and which are cos purely by
    // that shift. Reproduces vrfim / vsubfp / vsubfp / vminfp / vaddfp / two vmaddfp / vmulfp128
    // step for step.

    // CgsNumeric::TrigBaseFunctions5::Cos4_UnitCycles, one lane. lfCycles is in TURNS.
    // ⚠ CORRECTED 2026-09-25 (FX-CRASHVFX, glass): the two polynomial steps are `vmaddfp` -- FUSED,
    // rounded once (0x8227E850..0x8227E85C here, 0x82282870/74 in the draw half, 0x82297B68/6C in
    // HandleGlassSmashEventsForAllCars) -- so they use native VMX; the old `a * b + c` rounded the product
    // first. The fold's `vminfp` keeps a NaN fraction a NaN (the comparison below is false for it).
    inline f32 Cos4_UnitCycles(f32 lfCycles)
    {
        const f32 lfFraction = lfCycles - floorf(lfCycles);                       // vrfim/vsubfp
        f32 lfFolded = lfFraction;                                                // vsubfp/vminfp
        const f32 lfComplement = 1.0f /* 0x8307A3C0 */ - lfFraction;
        if (lfComplement < lfFolded)
        {
            lfFolded = lfComplement;
        }
        const f32 lfT  = lfFolded + (-0.25f) /* 0x8307A560 */;                                 // vaddfp
        const f32 lfT2 = lfT * lfT;                                               // vmulfp128
        const __vector4 lvT2 = VecFloat(lfT2).mV;
        const __vector4 lvInner = __vmaddfp(lvT2, VecFloat((-71.17897033691406f) /* 0x8307A670 */).mV, VecFloat(40.897369384765625f /* 0x8307A3B0 */).mV);
        const __vector4 lvPolynomial = __vmaddfp(lvT2, lvInner, VecFloat((-6.278042793273926f) /* 0x8307A5F0 */).mV);
        return __vmulfp(lvPolynomial, VecFloat(lfT).mV).x;
    }

}

// CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos for one angle: the two lanes
// of the same polynomial, a quarter turn apart. Exposed (rather than kept file-local) because the
// two Lion draw halves inline the identical polynomial for their z-only rotation path and the
// recovered coefficients must have exactly one home.
void SinCosCycles(f32 lfRadians, f32& arSin, f32& arCos)
{
    // ONE `vmaddfp` per lane: angle * (1/2pi) + the lane's phase, rounded once (see Cos4_UnitCycles).
    const __vector4 lvRadians = VecFloat(lfRadians).mV;
    const __vector4 lvScale = VecFloat(0.15915493667125702f /* 0x82001C90 */).mV;
    arSin = Cos4_UnitCycles(__vmaddfp(lvRadians, lvScale, VecFloat((-0.25f) /* 0x8200D56C */).mV).x);
    arCos = Cos4_UnitCycles(__vmaddfp(lvRadians, lvScale, VecFloat(0.0f /* 0x82001CC0 */).mV).x);
}


} // namespace Utils
} // namespace BrnEffects
