// ============================================================================
// GameSource/Effects/Particles/ParticleModule_Lifecycle.cpp
//
// BrnParticle::ParticleModule -- the module lifecycle the effects module drives,
// reconstructed from the X360 ARTIST build:
//
//   * Construct           @0x82294220  (the CgsModule::Module::Construct override)
//   * Prepare             @0x8229BEA0  (allocators, renderers, buckets, trail system)
//   * PostPreparePrepare  @0x8229E5D0  (drive LoadFXBundle to completion)
//   * LoadFXBundle        @0x8229C950  (the 19-stage FX-bundle resource ladder)
//   * Update              @0x822817D8  (the per-sim-step render-data refresh)
//   * StartLionEffect     @0x82289F50  (claim a playing-effect slot)
//   * ResetSparkFrameData @0x8227EAC8
//
// Homed in a sibling TU of ParticleModule.cpp (the header already names this file)
// so the ctor/accessor half stays where it is.
//
// ⭐ WHY THIS TU EXISTS AT ALL: LoadFXBundle is the ONLY writer of
// TrailSystem::mbIsReady. `TrailSystem::Render` returns immediately while that flag
// is false, so with this ladder unbuilt NO TYRE MARK CAN EVER REACH THE SCREEN, no
// matter how correct HandleWheels is. The flag is raised at stage
// E_LOADSTAGE_WAIT_TEXTURES, on the acquire reply whose TextureNameMap entry hashes
// equal to `TextureNameMap::Entry::HashString("fxskid")` -- `off_82CDAE74` in the
// asm, read out of the image at 0x8200D600 and confirmed to be the literal "fxskid".
//
// NOT RECONSTRUCTED, announced once each and never silently faked (every one is a
// type with no committed layout, not a behaviour we chose to drop):
//   - (the five Im3d family Constructs all run now: Im3d / TexPlusLighting / Skids / Smoke /
//     Blend -- the smoke renderer was the last placeholder, retired 2026-09-24 by FX-CRASHVFX)
//   - cLionFX::Init + NativeParticleVertex::Construct + LionParticleRender::Setup's
//     Lion half (the Lion core is not landed)
//   - the four SparkArray bucket-manager records and ResetSparkFrameData
//   - (the per-array BrnSimpleParticleArray::Construct + spawn-time seeding and the
//     BrnSimpleParticleRenderer::Construct run now -- 2026-09-24, FX-CRASHVFX)
//   - the EA::Jobs::Job blocks in Construct (asm-sized placeholders)
//   - (LoadFXBundle's PropCollisions stages 14 / 17 / 18 run now -- 2026-09-25, FX-CRASHVFX item 6b)
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/ParticleModule.cpp"
#include "GameSource/Effects/Particles/ParticleModule.h"
#include "GameSource/Effects/Particles/LionPerfMon.h"
#include "GameSource/Effects/Particles/ParticleModuleIO.h"      // ParticleIO::PrepareOutputBuffer
#include "GameSource/Effects/Particles/ParticleCpuMonitors.h"   // the Race / Crash monitor sets
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h" // AllocatorList::Get*Allocator
#include "GameSource/Resource/BrnResourceAllocator.h"           // Allocators::GetGlobalGraphicsAllocator
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"        // CgsMemory::HeapMalloc::Malloc
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"         // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsAssert.h"              // CGS_ASSERT
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // AcquireResourceResponse
#include "GameShared/GameClasses/System/Resource/CgsResourceId.h"       // CgsResource::ID::HashString
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"     // BrnResource::GameDataIO::LoadGameDataEvent (stage 18's reply)
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h" // RequestInterface<N>::AcquireResource / LoadPropPhysics (header-inline; ARTIST inlines them into LoadFXBundle)
#include "SharedClasses/Graphics/TextureNameMapResourceType.h"  // BrnParticle::TextureNameMap
#include "SharedClasses/Graphics/BrnVFXMeshCollectionResourceType.h"
#include "GameSource/Director/Camera/Camera.h"                  // BrnDirector::Camera::Camera
#include "SharedClasses/Graphics/ParticleDescriptionResourceType.h"  // ParticleDescriptionCollection
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffect.h"          // cLionEffectDefinition
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffect.h"  // cLionParticleEffect::GetDurationMax
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"    // the [lionstart] witness walks the chain
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.h"                // cLionFX::Init (Prepare builds the Lion runtime)

#include <cstdio>    // snprintf (the announcements)
#include <cstdlib>   // [diag] getenv (the [fxbundle] witness, BRN_DEBRIS_DIAG)
#include <cstring>   // memset

namespace BrnParticle
{
namespace
{

    // ---- Prepare's literal operands (all from the asm, none tuned) --------------------
    const s32 KI_PARTICLE_HEAP_BANK        = 0x29;    // `li r4, 0x29` -> GetHeapAllocator
    const s32 KI_VFX_RESOURCE_BANK         = 0x3C;    // `li r4, 0x3C` -> GetRWLinearResourceAllocator
    const u32 KU_FX_BUCKET_POOL_BYTES      = 819200;  // `lis r5,0xC / ori 0x8000` (0xC8000)
    const u32 KU_SPARK_SPAWN_BUFFER_BYTES  = 0xA00;   // `li r4, 0xA00`  -> HeapMalloc::Malloc(.., 2560, 16)
    const u32 KU_SPARK_SPAWN_BUFFER_ALIGN  = 16;      // `li r5, 0x10`

    // cLionFX::Init's four literals, from the call at the foot of Prepare:
    //     cLionFX::Init(&dword_82FAD27C, a1 + 21104, 0, 256, 4096, 4096)
    const u32 KU_LION_EMITTER_COUNT          = 256;   // `li r6, 0x100`
    const u32 KU_LION_PARTICLE_COUNT         = 4096;  // `li r7, 0x1000`
    const u32 KU_LION_DYNAMIC_PARTICLE_COUNT = 4096;  // `li r8, 0x1000`

    // ---- LoadFXBundle's literal operands ---------------------------------------------
    const s32   KI_FX_BUNDLE_POOL          = 13;      // every request in the ladder uses pool 13
    // Stage 14 keeps only the AcquireResourceResponse events (`cmpwi r3, 4 ; bne`, 0x8229CBBC).
    const s32   KI_EVENT_ACQUIRE_RESOURCE_RESPONSE = 4;
    const s32   KI_EVENT_LOAD_BUNDLE_RESPONSE      = 2;   // `cmpwi r3, 2`, 0x8229CAAC
    // Stage 17's LoadGameDataEvent: `li r11, 1 ; stw r11, 0x78(r1)` (0x8229D5C0 / 0x8229D5C8) -- the pool,
    // BrnResource::E_POOL_PHYSICS -- the same pool PropEntityModule::Prepare asks for.
    const s32   KI_PROP_PHYSICS_POOL       = 1;

    // Update's slow-motion thresholds (flt_8200DB9C = 1/30, flt_8200DBA0 = 2/7) are CameraEffects' header constants
    // KF_SUPER_SLO_MO_FACTOR / KF_SLO_MO_FACTOR (DWARF BrnCameraEffects.h:36 / :37).


    // The camera-state flag indices Update tests. `ld r11,0x140(r30)` reads the state's
    // current 64-bit flag set (camera +0x138 + 8); `rlwinm rX,rX,0,29,29` masks bit 2 and
    // `rlwinm rX,rX,0,25,25` masks bit 6 (PPC MB/ME numbering: 2^(31-MB)).

    typedef CgsResource::Events::AcquireResourceResponse AcquireResponse;


}

// gaCpuMonitors (DWARF ParticleModule.cpp:220: the "Race" set 0x82FAB598 and the "Crash" set 0x82FAB5D8
// the reduced-frame-rate render-data flag picks) is defined in ParticleCpuMonitors.h as a static.

// =========================================================================================
// Construct  @0x82294220 -- the CgsModule::Module::Construct override.
//
// Store-for-store against the asm. Four blocks the console INLINES are restored to the
// helper they came from, by name:
//   * `*(this+588)=0x4000; *(this+572)=this+596; *(this+592)=16; BaseEventReceiverQueue::
//     Clear` is EventReceiverQueue<16384,16>::Construct.
//   * the 40-line DWORD/LCG storm over +0x23100..+0x23128 is CgsNumeric::Random::Construct
//     (seed 0xC87CD8C91AD0891B, ring[0] = 1.0f, seven AddRandomFloatToBuffer draws, index+1).
//   * the 128-iteration slot loop is LionEffect::Construct plus the handle stamp
//     `*slot = i | 0x80`.
//   * `dword_82FAD274 = 0` behind `dword_82FAD278 & 1` + atexit is a function-local static.
// =========================================================================================
// X360 0x82289A80 (20 B): TrailSystem::Destruct inlined (`*(this + 0x22190) = 0`, the free-emitter stack's
// length) and a tail call into CgsModule::ModuleSingleBuffered::Destruct. Reached only through the vtable.
void ParticleModule::Destruct()
{
    mTrailSystem.Destruct();
    CgsModule::ModuleSingleBuffered::Destruct();
}

// ParticleModule::Release  @0x822899D8 (DWARF ParticleModule.h:428, ParticleModule.cpp:6xx).
//
//   Shaped like the sibling modules' Release (an EMPTY `case START`, falling
//   into `case MANAGER`, whose failed base Release `break`s to a final `return false`). That form gives ARTIST's
//   compare chain (0x822899F8..0x82289A08: `cmplwi 1 / blt / beq`, then `cmplwi 3 / blt`) and its two separate
//   `li r3, 0` paths (0x82289A2C after the assert, 0x82289A50 after a failed base Release); stacked labels did not.
//   stage START(0) / MANAGER(1) -> stage = MANAGER (one `stw` at 0x82289A34), cLionFX::DeInit(), the base Release;
//                                   false until it finishes.
//   stage DONE(2)                -> (the tail, also reached when the base Release finished) the prepare stage goes
//                                   back to START and meReleaseStage to MANAGER (`li r30, 1` stored at 0x22C,
//                                   0 at 0x228), return true.
//   anything else                -> "Invalid Stage\n" on the file's line 0x28E = 654, return false.
//   DWARF lists three `int lnCount` locals at ParticleModule.cpp:621 / :628 / :635 (empty counting loops of the PS3
//   build, no code in ARTIST) between these steps.
bool ParticleModule::Release()
{
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
    {
    }
    case E_RELEASESTAGE_MANAGER:
    {
        meReleaseStage = E_RELEASESTAGE_MANAGER;
        cLionFX::DeInit();
        if (!CgsModule::ModuleSingleBuffered::Release())
        {
            break;
        }
    }
    case E_RELEASESTAGE_DONE:
    {
        mePrepareStage = E_PREPARESTAGE_START;
        meReleaseStage = E_RELEASESTAGE_MANAGER;
        return true;
    }
    default:
    {
        CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 654);
    }
    }
    return false;
}

void ParticleModule::Construct()
{
    CgsModule::ModuleSingleBuffered::Construct();

    mReceiverQueue.Construct();

    mePrepareStage    = E_PREPARESTAGE_START;   // +0x228 = 0
    meReleaseStage    = E_RELEASESTAGE_DONE;    // +0x22C = 2
    meInitialLoadStage = E_LOADSTAGE_START;     // +0x230 = 0
    mfSimulationRate  = 1.0f;                   // +0x230F0

    mRandom.Construct();

    mbSparksEnabled     = true;    // +0x23130
    mbTrailsEnabled     = true;    // +0x23131
    mbDebrisEnabled     = true;    // +0x23132
    mbSimpleEnabled     = true;    // +0x23133
    mbLionEnabled       = true;    // +0x23134
    mbZFadeEnabled      = false;   // +0x23135
    mbStalled           = false;   // +0x8DF5
    mbIsInJunkyard      = false;   // +0x23136
    mrSparkAccumulator  = 0.99989998f;   // +0x23138 (flt: 0.9999)

    static cTime sCurrentTime(0);          // DWARF :293; 0x82FAD274 behind the guard word 0x82FAD278
    mpLionCurrentTime = &sCurrentTime;     // +0x53E0

    // The 128 playing-effect slots: construct each, stamp its handle `index | 0x80`, and
    // null its dispatch-thread twin.
    for (u32 luEffect = 0; luEffect < KU_MAX_PLAYING_EFFECTS; ++luEffect)
    {
        maPlayingEffects[luEffect].Construct();
        maPlayingEffects[luEffect].muHandle = luEffect | LionEffect::KU_HANDLE_INCREMENT;
        mapDispatchThreadLionEffects[luEffect] = 0;
    }

    muUpdateThreadNextLionEffect = 0;   // +0x8BF0

    mRenderData.mpParticleModule  = this;    // +0x8E00
    mRenderData.muCurrentFrame    = 0;       // +0x8E04

    // ⭐ `*(a1 + 4) = 1` -- CgsModule::Module::mbIsNewModule. MEASURED CONSEQUENCE of leaving
    // it out (first run, 2026-09-02): ModuleSingleBuffered::Prepare takes the OLD-module arm,
    // CreateInputDataStructure asserts "This is a new module type" and returns null, Prepare
    // returns FALSE FOR EVER -- so ParticleModule::Prepare never got past its first line,
    // EffectsModule::Prepare never returned true, and the scripted load parked at stage 2.
    // 889 repeats of that assert and then an access violation in ValidateProfile, because
    // stage 3 (LoadGameState2 -> PROGRESSION.DAT) is behind stage 2 and never ran.
    mbIsNewModule = true;               // base +0x04

    mbHasCameraSwitched           = true;    // +0x23137 (seeded SET)
    mRenderData.mfCurrentTimeStep = 0.0f;    // +0x8E0C

    // ARTIST 82294220: bind the two render records to real scheduler entries.
    mParticleRenderJobSparks.Clear();
    mParticleRenderJobSparks.mEntryPoint.SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
        reinterpret_cast<const void*>(&ParticleRenderEntry), 0);
    mParticleRenderJobSparks.mEntryPoint.SetName("ParticleRender_Sparks");
    std::memset(&mParticleRenderJobDataSparks, 0, sizeof(mParticleRenderJobDataSparks));
    mParticleRenderJobSparks.SetData(&mParticleRenderJobDataSparks, sizeof(mParticleRenderJobDataSparks));
    mParticleRenderJobParticles.Clear();
    mParticleRenderJobParticles.mEntryPoint.SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
        reinterpret_cast<const void*>(&ParticleRenderEntry), 0);
    mParticleRenderJobParticles.mEntryPoint.SetName("ParticleRender_Particles");
    std::memset(&mParticleRenderJobDataParticles, 0, sizeof(mParticleRenderJobDataParticles));
    mParticleRenderJobParticles.SetData(&mParticleRenderJobDataParticles, sizeof(mParticleRenderJobDataParticles));

    for (u32 luDebrisUpdateJob = 0; luDebrisUpdateJob < KU_DEBRISUPDATE_NUMJOBS; ++luDebrisUpdateJob)
    {
        char lacJobName[32];
        CgsCore::SPrintf(lacJobName, sizeof(lacJobName), "DebrisUpdate_%d", luDebrisUpdateJob);
        maDebrisUpdateJob[luDebrisUpdateJob].Clear();
        maDebrisUpdateJob[luDebrisUpdateJob].SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
            reinterpret_cast<const void*>(&DebrisUpdateEntry), 0);
        maDebrisUpdateJob[luDebrisUpdateJob].SetName(lacJobName);
        std::memset(&maDebrisUpdateJobData[luDebrisUpdateJob], 0, sizeof(maDebrisUpdateJobData[luDebrisUpdateJob]));
        maDebrisUpdateJob[luDebrisUpdateJob].SetData(&maDebrisUpdateJobData[luDebrisUpdateJob],
                                                     sizeof(maDebrisUpdateJobData[luDebrisUpdateJob]));
    }

    muNumDebrisUpdateJobsToWaitOn = 0xFFFFFFFFu;   // +0x27780

    // CgsModule::VariableEventQueue<16384,16>::Construct(this + 0x27784) -- the capped
    // inter-thread event queue. REAL as of the spark-producer wave (2026-09-06): the queue is
    // the transport for every SpawnSparks*/DebrisBatch record EffectsModule posts, and it was
    // an asm-sized placeholder only because nothing had a body at either end.
    mInterThreadEventQueue.Construct();   // +0x27784

    gLionPerfMon.Construct();   // ARTIST 0x82294728

    gaCpuMonitors[0].Construct("Race");
    gaCpuMonitors[1].Construct("Crash");
}

// =========================================================================================
// Prepare  @0x8229BEA0
//
// Stage ladder: 0/1 -> do the whole build then stage = 2 (LOADING) and return true;
// 3 (DONE) -> stage = 2 and return true; 2 -> "Invalid Stage\n" (ParticleModule.cpp:538)
// and return false. That is the console's own switch, oddity included:
//     lwz r11, 0x228(r31); cmplwi 1; blt/beq -> work; cmplwi 3; beq -> tail; else assert.
// The tail is `li r11,2; li r3,1; stw r11,0x228(r31)`.
//
// ⚠ SIGNATURE: two arguments. The body never reads the second, but the call site
// (EffectsModule::Prepare @0x8229E73C) sets r5 to the "Particles" PrepareOutputBuffer and
// the FIGS DWARF declares the pair -- see the header.
// =========================================================================================
bool ParticleModule::Prepare(const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                             ParticleIO::PrepareOutputBuffer* /*lpOutput*/)
{
    // The modules' Prepare shape (an empty `case START` into `case MANAGER`; a failed step `break`s to a final
    // `return false`; DONE owns the tail), which gives ARTIST's compare chain 0x8229BEBC..0x8229BECC.
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
    {
    }
    case E_PREPARESTAGE_MANAGER:
    {
        mePrepareStage = E_PREPARESTAGE_MANAGER;   // `li r11,1; stw r11,0x228(r31)`

        if (!CgsModule::ModuleSingleBuffered::Prepare())
        {
            break;
        }

        // --- the two allocators ---------------------------------------------------------
        mpHeapMalloc = lpAllocatorList->GetHeapAllocator(KI_PARTICLE_HEAP_BANK);
        CGS_ASSERT_AT(mpHeapMalloc != 0, "mpHeapMalloc != NULL", CGS_ARTIST_FILE, 422);   // ParticleModule.cpp:422
        CGS_ASSERT_AT(mpHeapMalloc->GetAllocator()->ValidateHeap(
                       EA::Allocator::GeneralAllocator::kHeapValidationLevelFull),
                   "mpHeapMalloc->GetAllocator()->ValidateHeap(rw::core::GeneralAllocator::kHeapValidationLevelFull)",
                      CGS_ARTIST_FILE, 425 /* ARTIST 0x8229BF68..0x8229BFA0 */);
        // DWARF ParticleModule.cpp:427 `IInternalAllocator alloc`: the Prepare-scope static (guard dword_82FAD2.. checked
        // at 0x8229BFAC..0x8229BFBC, constructed and atexit-registered at 0x8229BFC0..0x8229BFF0, BEFORE the VFX
        // allocator lookup below).
        static IInternalAllocator alloc(mpHeapMalloc);

        rw::IResourceAllocator* const lpVfxAllocator =
            lpAllocatorList->GetRWLinearResourceAllocator(KI_VFX_RESOURCE_BANK);
        CGS_ASSERT_AT(lpVfxAllocator != 0, "lpVfxAllocator != NULL", CGS_ARTIST_FILE, 431);   // ParticleModule.cpp:431

        // --- the three vertex-buffer managers -------------------------------------------
        // `li r6,1` on the first, `li r6,0` on the other two -- the PS3 main-memory flag.
        const u32 KU_VERTEX_BUFFER_SIZE_LION      = 196608;    // DWARF :435, `lis r5, 3`
        const u32 KU_VERTEX_BUFFER_SIZE_SPARKS    = 0x80000;   // DWARF :436, `lis r5, 8`
        const u32 KU_VERTEX_BUFFER_SIZE_PARTICLES = 163840;    // DWARF :437, `lis r5, 2 / ori 0x8000`
        mVertexBufferManagerLion.Construct(lpVfxAllocator, KU_VERTEX_BUFFER_SIZE_LION, true);
        mVertexBufferManagerSparks.Construct(lpVfxAllocator, KU_VERTEX_BUFFER_SIZE_SPARKS, false);
        mVertexBufferManagerParticles.Construct(lpVfxAllocator, KU_VERTEX_BUFFER_SIZE_PARTICLES, false);

        NativeParticleVertex::Construct(lpVfxAllocator);   // 0x8229C078 (PS3 :442)

        // --- the five contained immediate-mode renderers ---------------------------------
        // All five take the same argument: `off_82F2C814`, the process-wide "GlobalGraphics"
        // linear resource allocator. Only the skids renderer has a reconstructed type -- and
        // it is the one the trail system draws through, so it is the one that matters here.
        rw::IResourceAllocator* const lpGraphicsAllocator = BrnResource::GetGraphicsAllocator();   // DWARF :445
        mImmediateModeRenderer.Construct(lpGraphicsAllocator);   // 0x8229C094 (PS3 :446)
        // The textured-plus-lit renderer the debris arrays draw through. Its program pair is the
        // re-authored pc/gcm/renderengine/WorldTexturedProgramsPC.cpp; see BrnIm3dTexPlusLighting.cpp.
        mWorldTexRenderer.Construct(lpGraphicsAllocator);
        mSkidsRenderer.Construct(lpGraphicsAllocator);
        // asm word 142 (0x8229C0D0 `bl BrnGraphics__Im3dSmokeRenderer__Construct`), r3 = this+0x9274,
        // r4 = the same allocator. BOTH program pairs (soft-particle + sans) and the four z-fade
        // handles; the programs are the re-authored BrnIm3dSmokeRendererProgramsPC.cpp. The simple
        // particles draw through it (BrnSimpleParticleRenderer, below). Was announced while this
        // member was a ContainedInterface placeholder (2026-09-24, FX-CRASHVFX).
        mSmokeRenderer.Construct(lpGraphicsAllocator);
        // asm word 145 (0x8229C0E4 `bl BrnGraphics__Im3dBlend__Construct`), r3 = the object at
        // this+0x92E0 == &mLionImmediateModeRenderer, r4 = the same off_82F2C814 allocator all
        // five renderers take. It uploads the two Lion program pairs and resolves the eight
        // shader-variable handles; see BrnLionBlendIm3d.cpp and the four re-authored programs in
        // pc/gcm/renderengine/LionBlendProgramsPC.cpp. It runs BEFORE the two +0x53D0 / +0x5278
        // stores below, exactly as the console orders it.
        mLionImmediateModeRenderer.Construct(lpGraphicsAllocator);

        // --- the Lion renderer ------------------------------------------------------------
        // `stw r30, 0x53D0(r31)` (mLionRenderer + 0x160 = &mLionImmediateModeRenderer) and
        // `stw r11, 0x5278(r31)` (mLionRenderer + 0x08 = mpHeapMalloc), then Setup, then
        // cLionFX::Init(allocatorAdapter, &mLionRenderer, 0, 256, 4096, 4096).
        // ⚠ THE HEAP STORE IS NOT OPTIONAL. Setup's first act is mpHeapMalloc->Malloc, so an
        // earlier draft that announced BOTH stores and still called Setup faulted inside
        // GeneralAllocator on the very first effects prepare (measured 2026-09-02). The heap
        // pointer is a real named member and is bound here. The renderer pointer is now REAL
        // too: mLionImmediateModeRenderer was promoted from a 12-byte ContainedInterface
        // placeholder to the modelled 0x1E0-byte BrnGraphics::LionBlendRenderer, so this
        // store is the console's `stw r30, 0x53D0(r31)` and no longer a null.
        mLionRenderer.SetRenderer(cParticleMaterial::eSHADER_LION, &mLionImmediateModeRenderer);
        mLionRenderer.SetAllocator(mpHeapMalloc);
        mLionRenderer.Setup();
        // ⭐ THE OBJECT IS NOW CONSTRUCTED, NOT JUST PLACED (2026-09-05). This site used to
        // announce that Im3dBlend::Construct @0x8229B260 had never run, so mpRenderer was a
        // correctly sized, correctly placed object with EIGHT UNRESOLVED shader-variable
        // handles. The four Xenos microcode blobs it needed (unk_8200DD58 0x1A4, unk_8200DF00
        // 0x10C, unk_8200E010 0x220, unk_8200E230 0x1F8) have been read out of the image,
        // disassembled and re-authored as D3D9 in pc/gcm/renderengine/LionBlendProgramsPC.cpp,
        // and the Construct call is the one added above (asm word 145), in the console's own
        // position. Its one-shot [lionblend] log line reports the eight register counts.

        // --- cLionFX::Init: BUILD THE LION RUNTIME ---------------------------------------
        //     cLionFX::Init(&dword_82FAD27C, a1 + 21104, 0, 256, 4096, 4096)
        // The first argument is a FUNCTION-LOCAL STATIC that the console constructs inline
        // immediately above this call -- its magic-static guard is dword_82FAD288 and its
        // construction is three stores: the two vtable pointers (off_82011E14 primary,
        // off_82011E00 for the IAllocator sub-object at +4) and mpHeapMalloc at +8. Those
        // vtables are what NAME the class: their slots are
        // BrnParticle::IInternalAllocator::Alloc / Free / the deleting-destructor thunks. So
        // this is the module's own IInternalAllocator, held by value as a Prepare-scope static,
        // and re-outlined here as exactly that.
        //
        // ⚠ THE STATIC OUTLIVES THE MODULE, ON THE CONSOLE TOO. It is registered with atexit
        // and never destroyed at module release; the Lion pools it backs hold its address for
        // the process lifetime. Reproduced as-is rather than "improved" into a member.
        //
        // The four literals are the console's: 256 emitters, 4096 particles, 4096 dynamic
        // particles, and a null `apPhysics` (unread on this build -- see cLionFX::Init).
        cLionFX::Init(&alloc, &mLionRenderer, 0,
                      KU_LION_EMITTER_COUNT, KU_LION_PARTICLE_COUNT,
                      KU_LION_DYNAMIC_PARTICLE_COUNT);

        // --- the FX bucket pool -----------------------------------------------------------
        mBucketManager.Construct(mpHeapMalloc, KU_FX_BUCKET_POOL_BYTES);

        // --- the spark renderer + the four spark arrays -----------------------------------
        // BODIED 2026-09-06 (was an announcement while SparkArray had no type).
        // `stwx r27, r31, 0x94C0` is the renderer's Im3d -- r27 is the same
        // &mImmediateModeRenderer the debris/simple families are handed -- and the four
        // {0, &mBucketManager, 0, 2000} / {0, &mBucketManager, 0, 1000} bank records land at
        // +0x9520/+0x9530, +0x95B0/+0x95C0, +0x9640/+0x9650, +0x96D0/+0x96E0. The console
        // writes NOTHING else here: colours, lifetimes, the seven scalars and the texture
        // name all arrive later, from EffectsModule::Prepare's UpdateParams copy.
        //
        // ⛔ THE RENDERER ARGUMENT IS THE ONE PLACEHOLDER LEFT IN THIS BLOCK. r27 is
        //    &mImmediateModeRenderer (+0x9010), which is still a `ContainedInterface`
        //    stand-in for CgsGraphics::Im3d -- the same placeholder that keeps
        //    BrnDebrisRenderer::Construct announced twenty lines below. Type-punning it to
        //    an Im3d* would be an invented type, so the pointer is left null AND SAID SO;
        //    the spark SIMULATION does not read it (only SparkRenderer::Dispatch does).
        mSparkRenderer.Construct(mpHeapMalloc, &mImmediateModeRenderer);
        for (s32 lnCount = 0; lnCount < static_cast<s32>(KU_NUM_SPARK_ARRAYS); ++lnCount)   // DWARF :478
        {
            maSparks[lnCount].Construct(&mBucketManager,
                                        static_cast<Native::ESparkArrayID>(lnCount));
        }

        // DWARF :483, :484. The PS3 build hands them to the two frame histories itself (:487, :488); ARTIST calls
        // ResetSparkFrameData, which builds its own pair, and nothing reads these any more.
        rw::math::vpu::Matrix44Affine lViewIdentity;
        rw::math::vpu::Matrix44       lProjIdentity;
        lViewIdentity.SetIdentity();
        lProjIdentity.SetIdentity();

        ResetSparkFrameData(0.0f);   // `lfs f1, flt_82001CC0` == 0.0
        for (s32 lnCount = 0; lnCount < static_cast<s32>(KU_NUM_SPARK_ARRAYS); ++lnCount)   // DWARF :491
        {
            maSparks[lnCount].Prepare();
        }

        // --- the trail system: the tyre-mark spine ----------------------------------------
        // TrailSystem::Construct is inlined here on the console -- four stores:
        //   mFreeEmitters length 0, mnCurrentBuffer 0, mRenderer.mpRenderer = &mSkidsRenderer,
        //   mbIsReady = false. Then TrailSystem::Prepare @0x8228BE78.
        mTrailSystem.Construct(mpHeapMalloc, &mSkidsRenderer);
        mTrailSystem.Prepare();

        // --- debris ------------------------------------------------------------------------
        // BrnDebrisRenderer::Construct(&mDebrisRenderer, lpGraphicsAllocator, &mWorldTexRenderer):
        // cache the borrowed textured-plus-lit renderer and build the debris blend state.
        mDebrisRenderer.Construct(lpGraphicsAllocator, &mWorldTexRenderer);
        // ...and the five BrnDebrisArray::Construct calls beside it, which ARE called now.
        // ⭐ THE PARAMETER TABLE IS REAL AS OF THIS WAVE. `mpParams = &_gaDebrisArrayParams[type]`
        // used to bind an `extern const` with no definition anywhere in the tree, so this loop
        // was announced rather than run. The table has been recovered from the console image --
        // both halves of it: the scalar half read straight out, and the two vector members
        // (colour, bounciness) out of the CRT dynamic initialiser that writes them at startup,
        // because a non-trivial Vector4/Vector3 reads as a silent zero in the image itself.
        // It is defined in BrnDebrisRenderer.cpp; see that file's banner.
        // The loop is the console's own: one Construct per EDebrisArrayID, all five sharing
        // the module's FXBucketManager.
        for (s32 lnCount = 0; lnCount < static_cast<s32>(KU_NUM_DEBRIS_ARRAYS); ++lnCount)   // DWARF :504
        {
            maDebris[lnCount].Construct(&mBucketManager,
                                        static_cast<Native::EDebrisArrayID>(lnCount));
        }

        // --- simple particles ---------------------------------------------------------------
        // BrnSimpleParticleRenderer::Construct(this+0x228B8, mpHeapMalloc, this+0x9274) is the
        // first call of this leg on the console (0x8229C2A4): the renderer keeps &mSmokeRenderer and
        // builds its Standard / Additive / Subtractive blend states. (It was announced while the
        // smoke renderer was a placeholder; both are real as of 2026-09-24, FX-CRASHVFX.)
        mSimpleParticleRenderer.Construct(mpHeapMalloc, &mSmokeRenderer);
        //
        // ⭐ THE THIRTEEN ARRAYS ARE REAL AS OF 2026-09-24 (FX-CRASHVFX), 0x8229C2A8..0x8229C398:
        //     for (type = 0; type < 13; ++type)
        //         maSimpleParticles[type].Construct(mpHeapMalloc, type);
        //         mBankRegular.Prepare(..); mBankCrash.Prepare(..);   (both inlined)
        // Each inlined Prepare stamps every record's spawn-time lane and the bank's newest spawn
        // time with -9999.0 (flt_82010CA4, held in f31 across the loop) and puts the cursor at
        // muNumParticles - 1. It used to be announced because BrnSimpleParticleArray was a
        // two-field placeholder; the DWARF shape landed with its bodies (BrnSimpleParticleArray.cpp).
        for (s32 lnCount = 0; lnCount < static_cast<s32>(KU_NUM_SIMPLE_ARRAYS); ++lnCount)   // DWARF :515
        {
            maSimpleParticles[lnCount].Construct(mpHeapMalloc, static_cast<Native::ENativeParticleType>(lnCount));
            maSimpleParticles[lnCount].Prepare();
        }

        // --- the spark spawn buffer ----------------------------------------------------------
        mDebrisSpawnBufferHeader.mu16DebrisCount = 0;
        mpDebrisSpawnBuffer = static_cast<DebrisBatchSpawnEvent::DebrisSpawnData*>(
            mpHeapMalloc->Malloc(KU_SPARK_SPAWN_BUFFER_BYTES, KU_SPARK_SPAWN_BUFFER_ALIGN));
        CGS_ASSERT_AT(mpHeapMalloc->GetAllocator()->ValidateHeap(
                       EA::Allocator::GeneralAllocator::kHeapValidationLevelFull),
                   "mpHeapMalloc->GetAllocator()->ValidateHeap(rw::core::GeneralAllocator::kHeapValidationLevelFull)",
                      CGS_ARTIST_FILE, 523 /* ARTIST 0x8229C3B8..0x8229C3F8 */);
    }
    case E_PREPARESTAGE_DONE:
    {
        mePrepareStage = E_PREPARESTAGE_LOADING;   // the console's tail: `li r11,2`
        return true;
    }
    default:
    {
        CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 538);   // ParticleModule.cpp:538
    }
    }
    return false;
}

// =========================================================================================
// PostPreparePrepare  @0x8229E5D0
//
//   stage == LOADING(2) -> stage = 2, LoadFXBundle(lpOutput); if it is not finished,
//                          return false with the stage left at 2 so the caller re-enters.
//   stage == DONE(3)    -> fall straight to the tail.
//   anything else       -> "Invalid Stage\n" (ParticleModule.cpp:579), return false.
//   tail                -> stage = DONE(3), meReleaseStage = START(0), return true.
//
// The console calls LoadFXBundle with `mr r3, r31` ONLY: r4 already holds this function's
// own second argument, so the output buffer is forwarded untouched.
// =========================================================================================
bool ParticleModule::PostPreparePrepare(ParticleIO::PrepareOutputBuffer* lpOutput)
{
    // The modules' Prepare shape (a failed step `break`s to a final `return false`; the last case returns true):
    // the two stage compares first, the invalid-stage arm right after them, then the LOADING arm and the shared
    // tail (0x8229E5E8 `cmpwi 2`, 0x8229E5F0 `cmpwi 3`), with a `li r3, 0` return at 0x8229E618 after the assert
    // and another at 0x8229E64C after a LoadFXBundle that has not finished.
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_LOADING:
    {
        mePrepareStage = E_PREPARESTAGE_LOADING;
        if (!LoadFXBundle(lpOutput))
        {
            break;
        }
    }
    case E_PREPARESTAGE_DONE:
    {
        mePrepareStage = E_PREPARESTAGE_DONE;
        meReleaseStage = E_RELEASESTAGE_START;
        return true;
    }
    default:
    {
        CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 579);   // ParticleModule.cpp:579
    }
    }
    return false;
}

// =========================================================================================
// LoadFXBundle  @0x8229C950 -- the FX-bundle resource ladder.
//
// Shape (identical to EffectsModule::PrepareResources, which is the reconstructed
// precedent in this subsystem): the whole body runs under the output buffer's WRITE lock;
// a `request` stage posts N requests onto lpOutput->GetResourceRequestInterface() with
// mReceiverQueue as the reply target and falls through to its `wait` twin; the wait stage
// returns false while `mReceiverQueue.GetCount() < miResourceCount`, else drains the
// replies (event id 4 == AcquireResourceResponse) and falls through to the next request.
//
// Every stage number below is the console's own `*(this+560)` store, in the console's
// order: 1 LOAD_BUNDLE, 2 WAIT_BUNDLE, 13 ACQUIRE_VFX_PROPS, 14 WAIT_VFX_PROPS,
// 3 ACQUIRE_TEXTURE_NAME_MAP, 4 WAIT_TEXTURE_NAME_MAP, 9 ACQUIRE_DESCRIPTIONS,
// 10 WAIT_DESCRIPTIONS, 5 ACQUIRE_MESH_COLLECTIONS, 6 WAIT_MESH_COLLECTIONS,
// 7 ACQUIRE_MESH_TEXTURES, 8 WAIT_MESH_TEXTURES, 11 ACQUIRE_TEXTURES, 12 WAIT_TEXTURES,
// 17 LOAD_PROP_COLLISIONS, 18 WAIT_PROP_COLLISIONS, 19 DONE. Stage 10 falls into stage 5 --
// both of its drain's exits (0x8229CE1C / 0x8229CE44) and its end land on 0x8229CEB4 -- and
// stage 8 into stage 11 (0x8229D1A8); the cases below sit in that order. Stages 5..8 are the
// DEBRIS MESHES: one mesh collection and one texture per debris array (see there).
//
// Stage 12 gives each texture reply to everything that names its entry: the Lion renderer, the spark arrays, the
// trail system and the 13 simple particle arrays. Stage 19 returns true without storing itself (0x8229D67C).
// =========================================================================================
bool ParticleModule::LoadFXBundle(ParticleIO::PrepareOutputBuffer* lpOutputBuffer)
{
    lpOutputBuffer->LockForWrite();

    const CgsModule::Event* lpEvent;
    s32 liEventId;
    s32 liEventSize;

    switch (meInitialLoadStage)
    {
    case E_LOADSTAGE_START:
        meInitialLoadStage = E_LOADSTAGE_START;
        // fall through

    case E_LOADSTAGE_LOAD_BUNDLE:
        meInitialLoadStage = E_LOADSTAGE_LOAD_BUNDLE;
        miResourceCount = 0;
        mReceiverQueue.Clear();
        lpOutputBuffer->GetResourceRequestInterface()->LoadBundle(&mReceiverQueue, miResourceCount++, KI_FX_BUNDLE_POOL, "particles.bundle", false);
        // fall through

    case E_LOADSTAGE_WAIT_BUNDLE:
        meInitialLoadStage = E_LOADSTAGE_WAIT_BUNDLE;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 2840);
        }
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_ACQUIRE_VFX_PROPS:
        meInitialLoadStage = E_LOADSTAGE_ACQUIRE_VFX_PROPS;
        miResourceCount = 1;
        lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(&mReceiverQueue, 0, KI_FX_BUNDLE_POOL, "vfx_props_collection");
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_WAIT_VFX_PROPS:
        meInitialLoadStage = E_LOADSTAGE_WAIT_VFX_PROPS;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE)
            {
                const AcquireResponse* lpResponse = static_cast<const AcquireResponse*>(lpEvent);
                if (lpResponse->GetEventId() != 0)
                {
                    CGS_FAIL_AT("Invalid event id\n", CGS_ARTIST_FILE, 2897);
                }
                else
                {
                    CgsResource::ResourceHandle lHandle = lpResponse->GetHandle();
                    mPropCollisions.SetPropCollection(lHandle);
                }
            }
        }
        // fall through

    case E_LOADSTAGE_ACQUIRE_TEXTURE_NAME_MAP:
        meInitialLoadStage = E_LOADSTAGE_ACQUIRE_TEXTURE_NAME_MAP;
        miResourceCount = 1;
        lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(&mReceiverQueue, 0, KI_FX_BUNDLE_POOL, "texture_name_map");
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_WAIT_TEXTURE_NAME_MAP:
        meInitialLoadStage = E_LOADSTAGE_WAIT_TEXTURE_NAME_MAP;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE)
            {
                const AcquireResponse* lpResponse = static_cast<const AcquireResponse*>(lpEvent);
                if (lpResponse->GetEventId() != 0)
                {
                    CGS_FAIL_AT("Invalid event id\n", CGS_ARTIST_FILE, 2958);
                }
                else
                {
                    mTextureNameMap = static_cast<const CgsResource::SafeResourceHandle<TextureNameMap>&>(lpResponse->GetHandle());
                    mLionRenderer.SetTextureNameMap(mTextureNameMap);
                }
            }
        }
        // fall through

    case E_LOADSTAGE_ACQUIRE_DESCRIPTIONS:
        meInitialLoadStage = E_LOADSTAGE_ACQUIRE_DESCRIPTIONS;
        miResourceCount = 1;
        lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(&mReceiverQueue, 0, KI_FX_BUNDLE_POOL, "particle_description_collection");
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_WAIT_DESCRIPTIONS:
        meInitialLoadStage = E_LOADSTAGE_WAIT_DESCRIPTIONS;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE)
            {
                const AcquireResponse* lpResponse = static_cast<const AcquireResponse*>(lpEvent);
                if (lpResponse->GetEventId() != 0)
                {
                    CGS_FAIL_AT("Invalid event id\n", CGS_ARTIST_FILE, 3014);
                }
                else
                {
                    CgsResource::ResourceHandle lHandle = lpResponse->GetHandle();
                    mDescriptionCollection = lHandle;
                }
            }
        }
        // fall through

    case E_LOADSTAGE_ACQUIRE_MESH_COLLECTIONS:
        meInitialLoadStage = E_LOADSTAGE_ACQUIRE_MESH_COLLECTIONS;
        miResourceCount = 0;
        for (s32 lnCount = 0; lnCount < Native::eDebrisArray_Max; ++lnCount)
        {
            lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(&mReceiverQueue, miResourceCount++, KI_FX_BUNDLE_POOL, maDebris[lnCount].Params()->mpMeshCollectionName);
        }
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_WAIT_MESH_COLLECTIONS:
        meInitialLoadStage = E_LOADSTAGE_WAIT_MESH_COLLECTIONS;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            // No check of the event id here or in stage 8 (0x8229CFDC, 0x8229D15C): it indexes the debris arrays.
            if (liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE)
            {
                const AcquireResponse* lpResponse = static_cast<const AcquireResponse*>(lpEvent);
                CgsResource::SafeResourceHandle<BrnVFXMeshCollection> lHandle = static_cast<const CgsResource::SafeResourceHandle<BrnVFXMeshCollection>&>(lpResponse->GetHandle());
                maDebris[lpResponse->GetEventId()].AcquireMeshCollection(lHandle);
            }
        }
        // fall through

    case E_LOADSTAGE_ACQUIRE_MESH_TEXTURES:
        meInitialLoadStage = E_LOADSTAGE_ACQUIRE_MESH_TEXTURES;
        miResourceCount = 0;
        for (s32 lnCount = 0; lnCount < Native::eDebrisArray_Max; ++lnCount)
        {
            const char* lpTextureName = maDebris[lnCount].GetTextureName();
            lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(&mReceiverQueue, miResourceCount++, KI_FX_BUNDLE_POOL, lpTextureName);
        }
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_WAIT_MESH_TEXTURES:
        meInitialLoadStage = E_LOADSTAGE_WAIT_MESH_TEXTURES;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE)
            {
                const AcquireResponse* lpResponse = static_cast<const AcquireResponse*>(lpEvent);
                const CgsResource::SafeResourceHandle<renderengine::Texture> lHandle = static_cast<const CgsResource::SafeResourceHandle<renderengine::Texture>&>(lpResponse->GetHandle());
                maDebris[lpResponse->GetEventId()].AcquireTexture(lHandle);
            }
        }
        // fall through

    case E_LOADSTAGE_ACQUIRE_TEXTURES:
        meInitialLoadStage = E_LOADSTAGE_ACQUIRE_TEXTURES;
        miResourceCount = 0;
        for (u32 luEntry = 0; luEntry < mTextureNameMap->GetEntryCount(); ++luEntry)
        {
            lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(&mReceiverQueue, miResourceCount++, KI_FX_BUNDLE_POOL, mTextureNameMap->GetEntries()[luEntry].mpGDBTextureName);
        }
        mReceiverQueue.Clear();
        // fall through

    case E_LOADSTAGE_WAIT_TEXTURES:
        meInitialLoadStage = E_LOADSTAGE_WAIT_TEXTURES;
        if (mReceiverQueue.GetLength() < miResourceCount)
        {
            break;
        }
        for (liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize); lpEvent; liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE)
            {
                const AcquireResponse* lpResponse = static_cast<const AcquireResponse*>(lpEvent);
                if (static_cast<u32>(lpResponse->GetEventId()) < mTextureNameMap->GetEntryCount())
                {
                    const CgsResource::SafeResourceHandle<renderengine::Texture> lHandle = static_cast<const CgsResource::SafeResourceHandle<renderengine::Texture>&>(lpResponse->GetHandle());

                    // The texture goes to everything that names its entry: the Lion renderer, the sparks, the trails and
                    // the simple particles.
                    mLionRenderer.AcquireTexture(mTextureNameMap->GetEntries()[lpResponse->GetEventId()].muHashedLionTextureName, lHandle);
                    for (int lnCount = 0; lnCount < Native::eSparkArray_Max; ++lnCount)
                    {
                        if (mTextureNameMap->GetEntries()[lpResponse->GetEventId()].muHashedLionTextureName == TextureNameMap::Entry::HashString(maSparks[lnCount].GetTextureName()))
                        {
                            Native::SparkArray::AcquireTexture(lHandle, static_cast<Native::ESparkArrayID>(lnCount));
                        }
                    }
                    mTrailSystem.AcquireTexture(mTextureNameMap->GetEntries()[lpResponse->GetEventId()].muHashedLionTextureName, lHandle);
                    for (int lnCount = 0; lnCount < Native::eParticleArray_Max; ++lnCount)
                    {
                        maSimpleParticles[lnCount].AcquireTexture(mTextureNameMap->GetEntries()[lpResponse->GetEventId()].muHashedLionTextureName, lHandle, static_cast<Native::ENativeParticleType>(lnCount));
                    }
                }
            }
        }
        for (int lnCount = 0; lnCount < Native::eParticleArray_Max; ++lnCount)
        {
            CGS_ASSERT_AT(maSimpleParticles[lnCount].IsReady() == true, "Missing Native Particle Texture. Did you forget to include it in the Native Lion Effect ?", CGS_ARTIST_FILE, 3197);
        }
        // fall through

    case E_LOADSTAGE_LOAD_PROP_COLLISIONS:
        meInitialLoadStage = E_LOADSTAGE_LOAD_PROP_COLLISIONS;
        miResourceCount = 0;
        mReceiverQueue.Clear();
        lpOutputBuffer->GetResourceRequestInterface()->LoadPropPhysics(&mReceiverQueue, E_LOADSTAGE_LOAD_PROP_COLLISIONS, KI_PROP_PHYSICS_POOL);
        // fall through

    case E_LOADSTAGE_WAIT_PROP_COLLISIONS:
        meInitialLoadStage = E_LOADSTAGE_WAIT_PROP_COLLISIONS;
        if (mReceiverQueue.GetLength() < 1)
        {
            break;
        }
        {
            mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const BrnResource::GameDataIO::GetPropPhysicsResponse* lpGetPropPhysicsResponse = reinterpret_cast<const BrnResource::GameDataIO::GetPropPhysicsResponse*>(lpEvent);
            mPropCollisions.SetPropDataResource(lpGetPropPhysicsResponse->GetPropPhysicsObjectHandle());
            mPropCollisions.Initialise();
            mReceiverQueue.Clear();
        }
        // fall through

    case E_LOADSTAGE_DONE:
        lpOutputBuffer->UnlockForWrite();
        return true;

    default:
        CGS_FAIL_AT("Invalid load stage\n", CGS_ARTIST_FILE, 3246);
        break;
    }

    lpOutputBuffer->UnlockForWrite();
    return false;
}

// =========================================================================================
// Update  @0x822817D8 -- once per simulation sub-step, from EffectsModule::Update.
//
// ⚠ THE ARGUMENT TRAP. The DWARF signature is `Update(float32_t, float32_t, float32_t,
// const Camera*)`. On PPC each f32 argument ALSO consumes a GPR slot, so the camera does
// NOT arrive in r4 -- it arrives in **r7** (`mr r30, r7` in the prologue). Hex-Rays renders
// the pair as `(int a1, double a2, double a3, double a4, int a5, ...)`, i.e. it invents
// parameters; the register decode is what settles it.
//
// ⚠ THE TWO TIME LANES, SETTLED FROM THE ASM (the predecessor flagged them unresolved):
//     0x82281878  stfsx f31, r31, 0x8E08   ->  mfCurrentTime      = rate * arg2   ASSIGNED
//     0x8228185C..70  lfs/fadds/stfs 0x8E0C ->  mfCurrentTimeStep += rate * arg1   ACCUMULATED
//     0x82281868  stfsx f30, r31, 0x8E10   ->  mfTimeStepMultiplier = arg3
// The names look inverted, and they are not: HandleWheels @0x82296E3C reads
// `lfsx f2, r11, 0x8E08` as AddTrailSegment's `lrCurrentTime`, so +0x08 IS the trail clock,
// and the DWARF order (mpParticleModule, muCurrentFrame, mfCurrentTime, mfCurrentTimeStep,
// mfTimeStepMultiplier) puts mfCurrentTime at +0x08. The accumulator at +0x0C is the UPDATE
// FRAME's sum of scaled sub-steps: ParticleModule::StartOfFrame (inline, ParticleModule.h),
// inlined into BrnGameModule::OnStartOfUpdateFrame @0x823A8BB0, clears it at the start of every
// update frame (`stfsx f0(0.0), r11, r9` with r9 = 0x88194C = the particle module's +0x8E0C in
// the game module), and GenerateRenderRequests / PreRenderUpdate publish it as the frame's step.
// ⛔ CORRECTED 2026-09-25 (FX-CRASHVFX): this banner used to say NOTHING clears it -- the searches
// looked module-relative (GenerateRenderRequests, PreRenderUpdate, EndOfFrame) and the clear is a
// game-module-relative store.
// =========================================================================================
void ParticleModule::Update(f32 lfTimeStep, f32 lfTime, f32 lfTimeStepMultiplier,
                            const BrnDirector::Camera::Camera* lpCamera)
{
    const f32 lfAdjustedTimeStep    = mfSimulationRate * lfTimeStep;   // DWARF :730
    const f32 lfAdjustedCurrentTime     = mfSimulationRate * lfTime;       // f31

    // `*mpLionCurrentTime = (s32)(lfAdjustedCurrentTime * 3000.0f)` -- fmuls/fctiwz/stfiwx, no null test
    // (ARTIST 0x822817F8..0x82281834): cTime::SetTimeSeconds, DWARF cTime.h:59.
    mpLionCurrentTime->SetTimeSeconds(lfAdjustedCurrentTime);

    lpCamera->CopyToCgsCamera(&mRenderData.mCgsCamera);
    mRenderData.mfCurrentTime        = lfAdjustedCurrentTime;           // +0x8E08
    mRenderData.mfCurrentTimeStep   += lfAdjustedTimeStep;       // +0x8E0C (accumulates)
    mRenderData.mfTimeStepMultiplier = lfTimeStepMultiplier;   // +0x8E10

    // The four 16-byte rows of the camera's transform into mCameraTransform (+0x8E20).
    mRenderData.mCameraTransform = lpCamera->GetTransform();

    // The flag word is rebuilt from scratch every step (`sth r10(0), 0(r6)` first).
    mRenderData.muFlags = 0;
    if (mbSparksEnabled)  mRenderData.muFlags  = ParticleRenderData::eRenderDataFlagRenderSparks; // = 2, not |=
    if (mbLionEnabled)    mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagRenderLion;   // 0x10
    if (mbDebrisEnabled)  mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagRenderDebris; // 4
    if (mbSimpleEnabled)  mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagRenderSimple; // 8
    // ⭐ THE TRAIL RENDER BIT. `ld r11,0x140(r30); rlwinm r11,r11,0,29,29` == camera state
    // flag bit 2; trails render when they are enabled AND that flag is CLEAR.
    if (mbTrailsEnabled && !lpCamera->GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_HIDE_PLAYER))
        mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagRenderTrails;                   // 0x20

    // `rlwinm r11,r11,0,25,25` == camera state flag bit 6 -> latch mbHasCameraSwitched.
    if (lpCamera->GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_NEW_THIS_FRAME))
        mbHasCameraSwitched = true;

    // Slow motion: the camera's +0x104 sim time scale, through TWO predicates ORed together
    // (0x822819A0..0x822819F8, the scale re-loaded for the second at 0x822819D0):
    //   p1 = (scale > 1/30) && (scale <= 2/7)   `fcmpu ; ble` to r11 = 0, then `fcmpu ; ble` keeping r11 = 1 --
    //                                           the takedown slow-motion band; a NaN fails its first test
    //   p2 = !(scale > 1/30)                    `li r11, 1 ; fcmpu ; ble` -- the ultra slow-motion arm; `ble` is
    //                                           TAKEN on an unordered compare, so a NaN scale raises it
    // p1 || p2 raises IN_SLOW_MOTION: for any real scale that is scale <= 2/7, and a NaN raises it too.
    // CORRECTED 2026-09-25 (FX-CRASHVFX): this read `!(p1) || scale <= 1/30` -- the band INVERTED, so the bit was set
    // at every scale above 2/7 (normal driving: every [spark] ladder line showed flags 0xBE) and cleared in takedown
    // slow motion (flags 0x3E at rdt 0.00476, scratch/bugtest/runs/fxcrashvfx_showers_noframes/20260925_065746).
    // The scale (camera +0x104) is read again for the second predicate (lfs at 0x822819D0), so the
    // accessor is evaluated in each expression. 1/30 and 2/7 are flt_8200DB9C / flt_8200DBA0.
    // The two predicates are CameraEffects::IsUsingNormalSloMo / IsUsingSuperSloMo, which DWARF's call list for Update
    // names (the scale is read afresh by each: the camera's effects block is a const member of the camera).
    if (lpCamera->GetEffects().IsUsingNormalSloMo() || lpCamera->GetEffects().IsUsingSuperSloMo())
    {
        mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagInSlowMotion;   // 0x80
    }
}

// =========================================================================================
// StartLionEffect  @0x82289F50
//   Resolve luNameHash against the description collection, claim the next free playing-effect
//   slot (round-robin from muUpdateThreadNextLionEffect, 128 tries), stamp it and return its
//   handle. Returns KU_HANDLE_INVALID when the module is suspended, the description is
//   missing, or every slot is in use.
// =========================================================================================
u32 ParticleModule::StartLionEffect(const u32 luHashedName, const char* const lpNameForDebug, const u32 luWorldIndex)
{
    // `lbzx r11, r30, 0x8DF4 ; bne` straight to the `li r3, -1` exit (ARTIST 0x82289F78..0x82289F80).
    if (mbPlayingEffectsSuspended)
        return LionEffect::KU_HANDLE_INVALID;

    // ---- the description lookup: DWARF ParticleModule.cpp:1809 lpChosenDescription, :1811 pTable,
    // :1812 luTableSize, :1813 uIndex. GetTable() / GetTableSize() each go through the handle's
    // operator-> (two calls to 0x822867E0 at 0x82289F8C / 0x82289F9C).
    cLionEffectDefinition* lpChosenDescription = 0;

    ParticleDescription** pTable = mDescriptionCollection->GetTable();
    u32 luTableSize = mDescriptionCollection->GetTableSize();
    for (u32 uIndex = 0; uIndex < luTableSize; ++uIndex)
    {
        if (pTable[uIndex]->muHashedGDBURI == luHashedName)
        {
            lpChosenDescription = pTable[uIndex]->mpLionEffectDefinition;
            break;
        }
    }

    // A miss fires the streamed assert (ARTIST bakes ParticleModule.cpp:1777; DWARF has the stream
    // at :1823, the older line numbering) and returns -1. The name goes through the stream's own
    // null-to-"<NULLSTRING>" operator<<(const char*) (inline at 0x8228A04C).
    if (lpChosenDescription == 0)
    {
        CGS_FAIL_STREAM_AT("ParticleModule: Couldn't locate lion effect description " << lpNameForDebug
                           << "Does the Particles Bundle need rebuilding ?\r\n",
                           CGS_ARTIST_FILE, 1777);
        return LionEffect::KU_HANDLE_INVALID;
    }

    // ---- claim a playing-effect slot ----------------------------------------------
    // Round-robin from muUpdateThreadNextLionEffect over the 128 slots, skipping any whose
    // ePPEFlagInUse bit is set; the cursor wraps with `& 0x7F` (ARTIST 0x8228A09C..0x8228A0D8).
    // The claim returns from inside the scan (ARTIST lays the stamp out after the exhausted-scan
    // assert and has two epilogues in it); an exhausted scan falls into the assert (:1821).
    for (u32 luTries = 0; luTries < KU_MAX_PLAYING_EFFECTS; ++luTries)
    {
        LionEffect& lrSlot = maPlayingEffects[muUpdateThreadNextLionEffect];
        if ((lrSlot.muFlags & LionEffect::EPPE_FLAG_IN_USE) == 0)
        {
            // The stamp, store for store (asm 0x8228A14C..):
            //   slot+0x08 = the resolved definition,  slot+0x04 = the name hash,
            //   slot+0x5C = the world index,          slot+0x64 = 15 == InUse|Enabled|Changed|Create
            lrSlot.mpLionEffectDefinition = lpChosenDescription;
            lrSlot.muHashedName           = luHashedName;
            lrSlot.muWorldIndex           = luWorldIndex;
            lrSlot.muFlags                = static_cast<u16>(LionEffect::EPPE_FLAG_IN_USE
                                                           | LionEffect::EPPE_FLAG_ENABLED
                                                           | LionEffect::EPPE_FLAG_CHANGED
                                                           | LionEffect::EPPE_FLAG_CREATE);

            // ---- the death time ------------------------------------------------------
            // `f1 = 0.0; r3 = *(definition + 0x48); if (r3) f1 = cLionParticleEffect::GetDurationMax(r3);`
            // A negative duration is the "never ends" sentinel (an EMITTER_LIFE_INFINITE descriptor)
            // and takes the 1.0e10 branch; otherwise the death time is the Lion clock in seconds plus
            // the duration (cTime::GetTimeSeconds, DWARF cTime.h:64, inline at 0x8228A1B0..0x8228A1C8).
            f32 lfDurationMax = 0.0f;   // flt_82001CC0
            cLionParticleEffect* lpEffect = lpChosenDescription->mpParticles;
            if (lpEffect != 0)
                lfDurationMax = lpEffect->GetDurationMax();

            if (lpEffect != 0 && lfDurationMax < 0.0f)
            {
                lrSlot.mfEffectDeathTime = 1.0e10f;   // flt_82011E3C: a literal in .rdata (DWARF names no constant); the factor flt_82CDB018 is cTime::msfOneOverTicksPerSecond
                return lrSlot.muHandle;
            }

            lrSlot.mfEffectDeathTime = mpLionCurrentTime->GetTimeSeconds() + lfDurationMax;
            return lrSlot.muHandle;
        }

        muUpdateThreadNextLionEffect =
            (muUpdateThreadNextLionEffect + 1) & LionEffect::KU_HANDLE_INDEX_MASK;
    }

    CGS_FAIL_STREAM_AT("ParticleModule: No free effect instances available to play effect: "
                       << lpNameForDebug << "\r\n",
                       CGS_ARTIST_FILE, 1821);
    return LionEffect::KU_HANDLE_INVALID;
}

// =========================================================================================
// ResetSparkFrameData  @0x8227EAC8 -- BODIED 2026-09-06.
//
// ⭐ IT TAKES A TIMESTAMP, AND THE OLD DECLARATION DROPPED IT. The body never writes f1,
//    and SparkFrameDataSet::Reset's third argument IS f1 (`stfs f1, 0x80(r3)` /
//    `stfs f1, 0x84(r3)` per frame), so the caller's float passes straight through. Both
//    call sites supply it: ParticleModule::Prepare loads `lfs f1, flt_82001CC0` == 0.0
//    immediately before the call, and EffectsModule::Update hands it the frame time.
//    (This is the same shape as the CgsPerfMonCpu::AddMonitor artefact recorded in
//    9e13eb91, read the other way round: Hex-Rays showed no float parameter at all
//    because the value is only forwarded, never used.)
//
// ⭐ THE "UN-RECOVERED RODATA CONSTANT VECTORS" ARE THE IDENTITY. The old note called
//    unk_82181510/20/30 unrecoverable; they sit in plain initialised .rdata and read
//    (0,1,0,0) / (0,0,1,0) / (0,0,0,1), and `rw::math::vpu::detail::gIVector` at
//    0x82181500 immediately before them reads (1,0,0,0). Together they ARE
//    Matrix44::SetIdentity(). The view argument is built on the stack out of four
//    hand-written rows -- (1,0,0,0) (0,1,0,0) (0,0,1,0) (0,0,0,0) -- which is exactly
//    Matrix44Affine::SetIdentity(). So both matrices are identities and the whole
//    16-instruction constant-building preamble collapses to the two SetIdentity calls the
//    original source must have written.
// =========================================================================================
void ParticleModule::ResetSparkFrameData(f32 lfTimeStamp)
{
    rw::math::vpu::Matrix44Affine lViewMatrix;
    lViewMatrix.SetIdentity();

    rw::math::vpu::Matrix44 lProjectionMatrix;
    lProjectionMatrix.SetIdentity();

    mParticleRenderJobDataSparks.mSparkFrameDataSet.Reset(lViewMatrix, lProjectionMatrix, lfTimeStamp);   // this + 151600
    mParticleRenderJobDataParticles.mSparkFrameDataSet.Reset(lViewMatrix, lProjectionMatrix, lfTimeStamp);   // this + 154928
}

}   // namespace BrnParticle

#undef CGS_ARTIST_FILE
