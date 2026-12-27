#ifndef GAMESOURCE_EFFECTS_PARTICLES_PARTICLEMODULE_H
#define GAMESOURCE_EFFECTS_PARTICLES_PARTICLEMODULE_H

#include "types.hpp"
#include "SDKs/EATech/eajobs/job.h"
#include "GameSource/Jobs/ParticleRender/ParticleRender.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/ext-include/GameStructs/cTime.h"   // cTime (mpLionCurrentTime); its 3000.0f is in every unit with this header (0x8201484C, 0x820BA774)
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRender/LionBatch.h"
#include "rw/math/vpu/types.h"   // rw::math::vpu::Matrix44Affine
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h" // CgsModule::ModuleSingleBuffered (the base; vtable + the two RWMutexes the ctor constructs inline via its DataBuffers)
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h" // CgsModule::EventReceiverQueue<16384,16> (mReceiverQueue)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h" // CgsResource::SafeResourceHandle<T>
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                 // CgsNumeric::Random (mRandom, BY VALUE)
#include "SDKs/Packages/Lion/Final/Allocator/include/CoreAllocator/ITaggedAllocator.h" // EA::Allocator::ITaggedAllocator (IInternalAllocator's base)
#include "GameShared/GameClasses/Graphics/CgsCamera.h"   // CgsGraphics::Camera (ParticleRenderData::mCgsCamera, BY VALUE)
#include "SharedClasses/Graphics/TextureNameMapResourceType.h"         // BrnParticle::TextureNameMap (mTextureNameMap handle target)
#include "GameSource/Effects/Particles/LionParticleRender.h"           // BrnParticle::LionParticleRender (mLionRenderer, BY VALUE)
#include "GameSource/Effects/Particles/EffectsVertexBufferManager.h"   // EffectsVertexBufferManager (x3, BY VALUE)
#include "GameSource/Effects/Particles/Native/FXBuckets.h"             // BrnParticle::FXBucketManager (mBucketManager, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnIm3dSkidsRenderer.h"  // BrnGraphics::Im3dSkidsRenderer (mSkidsRenderer, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnIm3dTexPlusLighting.h" // BrnGraphics::Im3dTexPlusLighting (mWorldTexRenderer, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnIm3dSmokeRenderer.h"   // BrnGraphics::Im3dSmokeRenderer (mSmokeRenderer, BY VALUE)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"          // CgsGraphics::Im3d (mImmediateModeRenderer, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnLionBlendRenderer.h"   // BrnGraphics::LionBlendRenderer (mLionImmediateModeRenderer, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnTrailSystem.h"        // BrnParticle::Native::TrailSystem (mTrailSystem, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnDebrisRenderer.h"     // BrnParticle::Native::BrnDebrisRenderer (mDebrisRenderer, BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnDebrisArray.h"        // BrnParticle::Native::BrnDebrisArray (maDebris[5], BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnDebrisArrayLite.h"    // DebrisUpdateJobData (maDebrisUpdateJobData[5], BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnSimpleParticleRenderer.h" // BrnParticle::Native::BrnSimpleParticleRenderer (BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnSimpleParticleArray.h"    // BrnParticle::Native::BrnSimpleParticleArray (maSimpleParticles[13], BY VALUE)
#include "GameSource/Effects/Particles/Native/BrnSparkRenderer.h"          // SparkRenderer / SparkArray / SparkFrameDataSet (BY VALUE)
#include "GameSource/Effects/Particles/BrnParticleModuleIO_EventTypes.h"   // the inter-thread event records + InterThreadEventQueue<16384> (BY VALUE)
#include "GameSource/Effects/Props/PropCollisions.h"                     // BrnEffects::PropCollisions (mPropCollisions, BY VALUE)
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT_AT (GetLionEffect, header-inline)
#include "GameSource/Effects/Particles/BrnParticleDescription.h"                // ParticleDescription::HashString (StartLionEffect(const char*, u32))
// ARTIST bakes this header's path into GetLionEffect's assert.
#define CGS_ARTIST_PARTICLEMODULE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\Particles/ParticleModule.h"

namespace CgsMemory { class HeapMalloc; }   // GameShared/GameClasses/Memory/CgsHeapMalloc.h (fwd; avoids a cross-module include cycle)
namespace renderengine { class Texture; }   // ParticleRenderData::mpEnvironmentMap (pointer-only)
namespace BrnResource { namespace GameDataIO { class AllocatorList; } }   // Prepare's allocator list (pointer-only)
namespace BrnGame { struct DispatchThreadInputBuffer; }                  // GenerateRenderRequests / PreRenderUpdate target (pointer-only)
namespace BrnDirector { namespace Camera { struct Camera; } }              // Update's camera (pointer-only)
struct cMatrix; // Lion SDK matrix (LionEffect::LionMatrixConvert)
struct cLionEffectInstance;   // LionEffect.h -- mapDispatchThreadLionEffects (pointer-only here)
struct cLionEffectDefinition; // LionEffect.h -- LionEffect::mpLionEffectDefinition (pointer-only here)
namespace BrnParticle { namespace ParticleIO { struct PrepareOutputBuffer; } }   // ParticleModuleIO.h (the prepare payload; pointer-only here)
namespace BrnParticle { namespace ParticleIO { struct DispatchInputBuffer; } }    // ParticleModuleIO.h (the dispatch payload; pointer-only here)

// ============================================================================
// GameSource/Effects/Particles/ParticleModule.h
//
// BrnParticle::ParticleModule and its per-playing-effect record BrnParticle::
// LionEffect. Shape recovered from the DecFIGS DWARF
// (GameSource/Effects/Particles/ParticleModule.h) and gated on the ARTIST ledger.
//
//   * LionEffect - a playing effect slot. Verified offsets from the ARTIST asm
//     (GetLionEffect 0x82278380 + the BrnEffectsDebugComponent junkyard funcs):
//       +0x00 muHandle, +0x10 mTransform (the affine drawn by DrawAxis; its
//       translation row is read at the +0x30/+0x34/+0x38 X/Y/Z), +0x64 muFlags.
//     sizeof == 0x70 (the array stride the asm uses: 112 * (handle & 0x7F)).
//
//   * ParticleModule - a full CgsModule::ModuleSingleBuffered (its first two
//     stored words in the X360 ctor @0x827E2218 are the base ModuleSingleBuffered
//     vtable off_820CE500 then the derived ParticleModule vtable off_820D0400, and
//     it constructs the two EA::Thread::RWMutex members the base owns at +0x10 /
//     +0x118 == exactly the ModuleSingleBuffered base sub-object construction).
//
// LAYOUT MODEL (same discipline as BrnPhysics::PhysicsModule). Members are the DWARF's
// (ParticleModule.h:4-175), in the DWARF's order, typed with the committed type wherever
// one exists; the console byte offset each one was pinned at is given per member. The
// sub-objects that have NO reconstructed type yet (the Im3d family bar the skids
// renderer, the spark renderer + arrays, the Lion batch array, the EA::Jobs::Job jobs
// and their data, the two spawn-buffer headers) stay as correctly-named, asm-sized
// OPAQUE PLACEHOLDERS so that every ctor-touched offset lands where the X360 asm proves
// it. Each placeholder is FLAGGED; they fold into real members as those passes land.
// Console offsets are the 4-byte-pointer ABI; member access is by name, so the bodies
// are faithful regardless of host pointer width.
//
// 2026-09-02 (tyre-mark wave): the head of the object (the four stage / count words,
// the heap, the 16 KB receiver queue and the two resource handles that LoadFXBundle
// @0x8229C950 drives), the Lion renderer, the playing-effect bookkeeping, the render
// data record, the random generator, the enable bytes, the bucket manager, the three
// vertex-buffer managers, the debris / simple-particle families are typed by name.
// ============================================================================

namespace BrnParticle
{
    // [DIAG] NOT IN THE X360 BINARY. DELETE-WHEN-STABLE. Counters the spark probe prints.
    extern u32 gauSparkTestSpawnCalls;
    extern u32 gauSparkPrepareCount;
    // [DIAG] THE CONTACT-PRODUCER LADDER, ONE RUNG PER LINK, so a run that draws no spark says
    // WHICH link is at fault instead of only that none reached the screen. Every one of these is
    // a distinct failure the chain has actually had at some point:
    //   contactCalls  -- ProcessCarContactQueues ran at all (a stub, a gate, or no caller)
    //   hingedSeen    -- how many hinged-part contacts the queue held  (an empty producer)
    //   hingedTyped   -- ...of those, part type 84/85                  (the wrong part types)
    //   hingedStress  -- ...of those, past the 7.5 friction floor      (too gentle a scrape)
    //   sparkCalls    -- HandleSparkContacts entered
    //   sparkPosted   -- ...and AddEventSafe accepted the record       (a full/unconstructed queue)
    //   sparkRejected -- ...rejected by its own friction threshold
    //   eventsDrained -- records ProcessEventQueue pulled OUT of the dispatch buffer's copy
    //                    (0 here with sparkPosted > 0 convicts the PreRenderUpdate hand-off)
    //   lineSparks    -- SpawnSpark calls HandleSpawnSparksAlongLineEvent made
    //   showerSparks  -- SpawnSpark calls HandleSpawnSparkShowerFromPointEvent made (FX-CRASHVFX)
    // DELETE-WHEN-STABLE.
    extern u32 gauSparkContactQueueCalls;
    extern u32 gauSparkHingedSeen;
    extern u32 gauSparkHingedTyped;
    extern u32 gauSparkHingedStress;
    extern u32 gauSparkContactCalls;
    extern u32 gauSparkContactPosted;
    extern u32 gauSparkContactRejected;
    extern u32 gauSparkEventsDrained;
    extern u32 gauSparkLineSpawned;
    extern u32 gauSparkShowerSpawned;
    struct ParticleDescriptionCollection;   // SharedClasses/Graphics/ParticleDescriptionResourceType.h (handle target; pointer-only here)

    // A single playing LION (particle) effect slot. DWARF home ParticleModule.h:87.
    struct LionEffect
    {
        // Handle layout / per-effect flags (DWARF ParticleModule.h:90-100,184-187).
        static const u32 KU_HANDLE_INVALID    = 0xFFFFFFFFu;
        static const u32 KU_HANDLE_INDEX_MASK = 127u;   // handle & this -> slot index
        static const u32 KU_HANDLE_INCREMENT  = 128u;   // DWARF :99 -- the generation step StopLionEffect adds
        static const u32 KU_HANDLE_VALID_MASK = 0x7FFFFFFFu; // DWARF :100

        // muFlags bits (DWARF "ePPEFlag*").
        static const u16 EPPE_FLAG_IN_USE           = 1;
        static const u16 EPPE_FLAG_ENABLED          = 2;
        static const u16 EPPE_FLAG_CHANGED          = 4;
        static const u16 EPPE_FLAG_CREATE           = 8;
        static const u16 EPPE_FLAG_KILL             = 16;
        static const u16 EPPE_FLAG_OVERRIDE_VELOCITY= 32;

        const rw::math::vpu::Matrix44Affine& GetTransform() const { return mTransform; }

        // X360 0x82289908 (called per slot by ParticleModule::Construct @0x82294220 and by
        // StopLionEffect @0x8228A238 for a CREATE-flagged slot). Store-for-store: the four
        // identity rows into mTransform (+0x10..+0x4F), then +0x50/+0x54/+0x58 = 0.0 (the
        // velocity), +0x5C = 0 (muWorldIndex), +0x0C = 0.0 (mfStateBlendFactor), +0x64 = 0
        // (muFlags), +0x04/+0x08 = 0 (the name hash / definition slots). muHandle (+0x00)
        // is NOT touched -- the caller stamps it.
        // Defined in ParticleModule.cpp, where DWARF has it (ParticleModule.cpp: LionEffect::Construct).
        void Construct();

        // DWARF ParticleModule.cpp:247; inlined into ParticleModule::DispatchThreadUpdate (0x8229C840..0x8229C8B4).
        static void LionMatrixConvert(const rw::math::vpu::Matrix44Affine& lMatIn, cMatrix& lmatOut);

        // DWARF ParticleModule.h:107 SetEnabled(bool): ARTIST's OnJunkyardEffectEditChange 0x82287BF0 stores
        // `ori 6` (ENABLED | CHANGED) for true, and OnJunkyardEffectIndexChange 0x8227F4C0 `andi. 0xFFF9 ; ori 4`
        // for false (ENABLED and CHANGED cleared, then CHANGED set), the two arms with no shared tail. The PS3 line
        // table of the inlined copy (OnJunkyardEffectIndexChange, ParticleModule.h) gives the statement structure: line 111
        // alone for true (`ori r0,r0,6`), lines 115 and 116 for false (a mask, then `ori r0,r0,4`). ARTIST's mask is
        // 0xFFF9 where the PS3 build's is 0xFFFD, so the false arm clears both flags before CHANGED is set again.
        void SetEnabled(bool lbEnabled)
        {
            if (lbEnabled)
            {
                muFlags |= (EPPE_FLAG_ENABLED | EPPE_FLAG_CHANGED);
            }
            else
            {
                muFlags &= static_cast<u16>(~(EPPE_FLAG_ENABLED | EPPE_FLAG_CHANGED));
                muFlags |= EPPE_FLAG_CHANGED;
            }
        }

        // Set the effect's world transform and mark it CHANGED so the render pass re-reads it
        // (X360 UpdateVehicleEffectPositions/FireGlassEffect inline: store 4 rows to
        // mTransform@+0x10 then `muFlags |= EPPE_FLAG_CHANGED`).
        void SetTransform(const rw::math::vpu::Matrix44Affine& lrTransform)
        {
            mTransform = lrTransform;
            muFlags   |= EPPE_FLAG_CHANGED;   // 4
        }

        // DWARF ParticleModule.h:141 SetVelocity(Vector3), as EffectsModule::HandleShowtimeTrafficBounce inlines it
        // (0x82292EE0..0x82292F0C): the three lanes into the packed mVelocity (+0x50 / +0x54 / +0x58), then
        // `ori r11, r11, 0x24` -- CHANGED | OVERRIDE_VELOCITY. The call lists of its callers name
        // rw::math::vpu::VecFloatRef<VectorAxisX / Y / Z>::operatorfloat and rw::math::fpu::Vector3Template<float>::operator=:
        // the lanes are read as floats into a Vector3Template and that is assigned to mVelocity.
        void SetVelocity(rw::math::vpu::Vector3 lVelocity)
        {
            mVelocity = rw::math::fpu::Vector3Template<f32>(lVelocity.GetX(), lVelocity.GetY(), lVelocity.GetZ());
            muFlags    |= static_cast<u16>(EPPE_FLAG_CHANGED | EPPE_FLAG_OVERRIDE_VELOCITY);
        }

        // DWARF ParticleModule.h:148 SetStateBlendFactor(float32_t), inlined at 0x82292F50..0x82292F5C: +0x0C, then
        // muFlags |= CHANGED.
        void SetStateBlendFactor(f32 lfStateBlendFactor)
        {
            mfStateBlendFactor = lfStateBlendFactor;
            muFlags     |= EPPE_FLAG_CHANGED;
        }

        // DWARF ParticleModule.h, LionEffect::SetWorldIndex(uint32_t): ARTIST BoostStateMachine::SetWorldIndex 0x82280578 expands it.
        void SetWorldIndex(u32 luWorldIndex)
        {
            muWorldIndex = luWorldIndex;
            muFlags     |= EPPE_FLAG_CHANGED;
        }

        u32 muHandle;                              // +0x00 - the handle this slot holds (DWARF :191)
        // +0x04 / +0x08 -- DWARF :193 uint32_t muHashedName and :194 cLionEffectDefinition*
        // mpLionEffectDefinition; ARTIST StartLionEffect @0x82289F50 stores the hash and the
        // description's definition there (stw r29, 0x53F4 / stw r7, 0x53F8).
        u32 muHashedName;                          // +0x04
        cLionEffectDefinition* mpLionEffectDefinition; // +0x08
        f32 mfStateBlendFactor;                    // +0x0C - DWARF :196 (BoostStateMachine
                                                   //         SetBlendValue stores here; +0x53FC)
        rw::math::vpu::Matrix44Affine mTransform;  // +0x10 - the effect's world transform
        // +0x50 -- NAMED 2026-09-05 from the DWARF (ParticleModule.h:200), which types it
        // `SmoothStep::Vector3 mVelocity`: a PACKED three-float vector, 12 bytes, not a 16-byte
        // lane register -- which is exactly the span the old `u8 mPad50[0x0C]` occupied and what
        // puts muWorldIndex on +0x5C. ParticleModule::DispatchThreadUpdate @0x8229C5F0 reads the
        // three lanes individually (`*(v11+60)/+64/+68`) into a stack vector before pushing them
        // onto the locator, which is what a packed 3-float forces.
        rw::math::fpu::Vector3Template<f32> mVelocity;  // +0x50  DWARF h:200 SmoothStep::Vector3
        u32 muWorldIndex;                          // +0x5C - world index (SetWorldIndex stores
                                                   //         here; slot +0x5C / module +0x544C)
        // +0x60 -- StartLionEffect's expiry stamp (`*(v19 + 21584) = 1.0e10` for an endless
        // effect, else `lionCurrentTime * flt_82CDB018 + GetDurationMax()`).
        f32 mfEffectDeathTime;                          // +0x60
        u16 muFlags;                               // +0x64 - ePPEFlag* bitmask
    };

    // BrnParticle::IInternalAllocator -- ParticleModule's private EA::Allocator::
    // ITaggedAllocator front-end onto a CgsMemory::HeapMalloc (DWARF home
    // ParticleModule.cpp:108). The Lion runtime (cLionBlockAlloc / LionSmallAlloc)
    // allocates through an EA::Allocator::ITaggedAllocator*; this class is the
    // concrete adapter ParticleModule hands it, forwarding onto mpHeapMalloc.
    //
    // ITaggedAllocator supplies the primary ICoreAllocator and the secondary
    // IAllocator at this+4. The ARTIST derived vtables are 0x82011E14 and
    // 0x82011E00 respectively. Free and the deleting destructor adjust `this`
    // when entered through the secondary table.
    class IInternalAllocator : public EA::Allocator::ITaggedAllocator
    {
    public:
        // Inlined into ParticleModule::Prepare (0x8229BFC4..0x8229BFE8): the two vtable pointers, then the heap.
        IInternalAllocator(CgsMemory::HeapMalloc* lpHeapMalloc)
            : mpHeapMalloc(lpHeapMalloc)
        {
        }

        // The destructor is compiler-generated (DWARF ParticleModule.cpp:108 gives it the class's own line and no
        // body): ARTIST's deleting destructor 0x822898A0 and the IAllocator adjustor 0x82289890 are its emitted
        // forms. The module owns mpHeapMalloc.

        // ITaggedAllocator overrides. BODIED 2026-09-03 in
        // ParticleModule_InternalAllocator.cpp -- see that file for the vtable that names
        // them and the corrected note. (This used to say they were unattested and that a
        // faithful body would need a guessed tag->alignment mapping. Both were wrong:
        // Alloc @0x82289810 is a ledger row with pseudocode, and the console maps nothing --
        // the tagged form ignores its tag list and passes a literal 16.)
        virtual void* Alloc(size_t anSize, const char* apName, u32 auFlags) ;
        virtual void* Alloc(size_t anSize, const char* apName, u32 auFlags,
                            u32 auAlign, u32 auAlignOffset) ;
        virtual void* Alloc(size_t anSize, const EA::TagValuePair& arTags) ;

        // X360 0x822898A0 (adjustor{4} thunk @0x82289898 tail-calls this).
        virtual void  Free(void* apData, size_t anSize) ;

        // AddRef/Release: DECLARE-ONLY (not X360-ledger-attested for this TU).
        virtual s32   AddRef() ;
        virtual s32   Release() ;

    private:
        CgsMemory::HeapMalloc* mpHeapMalloc;   // ParticleModule.cpp:155 -- the backing heap
    };

    // The particle / LION effects module -- a full CgsModule::ModuleSingleBuffered.
    struct ParticleModule : public CgsModule::ModuleSingleBuffered
    {
        // GetLionEffect asserts (handle & 0x7F) < this before indexing maPlayingEffects.
        // X360 immediate 0x80 (GetLionEffect 0x82278380 asm: cmplwi r30,0x80).
        static const u32 KU_MAX_PLAYING_EFFECTS = 128;
        static const u32 KU_NUM_DEBRIS_ARRAYS   = 5;    // DWARF maDebris[5]
        static const u32 KU_NUM_SIMPLE_ARRAYS   = 13;   // DWARF maSimpleParticles[13]
        static const u32 KU_NUM_SPARK_ARRAYS    = 4;    // DWARF maSparks[4] (eSparkArray_Max)

        // DWARF ParticleModule.h:4-13 -- the four stage / count words the lifecycle drives.
        enum EPrepareStage      { E_PREPARESTAGE_START = 0, E_PREPARESTAGE_MANAGER = 1, E_PREPARESTAGE_LOADING = 2, E_PREPARESTAGE_DONE = 3 };
        enum EReleaseStage      { E_RELEASESTAGE_START = 0, E_RELEASESTAGE_MANAGER = 1, E_RELEASESTAGE_DONE = 2 };
        // LoadFXBundle @0x8229C950's stage ladder (the switch's case labels; the DWARF names
        // the enum, the X360 body is the authority for the values and the order):
        //   0/1 load the bundle -> 2 wait -> 13 acquire vfx_props_collection -> 14 wait ->
        //   3 acquire texture_name_map -> 4 wait -> 9 acquire particle_description_collection ->
        //   10 wait -> 5 acquire the 5 mesh collections -> 6 wait -> 7 acquire their textures ->
        //   8 wait -> 11 acquire every name-map texture -> 12 wait + bind -> 17 load the prop
        //   VFX collisions -> 18 wait + bind -> 19 done.
        enum EInitialLoadStage
        {
            E_LOADSTAGE_START                     = 0,
            E_LOADSTAGE_LOAD_BUNDLE               = 1,
            E_LOADSTAGE_WAIT_BUNDLE               = 2,
            E_LOADSTAGE_ACQUIRE_TEXTURE_NAME_MAP  = 3,
            E_LOADSTAGE_WAIT_TEXTURE_NAME_MAP     = 4,
            E_LOADSTAGE_ACQUIRE_MESH_COLLECTIONS  = 5,
            E_LOADSTAGE_WAIT_MESH_COLLECTIONS     = 6,
            E_LOADSTAGE_ACQUIRE_MESH_TEXTURES     = 7,
            E_LOADSTAGE_WAIT_MESH_TEXTURES        = 8,
            E_LOADSTAGE_ACQUIRE_DESCRIPTIONS      = 9,
            E_LOADSTAGE_WAIT_DESCRIPTIONS         = 10,
            E_LOADSTAGE_ACQUIRE_TEXTURES          = 11,
            E_LOADSTAGE_WAIT_TEXTURES             = 12,
            E_LOADSTAGE_ACQUIRE_VFX_PROPS         = 13,
            E_LOADSTAGE_WAIT_VFX_PROPS            = 14,
            E_LOADSTAGE_LOAD_PROP_COLLISIONS      = 17,
            E_LOADSTAGE_WAIT_PROP_COLLISIONS      = 18,
            E_LOADSTAGE_DONE                      = 19,
        };

        // ==============================================================================
        // THE TWO IO PAYLOADS THIS MODULE EXCHANGES WITH THE DISPATCH THREAD.
        //
        // They live HERE because the DWARF nests both inside this struct --
        // references/DecFIGS/dwarfdump/GameSource/Effects/Particles/ParticleModule.h,
        // `struct DispatchThreadUpdateData` at ParticleModule.h:565 and
        // `struct ParticleRenderData` at :576, both inside `struct ParticleModule` -- and
        // because BrnGame::DispatchThreadInputBuffer's DWARF spells its two members with the
        // fully-qualified nested names `BrnParticle::ParticleModule::DispatchThreadUpdateData`
        // and `...::ParticleRenderData`.
        // ==============================================================================

        // DWARF ParticleModule.h:565-571. RECOVERED 2026-09-05 (the boost-exhaust wave); it was a
        // one-byte opaque placeholder, and that placeholder was the reason nothing on this build
        // could ever create a Lion emitter -- it is the record ParticleModule::PreRenderUpdate
        // @0x82294760 fills and ParticleModule::DispatchThreadUpdate @0x8229C5F0 consumes, and
        // that pair is the ONLY route from a stamped maPlayingEffects slot to a live emitter.
        //
        // EVERY OFFSET BELOW IS AN INSTRUCTION IN ONE OF THOSE TWO BODIES:
        //   +0x00 mfCurrentTime         PreRenderUpdate `*v5 = *(this+36360)` (mRenderData+0x08)
        //   +0x04 mfCurrentTimeStep     `*(v5+4) = *(this+36364)`             (mRenderData+0x0C)
        //   +0x08 muChangedEffects      `*(v5+8) = 0` then `++*(v5+8)` per copied slot; and
        //                               DispatchThreadUpdate's loop bound `while (v10 < *(v8+8))`
        //   +0x10 mViewMatrix           four lvx128/stvx128 from this+36448 (mRenderData+0x60,
        //                               i.e. mCgsCamera.mView) into v5+16
        //   +0x50 mProjectionMatrix     four more from this+36512 (mCgsCamera.mProjection) into
        //                               v5+80
        //   +0x90 maChangedLionEffects  `112 * *(v5+8) + v5 + 144` -- the copy destination, and
        //                               DispatchThreadUpdate's `v11 = v7 + 164 + 112*n` cursor
        //                               (164 == 144 + 20, i.e. it walks from slot+0x14)
        // 0x90 + 128 * 0x70 == 0x3890, EXACTLY the console's gap between
        // DispatchThreadInputBuffer's mParticleData (+0x10) and mParticleRenderData (+0x38A0) --
        // which is the independent check that the member list is complete.
        //
        // ⚠ THE HOST RECORD IS BIGGER, AND THAT IS FINE HERE: LionEffect carries a pointer
        // (mpLionEffectDefinition), so it is 0x80 on the host against the console's 0x70, and this record
        // is 0x4090 rather than 0x3890. Nothing outside this pair addresses it -- both ends are
        // ours, both reach it BY NAME, and the enclosing buffer pins no byte offsets (see
        // BrnDispatchThreadInputBuffer.h's own note).
        struct DispatchThreadUpdateData
        {
            f32 mfCurrentTime;                          // DWARF :566
            f32 mfCurrentTimeStep;                      // DWARF :567
            u32 muChangedEffects;                       // DWARF :568
            u32 muPad0C;                                // (mViewMatrix is 16-aligned at +0x10)
            rw::math::vpu::Matrix44Affine mViewMatrix;  // DWARF :569
            rw::math::vpu::Matrix44 mProjectionMatrix;  // DWARF :570
            LionEffect maChangedLionEffects[KU_MAX_PLAYING_EFFECTS];   // DWARF :571
        };

        // DWARF ParticleModule.h:576-606 -- the render-side snapshot this module publishes
        // once a frame for the dispatch/render thread.
        //
        // OFFSET ATTESTATION: BrnRendererModule::Render @0x8240BFA8 reads exactly three of
        // these off the read-locked buffer (asm 0x8240DD04-0x8240DD0C): `lfs f1, 0xC(r24)` ==
        // mfCurrentTimeStep, `addi r4, r24, 0x60` == the camera VIEW matrix and
        // `addi r5, r24, 0xA0` == the camera PROJECTION matrix, handed to
        // MotionBlurState::Update. All three land on the layout below without a single
        // adjustment -- +0x0C is the fourth 4-byte scalar, +0x60 is where mCgsCamera starts
        // once mCameraTransform is 16-aligned at +0x20, and +0xA0 is mCgsCamera's own
        // m_projectionMatrix at its +0x40 (CgsCamera.h pins that offset with a static_assert).
        //
        // DecFIGS declares this type as 0x210/align16. The next dispatch member,
        // BrnCrashTriangleCache, is itself 128-aligned; it starts at +0x3B00.
        struct ParticleRenderData
        {
            // DWARF ParticleModule.h:579-586 -- the muFlags bits.
            static const u16 eRenderDataFlagCameraSwitched   = 1;
            static const u16 eRenderDataFlagRenderSparks     = 2;
            static const u16 eRenderDataFlagRenderDebris     = 4;
            static const u16 eRenderDataFlagRenderSimple     = 8;
            static const u16 eRenderDataFlagRenderLion       = 16;
            static const u16 eRenderDataFlagRenderTrails     = 32;
            static const u16 eRenderDataFlagReducedFrameRate = 64;
            static const u16 eRenderDataFlagInSlowMotion     = 128;

            ParticleModule*               mpParticleModule;      // DWARF :589 (guest +0x00)
            u32                           muCurrentFrame;        // DWARF :592 (guest +0x04)
            f32                           mfCurrentTime;         // DWARF :593 (guest +0x08)
            f32                           mfCurrentTimeStep;     // DWARF :594 (guest +0x0C) <- Update's f1
            f32                           mfTimeStepMultiplier;  // DWARF :595 (guest +0x10)
            rw::math::vpu::Matrix44Affine mCameraTransform;      // DWARF :597 (guest +0x20)
            CgsGraphics::Camera           mCgsCamera;            // DWARF :598 (guest +0x60;
                                                                 //   its mView @+0x60, mProjection @+0xA0)
            rw::math::vpu::Vector3        mvSunDirection;        // DWARF :601 (guest +0x1D0)
            rw::math::vpu::Vector3        mvSunColour;           // DWARF :602 (guest +0x1E0)
            rw::math::vpu::Vector3        mvAmbientColour;       // DWARF :603 (guest +0x1F0)
            u16                           muFlags;               // DWARF :604 (guest +0x200)
            const renderengine::Texture*  mpEnvironmentMap;      // DWARF :605 (guest +0x204)
            f32                           mfWhiteLevel;          // DWARF :606 (guest +0x208)
        };

        // ParticleModule() is implicit (DWARF h:1051 carries the struct's own line, no body).

        // ---- the module lifecycle (ParticleModule_Lifecycle.cpp) ----------------------------
        // X360 0x82294220 -- CgsModule::Module::Construct override (vtable slot 0 on the console).
        void Construct() ;
        // DWARF ParticleModule.h:431 `virtual void Destruct()`, X360 0x82289A80, the vtable's Destruct slot
        // (0x820D040C): the trail system's free-emitter stack is cleared, then the base Destruct runs.
        void Destruct() ;
        // DWARF :425 `bool Prepare(const AllocatorList*)` -- X360 0x8229BEA0. The heap / RW
        // allocators, the Im3d renderers, the Lion renderer, the buckets, the trail system,
        // the debris / simple-particle arrays. Returns false while still preparing.
        //   ⚠ TWO arguments. The ARTIST body never reads r5, but its ONLY call site does set it:
        //   EffectsModule::Prepare @0x8229E73C is `r4 = allocatorList; r5 = the "Particles"
        //   PrepareOutputBuffer; lwz r11,0x40(vtbl); bctrl`. The FIGS DWARF (:422) spells the
        //   same pair. PostPreparePrepare relies on it: it calls LoadFXBundle with r4 UNTOUCHED,
        //   i.e. the compiler forwarding its own second argument.
        virtual bool Prepare(const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                     ParticleIO::PrepareOutputBuffer* lpOutput);
        // DWARF :428 `virtual bool Release()` -- X360 0x822899D8, the module's release state machine
        // (meReleaseStage START / MANAGER -> cLionFX::DeInit + the base Release, DONE -> reset the stages).
        virtual bool Release();
        // X360 0x8229E5D0 -- the second prepare pass: drive LoadFXBundle until the bundle is bound.
        bool PostPreparePrepare(ParticleIO::PrepareOutputBuffer* lpOutput);
        // X360 0x8229C950 -- the 19-stage FX-bundle load ladder over lpOutput's request queue.
        bool LoadFXBundle(ParticleIO::PrepareOutputBuffer* lpOutput);
        // DWARF :434 `virtual void Update(float32_t, float32_t, float32_t, const Camera*)` --
        // X360 0x822817D8 (the render-data record + muFlags rebuild, once per sim sub-step).
        virtual void Update(f32 lfTimeStep, f32 lfTime, f32 lfTimeStepMultiplier, const BrnDirector::Camera::Camera* lpCamera);
        // X360 0x82294C30 -- the frame's end: latch mbStalled, then the trail system's buffer flip.
        void EndOfFrame(bool lbStalled);
        // DWARF ParticleModule.h:309 `void StartOfFrame();` -- INLINE, with no body of its own in the image:
        // BrnGameModule::OnStartOfUpdateFrame @0x823A8BB0 inlines it through EffectsModule::StartOfFrame as ONE
        // store, `lfs f0, flt_82001CC0 (0.0) ; stfsx f0, r11, r9` with r9 = 0x88194C = the particle module's
        // offset in the game module (0x878B40, OnEndOfUpdateFrame at 0x823DC378) + 0x8E0C. THE CLEAR OF THE TIME
        // STEP: Update adds every sim sub-step's scaled step to mRenderData.mfCurrentTimeStep (0x8228185C..
        // 0x82281870), and this zeroes it at the start of every UPDATE frame, so the record GenerateRenderRequests /
        // PreRenderUpdate publish carries the frame's SUM of sub-steps (0.0 on a frame that ran none).
        void StartOfFrame() { mRenderData.mfCurrentTimeStep = 0.0f; }
        // X360 0x8228A7C0 -- render thread, immediately BEFORE BuildLionVertexBuffers
        // (BrnRendererModule::Render @0x8240BFA8 :453-454 calls the pair under one gate).
        // Advances the spark motion-blur ring, retires the banks' expired buckets, flips and
        // locks both vertex buffers and submits the two native particle render jobs.
        void BeginParticleRenderJob(const ParticleRenderData& lrRenderData);
        void WaitOnParticleRenderJob(const ParticleRenderData& lrRenderData);
        // X360 0x8228AC20 -- render thread: the trail system's per-frame time + view-projection
        // (+ the Lion vertex buffers, carved out on PC -- see the .cpp).
        void BuildLionVertexBuffers(const ParticleRenderData& lrRenderData);
        // X360 0x8229AFD0 -- render thread: the trail strips (RenderTrails), debris, sparks, Lion.
        void RenderFullResParticles(const ParticleRenderData& lrRenderData);

        // ARTIST 0x82294A20: render the two simple batches around the Lion draw,
        // forwarding the original depth target to each simple-particle dispatch.
        void RenderQuarterResParticles(const ParticleRenderData& lrRenderData, CgsRenderTarget* lpZFadeRenderTarget);

        // ⭐⭐ THE TWO HALVES OF THE EFFECT HAND-OFF, and between them the ONLY route in the whole
        // program from a stamped maPlayingEffects slot to a live Lion emitter. Everything else on
        // the particle path -- StartLionEffect, the boost tags, the whole render closure -- is
        // inert without them, which is exactly what `[lionfx] Render: emitters live=0` measured.
        //
        // X360 0x82294760 -- the PRODUCER (update thread). Publish the frame's time, the camera's
        // view + projection, and every CHANGED playing slot into the dispatch buffer's
        // maChangedLionEffects, clearing CHANGED|CREATE on the slot as it copies. Called by
        // BrnEffects::EffectsModule::PreRenderUpdate @0x8227FE10 through the module vtable.
        virtual void PreRenderUpdate(BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInput);

        // X360 0x8229C5F0 -- the CONSUMER (dispatch thread). For every changed slot: destroy on
        // KILL, create on CREATE (TriggerRegister / ScalerRegister / LocatorRegister ->
        // cLionFX::EffectCreate), then push the slot's transform / velocity / scaler / world index
        // into the live instance's bindings. Called by EffectsModule::DispatchThreadUpdate
        // @0x8227FE88 through the module vtable.
        virtual void DispatchThreadUpdate(const BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInput);

        // ---- the inter-thread event drain (DWARF :576 / :585 / :588 / :591 / :594) ----------
        // X360 0x8229C418 -- walk the dispatch buffer's copy of the particle inter-thread event
        // queue and dispatch each record on its type id. Called by DispatchThreadUpdate, ahead of
        // the Lion effect loop. This is the only route from EffectsModule's contact drains to
        // SparkArray::SpawnSpark.
        void ProcessEventQueue(const CgsModule::VariableEventQueue<
                                   KI_PARTICLE_MODULE_INTERTHREAD_COMMAND_QUEUE_MEMSIZE, 16>* lpQueue,
                               const ParticleRenderData& lrRenderData);

        // ---- THE DEBRIS SIMULATION (DWARF :579 / :582) -----------------------------------------
        // X360 0x82289A98 (dispatch thread, straight after ProcessEventQueue): expire each array's
        // old buckets, then build one DebrisUpdateJobData per array with live buckets and run it.
        // The console hands the jobs to EA::Jobs::JobScheduler::AddJobs; this host runs them to
        // completion in place (see BrnDebrisArrayLite.h -- the ONLY scheduling difference).
        void BeginSimulateDebris(const BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInput);
        // X360 0x8227A1F0 (render thread, ahead of the debris pass): wait on the jobs Begin started
        // and reset the wait count to -1.
        void EndSimulateDebris(const ParticleRenderData& lrRenderData);

        // X360 0x8229A138 -- THE GRINDING-SPARK CONSUMER. Walk the contact's start->end segment
        // and launch mfNumSparks + 1 sparks off it (SpawnSparksAlongLine is inlined here).
        void HandleSpawnSparksAlongLineEvent(const SpawnSparksAlongLineEvent* lpEvent,
                                             const ParticleRenderData& lrRenderData);

        // X360 0x82299840 / 0x82299CC8 / 0x8229A660 -- the other three record handlers.
        void HandleSpawnSparksFromPointEvent(const SpawnSparksFromPointEvent* lpEvent,
                                             const ParticleRenderData& lrRenderData);
        void HandleSpawnSparkShowerFromPointEvent(const SpawnSparkShowerFromPointEvent* lpEvent,
                                                  const ParticleRenderData& lrRenderData);
        void HandleFireDebrisBurstEvent(const FireDebrisBurstEvent* lpEvent);

        // THE DEBRIS PRODUCER (update thread), body in ParticleModule_DebrisSpawn.cpp.
        // Append one debris record to the 32-entry spawn buffer (mDebrisSpawnBufferHeader /
        // mpDebrisSpawnBuffer) and, on the 32nd, publish the whole batch as a type-4 event.
        // Callers: EffectsModule::{HandleCrashingTrail, BurstAreaEmitParticles} and
        // JumpStateMachine::FireWheelDebris.
        // lvColour is only read for eDebrisArray_Coloured; every other type takes the colour
        // from its own preset.
        void SpawnDebris(const Vector3 lPoint, const Vector3 lVelocity, const Native::EDebrisArrayID leType,
                         const Vector3 lRotationAxis, const f32 lfSize, const f32 lfSpawnTime, const Vector4 lColour);

        // X360 0x82281A10 (DWARF ParticleModule.cpp:2083) -- THE SIMPLE-PARTICLE PRODUCER (dust,
        // impact smoke). Draws the record's rotational velocity from mRandom over the array's
        // authored rotation-speed range and writes one record into maSimpleParticles[leType]'s
        // REGULAR bank. Callers: EffectsModule::{ProcessRaceCarContacts,
        // ProcessCarDetatchedPartContacts, HandleCrashingTrail}.
        void SpawnSimple(Vector3 lvPosition,
                         Vector3 lvVelocity,
                         Native::ENativeParticleType leParticleType,
                         f32 lfSizeScale,
                         f32 lfSpawnTime,
                         f32 lfAlpha);

        // X360 0x82281AF0 (DWARF ParticleModule.h:497) -- THE TYRE-SMOKE PRODUCER. SpawnSimple's twin: one ring draw
        // over the array's authored rotation-speed range, scaled by the smoke layer's angular-velocity scale and
        // negated for the left-hand wheels, then one record into maSimpleParticles[leType]'s REGULAR bank at full
        // alpha. Its one caller is WheelStateMachine::FireNativeParticle @0x82288C30.
        void SpawnWheelSmoke(Vector3 lvPosition,
                             Vector3 lvVelocity,
                             Native::ENativeParticleType leParticleType,
                             f32 lfSizeScale,
                             f32 lfSpawnTime,
                             f32 lfAngularVelocityScale,
                             bool lbReverseRotation);

        // DWARF ParticleModule.h:488. Inlined in EffectsModule::HandleWheels (0x82296E20..0x82296E40).
        void AddTrails(Native::TrailEmitterData* lpEmitterData, s8 lu8TrailTypeID, const Vector3 lPoint, const Vector3 lNormal, f32 lfSkidStrength);

        // DWARF ParticleModule.h:560. Inlined in EffectsModule::HandleRaceCarRaceCarSparks (0x82290B2C..0x82290BB4).
        void SpawnSparksFromPoint(f32 lfCurrentTime,
                                  const Vector3 lPos,
                                  const Vector3 lVelocity,
                                  const Vector3 lNormal,
                                  Native::ESparkArrayID lType,
                                  f32 lrNumSparks,
                                  f32 lrHeightAboveGround,
                                  f32 lrVelocityInheritMin,
                                  f32 lrVelocityInheritMax,
                                  bool lbIsCrashRelated);

        // DWARF ParticleModule.h:566. Inlined in EffectsModule::HandleSparkContacts (0x82290974..0x82290A2C).
        void SpawnSparksAlongLine(f32 lfCurrentTime,
                                  const Vector3 lvStartPos,
                                  const Vector3 lvEndPos,
                                  const Vector3 lVelocity,
                                  Native::ESparkArrayID leSparkType,
                                  f32 lrNumSparks,
                                  f32 lrHeightAboveGroundOfStartPos,
                                  bool lbIsCrashing,
                                  f32 lfVelocityInheritanceMin,
                                  f32 lfVelocityInheritanceMax);

        // X360 0x8228AFC0 (DWARF ParticleModule.h:563) -- THE SPARK-SHOWER PRODUCER (update thread).
        // Packs its arguments into a type-2 SpawnSparkShowerFromPointEvent (0xA0 bytes) on the
        // inter-thread queue. Its one caller is EffectsModule::DoSparkShower @0x822920C0.
        // ABI: the transform by pointer (r4), the four vectors in v1..v4, the four floats in f1..f4
        // (eating r5..r8), the count in r9 and the spark array in r10.
        void SpawnSparkShowerFromPoint(const Matrix44Affine& lTransform,
                                       Vector4 lvLateralAngleMinMaxForwardAngleMinMax,
                                       Vector4 lvVelocityMinMaxInheritanceMinMax,
                                       Vector3 lvVelocityToInherit,
                                       Vector4 lvSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ,
                                       f32 lfCurrentTime,
                                       f32 lfGroundPositionY,
                                       f32 lfVelocityScaleSpeedThreshold,
                                       f32 lfReflectionAmount,
                                       u32 luNumToSpawn,
                                       Native::ESparkArrayID leSparkType);

        // X360 0x82289E70 (DWARF ParticleModule.h:569) -- THE DEBRIS-BURST PRODUCER (update thread).
        // A type-5 FireDebrisBurstEvent carrying a copy of the burst's debrisparams instance.
        // Callers: EffectsModule::{HandleBurstDebris, HandleShowtimeTrafficBounce}.
        void FireDebrisBurst(Vector3 lvSpawnPosition,
                             Vector3 lvCameraPosition,
                             Vector3 lvEmitterHalfExtents,
                             Vector3 lvVelocityToInherit,
                             f32 lfCurrentTime,
                             f32 lfScaleFactor,
                             const Attrib::Gen::debrisparams& lrDebrisParams,
                             Vector4 lvCarColour);

        // X360 0x82278380. Resolve a handle to its playing-effect slot, or NULL when the
        // slot has been recycled (its stored handle no longer equals luHandle).
        LionEffect* GetLionEffect(u32 luHandle);

        // X360 0x822867E0. Start the named LION effect (the caller precomputes the name
        // hash via ParticleDescription::HashString) at the given world index, returning the
        // new playing-effect handle. Own-TU body; declared here for the boost/jump machines.
        u32 StartLionEffect(u32 luNameHash, const char* lpcEffectName, u32 luWorldIndex);

        // DWARF ParticleModule.h:329 `uint32_t StartLionEffect(const char *, uint32_t)`, header-inline (the PS3 line
        // table puts its call at h:333): hashes the name and hands it to the three-argument overload, with the name as the
        // debug name. No ARTIST function of this shape exists; ParticleEffectHelper::StartEffect expands it.
        u32 StartLionEffect(const char* lpcEffectName, u32 luWorldIndex);

        // DWARF ParticleModule.h:457, header-inline (the PS3 line table puts its store at h:459).
        void SetSimulationRate(f32 lfSimulationRate) { mfSimulationRate = lfSimulationRate; }

        // X360 0x8228A238. Stop a playing LION effect, given its resolved slot pointer
        // (asserts the slot is non-NULL and in use). Body in ParticleModule.cpp.
        void StopLionEffect(LionEffect* lpEffect);

        // X360 0x8227EAC8. Stamp both spark-frame motion-blur rings with the identity view /
        // projection and lfTimeStamp. The timestamp is a REAL parameter -- the body never
        // writes f1 and forwards it to SparkFrameDataSet::Reset; ParticleModule::Prepare
        // passes 0.0 (`lfs f1, flt_82001CC0`) and EffectsModule::Update passes the frame
        // time (`fmr f1, f31`). See the .cpp.
        // DWARF ParticleModule.h:533, header-inline: ARTIST expands it in both of the effects module's loops
        // (0x8229E910..0x8229E9E0 and 0x8229EFC4..0x8229F084).
        void UpdateSparkParams(const Native::ESparkArrayID leType, const f32 lfGravity, const f32 lfBounceStrength, const f32 lfMotionBlurTime,
                               const f32 lfSparkRadius, const f32 lfDragDuration, const f32 lfDragInitialVelocityScale,
                               const f32 lfDragTerminalVelocityScale, const rw::math::vpu::Vector4 lvSparkColour1,
                               const rw::math::vpu::Vector4 lvSparkColour2, const rw::math::vpu::Vector4 lvSparkColour3,
                               const rw::math::vpu::Vector4 lvSparkColour4, const rw::math::vpu::Vector4 lvSparkLifetimes,
                               const char* lcTextureName)
        {
            maSparks[leType].UpdateParams(lfGravity, lfBounceStrength, lfMotionBlurTime, lfSparkRadius, lfDragInitialVelocityScale,
                                          lfDragTerminalVelocityScale, lfDragDuration, lvSparkColour1, lvSparkColour2, lvSparkColour3,
                                          lvSparkColour4, lvSparkLifetimes, lcTextureName);
        }

        void ResetSparkFrameData(f32 lfTimeStamp);

        // X360 0x8227A2B8 / 0x8228A320 -- the suspend/resume pair EffectsModule::Update's
        // suspend ladder drives (states 3 and 2). Bodies in ParticleModule.cpp.
        void SuspendPlayingEffects();
        void ResumePlayingEffects();

        // X360 0x82281BD8 -- publish this frame's render data into the dispatch-thread
        // input buffer, from the particle dispatch input the effects module just filled.
        // Called by EffectsModule::GenerateDispatchLists @0x82296668 between that buffer's
        // LockForRead and the dispatch buffer's LockForWrite. Body in ParticleModule.cpp.
        void GenerateRenderRequests(const ParticleIO::DispatchInputBuffer* lpDispatchInput,
                                    BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInput);

        // The skid / tyre-mark system and its renderer, by name (HandleWheels / the renderer).
        Native::TrailSystem&            TrailSystem()            { return mTrailSystem; }
        BrnGraphics::Im3dSkidsRenderer& SkidsRenderer()          { return mSkidsRenderer; }
        const ParticleRenderData&       RenderData() const       { return mRenderData; }
        bool                            IsSuspended() const      { return mbPlayingEffectsSuspended; }

        // DWARF :448, :462..:501.
        BrnEffects::PropCollisions&     PropCollision()          { return mPropCollisions; }
        void SetSparksEnabled(bool lbEnabled) { mbSparksEnabled = lbEnabled; }
        void SetTrailsEnabled(bool lbEnabled) { mbTrailsEnabled = lbEnabled; }
        void SetDebrisEnabled(bool lbEnabled) { mbDebrisEnabled = lbEnabled; }
        void SetSimpleEnabled(bool lbEnabled) { mbSimpleEnabled = lbEnabled; }
        void SetLionEnabled(bool lbEnabled)   { mbLionEnabled = lbEnabled; }
        void SetZFadeEnabled(bool lbEnabled)  { mbZFadeEnabled = lbEnabled; }
        bool IsInJunkyard() const             { return mbIsInJunkyard; }
        void SetIsInJunkyard(bool lbIsInJunkyard) { mbIsInJunkyard = lbIsInJunkyard; }

    public:
        // ===================================================================
        // Constructor-faithful layout. Members are named where the X360 ctor /
        // Construct / Prepare / GetLionEffect asm touch them; the un-touched gaps are
        // asm-sized opaque placeholders. Offsets in comments are absolute from `this`
        // on the X360 4-byte-pointer ABI (the base ModuleSingleBuffered occupies the head).
        // ===================================================================

        // ---- the head: DWARF :4-25 (Construct @0x82294220 / Prepare @0x8229BEA0 / LoadFXBundle) ----
        EPrepareStage                                          mePrepareStage;         // +0x228 (552)   Construct: 0
        EReleaseStage                                          meReleaseStage;         // +0x22C (556)   Construct: 2
        EInitialLoadStage                                      meInitialLoadStage;     // +0x230 (560)   Construct: 0
        s32                                                    miResourceCount;        // +0x234 (564)   the pending-request count LoadFXBundle waits on
        CgsMemory::HeapMalloc*                                 mpHeapMalloc;           // +0x238 (568)   Prepare: GetHeapAllocator(0x29)
        CgsModule::EventReceiverQueue<16384, 16>               mReceiverQueue;         // +0x23C (572)   Construct: buffer @+596, 0x4000, align 16
        CgsResource::SafeResourceHandle<ParticleDescriptionCollection> mDescriptionCollection; // +0x4254 (16980)
        CgsResource::SafeResourceHandle<TextureNameMap>        mTextureNameMap;        // +0x425C (16988)
        u8                                                     maPadHeadTo4270[0x4270 - 0x4264]; // -> +0x4270 (decorative on the host)

        // +0x4270: DWARF :28 BrnEffects::PropCollisions mPropCollisions -- the prop-strike VFX
        // (GameSource/Effects/Props/PropCollisions.h), 0x1000 bytes on the console: the VFX prop
        // collection's ResourcePtr +0x00, the prop physics data's handle +0x20, the 500 material
        // mappings +0x28, mRandom +0xFD0. What the ctor stamps here is its construction -- the
        // ResourcePtr's cleared identity and self-linked alias ring (+0x4270..+0x4288) and the 500
        // null mappings (the `li r9,0x1F3` pair loop over +0x4298..+0x5258). LoadFXBundle stage 14
        // binds the collection and stage 18 the physics data before Initialise; EffectsModule::
        // Update runs UpdateLocatorVfx on it every step (+0x4CF0 from the effects module).
        // (FX-CRASHVFX 2026-09-25, item 6b: this was a ContainedListInterface + EffectPair[500]
        // placeholder.)
        BrnEffects::PropCollisions mPropCollisions;   // +0x4270 .. +0x5270

        // +0x5270 (21104): DWARF :31 the embedded LION renderer -- the real committed type
        // (LionParticleRender.h; its X360 ctor is chained by this module's ctor, Prepare
        // stores its heap (+0x08) and its renderer (+0x160), Setup builds its state library,
        // LoadFXBundle hands it every acquired texture through AcquireTexture).
        LionParticleRender mLionRenderer;             // +0x5270 .. +0x53E0
        // +0x53E0 (21472): DWARF :34 -- Construct stores &dword_82FAD274, the Lion runtime's
        // process-wide current-time cell. FLAG: the cell is the Lion core's static (not landed);
        // left null until cLionFX lands.
        cTime* mpLionCurrentTime;                     // +0x53E0
        u8     maPad53E4To53F0[0x53F0 - 0x53E4];      // -> +0x53F0

        // +0x53F0: DWARF :37 maUpdateThreadLionEffects -- the playing-effect slot array
        // (GetLionEffect base, stride 0x70). Kept under the name every committed reader uses.
        LionEffect maPlayingEffects[KU_MAX_PLAYING_EFFECTS]; // +0x53F0 .. +0x8BF0

        u32   muUpdateThreadNextLionEffect;           // +0x8BF0 (35824)  DWARF :40  Construct: 0
        // DWARF :43 cLionEffectInstance*[128] -- the dispatch-thread twins, i.e. the LIVE Lion
        // effect for each playing slot. TYPED 2026-09-05: cLionEffectInstance has a home now
        // (LionEffect.h), and ParticleModule::DispatchThreadUpdate -- which is what fills this
        // array, through cLionFX::EffectCreate -- needs its bindings by name. Construct zeroes it.
        cLionEffectInstance* mapDispatchThreadLionEffects[KU_MAX_PLAYING_EFFECTS]; // +0x8BF4 (35828)
        bool  mbPlayingEffectsSuspended;              // +0x8DF4 (36340)  DWARF :46  Update/PreRender/BuildLion gate
        bool  mbStalled;                              // +0x8DF5 (36341)  DWARF :49  EndOfFrame latches it
        u8    maPad8DF6To8E00[0x8E00 - 0x8DF6];       // -> +0x8E00 (16-aligned)

        // +0x8E00 (36352): DWARF :52 the module-side render-data record Update refreshes and
        // GenerateRenderRequests copies into the dispatch-thread input buffer (528 bytes on
        // the console). Construct: mpParticleModule = this, muCurrentFrame = 0,
        // mfCurrentTimeStep = 0.0; StartOfFrame: mfCurrentTimeStep = 0.0 every update frame.
        ParticleRenderData mRenderData;               // +0x8E00 .. +0x9010

        // The five contained Im3d renderers the ctor stamps (each: its vtable then two zero
        // words == the ImRenderer<V> base's own construction). Only the skids renderer has a
        // reconstructed type; the other four stay named placeholders. FLAG.
        struct ContainedInterface
        {
            void* mpVTable;   // +0x00 : the X360 vtable symbol (left null -- FLAGGED)
            u32   mu04;       // +0x04 : 0
            u32   mu08;       // +0x08 : 0
        };
        // +0x9010 (36880) DWARF :55. NOT a ContainedInterface placeholder any more: this IS the
        // CgsGraphics::Im3d that SparkRenderer::Dispatch @0x8228BBC8 draws through, and
        // ParticleModule::Prepare @0x8229BEA0 builds it with CgsGraphics::Im3d::Construct
        // @0x827FC748 (asm: the same off_82F2C814 GlobalGraphics allocator all five contained
        // renderers take). Its program pair is the re-authored
        // pc/gcm/renderengine/Im3dProgramsPC.cpp.
        //
        // ⚠ HOST POINTER WIDENING, a LAYOUT fact and not a behavioural one, exactly as for
        // mSkidsRenderer and mLionImmediateModeRenderer: ImRenderer<V> carries a vptr, a
        // descriptor pointer and two 8-entry ProgramBuffer* tables, all of which widen on x64,
        // so this object is bigger than the console's 0x190 span. Nothing addresses the tail by
        // absolute offset -- _AssertLayout in the .cpp pins the tail DELTA-for-delta from
        // miLionBatchCount, which is downstream of every one of these members, so the pins are
        // unaffected. maPadIfaceAToB below is what would have to give if it were not.
        CgsGraphics::Im3d mImmediateModeRenderer;      // +0x9010 (36880) DWARF :55 (off_820CF69C)
        // The console's 0x190 gap to mWorldTexRenderer. On x64 the widened Im3d above already
        // fills more than that, so the pad is clamped to zero rather than made negative; the
        // console offset it used to reproduce is recorded in the comment, which is all it ever
        // was (nothing reads these members by absolute offset).
        // +0x91A0 (37280). NOT a ContainedInterface placeholder any more: this IS the
        // BrnGraphics::Im3dTexPlusLighting that BrnDebrisRenderer borrows, and
        // ParticleModule::Prepare builds it with Im3dTexPlusLighting::Construct (the same
        // GlobalGraphics allocator all five contained renderers take). Its program
        // pair is the re-authored pc/gcm/renderengine/WorldTexturedProgramsPC.cpp. The console
        // span +0x91A0..+0x9210 is 0x70, which is exactly the modelled sizeof (0x58 ImRenderer
        // base + six 4-byte shader-variable handles); host pointers widen the base, so the pad
        // below is clamped the same way maPadIfaceAToB is.
        BrnGraphics::Im3dTexPlusLighting mWorldTexRenderer; // +0x91A0 (37280)
        // +0x9210 (37392): DWARF :61 BrnGraphics::Im3dSkidsRenderer mSkidsRenderer -- the skid /
        // tyre-mark immediate-mode renderer, 100 bytes on the console, constructed by
        // ParticleModule::Prepare @0x8229BEA0 and handed to the trail system's renderer.
        BrnGraphics::Im3dSkidsRenderer mSkidsRenderer; // +0x9210 .. +0x9274
        // +0x9274 (37492): DWARF :64 BrnGraphics::Im3dSmokeRenderer mSmokeRenderer -- the renderer the
        // native SIMPLE particles (impact smoke, crash impact dust, skid smoke) draw through. NOT a
        // ContainedInterface placeholder any more (2026-09-24, FX-CRASHVFX): ParticleModule::Prepare
        // @0x8229BEA0 builds it with Im3dSmokeRenderer::Construct @0x82295260 (asm word 142, the same
        // off_82F2C814 allocator) and hands it to BrnSimpleParticleRenderer::Construct. The console
        // object is 0x68 bytes (four handles at +0x58..+0x64); host pointers widen the base, so the
        // pad is clamped exactly like maPadIfaceAToB / maPadIfaceBToC above.
        BrnGraphics::Im3dSmokeRenderer mSmokeRenderer; // +0x9274 (37492) DWARF :64 (off_820CEBE8)
        // +0x92E0 (37600): DWARF :67 BrnGraphics::LionBlendRenderer -- the Lion blend
        // immediate-mode renderer, 0x1E0 bytes on the console. NOT a ContainedInterface
        // placeholder any more: ParticleModule::Prepare @0x8229BEA0 measures this object
        // itself -- word 55 forms &mLionImmediateModeRenderer == module+0x92E0 and word 79
        // forms mSparkRenderer == module+0x94C0, and 0x94C0 - 0x92E0 == 0x1E0 == the
        // modelled sizeof (0xE0 Im3dBlend + four 0x40 matrices). It is a MEMBER, not a
        // base: DWARF :140 makes Im3dBlend a by-value member at offset 0 of it.
        // Its eight shader handles are resolved by Im3dBlend::Construct @0x8229B260, which
        // ParticleModule::Prepare now calls (asm word 145) and which a run confirms resolves
        // all eight -- see the bind site in ParticleModule_Lifecycle.cpp and the four
        // re-authored programs in pc/gcm/renderengine/LionBlendProgramsPC.cpp.
        BrnGraphics::LionBlendRenderer mLionImmediateModeRenderer; // +0x92E0 (37600)

        // +0x94C0 (38080): DWARF :70 SparkRenderer mSparkRenderer and :73 SparkArray
        // maSparks[4]. NO LONGER A PLACEHOLDER (2026-09-06). ParticleModule::Prepare
        // @0x8229BEA0 constructs all five objects inline and its own stores pin the whole
        // region: `stwx r27, r31, 0x94C0` is the renderer's Im3d, and the four bank records
        // land at +0x9520/+0x9530, +0x95B0/+0x95C0, +0x9640/+0x9650, +0x96D0/+0x96E0 --
        // array base +0x94D0, stride 0x90, and +0x94D0 + 4*0x90 == +0x9710 == mTrailSystem,
        // closing the gap exactly. See BrnSparkRenderer.h for the full derivation.
        //
        // The host object is 128 bytes WIDER through here than the console's, because each
        // SparkArray carries five console 4-byte pointers (two per bank + the texture name)
        // and one SparkRenderer pointer. That is the same widening every record before the
        // +0x249C4 anchor already has, and it is why _AssertLayout in the .cpp pins only the
        // pointer-free tail (see its banner) -- no absolute offset in this region is asserted
        // anywhere, on either side.
        Native::SparkRenderer mSparkRenderer;   // +0x94C0 (console)
        Native::SparkArray    maSparks[KU_NUM_SPARK_ARRAYS];  // +0x94D0 (console), stride 0x90

        // +0x9710 (38672): DWARF :76 BrnParticle::Native::TrailSystem mTrailSystem, 102652
        // bytes on the console (.. +0x2280C). The 0x7FFFFFFF the ctor stamps at +0x22190
        // (139664 == 38672 + 100608 + 384) is this object's mFreeEmitters Stack length --
        // the inlined Stack<TrailEmitter*,96> constructor, reproduced by TrailSystem's own
        // ctor. RenderFullResParticles @0x8229AFD0 (`TrailSystem::Render(this + 38672)`),
        // ParticleModule::Prepare @0x8229BEA0 and EffectsModule::HandleWheels @0x82296C80
        // (`this + 0xA80 + 0x9710`) all address it here.
        Native::TrailSystem mTrailSystem;              // +0x9710 .. +0x2280C

        // DWARF :79-88 -- the debris / simple-particle families (Prepare constructs them).
        Native::BrnDebrisRenderer          mDebrisRenderer;                          // +0x22810 (141328)
        Native::BrnDebrisArray             maDebris[KU_NUM_DEBRIS_ARRAYS];           // +0x22818 (141336), stride 32
        Native::BrnSimpleParticleRenderer  mSimpleParticleRenderer;                  // +0x228B8 (141496)
        // The full DWARF layout as of 2026-09-24 (FX-CRASHVFX) -- console stride 160 (0xA0).
        Native::BrnSimpleParticleArray     maSimpleParticles[KU_NUM_SIMPLE_ARRAYS];  // +0x228D0 (141520), stride 160

        // DWARF :91-121 -- the frame-rate scale, the generator, the enables, the spark accumulator.
        f32                mfSimulationRate;             // +0x230F0 (143600)  Construct: 1.0
        u8                 maPad230F4To23100[0x23100 - 0x230F4];
        CgsNumeric::Random mRandom;                      // +0x23100 (143616)  Construct: the inlined LCG priming
        bool               mbSparksEnabled;              // +0x23130 (143664)  Construct: 1
        bool               mbTrailsEnabled;              // +0x23131 (143665)  Construct: 1
        bool               mbDebrisEnabled;              // +0x23132 (143666)  Construct: 1
        bool               mbSimpleEnabled;              // +0x23133 (143667)  Construct: 1
        bool               mbLionEnabled;                // +0x23134 (143668)  Construct: 1
        bool               mbZFadeEnabled;               // +0x23135 (143669)  Construct: 0
        bool               mbIsInJunkyard;               // +0x23136 (143670)  Construct: 0
        bool               mbHasCameraSwitched;          // +0x23137 (143671)  Construct: 1 (the camera-switched latch, seeded SET)
        f32                mrSparkAccumulator;           // +0x23138 (143672)  Construct: 0.9999
        // DWARF :124-133 -- the bucket manager and the three vertex-buffer managers.
        FXBucketManager            mBucketManager;                 // +0x2313C (143676)  Prepare: Construct(heap, 819200)
        EffectsVertexBufferManager mVertexBufferManagerLion;       // +0x2315C (143692)  Prepare: Construct(rw, 196608, 1)
        EffectsVertexBufferManager mVertexBufferManagerSparks;     // +0x23184 (143732)  Prepare: Construct(rw, 0x80000, 0)
        EffectsVertexBufferManager mVertexBufferManagerParticles;  // +0x231AC (143772)  Prepare: Construct(rw, 163840, 0)

        // Native objects follow the DWARF order. JobData's128-byte DMA alignment
        // supplies the24D20..24D80 and25A50..25A80 gaps; no host-only anchor is needed.
        LionBatchArray mLionBatchArray;                                  //231C4
        EA::Jobs::Job mParticleRenderJobSparks;                           //249D0
        ParticleRenderJobData mParticleRenderJobDataSparks;               //24D80
        EA::Jobs::Job mParticleRenderJobParticles;                        //25700
        ParticleRenderJobData mParticleRenderJobDataParticles;            //25A80
        static const u32 KU_DEBRISUPDATE_NUMJOBS = 5;
        EA::Jobs::Job maDebrisUpdateJob[KU_DEBRISUPDATE_NUMJOBS];          //26400
        CGS_ALIGN(128) DebrisUpdateJobData
            maDebrisUpdateJobData[KU_DEBRISUPDATE_NUMJOBS];                //27500

        // +0x27780 (161664): DWARF :160 muNumDebrisUpdateJobsToWaitOn (Construct: -1).
        // NOTE: the earlier model called the byte at +0x27784 "a bool the ctor zeroes last";
        // the ctor's `stbx r30` is the low byte of this word's store neighbour -- the DWARF
        // places the debris-job wait count here and the inter-thread queue right after.
        u32 muNumDebrisUpdateJobsToWaitOn;             // +0x27780 == -1
        // ⭐⭐ +0x27784 (161668): DWARF :163 CappedInterThreadEventQueue mInterThreadEventQueue.
        // PROMOTED 2026-09-06 (spark-producer wave) from `bool mbFlag27784` + an asm-sized
        // u8[0x4018] placeholder to the REAL CgsModule::VariableEventQueue<16384,16>.
        //   * the "bool the ctor zeroes last" IS this queue's leading mbIsConstructed:
        //     ParticleModule::ParticleModule @0x827E2218 ends with `*(this+0x27784) = 0 (bool)`,
        //     which is BaseVariableEventQueue's flag, exactly as CgsGui::GuiModule's ctor does
        //     to its own embedded queue (the reason MarkUnconstructed() exists);
        //   * ParticleModule::Construct @0x82294220 then calls
        //     VariableEventQueue<16384,16>::Construct(this + 0x27784);
        //   * the host size is 1 + 16384 + 3 pad + 3*s32 == 16400 == 0x4010, so the queue runs
        //     +0x27784 .. +0x2B794 and the 12 bytes to the 16-aligned +0x2B7A0 are padding --
        //     the same 0x4018 span the placeholder covered, minus the 4 the bool+pad took.
        // It is a REAL queue now because the whole grinding-spark chain runs through it:
        // EffectsModule::HandleSparkContacts writes it, PreRenderUpdate appends it into the
        // dispatch buffer and ProcessEventQueue drains it.
        CgsModule::VariableEventQueue<KI_PARTICLE_MODULE_INTERTHREAD_COMMAND_QUEUE_MEMSIZE, 16>
              mInterThreadEventQueue;                  // +0x27784 (161668)
        u8    maPad2B794To2B7A0[0x2B7A0 - 0x2B794];    // alignment to the 16-aligned pair below
        // The debris batch being filled: SpawnDebris (0x8228A3E8) appends to it and PreRenderUpdate (0x82294760) posts what is
        // left as an eParticleEvent_DebrisBatchSpawn. ARTIST has no spark pair (DWARF :406 / :409): Prepare allocates one buffer.
        DebrisBatchSpawnEvent                   mDebrisSpawnBufferHeader;   // DWARF :412, +0x2B7A0
        DebrisBatchSpawnEvent::DebrisSpawnData* mpDebrisSpawnBuffer;        // DWARF :415, +0x2B7B0

    };

    // DWARF ParticleModule.h:379 declares GetLionEffect and no .cpp dump defines it: it is header-inline, which is why
    // ARTIST's out-of-line copy (0x82278380) asserts with this header's path and line 382 (0x82278384+0x24: li r5, 0x17e).
    // The callers (the effect helpers, the state machines, the debug component) expand it.
    inline LionEffect* ParticleModule::GetLionEffect(u32 luHandle)
    {
        const u32 luArrayIndex = luHandle & LionEffect::KU_HANDLE_INDEX_MASK;
        CGS_ASSERT_AT(luArrayIndex < KU_MAX_PLAYING_EFFECTS,
            "luArrayIndex < KU_MAX_PLAYING_EFFECTS",
                CGS_ARTIST_PARTICLEMODULE_H_FILE, 382);

        LionEffect* const lpEffect = &maPlayingEffects[luArrayIndex];
        return lpEffect->muHandle == luHandle ? lpEffect : 0;
    }

    // ParticleModule.h:329 (see the declaration): ParticleDescription::HashString is the out-of-line 0x82276FF8.
    // DWARF holds no dump of this header-inline body, so its shape is ARTIST's: at every expansion (Boost::StartEffects
    // 0x8229B9B8..0x8229B9D0, Jump::OnChangeState 0x822995D8..0x822995F0) the module pointer is read first, then
    // HashString, then the argument registers are loaded in the order hash, world index, name (r4, r6, r5); the
    // hash named before the call gives that order, the nested-call form gives name before world index.
    inline u32 ParticleModule::StartLionEffect(const char* lpcEffectName, u32 luWorldIndex)
    {
        const u32 luHashedName = ParticleDescription::HashString(lpcEffectName);   // the 3-argument overload's DWARF parameter name
        return StartLionEffect(luHashedName, lpcEffectName, luWorldIndex);
    }

}

#endif // GAMESOURCE_EFFECTS_PARTICLES_PARTICLEMODULE_H
