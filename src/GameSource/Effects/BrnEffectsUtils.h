#pragma once

// =============================================================================
// BrnEffectsUtils.h  (OWNING HEADER for BrnEffects::Utils::Vector3Randomiser
//                     and BrnEffects::Utils::Vector4Randomiser)
//
// The two per-call vector randomisers. Each holds a pair of vectors
// (mVecA / mVecB, set up by the other-TU Prepare) and draws random components
// straight from a CgsNumeric::Random's internal LCG ring (reused BY NAME via
// the friend grant in CgsRandom.h).
//
// Layout (DWARF references/DecFIGS/dwarfdump/GameSource/Effects/BrnEffectsUtils.h):
//   :93  Vector3Randomiser { Vector3 mVecA(:130); Vector3 mVecB(:131); }
//   :135 Vector4Randomiser { Vector4 mVecA(:172); Vector4 mVecB(:173); }
//
// Bodied here (asm-attested, reconstructed store-for-store):
//   Vector3Randomiser::RandomiseXYZ  @ 0x82277EC8
//   Vector4Randomiser::RandomiseXYZW @ 0x82277FB8
// Prepare / RandomInterpolate are other-TU surface -> declared-only.
//
// THE DRAW (both): the randomiser advances the Random's 64-bit LCG
//   seed = seed * KU_RANDOM_MULTIPLIER + 1
// once per output component, packs the high 32 bits of each step into the
// mantissa of an IEEE-754 float in [1, 2) and writes those float-bits into the
// Random's ring at a Vector-slot chosen by ((index + 3) & 4) (a 2-slot Vector4
// double-buffer over the 8-entry f32 ring). It then RETURNS the slot that was
// primed on the PREVIOUS call (a 1-deep pipeline): the slot is loaded BEFORE the
// new bits are written, 1.0 is subtracted (giving components in [0, 1)), and the
// result is  mVecA + mVecB * (previousDraw - 1.0)  computed per lane (BASE + RANGE * r).
// =============================================================================

#include "BrnCommonTypes.h"   // Vector3, Vector4, Matrix33, VecFloat (rw::math::vpu float lanes)
#include "GameShared/GameClasses/Numeric/CgsRandom.h"  // CgsNumeric::Random (+ LCG constants)
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"  // MaskScalar CompGreaterEqual / Select (BuildMultiFrameUV)
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"                 // VecMult / VecMin / the fixed-point converts
#include "SDKs/Packages/Lion/Final/eauk_common/Common/Colour.h"            // cColour8

// The Lion particle material BuildUVData::SetupFromMaterial reads. Reference-only here (the
// full record lives in the Lion SDK header, which this general-purpose Effects header must not
// drag into every consumer) -- BrnEffectsBuildUVData.cpp includes the real one.
class cParticleMaterial;

namespace BrnEffects
{
namespace Utils
{

// =============================================================================
// The named colour-conversion constants (DWARF BrnEffectsUtils.h:43/:44/:45).
//
// All three are dynamically-initialised .bss splats in the X360 image, so a literal read of
// their addresses returns 0x00000000 BY DEFINITION; each value below was recovered through
// its CRT init thunk (tools/re/findinit.py -> tools/re/ppcdis.py -> tools/re/x360rd.py):
//
//   unk_82FAC220 <- 0x82C4A0B0 : splat4(flt_82010C20)                     == 255.0f
//   unk_82FAC210 <- 0x82C4A0D8 : (flt_82013F98 x3, flt_82010C20)          == (511,511,511,255)
//   unk_82FAC100 <- 0x82C4A110 : splat4(flt_82010C1C) == 0x3B808081       == 1/255
//
// K_VECTOR4_511_511_511_255 is the OVERBRIGHT scale: RGB gets 511 (so a 0.5 channel saturates
// to 255 and anything above it clamps), alpha gets the plain 255. That asymmetry is the whole
// content of the name ConvertVector4ToRwRgbaOverbright.
// =============================================================================
extern const VecFloat K_VECFLOAT_255;                 // BrnEffectsUtils.h:43   splat4(255.0f)
extern const Vector4  K_VECTOR4_511_511_511_255;      // BrnEffectsUtils.h:44
extern const VecFloat K_VECFLOAT_ONEOVER255;          // BrnEffectsUtils.h:45   splat4(1/255)
extern const Vector3  K_VECTOR3_MINUS_ONE;            // BrnEffectsUtils.h:46   splat(-1)   unk_82FAB7B0 <- CRT 0x82C4A138 (flt_820037C8)
extern const Vector3  K_VECTOR3_TWO;                  // BrnEffectsUtils.h:47   splat(2)    unk_82FAC140 <- CRT 0x82C4A160 (flt_82001D9C)
extern const Vector4  K_VECTOR4_0101;                 // BrnEffectsUtils.h:48   (0,1,0,1)   unk_82FABA60 <- CRT 0x82C4A188
extern const Vector4  K_VECTOR4_1010;                 // BrnEffectsUtils.h:49   (1,0,1,0)   unk_82FAB880 <- CRT 0x82C4A1C0

// DWARF BrnEffectsUtils.h:349 / :372, header-inline in the original (no ARTIST copy; the Lion unity's _compile
// entries list their locals, and cParticleBehaviour::Build 0x8290B034..0x8290B160, ColourStepsBehaviour::Process
// 0x8290FAD4.. expand them).
//
// ConvertLionColourToVector (:372, locals :376..:378 the integer/vector union, :387 lColour8888, :388 lColour0_255,
// :389 lColour): the four channels as words (R lane 0), converted with `vcfux 0` and scaled by K_VECFLOAT_ONEOVER255
// (the 0x82FAC100 splat the ARTIST code loads, `vmulfp128`).
inline rw::math::vpl::VectorIntrinsic ConvertLionColourToVector(cColour8 lLionColour)
{
    union
    {
        uint32_t maIntegers[4];
        rw::math::vpl::VectorIntrinsic mVector;
    } lConversionUnion;
    lConversionUnion.maIntegers[0] = lLionColour.GetR();
    lConversionUnion.maIntegers[1] = lLionColour.GetG();
    lConversionUnion.maIntegers[2] = lLionColour.GetB();
    lConversionUnion.maIntegers[3] = lLionColour.GetA();
    const rw::math::vpl::VectorIntrinsic lColour8888 = lConversionUnion.mVector;
    const rw::math::vpl::VectorIntrinsic lColour0_255 = rw::math::vpl::VecConvertUnsignedFixedPointToFloat<0>(lColour8888);
    const rw::math::vpl::VectorIntrinsic lColour = rw::math::vpl::VecMult(lColour0_255, K_VECFLOAT_ONEOVER255.mV);
    return lColour;
}

// ConvertVectorToLionColour (:349, locals :352..:355 union, :357 lColourScaled, :358 lColourClamped, :361 lLionColour):
// scale by K_VECFLOAT_255 (0x82FAC220), clamp to it with `vminfp`, `vctuxs 0`, then the four words become the
// channels (cColour8(U8, U8, U8, U8)).
inline cColour8 ConvertVectorToLionColour(rw::math::vpl::VectorIntrinsicInParam lColour)
{
    union
    {
        uint32_t maIntegers[4];
        rw::math::vpl::VectorIntrinsic mVector;
    } lConversionUnion;
    const rw::math::vpl::VectorIntrinsic lColourScaled = rw::math::vpl::VecMult(lColour, K_VECFLOAT_255.mV);
    const rw::math::vpl::VectorIntrinsic lColourClamped = rw::math::vpl::VecMin(lColourScaled, K_VECFLOAT_255.mV);
    lConversionUnion.mVector = rw::math::vpl::VecConvertFloatToUnsignedFixedPoint<0>(lColourClamped);
    const cColour8 lLionColour(static_cast<u8>(lConversionUnion.maIntegers[0]),
                               static_cast<u8>(lConversionUnion.maIntegers[1]),
                               static_cast<u8>(lConversionUnion.maIntegers[2]),
                               static_cast<u8>(lConversionUnion.maIntegers[3]));
    return lLionColour;
}

// DWARF BrnEffectsUtils.h:62: the one-float randomiser (members :88 / :89, Prepare :69, RandomInterpolate
// :78, locals lrT :80 / lrRandomVal :81). No .cpp home in the dumps and no out-of-line copy in ARTIST:
// ParticleModule::HandleSpawnSparksFromPointEvent 0x82299840 expands both (Prepare keeps the low bound and
// the range in f29 / f28, 0x82299AC8..0x82299AD0; the draw is `RandomFloat * range + low`, fmadds at
// 0x82299B54), so both are header-inline. Prepare stores the same base + range pair as the vector randomisers.
struct ScalarRandomiser
{
private:
    f32 lrValA;   // DWARF :88
    f32 lrValB;   // DWARF :89

public:
    void Prepare(f32 lrMin, f32 lrMax)
    {
        lrValA = lrMin;
        lrValB = lrMax - lrMin;
    }

    f32 RandomInterpolate(CgsNumeric::Random &lRandom)
    {
        f32 lrT         = lRandom.RandomFloat();
        f32 lrRandomVal = lrValA + lrValB * lrT;
        return lrRandomVal;
    }
};

struct Vector3Randomiser
{
private:
    // DWARF BrnEffectsUtils.h:130 / :131.
    Vector3 mVecA;
    Vector3 mVecB;

public:
    // DWARF BrnEffectsUtils.h:100: no .cpp definition in the dumps, so header-inline. The base and the
    // range (high - low) are stored as two vector stores, `stvx128 / vsubfp / stvx128`, which ARTIST
    // expands inside ParticleModule::HandleSpawnSparksFromPointEvent (0x82299AD8..0x82299AE4) and
    // HandleSpawnSparksAlongLineEvent.
    void Prepare(Vector3 lvA, Vector3 lvB)
    {
        mVecA = lvA;
        mVecB = lvB - lvA;
    }
    // DWARF BrnEffectsUtils.h:109. Other-TU body.
    Vector3 RandomInterpolate(CgsNumeric::Random &lrRandom);

    // The bare one-slot ring draw RandomInterpolate is built on, exposed because the console
    // inlines that draw at sites which lerp TWO vectors from ONE interpolant and so cannot be
    // spelled as two RandomInterpolate calls (JumpStateMachine::FireWheelDebris draws once and
    // lerps both cone bounds with it). Static, and here rather than on Random,
    // because the ring members it touches are reachable only through this struct's friendship.
    // Returns the interpolant in [0, 1) -- the value primed by the PREVIOUS draw.
    static f32 DrawInterpolant(CgsNumeric::Random &lrRandom);

    // DWARF BrnEffectsUtils.h:121 (local lRandomVec :123): header-inline, one draw per lane. ARTIST keeps one
    // out-of-line copy, 0x82277EC8: RandomVector3 expanded, then `vmaddfp` mVecB * lRandomVec + mVecA (0x82277FA8).
    Vector3 RandomiseXYZ(CgsNumeric::Random &lRandom)
    {
        const Vector3 lRandomVec = lRandom.RandomVector3();
        return mVecA + mVecB * lRandomVec;
    }
};

struct Vector4Randomiser
{
private:
    // DWARF BrnEffectsUtils.h:172 / :173.
    Vector4 mVecA;
    Vector4 mVecB;

public:
    // DWARF BrnEffectsUtils.h:142 / :151. Other-TU bodies.
    void    Prepare(Vector4 lvA, Vector4 lvB);
    Vector4 RandomInterpolate(CgsNumeric::Random &lrRandom);

    // DWARF BrnEffectsUtils.h:163: header-inline like RandomiseXYZ, on RandomVector4. ARTIST's out-of-line copy is
    // 0x82277FB8 (`vmaddfp` mVecB * lRandomVec + mVecA, 0x822780BC).
    Vector4 RandomiseXYZW(CgsNumeric::Random &lRandom)
    {
        const Vector4 lRandomVec = lRandom.RandomVector4();
        return mVecA + mVecB * lRandomVec;
    }
};

// =============================================================================
// BrnEffects::Utils::BuildUVData (DWARF BrnEffectsUtils.h:395) -- the per-material UV-atlas
// setup block the three LionBlendRenderer draw halves fill once per call and then hand to
// BuildUVs for every particle.
//
// ⭐ THE MEMBER NAMES ARE THE DWARF'S, NOT INFERRED. The first version of this struct lived
// inside BrnEffectsBuildUVData.cpp (so no caller could name the type at all) with guessed
// names -- "texel count", "texture width/height", "frame columns/rows". The DWARF names them
// mvfMaterialFrameCount / mvfMaterialNumXFrames / mvfMaterialOneOverNumXFrames /
// mvfMaterialOneOverNumYFrames / muMaterialFlags / muMaterialUCoordOption /
// muMaterialVCoordOption, and cParticleMaterial's own attested layout agrees field for field
// (+0x34 mFrameCount, +0x38 mXFrames, +0x39 mYFrames, +0x24 mFlags, +0x3F mUCoordOption,
// +0x40 mVCoordOption). It is a FRAME-ATLAS descriptor, not a texel-size one.
// =============================================================================
struct BuildUVData
{
    // DWARF BrnEffectsUtils.h:412-418. Every member is written by SetupFromMaterial
    // @0x822780C8 in this order (four 16-byte splats then the three trailing scalars at
    // +0x40 / +0x44 / +0x45 -- QuadDraw's `lwz r11, 0x40(r30)` reads muMaterialFlags there).
    VecFloat mvfMaterialFrameCount;         // +0x00  splat4((f32)(s32) material.mFrameCount)
    VecFloat mvfMaterialNumXFrames;         // +0x10  splat4((f32)(u8)  material.mXFrames)
    VecFloat mvfMaterialOneOverNumXFrames;  // +0x20  splat4(1 / that)
    VecFloat mvfMaterialOneOverNumYFrames;  // +0x30  splat4(1 / (f32)(u8) material.mYFrames)
    u32      muMaterialFlags;               // +0x40  material.mFlags, verbatim
    u8       muMaterialUCoordOption;        // +0x44  material.mUCoordOption
    u8       muMaterialVCoordOption;        // +0x45  material.mVCoordOption

    // The two material.mFlags bits this block's consumers test. ⭐ BOTH NAMES ARE THE GAME'S
    // OWN, read out of the X360 Lion authoring token table (LionParticleParser.cpp:190/:191,
    // offset 36 == cParticleMaterial::mFlags) -- not inferred, and not the same bit:
    //   BuildUVs @0x822781E0 tests FLAG_MULTIFRAME       with `clrlwi r11, r11, 31` (0x1)
    //            to choose the frame-atlas cell over the whole texture;
    //   QuadDraw @0x82282330 tests FLAG_INTERFRAMEBLEND  with `rlwinm r11,r11,0,30,30` (0x2)
    //            to decide whether the vertex w lane carries the fractional blend weight
    //            between the current and next frame, or a hard zero.
    static const u32 KU_MATERIAL_FLAG_MULTIFRAME       = 0x1u;
    static const u32 KU_MATERIAL_FLAG_INTERFRAMEBLEND  = 0x2u;

    // DWARF BrnEffectsUtils.h:398 / X360 @0x822780C8. Defined in BrnEffectsBuildUVData.cpp.
    void SetupFromMaterial(const cParticleMaterial& arMaterial);
};

// =============================================================================
// Namespace-scoped VMX helpers (the Hex-Rays "BrnEffects::Utils::*" free functions).
// =============================================================================

// DWARF BrnEffectsUtils.h:428, header-inline: the texture rectangle of one frame.
inline void BuildMultiFrameUV(const BuildUVData& lUVData, const VecFloat lvfFrame,
                              VecFloat& lvfOutU0, VecFloat& lvfOutV0, VecFloat& lvfOutU1, VecFloat& lvfOutV1)
{
    const rw::math::vpu::MaskScalar lMask = CompGreaterEqual(lvfFrame, lUVData.mvfMaterialFrameCount);   // DWARF h:431
    const VecFloat lvfActualFrame = Select(lMask, rw::math::vpu::GetVecFloat_Zero(), VecFloat(__vrfim(lvfFrame.mV)));   // DWARF h:432

    const VecFloat lvfMaterialOneOverNumXFrames = lUVData.mvfMaterialOneOverNumXFrames;   // DWARF h:434
    const VecFloat lvfMaterialOneOverNumYFrames = lUVData.mvfMaterialOneOverNumYFrames;   // DWARF h:435

    const VecFloat lvfRow = VecFloat(__vrfim((lvfActualFrame * lvfMaterialOneOverNumXFrames).mV));   // DWARF h:438
    const VecFloat lvfColumn = lvfActualFrame - lvfRow * lUVData.mvfMaterialNumXFrames;   // DWARF h:439

    lvfOutU0 = lvfColumn * lvfMaterialOneOverNumXFrames;
    lvfOutV0 = lvfRow * lvfMaterialOneOverNumYFrames;
    lvfOutU1 = lvfOutU0 + lvfMaterialOneOverNumXFrames;
    lvfOutV1 = lvfOutV0 + lvfMaterialOneOverNumYFrames;
}

// 0x822781E0 (DWARF BrnEffectsUtils.h:453) -- build the four UV-corner vectors for one
// particle's quad from the material's frame-atlas data and the particle's current/next frame.
// RECONSTRUCTED (BrnEffectsUtils.cpp).
//
// ⚠ EACH OUTPUT IS TWO UV PAIRS, NOT ONE. The DWARF calls QuadDraw's local `laUvUv`, and the
// asm says why: every `vsldoi ..., 8` at the tail welds the CURRENT frame's (u,v) into lanes
// x/y and the NEXT frame's into lanes z/w. The vertex shader blends between them using the
// weight QuadDraw puts in the position's w lane.
//
// ⚠ THE SIGNATURE WAS WRONG until 2026-09-05: this was declared
// `BuildUVs(const Vector4* lpQuad, Vector4* lpaUVsOut)`, which loses the two VecFloat frame
// arguments entirely. The X360 call site inside QuadDraw @0x822823E4 sets r3 = &lUVData,
// r4 = &laUvUv[0], v1 = splat(aPart.Frame()) and v2 = splat(aPart.NextFrame()) -- the two
// vector registers are arguments 2 and 3, which is exactly the DWARF's declaration. An f32/
// vector argument does not consume a GPR slot here, so reading the prototype off the GPRs
// alone dropped them.
void BuildUVs(const BuildUVData& lUVData, const VecFloat lvfCurrentFrame, const VecFloat lvfNextFrame,
              Vector4* laOutputUVs);

// The outlined CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos the DWARF names
// inside FastMatrix33FromEulerXYZ and inside both draw halves' z-only rotation path. The X360
// folds it into every caller (it has NO row in the ledger), and it is exposed here rather than
// copied into each site so the recovered polynomial has exactly one home. lfRadians in, the
// matching sine and cosine out; see the .cpp for the seven recovered coefficients.
void SinCosCycles(f32 lfRadians, f32& arSin, f32& arCos);

// 0x8227E7A8 (DWARF BrnEffectsUtils.h:259) -- the 3x3 rotation matrix Rx*Ry*Rz built from
// packed Euler XYZ angles through a minimax polynomial sin/cos. RECONSTRUCTED
// (BrnEffectsUtils.cpp).
//
// ⚠ IT RETURNS BY VALUE. The X360 passes the 48-byte result through the hidden r3 pointer
// (the three `stvx128 v0, r3, {0,0x10,0x20}` at 0x8227E964/0x8227E990/0x8227E998) and takes
// the angles in v1 -- i.e. exactly the DWARF's `Matrix33 FastMatrix33FromEulerXYZ(Vector3)`,
// not the `(Matrix33*, Vector3)` this file used to declare.
Matrix33 FastMatrix33FromEulerXYZ(Vector3 lv3EulerAngles);

} // namespace Utils
} // namespace BrnEffects
