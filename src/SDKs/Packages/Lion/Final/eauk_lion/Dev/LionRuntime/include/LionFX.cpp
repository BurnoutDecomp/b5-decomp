// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.cpp
//
// cLionFX -- the LION runtime's front door. This TU carries:
//   * cLionFX::Init     @0x82914A98   (EXPORT-SET HOLE -- recovered from the image)
//   * cLionFX::Update   @0x82915758
//   * cLionFX::Render   @0x82914C50
//   * cLionFX::Dispatch @0x82912BA8   (EXPORT-SET HOLE -- recovered from the image)
//   * cLionFX::BinLoad  @0x82914388
//   * cLionFX::BinSave  @0x82914438
// plus the three per-emitter sub-object pools the registries carve from.
//
// ⭐⭐ HOW Init AND Dispatch WERE FOUND. Neither has a `0x<addr>.json` in
// .ida-exports/BURNOUT_X360_ARTIST.XEX/ and neither has a row in progress/identity.json --
// they were invisible to `work show`, to the dossier, and to every ledger query. What names
// them is the CALLEE side: cParticleSystem::AppInit's `xrefs_to` reads
// `{0x82914A98, "cLionFX::Init"}` and cParticleRender::Dispatch's reads
// `{0x82912BA8, "cLionFX::Dispatch"}`. IDA had the names all along; the exporter dropped the
// bodies. Both were then disassembled straight out of the packed .i64 (tools/re/x360rd.py
// feeding a capstone PPC-BE pass) and read against the DecFIGS DWARF, which supplies both
// signatures with their original parameter names (LionFX.cpp:54 and :150).
// ⚠ Four more Lion functions have the same hole and are still unrecovered:
// cParticleEmitterManager::UnRegister @0x82913760, cParticleEmitter::SubEmitterInit
// @0x829112F0, cParticleEmitter::BucketRemove @0x82909790,
// cParticleBucketManager::MatrixBucketAlloc @0x8290CD60.
//
// WHY BinLoad IS HERE. Every BrnParticle::ParticleDescription resource in PARTICLES.BUNDLE
// carries a saved LION effect at +16, and ParticleDescriptionResourceType::DeSerialise
// @0x82675868 runs BinLoad over it in place; without it a description's effect pointer is
// never rebased and ParticleModule::StartLionEffect cannot resolve an effect.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionCommon.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffectManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffectManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSmallAlloc.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleSystem.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleScaler.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleTrigger.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRender/ParticleRender.h"
#include "GameSource/Effects/Particles/LionParticleRender.h"

#include "types.hpp"

// ----------------------------------------------------------------------------
// The three per-emitter sub-object pools (see LionFX.h). cParticleSystem::AppInit sizes
// them; cLionFX's Locator/Scaler/TriggerRegister carve from them.
// ----------------------------------------------------------------------------
cLionBlockAlloc gLionLocatorAllocator;   // X360 unk_83123914 -- 176-byte cParticleLocator
cLionBlockAlloc gLionScalerAllocator;    // X360 unk_83122DD0 --   4-byte cParticleScaler
cLionBlockAlloc gLionTriggerAllocator;   // X360 unk_83121D64 --  16-byte cParticleTrigger

// ----------------------------------------------------------------------------
// The bucket size cLionFX::Init divides by. It is cParticleBucketManager::
// KU_PARTICLES_PER_BUCKET, restated here with its owner named.
// ⭐ THE REASON FOR THE RESTATEMENT HAS GONE (2026-09-03) AND IS CORRECTED RATHER THAN LEFT TO
// MISLEAD. It used to read: "this TU CANNOT include that class's header: ParticleBucketManager.h
// pulls ParticleBucket.h, whose HONEST-PLACEHOLDER `struct cMatrix` collides with
// ParticleRender.h's `typedef rw::math::vpu::Matrix44 cMatrix` ... the same fork that parks
// cParticleRender::EmitterRender". There is no collision any more -- cMatrix has ONE home
// (eauk_common/Maths/Matrix.h) and both headers use it -- so including the manager here is now
// merely unnecessary, not impossible. Folding this constant back onto its owner is a safe
// follow-up, left out so this wave's diff stays about bodies.
// ----------------------------------------------------------------------------
const u32 KU_PARTICLES_PER_BUCKET = 16;   // == cParticleBucketManager::KU_PARTICLES_PER_BUCKET

// ----------------------------------------------------------------------------
// gpLionParticleRender -- X360 dword_83121D60, the Lion particle-render singleton.
// cLionFX::Init (below) is its writer, and cParticleMaterial::Build @0x8290E500 is the
// reader that matters: `if (gpLionParticleRender) gpLionParticleRender->TextureRegister(
// this, name)`. Until 2026-09-03 Init was unreconstructed and this stayed NULL for the
// whole run, so no material ever registered its texture.
//
// NAMING: the datum is unnamed in the X360 export and no DWARF global pins it; the name is
// this project's, its address and role are asm facts.
// ----------------------------------------------------------------------------
BrnParticle::LionParticleRender* gpLionParticleRender = 0;

// ================================================================================================
// cLionFX::Init  @ 0x82914A98      (DWARF LionFX.h:51 / LionFX.cpp:54)
//
// Disassembled out of the image (this address has no export JSON). The body in order:
//
//   82914AA4  lBucketCount    = (auParticleCount        + 15) >> 4
//   82914AC0  lMatBucketCount = (auDynamicParticleCount + 15) >> 4
//   82914AC4  LionSmallAlloc::Init(apAllocator, 0x10000, 0x1000)          [inlined]
//   82914B08  cLionEffectManager::GetMe()->AppInit(apAllocator, auEmitterCount)   [inlined]
//   82914B5C  cParticleSystem::GetMe()->AppInit(apAllocator, auEmitterCount,
//                                               lBucketCount, lMatBucketCount)
//   82914B64  cParticleRender::Instance().AppInit(apAllocator, apRenderer)  [inlined,
//                                               including the eight lod distances]
//   82914BCC  gpLionParticleRender = apRenderer
//   82914C0C  cParticleRender::Instance()  -- a SECOND magic-static guard, see below
//   82914C24  1024-word clear at unk_83121DD0                              [see below]
//
// ⭐ THE `>> 4` IS A DIVISION BY THE BUCKET SIZE, not a magic shift. 16 ==
// cParticleBucketManager::KU_PARTICLES_PER_BUCKET, so `(n + 15) / 16` is "how many buckets
// hold n particles, rounded up". Written that way here per the de-optimisation rule; the two
// locals keep the DWARF's own names (lBucketCount / lMatBucketCount, LionFX.cpp:59/60).
//
// ⚠ apPhysics (r5) IS UNREAD BY THIS BUILD. The DWARF names the parameter (LionFX.cpp:54) and
// the asm never touches r5 -- it is overwritten with the block-alloc item size at 0x82914B14
// before any use. Its caller (ParticleModule::Prepare) passes 0. Kept in the signature because
// the DWARF attests it -- neither removed without saying so, nor invented into a use.
//
// ⚠ lpWrappedAllocator (DWARF LionFX.cpp:65) IS THE IDENTITY HERE. The DWARF shows the source
// wrapping apAllocator into a local before handing it on; on ARTIST r30 == r3 unchanged all
// the way through, so whatever the wrapper was, it compiled to nothing in this build. The
// local is kept for shape and is exactly apAllocator -- inventing a wrapper would be worse.
//
// ⚠ THE SECOND cParticleRender::Instance() IS REAL AND ITS CALLEE IS NOT RECOVERABLE. The asm
// tests the magic-static guard TWICE (0x82914B64 and 0x82914C0C), and the DWARF likewise lists
// cParticleRender::Instance() twice inside Init -- but the second reference feeds no call and
// no store. It is a call to a method that compiled to nothing on this build, exactly as
// cParticleRender::Update did in cLionFX::Update (GameInit() is the obvious candidate and that
// is a GUESS, so it is not written). Reproduced as the single Instance() use below: a
// magic-static's observable behaviour -- construct once, register the destructor once -- is
// identical either way.
//
// ⚠ THE 1024-WORD CLEAR AT unk_83121DD0 IS *NOT* REPRODUCED, and that is a stated gap, not an
// oversight. It is 0x1000 bytes of u32 ending exactly where the scaler pool begins
// (0x83122DD0). A literal scan of ALL 30,084 ARTIST exports finds NO reader and no other
// writer, and no DWARF global lands on that address, so there is no type, no name and no
// owner to write it into -- a zeroed array invented here would be a fabricated member of a
// fabricated class. Recorded so the next wave can pick it up from the address.
// ================================================================================================
void cLionFX::Init(EA::Allocator::ITaggedAllocator* apAllocator,
                   iParticleRender* apRenderer,
                   void* apPhysics,
                   u32 auEmitterCount,
                   u32 auParticleCount,
                   u32 auDynamicParticleCount)
{
    (void)apPhysics;   // unread on this build -- see the note above

    // The X360 literals: a 64 KB main page grown 4 KB at a time.
    const u32 KU_SMALLALLOC_MAIN_SIZE   = 0x10000;   // `lis r3, 1`   @0x82914ABC
    const u32 KU_SMALLALLOC_GROWTH_SIZE = 0x1000;    // `li  r11, 0x1000` @0x82914AE8

    const u32 lBucketCount =
        (auParticleCount + KU_PARTICLES_PER_BUCKET - 1) / KU_PARTICLES_PER_BUCKET;
    const u32 lMatBucketCount =
        (auDynamicParticleCount + KU_PARTICLES_PER_BUCKET - 1) / KU_PARTICLES_PER_BUCKET;

    EA::Allocator::ITaggedAllocator* lpWrappedAllocator = apAllocator;

    LionSmallAlloc::Init(lpWrappedAllocator, KU_SMALLALLOC_MAIN_SIZE, KU_SMALLALLOC_GROWTH_SIZE);

    cLionEffectManager::GetMe()->AppInit(lpWrappedAllocator, auEmitterCount);

    cParticleSystem::GetMe()->AppInit(lpWrappedAllocator, auEmitterCount,
                                      lBucketCount, lMatBucketCount);

    cParticleRender::Instance().AppInit(lpWrappedAllocator, apRenderer);

    gpLionParticleRender = static_cast<BrnParticle::LionParticleRender*>(apRenderer);

}

// ================================================================================================
// cLionFX::DeInit  @ 0x82912B18      (DWARF LionFX.h:55 / LionFX.cpp:88)
//
// In order: the two cParticleRender::Instance() magic-static guards (DWARF LionFX.cpp:88 lists
// both; AppDeInit and GameDeInit compiled to nothing, as in cLionFX::Init), then
// cParticleSystem::AppDeInit(&unk_83121B44), cLionBlockAlloc::DeInit(&unk_83121DA8) (which is
// cLionEffectManager::AppDeInit() inlined), and tail-call LionSmallAlloc::DeInit().
// ================================================================================================
void cLionFX::DeInit()
{
    cParticleRender::Instance();
    cParticleRender::Instance();
    cParticleSystem::GetMe()->AppDeInit();
    cLionEffectManager::GetMe()->AppDeInit();
    LionSmallAlloc::DeInit();
}

// ================================================================================================
// cLionFX::Update  @ 0x82915758      (DWARF LionFX.h:56 / LionFX.cpp:111)
//
// Nine instructions: the cParticleRender magic-static guard, its atexit, and a tail call to
// cParticleEmitterManager::Update. The DWARF lists cParticleRender::Update() between them; it
// compiled to nothing (see cParticleRender::Update in ParticleRender.cpp) and is written here
// because dropping it would lose the only record that the console called it.
// ================================================================================================
void cLionFX::Update(const cTime& arTime)
{
    cParticleRender::Instance().Update(arTime);
    cParticleEmitterManager::Instance().Update(arTime);
}

// ================================================================================================
// cLionFX::Render  @ 0x82914C50      (DWARF LionFX.h:65 / LionFX.cpp:130)
//
//   result = cParticleRender::Render(&dword_82FACC20, a1, a2, &dword_831238E8, a3);
//
// i.e. the render singleton, this frame's locked vertex buffer and batch array, the emitter
// MANAGER singleton (DWARF LionFX.cpp:132 names the local `lEmitterManager`), and the time.
// See LionFX.h for why this takes three parameters where the DWARF declares five.
// ================================================================================================
void cLionFX::Render(EffectsVertexBufferLocked& arVertexBuffer,
                     LionBatchArray& arBatchArray,
                     const cTime& arTime)
{
    cParticleRender::Instance().Render(arVertexBuffer, arBatchArray,
                                       cParticleEmitterManager::Instance(), arTime);
}

// ================================================================================================
// cLionFX::Dispatch  @ 0x82912BA8      (DWARF LionFX.h:79 / LionFX.cpp:150)
//
// Disassembled out of the image (this address has no export JSON). A pure forwarder with the
// cParticleRender magic-static guard inlined in front of it: it saves f1..f6 across the guard
// (fmr f31..f26 at 0x82912BC0..0x82912BE4), reloads the tenth argument off the caller's frame
// (`lwz r11, 0x11C(r1)` -> `stw r11, 0x64(r1)`), and tail-calls
// cParticleRender::Dispatch(&dword_82FACC20, ...). Nine arguments in, ten out -- the extra one
// being the singleton -- with every value passed straight through unchanged.
// ================================================================================================
void cLionFX::Dispatch(renderengine::VertexBuffer* apVertexBuffer,
                       const LionBatchArray& arBatchArray,
                       f32 afWhiteLevel,
                       bool abEnableZFade,
                       f32 afNearPlane,
                       f32 afFarPlane,
                       f32 afDepthFadeDistance,
                       f32 afDepthSamplerOffsetU,
                       f32 afDepthSamplerOffsetV,
                       renderengine::TextureState* apDepthTextureState)
{
    cParticleRender::Instance().Dispatch(apVertexBuffer, arBatchArray, afWhiteLevel,
                                         static_cast<bool8_t>(abEnableZFade),
                                         afNearPlane, afFarPlane, afDepthFadeDistance,
                                         afDepthSamplerOffsetU, afDepthSamplerOffsetV,
                                         apDepthTextureState);
}

// ----------------------------------------------------------------------------
// cLionFX::BinLoad  @ 0x82914388
//
//   if (!apData)                        return NULL;
//   if (def->mVersion != 65539)         return NULL;    -- not a LION effect blob
//   if (def->mpParticles)  def->mpParticles = (u8*)def + (offset)def->mpParticles;
//   def->mpParticles->Relocate();       -- rebase the whole descriptor graph
//   def->mpParticles->Build();          -- finalise materials + behaviours
//   if (def->mpParticles) { effect->mpNext = gpLionParticleEffectChain;
//                           gpLionParticleEffectChain = effect; }
//   return def;
//
// ⚠ THE REBASE IS IN BYTES, and Hex-Rays says otherwise. Its `a1[18] = a1 + v4`
// renders a byte add on a `_DWORD*`, which reads as `a1 + 4*v4`. It is bytes: the asm
// is a plain register add, and the shipped data settles it independently -- in
// BoostYellow.lef the definition sits at payload +16 with word 18 == 96, and +112 is a
// cLionParticleEffect whose descriptor chain walks cleanly to six named descriptors
// (SMOKE, BURSTBOOST, LIGHT, NEWVOLUMEBOOST, BOOSTNORMAL, BOOSTNORMAL_YELLOW), while
// +400 is not a record at all. Same rule as every other self-relative Lion link.
//
// Relocate and Build are called UNCONDITIONALLY on the console -- both carry their own
// null-this guard -- and the chain push is the one part that is guarded. Reproduced in
// that order.
// ----------------------------------------------------------------------------
cLionEffectDefinition* cLionFX::BinLoad(void* apData)
{
    cLionEffectDefinition* lpDef = 0;
    if (apData != 0)
    {
        lpDef = static_cast<cLionEffectDefinition*>(apData);
        if (lpDef->mVersion == cLionEffectDefinition::KU_VERSION)
        {
            // Self-relative byte offset -> pointer.
            if (lpDef->mpParticles)
                lpDef->mpParticles = LionRelocate(lpDef->mpParticles, lpDef);

            lpDef->mpParticles->Relocate();
            lpDef->mpParticles->Build();

            // Push the newly built effect onto cLionParticleEffectManager::mpEffects (+0x24, DWARF
            // LionParticleEffectManager.h:11; the console reads it through the inline accessor, so
            // the effect is tested and re-read from the definition each time: ARTIST 0x829143E0..0x82914404).
            if (lpDef->GetParticles())
            {
                lpDef->GetParticles()->mpNext = cLionParticleEffectManager::Instance().GetpEffects();
                cLionParticleEffectManager::Instance().SetpEffects(lpDef->GetParticles());
            }
        }
        else
        {
            lpDef = 0;
        }
    }
    return lpDef;
}

// ----------------------------------------------------------------------------
// cLionFX::BinSave @ 0x82914438. DecFIGS LionFX.cpp:430 names the original writer.
// ----------------------------------------------------------------------------
void cLionFX::BinSave(cLionEffectDefinition* apDef, u32 auEndianTwiddleFlag,
                     iLionBinWriter* apWriter)
{
    if (apDef != 0)
    {
        cLionSerialiser lSerialiser;
        lSerialiser.Init();
        apDef->GetSerialiseSize(lSerialiser);
        lSerialiser.Alloc();
        apDef->Serialise(lSerialiser);
        apDef->Remap(lSerialiser);
        reinterpret_cast<cLionEffectDefinition*>(lSerialiser.mpDataBase)->Delocate(auEndianTwiddleFlag);
        if (apWriter != 0)
            apWriter->Write(lSerialiser.mpDataBase, lSerialiser.mStringSize + lSerialiser.mDataSize);
        lSerialiser.DeInit();
    }
}

// ================================================================================================
// THE BINDING REGISTRIES -- cLionFX's locator / scaler / trigger surface.
//
// These are the five entry points the GAME uses to drive a playing effect: it registers a
// sub-object out of one of the three module pools above, then pushes a transform, a scale or a
// run/stop edge into it every frame. cLionParticleEffectManager::BindingsAttach hands the
// registered objects to an emitter as its cLionBindings.
//
// ⭐ EVERY ONE IS A THREE-TO-SEVENTEEN INSTRUCTION FACADE, and they were declared "not
// reconstructed" only because their CALLEES were. Those callees now exist
// (cParticleLocator::Update @0x829098D0 landed 2026-09-03, cParticleTrigger::Update
// @0x82908808 was already bodied, cParticleScaler::Update is three instructions inlined into
// its own facade), so the facades follow.
//
// ⚠ THE DWARF GIVES EACH REGISTER A `const char*` NAME AND THE CONSOLE IGNORES IT. Both
// LocatorRegister @0x8290AC20 and TriggerRegister @0x8290ACA8 overwrite r3 with the allocator
// address as their FIRST instruction, so the name never reaches anything. It is a debug/tools
// parameter that survived into the shipping signature; it is kept (the DWARF is the authority
// for declaration shape) and the fact that it is dead is recorded here rather than dropped.
//
// ⚠ TriggerRegister DOES NOT CALL cParticleTrigger::Init -- it clears the four fields INLINE
// (`stb r11, 0xC` then `stw r11` at 0, 4 and 8, asm 0x8290ACC8..0x8290ACD8), which is the same
// object state. It is de-inlined back onto the trigger below rather than written as four raw
// stores through a void*, because the fields have names.
// ================================================================================================

// cLionFX::LocatorRegister @0x8290AC20 (DWARF LionFX.h:23).
cParticleLocator* cLionFX::LocatorRegister(const char* /*apcName*/)
{
    cParticleLocator* lpLocator = static_cast<cParticleLocator*>(gLionLocatorAllocator.Alloc());
    if (lpLocator != 0)
    {
        lpLocator->Init();
    }
    return lpLocator;
}

// cLionFX::LocatorUpdate @0x8290AC58 (DWARF LionFX.h:29). A null check and a tail call.
void cLionFX::LocatorUpdate(cParticleLocator* apLocator, const cMatrix& arMat, const cTime& arTime)
{
    if (apLocator != 0)
    {
        apLocator->Update(arMat, arTime);
    }
}

// cLionFX::TriggerRegister @0x8290ACA8 (DWARF LionFX.h:41).
cParticleTrigger* cLionFX::TriggerRegister(const char* /*apcName*/)
{
    cParticleTrigger* lpTrigger = static_cast<cParticleTrigger*>(gLionTriggerAllocator.Alloc());
    if (lpTrigger != 0)
    {
        lpTrigger->Init();
    }
    return lpTrigger;
}

// cLionFX::TriggerUpdate @0x82908888 (DWARF LionFX.h:50).
void cLionFX::TriggerUpdate(cParticleTrigger* apTrigger, u32 auFlags, const cTime& arTime)
{
    if (apTrigger != 0)
    {
        apTrigger->Update(auFlags, arTime);
    }
}

// cLionFX::ScalerRegister @0x8290AC68 -- an EXPORT-SET HOLE, disassembled out of the image:
//     8290AC74  lis  r11, 0x8312          ; r3 = &gLionScalerAllocator (0x83122DD0)
//     8290AC78  addi r3, r11, 0x2DD0
//     8290AC7C  bl   cLionBlockAlloc::Alloc
//     8290AC80  cmplwi cr6, r3, 0
//     8290AC84  beq  cr6, 0x8290AC94
//     8290AC8C  lfs  f0, 0x1C98(r11)      ; flt_82001C98 == 1.0f
//     8290AC90  stfs f0, 0(r3)            ; scaler->mScale = 1.0f
// The store is cParticleScaler::Init inlined -- the scaler's whole record is that one float,
// and 1.0f (not 0) is its identity, which is exactly why an unbound scaler leaves an effect
// playing its behaviour stack unscaled rather than collapsed.
//
// ⚠ THE DEAD NAME PARAMETER IS REAL AND WAS NEARLY DROPPED. A first pass here read the asm --
// r3 is overwritten with the pool address at 0x8290AC78, before anything can read it -- and
// concluded the function takes no parameter at all. The DWARF says otherwise (LionFX.h:32,
// `cParticleScaler* ScalerRegister(const char*)`), and so does the call site:
// ParticleModule::DispatchThreadUpdate @0x8229C5F0 sets r3 before the call. The DWARF is the
// authority for declaration SHAPE, so the parameter stays -- exactly as it does on
// LocatorRegister @0x8290AC20 and TriggerRegister @0x8290ACA8, which discard theirs the same
// way. That it is dead is recorded here rather than dropped.
cParticleScaler* cLionFX::ScalerRegister(const char* /*apcName*/)
{
    cParticleScaler* lpScaler = static_cast<cParticleScaler*>(gLionScalerAllocator.Alloc());
    if (lpScaler != 0)
    {
        lpScaler->Init();
    }
    return lpScaler;
}

// cLionFX::ScalerUpdate @0x82908878 (DWARF LionFX.h:38). The console inlines
// cParticleScaler::Update to a single `stfs`; it is de-inlined onto the scaler.
void cLionFX::ScalerUpdate(cParticleScaler* apScaler, f32 afScale, const cTime& arTime)
{
    if (apScaler != 0)
    {
        apScaler->Update(afScale, arTime);
    }
}

// cLionFX::LocatorUnRegister / ScalerUnRegister / TriggerUnRegister (DWARF LionFX.cpp:195 / :237 / :276): hand the sub-object
// back to its pool. ARTIST expands them in EffectDestroy 0x82914FF0: the trigger (0x82915010) and the locator (0x82915028) are
// null-tested before the call, the scaler (0x8291503C) is not.
void cLionFX::LocatorUnRegister(cParticleLocator* apLoc)
{
    if (apLoc != 0)
    {
        gLionLocatorAllocator.DeAlloc(apLoc);
    }
}

void cLionFX::ScalerUnRegister(cParticleScaler* apScaler)
{
    gLionScalerAllocator.DeAlloc(apScaler);
}

void cLionFX::TriggerUnRegister(cParticleTrigger* apTrigger)
{
    if (apTrigger != 0)
    {
        gLionTriggerAllocator.DeAlloc(apTrigger);
    }
}

// ================================================================================================
// THE EFFECT-INSTANCE SURFACE.
//
// All three are facades over the cLionEffectManager singleton, and all three were parked on
// cLionEffectInstance having no home. It has one now (LionEffect.h), and the manager's
// EffectCreate/EffectDestroy landed with it (LionEffectManager.cpp).
// ================================================================================================

// cLionFX::EffectCreate @0x82914CB8 -- ten instructions, one tail call:
//     return cLionEffectManager::EffectCreate(&dword_83121D94, a1, a2, a3, a4, a5);
// The five arguments are (definition, locator, scaler, trigger, worldIndex): the manager body
// stores a3/a4/a5 into mBindings' mpLocator/mpScaler/mpTrigger and a6 into mWorldIndex, and
// its only caller ParticleModule::DispatchThreadUpdate @0x8229C5F0 passes exactly the values
// LocatorRegister / ScalerRegister / TriggerRegister just returned, in that order.
cLionEffectInstance* cLionFX::EffectCreate(cLionEffectDefinition* apDefinition,
                                           cParticleLocator* apLocator,
                                           cParticleScaler* apScaler,
                                           cParticleTrigger* apTrigger,
                                           u32 auWorldIndex)
{
    return cLionEffectManager::GetMe()->EffectCreate(apDefinition, apLocator, apScaler,
                                                     apTrigger, auWorldIndex);
}

// cLionFX::EffectDestroy @0x82915148 -- four instructions, one tail call:
//     return cLionEffectManager::EffectDestroy(&dword_83121D94, a1);
void cLionFX::EffectDestroy(cLionEffectInstance* apInstance)
{
    cLionEffectManager::GetMe()->EffectDestroy(apInstance);
}

// cLionFX::EffectSetWorldIndex @0x82908898 -- the whole function is four instructions:
//     cmplwi cr6, r3, 0 ; beqlr cr6 ; stw r4, 0x14(r3) ; blr
// instance+0x14 is mBindings(+0x10) + mWorldIndex(+0x04), so this is one setter on the
// bindings and is written as that rather than as a raw offset store.
void cLionFX::EffectSetWorldIndex(cLionEffectInstance* apInstance, u32 auWorldIndex)
{
    if (apInstance != 0)
    {
        apInstance->GetBindings().SetWorldIndex(auWorldIndex);
    }
}
