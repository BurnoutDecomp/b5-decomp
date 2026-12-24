// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleSystem.cpp
//
// cParticleSystem::AppInit @0x82913810 / ::AppDeInit @0x82911DF0 -- the Lion runtime's
// app-lifetime create/destroy, reconstructed store-for-store from the X360 ARTIST asm and
// pseudocode against the DecFIGS DWARF declarations.
//
// ⭐ WHAT THIS TU IS FOR. Nothing in the Lion runtime has a pool until AppInit runs: no
// bucket array, no emitter array, no locator/scaler/trigger blocks, no waveform tables, no
// effect-manager allocator. cParticleEmitterManager::Register returns null on an empty free
// list, so with this unbuilt no emitter can exist, so no particle can exist, so no boost
// exhaust can draw. Its only caller is cLionFX::Init @0x82914A98 (LionFX.cpp).
//
// ⚠ THE `this` IS NEVER DEREFERENCED. Both console bodies operate exclusively on OTHER
// singletons and module pools; not one store lands on cParticleSystem's own three members.
// That is reproduced as-is -- initialising them here would be an invented arm.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleSystem.h"

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBucketManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleWaveForm.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionChunkManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffectManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionConvert.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"  // sizeof(cParticleLocator) -- the pool block size
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleScaler.h"   // sizeof(cParticleScaler)
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleTrigger.h"  // sizeof(cParticleTrigger)

namespace
{
    // ---- AppInit's literal operands, all from the asm ------------------------------------
    // The three standalone block pools are sized per SUB-OBJECT, and the count is twice the
    // emitter count (`a3 *= 2` at 0x82913838).
    const u32 KU_SUB_POOL_MULTIPLIER = 2;

    // `li r5, 0xB0` -- 176 bytes. cLionFX::LocatorRegister @0x8290AC20 carves a
    // cParticleLocator out of this pool and calls cParticleLocator::Init on it.
    const u32 KU_POOL_BLOCK_LOCATOR = static_cast<u32>(sizeof(cParticleLocator));

    // `li r5, 4` -- 4 bytes. The scaler pool (cLionFX::ScalerRegister); a cParticleScaler is
    // one float on the console.
    const u32 KU_POOL_BLOCK_SCALER  = static_cast<u32>(sizeof(cParticleScaler));

    // `li r5, 0x10` -- 16 bytes. cLionFX::TriggerRegister @0x8290ACA8 carves from this pool
    // and clears four words, which is the whole record.
    const u32 KU_POOL_BLOCK_TRIGGER = static_cast<u32>(sizeof(cParticleTrigger));

    // ⭐⭐ THE DAY THIS NOTE WARNED ABOUT IS TODAY (2026-09-05). It used to read "none of the
    // three Register functions is reconstructed, so nothing carves out of these pools on this
    // build. Re-derive each from sizeof() the day one does -- a host record wider than its
    // console literal overruns every slot in the pool." Something carves from all three now:
    // ParticleModule::DispatchThreadUpdate calls LocatorRegister / ScalerRegister /
    // TriggerRegister once per created effect.
    //
    // So the block size is sizeof() of the HOST record, with the console's literal kept as a
    // floor -- a pool block smaller than the console's would mean a member had been lost, and
    // a size drift now fails the gate here instead of corrupting the heap at run time. (All
    // three still measure the console's own numbers: cParticleLocator's one trailing pointer
    // widens into padding its 16-byte alignment already had, and the other two carry no
    // pointers at all.)
    CGS_STATIC_ASSERT((sizeof(cParticleLocator) >= 0xB0),
                  "the console pool block is 0xB0 -- cParticleSystem::AppInit `li r5, 0xB0`");
    CGS_STATIC_ASSERT((sizeof(cParticleScaler) >= 4),
                  "the console pool block is 4 -- `li r5, 4`");
    CGS_STATIC_ASSERT((sizeof(cParticleTrigger) >= 16),
                  "the console pool block is 16 -- `li r5, 0x10`");
}  // namespace

// ----------------------------------------------------------------------------
// cParticleSystem::GetMe (DWARF ParticleSystem.h:43)
//
// NO STANDALONE X360 BODY -- inlined at both call sites, which is why cLionFX::Init and
// cLionFX::DeInit @0x82912B18 pass the literal `&unk_83121B44` as `this`. A file-scope
// object, not a function-local static: the console has no guard word beside it.
// ----------------------------------------------------------------------------
namespace
{
    cParticleSystem gParticleSystemSingleton;   // X360 mSingleton @0x83121B44
}

cParticleSystem* cParticleSystem::GetMe()
{
    return &gParticleSystemSingleton;
}

// ----------------------------------------------------------------------------
// cParticleSystem::AppInit  @ 0x82913810
//
// The console body, in its own order:
//     cParticleBucketManager::AppInit (&unk_831238C0, alloc, aBucketCount, aMatrixBucketCount)
//     cParticleEmitterManager::AppInit(&dword_831238E8, alloc, aEmitterCount)
//     aEmitterCount *= 2
//     cLionBlockAlloc::Init(&unk_83123914, alloc, 176, n)     the locator pool
//     cLionBlockAlloc::Init(&unk_83122DD0, alloc,   4, n)     the scaler pool
//     cLionBlockAlloc::Init(&unk_83121D64, alloc,  16, n)     the trigger pool
//     cParticleWaveFormTable::Init(&flt_830EA930)
//     then four AppInits, all expanded: cLionChunkManager (0x83121DC8), cLionConvert (0x830ED930),
//     cLionParticleEffectManager (0x83123798) and cLionParticleParser (0x83121C54)
//
// The three standalone block pools are NOT members of anything -- they are Lion module
// globals whose only users are cLionFX's Locator/Scaler/TriggerRegister, so they are homed
// in LionFX.cpp beside those users.
// ----------------------------------------------------------------------------
void cParticleSystem::AppInit(EA::Allocator::ITaggedAllocator* apAllocator,
                              u32 auEmitterCount,
                              u32 auBucketCount,
                              u32 auMatrixBucketCount)
{
    cParticleBucketManager::Instance().AppInit(apAllocator, auBucketCount, auMatrixBucketCount);
    cParticleEmitterManager::Instance().AppInit(apAllocator, auEmitterCount);

    // Every per-emitter sub-object pool holds two entries per emitter.
    const u32 luSubPoolCount = auEmitterCount * KU_SUB_POOL_MULTIPLIER;

    gLionLocatorAllocator.Init(apAllocator, KU_POOL_BLOCK_LOCATOR, luSubPoolCount);
    gLionScalerAllocator.Init (apAllocator, KU_POOL_BLOCK_SCALER,  luSubPoolCount);
    gLionTriggerAllocator.Init(apAllocator, KU_POOL_BLOCK_TRIGGER, luSubPoolCount);

    cParticleWaveFormTable::GetMe()->Init();

    // ParticleSystem.cpp:48, :49, :52, :53 (PS3 0xD43118): the four AppInits, all expanded by the XDK.
    cLionChunkManager::GetMe()->AppInit(apAllocator);
    cLionConvert::GetMe()->AppInit(apAllocator);
    cLionParticleEffectManager::Instance().AppInit(apAllocator, luSubPoolCount);
    cLionParticleParser::GetMe()->AppInit(apAllocator);
}

// ----------------------------------------------------------------------------
// cParticleSystem::AppDeInit  @ 0x82911DF0
//
// The console body, in order:
//     cParticleBucketManager::AppDeInit(&unk_831238C0)
//     emitterManager.mpAllocator->Free(emitterManager.mpEmitters, 0)   [inlined]
//     emitterManager.mpEmitters = mpUsed = mpFree = mEmitterCount = 0  [inlined]
//     cLionBlockAlloc::DeInit(&unk_83123914)    locator pool
//     cLionBlockAlloc::DeInit(&unk_83122DD0)    scaler pool
//     cLionBlockAlloc::DeInit(&unk_83121D64)    trigger pool
//     cLionChunkManager::AppDeInit(&off_83121DC8)
//     cLionBlockAlloc::DeInit(&unk_8312379C)    the effect manager's own pool
//
// ----------------------------------------------------------------------------
void cParticleSystem::AppDeInit()
{
    cParticleBucketManager::Instance().AppDeInit();
    cParticleEmitterManager::Instance().AppDeInit();

    gLionLocatorAllocator.DeInit();
    gLionScalerAllocator.DeInit();
    gLionTriggerAllocator.DeInit();

    cLionChunkManager::GetMe()->AppDeInit();
    cLionParticleEffectManager::Instance().AppDeInit();
}
