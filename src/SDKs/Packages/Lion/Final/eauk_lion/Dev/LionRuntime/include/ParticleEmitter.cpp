// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.cpp
//
// cParticleEmitter::Init @0x82913228 -- the one emitter body this build actually RUNS.
//
// ⭐ WHY IT MATTERS: cParticleEmitterManager::AppInit @0x82913470 calls Init(nullptr) on every
// pooled emitter, and AppInit runs inside cLionFX::Init, which ParticleModule::Prepare now
// calls on every boot. So this is not a "for later" body -- it executes 256 times before the
// first frame.
//
// 2026-09-03: three more bodies join it --
//   * InitialiseParticle @0x829116A8 -- fills a particle's fourteen nucleus channels, and the
//     reason sParticleNucleus needed a real layout at all;
//   * ParticleInsert     @0x829133C8 -- its only caller: reserve a bucket slot, initialise it;
//   * IsGenerating       @0x8290D538 -- the pause / life / repeat schedule that decides whether
//     this emitter emits anything in a given time window.
// ⚠ NONE OF THE THREE IS REACHED YET, and that is stated rather than implied: the chain above
// them (Update -> Generate -> Emit) is not reconstructed, so nothing calls ParticleInsert.
//
// The rest of the emitter -- Update (the simulation core), DeInit, Bind, BucketRemove -- is
// bodied further down in this file.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBindings.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleTrigger.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffectManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleScaler.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBucketManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h"   // SpawnSubEmitter registers through the manager singleton
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/RenderedParticle.h"   // the per-particle RENDER record the behaviour processors write
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleWaveForm.h"    // ParticleBuild samples the three position wave forms
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/Effects/Particles/LionPerfMon.h"
#include "GameSource/Effects/BrnEffectsUtils.h"   // BrnEffects::Utils::ConvertLionColourToVector (DWARF :372)
#include "rw/math/vpu/matrix44_operation.h"   // Matrix44FromEulerXYZ / TransformVector (DWARF matrix44_operation_inline.h:372 / :304)
#include <cmath>   // floorf / fabsf -- Blend's de-optimised magic-number floor

#include <vectorintrinsics.h>   // native VMX round-to-nearest (vrfin)
#include <xtl.h>               // xboxmath.h: XM_2PI / XM_1DIV2PI, the range-reduction constants (g_XMPiConstants0)
#include <cstdlib>   // rand -- InitialiseParticle's random start frame is the C library's

// ParticleEmitter.cpp:39..:43 (DWARF: the bail count is 256). ARTIST folds the count into Generate (0x829152E8) and keeps the three floats side by
// side, 0x820FEC40 (0.1), 0x820FEC44 (0.05) and 0x820FEC48 (0.05); PrecalculateParticleBuildData reads the last one for both of its lanes (0x8290E038).
const u32 dPARTICLE_GENERATE_BAIL   = 256;
const f32 dPARTICLE_MIN_EMIT_SPEED  = 0.1f;
const f32 dPARTICLE_ORIENT_STEP     = 0.05f;
const f32 dPARTICLE_DRAG_FRAMERATE  = 0.05f;

// DWARF ParticleEmitter.cpp:83 (`cParticleRandomSeed BuildSeed(const sParticleNucleus& lNucleus, const cParticleRandomSeed&
// aSeed)`, locals lSeed :85 and luNumTicks :89): the seed a particle is simulated with, the given seed offset by the
// particle's birth time in ticks. ARTIST keeps no out-of-line copy (the universe has no BuildSeed) and expands it into
// SubEmitterInit (0x82911380..0x829113C4: the seed is copied to a stack temporary, Offset runs on the temporary and the
// result is copied back; the tick count converts with fctidz, 0x82911398, so it is a u32 cast). File-local helper.
static cParticleRandomSeed BuildSeed(const sParticleNucleus& lNucleus, const cParticleRandomSeed& aSeed)
{
    cParticleRandomSeed lSeed = aSeed;
    u32 luNumTicks = static_cast<u32>(lNucleus.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.GetW().GetFloat() * msfTicksPerSecond);
    lSeed.Offset(luNumTicks);
    return lSeed;
}

// cParticleEmitter::Init  @ 0x82913228 (DWARF ParticleEmitter.cpp:106, local lpBehaviour :149; PS3 0xD42888 lines :109..:152)
void cParticleEmitter::Init(cParticleDescriptor* apDes)
{
    mForce.Zero();
    mEmissionCount    = 0;
    mFlags            = 0;
    mNextEmissionTime = 0;
    mpDescriptor      = apDes;
    mpBindings        = 0;
    mpBucket          = 0;
    mpNext            = 0;
    mPhysicsHandle    = 0;
    mpParentEmitter   = 0;
    mParentIndex      = 0;
    mBucketsUsed      = 0;

    mEmitterSeed.Init();

    mUpdateLastTime.BuildZero();
    mLastTime.BuildZero();
    m_age              = 0.0f;
    mpCurrentBehaviour = 0;
    mpTempBehaviour    = 0;
    mBlendLast         = 100.12529754638672f /* 0x820FF0D0 */;

    if (mpDescriptor != 0)
    {
        if (mpDescriptor->GetBehaviourCount() > 1)
        {
            mpTempBehaviour = cLionParticleEffectManager::Instance().CreateBehaviour();
            if (mpTempBehaviour != 0)
            {
                mpTempBehaviour->Init();
                mpTempBehaviour->Build();
            }
            Blend();
        }
        else
        {
            const cParticleBehaviour* lpBehaviour = mpDescriptor->GetBehaviour(0);
            mpCurrentBehaviour = lpBehaviour;
            mBlendLast = 0.0f;
            PrecalculateParticleBuildData();
        }
    }
}

// ------------------------------------------------------------------------------------------
// THE ONE TYPE-SPELLING SEAM IN THIS FILE, said out loud rather than papered over.
//
// The console has ONE 16-byte lane register here. This tree carries two spellings of it: the
// Lion records (cParticleBehaviour's base/variance pairs, sParticleNucleus's channels) are
// `cVector` from eauk_common/Maths/Vector.h, while cParticleRandomSeed::Build's DWARF signature
// (ParticleRandomSeed.h:117) is `Vector3Plus Build(Vector4, Vector4)` in the rw::math::vpu
// spelling. Both are `{f32 x,y,z,w}`, 16 bytes, 16-aligned, and on PPC both are one `v` register
// -- which is why the original could hand one to the other with no conversion at all.
//
// These two adapters exist ONLY because our tree has not unified those two spellings. They are
// pure 16-byte lane copies. They are NOT a conversion the console performs, and they are not a
// place to put behaviour: if the two homes are ever unified, both disappear and the call sites
// below read exactly as they do now.
// ------------------------------------------------------------------------------------------
namespace
{
    inline rw::math::vpu::Vector4 LaneCast(const cVector& arV)
    {
        return rw::math::vpu::Vector4(__lvx(&arV, 0));
    }

    inline cVector LaneCast(const rw::math::vpu::Vector3Plus& arV)
    {
        cVector lResult;
        __stvx(arV.GetVector(), &lResult, 0);
        return lResult;
    }
}

// cParticleEmitter::InitialiseParticle  @ 0x829116A8 (DWARF ParticleEmitter.cpp:2199; PS3 0xD46E54 lines :2211..:2286)
void cParticleEmitter::InitialiseParticle(sParticleNucleus& lParticleNucleus,
                                          cVector* lpParticleVector,
                                          cMatrix* lpParticleMatrix,
                                          const cMatrix& locator,
                                          const cVector& velocity,
                                          cParticleRandomSeed& aSeed,
                                          const cTime& aTime,
                                          const cTime& lCurrentLocatorTime)
{
    const cParticleDescriptor& descriptor = *mpDescriptor;
    const cParticleBehaviour& lpBhv = *mpCurrentBehaviour;
    const u32 flags = descriptor.Flags();
    cParticleMaterial* lpMat = descriptor.Material();

    lParticleNucleus.Init();
    lParticleNucleus.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.SetW(rw::math::vpu::VecFloat(aTime.GetTimeSeconds()));
    lParticleNucleus.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.SetX(rw::math::vpu::VecFloat(aSeed.Build(lpBhv.mLifeBase, lpBhv.mLifeVariance)));

    lParticleNucleus.mPos = aSeed.Build(LaneCast(lpBhv.mPosBase), LaneCast(lpBhv.mPosVariance));
    lParticleNucleus.mVel = aSeed.Build(LaneCast(lpBhv.mVelBase), LaneCast(lpBhv.mVelVariance));
    lParticleNucleus.mAcc = aSeed.Build(LaneCast(lpBhv.mAccBase), LaneCast(lpBhv.mAccVariance));
    lParticleNucleus.mRot = aSeed.Build(LaneCast(lpBhv.mRotXYZBase), LaneCast(lpBhv.mRotXYZVariance));
    lParticleNucleus.mRotVel = aSeed.Build(LaneCast(lpBhv.mRotXYZVelBase), LaneCast(lpBhv.mRotXYZVelVariance));
    lParticleNucleus.mRotAcc = aSeed.Build(LaneCast(lpBhv.mRotXYZAccBase), LaneCast(lpBhv.mRotXYZAccVariance));
    lParticleNucleus.mOffsetRot = aSeed.Build(LaneCast(lpBhv.mOffsetRotXYZBase), LaneCast(lpBhv.mOffsetRotXYZVariance));
    lParticleNucleus.mOffsetRotVel = aSeed.Build(LaneCast(lpBhv.mOffsetRotXYZVelBase), LaneCast(lpBhv.mOffsetRotXYZVelVariance));
    lParticleNucleus.mOffsetRotAcc = aSeed.Build(LaneCast(lpBhv.mOffsetRotXYZAccBase), LaneCast(lpBhv.mOffsetRotXYZAccVariance));
    lParticleNucleus.mSize = aSeed.Build(LaneCast(lpBhv.mSizeXYZBase), LaneCast(lpBhv.mSizeXYZVariance));
    lParticleNucleus.mSizeVel = aSeed.Build(LaneCast(lpBhv.mSizeXYZVelBase), LaneCast(lpBhv.mSizeXYZVelVariance));
    lParticleNucleus.mSizeAcc = aSeed.Build(LaneCast(lpBhv.mSizeXYZAccBase), LaneCast(lpBhv.mSizeXYZAccVariance));

    lParticleNucleus.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.SetZ(rw::math::vpu::VecFloat(aSeed.Build(lpMat->mFPS, lpMat->mFPSVariance)));

    if ((flags & cParticleDescriptor::eDO_WORLD_ACC) != 0)
    {
        // The acceleration is authored in world space: turn it into the locator's frame.
        const cMatrix aMat = mpBindings->GetLocator().GetMat(lCurrentLocatorTime).Transpose3x3();
        cVector lAcc = LaneCast(lParticleNucleus.mAcc);
        aMat.ApplyAxes(lAcc, lAcc);
        lParticleNucleus.mAcc = rw::math::vpu::Vector3Plus(__lvx(&lAcc, 0));
    }
    lParticleNucleus.mAcc.SetPlus(rw::math::vpu::GetVecFloat_Zero());

    if (lpMat->mAnimTexOptions == 1)
    {
        lParticleNucleus.mRotAcc.SetPlus(static_cast<f32>(rand() % lpMat->mFrameCount));
        lParticleNucleus.mOffsetRotAcc.SetPlus(static_cast<f32>(rand() % lpMat->mFrameCount));
    }
    else
    {
        lParticleNucleus.mRotAcc.SetPlus(rw::math::vpu::GetVecFloat_Zero());
        lParticleNucleus.mOffsetRotAcc.SetPlus(rw::math::vpu::GetVecFloat_One());
    }

    lParticleNucleus.mLocatorVel.SetVector3(rw::math::vpu::Vector3(__lvx(&velocity, 0)) * rw::math::vpu::VecFloat(lpBhv.mEmitterVelWeight));

    if (lpParticleMatrix != 0)
    {
        if ((flags & cParticleDescriptor::eDO_IGNOREROT) != 0)
        {
            lpParticleMatrix->BuildIdentity();
            lpParticleMatrix->SetTrans(locator.GetAxisW().GetX(), locator.GetAxisW().GetY(), locator.GetAxisW().GetZ());
        }
        else
        {
            *lpParticleMatrix = locator;
        }
    }
    if (lpParticleVector != 0)
    {
        *lpParticleVector = locator.GetAxisW();
    }
}

// ================================================================================================
// cParticleEmitter::ParticleInsert  @ 0x829133C8      (DWARF ParticleEmitter.h:303)
//
// Reserve the next free slot in apBucket and initialise the particle that lands in it. Returns
// false when the bucket is full or the allocator refuses, true when a particle was born.
//
// ⭐ THIS IS THE FUNCTION THAT MAKES InitialiseParticle REACHABLE -- it is its only caller. The
// three out-parameters cParticleBucket::AllocateParticle fills (the nucleus and the two optional
// per-particle side-array slots) are handed straight on as InitialiseParticle's first three
// arguments, and the caller's own apMatrix -- the SPAWN transform -- goes in as its `locator`.
// Reading the register shuffle at 0x82913424..0x82913448 is what proves those are two different
// matrices and not one passed twice:
//     r6 <- var_50  (AllocateParticle's cMatrix** out: the bucket's per-particle matrix slot)
//     r7 <- r28     (this function's apMatrix parameter: the spawn transform)
//
// ⚠ THE FULL TEST IS AN EQUALITY, NOT A `>=`. `cmplwi cr6, r11, 0x10 ; beq` at 0x829133F8 --
// the console asks "is the fill position exactly 16", which is what cParticleBucket::IsFull()
// spells. Written that way rather than "tightened" to >=; a bucket whose count ever exceeded 16
// would run past its array on the console too, and hiding that would hide a real defect.
//
// ⚠ auSlot IS PASSED BY VALUE AND ITS ADDRESS IS HANDED TO THE ALLOCATOR. `stw r9, arg_44` at
// 0x829133D8 spills the U32 parameter to its home slot and 0x8291340C passes &arg_44 as
// AllocateParticle's `U32&` -- so the allocator writes the chosen slot index into this
// function's own copy, and the caller never sees it. That is the console's shape, kept.
// ================================================================================================
bool cParticleEmitter::ParticleInsert(cParticleBucket* apBucket,
                                      cMatrix* apMatrix,
                                      const cVector& arVector,
                                      const cTime& arTime,
                                      cParticleRandomSeed& arSeed,
                                      u32 auSlot,
                                      const cTime& arCurrentLocatorTime)
{
    if (!apBucket->IsFull())
    {
        sParticleNucleus* lpNucleus;
        cVector* lpVector;
        cMatrix* lpMatrix;
        if (apBucket->AllocateParticle(auSlot, &lpNucleus, &lpVector, &lpMatrix))
        {
            InitialiseParticle(*lpNucleus, lpVector, lpMatrix, *apMatrix, arVector, arSeed,
                               arTime, arCurrentLocatorTime);
            apBucket->SetLatestBirthTime(arTime);
            return true;
        }
    }
    return false;
}

// ================================================================================================
// cParticleEmitter::IsGenerating  @ 0x8290D538      (DWARF ParticleEmitter.h:186)
//
// Should this emitter emit anything in the window [arStartTime, arEndTime]? Four cheap rejects,
// then the pause / life / repeat schedule.
//
// THE SCHEDULE, store for store:
//   * lPause = arSeed.Build(descriptor.mPauseTime, mPauseTimeVariance)      -- seconds of delay
//     before the emitter starts at all, drawn per call.
//   * lLife  = arSeed.Build(descriptor.mEmitterLifeBase, mEmitterLifeVariance) -- how long it
//     then runs.
//   * Both times are measured from the TRIGGER's start stamp, not from the emitter's:
//     `lwz r11, 4(r28)` at 0x8290D5BC reads cParticleTrigger::mTimeStart.
//
// ⚠ THE TWO TIME PARAMETERS ARE A WINDOW, AND THE ORDER MATTERS. r5 (arStartTime) and r6
// (arEndTime) are subtracted from the same trigger stamp into two separate elapsed values
// (f13 from r5, f12 from r6) and the tail tests BOTH -- an emitter whose whole active window
// falls between two frames still fires, because the "already over" test is on f13 while the
// "not yet begun" rescue is on f12.
//
// ⭐ THE REPEAT PATH SEEDS ITS OWN CLOCK, and it does it through mLastTime. On the first pass
// with a repeating descriptor (DO_REPEAT, flag 0x4) mLastTime is 0, and the console fills it
// with `(S32)(lPause * 3000.0f)` -- flt_820FEC3C, read out of the image as exactly 3000.0,
// which is msfTicksPerSecond. So the repeat clock starts at the END of the pause, expressed in
// ticks. That constant landing on the tick rate the DWARF and cTime's own reciprocal already
// agree on is the third independent confirmation of 3000 Hz.
//
// ⚠ `if (lfElapsedStart > 0.0f) return false;` LOOKS DEAD AND IS NOT WRITTEN AS IF IT WERE. The
// function has already returned false for lfElapsedStart < 0, so the only value that survives
// to the last two tests is exactly 0.0 -- but that is the console's control flow (fcmpu/bgt at
// 0x8290D6FC), not a simplification opportunity, and a future behaviour change to the guard
// above would make it live again.
// ================================================================================================
bool cParticleEmitter::IsGenerating(cParticleRandomSeed& aSeed,
                                    const cTime& aStartTime,
                                    const cTime& aEndTime)
{
    // DWARF ParticleEmitter.cpp:645..:682: lpTrigger, lPauseTime, lEmitterLife, trigger_start_time, lTimeDiff0,
    // lTimeDiff1 and (repeat arm) lRepeatTime; the time differences are cTime::GetTimeDiffSeconds and the repeat
    // clock is seeded with cTime::SetTimeSeconds (`fctiwz`, 0x8290D658). ARTIST reloads the descriptor from the
    // emitter for every field (0x8290D574, 0x8290D5A4, 0x8290D61C), so each read goes through mpDescriptor.
    const cParticleTrigger* lpTrigger = mpBindings->GetpTrigger();

    // Four rejects, in the console's own order (0x8290D560..0x8290D590), all leaving through the one `li r3,0`.
    if ((mFlags & KU_FLAG_ACTIVE) != 0 && mpDescriptor != 0 && lpTrigger != 0 && lpTrigger->IsRunning())
    {
        const f32 lPauseTime = aSeed.Build(mpDescriptor->mPauseTime, mpDescriptor->mPauseTimeVariance);
        const f32 lEmitterLife = aSeed.Build(mpDescriptor->mEmitterLifeBase, mpDescriptor->mEmitterLifeVariance);

        const cTime& trigger_start_time = lpTrigger->GetTimeStart();
        const f32 lTimeDiff0 = aStartTime.GetTimeDiffSeconds(trigger_start_time) - lPauseTime;
        const f32 lTimeDiff1 = aEndTime.GetTimeDiffSeconds(trigger_start_time) - lPauseTime;

        // Still inside the pause: false.
        if (lTimeDiff0 >= 0.0f)
        {
            if ((mpDescriptor->mFlags & cParticleDescriptor::E_FLAG_REPEAT) != 0)
            {
                const f32 lRepeatTime = aSeed.Build(mpDescriptor->mRepeatTime, mpDescriptor->mRepeatTimeVariance);

                if (mLastTime.GetTicks() == 0)
                {
                    // First pass: start the repeat clock at the end of the pause, in ticks.
                    mLastTime.SetTimeSeconds(lPauseTime);
                }

                if (aEndTime.GetTimeDiffSeconds(mLastTime) > lRepeatTime)
                {
                    mLastTime = aEndTime;     // a new repetition begins here
                    return true;
                }

                if (aStartTime.GetTimeDiffSeconds(mLastTime) < lEmitterLife)
                {
                    return true;
                }
            }
            else
            {
                // Non-repeating (ARTIST's exits: one shared `li r3,1` at 0x8290D6D4, one `li r3,0` at 0x8290D70C).
                if (mpDescriptor->mEmitterLifeInfiniteFlag != 0 || lTimeDiff0 <= lEmitterLife || (lTimeDiff0 <= 0.0f && lTimeDiff1 >= 0.0f))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

// ================================================================================================
// cParticleEmitter::PrecalculateParticleBuildData  @ 0x8290E018   (DWARF ParticleEmitter.h:299)
//
// Work out, ONCE per behaviour change, the constants ParticleBuild would otherwise redo per
// particle per frame, and park them in mPrecalculatedParticleBuildData. Called from
// cParticleEmitter::Init's single-behaviour arm and from Blend @0x8290F730.
//
// ⭐⭐⭐ THIS FUNCTION IS WHY unk_82FAC100 HAD TO BE RECOVERED BEFORE ANYTHING DOWNSTREAM OF IT
// COULD LAND. It is the vector every Lion colour is multiplied by, it has THREE readers in the
// export set and NO writer, and it lives in dynamically-initialised .bss -- so it reads
// 0x00000000 straight out of the image BY DEFINITION. Zero is not a multiply's identity: land
// this with a flagged zero and every particle in the game comes out BLACK, and it reads as a
// shader bug. The previous wave decoded this body and deliberately did not land it for exactly
// that reason, calling "almost certainly 1/255 per lane" a guess. It is no longer a guess:
//
//     tools/re/findinit.py 82FAC100  ->  6 sites; five are 0x829xxxxx game code (this
//                                        function, cParticleBehaviour::Build @0x8290B044 and
//                                        ColourStepsBehaviour::Process x3), the outlier
//                                        0x82C4A128 is the CRT init bank.
//     tools/re/ppcdis.py 0x82C4A110  ->  lfs f0, flt_82010C1C ; stfs to the stack ; lvlx ;
//                                        vspltw v0,v0,0 ; stvx128 v0 -> 0x82FAC100
//     tools/re/x360rd.py 82010C1C 4  ->  0x3B808081 == 0.003921568859368563 == 1/255
//
// So unk_82FAC100 is splat4(1/255): the u8 -> normalised-float colour scale. Its sibling
// unk_82FAC220, recovered the same way through 0x82C4A0B0, is splat4(255.0f) -- the re-pack
// scale cParticleBehaviour::Build uses on the way back.
//
// ⚠ AND THE INIT-ORDER HAZARD WAS CHECKED, NOT ASSUMED. A dynamically-initialised constant is
// only correct if its thunk runs before its readers, and retail does ship init-order bugs whose
// genuinely-0.0 value is the faithful thing to reproduce. Not here: all five readers are at
// 0x829xxxxx, i.e. ordinary game code called long after CRT startup, and none is itself in the
// 0x82C4xxxx init bank. There is no init-order window for a reader to fall into, so 1/255 is
// what every one of them sees, and a named constant is the faithful reconstruction.
//
// ⭐ THE MEMBER NAMES CONFIRM THE ARITHMETIC INDEPENDENTLY, which is the corroboration this
// reconstruction rests on beyond the asm. The DWARF names slot 4 mvDragFactorsVelRotScale and
// the asm fills it from behaviour +0x484/+0x488/+0x48C, which the committed cParticleBehaviour
// record already names mDragFactorVel / mDragFactorRot / mDragFactorScale -- in that order. It
// names slot 2 mvScaleAndProportionalScaleYXAndZX and the asm fills y with
// mSizeXYZBase.y / mSizeXYZBase.x and z with mSizeXYZBase.z / mSizeXYZBase.x -- "proportional
// scale Y-over-X and Z-over-X", exactly. Two names, two offset sets, no assumptions.
//
// ⚠ ONE HOST DIVERGENCE, STATED: mvfOneOverFrameCount is a `vrefp` + two Newton-Raphson
// refinements + a multiply by 1.0f on the console (asm 0x8290E240..0x8290E254), i.e. the VMX
// expansion of `1.0f / x`, correctly rounded to about a ulp rather than exactly. The host
// reciprocal to within a ulp and nothing downstream compares it for equality.
//
// ⚠ WHAT THIS DOES NOT WRITE: slot 0, mvDeltaTimeAndCurrentTime. It is per-frame state, filled
// by the simulation step, not a per-behaviour constant.
// ================================================================================================

// cParticleEmitter::PrecalculateParticleBuildData  @ 0x8290E018 (DWARF ParticleEmitter.cpp:2293, local lBehaviour :2295; PS3
// 0xD31500 lines :2298..:2346): the per-behaviour constants of ParticleBuild, worked out once per behaviour change. The colours
// go through K_VECFLOAT_ONEOVER255 (0x82FAC100). mvDeltaTimeAndCurrentTime is per frame and is written by the simulation step.
void cParticleEmitter::PrecalculateParticleBuildData()
{
    const cParticleBehaviour& lBehaviour = *mpCurrentBehaviour;

    mPrecalculatedParticleBuildData.mvAlphaFadeInAndFadeOut.SetX(lBehaviour.mAlphaFadeIn);
    mPrecalculatedParticleBuildData.mvAlphaFadeInAndFadeOut.SetY(lBehaviour.mAlphaFadeOut);

    mPrecalculatedParticleBuildData.mvScaleAndProportionalScaleYXAndZX.SetX(lBehaviour.mScale);
    mPrecalculatedParticleBuildData.mvScaleAndProportionalScaleYXAndZX.SetY(lBehaviour.mSizeXYZBase.GetY() / lBehaviour.mSizeXYZBase.GetX());
    mPrecalculatedParticleBuildData.mvScaleAndProportionalScaleYXAndZX.SetZ(lBehaviour.mSizeXYZBase.GetZ() / lBehaviour.mSizeXYZBase.GetX());

    mPrecalculatedParticleBuildData.mvOrientStepAndDragFrameRateConstants.Set(dPARTICLE_ORIENT_STEP, dPARTICLE_DRAG_FRAMERATE);

    mPrecalculatedParticleBuildData.mvRGBADiff = LaneCast(lBehaviour.mRGBADiff) * BrnEffects::Utils::K_VECFLOAT_ONEOVER255;
    mPrecalculatedParticleBuildData.mvRGBA0    = BrnEffects::Utils::ConvertLionColourToVector(lBehaviour.mRGBA0);
    mPrecalculatedParticleBuildData.mvRGBAVar  = BrnEffects::Utils::ConvertLionColourToVector(lBehaviour.mRGBAVar);
    mPrecalculatedParticleBuildData.mvRGBABase = BrnEffects::Utils::ConvertLionColourToVector(lBehaviour.mRGBABase);

    mPrecalculatedParticleBuildData.mvfFrameCount = static_cast<f32>(GetDescriptor()->Material()->mFrameCount);
    mPrecalculatedParticleBuildData.mvfOneOverFrameCount = rw::math::vpu::GetVecFloat_One() / mPrecalculatedParticleBuildData.mvfFrameCount;

    mPrecalculatedParticleBuildData.mvDragFactorsVelRotScale.Set(lBehaviour.mDragFactorVel, lBehaviour.mDragFactorRot, lBehaviour.mDragFactorScale);
}

// cParticleEmitter::Blend  @ 0x8290F730 (DWARF ParticleEmitter.cpp:322; PS3 0xD42258): the behaviour in use, picked from the
// descriptor's list by the bindings' scale and interpolated into mpTempBehaviour between two of them.
void cParticleEmitter::Blend()
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miParticleEmitterBlend);

    if (mpDescriptor->GetBehaviourCount() > 1)
    {
        f32 lfScale = 0.0f;
        if (mpBindings != 0 && mpBindings->GetpScaler() != 0 && mpTempBehaviour != 0)
        {
            cParticleScaler* lpScaler = mpBindings->GetpScaler();
            lfScale = lpScaler->GetScale();
        }
        lfScale = rw::math::fpu::Clamp<float>(lfScale, 0.0f, static_cast<f32>(mpDescriptor->GetBehaviourCount() - 1));

        const f32 cfBlendingTolerance = 0.01f;   // 0x82002138
        if (!rw::math::fpu::IsSimilar(lfScale, mBlendLast, cfBlendingTolerance))
        {
            s32 lIndex = rw::math::fpu::IntFloor<float>(lfScale);
            s32 lNextIndex = lIndex + 1;
            if (lIndex >= mpDescriptor->GetBehaviourCount() - 1)
            {
                const cParticleBehaviour* lpBehaviour = mpDescriptor->GetBehaviour(mpDescriptor->GetBehaviourCount() - 1);
                mpCurrentBehaviour = lpBehaviour;
                mBlendLast = lfScale;
                PrecalculateParticleBuildData();
            }
            else
            {
                f32 lfFloatIndex = rw::math::fpu::Floor<float>(lfScale);
                f32 lfFloatNextIndex = lfFloatIndex + 1.0f;
                f32 lWeight = lfScale - lfFloatIndex;
                if (rw::math::fpu::IsZero(lWeight, cfBlendingTolerance))
                {
                    const cParticleBehaviour* lpBehaviour = mpDescriptor->GetBehaviour(lIndex);
                    mpCurrentBehaviour = lpBehaviour;
                    mBlendLast = lfFloatIndex;
                }
                else if (rw::math::fpu::IsSimilar(1.0f, lWeight, cfBlendingTolerance))
                {
                    const cParticleBehaviour* lpBehaviour = mpDescriptor->GetBehaviour(lNextIndex);
                    mpCurrentBehaviour = lpBehaviour;
                    mBlendLast = lfFloatNextIndex;
                }
                else
                {
                    const cParticleBehaviour* lpBeh0 = mpDescriptor->GetBehaviour(lIndex);
                    const cParticleBehaviour* lpBeh1 = mpDescriptor->GetBehaviour(lNextIndex);
                    mpTempBehaviour->Lerp(lpBeh0, lpBeh1, lWeight);
                    mpCurrentBehaviour = mpTempBehaviour;
                    mBlendLast = lfScale;
                }
                PrecalculateParticleBuildData();
            }
        }
    }
}

// ================================================================================================
// cParticleEmitter::DeInit  @ 0x82913330
//
// Give the emitter's buckets back to the bucket pool, give its blend behaviour back to the
// effect manager's allocator, and re-run Init(nullptr) so the record is pool-clean again.
//
// ⭐ THE BUCKET WALK CAPTURES THE LINK BEFORE FREEING (asm 0x82913360 reads +0x08 into r5, THEN
// calls Free with r4) -- the ordinary use-after-free-safe list drain, and it has to be written
// that way here too because cParticleBucketManager::Free really does recycle the node.
//
// ⚠ THE BEHAVIOUR FREE IS AN INLINED cLionParticleEffectManager::Free(cParticleBehaviour*)
// (DWARF LionParticleEffectManager.h:74). The console reaches the manager's mpAllocator and
// calls the ITaggedAllocator::Free(ptr, 0) virtual through it (`lwz r11,0(r3)` then slot +0xC);
// that is de-inlined back onto the owning method rather than written as a vtable poke.
// ================================================================================================
void cParticleEmitter::DeInit()
{
    cParticleBucket* lpBucket = mpBucket;
    while (lpBucket != 0)
    {
        cParticleBucket* lpNext = lpBucket->GetEmitterNext();
        cParticleBucketManager::Instance().Free(lpBucket);
        lpBucket = lpNext;
    }

    if (mpTempBehaviour != 0)
    {
        cLionParticleEffectManager::Instance().Free(mpTempBehaviour);
        mpTempBehaviour = 0;
    }

    Init(0);
}

// ================================================================================================
// cParticleEmitter::BucketRemove  @0x82909790      (DWARF ParticleEmitter.h:149)
//
// AN EXPORT-SET HOLE: IDA names it in cParticleBucketManager::Free's xrefs_to but emits no
// 0x82909790.json, so it had no ledger row and no pseudocode. Disassembled out of the image
// (tools/re/ppcdis.py); the whole function is 31 instructions and reads:
//
//     r11 = this->mpBucket (0x200)     ; if (!r11) return
//     if (!apBucket) return
//     if (apBucket == r11) {           ; head case
//         this->mpBucket = r11->mpEmitterNext (+8)
//         apBucket->mpEmitterNext = 0 ; apBucket->mpEmitter = 0
//         return
//     }
//     r10 = r11
//     loop: if (r11 == apBucket) goto found
//           r10 = r11 ; r11 = r11->mpEmitterNext ; if (r11) goto loop
//           apBucket->mpEmitterNext = 0 ; apBucket->mpEmitter = 0 ; return   <-- NOT FOUND
//     found: if (r11) r10->mpEmitterNext = r11->mpEmitterNext
//            apBucket->mpEmitterNext = 0 ; apBucket->mpEmitter = 0
//
// ⭐ THE CLEAR HAPPENS ON THE NOT-FOUND PATH TOO. 0x829097E0/E4 stores zero into both fields
// after a walk that fell off the end, so a bucket handed in that this emitter never owned is
// still detached from whatever it thinks it belongs to. That is the console's behaviour and it
// is transcribed; it is also why cParticleBucketManager::Free can call this unconditionally.
//
// ⚠ THE TWO STORES ARE +8 THEN +4, IN THAT ORDER, on every one of the three exits. Field order
// in a clear is not usually load-bearing, but this one is written out as the asm has it because
// the pair is what tells a reader the second field is mpEmitter and not more of the link.
// ================================================================================================
void cParticleEmitter::BucketRemove(cParticleBucket* apBuck)
{
    // DWARF ParticleEmitter.cpp:277 / :278 list the locals p_item and p_prev and the calls GetEmitterNext,
    // SetEmitterNext (x2) and ClearEmitter. ARTIST 0x82909790 tests the bucket list and the argument first,
    // takes the head case on its own, walks with the previous node kept and clears the bucket's two links
    // on every exit.
    cParticleBucket* p_item = mpBucket;
    cParticleBucket* p_prev;
    if (p_item != 0)
    {
        if (apBuck != 0)
        {
            if (apBuck == p_item)
            {
                // Head of this emitter's bucket list.
                mpBucket = p_item->GetEmitterNext();
            }
            else
            {
                p_prev = p_item;
                while (p_item)
                {
                    if (p_item == apBuck)
                    {
                        break;
                    }
                    p_prev = p_item;
                    p_item = p_item->GetEmitterNext();
                }
                if (p_item)
                {
                    p_prev->SetEmitterNext(p_item->GetEmitterNext());
                }
            }

            apBuck->SetEmitterNext(0);
            apBuck->ClearEmitter();
        }
    }
}

// ================================================================================================
// cParticleEmitter::SubEmitterInit  @0x829112F0      (DWARF ParticleEmitter.h:245)
//
// AN EXPORT-SET HOLE -- IDA names it in cParticleEmitter::SpawnSubEmitter's xrefs and emits no
// 0x829112F0.json, so it had no ledger row and no pseudocode. Disassembled out of the packed
// .i64 (tools/re/ppcdis.py); 60 instructions, and it is what makes a spawned child emitter
// follow the PARENT PARTICLE that spawned it instead of the effect's locator:
//
//     82911328  mFlags |= 8                            -- the sub-emitter bit
//     82911330  mParentRandomSeed = bucket[+0x10]      -- 8x ld/std == 64 bytes (see below)
//     82911358  memcpy(&mParentEmitterNucleus,         -- 0xE0 == one sParticleNucleus
//                      &bucket->mParticles[auSlot], 0xE0)
//     82911384  f13 = mParentEmitterNucleus.BirthTime()  (nucleus + 0xDC == this + 0x14C)
//     8291138C  f0  = 3000.0f  (flt_820FEC3C)
//     82911394  r4  = (s32)(BirthTime * 3000.0)        -- fmuls / fctidz / stfiwx
//     829113A4  mParentRandomSeed.Offset(r4)
//     829113D8  cParticleBucket::GetpMatrix(bucket, auSlot, &mParentBaseMatrix, arTime)
//
// ⭐ THE OFFSET IS THE PARENT PARTICLE'S BIRTH TIME IN TICKS. 3000.0f is cTime's
// msfTicksPerSecond, and BirthTime is stored in seconds -- so two children spawned off the same
// bucket at different times get DIFFERENT random streams, and a replay of the same particle
// gets the same one. That is the whole point of seeding from the parent rather than the clock.
//
// ⭐ THE SEED COPY IS 64 BYTES FROM bucket + 0x10, AND THAT IS WHAT PINS cParticleBucket'S SEED
// OFFSET. See the note on cParticleBucket::mRandomSeed -- this loop is the attestation that
// corrected it from 0x1C.
//
// ⚠ THE CONSOLE ROUND-TRIPS THE SEED THROUGH A STACK TEMPORARY (this+0x150 -> sp+0x60, Offset
// on the temporary, sp+0x60 -> this+0x150, asm 0x8291135C / 0x829113A8): that is BuildSeed's
// by-value result (DWARF ParticleEmitter.cpp:83, above) assigned back to mParentRandomSeed.
//
// ⚠ mParentIndex / mpParentEmitter ARE NOT WRITTEN HERE. The asm touches neither +0x190 nor
// +0x194. Whatever sets the child's parent link, it is not this function; recorded so nobody
// "completes" it by inventing the two stores.
// ================================================================================================
void cParticleEmitter::SubEmitterInit(cParticleBucket* apBucket,
                                      u32 auSlot,
                                      const cTime& arTime)
{
    // mFlags bit 3 -- "this emitter follows a parent particle". cParticleEmitter::Update
    // @0x829153D8 branches on it (`*(this + 496) & 8`) to build its spawn transform from
    // mParentEmitterNucleus instead of from the bindings' locator.
    mFlags |= KU_FLAG_SUB_EMITTER;

    // Inherit the parent bucket's random stream and the parent particle's whole nucleus, then decorrelate
    // that stream by the parent particle's birth time, in ticks (DWARF: SubEmitterInit calls BuildSeed).
    mParentRandomSeed     = apBucket->GetRandomSeed();
    mParentEmitterNucleus = apBucket->GetNucleus(auSlot);
    mParentRandomSeed     = BuildSeed(mParentEmitterNucleus, mParentRandomSeed);

    // And take the parent particle's world transform as this emitter's base.
    apBucket->GetpMatrix(auSlot, &mParentBaseMatrix, arTime);
}

// ================================================================================================
// cParticleEmitter::SpawnSubEmitter  @0x82914640      (DWARF ParticleEmitter.h:230)
//
// Walk this emitter's descriptor's CHILD chain and, for each child, register a sub-emitter and
// point it at the particle in apBucket's slot auSlot:
//
//     8291465C  for (d = mpDescriptor->mpChild (+0x5C); d; d = d->mpNext (+0x54))
//     82914674      if (!apBucket) continue;                -- the guard is INSIDE the loop
//     8291468C      e = cParticleEmitterManager::RegisterSubEmitter(&mSingleton, d)
//     829146A8      if (e) { e->SubEmitterInit(apBucket, auSlot, arTime);
//     829146AC              e->mpBindings = mpBindings;      -- lwz 0x1FC / stw 0x1FC
//     829146B4              mpBindings->m_p_emitter = e; }   -- stw r31, 0x64(r11)
//
// ⭐ THE LAST TWO STORES ARE cParticleEmitter::Bind, INLINED -- the same pair
// cLionParticleEffectManager::BindingsAttach @0x82914580/84 emits. The child is bound to the
// PARENT'S bindings object, so a sub-emitter shares its parent effect's locator/scaler/trigger
// and is torn down by the same BindingsRemove walk.
//
// ⚠ THE NULL-BUCKET TEST IS RE-EVALUATED EVERY ITERATION (0x82914674, inside the loop, with the
// loop's own back-edge at 0x829146C0 jumping to it). apBucket cannot change inside the loop, so
// this is the compiler keeping a loop-invariant test rather than a hoisting opportunity taken:
// the PS3 line sequence has it as `if (apBucket)` around the Register call (ParticleEmitter.cpp:1745).
// ================================================================================================
// DWARF ParticleEmitter.cpp:1735..:1743 (SpawnSubEmitter(apBucket, aIndex, lCurrentLocatorTime)): locals lpDes (:1737, from
// cParticleDescriptor::GetChild, ParticleDescriptor.h:117) and lpEmit (:1743); the PS3 line sequence (0xD47C18) is
// `while (lpDes) { if (apBucket) { lpEmit = Register; if (lpEmit) { Init; Bind } } lpDes = lpDes->mpNext; }`.
// ARTIST tests lpDes a second time inside the loop, right after the apBucket test (0x8291467C, `cmplwi r30,0 ; beq` to the
// advance): the XDK removes that test from `if (apBucket)` in every spelling (while / for / continue), and keeps it only
// when the source tests it (toy compiles, msgs/net-r60-toy.py: `while (d) { if (b != 0 && d != 0) ..}` compiles to the
// five zero tests ARTIST has, in ARTIST's register numbering r29 / r28 / r30). The PS3 body has the single test; the
// PS3 build is optimised, so its line table can neither confirm nor refute a redundant source test: the evidence for
// `&& lpDes != 0` is ARTIST's second test and the toy, not a PS3 line.
void cParticleEmitter::SpawnSubEmitter(cParticleBucket* apBucket,
                                       u32 auSlot,
                                       const cTime& arTime)
{
    cParticleDescriptor* lpDes = mpDescriptor->GetChild();
    while (lpDes != 0)
    {
        if (apBucket != 0 && lpDes != 0)
        {
            cParticleEmitter* lpEmit = cParticleEmitterManager::Instance().RegisterSubEmitter(lpDes);
            if (lpEmit != 0)
            {
                lpEmit->SubEmitterInit(apBucket, auSlot, arTime);

                // cParticleEmitter::Bind, inlined by the console at 0x829146AC/B0/B4.
                lpEmit->Bind(*mpBindings);
            }
        }
        lpDes = lpDes->mpNext;
    }
}

// ================================================================================================
// THE PER-PARTICLE BEHAVIOUR PROCESSORS  (DWARF ParticleEmitter.cpp:820 / :1023 / :1052)
//
// cParticleEmitter::ParticleBuild @0x82910118 -- the 1,142-instruction simulation kernel -- is the
// ONLY caller of all seven of these; each is `xrefs_to == [ParticleBuild]`. They are file-local
// helper structs in the console's own ParticleEmitter.cpp, which is why they are declared here
// rather than in a header: nothing outside this TU can reach them.
//
// ⭐ `Process` IS STATIC, AND THE REGISTER FRAME IS WHY. The DecFIGS dump prints them as ordinary
// public members, but every one of these structs has NO DATA MEMBERS and the call frames carry no
// `this`: ParticleBuild's call site for BaseColourWithVariance @0x82911238..0x82911258 loads
// r3 = the ParticleBuildData, r4 = the cParticleBehaviour, r5 = the RenderedParticle,
// r6 = the cParticleRandomSeed -- four registers for the DWARF's four parameters, with nothing
// left for an implicit first argument. Same for the other two below.
//
// ✅ SEVEN OF SEVEN (2026-09-05). DragBehaviour::Process @0x8290DBD0 (214 instructions),
// ColourStepsBehaviour::Process @0x8290F9F8 (147) and MultiFrameBehaviour::Process @0x8290FC48
// (308) close the family -- 967 instructions, nothing left open. Each was the last thing
// standing between cParticleEmitter::ParticleBuild and a link.
//
// These processors use the registered handles in the ARTIST LionPerfMon table.
// ================================================================================================
namespace
{

// flt_820FEC38, read out of the image (tools/re/x360rd.py 0x820FEC38 -> 0x34000000). It is
// FLT_EPSILON, and DragBehaviour::Process loads it with `lvlx` (the symbol is 8 mod 16, so the
// left-load puts it in lane 0) and splats it. Every "is this channel worth dragging" test in
// that function compares against this.
const f32 KF_DRAG_EPSILON = 1.1920928955078125e-07f;   // flt_820FEC38
}  // namespace

// ------------------------------------------------------------------------------------------------
// BaseColourWithVarianceBehaviour::Process  @ 0x8290D720   (DWARF ParticleEmitter.cpp:820)
//
// Seed the particle's colour from the behaviour's RGBA base, optionally perturbed by the variance.
// Three-way switch on cParticleBehaviour::mRGBAVarianceMode (+0x264, `lwz r11, 0x264(r30)`):
//     mode 1  -> cParticleRandomSeed::Build(base, diff)      -- a PER-LANE draw (X360
//                sub_8290A648, named by the DWARF at ParticleRandomSeed.h:117)
//     mode 2  -> cParticleRandomSeed::BuildLerp(base, diff)  -- ONE scalar draw lerping the whole
//                colour (X360 @0x8290A7A8)
//     else    -> the base, unperturbed
// The two vector arguments are the same pair in every arm: `lvx128 v1, r31, 0x60` == the build
// data's mvRGBA0 and `lvx128 v2, r31, 0x50` == its mvRGBADiff, so the base/variance roles are
// fixed by the load offsets, not chosen. The result lands whole at particle +0x50 (mvColour) --
// `stvx128 v0, r29, r10` with r10 == 0x50, in both the default arm (0x8290D774) and the shared
// random arm (0x8290D7C4).
// ------------------------------------------------------------------------------------------------
struct BaseColourWithVarianceBehaviour
{
    static void Process(const cParticleEmitter::ParticleBuildData& arData,
                        const cParticleBehaviour& arBehaviour,
                        RenderedParticle& arParticle,
                        cParticleRandomSeed& arSeed);
};

void BaseColourWithVarianceBehaviour::Process(const cParticleEmitter::ParticleBuildData& arData,
                                              const cParticleBehaviour& arBehaviour,
                                              RenderedParticle& arParticle,
                                              cParticleRandomSeed& arSeed)
{
    // DWARF's only local is lMonitor (ParticleEmitter.cpp:823). The console hands both draws the two registers it just
    // loaded (`lvx128 v1, r31, 0x60` and `lvx128 v2, r31, 0x50`) and stores the result whole at +0x50
    // (0x8290D774 / 0x8290D7C4).
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miBaseColourVarianceBehaviour);

    // DWARF's Build / BuildLerp take Vector4 (ParticleRandomSeed.h:117 / :130) and are handed the build data's
    // Vector3Plus; the host compiler needs the one-register Vector4(VectorIntrinsic) step spelled out (the same
    // `lvx128 v1 / v2` registers, no code of its own).
    switch (arBehaviour.mRGBAVarianceMode)
    {
    case 1:
        arParticle.mvColour = arSeed.Build(rw::math::vpu::Vector4(arData.mvRGBA0.GetVector()),
                                           rw::math::vpu::Vector4(arData.mvRGBADiff.GetVector()));
        break;
    case 2:
        arParticle.mvColour = arSeed.BuildLerp(rw::math::vpu::Vector4(arData.mvRGBA0.GetVector()),
                                               rw::math::vpu::Vector4(arData.mvRGBADiff.GetVector()));
        break;
    default:
        // The default arm does not draw at all: it stores mvRGBA0 straight through
        // (0x8290D76C `lvx128 v0, r31, r11` with r11 == 0x60, then the same store).
        arParticle.mvColour = arData.mvRGBA0;
        break;
    }
}

// ------------------------------------------------------------------------------------------------
// AlphaFadeBehaviour::Process  @ 0x8290D7D8   (DWARF ParticleEmitter.cpp:1023)
//
// Scale the particle's alpha lane by the fade-in / fade-out ramp for its current normalised life.
// DWARF's locals (ParticleEmitter.cpp:1026 / :1029 / :1030 / :1031): lMonitor, lvfAlphaFadeIn
// (Vector2::VecFloatRefX), lvfAlphaFadeOut (Vector2::VecFloatRefY), lvfScale (VecFloat). The
// operators the _compile entry lists (Lion_Unity.cpp:4332..:4420) are the lane-reference forms:
// operator< <Y, X> and operator/ <Y, X> (life against fade-in), operator> <Y, Y> and operator- <Y, Y>
// (life against fade-out), operator- <Y> (one minus fade-out) and operator* <W> (scale by the alpha lane).
//
//   life   = particle.mvTimeScaleAndLifeScale.Y   (`addi r11, r30, 0x60` then `vspltw v12, v13, 1`)
//   fadeIn = data.mvAlphaFadeInAndFadeOut.X       (`addi r10, r31, 0x10` then `vspltw v13, v13, 0`)
//   fadeOut= data.mvAlphaFadeInAndFadeOut.Y       (the same load splatted at lane 1)
//
//        if (life < fadeIn)   scale = life / fadeIn;
//   else if (life > fadeOut)  scale = 1 - (life - fadeOut) / (1 - fadeOut);
//   else                      scale = 1;
//   particle.mvColour.plus *= scale;
//
// The console has no vector divide: each `/` is a `vrefp` reciprocal estimate followed by two
// Newton-Raphson refinements (0x8290D848..0x8290D860 and 0x8290D8A8..0x8290D8BC) inside the SDK's
// operator/. The `1.0` is GetVecFloat_One (`vspltisw 1 ; vcfsx 0`, 0x8290D808 / 0x8290D814).
//
// The alpha lane is the Vector3Plus's plus lane: `vspltw v13, v13, 3` takes the old alpha,
// `vmulfp128` scales it and `vrlimi128 v13, v0, 1, 0` (mask 1 == word 3) puts only that lane back.
// ------------------------------------------------------------------------------------------------
struct AlphaFadeBehaviour
{
    static void Process(const cParticleEmitter::ParticleBuildData& lPBData,
                        RenderedParticle& lRenderedParticle);
};

void AlphaFadeBehaviour::Process(const cParticleEmitter::ParticleBuildData& lPBData,
                                 RenderedParticle& lRenderedParticle)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miAlphaFadeBehaviour);

    rw::math::vpu::VecFloatRefX lvfAlphaFadeIn = lPBData.mvAlphaFadeInAndFadeOut.GetX();
    rw::math::vpu::VecFloatRefY lvfAlphaFadeOut = lPBData.mvAlphaFadeInAndFadeOut.GetY();
    rw::math::vpu::VecFloat lvfScale = rw::math::vpu::GetVecFloat_One();

    if (lRenderedParticle.mvTimeScaleAndLifeScale.GetY() < lvfAlphaFadeIn)
    {
        lvfScale = lRenderedParticle.mvTimeScaleAndLifeScale.GetY() / lvfAlphaFadeIn;
    }
    else if (lRenderedParticle.mvTimeScaleAndLifeScale.GetY() > lvfAlphaFadeOut)
    {
        lvfScale = rw::math::vpu::GetVecFloat_One() -
                   (lRenderedParticle.mvTimeScaleAndLifeScale.GetY() - lvfAlphaFadeOut) /
                   (rw::math::vpu::GetVecFloat_One() - lvfAlphaFadeOut);
    }

    lRenderedParticle.mvColour.SetPlus(lvfScale * lRenderedParticle.mvColour.GetPlus());
}

// ------------------------------------------------------------------------------------------------
// RotationBehaviour::Process  @ 0x8290D8F0   (DWARF ParticleEmitter.cpp:1052; locals :1055 lMonitor, :1060 the
// VecFloat lRot / lRotVel / lRotAcc and :1069 lvResult of the single-angle arm, :1078 the Vector3 lRot / lRotVel /
// lRotAcc of the full arm)
//
// Integrate the particle's rotation for this frame and publish it into the render record. Three
// arms, selected by two bits of cParticleBehaviour::mFlags (+0x2C4):
//
//   mFlags & E_BV_ROT (0x1)        `clrlwi r10, r11, 31` -- the SINGLE-ANGLE arm: lane Z of the three
//                                  nucleus vectors is splatted (`vspltw ..., 2`) and integrated as a
//                                  VecFloat; the render record receives (0, 0, angle) and keeps its frame.
//   mFlags & E_BV_ROTVELACC (0x40) `rlwinm r11, r11, 0,25,25` -- the FULL XYZ arm: the whole Vector3s
//                                  integrate and the whole xyz reaches the record.
//   neither                        the record's rotation lanes are zeroed.
//
// The record's frame (the plus lane) is preserved in every arm (`vrlimi128 ..., 1, 0` = SetVector3):
// it is mvRotPlusFrame's frame number, which MultiFrameBehaviour owns.
//
// DWARF types both nucleus and record members `Vector3Plus` (sParticle.h:39..:41, RenderedParticle.h:53),
// so the lane writes are Vector3Plus::SetZ(VecFloat) (`vrlimi128` mask 2 at 0x8290D994 / 0x8290D9A0) and
// SetVector3 / SetVector, and the single-angle result is Vector3(zero, zero, lRot)'s `vperm` + insert.
//
// DWARF's full arm declares `Vector3 lRot / lRotVel / lRotAcc` (:1078, by value); the PS3 line table loads them in
// that order (lines 1080, 1081, 1082), and the body keeps all three. ARTIST reads the acceleration between the two
// `vmaddfp128` (`lvx128 v12, r31, r8` at 0x8290D9D0 / 0x8290D9D4), while the XDK hoists the multiply from the local
// (`lvx128 ; vmulfp128` first, a separate `vaddfp` later): this function measures 91.4 (r66; declaring lRotAcc between
// the two steps also gives 91.4). Reading `mRotAcc` inside the expression instead of the local was exact (r65), but that
// is a byte-chosen shape, so the DWARF local stays and the difference is recorded: STUCK 91.4.
// ------------------------------------------------------------------------------------------------

struct RotationBehaviour
{
    static void Process(const cParticleBehaviour& lpBhv,
                        sParticleNucleus& lSimulatedParticle,
                        RenderedParticle& lRenderedParticle,
                        const rw::math::vpu::VecFloat lvfDeltaTime);
};

void RotationBehaviour::Process(const cParticleBehaviour& lpBhv,
                                sParticleNucleus& lSimulatedParticle,
                                RenderedParticle& lRenderedParticle,
                                const rw::math::vpu::VecFloat lvfDeltaTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miRotationBehaviour);

    if ((lpBhv.mFlags & cParticleBehaviour::E_BV_ROT) != 0)
    {
        // asm 0x8290D938..0x8290D9A4 -- the single-angle arm; every operand is lane 2. DWARF
        // ParticleEmitter.cpp:1060 (lRot / lRotVel / lRotAcc) and :1069 (lvResult).
        rw::math::vpu::VecFloat lRot    = lSimulatedParticle.mRot.GetZ();
        rw::math::vpu::VecFloat lRotVel = lSimulatedParticle.mRotVel.GetZ();
        rw::math::vpu::VecFloat lRotAcc = lSimulatedParticle.mRotAcc.GetZ();

        lRot    += lRotVel * lvfDeltaTime;
        lRotVel += lRotAcc * lvfDeltaTime;

        rw::math::vpu::Vector3 lvResult(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), lRot);
        lRenderedParticle.mvRotPlusFrame.SetVector3(lvResult);

        lSimulatedParticle.mRot.SetZ(lRot);
        lSimulatedParticle.mRotVel.SetZ(lRotVel);
    }
    else if ((lpBhv.mFlags & cParticleBehaviour::E_BV_ROTVELACC) != 0)
    {
        // asm 0x8290D9B4..0x8290D9EC -- the full XYZ arm; whole-vector integrate (DWARF :1078).
        rw::math::vpu::Vector3 lRot    = lSimulatedParticle.mRot.GetVector3();
        rw::math::vpu::Vector3 lRotVel = lSimulatedParticle.mRotVel.GetVector3();
        rw::math::vpu::Vector3 lRotAcc = lSimulatedParticle.mRotAcc.GetVector3();

        lRot    += lRotVel * lvfDeltaTime;
        lRotVel += lRotAcc * lvfDeltaTime;

        lRenderedParticle.mvRotPlusFrame.SetVector3(lRot);
        lSimulatedParticle.mRot.SetVector(lRot);
        lSimulatedParticle.mRotVel.SetVector(lRotVel);
    }
    else
    {
        // asm 0x8290D9F0..0x8290DA04 -- no rotation block compiled: zero the record's xyz and
        // keep its frame lane.
        lRenderedParticle.mvRotPlusFrame.SetVector3(rw::math::vpu::GetVector3_Zero());
    }
}

// ------------------------------------------------------------------------------------------------

// SizeBehaviour::Process  @ 0x8290DA20   (DWARF ParticleEmitter.cpp:1104; locals :1107 lMonitor, :1112 the
// Vector3 lvSize / lvSizeVel / lvSizeAcc / lvFinalSize of the full arm, :1129 the VecFloat lvfSize / lvfSizeVel /
// lvfSizeAcc / lvfFinalSize, lvfRatioYX (:1131), lvfRatioZX (:1132) and Vector3 lvResult (:1142) of the
// proportional arm, :1150 / :1160 the same without the ratios)
//
// Integrate the particle's size for this frame, apply the emitter's scale, and publish it into the
// render record. Three arms, selected by two bits of cParticleBehaviour::mFlags (+0x2C4):
//
//   mFlags & E_BV_SIZE_FULL (0x80)          `rlwinm r10, r11, 0,24,24` -- the FULL XYZ arm: whole
//                                           vectors integrate and the whole xyz reaches the record.
//   mFlags & E_BV_SIZE_PROPORTIONAL (1<<24) `rlwinm r11, r11, 0,7,7` -- only X integrates; Y and Z
//                                           are derived from it through the build data's ratios.
//   neither                                 only X integrates and the record gets it uniformly.
//
// The nucleus members are Vector3Plus (sParticle.h:47..:49: mSize +0x90, mSizeVel +0xA0, mSizeAcc +0xB0)
// and the scale and the two ratios are the x / y / z lanes of the build data's
// mvScaleAndProportionalScaleYXAndZX (+0x20). The record's plus lane (the NEXT FRAME number) is kept
// by SetVector3 (`vrlimi128 ..., v8/v10, 1, 0`); MultiFrameBehaviour owns it. The scalar arms write
// only lane X back (`vrlimi128 ..., 8, 0` = Vector3Plus::SetX(VecFloat)).
//
// The full arm keeps DWARF's `Vector3 lvSizeAcc` (:1112, by value). ARTIST reads the acceleration between the two
// `vmaddfp128` (`lvx128 v12, r31, r7` at 0x8290DA94 / 0x8290DA98); with the local the XDK hoists the multiply and
// the function measures 94.9. Reading `mSizeAcc` inside the expression was exact (r65) but is a byte-chosen shape,
// so the local stays and the difference is recorded (same case as RotationBehaviour::Process).
// ------------------------------------------------------------------------------------------------

struct SizeBehaviour
{
    static void Process(const cParticleBehaviour& lpBhv,
                        const cParticleEmitter::ParticleBuildData& lPBData,
                        sParticleNucleus& lSimulatedParticle,
                        RenderedParticle& lRenderedParticle,
                        const rw::math::vpu::VecFloat lvfDeltaTime);
};

void SizeBehaviour::Process(const cParticleBehaviour& lpBhv,
                            const cParticleEmitter::ParticleBuildData& lPBData,
                            sParticleNucleus& lSimulatedParticle,
                            RenderedParticle& lRenderedParticle,
                            const rw::math::vpu::VecFloat lvfDeltaTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miSizeBehaviour);

    if ((lpBhv.mFlags & cParticleBehaviour::E_BV_SIZE_FULL) != 0)
    {
        // asm 0x8290DA74..0x8290DAB0 -- whole-vector integrate (DWARF :1112).
        rw::math::vpu::Vector3 lvSize    = lSimulatedParticle.mSize.GetVector3();
        rw::math::vpu::Vector3 lvSizeVel = lSimulatedParticle.mSizeVel.GetVector3();
        rw::math::vpu::Vector3 lvSizeAcc = lSimulatedParticle.mSizeAcc.GetVector3();

        lvSize    += lvSizeVel * lvfDeltaTime;
        lvSizeVel += lvSizeAcc * lvfDeltaTime;

        rw::math::vpu::Vector3 lvFinalSize = lvSize * lPBData.mvScaleAndProportionalScaleYXAndZX.GetX();
        lRenderedParticle.mvSizePlusNextFrame.SetVector3(lvFinalSize);

        lSimulatedParticle.mSize.SetVector(lvSize);
        lSimulatedParticle.mSizeVel.SetVector(lvSizeVel);
    }
    else if ((lpBhv.mFlags & cParticleBehaviour::E_BV_SIZE_PROPORTIONAL) != 0)
    {
        // asm 0x8290DAC8..0x8290DB48 -- X integrates, Y and Z follow it by ratio (DWARF :1129). Only
        // word 0 of the two nucleus lanes is written back (`vrlimi128 ..., 8, 0`).
        rw::math::vpu::VecFloat lvfSize    = lSimulatedParticle.mSize.GetX();
        rw::math::vpu::VecFloat lvfSizeVel = lSimulatedParticle.mSizeVel.GetX();
        rw::math::vpu::VecFloat lvfSizeAcc = lSimulatedParticle.mSizeAcc.GetX();

        lvfSize    += lvfSizeVel * lvfDeltaTime;
        lvfSizeVel += lvfSizeAcc * lvfDeltaTime;

        rw::math::vpu::VecFloat lvfFinalSize = lvfSize * lPBData.mvScaleAndProportionalScaleYXAndZX.GetX();
        rw::math::vpu::VecFloat lvfRatioYX   = lPBData.mvScaleAndProportionalScaleYXAndZX.GetY();
        rw::math::vpu::VecFloat lvfRatioZX   = lPBData.mvScaleAndProportionalScaleYXAndZX.GetZ();

        rw::math::vpu::Vector3 lvResult(lvfFinalSize, lvfFinalSize * lvfRatioYX, lvfFinalSize * lvfRatioZX);
        lRenderedParticle.mvSizePlusNextFrame.SetVector3(lvResult);

        lSimulatedParticle.mSize.SetX(lvfSize);
        lSimulatedParticle.mSizeVel.SetX(lvfSizeVel);
    }
    else
    {
        // asm 0x8290DB4C..0x8290DBB0 -- X integrates and the record gets it in all three lanes (DWARF :1150).
        rw::math::vpu::VecFloat lvfSize    = lSimulatedParticle.mSize.GetX();
        rw::math::vpu::VecFloat lvfSizeVel = lSimulatedParticle.mSizeVel.GetX();
        rw::math::vpu::VecFloat lvfSizeAcc = lSimulatedParticle.mSizeAcc.GetX();

        lvfSize    += lvfSizeVel * lvfDeltaTime;
        lvfSizeVel += lvfSizeAcc * lvfDeltaTime;

        rw::math::vpu::VecFloat lvfFinalSize = lvfSize * lPBData.mvScaleAndProportionalScaleYXAndZX.GetX();

        rw::math::vpu::Vector3 lvResult(lvfFinalSize, lvfFinalSize, lvfFinalSize);
        lRenderedParticle.mvSizePlusNextFrame.SetVector3(lvResult);

        lSimulatedParticle.mSize.SetX(lvfSize);
        lSimulatedParticle.mSizeVel.SetX(lvfSizeVel);
    }
}

// ------------------------------------------------------------------------------------------------

// DragBehaviour::Process  @ 0x8290DBD0   (DWARF ParticleEmitter.cpp:1174; locals :1177 lMonitor, :1180
// lvfDragTimeAdder, :1186 lvfVelMag, :1187 lvfDragFactor, :1201 lvfRotVel, :1213 lvRotVel, :1232 lvSizeVel,
// :1249 lvfSizeVel)
//
// Bleed velocity, rotation velocity and size velocity, at a FIXED SIMULATION RATE that is independent of the
// frame rate: the drag time accumulator lives in mAcc's plus lane (`addi r29, r30, 0x20`, `vspltw v0, v0, 3`,
// written back with `vrlimi128 ..., 1, 0` at 0x8290DF0C), advances by the frame's delta time, and one drag step
// is taken per `mvOrientStepAndDragFrameRateConstants.y` it holds.
//
// The three channels and the flag that picks each arm (cParticleBehaviour::mFlags @+0x2C4):
//
//   velocity          always         mVel    (+0x10)   factor mvDragFactorsVelRotScale.x
//   rotation velocity E_BV_ROT       mRotVel (+0x40)   factor .y -- the scalar z arm
//                     E_BV_ROTVELACC         "         factor .y -- the vector arm
//   size velocity     E_BV_SIZE_FULL mSizeVel(+0xA0)   factor .z -- the vector arm
//                     otherwise              "         factor .z -- the scalar x arm (no zero guard)
//
// The vector arms remove `Normalize(v) * Min(factor * MagnitudeSquared(v), 1)` behind an IsZero(v, epsilon)
// guard (DWARF's call list: IsZero, VecFloat, MagnitudeSquared, Min, Normalize, SetVector3, operator*,
// operator-); the scalar arms remove `s * Min(|s| * factor, 1)` (Abs, Min, operator*, operator-=).
//
// Measured 70.4 (r65, was 8.8): the bodies match instruction for instruction in the velocity and size arms; the
// remaining difference is allocation. ARTIST hoists the address of mvDragFactorsVelRotScale (`addi r7, r31, 0x40`
// at 0x8290DC4C) next to the other loop invariants and keeps mAcc's address in a fifth saved register (r29,
// `__savegprlr_27`); ours recomputes the factor address at each of its five uses (`addi r11, r31, 0x40`) and keeps
// mAcc's in r4 (`__savegprlr_28`), so the vector lanes land in other registers. `Min(GetVecFloat_One(), x)` is
// ARTIST's operand order (`vminfp v10, v12, v10` at 0x8290DCB0); the reverse is the swapped operand. No DWARF
// local or call moves the hoist; not tried: anything that is not in DWARF's list.
// ------------------------------------------------------------------------------------------------
struct DragBehaviour
{
    static void Process(const cParticleEmitter::ParticleBuildData& lPBData,
                        const cParticleBehaviour& lpBhv,
                        sParticleNucleus& lSimulatedParticle,
                        const rw::math::vpu::VecFloat lvfDeltaTime);
};

void DragBehaviour::Process(const cParticleEmitter::ParticleBuildData& lPBData,
                            const cParticleBehaviour& lpBhv,
                            sParticleNucleus& lSimulatedParticle,
                            const rw::math::vpu::VecFloat lvfDeltaTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miDragBehaviour);

    rw::math::vpu::VecFloat lvfDragTimeAdder = lSimulatedParticle.mAcc.GetPlus();
    lvfDragTimeAdder += lvfDeltaTime;

    while (lvfDragTimeAdder >= lPBData.mvOrientStepAndDragFrameRateConstants.GetY())
    {
        rw::math::vpu::VecFloat lvfVelMag;
        rw::math::vpu::VecFloat lvfDragFactor;

        // ---- velocity (asm 0x8290DC58..0x8290DCF0) ----------------------------------------
        if (!rw::math::vpu::IsZero(lSimulatedParticle.mVel.GetVector3(), rw::math::vpu::VecFloat(rw::math::fpu::EPSILON)))
        {
            lvfVelMag     = rw::math::vpu::MagnitudeSquared(lSimulatedParticle.mVel.GetVector3());
            lvfDragFactor = rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(), lPBData.mvDragFactorsVelRotScale.GetX() * lvfVelMag);
            lSimulatedParticle.mVel.SetVector3(lSimulatedParticle.mVel.GetVector3() -
                rw::math::vpu::Normalize(lSimulatedParticle.mVel.GetVector3()) * lvfDragFactor);
        }

        // ---- rotation velocity (asm 0x8290DCF4..0x8290DDEC) ----------------------------
        if ((lpBhv.mFlags & cParticleBehaviour::E_BV_ROT) != 0)
        {
            rw::math::vpu::VecFloat lvfRotVel = lSimulatedParticle.mRotVel.GetZ();
            lvfRotVel -= lvfRotVel * rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(),
                                                        lPBData.mvDragFactorsVelRotScale.GetY() * rw::math::vpu::Abs(lvfRotVel));
            lSimulatedParticle.mRotVel.SetZ(lvfRotVel);
        }
        else if ((lpBhv.mFlags & cParticleBehaviour::E_BV_ROTVELACC) != 0)
        {
            rw::math::vpu::Vector3 lvRotVel = lSimulatedParticle.mRotVel.GetVector3();
            if (!rw::math::vpu::IsZero(lvRotVel, rw::math::vpu::VecFloat(rw::math::fpu::EPSILON)))
            {
                lvfVelMag     = rw::math::vpu::MagnitudeSquared(lvRotVel);
                lvfDragFactor = rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(), lPBData.mvDragFactorsVelRotScale.GetY() * lvfVelMag);
                lSimulatedParticle.mRotVel.SetVector3(lvRotVel - rw::math::vpu::Normalize(lvRotVel) * lvfDragFactor);
            }
        }

        // ---- size velocity (asm 0x8290DDF0..0x8290DED4) ---------------------------------
        if ((lpBhv.mFlags & cParticleBehaviour::E_BV_SIZE_FULL) != 0)
        {
            rw::math::vpu::Vector3 lvSizeVel = lSimulatedParticle.mSizeVel.GetVector3();
            if (!rw::math::vpu::IsZero(lvSizeVel, rw::math::vpu::VecFloat(rw::math::fpu::EPSILON)))
            {
                lvfVelMag     = rw::math::vpu::MagnitudeSquared(lvSizeVel);
                lvfDragFactor = rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(), lPBData.mvDragFactorsVelRotScale.GetZ() * lvfVelMag);
                lSimulatedParticle.mSizeVel.SetVector3(lvSizeVel - rw::math::vpu::Normalize(lvSizeVel) * lvfDragFactor);
            }
        }
        else
        {
            rw::math::vpu::VecFloat lvfSizeVel = lSimulatedParticle.mSizeVel.GetX();
            lvfSizeVel -= lvfSizeVel * rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(),
                                                          lPBData.mvDragFactorsVelRotScale.GetZ() * rw::math::vpu::Abs(lvfSizeVel));
            lSimulatedParticle.mSizeVel.SetX(lvfSizeVel);
        }

        lvfDragTimeAdder -= lPBData.mvOrientStepAndDragFrameRateConstants.GetY();   // asm 0x8290DEEC
    }

    lSimulatedParticle.mAcc.SetPlus(lvfDragTimeAdder);   // asm 0x8290DF0C -- plus lane only
}

// ------------------------------------------------------------------------------------------------
// ParticleEmitter.cpp:879 (DWARF). ARTIST's start-up initialiser 0x82C70790 (CRT slot 0x82CD3118) divides one by
// BrnEffects::Utils::K_VECFLOAT_255 (0x82FAC220) into 0x83123760; no function reads it.
const VecFloat kvfOneOver255 = rw::math::vpu::GetVecFloat_One() / BrnEffects::Utils::K_VECFLOAT_255;


// ColourStepsBehaviour::Process  @ 0x8290F9F8   (147 instructions)
//
// Multiply the particle's colour by the behaviour's colour-STEP ramp, sampled at the particle's
// normalised life. cParticleBehaviour::BuildColourSteps @0x82909100 packed the ramp into the
// parallel arrays mColourStepRGBA[4] (+0x240) / mRGBATime[4] (+0x250) with mColourSteps (+0x260)
// live entries; this reads them back.
//
//   life = arParticle.mvTimeScaleAndLifeScale.y        (`lfs f0, 0x64(r30)`)
//   i    = the first index with mRGBATime[i] >= life, else mColourSteps
//
//   i == 0             -> mColourStepRGBA[0]                     (before the first key)
//   i >= mColourSteps  -> mColourStepRGBA[mColourSteps - 1]      (after the last key)
//   otherwise          -> lerp(mColourStepRGBA[i-1], mColourStepRGBA[i],
//                              (life - mRGBATime[i-1]) / (mRGBATime[i] - mRGBATime[i-1]))
//
//   arParticle.mvColour *= that                                  (`lvx/vmulfp128/stvx` @+0x50)
//
// DWARF's locals (ParticleEmitter.cpp:892..:920): lMonitor (PerfMonCpuHelper), lColourScale (Vector4),
// lfLifeScale, i, and in the interpolating arm lTimeAtoB / lLocalScale / lLocalScaleNormalised / lColourA /
// lColourB; the lerp is rw::math::vpu::Lerp (vector4_operation_inline.h:315). Both colour reads are
// BrnEffects::Utils::ConvertLionColourToVector, which ARTIST expands: `vcfux 0` then `vmulfp128` by the
// 1/255 splat K_VECFLOAT_ONEOVER255 (0x82FAC100, the CRT thunk 0x82C4A110 builds it from flt_82010C1C).
//
// ⭐ THE SEARCH IS FOUR-WAY UNROLLED BY THE COMPILER. asm 0x8290FA34..0x8290FA78 is the four-at-a-time
// body and 0x8290FA84..0x8290FAA8 the one-at-a-time remainder; the source is the one loop.
// ------------------------------------------------------------------------------------------------
struct ColourStepsBehaviour
{
    static void Process(const cParticleBehaviour& lpBhv, RenderedParticle& lRenderedParticle);
};

void ColourStepsBehaviour::Process(const cParticleBehaviour& lpBhv, RenderedParticle& lRenderedParticle)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miColourStepsBehaviour);

    rw::math::vpu::Vector4 lColourScale;
    const f32 lfLifeScale = lRenderedParticle.mvTimeScaleAndLifeScale.GetY();
    u32 i = 0;
    while (i < lpBhv.mColourSteps && lpBhv.mRGBATime[i] < lfLifeScale)
    {
        ++i;
    }

    if (i == 0)
    {
        lColourScale = BrnEffects::Utils::ConvertLionColourToVector(lpBhv.mColourStepRGBA[0]);
    }
    else if (i >= lpBhv.mColourSteps)
    {
        lColourScale = BrnEffects::Utils::ConvertLionColourToVector(lpBhv.mColourStepRGBA[lpBhv.mColourSteps - 1]);
    }
    else
    {
        const f32 lTimeAtoB = lpBhv.mRGBATime[i] - lpBhv.mRGBATime[i - 1];
        const f32 lLocalScale = lfLifeScale - lpBhv.mRGBATime[i - 1];
        const f32 lLocalScaleNormalised = lLocalScale / lTimeAtoB;
        const rw::math::vpu::Vector4 lColourA = BrnEffects::Utils::ConvertLionColourToVector(lpBhv.mColourStepRGBA[i - 1]);
        const rw::math::vpu::Vector4 lColourB = BrnEffects::Utils::ConvertLionColourToVector(lpBhv.mColourStepRGBA[i]);
        lColourScale = rw::math::vpu::Lerp(lColourA, lColourB, rw::math::vpu::VecFloat(lLocalScaleNormalised));
    }

    lRenderedParticle.mvColour = rw::math::vpu::Vector4(lRenderedParticle.mvColour.GetVector()) * lColourScale;
}

// ------------------------------------------------------------------------------------------------
// MultiFrameBehaviour::Process  @ 0x8290FC48   (308 instructions)
//
// ⭐⭐ THIS IS THE FUNCTION THAT PRODUCES THE INTER-FRAME BLEND WEIGHT the whole landed draw path
// is built around. BrnEffects::Utils::BuildUVs @0x822781E0 floors the two frame numbers to pick
// two atlas cells and QuadDraw @0x82282330 writes the fraction into the position's w lane, which
// the Lion pixel program uses to cross-fade them. Both halves were reconstructed months apart and
// this is the third, independent, corner of the same contract:
//
//     arParticle.mvRotPlusFrame.w      = <current frame> + <fraction>
//     arParticle.mvSizePlusNextFrame.w = <next frame>    + <fraction>
//
// and the two INTEGER frame numbers are parked, between frames, in the spare w lanes of two
// nucleus vectors -- mRotAcc.w (+0x50) and mOffsetRotAcc.w (+0x80). Same "Vector3Plus spare lane"
// device DragBehaviour above uses for its time accumulator. The four tail stores at
// 0x8290FFB4..0x82910014 are all `vrlimi128 ..., 1, 0` (mask 1 == word 3), so nothing else in
// those four vectors is touched.
//
// FOUR ARMS, selected by cParticleMaterial::mAnimTexOptions (+0x41). The names are the game's
// own -- the Lion authoring token table's TEX_ANIM_OPTIONS enum, read out of the X360 image at
// 0x82F34E28 (the table LionParticleParser.cpp:228 points at):
//     0 NONE               1 RANDOM_PLAYBACK      2 PLAYBACK_ONCE      3 PLAY_OVER_LIFTIME
// (the misspelling is the shipped table's, not a transcription slip).
//
//   RANDOM_PLAYBACK   accumulate dt into mvLifeTimeAndFrameTimeAndFPSAndBirthTime.y; every
//                     1/FPS seconds draw a NEW frame with the C library's rand() % mFrameCount.
//                     With FLAG_INTERFRAMEBLEND the old "next" becomes the new "current" and only
//                     the next is redrawn (so the pair is always a real transition); without it
//                     the current is redrawn and the next is left alone. The blend fraction is
//                     frameTime * FPS.
//   PLAYBACK_ONCE     frame = particleAge * FPS + <random frame base>, and BOTH the current and
//                     the next frame CLAMP at mFrameCount - 1, so the animation stops on its last
//                     cell instead of wrapping.
//   PLAY_OVER_LIFTIME the cell duration is lifeTime / mFrameCount, i.e. the atlas is stretched
//                     across the particle's whole life; the same accumulate-and-step as
//                     RANDOM_PLAYBACK but the frame number simply increments, and both outputs
//                     clamp at mFrameCount - 1.
//   NONE              frame = (particleAge * FPS + <random frame base>) MODULO mFrameCount --
//                     a free-running wrap, computed as x - trunc(x * (1/frameCount)) * frameCount
//                     (`vrfiz` + `vnmsubfp`). The next frame is current+1 (clamped) only when
//                     FLAG_INTERFRAMEBLEND is set, otherwise it is the SAME cell, which makes the
//                     blend a no-op -- exactly what a material without the blend flag wants.
//
// ⭐ THE "RANDOM FRAME BASE" IS A SEED DRAW, NOT rand(). asm 0x8290FE74 calls sub_8290A438 ==
// cParticleRandomSeed::Build(s32, s32) (the DWARF names it; ParticleRandomSeed.cpp:353 has the
// body) with mFrameBase / mFrameVariance, so it is deterministic per particle. Only the
// RANDOM_PLAYBACK arm uses the C library's rand(), and it does so twice, once per branch --
// both call sites are transcribed rather than hoisted, because they draw at different times.
//
// ⚠ THE `vmaddfp v0, v13, v12, v0` AT 0x8290FE9C IS RAW FIELD ORDER: vD=v0, vA=v13, vB=v12,
// vC=v0 => v0 = vA*vC + vB = age * FPS + frameBase. The left-to-right reading (age*frameBase +
// FPS) has the wrong dimensions and would drift with the atlas size.
//
// ⚠ vrefp + two Newton-Raphson steps appears three times (1/FPS, 1/secondsPerFrame,
// 1/frameCount) and is de-optimised back to the division each computes.
// ------------------------------------------------------------------------------------------------
struct MultiFrameBehaviour
{
    // cParticleMaterial::mAnimTexOptions (+0x41). Names from the shipped TEX_ANIM_OPTIONS enum
    // table at X360 0x82F34E28.
    enum ETexAnimOption
    {
        eTEX_ANIM_NONE              = 0,
        eTEX_ANIM_RANDOM_PLAYBACK   = 1,
        eTEX_ANIM_PLAYBACK_ONCE     = 2,
        eTEX_ANIM_PLAY_OVER_LIFTIME = 3,
    };

    static void Process(const cParticleEmitter::ParticleBuildData& lPBData,
                        cParticleMaterial* p_material,
                        RenderedParticle& lRenderedParticle,
                        sParticleNucleus& lSimulatedParticle,
                        const rw::math::vpu::VecFloat lvfDeltaTime,
                        cParticleRandomSeed& aSeed);
};

// DWARF (`_compile/Lion_Unity.cpp`, ParticleEmitter.cpp:1277..:1362): lMonitor :1277, the three lane references
// lvfLifeTime :1280 / lvfFrameTime :1281 / lvfFPS :1282 into the nucleus's packed Vector4, lvfFrm / lvfNextFrm :1284
// (the frame numbers parked in mRotAcc's and mOffsetRotAcc's plus lanes), lvfCurrFrame :1286 / lvfNextFrame :1287 (the
// two outputs) and lvfFrameCount :1289; the random-playback arm holds `const VecFloat lvfFrameRate` :1301 and
// lvfWeight :1320, the play-over-lifetime arm lvfFrameRate :1353 and lvfWeight :1362.
void MultiFrameBehaviour::Process(const cParticleEmitter::ParticleBuildData& lPBData,
                                  cParticleMaterial* p_material,
                                  RenderedParticle& lRenderedParticle,
                                  sParticleNucleus& lSimulatedParticle,
                                  const rw::math::vpu::VecFloat lvfDeltaTime,
                                  cParticleRandomSeed& aSeed)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miMultiFrameBehaviour);

    rw::math::vpu::VecFloatRefX lvfLifeTime  = lSimulatedParticle.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.GetX();
    rw::math::vpu::VecFloatRefY lvfFrameTime = lSimulatedParticle.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.GetY();
    rw::math::vpu::VecFloatRefZ lvfFPS       = lSimulatedParticle.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.GetZ();

    rw::math::vpu::VecFloat lvfFrm     = lSimulatedParticle.mRotAcc.GetPlus();        // `vspltw128 v125, <n+0x50>, 3`
    rw::math::vpu::VecFloat lvfNextFrm = lSimulatedParticle.mOffsetRotAcc.GetPlus();  // `vspltw128 v124, <n+0x80>, 3`

    rw::math::vpu::VecFloat lvfCurrFrame;
    rw::math::vpu::VecFloat lvfNextFrame;

    // data +0x90 -- the atlas cell count (`lvx128 v127, r27, 0x90`).
    rw::math::vpu::VecFloat lvfFrameCount = lPBData.mvfFrameCount;

    if (p_material->mAnimTexOptions == eTEX_ANIM_RANDOM_PLAYBACK)
    {
        // asm 0x8290FCB8..0x8290FE64.
        const rw::math::vpu::VecFloat lvfFrameRate = rw::math::vpu::GetVecFloat_One() / lvfFPS;

        lvfFrameTime += lvfDeltaTime;

        if (lvfFrameTime >= lvfFrameRate)
        {
            lvfFrameTime -= lvfFrameRate;

            if ((p_material->mFlags & cParticleMaterial::eFLAG_INTERFRAMEBLEND) != 0)
            {
                // The pair walks forward: what was next becomes current, and only next is redrawn.
                lvfFrm     = lvfNextFrm;
                lvfNextFrm = static_cast<f32>(std::rand() % p_material->mFrameCount);
            }
            else
            {
                lvfFrm = static_cast<f32>(std::rand() % p_material->mFrameCount);
            }
        }

        rw::math::vpu::VecFloat lvfWeight = lvfFrameTime * lvfFPS;
        // 0x820132C8 = 0.9998999834060669f, pinned to 0x820FEC60 = 0.9999989867210388f (lis / lfs at 0x8290FDE4 / 0x8290FE34).
        if (lvfWeight >= 0.9998999834060669f)
        {
            lvfWeight = 0.9999989867210388f;
        }

        lvfCurrFrame = lvfFrm + lvfWeight;
        lvfNextFrame = lvfNextFrm + lvfWeight;
    }
    else
    {
        // asm 0x8290FE68.. -- the shared head of the other three arms: a per-particle random start cell (the seed's
        // Build(s32, s32) at 0x8290FE74) plus the particle's own age in cells.
        lvfCurrFrame = lRenderedParticle.mvTimeScaleAndLifeScale.GetX() * lvfFPS +
                       static_cast<f32>(aSeed.Build(p_material->mFrameBase, p_material->mFrameVariance));

        if (p_material->mAnimTexOptions == eTEX_ANIM_PLAYBACK_ONCE)
        {
            // asm 0x8290FEA8..0x8290FEE8 -- clamp both outputs on the last cell.
            lvfNextFrame = lvfCurrFrame + rw::math::vpu::GetVecFloat_One();
            if (lvfCurrFrame >= lvfFrameCount)
            {
                lvfCurrFrame = lvfFrameCount - rw::math::vpu::GetVecFloat_One();
            }
            if (lvfNextFrame >= lvfFrameCount)
            {
                lvfNextFrame = lvfFrameCount - rw::math::vpu::GetVecFloat_One();
            }
        }
        else if (p_material->mAnimTexOptions == eTEX_ANIM_PLAY_OVER_LIFTIME)
        {
            // asm 0x8290FEF4..0x82910064 -- the atlas is stretched over the particle's life.
            const rw::math::vpu::VecFloat lvfFrameRate = lvfLifeTime * lPBData.mvfOneOverFrameCount;

            lvfFrameTime += lvfDeltaTime;
            if (lvfFrameTime >= lvfFrameRate)
            {
                lvfFrameTime -= lvfFrameRate;
                lvfFrm += rw::math::vpu::GetVecFloat_One();
            }

            rw::math::vpu::VecFloat lvfWeight = lvfFrameTime / lvfFrameRate;
            // 0x820132C8 / 0x820FEC60 as in the random-playback arm (0x8290FF98 / 0x8290FFF0).
            if (lvfWeight >= 0.9998999834060669f)
            {
                lvfWeight = 0.9999989867210388f;
            }

            lvfCurrFrame = lvfFrm + lvfWeight;
            lvfNextFrame = lvfFrm + rw::math::vpu::GetVecFloat_One();
            if (lvfCurrFrame >= lvfFrameCount)
            {
                lvfCurrFrame = lvfFrameCount - rw::math::vpu::GetVecFloat_One();
            }
            if (lvfNextFrame >= lvfFrameCount)
            {
                lvfNextFrame = lvfFrameCount - rw::math::vpu::GetVecFloat_One();
            }
        }
        else
        {
            // asm 0x82910068..0x829100D0 -- eTEX_ANIM_NONE: a free-running modulo wrap (`vrfiz` + `vnmsubfp`).
            lvfCurrFrame = rw::math::vpu::Modulo(lvfCurrFrame, lvfFrameCount);

            if ((p_material->mFlags & cParticleMaterial::eFLAG_INTERFRAMEBLEND) != 0)
            {
                lvfNextFrame = lvfCurrFrame + rw::math::vpu::GetVecFloat_One();
                if (lvfNextFrame >= lvfFrameCount)
                {
                    lvfNextFrame = lvfFrameCount - rw::math::vpu::GetVecFloat_One();
                }
            }
            else
            {
                // Without the blend flag the "next" cell IS the current one, so the shader's cross-fade
                // contributes nothing.
                lvfNextFrame = lvfCurrFrame;
            }
        }
    }

    // asm 0x8290FFB4..0x82910014 -- four `vrlimi128 ..., 1, 0` inserts into word 3 only (DWARF's four SetPlus calls).
    lSimulatedParticle.mRotAcc.SetPlus(lvfFrm);
    lSimulatedParticle.mOffsetRotAcc.SetPlus(lvfNextFrm);
    lRenderedParticle.mvRotPlusFrame.SetPlus(lvfCurrFrame);
    lRenderedParticle.mvSizePlusNextFrame.SetPlus(lvfNextFrame);
}

// ================================================================================================
// cParticleEmitter::ParticleBuild  @0x82910118      (1,142 instructions -- the largest body in the
//                                                    Lion runtime, and the whole of its per-frame
//                                                    per-particle simulation)
//                                (DWARF ParticleEmitter.cpp:1414 / ParticleEmitter.h:284)
//
// ⭐⭐ THIS FUNCTION HAS BEEN DECLINED BY TWO EARLIER WAVES, both citing "dense VMX128 driven by
// rodata that reads zero". That reasoning was wrong for the same reason it was wrong on the draw
// halves: the constants read zero because they are dynamically-initialised .bss, and
// tools/re/findinit.py -> ppcdis.py -> x360rd.py recovers every one of them. Everything this
// function needed is now a number:
//
//   unk_82FAB7B0 <- CRT thunk 0x82C4A150 : splat4(flt_820037C8) == splat4(-1.0)
//   unk_82FAC140 <- CRT thunk 0x82C4A178 : splat4(flt_82001D9C) == splat4( 2.0)
//   flt_820FEC38  = 0x34000000 == FLT_EPSILON        (the "is this channel worth it" guard)
//   unk_82181510  = (0, 1, 0, 0)                     (the ribbon's fallback direction: UP)
//   unk_82CDA350  = (A.x, B.y, A.x, A.x)             (the life/age gather permute)
//   unk_82000BD0/BE0/BF0 = 1, -1/3!, 1/5! ... 1/23!  (twelve SIN Taylor coefficients)
//   unk_82000C00/C10/C20 = 1, -1/2!, 1/4! ... 1/22!  (twelve COS Taylor coefficients)
//   unk_82000C60         = (pi, 2pi, 1/pi, 1/2pi)    (the range reduction)
//
// AND THE VMX128 LISTING ITSELF WAS MIS-READ, which is the second reason it looked undecodable.
// tools/re/vmx128.py (landed with this change) decodes the raw words: IDA prints the vA operand
// of a VMX128 instruction with its two high bits SWAPPED, so 46 instructions in this function
// name a register in v86..v95 that the function's own __savevmx_124 prologue forbids it from
// touching. Every one of them is really v54..v63. Reading them as printed is why the Euler block
// looked like it referenced undefined registers.
//
// ------------------------------------------------------------------------------------------------
// WHAT IT DOES, in the console's order. Sixteen blocks, each gated by one bit of
// cParticleBehaviour::mFlags (+0x2C4) whose name is the Lion authoring token table's own
// (LionParticleParser.cpp:89-111, read out of the X360 image -- these are not derived names):
//
//   1  life gate            age = currentTime - birthTime; > lifetime -> Dead, < 0 -> NotBornYet
//   2  time scale           a per-particle random draw over (mTimeScale, mTimeScaleVariance)
//   3  DO_REVERSE  0x0008   age = lifetime - age   (the particle plays backwards)
//   4  publish              mvTimeScaleAndLifeScale = (age, age/lifetime, age, age)
//                           mLocatorVel = nucleus.mLocatorVel, w = the scaled delta time
//   5  DO_RADIAL   0x0010   push the particle onto a ring of mRingRadius along a random axis
//   6  pos evaluator        the locator's iLionPosEvaluator, if one is attached, INSTEAD of 7
//   7  integrate            pos += vel * dt * mScale ; vel += acc * dt
//   8  shape 3/6            mPos1 = mPos + vel * orientStep  (the ribbon's second point)
//   9  DO_OFFSETROT 0x0020  rotate the position by an integrating Euler XYZ triple
//   10 DO_WAVEX 0x8000 / DO_WAVEY 0x10000 / DO_WAVEZ 0x20000 -- scale one position lane by a
//                           cParticleWaveForm sampled at the particle's age
//   11 shape 4/7            mPos1 = mPos + mAxisBase
//   12 RotationBehaviour / SizeBehaviour / (DO_DRAG 0x0100) DragBehaviour
//   13 publish position     particle.mPos from either the working vector or the raw nucleus
//   14 BaseColourWithVariance / (mColourSteps) ColourSteps / AlphaFade
//   15 material MULTIFRAME  MultiFrameBehaviour, else zero the two frame lanes
//
// ⭐ THE DWARF NAMES EVERY LOCAL AND THE HELPERS, which is the corroboration this reconstruction
// rests on beyond the asm (ParticleEmitter.cpp:1414-1690): lvfLifeTime / lvfDeltaTime /
// lvfCurrentTime / lvfParticleAge / lvfGlobalTimeScale / lvfScaledDeltaTime / lvAcc /
// p_position_evaluator / lRad / lRadBase / lRadRand / lRot / lRotVel / lRotAcc / lMat /
// lOffsetPos / lWave / p_material -- and it names the Euler helper
// `rw::math::vpu::Matrix44FromEulerXYZ` and the apply `rw::math::vpu::TransformVector`, which is
// exactly what the 700-instruction block reduces to.
//
// The Euler block is DWARF's own helper pair, not a hand series: ParticleEmitter.cpp's DWARF call list names
// `rw::math::vpu::Matrix44FromEulerXYZ` and `rw::math::vpu::TransformVector`, which live in rwmath's matrix44_operation.h
// (matrix44_operation_inline.h:372 / :304, always_inline in the SDK). ARTIST's expansion (asm 0x829104E8..0x82910AB0 and the tip's
// 0x82910ABC..0x82910F84) is the rwmath scalar form: three SinCos on splatted angles (three `vrfin` range reductions per matrix, the
// XDK's XMVectorSinCos inline over the tables at 0x82000BD0..0x82000C20 and (pi, 2pi, 1/pi, 1/2pi) at 0x82000C60), the four products
// cc / cs / sc / ss, and the sixteen elements written through the stack (the red-zone gather 0x82910964..0x82910A64).

cParticleEmitter::EParticleBuildResult cParticleEmitter::ParticleBuild(
        RenderedParticle& lRenderedParticle,
        cParticleRandomSeed& aSeed,
        sParticleNucleus& lSimulatedParticle,
        const cParticleDescriptor& apDes,
        const cParticleBehaviour& lpBhv,
        const ParticleBuildData& lParticleBuildData)
{
    // DWARF ParticleEmitter.cpp:1417 `PerfMonCpuHelper lMonitor` (ARTIST 0x8291015C StartMonitor; every exit below runs the
    // helper's StopMonitor, 0x829101A4 / 0x829101E0 / the tail).
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miParticleEmitterParticleBuild);

    // ---- 1. the life gate (asm 0x82910160..0x829101F8) ------------------------------------
    // DWARF :1420..:1425: VecFloat lvfLifeTime / lvfDeltaTime / lvfCurrentTime / lvfParticleAge. The lanes are splatted
    // from the two build-data / nucleus registers (`vspltw128`, 0x8291016C..0x82910184) and compared as vectors.
    const rw::math::vpu::VecFloat lvfLifeTime    = lSimulatedParticle.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.GetX();
    const rw::math::vpu::VecFloat lvfDeltaTime   = lParticleBuildData.mvDeltaTimeAndCurrentTime.GetX();
    const rw::math::vpu::VecFloat lvfCurrentTime = lParticleBuildData.mvDeltaTimeAndCurrentTime.GetY();

    rw::math::vpu::VecFloat lvfParticleAge = lvfCurrentTime - lSimulatedParticle.mvLifeTimeAndFrameTimeAndFPSAndBirthTime.GetW();

    if (lvfParticleAge > lvfLifeTime)
    {
        return eParticleBuildResultDead;
    }
    if (lvfParticleAge < rw::math::vpu::GetVecFloat_Zero())
    {
        return eParticleBuildResultNotBornYet;
    }

    // ---- 2/3. the per-particle time scale, and DO_REVERSE (asm 0x829101FC..0x82910244) -----
    // DWARF :1439 `VecFloat lvfGlobalTimeScale` is built from the seed's float result by VecFloat's constructor (the
    // `stfs f1, 0x60(r1)` + `lvlx` + `vspltw` at 0x82910210..0x82910224); :1443 lvfScaledDeltaTime.
    rw::math::vpu::VecFloat lvfGlobalTimeScale(aSeed.Build(lpBhv.mTimeScale, lpBhv.mTimeScaleVariance));
    lvfParticleAge *= lvfGlobalTimeScale;
    rw::math::vpu::VecFloat lvfScaledDeltaTime = lvfDeltaTime * lvfGlobalTimeScale;

    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_REVERSE) != 0)
    {
        lvfParticleAge = lvfLifeTime - lvfParticleAge;
    }

    // ---- 4. publish the age / life fraction and the locator velocity -----------------------
    // asm 0x82910248..0x829102AC: Vector2::Set(age, age / life) is the `vperm` through unk_82CDA350 (the quotient is
    // vrefp128 + two Newton-Raphson steps); the locator velocity is copied whole, then its plus lane takes the scaled
    // delta time (`vrlimi128`, SetPlus(VecFloat)).
    lRenderedParticle.mvTimeScaleAndLifeScale.Set(lvfParticleAge, lvfParticleAge / lvfLifeTime);
    lRenderedParticle.mLocatorVel = lSimulatedParticle.mLocatorVel;
    lRenderedParticle.mLocatorVel.SetPlus(lvfScaledDeltaTime);

    // ---- 5. DO_RADIAL (asm 0x829102B0..0x82910388) -----------------------------------------
    // The acceleration the integrate below uses. Normally the nucleus's own; under DO_RADIAL it
    // is redirected onto the random axis with everything else.
    // DWARF :1458 `Vector3Plus lvAcc`: the acceleration the integrate below uses. Only SetVector3 writes it, so its plus lane is
    // never set: ARTIST inserts the lane of its unwritten stack slot (0x82910320 / 0x82910398 read 0x70(r1), then `vrlimi128`).
    rw::math::vpu::Vector3Plus lvAcc;
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_RADIAL) != 0)
    {
        // DWARF :1463 `PerfMonCpuHelper lMonitor` (the nested one, StartMonitor 0x829102C8 / StopMonitor 0x82910388).
        CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miParticleBehaviourRADIAL);

        // splat4(-1) and splat4(2): a per-lane uniform in [-1, 1). Both are .bss splats the
        // CRT fills (see the banner) -- they are numbers, not flagged zeros.
        // The draw is Build(Vector3&, Vector3, Vector3) (DWARF ParticleRandomSeed.h:107); only its xyz lanes are read.
        // They are BrnEffects::Utils::K_VECTOR3_MINUS_ONE (unk_82FAB7B0) and K_VECTOR3_TWO (unk_82FAC140), DWARF
        // BrnEffectsUtils.h:46/:47, defined in BrnEffectsUtils.cpp:40/:41 (CRT slots 0x82CD02B8 / 0x82CD02BC).
        // DWARF :1466 lRad, lRadBase, lRadRand (PS3 :1469 / :1470 load the two constants).
        rw::math::vpu::Vector3 lRad;
        rw::math::vpu::Vector3 lRadBase;
        rw::math::vpu::Vector3 lRadRand;
        lRadBase = BrnEffects::Utils::K_VECTOR3_MINUS_ONE;
        lRadRand = BrnEffects::Utils::K_VECTOR3_TWO;
        aSeed.Build(lRad, lRadBase, lRadRand);
        // asm 0x8291031C..0x8291035C -- the axis is the per-lane PRODUCT of the draw and the particle's velocity, then
        // normalised (vmsum3fp128 + vrsqrtefp + two NR steps = Normalize).
        lRad *= lSimulatedParticle.mVel.GetVector3();
        lRad = rw::math::vpu::Normalize(lRad);
        // asm 0x82910360..0x82910384. mRingRadius is a vector, so the offset is per-lane; the velocity and the
        // acceleration are then scaled by the same axis, again per-lane. Every store re-inserts the destination's own
        // plus lane (`vrlimi128 ..., 1, 0` = SetVector3).
        lSimulatedParticle.mPos.SetVector3(lSimulatedParticle.mPos.GetVector3() +
                                           lRad * rw::math::vpu::Vector3(__lvx(&lpBhv.mRingRadius, 0)));
        lSimulatedParticle.mVel.SetVector3(lSimulatedParticle.mVel.GetVector3() * lRad);

        lvAcc.SetVector3(lSimulatedParticle.mAcc.GetVector3() * lRad);
    }
    else
    {
        // asm 0x82910390..0x829103A0.
        lvAcc.SetVector3(lSimulatedParticle.mAcc.GetVector3());
    }

    // ---- 6/7. the position evaluator, or the integrate (asm 0x829103A4..0x82910418) --------
    // DWARF :1497 `iLionPosEvaluator * p_position_evaluator`.
    iLionPosEvaluator* p_position_evaluator = mpBindings->GetpLocator()->GetpPosEvaluator();
    if (p_position_evaluator != 0)
    {
        // asm 0x829103C0..0x829103E0. The three vectors ride in v1/v2/v3 (by value -- a
        // reference would have consumed a GPR and none is set), the two scalars in f1/f2, and
        // the console DISCARDS the result and skips the integrate entirely. Reproduced as it
        // is: an attached evaluator owns the particle's motion.
        // The age is read in place from its stack slot (0x829103A8, once for all four calls): VecFloat::GetFloat.
        p_position_evaluator->Evaluate(lSimulatedParticle.mPos,
                                       lSimulatedParticle.mVel,
                                       lvAcc,
                                       lvfParticleAge.GetFloat(),
                                       lRenderedParticle.mvTimeScaleAndLifeScale.GetY());
    }
    else
    {
        // asm 0x829103E8..0x82910418. The velocity step is scaled by the behaviour's overall
        // SCALE (build data slot 2 lane x == cParticleBehaviour::mScale, the authoring token
        // table's SCALE at +0x2BC), so a scaled-up effect moves proportionally faster.
        lSimulatedParticle.mPos.SetVector3(lSimulatedParticle.mPos.GetVector3() +
                                           lSimulatedParticle.mVel.GetVector3() *
                                           (lvfScaledDeltaTime * lParticleBuildData.mvScaleAndProportionalScaleYXAndZX.GetX()));
        lSimulatedParticle.mVel.SetVector3(lSimulatedParticle.mVel.GetVector3() +
                                           lvAcc.GetVector3() * lvfScaledDeltaTime);
    }

    // ---- 8. the ribbon's second point (asm 0x8291041C..0x829104C8) -------------------------
    // mShape 3 and 6 are the two ribbon/tilt shapes; RenderTilts @0x82282FC8 is the draw half
    // that consumes mPos -> mPos1 as a segment, which is what this pair is for.
    // asm 0x8291041C..0x829104C8: a moving particle's ribbon end is the position advanced along the velocity by the build
    // data's orient step (slot 3 lane x, 0.05 s); a stationary one points straight up (unk_82181510 == (0, 1, 0, 0) is
    // GetVector3_YAxis). DWARF's calls are MagnitudeSquared, VecFloat(EPSILON), the SCALAR IsZero(VecFloat, VecFloat),
    // operator* / operator+ and SetVector3 (the `vrlimi128` that keeps mPos1's plus lane). The test is `vmsum3fp` (the
    // squared speed, 0x82910430..0x82910488) followed by the VecFloat IsZero, not the Vector3 overload (sdk lane r70:
    // the same pair compiles exact in Engine::GetMaxWheelAngularVelocity).
    if (apDes.mShape == 3 || apDes.mShape == 6)
    {
        if (!rw::math::vpu::IsZero(rw::math::vpu::MagnitudeSquared(lSimulatedParticle.mVel.GetVector3()),
                                   rw::math::vpu::VecFloat(rw::math::fpu::EPSILON)))
        {
            lRenderedParticle.mPos1.SetVector3(lSimulatedParticle.mPos.GetVector3() +
                                               lSimulatedParticle.mVel.GetVector3() *
                                               lParticleBuildData.mvOrientStepAndDragFrameRateConstants.GetX());
        }
        else
        {
            lRenderedParticle.mPos1.SetVector3(lSimulatedParticle.mPos.GetVector3() + rw::math::vpu::GetVector3_YAxis());
        }
    }

    // ---- 9. DO_OFFSETROT (asm 0x829104CC..0x82910FA4) --------------------------------------
    // DWARF :1549 `Vector3 lOffsetPos`: the working position from here to the publish at the tail. It starts as the
    // nucleus position and is replaced by the rotated one, then possibly by the wave forms' lanes.
    rw::math::vpu::Vector3 lOffsetPos = lSimulatedParticle.mPos.GetVector3();

    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_OFFSETROT) != 0)
    {
        // DWARF :1554 `PerfMonCpuHelper lMonitor` (StartMonitor 0x829104E8, StopMonitor at the block's end).
        CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miParticleBehaviourOFFSETROT);

        // DWARF :1557 `Vector3 lRot, lRotVel, lRotAcc` and :1558 `Matrix44 lMat`.
        rw::math::vpu::Vector3 lRot = lSimulatedParticle.mOffsetRot.GetVector3();
        rw::math::vpu::Vector3 lRotVel = lSimulatedParticle.mOffsetRotVel.GetVector3();
        rw::math::vpu::Vector3 lRotAcc = lSimulatedParticle.mOffsetRotAcc.GetVector3();
        rw::math::vpu::Matrix44 lMat;

        // asm 0x8291050C / 0x82910518 -- integrate the offset rotation exactly as RotationBehaviour::Process
        // integrates the particle's own.
        lRot += lRotVel * lvfScaledDeltaTime;
        lRotVel += lRotAcc * lvfScaledDeltaTime;

        // asm 0x8291051C..0x82910AAC -- the first matrix, applied to the nucleus position.
        lMat = Matrix44FromEulerXYZ(lRot);
        lOffsetPos = TransformVector(lSimulatedParticle.mPos.GetVector3(), lMat);

        if (apDes.mShape == 3 || apDes.mShape == 6)
        {
            // asm 0x82910ABC..0x82910F84 -- a SECOND Euler triple, one orient step ahead, applied to the ribbon tip
            // this function already wrote into mPos1 (the same helpers, inlined again; DWARF lists one `lMat`).
            lRenderedParticle.mPos1.SetVector3(TransformVector(
                lRenderedParticle.mPos1.GetVector3(),
                Matrix44FromEulerXYZ(lRot + lRotVel * lParticleBuildData.mvOrientStepAndDragFrameRateConstants.GetX())));
        }

        // asm 0x82910F88..0x82910FA0 -- both integrated triples written back, w lanes preserved.
        lSimulatedParticle.mOffsetRot.SetVector3(lRot);
        lSimulatedParticle.mOffsetRotVel.SetVector3(lRotVel);
    }

    // ---- 10. the three wave forms (asm 0x82910FA8..0x82911154) -----------------------------
    // ⚠ EACH ONE MULTIPLIES THE *NUCLEUS* LANE, NOT THE WORKING ONE. The console reloads
    // `lvx128 v0, r0, r31` (the nucleus) for every axis and writes the product into
    // lOffsetPos's lane, so a wave form on an axis DISCARDS whatever DO_OFFSETROT put there.
    // That is the binary's behaviour and smoothing it into `lOffsetPos.x *= wave` would be a
    // different function.
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_WAVEX) != 0 && lpBhv.mpWaveFormX != 0)
    {
        f32 lWave = lpBhv.mpWaveFormX->Evaluate(lvfParticleAge.GetFloat());
        lOffsetPos.SetX(lSimulatedParticle.mPos.GetX() * lWave);
        lRenderedParticle.mPos1.SetX(lRenderedParticle.mPos1.GetX() * lWave);
    }
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_WAVEY) != 0 && lpBhv.mpWaveFormY != 0)
    {
        f32 lWave = lpBhv.mpWaveFormY->Evaluate(lvfParticleAge.GetFloat());
        lOffsetPos.SetY(lSimulatedParticle.mPos.GetY() * lWave);
        lRenderedParticle.mPos1.SetY(lRenderedParticle.mPos1.GetY() * lWave);
    }
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_WAVEZ) != 0 && lpBhv.mpWaveFormZ != 0)
    {
        f32 lWave = lpBhv.mpWaveFormZ->Evaluate(lvfParticleAge.GetFloat());
        lOffsetPos.SetZ(lSimulatedParticle.mPos.GetZ() * lWave);
        lRenderedParticle.mPos1.SetZ(lRenderedParticle.mPos1.GetZ() * lWave);
    }

    // ---- 11. shapes 4 and 7 (asm 0x82911158..0x82911184) -----------------------------------
    if (apDes.mShape == 4 || apDes.mShape == 7)
    {
        // asm 0x8291116C..0x82911184: lvx128 mAxisBase + the nucleus position (vaddfp), inserted into mPos1's xyz
        // (rlimi128, the plus lane kept): Vector3Plus::SetVector3(Vector3 + Vector3).
        lRenderedParticle.mPos1.SetVector3(lSimulatedParticle.mPos.GetVector3() +
                                           rw::math::vpu::Vector3(__lvx(&lpBhv.mAxisBase, 0)));
    }

    // ---- 12. rotation / size / drag (asm 0x82911188..0x829111D4) ---------------------------
    RotationBehaviour::Process(lpBhv, lSimulatedParticle, lRenderedParticle, lvfScaledDeltaTime);
    SizeBehaviour::Process(lpBhv, lParticleBuildData, lSimulatedParticle, lRenderedParticle,
                           lvfScaledDeltaTime);
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_DRAG) != 0)
    {
        DragBehaviour::Process(lParticleBuildData, lpBhv, lSimulatedParticle,
                               lvfScaledDeltaTime);
    }

    // ---- 13. publish the position (asm 0x829111D8..0x82911254) -----------------------------
    // The working vector only reaches the render record if something actually wrote into it; otherwise the raw
    // nucleus position is published (`vrlimi128` keeps the record's own plus lane: Vector3Plus::SetVector3, DWARF
    // :1549 lOffsetPos). The four bits are re-tested here, in the console's own order, rather than tracked with a flag.
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_OFFSETROT) != 0 ||
        (lpBhv.mFlags & cParticleBehaviour::E_DO_WAVEX) != 0 ||
        (lpBhv.mFlags & cParticleBehaviour::E_DO_WAVEY) != 0 ||
        (lpBhv.mFlags & cParticleBehaviour::E_DO_WAVEZ) != 0)
    {
        lRenderedParticle.mPos.SetVector3(lOffsetPos);
    }
    else
    {
        lRenderedParticle.mPos.SetVector3(lSimulatedParticle.mPos.GetVector3());
    }

    // asm 0x82911234 / 0x82911250: the plus lanes take GetVecFloat_One (vcsxwfp128 of vspltisw 1, 0x82910260) and
    // GetVecFloat_Zero (the vspltisw 0 of the age gate, 0x829101C0) -- DWARF's two Vector3Plus::SetPlus calls.
    lRenderedParticle.mPos.SetPlus(rw::math::vpu::GetVecFloat_One());
    lRenderedParticle.mPos1.SetPlus(rw::math::vpu::GetVecFloat_Zero());

    // ---- 14. colour (asm 0x82911258..0x8291127C) -------------------------------------------
    BaseColourWithVarianceBehaviour::Process(lParticleBuildData, lpBhv, lRenderedParticle,
                                             aSeed);
    if (lpBhv.mColourSteps != 0)
    {
        ColourStepsBehaviour::Process(lpBhv, lRenderedParticle);
    }
    AlphaFadeBehaviour::Process(lParticleBuildData, lRenderedParticle);

    // ---- 15. the frame animation (asm 0x82911280..0x829112CC) ------------------------------
    cParticleMaterial* p_material = apDes.Material();
    if ((p_material->mFlags & cParticleMaterial::eFLAG_MULTIFRAME) != 0)
    {
        MultiFrameBehaviour::Process(lParticleBuildData, p_material, lRenderedParticle,
                                     lSimulatedParticle, rw::math::vpu::VecFloat(lvfScaledDeltaTime), aSeed);
    }
    else
    {
        // No atlas: both frame lanes are zero, which makes BuildUVs pick cell 0 twice and the
        // shader's cross-fade a no-op.
        lRenderedParticle.mvRotPlusFrame.SetPlus(rw::math::vpu::GetVecFloat_Zero());
        lRenderedParticle.mvSizePlusNextFrame.SetPlus(rw::math::vpu::GetVecFloat_Zero());
    }

    return eParticleBuildResultAlive;
}

// cParticleEmitter::Update  @ 0x829153D8 (DWARF ParticleEmitter.cpp:428; PS3 0xD49150). A sub-emitter first re-builds its parent
// particle; when the parent is not alive the function returns the live particle count at once (0x82915690..0x829156CC).
u32 cParticleEmitter::Update(const cTime& aTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miParticleEmitterUpdate);

    const cTime& aTriggerStartTime = mpBindings->GetpTrigger()->GetTimeStart();
    f32 lNewAge = aTime.GetTimeDiffSeconds(aTriggerStartTime);
    mDt = lNewAge - m_age;
    mDt = rw::math::fpu::Clamp<float>(mDt, 0.0f, 1.0f);
    m_age = lNewAge;

    if ((mFlags & KU_FLAG_FROZEN) == 0)
    {
        const cParticleLocator& lLocator = mpBindings->GetLocator();
        cMatrix lLocatorMat = lLocator.GetMat(aTime);

        if (GetSubEmitterFlag() != 0)
        {
            const cParticleDescriptor* lpPar;
            cParticleRandomSeed lSeed;
            RenderedParticle lPart;

            lSeed = mParentRandomSeed;
            lpPar = mpDescriptor->GetParent();

            if ((lpPar->Flags() & cParticleDescriptor::eDO_DYNAMICPLACE) == 0)
            {
                if ((lpPar->Flags() & cParticleDescriptor::eDO_IGNOREROT) != 0)
                {
                    mParentBaseMatrix.BuildIdentity();
                    mParentBaseMatrix.SetAxisW(lLocatorMat.GetAxisW());
                }
                else
                {
                    mParentBaseMatrix = lLocatorMat;
                }
            }

            cParticleRandomSeed tempSeed = lSeed;
            mPrecalculatedParticleBuildData.mvDeltaTimeAndCurrentTime.SetX(mDt);
            mPrecalculatedParticleBuildData.mvDeltaTimeAndCurrentTime.SetY(aTime.GetTimeSeconds());

            EParticleBuildResult leParticleStatus = ParticleBuild(lPart, tempSeed, mParentEmitterNucleus, *mpDescriptor->GetParent(),
                                                                  *mpCurrentBehaviour, mPrecalculatedParticleBuildData);
            if (leParticleStatus == eParticleBuildResultAlive)
            {
                mParentVel.Zero();
                mParentTime = aTime;
            }
            else
            {
                return GetParticleCount();
            }
        }

        if (GetActiveFlag() != 0)
        {
            Generate(aTime);
        }
        else
        {
            SetGeneratingFlag(0);
        }
    }
    mUpdateLastTime = aTime;
    return 1;
}

// cParticleEmitter::GetParticleCount (DWARF ParticleEmitter.cpp:1710, locals lCount :1712 and lpBuck :1713). No ARTIST copy: expanded in
// Update (0x82915690..0x829156B0).
u32 cParticleEmitter::GetParticleCount() const
{
    u32 lCount = 0;
    for (cParticleBucket* lpBuck = mpBucket; lpBuck != 0; lpBuck = lpBuck->GetEmitterNext())
    {
        lCount += lpBuck->GetNumParticles();
    }
    return lCount;
}

// cParticleEmitter::ParentMatrixCurrentBuild  @ 0x829113E8 (DWARF ParticleEmitter.cpp:1816; PS3 0xD3EE68): build the parent particle at
// aTime, turn its direction of travel into a basis (world up as the reference) and carry it into the parent's base frame.
void cParticleEmitter::ParentMatrixCurrentBuild(cMatrix& aDest,
                                                const cTime& aTime,
                                                f32 lDeltaTime,
                                                const cTime& /*lCurrentLocatorTime*/)
{
    cVector lRotVec;
    RenderedParticle lPart;
    cParticleRandomSeed lSeed = mParentRandomSeed;
    cParticleRandomSeed tempSeed = lSeed;
    const cParticleDescriptor& parent = *mpDescriptor->GetParent();

    mPrecalculatedParticleBuildData.mvDeltaTimeAndCurrentTime.SetX(lDeltaTime);
    mPrecalculatedParticleBuildData.mvDeltaTimeAndCurrentTime.SetY(aTime.GetTimeSeconds());
    ParticleBuild(lPart, tempSeed, mParentEmitterNucleus, *mpDescriptor->GetParent(), *mpCurrentBehaviour, mPrecalculatedParticleBuildData);

    rw::math::vpu::Vector3 lXAxis;
    rw::math::vpu::Vector3 lYAxis;
    rw::math::vpu::Vector3 lZAxis;
    if (parent.mShape == 3 || parent.mShape == 6)
    {
        lZAxis = lPart.mPos1.GetVector3() - lPart.mPos.GetVector3();
    }
    else
    {
        lZAxis = mParentEmitterNucleus.mVel.GetVector3();
    }
    lZAxis = rw::math::vpu::Normalize(lZAxis);
    lXAxis = rw::math::vpu::Normalize(rw::math::vpu::Cross(lZAxis, rw::math::vpu::GetVector3_YAxis()));
    lYAxis = rw::math::vpu::Cross(lXAxis, lZAxis);

    // The rows are vector registers viewed as cVector (ARTIST stores each with one stvx, 0x829115B8..0x829115F4).
    cVector lConvertedXAxis = reinterpret_cast<const cVector&>(lXAxis);
    cVector lConvertedYAxis = reinterpret_cast<const cVector&>(lYAxis);
    cVector lConvertedZAxis = reinterpret_cast<const cVector&>(lZAxis);
    cVector lConvertedPos   = reinterpret_cast<const cVector&>(lPart.mPos);

    aDest.SetAxisX(lConvertedXAxis);
    aDest.SetAxisY(lConvertedYAxis);
    aDest.SetAxisZ(lConvertedZAxis);
    aDest.SetTrans(lConvertedPos.GetX(), lConvertedPos.GetY(), lConvertedPos.GetZ());
    aDest.Mul(aDest, mParentBaseMatrix);
}

// ================================================================================================
// cParticleEmitter::Emit  @0x82914D38      (173 instructions)
//
// Emit ONE particle. Work out the spawn transform and the velocity to inherit, find a bucket
// with a free slot (or allocate one), initialise the particle in it, and spawn any child
// emitters that follow it.
//
//   mEmissionCount++                                                 -- unconditional, first
//   if (mFlags & KU_FLAG_SUB_EMITTER)  lMatrix = ParentMatrixCurrentBuild(...), lvVelocity = mParentVel
//   else                               lMatrix = *locator->GetMat(arTime),      lvVelocity = locator->mVel
//   lMatrix.translation += lvVelocity * elapsedSeconds;  lMatrix.translation.w = 1
//   for (b = mpBucket; b; b = b->GetEmitterNext())
//       if (!b->IsFull() && b->AllocateParticle(...)) { InitialiseParticle(..., lMatrix, lvVelocity, ...);
//                                                       b->SetLatestBirthTime(arSpawnTime);
//                                                       goto spawned; }
//   b = manager.AllocateBucket(descriptor->mLodGroup, arSpawnTime, descriptor->GetRequiredBucketType())
//   if (!b) return;                       -- out of buckets: the particle is simply not born
//   link b onto this emitter; ParticleInsert(b, &lMatrix, lvVelocity, ...)
// spawned:
//   SpawnSubEmitter(b, 0, arTime)
//
// ⭐⭐ THE VELOCITY THE PARTICLE INHERITS IS THE EMITTER'S RAW VELOCITY, NOT THE SPAWN POINT
// (L4 WORLDVFX, 2026-09-27). The console keeps two stack copies: var_90 = the velocity vector
// (locator arm: `lvx128 v13, r0, r11` of locator+0x40 == mVel at 0x82914E28, `stvx128 v13` to
// var_90 at 0x82914E58; sub-emitter arm: `lvx128 v0` of this+0x50 == mParentVel at 0x82914DA4,
// `stvx128 v0` to var_90 at 0x82914DC0) and var_A0 = a copy of the matrix's translation, and it
// advances ONLY the matrix: var_50 (lMatrix.wa) = var_A0 + velocity * elapsed (0x82914EA4..
// 0x82914ED8). InitialiseParticle then gets r7 = &var_80 (the matrix) and r8 = &var_90 (the
// velocity) at 0x82914F28, and ParticleInsert r5 = &var_80 / r6 = &var_90 at 0x82914FB4 (which it
// hands on as InitialiseParticle's r8, 0x82913434). InitialiseParticle @0x829116A8 scales that r8
// vector by mEmitterVelWeight into mLocatorVel (0x82911AF0..0x82911B10).
// This body used to hand InitialiseParticle the ADVANCED SPAWN POINT as the velocity, so every
// particle whose behaviour inherits emitter velocity flew off at its own world position in m/s --
// ~3.7 km/s at Paradise City's coordinates: a smashed window's Glass_shattering sprites drew 52 m
// from the pane one frame after the shatter (l4_fxglassnan_long/20260927_213017, [lionquad]
// GLINTERGLASS), and a spark burst's SQUARELIGHT sprites moved ~40 m per frame along their
// locator's position vector.
//
// ⚠ THE VELOCITY TERM IS SCALED BY THE TIME SINCE A DIFFERENT STAMP IN EACH ARM. The sub-emitter
// arm measures from mParentTime (`lwz r9, 0x198`) and the locator arm from arTime itself
// (`lwz r9, 0(r28)`), both against arSpawnTime -- so a burst emitted between frames gets the
// parent's motion since the parent was last rebuilt, and a locator-driven one gets zero on the
// frame it is emitted. That asymmetry is in the binary.
//
// ⚠ THE LOCATOR ARM READS THE VELOCITY OFF THE LOCATOR (`lfs f13/f12/f11, 0/4/8(r29+0x40)` ==
// cParticleLocator::mVel), the sub-emitter arm off the EMITTER (`this + 0x50` == mParentVel,
// which cParticleEmitter::Update zeroes on every frame the parent rebuild succeeds).
//
// ⚠ SpawnSubEmitter IS CALLED ON EVERY PATH THAT PRODUCED A BUCKET -- including the one where
// AllocateParticle failed on an existing bucket and ParticleInsert filled a fresh one -- but NOT
// when AllocateBucket returned null. The `goto`/label shape is reproduced with an early return.
// ================================================================================================
// DWARF ParticleEmitter.cpp:218 (BucketInsert(pBucket)): the calls are cParticleBucket::SetEmitterNext and
// cParticleBucket::SetEmitter. ARTIST keeps no copy: Emit expands it (0x82914FB8..0x82914FCC: the old head into
// the bucket's +8, the bucket into mpBucket +0x200, then the bucket's owner +4).
void cParticleEmitter::BucketInsert(cParticleBucket* pBucket)
{
    pBucket->SetEmitterNext(mpBucket);
    mpBucket = pBucket;
    pBucket->SetEmitter(this);
}

// DWARF ParticleEmitter.cpp:729..:792 (Emit(aSeed, aTime, lCurrentLocatorTime)): locals lPos :731, lVel :732, lAcc :733,
// lpBuck :734, lpPrevBuck :735 (no live use), lMat :739, locator :750, lIndex :764 / lbAllocatedParticle :765 in the
// bucket walk, lIndex :788 in the new-bucket arm; calls cTime::GetTimeDiffSeconds, cVector operator= / * / += /
// SetW, cMatrix::SetTrans, cParticleBucket::GetEmitterNext, cParticleDescriptor::GetRequiredBucketType,
// cLionBindings::GetLocator, cParticleLocator::GetVel. The PS3 line table (D47CDC) has the same two arms (743: the
// parent's matrix, 752: the locator's) ending in lPos += lAcc, the bucket walk calling ParticleInsert (765) and one
// SpawnSubEmitter(lpBuck, 0, lCurrentLocatorTime) (790) that both the walk's hit and the new bucket reach.
void cParticleEmitter::Emit(cParticleRandomSeed& aSeed,
                            const cTime& aTime,
                            const cTime& lCurrentLocatorTime)
{
    cVector lPos;
    cVector lVel;
    cVector lAcc;
    cParticleBucket* lpBuck;
    cParticleBucket* lpPrevBuck;
    cMatrix lMat;

    ++mEmissionCount;

    if (GetSubEmitterFlag() != 0)
    {
        ParentMatrixCurrentBuild(lMat, aTime, mDt, lCurrentLocatorTime);
        lPos = lMat.GetAxisW();
        lPos += mParentVel * aTime.GetTimeDiffSeconds(mParentTime);
        lVel = mParentVel;   // DWARF lists this operator= after operator+=
    }
    else
    {
        const cParticleLocator& locator = mpBindings->GetLocator();
        lMat = locator.GetMat(lCurrentLocatorTime);
        lPos = lMat.GetAxisW();
        lVel = locator.GetVel();
        lPos += locator.GetVel() * aTime.GetTimeDiffSeconds(lCurrentLocatorTime);
    }

    lMat.SetTrans(lPos.GetX(), lPos.GetY(), lPos.GetZ());

    lpBuck = mpBucket;
    while (lpBuck != 0)
    {
        u32 lIndex = 0;
        bool lbAllocatedParticle = ParticleInsert(lpBuck, &lMat, lVel, aTime, aSeed, lIndex, lCurrentLocatorTime);
        if (lbAllocatedParticle)
        {
            break;
        }
        lpBuck = lpBuck->GetEmitterNext();
    }

    if (lpBuck == 0)
    {
        // asm 0x82914F6C..0x82914FD0 -- no free slot anywhere: take a fresh bucket and link it on.
        lpBuck = cParticleBucketManager::Instance().AllocateBucket(mpDescriptor->mLodGroup, aTime,
                                                                   mpDescriptor->GetRequiredBucketType());
        if (lpBuck == 0)
        {
            return;
        }
        BucketInsert(lpBuck);
        u32 lIndex = 0;
        lpBuck->SetEmitter(this);
        ParticleInsert(lpBuck, &lMat, lVel, aTime, aSeed, lIndex, lCurrentLocatorTime);
    }

    SpawnSubEmitter(lpBuck, 0, lCurrentLocatorTime);
}

// ================================================================================================
// cParticleEmitter::Generate  @0x82915158      (159 instructions)
//
// Decide how many particles this frame emits, and call Emit for each. Update's only real work.
//
//   if (!IsGenerating(<a COPY of mEmitterSeed>, mUpdateLastTime, arTime))
//       { mFlags &= ~KU_FLAG_EMITTING; mEmissionCount = 0;
//         mNextEmissionTime = arTime / 3; return; }
//   Blend()                                            -- pick the behaviour layer first
//   rate     = seedCopy.Build(mEmissionRateBase, mEmissionRateVariance)
//   interval = 1000 / max(rate, 0.1)                   -- milliseconds between particles
//   if (behaviour & DO_BURST) { emit the whole clamp at once, once; return }
//   if (descriptor & DO_PREFORM && !EMITTING) back-date mNextEmissionTime by the particle life
//   budget = mEmissionCountClamp ? seedCopy.Build(clamp, clampVariance) - mEmissionCount : 256
//   while (budget && now > mNextEmissionTime) { Emit(...); mNextEmissionTime += interval }
//
// ⭐ THE SEED IS USED TWO DIFFERENT WAYS AND THAT IS DELIBERATE. Every draw Generate itself makes
// (IsGenerating's schedule, the rate, the count) goes through a 64-byte COPY of mEmitterSeed on
// the stack, so it does not advance the emitter's stream; but Emit is handed `r25 == this +
// 0x1B0`, the MEMBER seed, so every particle actually born does advance it. Reading the copy as
// the seed throughout would make every particle in a burst identical.
//
// ⚠ THE 0.1 IS A FLOOR, NOT AN EPSILON. flt_820FEC40 == 0.1 and the console computes
// `fsubs f13, rate, 0.1 ; fsel f13, f13, rate, 0.1` -- max(rate, 0.1). An effect authored with
// a zero emission rate therefore emits at 10 Hz, not never and not by dividing by zero.
//
// ⚠ THE TICK/3 IS EVERYWHERE AND IT IS AN INTEGER DIVIDE. mNextEmissionTime is kept in
// MILLISECONDS (3000 ticks/second / 3 == 1000), which is why the interval is 1000/rate and why
// Emit's spawn stamp is `3 * mNextEmissionTime` converted back to ticks.
//
// ⚠ THE LOOP'S ACCUMULATOR IS FLOAT AND ITS BASE IS THE *ORIGINAL* mNextEmissionTime (r26, read
// once at 0x829152EC), so the emission times do not drift by repeated integer truncation:
// each is `(s32)(k * interval) + start`, not `previous + (s32)interval`.
// ================================================================================================
// DWARF ParticleEmitter.cpp:517..:615 (`_compile` locals): lMonitor :520, lSeed :523, lTime :527, lEmitTimeAdd :528, lNewTime :529,
// lTimeStart :530, behaviour :534, lEmitSpeed :536, i / EmissionCount :549 / :550 (burst arm), lBehTime :577, lBail :587 and
// EmissionCount :591 (budget arm). The two emission-flag writes are SetGeneratingFlag (ParticleEmitter.h:124).
void cParticleEmitter::Generate(const cTime& aTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miParticleEmitterGenerate);

    // asm 0x82915188..0x829151AC -- the scratch seed every decision below draws from.
    cParticleRandomSeed lSeed = mEmitterSeed;

    s32 lTime;
    f32 lEmitTimeAdd;
    cTime lNewTime;
    u32 lTimeStart;

    if (IsGenerating(lSeed, mUpdateLastTime, aTime))
    {
        Blend();

        const cParticleBehaviour& behaviour = *mpCurrentBehaviour;

        // asm 0x829151DC..0x82915210: the rate is clamped through rw::math::fpu::Max (fsel) and inverted into milliseconds.
        // 0x820FEC40 (0.1, the floor) and 0x82009E10 (1000.0, milliseconds per second) are .rdata literals Generate loads directly (0x829151FC / 0x8291520C).
        f32 lEmitSpeed = lSeed.Build(behaviour.mEmissionRateBase, behaviour.mEmissionRateVariance);
        lEmitSpeed = rw::math::fpu::Max<float>(lEmitSpeed, dPARTICLE_MIN_EMIT_SPEED);
        lEmitSpeed = 1000.0f / lEmitSpeed;

        if ((behaviour.mFlags & cParticleBehaviour::E_DO_BURST) != 0)
        {
            // asm 0x82915218..0x82915280 -- the whole burst at once, once per activation.
            if ((mFlags & KU_FLAG_EMITTING) == 0)
            {
                u32 EmissionCount = lSeed.Build(static_cast<s32>(behaviour.mEmissionCountClamp),
                                                static_cast<s32>(behaviour.mEmissionCountClampVariance)) - mEmissionCount;
                lNewTime = aTime;
                for (s32 i = static_cast<s32>(EmissionCount); i > 0; --i)
                {
                    Emit(mEmitterSeed, lNewTime, aTime);
                }
                SetGeneratingFlag(1);
            }
            mNextEmissionTime = aTime.GetTimeMilliSeconds();
        }
        else
        {
            // asm 0x82915284..0x829152D8 -- DO_PREFORM: back-date the emission clock by one particle lifetime.
            if ((mpDescriptor->mFlags & cParticleDescriptor::E_FLAG_PREFORM) != 0 &&
                (mFlags & KU_FLAG_EMITTING) == 0)
            {
                // 0x82009E10 = 1000.0f (the same literal Generate divides the rate into, 0x8291520C).
                s32 lBehTime = static_cast<u32>((behaviour.mLifeVariance + behaviour.mLifeBase) * 1000.0f);
                mNextEmissionTime = aTime.GetTimeMilliSeconds() - lBehTime;
            }

            // asm 0x829152DC..0x82915398 -- the emission budget.
            lEmitTimeAdd = 0.0f;
            s32 lBail = dPARTICLE_GENERATE_BAIL;
            lTimeStart = mNextEmissionTime;
            lTime = aTime.GetTimeMilliSeconds();
            if (behaviour.mEmissionCountClamp != 0)
            {
                u32 EmissionCount = lSeed.Build(static_cast<s32>(behaviour.mEmissionCountClamp),
                                                static_cast<s32>(behaviour.mEmissionCountClampVariance)) - mEmissionCount;
                lBail = static_cast<s32>(EmissionCount);
                if (lBail <= 0)
                {
                    return;
                }
            }

            while (lTime > mNextEmissionTime && lBail != 0)
            {
                lNewTime.SetTimeMilliSeconds(mNextEmissionTime);
                Emit(mEmitterSeed, lNewTime, aTime);
                lEmitTimeAdd += lEmitSpeed;
                --lBail;
                mNextEmissionTime = static_cast<u32>(lEmitTimeAdd) + lTimeStart;
            }

            if (lBail == 0)
            {
                mNextEmissionTime = lTime;
            }
            SetGeneratingFlag(1);
        }
    }
    else
    {
        SetGeneratingFlag(0);
        mNextEmissionTime = aTime.GetTimeMilliSeconds();
        mEmissionCount = 0;
    }
}

// =================================================================================================
// THE BUCKET WALK -- cParticleEmitter::SimulateParticlesInBucketGeneral<T> and its three helpers.
//
// This is the bridge between the per-particle simulation (ParticleBuild) and the draw path. The
// render driver hands one kernel a bucket, a run of RenderedParticle slots and a side array; the
// kernel advances every live slot one frame and returns how many are still alive -- which is the
// vertex count cParticleRender::EmitterRender builds its LionBatch from.
//
// X360: @0x829120C0 <MatrixSimulationHelper> (199 instructions), @0x829123E0
// <VectorSimulationHelper> (138), @0x82912610 <LocalSimulationHelper> (209). Everything above the
// helper call is instruction-for-instruction identical in all three -- which is what proves they
// are one template rather than three hand-written loops. The Vector specialisation is the shortest
// only because its helper reads no matrix, so the compiler dead-stripped three of the four arms of
// the locator-transform selector below (it could NOT strip the ParentMatrixCurrentBuild call, an
// opaque one, and the slot it writes into is reused for the seed copy -- which is exactly how the
// dead-store elimination is visible from outside).
// =================================================================================================

// UpdateLocatorVelocity  @ 0x8290D3B8 (DWARF ParticleEmitter.cpp:49, locals lvPosition :55, lvfDeltaTime :56, lScale :66): carry a particle with the
// locator's velocity. The weight is full up to mEmitterStartWeight of the particle's life and falls linearly to nothing at mEmitterEndWeight.
static void UpdateLocatorVelocity(const cParticleBehaviour& lpBhv,
                                  const cParticleDescriptor& emitter_descriptor,
                                  const RenderedParticle& lParticle,
                                  cVector& position)
{
    if ((lpBhv.mFlags & cParticleBehaviour::E_DO_EMITTER_WEIGHTING) != 0 &&
        emitter_descriptor.IsFlagSet(cParticleDescriptor::eDO_DYNAMICPLACE))
    {
        rw::math::vpu::Vector3 lvPosition(__lvx(&position, 0));
        rw::math::vpu::VecFloat lvfDeltaTime = lParticle.mLocatorVel.GetPlus();

        if (lParticle.mvTimeScaleAndLifeScale.GetY() < lpBhv.mEmitterStartWeight)
        {
            lvPosition += lParticle.mLocatorVel.GetVector3() * lvfDeltaTime;
        }
        else if (lParticle.mvTimeScaleAndLifeScale.GetY() < lpBhv.mEmitterEndWeight)
        {
            f32 lScale = 1.0f - (lParticle.mvTimeScaleAndLifeScale.GetY() - lpBhv.mEmitterStartWeight) /
                                    (lpBhv.mEmitterEndWeight - lpBhv.mEmitterStartWeight);
            lvPosition += lParticle.mLocatorVel.GetVector3() * (lvfDeltaTime * rw::math::vpu::VecFloat(lScale));
        }

        __stvx(lvPosition.GetVector(), &position, 0);
    }
}

// -------------------------------------------------------------------------------------------------
// MatrixSimulationHelper::UpdateLocatorVelocity  @ 0x8290DF28  (an EXPORT-SET HOLE -- no
// 0x8290DF28.json; disassembled out of the image with tools/re/ppcdis.py + tools/re/vmx128.py)
// DWARF ParticleEmitter.cpp:1936 (`cVector position`), PS3 lines 1935..1944.
//
//     mpMatrices[out] = apBucket->GetMatrices()[slot];             (four lvx128/stvx128 pairs,
//                                                                   0x8290DF6C..0x8290DF90)
//     cVector position = mpMatrices[out].wa;                       (the ld/std pair @0x8290DFA0)
//     UpdateLocatorVelocity(bhv, des, particle, position);         (bl 0x8290D3B8 @0x8290DFB0)
//     mpMatrices[out].SetTrans(position);                          (vsel with the .rdata vectors
//                                                                   0x820FEBD0 / 0x820FEBE0 @0x8290DFD8)
//     apBucket->GetMatrices()[slot] = mpMatrices[out];             (four more pairs, 0x8290DFF0..)
//
// The write-back to the bucket is real: the blend is cumulative. The locator matrix (the 8th
// argument, r10) is read by nothing in this body.
// -------------------------------------------------------------------------------------------------
inline void MatrixSimulationHelper::UpdateLocatorVelocity(cParticleBucket* lpBucket,
                                                   const cParticleBehaviour& lpBhv,
                                                   const cParticleDescriptor& emitter_descriptor,
                                                   const RenderedParticle& lParticle,
                                                   u32 lNewActiveParticleCount,
                                                   u32 luIteratorIndex,
                                                   const cMatrix& /*lParticleMatrix*/)
{
    mpMatrices[lNewActiveParticleCount] = lpBucket->GetMatrices()[luIteratorIndex];

    cVector position = mpMatrices[lNewActiveParticleCount].wa;
    ::UpdateLocatorVelocity(lpBhv, emitter_descriptor, lParticle, position);
    mpMatrices[lNewActiveParticleCount].SetAxisW(position);

    lpBucket->GetMatrices()[luIteratorIndex] = mpMatrices[lNewActiveParticleCount];
}

// -------------------------------------------------------------------------------------------------
// VectorSimulationHelper::UpdateLocatorVelocity -- ARTIST keeps no copy; it expands into
// SimulateParticlesInBucketGeneral<VectorSimulationHelper> @0x82912580..0x829125B4 with the free
// UpdateLocatorVelocity still an out-of-line `bl 0x8290D3B8` (the same function the Matrix helper
// calls). The same three steps on the bucket's cVector side array:
//     mpVectors[out] = apBucket->GetVectorArray()[slot];     (lvx128 v0, r26, r11 / stvx128 r28)
//     UpdateLocatorVelocity(bhv, des, particle, mpVectors[out]);
//     apBucket->GetVectorArray()[slot] = mpVectors[out];     (stvx128 v0, r26, r11)
// There is no w force here, as the matrix arm's SetTrans has.
// -------------------------------------------------------------------------------------------------
inline void VectorSimulationHelper::UpdateLocatorVelocity(cParticleBucket* lpBucket,
                                                   const cParticleBehaviour& lpBhv,
                                                   const cParticleDescriptor& emitter_descriptor,
                                                   const RenderedParticle& lParticle,
                                                   u32 lNewActiveParticleCount,
                                                   u32 luIteratorIndex,
                                                   const cMatrix& /*lParticleMatrix*/)
{
    mpVectors[lNewActiveParticleCount] = lpBucket->GetVectorArray()[luIteratorIndex];
    ::UpdateLocatorVelocity(lpBhv, emitter_descriptor, lParticle, mpVectors[lNewActiveParticleCount]);
    lpBucket->GetVectorArray()[luIteratorIndex] = mpVectors[lNewActiveParticleCount];
}

// -------------------------------------------------------------------------------------------------
// LocalSimulationHelper::UpdateLocatorVelocity -- inlined by the X360 into
// SimulateParticlesInBucketGeneral<LocalSimulationHelper> @0x829128E4..0x829128FC: a bucket with
// NEITHER side array publishes the emitter's own locator transform (four `stvx128 v126/v125/v124/
// v127` of the rows the prologue parked in v124..v127) and touches neither the bucket nor the
// weighting blend.
// -------------------------------------------------------------------------------------------------
inline void LocalSimulationHelper::UpdateLocatorVelocity(cParticleBucket* /*lpBucket*/,
                                                  const cParticleBehaviour& /*lpBhv*/,
                                                  const cParticleDescriptor& /*emitter_descriptor*/,
                                                  const RenderedParticle& /*lParticle*/,
                                                  u32 lNewActiveParticleCount,
                                                  u32 /*luIteratorIndex*/,
                                                  const cMatrix& lParticleMatrix)
{
    mpMatrices[lNewActiveParticleCount] = lParticleMatrix;
}

// -------------------------------------------------------------------------------------------------
// cParticleEmitter::SimulateParticlesInBucketGeneral<T>
//   @0x829120C0 <Matrix> / @0x829123E0 <Vector> / @0x82912610 <Local>
//   (DWARF ParticleEmitter.cpp:2003; locals :2012 .. :2073; the PS3 statements 2006 .. 2097)
//
// The locator transform every particle is simulated against, four ways (0x829120F8..0x8291223C):
//   1. descriptor flag 0x10 (eDO_DYNAMICPLACE)  -> identity.
//   2. emitter KU_FLAG_SUB_EMITTER (0x8)        -> ParentMatrixCurrentBuild (mDt in f1, r6 skipped).
//   3. descriptor flag 0x100 (eDO_IGNOREROT)    -> identity with the bindings locator's
//      translation: SetTrans(cVector) is the vsel of the .rdata vectors 0x820FEBD0 / 0x820FEBE0.
//   4. otherwise                                -> the bindings locator verbatim (cMatrix::operator=).
// Then the bucket's seed is copied (lIteratorSeed), the two lanes of the build data are
// refreshed (X := mDt, Y := the time in seconds), and each active slot advances the seed copy
// one step, takes BuildSeed's copy of it offset by the particle's birth time, builds the
// particle and publishes it through the helper (alive), retires the slot (dead) or does
// nothing (not born yet). A bucket left empty goes back to the pool.
// -------------------------------------------------------------------------------------------------
template <class T>
u32 cParticleEmitter::SimulateParticlesInBucketGeneral(T lHelper,
                                                       RenderedParticle* laSimulatedParticles,
                                                       cParticleBucket* lpBucket,
                                                       const cTime& aTime,
                                                       const cTime& lCurrentLocatorTime,
                                                       const cMatrix& lBindingsLocatorMat)
{
    if (lpBucket->IsEmpty())
    {
        return 0;
    }

    cMatrix lParticleMatrix;

    if (mpDescriptor->IsFlagSet(cParticleDescriptor::eDO_DYNAMICPLACE))
    {
        lParticleMatrix.BuildIdentity();
    }
    else if ((mFlags & KU_FLAG_SUB_EMITTER) != 0)
    {
        ParentMatrixCurrentBuild(lParticleMatrix, aTime, mDt, lCurrentLocatorTime);
    }
    else if (mpDescriptor->IsFlagSet(cParticleDescriptor::eDO_IGNOREROT))
    {
        lParticleMatrix.BuildIdentity();
        lParticleMatrix.SetTrans(lBindingsLocatorMat.GetAxisW());
    }
    else
    {
        lParticleMatrix = lBindingsLocatorMat;
    }

    cParticleRandomSeed lIteratorSeed = lpBucket->GetRandomSeed();

    u32 lNewActiveParticleCount = 0;

    const cParticleDescriptor& lEmitterDescriptor = *mpDescriptor;
    const cParticleBehaviour& lBehaviour = *mpCurrentBehaviour;
    const ParticleBuildData& lPBData = mPrecalculatedParticleBuildData;

    // asm 0x82912284..0x829122D4: lane 0 := mDt (`lvlx` of mDt + `vrlimi128`), lane 1 := the
    // time in seconds (`fcfid` + `frsp` + `* flt_82F369A8`).
    rw::math::vpu::VecFloat lvfCurrentTime(aTime.GetTimeSeconds());
    rw::math::vpu::VecFloat lvfDeltaTime(mDt);
    mPrecalculatedParticleBuildData.mvDeltaTimeAndCurrentTime.SetX(lvfDeltaTime);
    mPrecalculatedParticleBuildData.mvDeltaTimeAndCurrentTime.SetY(lvfCurrentTime);

    for (u32 luParticleIndex = 0; luParticleIndex < cParticleBucket::KU_MAX_PARTICLES; ++luParticleIndex)
    {
        if (!lpBucket->IsParticleActive(luParticleIndex))
        {
            continue;
        }

        lIteratorSeed.Update();

        sParticleNucleus& lParticleNucleus = lpBucket->GetNucleus(luParticleIndex);
        RenderedParticle& lParticle = laSimulatedParticles[lNewActiveParticleCount];

        cParticleRandomSeed lSeed = BuildSeed(lParticleNucleus, lIteratorSeed);

        const EParticleBuildResult leParticleStatus =
            ParticleBuild(lParticle, lSeed, lParticleNucleus, lEmitterDescriptor, lBehaviour, lPBData);

        if (leParticleStatus == eParticleBuildResultAlive)
        {
            lHelper.UpdateLocatorVelocity(lpBucket,
                                          lBehaviour,
                                          lEmitterDescriptor,
                                          lParticle,
                                          lNewActiveParticleCount,
                                          luParticleIndex,
                                          lParticleMatrix);
            ++lNewActiveParticleCount;
        }
        else if (leParticleStatus == eParticleBuildResultDead)
        {
            lpBucket->RetireParticle(luParticleIndex);
        }
    }

    if (lpBucket->IsEmpty())
    {
        cParticleBucketManager::Instance().Free(lpBucket);
    }

    return lNewActiveParticleCount;
}


// ParticleEmitter.cpp:2105 / :2119 / :2133 (DWARF): the three public bucket simulators. Locals lMonitor (:2108 / :2122 / :2136)
// and lHelper (:2111 / :2125 / :2139). ARTIST expands each into its two callers (EmitterRender 0x82913A10 / 0x82913AE8 / 0x82913BAC,
// EmitterCubeRender 0x82913DE8 / 0x82913E24 / 0x82913E54): StartMonitor, the kernel call, StopMonitor.
u32 cParticleEmitter::SimulateMatrixParticlesInBucket(RenderedParticle* laSimulatedParticles,
                                                      cMatrix* laMatrices,
                                                      cParticleBucket* lpBucket,
                                                      const cTime& aTime,
                                                      const cTime& lCurrentLocatorTime,
                                                      const cMatrix& lBindingsLocatorMat)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miSimulateMatrixParticles);
    MatrixSimulationHelper lHelper(laMatrices);
    return SimulateParticlesInBucketGeneral(lHelper, laSimulatedParticles, lpBucket, aTime,
                                            lCurrentLocatorTime, lBindingsLocatorMat);
}

u32 cParticleEmitter::SimulateVectorParticlesInBucket(RenderedParticle* laSimulatedParticles,
                                                      cVector* laVectors,
                                                      cParticleBucket* lpBucket,
                                                      const cTime& aTime,
                                                      const cTime& lCurrentLocatorTime,
                                                      const cMatrix& lBindingsLocatorMat)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miSimulateVectorParticles);
    VectorSimulationHelper lHelper(laVectors);
    return SimulateParticlesInBucketGeneral(lHelper, laSimulatedParticles, lpBucket, aTime,
                                            lCurrentLocatorTime, lBindingsLocatorMat);
}

u32 cParticleEmitter::SimulateLocalParticlesInBucket(RenderedParticle* laSimulatedParticles,
                                                     cMatrix* laMatrices,
                                                     cParticleBucket* lpBucket,
                                                     const cTime& aTime,
                                                     const cTime& lCurrentLocatorTime,
                                                     const cMatrix& lBindingsLocatorMat)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miSimulateLocalParticles);
    LocalSimulationHelper lHelper(laMatrices);
    return SimulateParticlesInBucketGeneral(lHelper, laSimulatedParticles, lpBucket, aTime,
                                            lCurrentLocatorTime, lBindingsLocatorMat);
}
// Emit the three native helper variants here (ARTIST 0x829120C0 / 0x829123E0 / 0x82912610).
template u32 cParticleEmitter::SimulateParticlesInBucketGeneral<MatrixSimulationHelper>(
    MatrixSimulationHelper, RenderedParticle*, cParticleBucket*, const cTime&, const cTime&,
    const cMatrix&);
template u32 cParticleEmitter::SimulateParticlesInBucketGeneral<VectorSimulationHelper>(
    VectorSimulationHelper, RenderedParticle*, cParticleBucket*, const cTime&, const cTime&,
    const cMatrix&);
template u32 cParticleEmitter::SimulateParticlesInBucketGeneral<LocalSimulationHelper>(
    LocalSimulationHelper, RenderedParticle*, cParticleBucket*, const cTime&, const cTime&,
    const cMatrix&);
