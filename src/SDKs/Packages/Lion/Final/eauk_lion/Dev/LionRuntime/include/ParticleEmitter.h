#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.h
//
// cParticleEmitter -- a live Lion (eauk_lion) particle emitter instance: the runtime state
// for one playing effect (parent transform, simulation seeds, timing) plus the descriptor /
// bucket / behaviour pointers that drive it.
//
// ⭐⭐ THE LAYOUT IS NOW NAMED, AND IT WAS CONFIRMED OFFSET-FOR-OFFSET BY THE ASM. It used to
// be `u8 maReserved0[0x1F8]; cParticleDescriptor* mpDescriptor;` -- one named member and 504
// opaque bytes. burnout.wiki's "Particle Description" page carries the full cParticleEmitter
// table, and the wiki is name/type authority but NEVER offset authority -- so it was checked
// against cParticleEmitter::Init @0x82913228, which writes NINETEEN distinct fields by offset.
// Every single one lands on a named wiki member:
//
//    Init writes            wiki member                        Init writes         wiki member
//    *this      = 0     ->  mBucketsUsed        @0x000        *(this+416) = 0  -> mUpdateLastTime @0x1A0
//    *(this+96) = 0.0f  ->  mForce.x            @0x060        *(this+420) = 0  -> mNextEmissionTime@0x1A4
//    *(this+100)= 0.0f  ->  mForce.y            @0x064        *(this+424) = 0.0-> m_age           @0x1A8
//    *(this+104)= 0.0f  ->  mForce.z            @0x068        RandomSeed::Init(this+432)
//    *(this+108)= 0.0f  ->  mForce.w            @0x06C                          -> mEmitterSeed   @0x1B0
//    *(this+400)= 0     ->  mParentIndex        @0x190        *(this+496) = 0  -> mFlags          @0x1F0
//    *(this+404)= 0     ->  mpParentEmitter     @0x194        *(this+500) = 0  -> mEmissionCount  @0x1F4
//    *(this+412)= 0     ->  mLastTime           @0x19C        *(this+504) = d  -> mpDescriptor    @0x1F8
//    *(this+508)= 0     ->  mpBindings          @0x1FC        *(this+512) = 0  -> mpBucket        @0x200
//    *(this+516)= 0     ->  mpNext              @0x204        *(this+520) = 0  -> mPhysicsHandle  @0x208
//    *(this+524)= 0     ->  mpCurrentBehaviour  @0x20C        *(this+528) = 0  -> mpTempBehaviour @0x210
//    *(this+532)= 100.1253f -> mBlendLast       @0x214
//
// and the record's total 0x2D0 is exactly the stride cParticleEmitterManager::AppInit
// @0x82913470 allocates and indexes with (`mulli r10, r10, 0x2D0`). A table that agrees with
// the asm on nineteen offsets and on sizeof is not a guess.
//
// ⭐⭐ NOTHING IN THIS RECORD IS A RESERVED SPAN ANY MORE (2026-09-03). Three members used to
// be `u8 maXxx[N]` because their types lived in ParticleBucket.h, whose HONEST-PLACEHOLDER
// `struct cMatrix` collided with ParticleRender.h's `typedef rw::math::vpu::Matrix44 cMatrix`
// -- and this header is reached from LionFX.cpp, which needs both. That collision is retired:
// cMatrix has ONE home (eauk_common/Maths/Matrix.h) and sParticleNucleus has ONE home
// (sParticle.h), so the three are now declared as what they are --
//   cMatrix                  mParentBaseMatrix             (was maParentBaseMatrix[0x40])
//   sParticleNucleus         mParentEmitterNucleus         (was maParentEmitterNucleus[0xE0])
//   ParticleBuildData        mPrecalculatedParticleBuildData (was maPrecalculated...[0xB0])
// and this header includes ParticleBucket.h for the bucket type the simulation walks.
//
// ⭐ ParticleBuildData IS THE DWARF'S OWN NESTED STRUCT (ParticleEmitter.h:277) and its size
// closes the record independently: eleven members, every one a 16-byte VMX lane register
// (Vector4 / Vector2 / Vector3 / Vector3Plus / VecFloat are all one register on PPC), so
// 11 * 16 == 176 == 0xB0 -- exactly the span it replaces, and 0x220 + 0xB0 == 0x2D0, the
// stride cParticleEmitterManager::AppInit @0x82913470 allocates with (`mulli r10,r10,0x2D0`).
//
// X360 pointers are 32-bit; on the host they widen, so the console offsets above are NOT host
// layout facts. Members are pinned BY NAME and SEQUENCE.
// ============================================================================

#include "types.hpp"

#include <cstddef>
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/Vector.h"   // cVector (mParentVel / mForce)
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/Matrix.h"   // cMatrix (mParentBaseMatrix)
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRandomSeed.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/sParticle.h"      // sParticleNucleus
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBucket.h"  // cParticleBucket
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/ext-include/GameStructs/cTime.h"

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBindings.h"
#include "rw/math/vpu/types.h"   // the lane-register spellings ParticleBuildData's DWARF uses

class  cParticleDescriptor;
struct cParticleBehaviour;
// RenderedParticle.h (sibling home). Reference-only here -- ParticleBuild's output record --
// so a forward declaration is enough and the full layout is not dragged into every includer.
struct RenderedParticle;
class  cParticleRender;   // ParticleRender.h -- the only caller of the private kernel below

// =================================================================================================
// THE THREE SIMULATION HELPERS (DWARF ParticleEmitter.cpp:782 / :914 / :1048 name the template
// parameter `T lHelper` on cParticleEmitter::SimulateParticlesInBucketGeneral<T>).
//
// ⚠ lHelper IS NOT AN EMPTY TAG TYPE. Each of the three carries ONE pointer -- the caller's
// per-emitted-particle side array -- and the console passes it BY VALUE in a single GPR:
// SimulateParticlesInBucketGeneral<MatrixSimulationHelper> @0x829120C0 opens with
// `stw r4, 0x190+arg_1C(r1)` and later hands `addi r3, r1, 0x190+arg_1C` to
// MatrixSimulationHelper::UpdateLocatorVelocity as its `this`. Reading it as an empty class --
// which is what the mangled name suggests -- puts every later argument one register out.
//
// cParticleRender::EmitterRender @0x82913928 is what constructs them, from its own stack arrays:
//   Matrix helper  <- `&laMatrices[n]`  (64-byte cMatrix stride, `slwi r9, r31, 6`)
//   Vector helper  <- `&laVectors[n]`   (16-byte cVector stride, `slwi r9, r31, 4`)
//   Local  helper  <- `&laMatrices[n]`  (64-byte stride again, its own array)
// against `&laParticles[n]` at 112 == sizeof(RenderedParticle) for the particle run itself.
//
// WHAT EACH ONE PUBLISHES per particle that ParticleBuild kept alive:
//   Matrix : copy bucket->GetMatrices()[slot] out, run the emitter-weighting blend on its
//            TRANSLATION row, write the result back to BOTH the helper's slot and the bucket's.
//            (@0x8290DF28, out of line -- the only one the console did not inline.)
//   Vector : the same three steps on bucket->GetVectorArray()[slot], the vector being the whole
//            record rather than a matrix row (inlined at 0x82912580..0x829125B4).
//   Local  : no bucket side array at all -- publish the emitter's own locator transform, the same
//            64 bytes for every particle (inlined at 0x829128E4..0x829128F8, the four
//            `stvx128 v126/v125/v124/v127` the prologue parked in v124..v127).
// =================================================================================================
class MatrixSimulationHelper
{
public:
    explicit MatrixSimulationHelper(cMatrix* apMatrices) : mpMatrices(apMatrices) {}

    // X360 @0x8290DF28 (an export-set hole -- disassembled out of the image).
    void UpdateLocatorVelocity(cParticleBucket* lpBucket,
                               const cParticleBehaviour& lpBhv,
                               const cParticleDescriptor& emitter_descriptor,
                               const RenderedParticle& lParticle,
                               u32 lNewActiveParticleCount,
                               u32 luIteratorIndex,
                               const cMatrix& lParticleMatrix);

private:
    cMatrix* mpMatrices;
};

class VectorSimulationHelper
{
public:
    explicit VectorSimulationHelper(cVector* apVectors) : mpVectors(apVectors) {}

    // Inlined by the X360 into SimulateParticlesInBucketGeneral<VectorSimulationHelper>
    // @0x829123E0 (0x82912580..0x829125B4); re-outlined here per the project's
    // inlining-reversal rule, which is also what makes the three specialisations one template.
    void UpdateLocatorVelocity(cParticleBucket* lpBucket,
                               const cParticleBehaviour& lpBhv,
                               const cParticleDescriptor& emitter_descriptor,
                               const RenderedParticle& lParticle,
                               u32 lNewActiveParticleCount,
                               u32 luIteratorIndex,
                               const cMatrix& lParticleMatrix);

private:
    cVector* mpVectors;
};

class LocalSimulationHelper
{
public:
    explicit LocalSimulationHelper(cMatrix* apMatrices) : mpMatrices(apMatrices) {}

    // Inlined by the X360 into SimulateParticlesInBucketGeneral<LocalSimulationHelper>
    // @0x82912610 (0x829128E4..0x829128FC).
    void UpdateLocatorVelocity(cParticleBucket* lpBucket,
                               const cParticleBehaviour& lpBhv,
                               const cParticleDescriptor& emitter_descriptor,
                               const RenderedParticle& lParticle,
                               u32 lNewActiveParticleCount,
                               u32 luIteratorIndex,
                               const cMatrix& lParticleMatrix);

private:
    cMatrix* mpMatrices;
};

class cParticleEmitter
{
    // The emitter MANAGER owns the free/used lists and does the surgery on them, reading and
    // writing mpNext / mpBindings / mpDescriptor directly (`lwz r11, 0x1FC(r31)` and
    // `lwz r29, 0x204(r31)` all through cParticleEmitterManager::UnRegister @0x829146D0). It
    // is a friend rather than a set of accessors the DWARF does not declare -- exactly the
    // arrangement cParticleBucket already has with cParticleBucketManager in this tree.
    friend struct cParticleEmitterManager;

    // The RENDER driver is the only caller of the private SimulateParticlesInBucketGeneral<>
    // kernel below -- cParticleRender::EmitterRender @0x82913928 and ::EmitterCubeRender
    // @0x82913C80 are its two call sites and there is no other. The mangled X360 names carry
    // the `AAA` (private __fastcall) access code, so the console really did keep it private
    // and grant this friendship rather than making the kernel public.
    friend class cParticleRender;

public:
    // ParticleEmitter.h:266 (DWARF) -- what one call to ParticleBuild concluded about a
    // particle. cParticleEmitter::ParticleBuild returns it and the Simulate* family switches
    // on it to keep, skip or retire a slot.
    enum EParticleBuildResult
    {
        eParticleBuildResultNotBornYet = 0,
        eParticleBuildResultAlive      = 1,
        eParticleBuildResultDead       = 2,
    };

    // ParticleEmitter.h:277 (DWARF) -- the per-emitter constants PrecalculateParticleBuildData
    // @0x8290E018 works out ONCE per behaviour change, so that ParticleBuild does not redo
    // them per particle per frame. Every member is one 16-byte VMX lane register; the DWARF's
    // Vector2 / Vector3 / Vector3Plus / Vector4 / VecFloat spellings say how many of the four
    // lanes carry meaning, not how wide the slot is (see the banner's size proof).
    struct ParticleBuildData
    {
        rw::math::vpu::Vector4     mvDeltaTimeAndCurrentTime;              // :278
        rw::math::vpu::Vector2     mvAlphaFadeInAndFadeOut;                // :281
        rw::math::vpu::Vector3     mvScaleAndProportionalScaleYXAndZX;     // :282
        rw::math::vpu::Vector2     mvOrientStepAndDragFrameRateConstants;  // :283
        rw::math::vpu::Vector3     mvDragFactorsVelRotScale;               // :284
        rw::math::vpu::Vector3Plus mvRGBADiff;                             // :287
        rw::math::vpu::Vector3Plus mvRGBA0;                                // :288
        rw::math::vpu::Vector3Plus mvRGBAVar;                              // :289
        rw::math::vpu::Vector3Plus mvRGBABase;                             // :290
        rw::math::vpu::VecFloat    mvfFrameCount;                          // :293
        rw::math::vpu::VecFloat    mvfOneOverFrameCount;                   // :294
    };

    // The descriptor this emitter is playing (console +0x1F8). LionParticleRender::Render
    // switches on its render mode to pick the draw shape.
    const cParticleDescriptor* GetDescriptor() const { return mpDescriptor; }

    // The behaviour layer currently selected on this emitter (console +0x20C). Named by the
    // DecFIGS DWARF (cParticleEmitter::GetCurrentBehaviour, called by all three
    // BrnGraphics::LionBlendRenderer draw halves), and attested by their asm: RenderSprites
    // @0x8228266C `lwz r11, 0x20C(r31)` then `lvx128 v0, r11, 0xF0` reads mPivotPoint off the
    // result, and RenderTilts @0x82283018 reads mFlags (+0x2C4) and the four EndOn* floats
    // (+0x468..+0x474) off the same pointer.
    const cParticleBehaviour* GetCurrentBehaviour() const { return mpCurrentBehaviour; }

    // DecFIGS ParticleEmitter.h:248 / :251 / :254 -- the three public bucket simulators the render drivers call.
    // Each is a PerfMonCpuHelper (DWARF ParticleEmitter.cpp:2108 / :2122 / :2136) around its
    // SimulateParticlesInBucketGeneral<> kernel (below); ARTIST keeps no out-of-line copy of any of them: EmitterRender
    // (0x829139E0..0x82913BB8) and EmitterCubeRender (0x82913DC0..0x82913E60) expand all three with the monitor's
    // StartMonitor / StopMonitor around the kernel call.
    u32 SimulateMatrixParticlesInBucket(RenderedParticle* laSimulatedParticles,
                                        cMatrix* laMatrices,
                                        cParticleBucket* lpBucket,
                                        const cTime& aTime,
                                        const cTime& lCurrentLocatorTime,
                                        const cMatrix& lBindingsLocatorMat);
    u32 SimulateVectorParticlesInBucket(RenderedParticle* laSimulatedParticles,
                                        cVector* laVectors,
                                        cParticleBucket* lpBucket,
                                        const cTime& aTime,
                                        const cTime& lCurrentLocatorTime,
                                        const cMatrix& lBindingsLocatorMat);
    u32 SimulateLocalParticlesInBucket(RenderedParticle* laSimulatedParticles,
                                       cMatrix* laMatrices,
                                       cParticleBucket* lpBucket,
                                       const cTime& aTime,
                                       const cTime& lCurrentLocatorTime,
                                       const cMatrix& lBindingsLocatorMat);

    // Bind arBindings onto this emitter: store the binding pointer and back-link the
    // binding's emitter (cLionBindings::SetEmitter). ARTIST inlines both stores in
    // cLionParticleEffectManager::BindingsAttach at 0x82914580.
    void Bind(cLionBindings& arBindings)
    {
        mpBindings = &arBindings;
        arBindings.SetEmitter(this);
    }

    // Detach apBucket from this emitter's bucket list. Called by
    // cParticleBucketManager::Free as it recycles a bucket back to the pool. Bodied in
    // ParticleEmitter.cpp.
    void BucketRemove(cParticleBucket* apBucket);

    // Bring the emitter to its initial state for apDescriptor (nullptr while pooling).
    // X360 @0x82913228. RECONSTRUCTED (ParticleEmitter.cpp) -- it runs during
    // cParticleEmitterManager::AppInit, i.e. during cLionFX::Init, on every boot.
    void Init(cParticleDescriptor* apDescriptor);

    // Release the emitter's buckets/behaviours back to their pools, then Init(nullptr).
    // X360 @0x82913330. RECONSTRUCTED (ParticleEmitter.cpp).
    void DeInit();

    // Choose the behaviour layer this emitter is playing: the effect's SCALER binding gives a
    // position along the descriptor's behaviour stack, and a fractional position interpolates
    // the two layers it falls between into mpTempBehaviour. X360 @0x8290F730.
    // RECONSTRUCTED (ParticleEmitter.cpp).
    void Blend();

    // Advance one frame; returns non-zero while still alive (0 -> manager unregisters it).
    // The head of the Lion SIMULATION core (Generate / Emit / ParticleBuild /
    // InitialiseParticle / Blend). Bodied in ParticleEmitter.cpp.
    u32 Update(const cTime& arTime);

    // ParticleEmitter.h:284 / ParticleEmitter.cpp:1414 (DWARF) -- ADVANCE ONE PARTICLE ONE
    // FRAME and fill its render record. X360 @0x82910118, 1,142 instructions: the largest body
    // in the Lion runtime and the whole of its per-particle simulation.
    // RECONSTRUCTED (ParticleEmitter.cpp).
    //
    // Its four callers are cParticleEmitter::Update @0x829153D8 (the sub-emitter arm, which
    // re-derives the PARENT particle so a child can follow it), ParentMatrixCurrentBuild
    // @0x829113E8, and the three SimulateParticlesInBucketGeneral<> kernels -- i.e. this is
    // what every live particle in the game goes through once per frame.
    //
    // The parameter NAMES are the DWARF's own; the DWARF's .cpp dump prints an extra `const` on
    // every reference including the four this function writes through, so the const-ness here
    // is the asm's (arRenderedParticle, arSeed and arSimulatedParticle are all written).
    EParticleBuildResult ParticleBuild(RenderedParticle& arRenderedParticle,
                                       cParticleRandomSeed& arSeed,
                                       sParticleNucleus& arSimulatedParticle,
                                       const cParticleDescriptor& arDes,
                                       const cParticleBehaviour& arBhv,
                                       const ParticleBuildData& arParticleBuildData);

    // mFlags bit 0 -- "this emitter is active". cParticleEmitter::IsGenerating @0x8290D564
    // masks it with `clrlwi r10, r10, 31`, and SetActiveFlag(1) is its writer.
    static const u32 KU_FLAG_ACTIVE = 0x1;

    // mFlags bit 3 -- "this emitter follows a PARENT PARTICLE, not the effect's locator".
    // cParticleEmitter::SubEmitterInit @0x82911328 is its only writer (`ori r8, r11, 8`), and
    // cParticleEmitter::Update @0x829153D8 is the reader that matters: `*(this + 496) & 8`
    // selects the branch that builds the spawn transform out of mParentEmitterNucleus /
    // mParentBaseMatrix instead of calling cParticleLocator::GetMat.
    static const u32 KU_FLAG_SUB_EMITTER = 0x8;

    // mFlags bit 1 -- "do not step this emitter". cParticleEmitter::Update @0x829153D8 tests it
    // FIRST (`rlwinm r9, r9, 0,30,30` @0x82915414) and, when it is set, stamps mUpdateLastTime
    // and returns 1 without touching the locator, the sub-emitter arm or Generate. DERIVED
    // NAME: neither the DWARF nor the Lion token table names an emitter flag word, so this is
    // this project's name for what the guarded branch does -- same convention as
    // cParticleLocator::Flags.
    static const u32 KU_FLAG_FROZEN = 0x2;

    // mFlags bit 2 -- "this emitter has already emitted its burst / is mid-emission".
    // cParticleEmitter::Generate @0x82915158 sets it after a DO_BURST emission and after it
    // runs out of emission budget, and tests it to avoid re-bursting; cParticleEmitter::Update
    // CLEARS it (`rlwinm r11, r11, 0,30,28` @0x829156D0 -- a wrapped mask that keeps every bit
    // but this one) on the frame the emitter goes inactive. DERIVED NAME, as above.
    static const u32 KU_FLAG_EMITTING = 0x4;

    // ParticleEmitter.h:230 -- register one sub-emitter per CHILD descriptor of this emitter's
    // descriptor, each following the particle in apBucket's slot auSlot, and bind every one of
    // them to this emitter's own bindings. X360 @0x82914640. RECONSTRUCTED (ParticleEmitter.cpp).
    void SpawnSubEmitter(cParticleBucket* apBucket, u32 auSlot, const cTime& arTime);

    // ParticleEmitter.h:245 -- make this emitter a sub-emitter of the particle in apBucket's
    // slot auSlot: raise KU_FLAG_SUB_EMITTER, inherit the bucket's random seed and the
    // particle's nucleus, decorrelate the seed by the particle's birth time in ticks, and take
    // the particle's world transform as this emitter's base. X360 @0x829112F0 (an EXPORT-SET
    // HOLE). RECONSTRUCTED (ParticleEmitter.cpp).
    void SubEmitterInit(cParticleBucket* apBucket, u32 auSlot, const cTime& arTime);

    // DWARF :100. Clear the "active" bit, then set it from auFlag: PS3 lines :102 and :103 (0xD42CD8, `clrrwi ; ori`).
    void SetActiveFlag(u32 auFlag)
    {
        mFlags &= ~KU_FLAG_ACTIVE;
        mFlags |= auFlag;
    }
    u32  GetActiveFlag() const                    { return mFlags & KU_FLAG_ACTIVE; }       // h:95
    u32  GetGeneratingFlag() const                { return mFlags & KU_FLAG_EMITTING; }     // h:119
    u32  GetSubEmitterFlag() const                { return mFlags & KU_FLAG_SUB_EMITTER; }  // h:131
    u32  GetParticleCount() const;                                                          // h:173

    // DWARF ParticleEmitter.h:124. Raise or clear the "emitting" bit (KU_FLAG_EMITTING). Generate calls it with 1 after a burst or a
    // budget pass (ARTIST `ori r11, r11, 4` at 0x82915274 / 0x82915390) and with 0 when the emitter stops generating (0x829153A4).
    void SetGeneratingFlag(u32 auFlag)
    {
        if (auFlag != 0)
        {
            mFlags |= KU_FLAG_EMITTING;
        }
        else
        {
            mFlags &= ~KU_FLAG_EMITTING;
        }
    }

    // Decide whether this frame emits and how many particles, then call Emit for each. X360
    // @0x82915158 (159 instructions). cParticleEmitter::Update is its only caller.
    // RECONSTRUCTED (ParticleEmitter.cpp).
    void Generate(const cTime& arTime);

    // Emit ONE particle at arSpawnTime: build its spawn transform (from the parent particle for
    // a sub-emitter, else from the locator), find or allocate a bucket, initialise the particle
    // and spawn any child emitters that follow it. X360 @0x82914D38 (173 instructions).
    // Generate is its only caller. RECONSTRUCTED (ParticleEmitter.cpp).
    void Emit(cParticleRandomSeed& arSeed, const cTime& arSpawnTime, const cTime& arTime);

    // DWARF ParticleEmitter.h:52. Link apBucket on as the head of this emitter's bucket list. Emit is its only
    // caller (ARTIST keeps no out-of-line copy).
    void BucketInsert(cParticleBucket* pBucket);

    // Produce the world transform of the PARENT PARTICLE this sub-emitter follows, by
    // re-simulating it and building an orthonormal basis from its motion. X360 @0x829113E8
    // (175 instructions). RECONSTRUCTED (ParticleEmitter.cpp).
    //
    // ⚠ THE FOURTH PARAMETER IS READ BY NOTHING in the console body, and the third is an f32
    // that consumes the r6 GPR slot -- which is why cParticleEmitter::Emit @0x82914D70 sets r4,
    // r7 and f1 but never r6. Both are stated rather than dropped.
    void ParentMatrixCurrentBuild(cMatrix& arOutMatrix,
                                  const cTime& arTime,
                                  f32 afDeltaTime,
                                  const cTime& arCurrentTime);

    // ParticleEmitter.h:186 -- should this emitter emit anything in the window
    // [arStartTime, arEndTime]? X360 @0x8290D538. RECONSTRUCTED (ParticleEmitter.cpp).
    bool IsGenerating(cParticleRandomSeed& arSeed,
                      const cTime& arStartTime,
                      const cTime& arEndTime);

    // ParticleEmitter.h:65 -- the emitter's binding block (locator / scaler / trigger).
    // cParticleBucket::GetpMatrix @0x8290F28C reaches it with `lwz r11, 0x1FC(r30)` and the
    // X360 build reads the field directly, so this is inline by construction.
    const cLionBindings& GetBindings() const      { return *mpBindings; }

    // Manager free/used list link (console +0x204).
    void SetNext(cParticleEmitter* apNext)        { mpNext = apNext; }
    cParticleEmitter*& GetNextEmitter()           { return mpNext; }

    // DWARF ParticleRender.cpp:482 names cParticleRender::EmitterRender's local
    // `cParticleBucket* lpBucket` as the result of cParticleEmitter::GetBucket(); the X360
    // reads the field directly (`lwz r27, 0x200(r29)` @0x8291398C), so it is inline by
    // construction. This is the head of the emitter's bucket LIST -- EmitterRender walks it
    // with cParticleBucket::GetEmitterNext().
    cParticleBucket* GetBucket() const            { return mpBucket; }

    // mFlags bit 0 (KU_FLAG_ACTIVE). cParticleRender::Render @0x829148AC tests it with
    // `lwz r11, 0x1F0(r30) ; clrlwi r11, r11, 31` before considering an emitter for drawing.
    bool IsActive() const                         { return (mFlags & KU_FLAG_ACTIVE) != 0; }

private:
    // =============================================================================================
    // ParticleEmitter.cpp:782 / :914 / :1048 (DWARF) -- ADVANCE ONE BUCKET ONE FRAME and publish
    // the particles that are still alive into the caller's render arrays. This is the bridge
    // between the emitter's per-particle simulation (ParticleBuild) and the draw path: the render
    // driver hands it a run of RenderedParticle slots plus a side array, and it returns HOW MANY
    // it filled -- the vertex count the batch is built from.
    //
    // X360: @0x829120C0 <MatrixSimulationHelper> (199), @0x829123E0 <VectorSimulationHelper>
    // (138), @0x82912610 <LocalSimulationHelper> (209). The three differ ONLY in the helper's
    // UpdateLocatorVelocity, which is why they are one template; everything above that call is
    // instruction-for-instruction the same in all three.
    //
    // ⚠ THE HELPER IS THE FIRST PARAMETER AND IS PASSED BY VALUE -- see the note on the three
    // helper classes above. The DWARF's declared order is
    //   (T lHelper, RenderedParticle* laSimulatedParticles, cParticleBucket* lpBucket,
    //    const cTime& aTime, const cTime& lCurrentLocatorTime, const cMatrix& lBindingsLocatorMat)
    // and the asm's register order r3=this r4=helper r5=particles r6=bucket r7=aTime
    // r8=lCurrentLocatorTime r9=lBindingsLocatorMat matches it exactly.
    // =============================================================================================
    template <class T>
    u32 SimulateParticlesInBucketGeneral(T lHelper,
                                         RenderedParticle* laSimulatedParticles,
                                         cParticleBucket* lpBucket,
                                         const cTime& aTime,
                                         const cTime& lCurrentLocatorTime,
                                         const cMatrix& lBindingsLocatorMat);

    // ParticleEmitter.h:299 (DWARF) -- work out, ONCE per behaviour change, the per-emitter
    // constants ParticleBuild would otherwise redo per particle per frame. X360 @0x8290E018.
    // RECONSTRUCTED (ParticleEmitter.cpp).
    void PrecalculateParticleBuildData();

    // ParticleEmitter.h:303 -- reserve the next free slot in apBucket and initialise the
    // particle that lands in it; false when the bucket is full or the allocator refuses.
    // X360 @0x829133C8. RECONSTRUCTED (ParticleEmitter.cpp) -- InitialiseParticle's only
    // caller.
    bool ParticleInsert(cParticleBucket* apBucket,
                        cMatrix* apMatrix,
                        const cVector& arVector,
                        const cTime& arTime,
                        cParticleRandomSeed& arSeed,
                        u32 auSlot,
                        const cTime& arCurrentLocatorTime);

    // ParticleEmitter.h:306 -- fill one freshly allocated particle from the current
    // behaviour's base/variance pairs, the emitter's material and the spawn transform.
    // X360 @0x829116A8. RECONSTRUCTED (ParticleEmitter.cpp).
    //
    // The parameter NAMES are the DecFIGS DWARF's own (ParticleEmitter.cpp:1300):
    // lParticleNucleus, lpParticleVector, lpParticleMatrix, locator, velocity, aSeed, aTime,
    // lCurrentLocatorTime. The const-ness is the HEADER dump's (ParticleEmitter.h:306) --
    // the .cpp dump prints an extra `const` on every reference, including the two this
    // function writes through.
    void InitialiseParticle(sParticleNucleus& arParticleNucleus,
                            cVector* apParticleVector,
                            cMatrix* apParticleMatrix,
                            const cMatrix& arLocator,
                            const cVector& arVelocity,
                            cParticleRandomSeed& arSeed,
                            const cTime& arTime,
                            const cTime& arCurrentLocatorTime);

    // ---- members (burnout.wiki cParticleEmitter, every offset below re-checked against
    //      cParticleEmitter::Init @0x82913228 / AppInit @0x82913470 -- see the banner) ----
    u32                  mBucketsUsed;              // 0x000
    u8                   maPad004[0x0C];            // 0x004  (wiki: explicit padding)
    cMatrix              mParentBaseMatrix;         // 0x010  DWARF ParticleEmitter.h:334
    cVector              mParentVel;                // 0x050
    cVector              mForce;                    // 0x060
    sParticleNucleus     mParentEmitterNucleus;     // 0x070  DWARF ParticleEmitter.h:337
    cParticleRandomSeed  mParentRandomSeed;         // 0x150  (console span 0x40)
    u32                  mParentIndex;              // 0x190
    cParticleEmitter*    mpParentEmitter;           // 0x194
    cTime                mParentTime;               // 0x198  DWARF ParticleEmitter.h:341
    cTime                mLastTime;                 // 0x19C  DWARF ParticleEmitter.h:342
    cTime                mUpdateLastTime;           // 0x1A0  DWARF ParticleEmitter.h:343
    s32                  mNextEmissionTime;         // 0x1A4
    f32                  m_age;                     // 0x1A8
    f32                  mDt;                       // 0x1AC
    cParticleRandomSeed  mEmitterSeed;              // 0x1B0  (console span 0x40)
    u32                  mFlags;                    // 0x1F0
    u32                  mEmissionCount;            // 0x1F4
    cParticleDescriptor* mpDescriptor;              // 0x1F8
    cLionBindings*       mpBindings;                // 0x1FC
    cParticleBucket*     mpBucket;                  // 0x200
    cParticleEmitter*    mpNext;                    // 0x204
    u32                  mPhysicsHandle;            // 0x208
    const cParticleBehaviour* mpCurrentBehaviour;   // 0x20C
    cParticleBehaviour*  mpTempBehaviour;           // 0x210
    f32                  mBlendLast;                // 0x214
    u8                   maPad218[0x08];            // 0x218  (wiki: explicit padding)
    ParticleBuildData    mPrecalculatedParticleBuildData;         // 0x220 DWARF :363

    // Pin ParticleBuildData's size where it is reachable (the type is public, its uses are
    // not). 11 lane registers * 16 == 0xB0 is the span this member replaced, and
    // 0x220 + 0xB0 == 0x2D0 is the emitter stride cParticleEmitterManager::AppInit
    // @0x82913470 allocates with. Break a member and the gate fails here.
    static void _AssertBuildDataLayout()
    {
        CGS_STATIC_ASSERT((sizeof(ParticleBuildData) == 0xB0),
                      "cParticleEmitter::ParticleBuildData is 11 lane registers == 0xB0 "
                      "(cParticleEmitterManager::AppInit @0x82913470 mulli r10,r10,0x2D0, "
                      "with the record's fixed head at 0x220)");
        CGS_STATIC_ASSERT((__alignof(ParticleBuildData) == 16),
                      "every ParticleBuildData member is a VMX lane register");
        CGS_STATIC_ASSERT((offsetof(cParticleEmitter, mpNext) == 0x204),
                          "ARTIST Init at 0x8291327C stores the list link at 0x204");
        CGS_STATIC_ASSERT((sizeof(cParticleEmitter) == 0x2D0),
                          "ARTIST AppInit at 0x829134F8 allocates emitters with a 0x2D0 stride");
    }

    // The emitter's two seed slots span 0x150..0x190 and 0x1B0..0x1F0.
    // The XDK rounds cParticleRandomSeed up to 0x38, so the padding arrays
    // account for the remaining bytes in each 0x40-byte slot.
};

// ParticleEmitter.cpp explicitly instantiates the three native helper variants.
// Callers see the template declaration above; its body stays in that owning TU.
