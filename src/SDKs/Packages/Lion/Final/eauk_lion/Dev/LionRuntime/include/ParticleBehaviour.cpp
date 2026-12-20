// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.cpp
//
// cParticleBehaviour runtime: the build/compile + serialise/relocate path for one
// Lion (eauk_lion) particle-behaviour node. Sibling to the committed Lion homes
// LionSerialiser.* and LionTokeniser.* (whose DataStore / EndianTwiddle this TU
// calls into by name).
//
// Reconstructed store-for-store from the X360 asm for:
//   cParticleBehaviour::Build              @ 0x8290AFE8
//   cParticleBehaviour::BuildColourSteps   @ 0x829094F0
//   cParticleBehaviour::CompileBaseVariance@ 0x82909170
//   cParticleBehaviour::Delocate           @ 0x8290C9E0
//   cParticleBehaviour::GetSerialiseSize   @ 0x8290CCD0
//   cParticleBehaviour::Lerp               @ 0x8290B1F8  (landed 2026-09-06)
//   cParticleBehaviour::Relocate           @ 0x8290CC48
//   cParticleBehaviour::Serialise          @ 0x8290F098
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionCommon.h"
#include "GameSource/Effects/BrnEffectsUtils.h"   // BrnEffects::Utils::ConvertLionColourToVector / ConvertVectorToLionColour
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleWaveForm.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <float.h>

// ----------------------------------------------------------------------------
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h"

// ParticleBehaviour.cpp:42 -- ARTIST's start-up initialiser 0x82C70760 (_cinit slot 0x82CD3114) fills the four lanes of
// 0x83123700 with the float at 0x820FEC38 (0x34000000 == 2^-23 == FLT_EPSILON). No ARTIST function reads it.
// (DWARF also declares the volatile floats dPB_CLAMP_MAX :39 and dPARTICLE_TIME_STEP :40; they need no initialiser.)
const rw::math::vpu::Vector4 kvEpsilon(FLT_EPSILON, FLT_EPSILON, FLT_EPSILON, FLT_EPSILON);

// ----------------------------------------------------------------------------
// small store-for-store helpers (a cVector lane-set is one aligned vector store on
// X360; reproduced here by named lane so no raw-offset access is needed).
// ----------------------------------------------------------------------------
namespace
{
    inline void ZeroVec(cVector& arV)
    {
        arV.Set(0.0f, 0.0f, 0.0f, 0.0f);
    }
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::Init  @ 0x82908EA0
//
// Resets a behaviour node to its authoring defaults (called by cParticleEmitter::Init
// via the descriptor). Every store is reproduced from the X360 asm by named member;
// the non-zero defaults (from the pseudocode's literal constants and the resolved
// rodata: flt_82001CC0=0.0, flt_82001C98=1.0, flt_82001DA0=0.5, flt_820054D0=7.0):
//   mPivotPoint            = (0.5, 0.5, 0.5, 0)
//   mSizeXYZBase           = (0.5, 0.5, 0,   0)
//   mVelBase               = (0,   1,   0,   0)
//   mRGBA0 / mRGBA1        = 0x80808080 (mid-grey, all channels 0x80)
//   mColour[]/mColourStepRGBA[] = 0xFFFFFFFF (all channels 0xFF)
//   mEmissionRateBase = 7.0; mLifeBase / mScale / mCellSize / mSizeBase = 1.0
//   mAlphaFadeOut / mTimeScale / mEmitterEndWeight / mEmitterVelWeight = 1.0
//   mEndOnAlphaFade / mEndOnEndAngle = 1.0
// The colour steps loop (asm 0x82909084..0x829090A0) fills all four mColour[] /
// mColourStepRGBA[] with -1 and all four mColourTime[] / mRGBATime[] with 0.
//
// Init does NOT touch mColourStepsRGBAv[], mDivisors[], the alpha-fade reciprocals,
// mBVCompiled, mRadius, mAABBMin/Max or mEmissionRateHasBeenScaled -- those are left
// as-is (Build() / CompileBaseVariance() derive them later), matching the asm.
// ----------------------------------------------------------------------------
void cParticleBehaviour::Init()
{
    // PS3 line table (0xD2BA84): ParticleBehaviour.cpp:60..:63 are these four stores, ahead of the
    // vector sets (:64..:96); ARTIST stores them at 0x82908EDC..0x82908EF0.
    mEndOnAlphaFade = 1.0f;
    mEndOnScale = 0.0f;
    mEndOnStartAngle = 0.0f;
    mEndOnEndAngle = 1.0f;

    ZeroVec(mAccBase);
    ZeroVec(mAccVariance);
    ZeroVec(mAxisBase);
    ZeroVec(mOffsetRotXYZBase);
    ZeroVec(mOffsetRotXYZVariance);
    ZeroVec(mOffsetRotXYZVelBase);
    ZeroVec(mOffsetRotXYZVelVariance);
    ZeroVec(mOffsetRotXYZAccBase);
    ZeroVec(mOffsetRotXYZAccVariance);
    ZeroVec(mRotXYZBase);
    ZeroVec(mRotXYZVariance);
    ZeroVec(mRotXYZVelBase);
    ZeroVec(mRotXYZVelVariance);
    ZeroVec(mRotXYZAccBase);
    ZeroVec(mRotXYZAccVariance);
    mPivotPoint.Set(0.5f, 0.5f, 0.5f, 0.0f);
    ZeroVec(mPosBase);
    ZeroVec(mPosVariance);
    ZeroVec(mRingRadius);
    mSizeXYZBase.Set(0.5f, 0.5f, 0.0f, 0.0f);
    ZeroVec(mSizeXYZVariance);
    ZeroVec(mSizeXYZVelBase);
    ZeroVec(mSizeXYZVelVariance);
    ZeroVec(mSizeXYZAccBase);
    ZeroVec(mSizeXYZAccVariance);
    mVelBase.Set(0.0f, 1.0f, 0.0f, 0.0f);
    ZeroVec(mVelVariance);
    ZeroVec(mRGBADiff);

    // Colour / colour-step tables: four each, colours -> 0xFFFFFFFF, times -> 0.
    for (u32 luIndex = 0; luIndex < KU_COLOUR_STEP_LIMIT; ++luIndex)
    {
        mColour[luIndex].SetRGBA(0xFF, 0xFF, 0xFF, 0xFF);
        mColourTime[luIndex] = 0.0f;
        mColourStepRGBA[luIndex].SetRGBA(0xFF, 0xFF, 0xFF, 0xFF);
        mRGBATime[luIndex] = 0.0f;
    }
    mColourSteps = 0;

    // PS3 0xD2BA84 reaches colour_c.inl:28 (SetRGBA(r, g, b, a)) for these stores.
    mRGBA0.SetRGBA(0x80, 0x80, 0x80, 0x80);
    mRGBA1.SetRGBA(0x80, 0x80, 0x80, 0x80);
    mRGBABase.SetRGBA(0x00, 0x00, 0x00, 0x00);
    mRGBAVar.SetRGBA(0x00, 0x00, 0x00, 0x00);

    mRibbonParticleCount = 0;
    mEmissionCountClamp = 0;
    mAlphaFadeIn = 0.0f;
    mEmissionCountClampVariance = 0;
    mAlphaFadeOut = 1.0f;
    mRGBAVarianceMode = 0;
    mCellSize = 1.0f;
    mFlags = 0;
    mCloneScaleInTime = 0.0f;
    mpWaveFormAlpha = 0;
    mDragFactorVel = 0.0f;
    mpWaveFormRGB = 0;
    mDragFactorRot = 0.0f;
    mpWaveFormX = 0;
    mDragFactorScale = 0.0f;
    mpWaveFormY = 0;
    mDragFactor = 0.0f;
    mpWaveFormZ = 0;
    mMass = 0.0f;
    mpNext = 0;
    mLifeBase = 1.0f;
    mLifeVariance = 0.0f;
    mEmissionRateBase = 7.0f;
    mEmissionRateVariance = 0.0f;
    mEmitterStartWeight = 0.0f;
    mEmitterEndWeight = 1.0f;
    mEmitterVelWeight = 1.0f;
    mScale = 1.0f;
    mTimeScale = 1.0f;
    mTimeScaleVariance = 0.0f;
    mSizeBase = 1.0f;
    mSizeVariance = 0.0f;
    mSizeVelBase = 0.0f;
    mSizeVelVariance = 0.0f;
    mSizeAccBase = 0.0f;
    mSizeAccVariance = 0.0f;
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::BuildColourSteps  @ 0x829094F0
//
// Packs up to four colour "steps" into mColourStepRGBA[] / mColourTime[] from the
// per-channel mColour[]/mColourTime[] entries, gated by the four colour-step
// flags. mColourSteps counts how many steps were emitted.
//
// asm note: the cColour8 step store uses word (mColourSteps + 0x90) = &mColourStepRGBA[]
// (mColourStepRGBA @ word 0x90=144 / 0x240); the f32 time store uses word
// (mColourSteps + 0x94) = &mRGBATime[] (@ word 0x94=148 / 0x250) -- the packed
// destination, NOT the source mColourTime[] (@ word 140 / 0x230). Reconstructed by name.
// ----------------------------------------------------------------------------
void cParticleBehaviour::BuildColourSteps()
{
    mColourSteps = 0;

    if ((mFlags & E_FLAG_COLOUR_STEP0) != 0)
    {
        mColourStepRGBA[mColourSteps] = mColour[0];
        mRGBATime[mColourSteps]       = mColourTime[0];
        ++mColourSteps;
    }
    if ((mFlags & E_FLAG_COLOUR_STEP1) != 0)
    {
        mColourStepRGBA[mColourSteps] = mColour[1];
        mRGBATime[mColourSteps]       = mColourTime[1];
        ++mColourSteps;
    }
    if ((mFlags & E_FLAG_COLOUR_STEP2) != 0)
    {
        mColourStepRGBA[mColourSteps] = mColour[2];
        mRGBATime[mColourSteps]       = mColourTime[2];
        ++mColourSteps;
    }
    if ((mFlags & E_FLAG_COLOUR_STEP3) != 0)
    {
        mColourStepRGBA[mColourSteps] = mColour[3];
        mRGBATime[mColourSteps]       = mColourTime[3];
        ++mColourSteps;
    }
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::CompileBaseVariance  @ 0x82909170
//
// Packs a flag-selected sequence of (base, variance) f32 pairs into mBVCompiled.
// The leading run is unconditional; subsequent blocks are gated by the BV flags.
// Each pair is written as {base, variance} interleaved from the corresponding
// member vectors' x/y/z lanes. mBVCompiled.size is the number of emitted pairs
// (computed from the running write pointer, asm: (p - base) >> 3).
//
// The asm walks a running f32* (r11); reconstructed here through a named cursor
// over mBVCompiled.aData[] so behaviour and pair count match store-for-store.
// ----------------------------------------------------------------------------
void cParticleBehaviour::CompileBaseVariance()
{
    sParticleBehaviourBaseVariancePack* lpPack = mBVCompiled.aData;

    // Pack the lifetime pair before the three vector groups.
    lpPack->base     = mLifeBase;            // *(this+688)
    lpPack->variance = mLifeVariance;        // *(this+692)
    ++lpPack;

    lpPack[0].base     = mPosBase.x;           // *(this+256)
    lpPack[0].variance = mPosVariance.x;       // *(this+272)
    lpPack[1].base     = mPosBase.y;           // *(this+260)
    lpPack[1].variance = mPosVariance.y;       // *(this+276)
    lpPack[2].base     = mPosBase.z;           // *(this+264)
    lpPack[2].variance = mPosVariance.z;       // *(this+280)
    lpPack[3].base     = mVelBase.x;           // *(this+400)
    lpPack[3].variance = mVelVariance.x;       // *(this+416)
    lpPack[4].base     = mVelBase.y;           // *(this+404)
    lpPack[4].variance = mVelVariance.y;       // *(this+420)
    lpPack[5].base     = mVelBase.z;           // *(this+408)
    lpPack[5].variance = mVelVariance.z;       // *(this+424)
    lpPack[6].base     = mAccBase.x;           // *(this+0)
    lpPack[6].variance = mAccVariance.x;       // *(this+16)
    lpPack[7].base     = mAccBase.y;           // *(this+4)
    lpPack[7].variance = mAccVariance.y;       // *(this+20)
    lpPack[8].base     = mAccBase.z;           // *(this+8)
    lpPack[8].variance = mAccVariance.z;       // *(this+24)
    lpPack += 9;

    // E_BV_AXIS (0x10): three fixed (-1, 2) pairs.
    if ((mFlags & E_BV_AXIS) != 0)
    {
        lpPack[0].base = -1.0f;
        lpPack[0].variance = 2.0f;
        lpPack[1].base = -1.0f;
        lpPack[1].variance = 2.0f;
        lpPack[2].base = -1.0f;
        lpPack[2].variance = 2.0f;
        lpPack += 3;
    }

    // E_BV_OFFSETROT (0x20): offset-rotation base/vel/acc (9 pairs).
    if ((mFlags & E_BV_OFFSETROT) != 0)
    {
        lpPack[0].base     = mOffsetRotXYZBase.x;        // *(this+48)
        lpPack[0].variance = mOffsetRotXYZVariance.x;    // *(this+64)
        lpPack[1].base     = mOffsetRotXYZBase.y;        // *(this+52)
        lpPack[1].variance = mOffsetRotXYZVariance.y;    // *(this+68)
        lpPack[2].base     = mOffsetRotXYZBase.z;        // *(this+56)
        lpPack[2].variance = mOffsetRotXYZVariance.z;    // *(this+72)
        lpPack[3].base     = mOffsetRotXYZVelBase.x;     // *(this+80)
        lpPack[3].variance = mOffsetRotXYZVelVariance.x; // *(this+96)
        lpPack[4].base     = mOffsetRotXYZVelBase.y;     // *(this+84)
        lpPack[4].variance = mOffsetRotXYZVelVariance.y; // *(this+100)
        lpPack[5].base     = mOffsetRotXYZVelBase.z;     // *(this+88)
        lpPack[5].variance = mOffsetRotXYZVelVariance.z; // *(this+104)
        lpPack[6].base     = mOffsetRotXYZAccBase.x;     // *(this+112)
        lpPack[6].variance = mOffsetRotXYZAccVariance.x; // *(this+128)
        lpPack[7].base     = mOffsetRotXYZAccBase.y;     // *(this+116)
        lpPack[7].variance = mOffsetRotXYZAccVariance.y; // *(this+132)
        lpPack[8].base     = mOffsetRotXYZAccBase.z;     // *(this+120)
        lpPack[8].variance = mOffsetRotXYZAccVariance.z; // *(this+136)
        lpPack += 9;
    }

    // Rotation block: E_BV_ROT (0x1) -> the Z-column of rot base/vel/acc only
    // (3 pairs: base.z, velbase.z, accbase.z with their variances), else
    // E_BV_ROTVELACC (0x40) -> the full XYZ rot base/vel/acc (9 pairs).
    // (asm: 0x1 branch reads 0x98/0xA8, 0xB8/0xC8, 0xD8/0xE8 = the .z lanes.)
    const u32 luFlags1 = mFlags;
    if ((luFlags1 & E_BV_ROT) != 0)
    {
        lpPack[0].base     = mRotXYZBase.z;       // *(this+0x98)
        lpPack[0].variance = mRotXYZVariance.z;   // *(this+0xA8)
        lpPack[1].base     = mRotXYZVelBase.z;    // *(this+0xB8)
        lpPack[1].variance = mRotXYZVelVariance.z;// *(this+0xC8)
        lpPack[2].base     = mRotXYZAccBase.z;    // *(this+0xD8)
        lpPack[2].variance = mRotXYZAccVariance.z;// *(this+0xE8)
        lpPack += 3;
    }
    else if ((luFlags1 & E_BV_ROTVELACC) != 0)
    {
        lpPack[0].base     = mRotXYZBase.x;       // *(this+0x90)
        lpPack[0].variance = mRotXYZVariance.x;   // *(this+0xA0)
        lpPack[1].base     = mRotXYZBase.y;       // *(this+0x94)
        lpPack[1].variance = mRotXYZVariance.y;   // *(this+0xA4)
        lpPack[2].base     = mRotXYZBase.z;       // *(this+0x98)
        lpPack[2].variance = mRotXYZVariance.z;   // *(this+0xA8)
        lpPack[3].base     = mRotXYZVelBase.x;    // *(this+0xB0)
        lpPack[3].variance = mRotXYZVelVariance.x;// *(this+0xC0)
        lpPack[4].base     = mRotXYZVelBase.y;    // *(this+0xB4)
        lpPack[4].variance = mRotXYZVelVariance.y;// *(this+0xC4)
        lpPack[5].base     = mRotXYZVelBase.z;    // *(this+0xB8)
        lpPack[5].variance = mRotXYZVelVariance.z;// *(this+0xC8)
        lpPack[6].base     = mRotXYZAccBase.x;    // *(this+0xD0)
        lpPack[6].variance = mRotXYZAccVariance.x;// *(this+0xE0)
        lpPack[7].base     = mRotXYZAccBase.y;    // *(this+0xD4)
        lpPack[7].variance = mRotXYZAccVariance.y;// *(this+0xE4)
        lpPack[8].base     = mRotXYZAccBase.z;    // *(this+0xD8)
        lpPack[8].variance = mRotXYZAccVariance.z;// *(this+0xE8)
        lpPack += 9;
    }

    // Size block: first pair (x base/var) always; E_BV_SIZE_FULL (0x80) -> the
    // full size base/vel/acc (9 pairs), else the size-xyz base diagonal (3 pairs,
    // x already written, then y and z bases).
    const u32 luFlags2 = mFlags;
    lpPack[0].base     = mSizeXYZBase.x;          // *(this+304)
    lpPack[0].variance = mSizeXYZVariance.x;      // *(this+320)
    if ((luFlags2 & E_BV_SIZE_FULL) != 0)
    {
        lpPack[1].base     = mSizeXYZBase.y;       // *(this+308)
        lpPack[1].variance = mSizeXYZVariance.y;   // *(this+324)
        lpPack[2].base     = mSizeXYZBase.z;       // *(this+312)
        lpPack[2].variance = mSizeXYZVariance.z;   // *(this+328)
        lpPack[3].base     = mSizeXYZVelBase.x;    // *(this+336)
        lpPack[3].variance = mSizeXYZVelVariance.x;// *(this+352)
        lpPack[4].base     = mSizeXYZVelBase.y;    // *(this+340)
        lpPack[4].variance = mSizeXYZVelVariance.y;// *(this+356)
        lpPack[5].base     = mSizeXYZVelBase.z;    // *(this+344)
        lpPack[5].variance = mSizeXYZVelVariance.z;// *(this+360)
        lpPack[6].base     = mSizeXYZAccBase.x;    // *(this+368)
        lpPack[6].variance = mSizeXYZAccVariance.x;// *(this+384)
        lpPack[7].base     = mSizeXYZAccBase.y;    // *(this+372)
        lpPack[7].variance = mSizeXYZAccVariance.y;// *(this+388)
        lpPack[8].base     = mSizeXYZAccBase.z;    // *(this+376)
        lpPack[8].variance = mSizeXYZAccVariance.z;// *(this+392)
        lpPack += 9;
    }
    else
    {
        lpPack[1].base     = mSizeXYZVelBase.x;    // *(this+336)
        lpPack[1].variance = mSizeXYZVelVariance.x;// *(this+352)
        lpPack[2].base     = mSizeXYZAccBase.x;    // *(this+368)
        lpPack[2].variance = mSizeXYZAccVariance.x;// *(this+384)
        lpPack += 3;
    }

    // RGBA-variance-mode 2 appends a fixed (0, 1) pair.
    if (mRGBAVarianceMode == 2)
    {
        lpPack[0].base = 0.0f;
        lpPack[0].variance = 1.0f;
        lpPack += 1;
    }

    // size = number of emitted pairs = (cursor - aData) (each pack is 2 f32 = 8
    // bytes; asm computes (bytePtr - this - 736) >> 3).
    mBVCompiled.size = static_cast<u32>(lpPack - mBVCompiled.aData);
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::Build  @ 0x8290AFE8
//
// Finalises a behaviour after load: asserts the wave-alpha flag is clear, derives
// the packed colour base/variance/diff from mRGBA0/mRGBA1, builds the colour steps
// and the compiled base-variance table, and precomputes the alpha-fade reciprocals
// and the (near-zero) divisor guard values.
//
// COLOUR DERIVATION (asm 0x8290B02C..0x8290B160, VMX). ⭐ THE TWO SCALE VECTORS THIS
// COMMENT USED TO CALL "unresolved" ARE RECOVERED (2026-09-03), AND RESOLVING THEM TURNED
// UP A REAL DIVERGENCE IN THIS FUNCTION. Both are dynamically-initialised .bss, so a
// literal scan of the image finds only readers; tools/re/findinit.py finds the CRT thunk:
//
//   unk_82FAC100  <- 0x82C4A110: lfs flt_82010C1C ; vspltw ; stvx128
//                    flt_82010C1C == 0x3B808081 == 0.003921568859368563 == 1/255
//   unk_82FAC220  <- 0x82C4A0B0: lfs flt_82010C20 ; vspltw ; stvx128
//                    flt_82010C20 == 0x437F0000 == 255.0
//
// So the console normalises both colours to 0..1, does the min / max / difference there,
// and multiplies back by 255 before re-quantising with `vctuxs` -- which TRUNCATES toward
// zero, after a `vminfp` clamp at 255. That round trip is not the identity, and it is not
// uniformly harmless either. Measured over every input, in exact float arithmetic:
//
//   mRGBABase = trunc(min(c0,c1)/255 * 255) ... 0 of 256 values differ from min(c0,c1).
//               The identity holds, so `min` is a PROVEN-exact reconstruction.
//   mRGBAVar  = trunc((max/255 - min/255) * 255) ... 16,612 of 65,536 channel pairs
//               differ from (max - min), always low by one count -- c0=3, c1=4 gives
//               0.99999994, which truncates to 0, not 1.
//   mRGBADiff = (c1/255 - c0/255) * 255 ... 49,398 of 65,536 pairs differ from (c1 - c0),
//               by about a ulp (c0=0, c1=3 gives 3.000000238).
//
// The previous reconstruction wrote (max - min) and (c1 - c0) directly, so it was right
// for mRGBABase and wrong for the other two. Both are now written as the console's own
// arithmetic. The variance one is behavioural, not cosmetic: it is the per-particle colour
// spread, and a quarter of all channel pairs were getting one extra count of it.
// ----------------------------------------------------------------------------
// The two scale vectors are BrnEffects::Utils::K_VECFLOAT_ONEOVER255 (unk_82FAC100) and K_VECFLOAT_255
// (unk_82FAC220), DWARF BrnEffectsUtils.h:45 / :43; ConvertLionColourToVector / ConvertVectorToLionColour
// (BrnEffectsUtils.h:372 / :349) expand the unpack and the clamped, truncating pack, so Build calls them.

void cParticleBehaviour::Build()
{
    CGS_ASSERT_AT((mFlags & E_DO_WAVEALPHA) == 0,
        "( mFlags & cParticleBehaviour::eDO_WAVEALPHA ) == 0",
        "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\include/ParticleBehaviour.cpp",
        343 /* ARTIST 0x8290B024 */);

    // DWARF locals lColour0 / lColour1 (:402 / :403), lMinRGBA / lMaxRGBA / lVarRGBA (:405..:407): both colours as
    // unit vectors, then ARTIST's vminfp / vmaxfp / vsubfp (0x8290B0B8..0x8290B0CC).
    const rw::math::vpu::Vector4 lColour0 = BrnEffects::Utils::ConvertLionColourToVector(mRGBA0);
    const rw::math::vpu::Vector4 lColour1 = BrnEffects::Utils::ConvertLionColourToVector(mRGBA1);
    const rw::math::vpu::Vector4 lMinRGBA = rw::math::vpu::Min(lColour0, lColour1);
    const rw::math::vpu::Vector4 lMaxRGBA = rw::math::vpu::Max(lColour0, lColour1);
    const rw::math::vpu::Vector4 lVarRGBA = lMaxRGBA - lMinRGBA;

    // asm 0x8290B0C4..0x8290B108 and 0x8290B10C..0x8290B154 -- min and range packed into mRGBABase / mRGBAVar.
    mRGBABase = BrnEffects::Utils::ConvertVectorToLionColour(lMinRGBA);
    mRGBAVar = BrnEffects::Utils::ConvertVectorToLionColour(lVarRGBA);

    // asm 0x8290B158..0x8290B160 -- the signed difference scaled to 0..255 and stored as one vector
    // (`vmulfp128` by the K_VECFLOAT_255 splat, `stvx128 v0,r31,r7` with r7 == 0x1B0). DWARF's cVector has no
    // vector-register setter, so the store is the same __stvx cVector's own members use.
    __stvx((lColour1 - lColour0) * BrnEffects::Utils::K_VECFLOAT_255, &mRGBADiff, 0);

    BuildColourSteps();

    // Alpha-fade reciprocals (asm 0x8290B168..0x8290B1C4).
    mZero = 0.0f;                                // *(this+616)
    mAlphaFadeInInv = (mAlphaFadeIn != 0.0f) ? (1.0f / mAlphaFadeIn) : 1.0f;

    f32 c0 = 1.0f - mAlphaFadeOut;   // DWARF ParticleBehaviour.cpp:421 `FP32 c0` (FP32 is f32)
    mAlphaFadeOutPlusInvOneMinusAlphaFadeOut = mAlphaFadeOut + c0;
    mNegInvOneMinusAlphaFadeOut = -((c0 != 0.0f) ? (1.0f / c0) : 1.0f);

    // Near-zero divisor guards (asm 0x8290B1C8..0x8290B1D8 store 1e-30 to all four).
    mDivisors[3] = 1.0e-30f;
    mDivisors[2] = 1.0e-30f;
    mDivisors[1] = 1.0e-30f;
    mDivisors[0] = 1.0e-30f;

    CompileBaseVariance();
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::Delocate  @ 0x8290C9E0
//
// Prepares the behaviour for serialisation to a different-endian target. When the
// endian-twiddle flag is set, each present waveform delocates through its own
// token table before the links are converted to offsets. The behaviour token
// table then twiddles the behaviour fields and the six offsets are repacked.
// ----------------------------------------------------------------------------
void cParticleBehaviour::Delocate(u32 aEndianTwiddleFlag)
{
    if (this == 0)
        return;

    mpWaveFormX->Delocate(aEndianTwiddleFlag);
    mpWaveFormY->Delocate(aEndianTwiddleFlag);
    mpWaveFormZ->Delocate(aEndianTwiddleFlag);
    mpWaveFormAlpha->Delocate(aEndianTwiddleFlag);
    mpWaveFormRGB->Delocate(aEndianTwiddleFlag);

    // Convert each present link to a base-relative byte offset from `this`.
    if (mpWaveFormX != 0)   // 0x8290C9E0
        mpWaveFormX = reinterpret_cast<cParticleWaveForm*>(reinterpret_cast<u32>(mpWaveFormX) - reinterpret_cast<u32>(this));
    if (mpWaveFormY != 0)   // 0x8290C9E0
        mpWaveFormY = reinterpret_cast<cParticleWaveForm*>(reinterpret_cast<u32>(mpWaveFormY) - reinterpret_cast<u32>(this));
    if (mpWaveFormZ != 0)   // 0x8290C9E0
        mpWaveFormZ = reinterpret_cast<cParticleWaveForm*>(reinterpret_cast<u32>(mpWaveFormZ) - reinterpret_cast<u32>(this));
    if (mpWaveFormAlpha != 0)   // 0x8290C9E0
        mpWaveFormAlpha = reinterpret_cast<cParticleWaveForm*>(reinterpret_cast<u32>(mpWaveFormAlpha) - reinterpret_cast<u32>(this));
    if (mpWaveFormRGB != 0)   // 0x8290C9E0
        mpWaveFormRGB = reinterpret_cast<cParticleWaveForm*>(reinterpret_cast<u32>(mpWaveFormRGB) - reinterpret_cast<u32>(this));
    if (mpNext != 0)   // 0x8290C9E0
        mpNext = reinterpret_cast<cParticleBehaviour*>(reinterpret_cast<u32>(mpNext) - reinterpret_cast<u32>(this));

    if (aEndianTwiddleFlag)
    {
        gLionParticleParserBehTokenTable.EndianTwiddle(this);

        // DecFIGS ParticleBehaviour.cpp:832..837 records six separate byte-pointer
        // scopes. ARTIST 0x8290CB28..0x8290CC2C packs each offset high byte first.
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpWaveFormX);   // 0x8290C9E0
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpWaveFormY);   // 0x8290C9E0
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpWaveFormZ);   // 0x8290C9E0
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpWaveFormAlpha);   // 0x8290C9E0
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpWaveFormRGB);   // 0x8290C9E0
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpNext);   // 0x8290C9E0
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
    }
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::Relocate  @ 0x8290CC48
//
// Inverse of the pointer->offset conversion in Delocate: re-bases each present
// wave-form / next offset back into an absolute pointer relative to `this`.
// ----------------------------------------------------------------------------
void cParticleBehaviour::Relocate()
{
    if (this == 0)   // ARTIST 0x8290CC48: an absent behaviour needs no relocation.
        return;

    // asm words 178..183 -- each a 32-bit slot re-based against `this`.
    if (mpWaveFormX)
        mpWaveFormX = LionRelocate(mpWaveFormX, this);
    if (mpWaveFormY)
        mpWaveFormY = LionRelocate(mpWaveFormY, this);
    if (mpWaveFormZ)
        mpWaveFormZ = LionRelocate(mpWaveFormZ, this);
    if (mpWaveFormAlpha)
        mpWaveFormAlpha = LionRelocate(mpWaveFormAlpha, this);
    if (mpWaveFormRGB)
        mpWaveFormRGB = LionRelocate(mpWaveFormRGB, this);
    if (mpNext)
        mpNext = LionRelocate(mpNext, this);
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::GetSerialiseSize  @ 0x8290CCD0
//
// Adds this behaviour's serialised size to the serialiser's running data size:
// sizeof(cParticleBehaviour) (1216 bytes / 0x4C0) plus 64 bytes for each present
// wave-form (X/Y/Z/Alpha/RGB). The running total lives in the serialiser member
// reached at +0x14 on X360 (mDataSize).
//
// DecFIGS D2007C also names the shared data sizing and waveform operations.
// ----------------------------------------------------------------------------
void cParticleBehaviour::GetSerialiseSize(cLionSerialiser& aSer) const
{
    if (this != 0)
    {
        aSer.DataSizeUpdate(sizeof(cParticleBehaviour));

        // Each waveform owns its optional-slot check and aligned reserve.
        mpWaveFormX->GetSerialiseSize(aSer);
        mpWaveFormY->GetSerialiseSize(aSer);
        mpWaveFormZ->GetSerialiseSize(aSer);
        mpWaveFormAlpha->GetSerialiseSize(aSer);
        mpWaveFormRGB->GetSerialiseSize(aSer);
    }
}

// ----------------------------------------------------------------------------
// cParticleBehaviour::Serialise  @ 0x8290F098
//
// Copies the behaviour (1216 bytes) into the serialiser's data area via DataStore,
// then copies each present wave-form (56 bytes) and stores the relocated wave-form
// pointer in the just-written copy. Returns the destination copy, or null if this
// is null. mpRGB / mpNext are handled by the descriptor-level Serialise; this only
// rewrites the five wave-form pointers (mpWaveFormX..mpWaveFormRGB) in the copy.
// ----------------------------------------------------------------------------
cParticleBehaviour* cParticleBehaviour::Serialise(cLionSerialiser& aSer) const
{
    cParticleBehaviour* lpCopy = 0;
    if (this != 0)
    {
        lpCopy =
            reinterpret_cast<cParticleBehaviour*>(aSer.DataStore(this, 1216));

        cParticleWaveForm* lpStoredX = 0;
        if (mpWaveFormX)
            lpStoredX = reinterpret_cast<cParticleWaveForm*>(aSer.DataStore(mpWaveFormX, 56));   // DataStore returns the copy (0x8290F098)
        lpCopy->mpWaveFormX = lpStoredX;

        cParticleWaveForm* lpStoredY = 0;
        if (mpWaveFormY)
            lpStoredY = reinterpret_cast<cParticleWaveForm*>(aSer.DataStore(mpWaveFormY, 56));   // DataStore returns the copy (0x8290F098)
        lpCopy->mpWaveFormY = lpStoredY;

        cParticleWaveForm* lpStoredZ = 0;
        if (mpWaveFormZ)
            lpStoredZ = reinterpret_cast<cParticleWaveForm*>(aSer.DataStore(mpWaveFormZ, 56));   // DataStore returns the copy (0x8290F098)
        lpCopy->mpWaveFormZ = lpStoredZ;

        cParticleWaveForm* lpStoredAlpha = 0;
        if (mpWaveFormAlpha)
            lpStoredAlpha = reinterpret_cast<cParticleWaveForm*>(aSer.DataStore(mpWaveFormAlpha, 56));   // DataStore returns the copy (0x8290F098)
        lpCopy->mpWaveFormAlpha = lpStoredAlpha;

        cParticleWaveForm* lpStoredRGB = 0;
        if (mpWaveFormRGB)
            lpStoredRGB = reinterpret_cast<cParticleWaveForm*>(aSer.DataStore(mpWaveFormRGB, 56));   // DataStore returns the copy (0x8290F098)
        lpCopy->mpWaveFormRGB = lpStoredRGB;
    }
    return lpCopy;
}

// ============================================================================================
// cParticleBehaviour::Lerp  @ 0x8290B1F8   (ParticleBehaviour.cpp:518)   -- 1,530 instructions
//
// Interpolates two behaviour layers of one descriptor's chain into this (scratch) behaviour.
// cParticleEmitter::Blend @0x8290F730 is the ONLY caller: it walks the chain to layer N and
// layer N+1 and calls this with the fractional part of the effect's scaler position, then
// publishes the result as mpCurrentBehaviour. Everything below is read out of the X360
// listing; nothing here is inferred from the PS3 build except the NAMES of the four helpers
// the console inlined (cVector::Lerp / cVector::Lerp4 / cColour8::Lerp / imin), which the
// DecFIGS DWARF supplies at ParticleBehaviour.cpp:518-763.
//
// ⭐ THE FUNCTION IS BRANCH-FREE APART FROM ONE 4-ITERATION LOOP AND ELEVEN SNAP TESTS.
// 1,530 instructions, 3 `bl`, no early-outs, no null checks (Blend does not make one either).
// The whole body is FIVE kinds of operation applied to the 1216-byte record:
//
//   29x  cVector::Lerp   -- the 3-lane vector members            (see Vector.h's own banner)
//    1x  cVector::Lerp4  -- mRGBADiff, all four lanes            0x8290C3C0
//   35x  a scalar (hi-lo)*w+lo, one `fsubs` + one `fmadds`, unrolled
//    4x  cColour8::Lerp + the 36th scalar, in one loop           0x8290C1FC..0x8290C3B0
//    3x  cColour8::Lerp unrolled  (mRGBA0 / mRGBA1 / mRGBAVar)   0x8290C3E8 / C580 / C71C
//   11x  a hard SNAP to whichever layer is nearer                0x8290C8A8..0x8290C9DC
//  then  Build(), tail-called at 0x8290C9C0 / 0x8290C9D4.
//
// ⭐⭐ WHY Build() AT THE END, AND WHY THE SET OF FIELDS LOOKS INCOMPLETE. Lerp writes the
// AUTHORED half of the record and lets Build() re-derive the rest -- that is why nothing here
// touches mColourStepRGBA[], mDivisors[], mBVCompiled, mZero, the three alpha-fade reciprocals
// or mRGBABase. Build @0x8290AFE8 rewrites every one of them from the fields Lerp just wrote,
// and CompileBaseVariance repacks the base/variance table underneath it.
//   ⚠ THREE OF THE FIELDS LERPED HERE ARE THEN OVERWRITTEN BY THAT SAME Build(), and they are
//   reproduced anyway because the console does the work: mRGBADiff (Build's `stvx128 v0, r31,
//   r7` with r7 == 432 == 0x1B0), mRGBAVar (Build stores 0x21C) and mRGBATime[0..3] (Build ->
//   BuildColourSteps repacks them). A decomp that drops "dead" console work has no way to
//   notice when a later change makes it live.
//
// ⛔ FOUR AUTHORED FIELDS ARE LEFT UNTOUCHED BY BOTH Lerp AND Build, so a blended layer keeps
// whatever the scratch behaviour already held for them: mCloneScaleInTime (0x284), mRadius
// (0x2B8), mpNext (0x2DC) and mEmissionRateHasBeenScaled (0x460). mpNext being left alone is
// clearly deliberate -- the scratch layer is not IN the chain. The other three are the
// console's own omission; there is no instruction at any address that writes them here, and
// inventing one would be exactly the "silent fix" this project keeps paying for.
// mColourStepsRGBAv[] (0x1C0) is not written either; it is derived downstream.
//
// ⭐⭐ THE COLOUR PATH IS FIXED-POINT, NOT FLOAT, AND IT IS LOSSY AT BOTH ENDS. The weight is
// quantised to a byte (0x8290C19C `fmuls f13, f1, flt_82010C20` with flt_82010C20 == 255.0f,
// then `fctidz` -- truncate toward zero -- then `lbz` of the low byte at 0x8290C1BC), and each
// channel is scaled with `(channel * w) >> 8`. The two halves therefore sum to 255/256 of the
// input, not to 1: at aWeight == 0 a channel of 200 comes out as (200*255)>>8 == 199. That
// one-count darkening is the console's arithmetic and is reproduced exactly; "correcting" it
// to a float lerp would change every blended particle colour in the game.
//
// ⭐ THE ELEVEN SNAPS ARE NOT A THRESHOLD ON THE EFFECT -- THEY ARE PER FIELD. mFlags,
// mColourSteps, mRGBAVarianceMode, the two emission-count clamps, mRibbonParticleCount and the
// five wave-form links cannot be interpolated (they are enums, counts and pointers), so each
// one is copied whole from whichever layer is nearer. The constant is flt_82001DA0 == 0.5f,
// read out of the image; the branch is `fcmpu cr6, f1, f0` + `bge`, i.e. the UPPER layer wins
// the tie at exactly 0.5 and also wins if aWeight is NaN (bge is taken when LT is clear, and
// an unordered compare clears LT). `(aWeight < 0.5f) ? apBeh0 : apBeh1` reproduces both.
//
// ⚠ mDragFactorVel / mDragFactorRot / mDragFactorScale ARE LERPED TWICE, and that is in the
// binary, not a transcription slip: the identical three-scalar block appears at
// 0x8290BFE0..0x8290C018 (beside mDragFactor) and again at 0x8290C134..0x8290C188 (beside
// mMass). Both read apBeh0/apBeh1 and write this, so the second is exactly idempotent -- a
// copy-paste in the original source. Kept, because removing it would make the reconstruction
// disagree with the listing for no gain.
//
// ⚠ FIELD ORDER BELOW IS THE ORDER THE STORES HAPPEN, not declaration order -- e.g. the four
// mEndOn* scalars land between mAxisBase and mOffsetRotXYZBase (0x8290B380), and mPivotPoint
// lands between mOffsetRotXYZAccVariance and mRotXYZBase (0x8290B6B4). Every operation reads
// only apBeh0/apBeh1 and writes only this, so the order is not load-bearing; it is preserved
// so the body can be walked against the listing line by line.
// ============================================================================================
namespace
{
// The scalar arm the console emits 36 times: one `fsubs` for the difference, one `fmadds` for
// the weighted add. (The console's fmadds rounds once; a host multiply-add rounds twice. This
// is a semantic-parity decomp, so the shape is kept and the last-bit difference is not.)
inline f32 LerpF32(const f32 afA, const f32 afB, const f32 afT)
{
    const f32 lfDiff = afB - afA;
    return lfDiff * afT + afA;
}

// flt_82001DA0 -- the snap point for the eleven non-interpolatable fields.
const f32 KF_LAYER_SNAP = 0.5f;

// flt_82010C20 -- the weight's fixed-point scale. Same constant Build() uses to go back from
// unit floats to bytes, under the name KF_COLOUR_UNIT_TO_U8 above.
const f32 KF_COLOUR_WEIGHT_SCALE = 255.0f;

}  // namespace

// cColour8::operator* / operator+ / Lerp(U8) (Colour.h:73 / :65 / :99, asm 0x8290C204..0x8290C298 and
// 0x8290C320..0x8290C364, with three unrolled twins each) are header-inline members in the original
// (colour_c.inl; the universe holds no out-of-line copy), so their bodies live in eauk_common/Common/
// Colour.h with the reasoning about the dead clamps.

void cParticleBehaviour::Lerp(const cParticleBehaviour* apBeh0,
                              const cParticleBehaviour* apBeh1,
                              const f32 aWeight)
{
    // ParticleBehaviour.cpp:521 -- the weight splat the 30 vector lerps all multiply by. The
    // console builds it once on the stack (four `stfs f1` at 0x8290B230..0x8290B23C) and loads
    // it into v0 at 0x8290B25C; v0 then survives to the last vector op at 0x8290C3D0.
    cVector lvWeight;
    lvWeight.Set(aWeight, aWeight, aWeight, aWeight);

    // --- 0x8290B204 .. 0x8290B37C -------------------------------------------------------
    mAccBase.Lerp(apBeh0->mAccBase, apBeh1->mAccBase, lvWeight);
    mAccVariance.Lerp(apBeh0->mAccVariance, apBeh1->mAccVariance, lvWeight);
    mAxisBase.Lerp(apBeh0->mAxisBase, apBeh1->mAxisBase, lvWeight);

    // --- 0x8290B380 .. 0x8290B3D0 -- the four end-on scalars, out of declaration order ----
    mEndOnAlphaFade  = LerpF32(apBeh0->mEndOnAlphaFade,  apBeh1->mEndOnAlphaFade,  aWeight);
    mEndOnScale      = LerpF32(apBeh0->mEndOnScale,      apBeh1->mEndOnScale,      aWeight);
    mEndOnStartAngle = LerpF32(apBeh0->mEndOnStartAngle, apBeh1->mEndOnStartAngle, aWeight);
    mEndOnEndAngle   = LerpF32(apBeh0->mEndOnEndAngle,   apBeh1->mEndOnEndAngle,   aWeight);

    // --- 0x8290B3D4 .. 0x8290BF4C -- the remaining 26 vector members ---------------------
    mOffsetRotXYZBase.Lerp(apBeh0->mOffsetRotXYZBase, apBeh1->mOffsetRotXYZBase, lvWeight);
    mOffsetRotXYZVariance.Lerp(apBeh0->mOffsetRotXYZVariance,
                               apBeh1->mOffsetRotXYZVariance, lvWeight);
    mOffsetRotXYZVelBase.Lerp(apBeh0->mOffsetRotXYZVelBase,
                              apBeh1->mOffsetRotXYZVelBase, lvWeight);
    mOffsetRotXYZVelVariance.Lerp(apBeh0->mOffsetRotXYZVelVariance,
                                  apBeh1->mOffsetRotXYZVelVariance, lvWeight);
    mOffsetRotXYZAccBase.Lerp(apBeh0->mOffsetRotXYZAccBase,
                              apBeh1->mOffsetRotXYZAccBase, lvWeight);
    mOffsetRotXYZAccVariance.Lerp(apBeh0->mOffsetRotXYZAccVariance,
                                  apBeh1->mOffsetRotXYZAccVariance, lvWeight);

    // 0x8290B6B4 -- mPivotPoint, emitted between the offset-rot block and the rot block.
    mPivotPoint.Lerp(apBeh0->mPivotPoint, apBeh1->mPivotPoint, lvWeight);

    mRotXYZBase.Lerp(apBeh0->mRotXYZBase, apBeh1->mRotXYZBase, lvWeight);
    mRotXYZVariance.Lerp(apBeh0->mRotXYZVariance, apBeh1->mRotXYZVariance, lvWeight);
    mRotXYZVelBase.Lerp(apBeh0->mRotXYZVelBase, apBeh1->mRotXYZVelBase, lvWeight);
    mRotXYZVelVariance.Lerp(apBeh0->mRotXYZVelVariance, apBeh1->mRotXYZVelVariance, lvWeight);
    mRotXYZAccBase.Lerp(apBeh0->mRotXYZAccBase, apBeh1->mRotXYZAccBase, lvWeight);
    mRotXYZAccVariance.Lerp(apBeh0->mRotXYZAccVariance, apBeh1->mRotXYZAccVariance, lvWeight);

    mPosBase.Lerp(apBeh0->mPosBase, apBeh1->mPosBase, lvWeight);
    mPosVariance.Lerp(apBeh0->mPosVariance, apBeh1->mPosVariance, lvWeight);
    mRingRadius.Lerp(apBeh0->mRingRadius, apBeh1->mRingRadius, lvWeight);

    mSizeXYZBase.Lerp(apBeh0->mSizeXYZBase, apBeh1->mSizeXYZBase, lvWeight);
    mSizeXYZVariance.Lerp(apBeh0->mSizeXYZVariance, apBeh1->mSizeXYZVariance, lvWeight);
    mSizeXYZVelBase.Lerp(apBeh0->mSizeXYZVelBase, apBeh1->mSizeXYZVelBase, lvWeight);
    mSizeXYZVelVariance.Lerp(apBeh0->mSizeXYZVelVariance,
                             apBeh1->mSizeXYZVelVariance, lvWeight);
    mSizeXYZAccBase.Lerp(apBeh0->mSizeXYZAccBase, apBeh1->mSizeXYZAccBase, lvWeight);
    mSizeXYZAccVariance.Lerp(apBeh0->mSizeXYZAccVariance,
                             apBeh1->mSizeXYZAccVariance, lvWeight);

    mVelBase.Lerp(apBeh0->mVelBase, apBeh1->mVelBase, lvWeight);
    mVelVariance.Lerp(apBeh0->mVelVariance, apBeh1->mVelVariance, lvWeight);

    // 0x8290BEB4 / 0x8290BF20 -- the drive-time bounds travel with the layer.
    mAABBMin.Lerp(apBeh0->mAABBMin, apBeh1->mAABBMin, lvWeight);
    mAABBMax.Lerp(apBeh0->mAABBMax, apBeh1->mAABBMax, lvWeight);

    // --- 0x8290BF54 .. 0x8290C1F8 -- the scalar run ---------------------------------------
    // The four step times are four separate blocks in the listing, and the DWARF puts only
    // ONE loop scope in this function (ParticleBehaviour.cpp:622, the colour loop below), so
    // they are written out rather than re-rolled.
    mRGBATime[0] = LerpF32(apBeh0->mRGBATime[0], apBeh1->mRGBATime[0], aWeight);
    mRGBATime[1] = LerpF32(apBeh0->mRGBATime[1], apBeh1->mRGBATime[1], aWeight);
    mRGBATime[2] = LerpF32(apBeh0->mRGBATime[2], apBeh1->mRGBATime[2], aWeight);
    mRGBATime[3] = LerpF32(apBeh0->mRGBATime[3], apBeh1->mRGBATime[3], aWeight);

    mAlphaFadeIn  = LerpF32(apBeh0->mAlphaFadeIn,  apBeh1->mAlphaFadeIn,  aWeight);
    mAlphaFadeOut = LerpF32(apBeh0->mAlphaFadeOut, apBeh1->mAlphaFadeOut, aWeight);
    mCellSize     = LerpF32(apBeh0->mCellSize,     apBeh1->mCellSize,     aWeight);

    // 0x8290BFE0..0x8290C018 -- first of the two identical drag blocks (see the banner).
    mDragFactorVel   = LerpF32(apBeh0->mDragFactorVel,   apBeh1->mDragFactorVel,   aWeight);
    mDragFactorRot   = LerpF32(apBeh0->mDragFactorRot,   apBeh1->mDragFactorRot,   aWeight);
    mDragFactorScale = LerpF32(apBeh0->mDragFactorScale, apBeh1->mDragFactorScale, aWeight);

    mDragFactor = LerpF32(apBeh0->mDragFactor, apBeh1->mDragFactor, aWeight);

    mSizeBase        = LerpF32(apBeh0->mSizeBase,        apBeh1->mSizeBase,        aWeight);
    mSizeVariance    = LerpF32(apBeh0->mSizeVariance,    apBeh1->mSizeVariance,    aWeight);
    mSizeVelBase     = LerpF32(apBeh0->mSizeVelBase,     apBeh1->mSizeVelBase,     aWeight);
    mSizeVelVariance = LerpF32(apBeh0->mSizeVelVariance, apBeh1->mSizeVelVariance, aWeight);
    mSizeAccBase     = LerpF32(apBeh0->mSizeAccBase,     apBeh1->mSizeAccBase,     aWeight);
    mSizeAccVariance = LerpF32(apBeh0->mSizeAccVariance, apBeh1->mSizeAccVariance, aWeight);

    mEmissionRateBase     = LerpF32(apBeh0->mEmissionRateBase,
                                    apBeh1->mEmissionRateBase, aWeight);
    mEmissionRateVariance = LerpF32(apBeh0->mEmissionRateVariance,
                                    apBeh1->mEmissionRateVariance, aWeight);

    mEmitterStartWeight = LerpF32(apBeh0->mEmitterStartWeight,
                                  apBeh1->mEmitterStartWeight, aWeight);
    mEmitterEndWeight   = LerpF32(apBeh0->mEmitterEndWeight,
                                  apBeh1->mEmitterEndWeight, aWeight);
    mEmitterVelWeight   = LerpF32(apBeh0->mEmitterVelWeight,
                                  apBeh1->mEmitterVelWeight, aWeight);

    mLifeBase     = LerpF32(apBeh0->mLifeBase,     apBeh1->mLifeBase,     aWeight);
    mLifeVariance = LerpF32(apBeh0->mLifeVariance, apBeh1->mLifeVariance, aWeight);

    // 0x8290C134..0x8290C188 -- the SECOND copy of the drag block. Idempotent, and in the
    // binary; see the banner.
    mDragFactorVel   = LerpF32(apBeh0->mDragFactorVel,   apBeh1->mDragFactorVel,   aWeight);
    mDragFactorRot   = LerpF32(apBeh0->mDragFactorRot,   apBeh1->mDragFactorRot,   aWeight);
    mDragFactorScale = LerpF32(apBeh0->mDragFactorScale, apBeh1->mDragFactorScale, aWeight);

    mMass  = LerpF32(apBeh0->mMass,  apBeh1->mMass,  aWeight);
    mScale = LerpF32(apBeh0->mScale, apBeh1->mScale, aWeight);

    mTimeScale         = LerpF32(apBeh0->mTimeScale,         apBeh1->mTimeScale,         aWeight);
    mTimeScaleVariance = LerpF32(apBeh0->mTimeScaleVariance, apBeh1->mTimeScaleVariance, aWeight);

    // --- 0x8290C138 .. 0x8290C1C8 -- the byte weight and its complement -------------------
    // `fmuls` by 255.0, `fctidz` (truncate toward zero), then the LOW byte of the 64-bit
    // result. Blend only ever calls with aWeight in (0.01, 0.99), so this lands in [2, 252];
    // the byte truncation of anything else is the console's own and is reproduced as written.
    const u8 luWeight8 = static_cast<u8>(static_cast<s64>(aWeight * KF_COLOUR_WEIGHT_SCALE));

    // --- 0x8290C1FC .. 0x8290C3B0 -- ParticleBehaviour.cpp:622 ---------------------------
    // The console counts r27 down from 4 and walks three pointer differences (r25 = hi - lo,
    // r24 = this - lo, r23 = hi - this) off one cursor; re-rolled to the source's own index.
    for (u32 luIndex = 0; luIndex < KU_COLOUR_STEP_LIMIT; ++luIndex)
    {
        mColour[luIndex].Lerp(apBeh0->mColour[luIndex], apBeh1->mColour[luIndex], luWeight8);
        mColourTime[luIndex] = LerpF32(apBeh0->mColourTime[luIndex],
                                       apBeh1->mColourTime[luIndex], aWeight);
    }

    // --- 0x8290C3B4 .. 0x8290C8C0 --------------------------------------------------------
    mRGBADiff.Lerp4(apBeh0->mRGBADiff, apBeh1->mRGBADiff, lvWeight);
    mRGBA0.Lerp(apBeh0->mRGBA0, apBeh1->mRGBA0, luWeight8);
    mRGBA1.Lerp(apBeh0->mRGBA1, apBeh1->mRGBA1, luWeight8);
    mRGBAVar.Lerp(apBeh0->mRGBAVar, apBeh1->mRGBAVar, luWeight8);

    // --- 0x8290C8A8 .. 0x8290C9DC -- the eleven snaps -------------------------------------
    // The console re-tests `fcmpu cr6, f1, f0` before each field; f0 is loaded once at
    // 0x8290C89C and never reloaded, so one decision covers all eleven.
    const cParticleBehaviour* const lpNearestLayer = (aWeight < KF_LAYER_SNAP) ? apBeh0 : apBeh1;

    mRibbonParticleCount        = lpNearestLayer->mRibbonParticleCount;         // 0x480
    mColourSteps                = lpNearestLayer->mColourSteps;                 // 0x260
    mEmissionCountClamp         = lpNearestLayer->mEmissionCountClamp;          // 0x2C0
    mEmissionCountClampVariance = lpNearestLayer->mEmissionCountClampVariance;  // 0x464
    mFlags                      = lpNearestLayer->mFlags;                       // 0x2C4
    mRGBAVarianceMode           = lpNearestLayer->mRGBAVarianceMode;            // 0x264
    mpWaveFormX                 = lpNearestLayer->mpWaveFormX;                  // 0x2C8
    mpWaveFormY                 = lpNearestLayer->mpWaveFormY;                  // 0x2CC
    mpWaveFormZ                 = lpNearestLayer->mpWaveFormZ;                  // 0x2D0
    mpWaveFormAlpha             = lpNearestLayer->mpWaveFormAlpha;              // 0x2D4
    mpWaveFormRGB               = lpNearestLayer->mpWaveFormRGB;                // 0x2D8

    // 0x8290C9C0 / 0x8290C9D4 -- a tail call, duplicated by the compiler into both arms of
    // the last snap. Re-derives everything Lerp deliberately did not write.
    Build();
}
