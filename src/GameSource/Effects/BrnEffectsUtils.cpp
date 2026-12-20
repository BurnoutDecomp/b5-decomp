// =============================================================================
// BrnEffectsUtils.cpp  (definitions for BrnEffects::Utils::Vector3Randomiser
//                       and BrnEffects::Utils::Vector4Randomiser)
//
// Out-of-line home for the two asm-attested per-call vector randomisers:
//   Vector3Randomiser::RandomiseXYZ  @ 0x82277EC8
//   Vector4Randomiser::RandomiseXYZW @ 0x82277FB8
// Reconstructed store-for-store. The Prepare / RandomInterpolate surface is owned
// by other TUs and is declared-only in the header.
//
// THE DRAW (both): advance the Random's 64-bit LCG (seed = seed * MULTIPLIER + 1)
// once per output component, pack the high 32 bits of each step into the mantissa
// of an IEEE-754 float in [1, 2) and write those float-bits into the Random's ring
// at a Vector-slot chosen by ((index + 3) & 4). It RETURNS the slot primed on the
// PREVIOUS call (a 1-deep pipeline): load the slot BEFORE writing new bits,
// subtract 1.0 (components -> [0, 1)), result = mVecA + mVecB * (prev - 1.0)  --
// i.e. BASE + RANGE * r.  See the note on the vmaddfp field order in RandomiseXYZ.
// =============================================================================

#include "GameSource/Effects/BrnEffectsUtils.h"
#include "GameSource/Effects/BrnEffectsDebrisColourRandomiser.h"   // DebrisColourRandomiser (the five statics defined below)

#include <cmath>   // floorf -- the vrfim in the sin/cos fold

namespace BrnEffects
{
namespace Utils
{

// @ 0x82277EC8
Vector3 Vector3Randomiser::RandomiseXYZ(CgsNumeric::Random &lrRandom)
{
    // -- advance the LCG twice; capture the high words of each state used --
    const u64 luSeed0 = lrRandom.muSeed;            // pre-draw state
    const u64 luSeed1 = luSeed0 * CgsNumeric::KU_RANDOM_MULTIPLIER + 1;
    const u64 luSeed2 = luSeed1 * CgsNumeric::KU_RANDOM_MULTIPLIER + 1;

    const u32 luS0Hi  = static_cast<u32>(luSeed0 >> 32);
    const u32 luS1Hi  = static_cast<u32>(luSeed1 >> 32);

    // Vector-slot for this draw: ((index + 3) & 4) selects ring half {0..3} or {4..7}.
    const u32 luSlot  = (lrRandom.muOldestBufferIndex + 3) & 4;
    lrRandom.muOldestBufferIndex = luSlot;

    // Load the slot's PREVIOUS contents (the draw primed last call) before we
    // overwrite it. Subtract 1.0 to map each [1, 2) component into [0, 1).
    Vector3 lvPrev;
    lvPrev.mV = __vsubfp(__lvx(&lrRandom.mafFloatBuffer[luSlot], 0), __vcfsx(__vspltisw(1), 0));

    // Commit the advanced seed.
    lrRandom.muSeed = luSeed2;

    // Pack the new draw's float-bits into the ring (consumed next call).
    const u32 luOne = CgsNumeric::KU_IEEE_754_REPRESENTATION_FLOAT_ONE;
    lrRandom.mauIntegerBuffer[luSlot + 0] = luOne | ((luS1Hi << 2) & 0x7FFFFC);
    lrRandom.mauIntegerBuffer[luSlot + 1] = luOne | ((luS0Hi << 13) & 0x7FE000) | (luS1Hi >> 19);
    lrRandom.mauIntegerBuffer[luSlot + 2] = luOne | (luS0Hi >> 9);
    lrRandom.muOldestBufferIndex = luSlot + 3;

    // ⭐⭐ result = mVecA + mVecB * (previousDraw - 1.0), per lane -- i.e. BASE + RANGE * r,
    // r in [0, 1). The tail is
    //     0x82277FA0  lvx128  v13, r4, r30   ; v13 = *(this + 16) == mVecB
    //     0x82277FA4  lvx128  v12, r0, r4    ; v12 = *(this +  0) == mVecA
    //     0x82277FA8  vmaddfp v0, v13, v12, v0
    // and IDA prints vmaddfp in RAW FIELD ORDER D,A,B,C, so that is D = A*C + B ==
    // mVecB * (prev - 1.0) + mVecA. The first committed reading took the printed order at face
    // value and wrote `mVecA * mVecB + prev`, which multiplies the two bound vectors together
    // and then adds an unscaled [0,1) — a different function entirely (it collapses to `prev`
    // whenever either bound is 0, and it never lands between the bounds).
    //
    // The caller proves the same thing independently: ParticleModule::
    // HandleSpawnSparksAlongLineEvent @0x8229A138 builds its two randomisers as
    //     mVecA = min * speedScale                      (stvx128 v11 -> var_150)
    //     mVecB = max * speedScale - min * speedScale   (vsubfp v11, v10, v11 -> var_140)
    // which is base+range and is only meaningful under this reading.
    Vector3 lvResult;
    // FX-CRASHVFX 2026-09-24: the combine is ONE `vmaddfp` -- FUSED, rounded once -- so it is
    // native VMX, not `a + b * r` (MSVC rounds the product first; that differs from the console in
    // the last bit of 28 of the 192 lanes tests/run_fxcrashvfx_randomisers.py draws).
    lvResult.mV = __vmaddfp(mVecB.mV, lvPrev.mV, mVecA.mV);
    return lvResult;
}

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

// The Vector-slot draw on its own: one float, refilled in place, index bumped past it.
f32 Vector3Randomiser::DrawInterpolant(CgsNumeric::Random &lrRandom)
{
    const u32 luSlot = (lrRandom.muOldestBufferIndex + 3) & 4;
    const f32 lfT    = lrRandom.mafFloatBuffer[luSlot] - 1.0f;   // the quad primed last call

    const u32 luS0Hi = static_cast<u32>(lrRandom.muSeed >> 32);
    lrRandom.muSeed  = lrRandom.muSeed * CgsNumeric::KU_RANDOM_MULTIPLIER + 1;
    lrRandom.mauIntegerBuffer[luSlot] =
        CgsNumeric::KU_IEEE_754_REPRESENTATION_FLOAT_ONE | (luS0Hi >> 9);
    lrRandom.muOldestBufferIndex = luSlot + 1;

    return lfT;
}

Vector3 Vector3Randomiser::RandomInterpolate(CgsNumeric::Random &lrRandom)
{
    // The Vector-slot draw: one float, splatted across the lerp.
    const f32 lfT = DrawInterpolant(lrRandom);

    Vector3 lvResult;
    // `vmaddfp128 v13, v122, v0, v13` (0x8229A50C..0x8229A520): fused, as in RandomiseXYZ.
    lvResult.mV = __vmaddfp(mVecB.mV, VecFloat(lfT).mV, mVecA.mV);
    return lvResult;
}

// Vector4Randomiser::Prepare (DWARF BrnEffectsUtils.h:142) -- FX-CRASHVFX 2026-09-24. Header-inline
// on the console like Vector3Randomiser::Prepare above, and the same base + range contract: the
// crash-dust velocity randomiser ProcessRaceCarContacts builds on its stack is
//     stvx128 v13 -> var_220 (== mVecA = the low bound (-6, 1, -6, 0.05))
//     vsubfp  v13, v11, v13 ; stvx128 v13 -> var_210 (== mVecB = high - low)
// (0x822989F4..0x82298A0C).
void Vector4Randomiser::Prepare(Vector4 lvA, Vector4 lvB)
{
    mVecA = lvA;
    mVecB.mV.x = lvB.mV.x - lvA.mV.x;
    mVecB.mV.y = lvB.mV.y - lvA.mV.y;
    mVecB.mV.z = lvB.mV.z - lvA.mV.z;
    mVecB.mV.w = lvB.mV.w - lvA.mV.w;
}

// @ 0x82277FB8
Vector4 Vector4Randomiser::RandomiseXYZW(CgsNumeric::Random &lrRandom)
{
    // -- advance the LCG three times (four components packed from three steps) --
    const u64 luSeed0 = lrRandom.muSeed;
    const u64 luSeed1 = luSeed0 * CgsNumeric::KU_RANDOM_MULTIPLIER + 1;
    const u64 luSeed2 = luSeed1 * CgsNumeric::KU_RANDOM_MULTIPLIER + 1;
    const u64 luSeed3 = luSeed2 * CgsNumeric::KU_RANDOM_MULTIPLIER + 1;

    const u32 luS0Hi  = static_cast<u32>(luSeed0 >> 32);
    const u32 luS1Hi  = static_cast<u32>(luSeed1 >> 32);
    const u32 luS2Hi  = static_cast<u32>(luSeed2 >> 32);

    const u32 luSlot  = (lrRandom.muOldestBufferIndex + 3) & 4;
    lrRandom.muOldestBufferIndex = luSlot;

    Vector4 lvPrev;
    lvPrev.mV = __vsubfp(__lvx(&lrRandom.mafFloatBuffer[luSlot], 0), __vcfsx(__vspltisw(1), 0));

    lrRandom.muSeed = luSeed3;

    const u32 luOne = CgsNumeric::KU_IEEE_754_REPRESENTATION_FLOAT_ONE;
    lrRandom.mauIntegerBuffer[luSlot + 0] = luOne | (luS0Hi >> 9);
    lrRandom.mauIntegerBuffer[luSlot + 1] = luOne | ((luS0Hi << 14) & 0x7FC000) | (luS1Hi >> 18);
    lrRandom.mauIntegerBuffer[luSlot + 2] = luOne | ((luS1Hi << 5) & 0x7FFFE0) | (luS2Hi >> 27);
    lrRandom.mauIntegerBuffer[luSlot + 3] = luOne | ((luS2Hi >> 4) & 0x7FFFFF);

    // Next call swaps to the other ring half.
    lrRandom.muOldestBufferIndex = luSlot ^ 4u;

    // Same correction as RandomiseXYZ above -- 0x822780BC `vmaddfp v0, v13, v12, v0` with
    // v13 == *(this + 16) == mVecB and v12 == *(this + 0) == mVecA, raw field order D,A,B,C
    // => mVecB * (prev - 1.0) + mVecA.
    Vector4 lvResult;
    // FX-CRASHVFX 2026-09-24: the combine is ONE `vmaddfp` -- FUSED, rounded once -- so it is
    // native VMX, not `a + b * r` (MSVC rounds the product first; that differs from the console in
    // the last bit of 28 of the 192 lanes tests/run_fxcrashvfx_randomisers.py draws).
    lvResult.mV = __vmaddfp(mVecB.mV, lvPrev.mV, mVecA.mV);
    return lvResult;
}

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

// =================================================================================================
// BrnEffects::Utils::BuildUVs  @ 0x822781E0    (DWARF BrnEffectsUtils.h:453)
//
// Pick the frame-atlas cell for one particle and hand the caller its four corner UVs -- each
// carrying BOTH the current frame's pair and the next frame's, so the shader can cross-fade.
//
// ⭐ THIS WAS THE LAST QUIET STUB ON THE LION DRAW PATH. It wrote four zero UV corners, which
// maps every particle to texel (0,0) and reads on screen as a shader bug rather than as missing
// code. Everything it needed was readable:
//
//   unk_82CDA3C0 (.rdata) = { 00010203, 00010203, 00010203, 14151617 } => vperm(A,B) = (A.x, ., ., B.y)
//   unk_82CDA400 (.rdata) = { 08090A0B, 1C1D1E1F, 00010203, 00010203 } => vperm(A,B) = (A.z, B.w, ., .)
//   unk_82FABA60 <- CRT thunk 0x82C4A188 : (flt_82001CC0, flt_82001C98) x2 == (0, 1, 0, 1)
//   unk_82FAB880 <- CRT thunk 0x82C4A1C0 : (flt_82001C98, flt_82001CC0) x2 == (1, 0, 1, 0)
//
// and the `vsldoi ..., 8` that follows each vperm pair is a real immediate, not a register --
// the raw word at 0x82278288 is 0x10C5322C, whose SH field (bits 22-25) is 8, so it takes
// bytes 8..23 of (vA || vB) == (vA.z, vA.w, vB.x, vB.y). IDA renders that immediate as "v8",
// which is what made the tail look like an undecodable lane weave.
//
// ⭐⭐ THE TWO PATHS CONFIRM EACH OTHER, which is why the corner order below is safe. Work the
// vperm/vsldoi weave through and the four outputs come out as
//   [0] (uLeft, vBottom)  [1] (uLeft, vTop)  [2] (uRight, vBottom)  [3] (uRight, vTop)
// -- and the non-atlas path, decoded completely independently from two CRT thunks and two
// splats, writes exactly (0,1) / (0,0) / (1,1) / (1,0) into those same four slots. Two
// derivations, one corner order. It also matches the corner order the three draw halves build
// their geometry in ([0] = the -pivot corner in both axes).
//
// ⚠ THE FRAME WRAP IS A SNAP, NOT A MODULO: `vcmpgefp` + `vsel` (0x822781FC/0x82278234)
// replaces the whole floored frame index with 0 as soon as it reaches mvfMaterialFrameCount.
//
// The lane arithmetic is done on scalars here because every input is a broadcast: the two
// frame arguments arrive splatted (QuadDraw's `vspltw v1, ..., 3`), and every BuildUVData
// member is splatted by SetupFromMaterial, so all four lanes of every intermediate hold the
// same value.
// =================================================================================================

void BuildUVs(const BuildUVData& arUVData, VecFloat lvfFrame, VecFloat lvfNextFrame,
              Vector4* lpaUVsOut)
{
    // asm 0x822781E0..0x822781F0 -- FLAG_MULTIFRAME off means the quad takes the whole texture.
    if ((arUVData.muMaterialFlags & BuildUVData::KU_MATERIAL_FLAG_MULTIFRAME) == 0u)
    {
        // asm 0x822782DC..0x82278318. Both frame slots hold the same pair, so the shader's
        // cross-fade is a no-op whatever weight it is given.
        lpaUVsOut[0] = K_VECTOR4_0101;   // unk_82FABA60
        {
            const Vector4 lAggregateValue( 0.0f, 0.0f, 0.0f, 0.0f );
            lpaUVsOut[1] = lAggregateValue;
        }   // vspltisw v12, 0
        {
            const Vector4 lAggregateValue( 1.0f, 1.0f, 1.0f, 1.0f );
            lpaUVsOut[2] = lAggregateValue;
        }   // vcfsx(vspltisw 1, 0)
        lpaUVsOut[3] = K_VECTOR4_1010;   // unk_82FAB880
        return;
    }

    // asm 0x822781F4..0x8227822C -- the atlas description.
    const f32 lfFrameCount = arUVData.mvfMaterialFrameCount.mV.x;
    const f32 lfNumXFrames = arUVData.mvfMaterialNumXFrames.mV.x;
    const f32 lfInvNumX    = arUVData.mvfMaterialOneOverNumXFrames.mV.x;
    const f32 lfInvNumY    = arUVData.mvfMaterialOneOverNumYFrames.mV.x;

    // asm 0x822781F8..0x8227823C -- floor, then snap a past-the-end index back to frame 0.
    f32 lfFrame0 = floorf(lvfFrame.mV.x);
    if (lvfFrame.mV.x >= lfFrameCount)
    {
        lfFrame0 = 0.0f;
    }
    f32 lfFrame1 = floorf(lvfNextFrame.mV.x);
    if (lvfNextFrame.mV.x >= lfFrameCount)
    {
        lfFrame1 = 0.0f;
    }

    // asm 0x82278240..0x8227827C -- index -> (column, row) -> the cell's four edges.
    const f32 lfRow0 = floorf(lfFrame0 * lfInvNumX);
    const f32 lfRow1 = floorf(lfFrame1 * lfInvNumX);

    const f32 lfV0Top = lfRow0 * lfInvNumY;
    const f32 lfV1Top = lfRow1 * lfInvNumY;

    const f32 lfColumn0 = lfFrame0 - lfRow0 * lfNumXFrames;
    const f32 lfColumn1 = lfFrame1 - lfRow1 * lfNumXFrames;

    const f32 lfU0Left = lfColumn0 * lfInvNumX;
    const f32 lfU1Left = lfColumn1 * lfInvNumX;

    const f32 lfV0Bottom = lfV0Top + lfInvNumY;
    const f32 lfV1Bottom = lfV1Top + lfInvNumY;
    const f32 lfU0Right  = lfU0Left + lfInvNumX;
    const f32 lfU1Right  = lfU1Left + lfInvNumX;

    // asm 0x82278280..0x822782D4 -- the four (u, v, u', v') corners.
    {
        const Vector4 lAggregateValue( lfU0Left,  lfV0Bottom, lfU1Left,  lfV1Bottom );
        lpaUVsOut[0] = lAggregateValue;
    }
    {
        const Vector4 lAggregateValue( lfU0Left,  lfV0Top,    lfU1Left,  lfV1Top    );
        lpaUVsOut[1] = lAggregateValue;
    }
    {
        const Vector4 lAggregateValue( lfU0Right, lfV0Bottom, lfU1Right, lfV1Bottom );
        lpaUVsOut[2] = lAggregateValue;
    }
    {
        const Vector4 lAggregateValue( lfU0Right, lfV0Top,    lfU1Right, lfV1Top    );
        lpaUVsOut[3] = lAggregateValue;
    }
}

// =================================================================================================
// BrnEffects::Utils::FastMatrix33FromEulerXYZ  @ 0x8227E7A8   (DWARF BrnEffectsUtils.h:259)
//
// Build the 3x3 rotation Rx * Ry * Rz (row-major) from packed Euler XYZ angles in radians,
// using a minimax odd-quintic sin/cos over a folded phase. Called by RenderSprites @0x82282608
// and RenderQuads @0x82282B28 for every particle that carries an x or y rotation.
//
// ⭐⭐ THE SEVEN "UNDECODED RODATA CONSTANTS" ARE NOW READ, NOT ARGUED. They are dynamically-
// initialised .bss splats, so a literal read of unk_8307A5F0 & co returns 0x00000000 BY
// DEFINITION and every literal scan finds only readers. tools/re/findinit.py locates each CRT
// thunk in the 0x82C6Exxx/0x82C6Fxxx init bank, tools/re/ppcdis.py shows the `lfs <rodata> ;
// stfs ; lvlx ; vspltw ; stvx128` copy, and tools/re/x360rd.py reads the rodata float:
//
//   unk_8307A680 <- 0x82C6EB18 : splat4(flt_82001C90) == 0x3E22F983 ==   0.15915494  (1/2pi)
//   unk_8307A590 <- 0x82C6EBC8 : (flt_8200D56C, flt_82001CC0) x2       == (-0.25, 0, -0.25, 0)
//   unk_8307A3C0 <- 0x82C6EB90 : splat4(flt_82001C98) == 0x3F800000 ==   1.0
//   unk_8307A560 <- 0x82C6EBB8 : splat4(flt_8200D56C) == 0xBE800000 ==  -0.25
//   unk_8307A5F0 <- 0x82C6F118 : splat4(flt_820F1014) == 0xC0C8E5BA ==  -6.2780428
//   unk_8307A3B0 <- 0x82C6F140 : splat4(flt_820F1018) == 0x422396E8 ==  40.897369
//   unk_8307A670 <- 0x82C6F168 : splat4(flt_820F101C) == 0xC28E5BA2 == -71.178970
//
// ⭐ AND THE MEANING FALLS OUT OF THEM EXACTLY -- no coefficient is fitted or guessed:
//   phase   p = angle * (1/2pi) + offset, offset = -0.25 on lanes 0/2 and 0 on lanes 1/3
//   fold    u = p - floor(p) in [0,1);   m = min(u, 1 - u);   t = m - 0.25 in [-0.25, 0.25]
//   value   f(t) = t * (-6.2780428 + 40.897369*t^2 - 71.178970*t^4)
// f(-0.25) evaluates to EXACTLY -0.25 * -4.0 == 1.0 and f(0) == 0, so the lanes carrying the
// -0.25 phase offset are sin and the lanes carrying 0 are cos. Spot-checked at 0, pi/2, pi and
// 3pi/2 (all four exact) and at pi/4 (0.70705 vs 0.70711 -- a normal quintic minimax error).
// The DWARF names the shared helper this came from: CgsNumeric::TrigBaseFunctions5 ::
// Cos4_UnitCycles, driven by TrigFunctions<>::SinCos. That class has NO row in the X360 ledger
// (it is folded into every caller), so it is reproduced here as a file-local helper rather than
// minted as a class the target build does not contain.
//
// ⭐ THE ROW ORDER IS ALSO MEASURED. The nine products are gathered lane by lane through the
// stack red zone (0x8227E8F0..0x8227E98C) into three blocks that are stvx128'd to r3+0x00,
// r3+0x10 and r3+0x20; following each `lfs`/`stfs` pair gives
//   row0 = ( cy*cz,             cy*sz,             -sy,    0 )
//   row1 = ( sx*sy*cz - cx*sz,  cx*cz + sx*sy*sz,  sx*cy,  0 )
//   row2 = ( sx*sz + cx*sy*cz,  cx*sy*sz - sx*cz,  cx*cy,  0 )
// which is Rx*Ry*Rz for row vectors, term for term. ⭐ INDEPENDENT CONFIRMATION: setting
// sx = sy = 0, cx = cy = 1 in those rows gives (cz, sz, 0) / (-sz, cz, 0) / (0, 0, 1), i.e.
// exactly the hand-written 2D rotation the two draw halves use on their z-only fast path
// (RenderSprites 0x82282888..0x822828C4). Two independently decoded blocks of VMX agree, so
// neither the sin/cos lane assignment nor the row order rests on a single reading.
//
// The w lane of every row is written as a hard 0 (`stw r11, 0(r9)` / `stw r11, 0(r10)` with
// r11 == 0 at 0x8227E934 and 0x8227E954, plus the third at 0x8227E988).
// =================================================================================================

namespace
{
    // The sin/cos evaluation above, per lane. `lfPhase` is the angle already scaled into turns
    // and phase-shifted; the caller decides which lanes are sin and which are cos purely by
    // that shift. Reproduces vrfim / vsubfp / vsubfp / vminfp / vaddfp / two vmaddfp / vmulfp128
    // step for step.
    const f32 KF_ONE_OVER_TWO_PI = 0.15915493667125702f;   // flt_82001C90
    const f32 KF_SIN_PHASE       = -0.25f;                 // flt_8200D56C (unk_8307A590 lanes 0/2)
    const f32 KF_COS_PHASE       = 0.0f;                   // flt_82001CC0 (unk_8307A590 lanes 1/3)
    const f32 KF_FOLD_PERIOD     = 1.0f;                   // unk_8307A3C0
    const f32 KF_FOLD_BIAS       = -0.25f;                 // unk_8307A560
    const f32 KF_POLY_C1         = -6.278042793273926f;    // unk_8307A5F0
    const f32 KF_POLY_C3         = 40.897369384765625f;    // unk_8307A3B0
    const f32 KF_POLY_C5         = -71.17897033691406f;    // unk_8307A670

    // CgsNumeric::TrigBaseFunctions5::Cos4_UnitCycles, one lane. lfCycles is in TURNS.
    // ⚠ CORRECTED 2026-09-25 (FX-CRASHVFX, glass): the two polynomial steps are `vmaddfp` -- FUSED,
    // rounded once (0x8227E850..0x8227E85C here, 0x82282870/74 in the draw half, 0x82297B68/6C in
    // HandleGlassSmashEventsForAllCars) -- so they use native VMX; the old `a * b + c` rounded the product
    // first. The fold's `vminfp` keeps a NaN fraction a NaN (the comparison below is false for it).
    inline f32 Cos4_UnitCycles(f32 lfCycles)
    {
        const f32 lfFraction = lfCycles - floorf(lfCycles);                       // vrfim/vsubfp
        f32 lfFolded = lfFraction;                                                // vsubfp/vminfp
        const f32 lfComplement = KF_FOLD_PERIOD - lfFraction;
        if (lfComplement < lfFolded)
        {
            lfFolded = lfComplement;
        }
        const f32 lfT  = lfFolded + KF_FOLD_BIAS;                                 // vaddfp
        const f32 lfT2 = lfT * lfT;                                               // vmulfp128
        const __vector4 lvT2 = VecFloat(lfT2).mV;
        const __vector4 lvInner = __vmaddfp(lvT2, VecFloat(KF_POLY_C5).mV, VecFloat(KF_POLY_C3).mV);
        const __vector4 lvPolynomial = __vmaddfp(lvT2, lvInner, VecFloat(KF_POLY_C1).mV);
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
    const __vector4 lvScale = VecFloat(KF_ONE_OVER_TWO_PI).mV;
    arSin = Cos4_UnitCycles(__vmaddfp(lvRadians, lvScale, VecFloat(KF_SIN_PHASE).mV).x);
    arCos = Cos4_UnitCycles(__vmaddfp(lvRadians, lvScale, VecFloat(KF_COS_PHASE).mV).x);
}

Matrix33 FastMatrix33FromEulerXYZ(Vector3 lv3EulerAngles)
{
    // vmrghw(v1,v1) puts (x, x, y, y) in one register and vspltw(v1,2) puts (z, z, z, z) in
    // another, so the console evaluates all six sines and cosines in two polynomial passes.
    f32 lfSinX, lfCosX, lfSinY, lfCosY, lfSinZ, lfCosZ;
    SinCosCycles(lv3EulerAngles.mV.x, lfSinX, lfCosX);
    SinCosCycles(lv3EulerAngles.mV.y, lfSinY, lfCosY);
    SinCosCycles(lv3EulerAngles.mV.z, lfSinZ, lfCosZ);

    Matrix33 lResult;

    // row 0 -- 0x8227E8F0..0x8227E8FC gather (cy*cz, cy*sz) and 0x8227E944 the negated sy.
    lResult.xAxis.mV.x = lfCosY * lfCosZ;
    lResult.xAxis.mV.y = lfCosY * lfSinZ;
    lResult.xAxis.mV.z = -lfSinY;
    lResult.xAxis.mV.w = 0.0f;

    // row 1 -- the three vsubfp/vaddfp at 0x8227E8DC..0x8227E8E4 plus sx*cy from 0x8227E8B0.
    lResult.yAxis.mV.x = lfSinY * lfSinX * lfCosZ - lfCosX * lfSinZ;
    lResult.yAxis.mV.y = lfSinY * lfSinX * lfSinZ + lfCosX * lfCosZ;
    lResult.yAxis.mV.z = lfSinX * lfCosY;
    lResult.yAxis.mV.w = 0.0f;

    // row 2 -- the remaining pair at 0x8227E8E0/0x8227E8E8 plus cx*cy from 0x8227E8B4.
    lResult.zAxis.mV.x = lfSinY * lfCosX * lfCosZ + lfSinX * lfSinZ;
    lResult.zAxis.mV.y = lfSinY * lfCosX * lfSinZ - lfSinX * lfCosZ;
    lResult.zAxis.mV.z = lfCosX * lfCosY;
    lResult.zAxis.mV.w = 0.0f;

    return lResult;
}

} // namespace Utils
} // namespace BrnEffects
