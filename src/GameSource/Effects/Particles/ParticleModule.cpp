#define CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/ParticleModule.cpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture2d.h"
#include "GameSource/Effects/Particles/ParticleModule.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/Effects/Particles/ParticleCpuMonitors.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include <cstddef>                                   // offsetof
#include <cstdio>                                    // snprintf (the announcement)
#include <cstdlib>                                   // getenv / atoi ([diag] gates)
#include <cstring>                                   // memcpy (PreRenderUpdate's batch publish)
#include <cmath>                                     // cos / sin ([diag] BRN_SPARK_TEST)
#include "GameSource/Effects/Particles/ParticleModuleIO.h"   // BrnParticle::ParticleIO::DispatchInputBuffer
#include "SharedClasses/Graphics/ParticleDescriptionResourceType.h"  // ParticleDescriptionCollection (the handle target ResumePlayingEffects walks)
#include "GameSource/Game/BrnDispatchThreadInputBuffer.h"    // BrnGame::DispatchThreadInputBuffer
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.h"   // cLionFX::Update / Render / Dispatch -- the Lion core
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRender/LionBatch.h"  // LionBatchArray
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/ext-include/GameStructs/cTime.h"     // cTime / msfTicksPerSecond
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffect.h"        // cLionEffectInstance (the dispatch-thread twins)
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBindings.h"      // cLionBindings accessors
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffectManager.h" // cLionEffectManager::EffectDestroy
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"   // the locator velocity override
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h" // [diag] observe retired binding's live emitters
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/Matrix.h"                            // cMatrix (LocatorUpdate)

// ============================================================================
// GameSource/Effects/Particles/ParticleModule.cpp
//
// BrnParticle::ParticleModule -- the constructor + GetLionEffect, reconstructed
// from the X360 ARTIST build.
//
//   * ParticleModule::ParticleModule  (X360 @0x827E2218) [boot-trace: EXECUTED]
//   * ParticleModule::GetLionEffect   (X360 @0x82278380)
//   * ParticleModule::ResetSparkFrameData (X360 @0x8227EAC8) -- see FLAG below.
//
// CONSTRUCTOR (store-for-store against the asm spine):
//   *this           = &off_820CE500         // base ModuleSingleBuffered vtable
//   RWMutex(this+0x10,  0, 1)               // base mInputBuffer.mMutex
//   RWMutex(this+0x118, 0, 1)               // base mOutputBuffer.mMutex
//   *this           = &off_820D0400         // derived ParticleModule vtable
//   -- mPropCollisions @+0x4270 (BrnEffects::PropCollisions) constructed: its ResourcePtr's identity
//      zeroed and alias ring self-linked (0, 0, 0, next/prev/this -> self, thread id 0 -- the
//      BaseResourcePtr ctor @0x82204E20), then its 500 PropToVFXMaterialMappings nulled
//      (li r9,0x1F3; do/while >=0 == 500)
//   LionParticleRender::ctor(this+0x5270)   // embedded mLionParticleRender
//   -- 5 contained-interface stamps (@+0x9010/+0x91A0/+0x9210/+0x9274/+0x92E0):
//      each stamps its vtable then two zero words
//   *(this+0x22190) = 0x7FFFFFFF            // miSentinel22190
//   *(this+0x249C4) = -1                    // miJobSentinel249C4
//   Job::ctor(this+0x249D0, 0)
//   *(this+0x24FD0) = -1 ; *(this+0x25008) = -1
//   Job::ctor(this+0x25700, 0)
//   *(this+0x25CD0) = -1 ; *(this+0x25D08) = -1   (r11 = this+0x25A80; 0x250/0x288)
//   for i=4..0: Job::ctor(this+0x26400 + i*0x350, 0)
//   *(this+0x27784) = 0  (bool)
//
// In human C++ the two vtable writes + the two RWMutex constructions are the
// ModuleSingleBuffered base sub-object's own construction (it owns those mutexes
// inside its DataBuffers), so this body only reproduces the stores PAST the base.
//
// FLAG -- DEFERRED sub-construction. The X360 ctor chains
// BrnParticle::LionParticleRender::LionParticleRender on the embedded
// mLionParticleRender and EA::Jobs::Job::Job(.,0) on each embedded job. Those
// types have no complete reconstructed layout (they are asm-sized opaque
// placeholders in the header), so their sub-constructors are NOT chained here --
// chaining them would require fabricating their type/vtable, which the project
// rules forbid. Every scalar store the ctor makes IS reproduced by name. The
// sub-constructions fold in when those layout passes land.
//
// FLAG -- ResetSparkFrameData (X360 @0x8227EAC8) is DECLARE-ONLY. Its body builds
// SIMD temporaries from the engine identity vector and three rodata constant
// vectors (unk_82181510 / unk_82181520 / unk_82181530, un-recovered) and then
// calls BrnParticle::Native::SparkFrameDataSet::Reset(this+151600, ...) and
// (this+154928, ...) with six SIMD-passed arguments. SparkFrameDataSet has no
// committed type/home and the rodata constants are not recoverable, so bodying it
// faithfully would require fabricating both a type and constants -- not done.
// ============================================================================

// [DIAG] NOT IN THE X360 BINARY -- the PC device's present counter and its backbuffer-dump
// period (pc/gcm/renderengine/device.cpp), read only by the BRN_SIMPLEFX_DIAG frame line so a
// dumped bb_<present>.bmp can be matched to the simple particles drawn into it.


// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/ParticleModule.cpp".

namespace BrnParticle
{
    // ARTIST 0x82289908; ParticleModule::Construct (0x82294528) keeps its slot pointer in r3 across the call.
    void LionEffect::Construct()
    {
        mTransform.SetIdentity();
        mVelocity.SetZero();  // +0x50..+0x58 (fpu::Vector3Template<float>::SetZero)
        muWorldIndex = 0;
        mfStateBlendFactor = 0.0f;
        muFlags      = 0;
        muHashedName   = 0;   // +0x04
        mpLionEffectDefinition = 0;  // +0x08
    }

    // ParticleModule() is implicit: DWARF ParticleModule.h:1051 declares it with the struct's own line (h:216, the line of
    // the implicit ~ParticleModule too) and no body, and ARTIST 0x827E2218 only constructs the members (the base module
    // mutexes, mPropCollisions with its 500 mappings, LionParticleRender, the immediate-mode renderers' vtables, the
    // sentinel words, the Jobs and the event queue's own unconstructed flag). The invented user constructor re-stored that
    // flag a second time (MarkUnconstructed).

















































    // X360 0x82278380. Resolve a handle to its playing-effect slot. The handle's low
    // 7 bits are the slot index (clrlwi r30,handle,25 == handle & 0x7F); that index is
    // asserted < KU_MAX_PLAYING_EFFECTS, then the slot is fetched and returned only if
    // its stored handle still equals the queried handle (else the slot was recycled).
    // ARTIST 0x8228A238: retire a slot immediately if creation is still pending;
    // otherwise publish the kill and changed flags to the dispatch thread.
    void ParticleModule::StopLionEffect(LionEffect* lpEffect)
    {
        CGS_ASSERT_AT(lpEffect != 0,
            "lpEffect != NULL", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1833 /* ARTIST 0x8228A268 */);
        CGS_ASSERT_AT((lpEffect->muFlags & LionEffect::EPPE_FLAG_IN_USE) != 0,
            "( lpEffect->muFlags & BrnParticle::LionEffect::ePPEFlagInUse ) != 0",
                CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1835 /* ARTIST 0x8228A294 */);

        CGS_ASSERT_AT((lpEffect->muFlags & LionEffect::EPPE_FLAG_KILL) == 0,
            "( lpEffect->muFlags & BrnParticle::LionEffect::ePPEFlagKill ) == 0",
                CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1836 /* ARTIST 0x8228A2C0 */);

        if (lpEffect->muFlags & LionEffect::EPPE_FLAG_CREATE)
            lpEffect->Construct();
        else
            lpEffect->muFlags |= LionEffect::EPPE_FLAG_KILL | LionEffect::EPPE_FLAG_CHANGED;
        lpEffect->muHandle = (lpEffect->muHandle + LionEffect::KU_HANDLE_INCREMENT) &
                             LionEffect::KU_HANDLE_VALID_MASK;
    }

    // X360 0x8228A238. Stop a playing LION effect given its resolved slot. Three advisory
    // asserts (slot non-NULL, IN_USE set, KILL clear); then a slot still waiting on its
    // CREATE is simply re-Constructed (it never reached the dispatch thread), otherwise it
    // is flagged KILL | CHANGED (0x14) for the dispatch side to tear down. Either way the
    // slot's handle advances by KU_HANDLE_INCREMENT under KU_HANDLE_VALID_MASK so a stale
    // handle can never resolve to it again.

    // =========================================================================
    // SpawnSimple  @0x82281A10  (DWARF ParticleModule.cpp:2083) -- 55 instructions.
    //   One ring draw for the rotational velocity, then SpawnParticle into the type's
    //   REGULAR bank. Asm, in order:
    //     r10 = *(this + 0x228F4 + 160*type) == maSimpleParticles[type].mpStandardParams
    //     f0  = params+0x54 (mrRotationSpeedMin), f12 = params+0x58 - f0
    //     the inlined CgsNumeric::Random::RandomFloat over mRandom (+0x23100): read the
    //       current ring slot, refill it from the OLD seed's high word, step the LCG,
    //       bump the cursor -- `fmadds f3, f12, f13, f0` == (max - min) * t + min
    //     f1 <- the caller's f2 (spawn time), f2 <- the caller's f1 (size scale),
    //     f4 <- the caller's f3 (alpha), r7 = 0 (the regular bank), v1/v2 untouched
    //     bl BrnSimpleParticleArray::SpawnParticle(&maSimpleParticles[type], ...)
    //   There is no bound check on the type -- the array index is formed directly.
    // =========================================================================
    void ParticleModule::SpawnSimple(Vector3 lvPosition,
                                     Vector3 lvVelocity,
                                     Native::ENativeParticleType leParticleType,
                                     f32 lfSizeScale,
                                     f32 lfSpawnTime,
                                     f32 lfAlpha)
    {
        const f32 lfRandomRotationalSpeed =
            mRandom.RandomFloat(maSimpleParticles[leParticleType].mpStandardParams->mrRotationSpeedMin,
                                maSimpleParticles[leParticleType].mpStandardParams->mrRotationSpeedMax);

        maSimpleParticles[leParticleType].SpawnParticle(lvPosition, lvVelocity, lfSpawnTime, lfSizeScale,
                              lfRandomRotationalSpeed, false, lfAlpha);
    }

    // =========================================================================
    // SpawnWheelSmoke  @0x82281AF0  (DWARF ParticleModule.h:497) -- 56 instructions; the tyre smoke
    // (FX-CRASHVFX 2026-09-25, C1). SpawnSimple's body with two differences, in the asm's order:
    //     the same RandomFloat(mrRotationSpeedMin +0x54, mrRotationSpeedMax +0x58) over mRandom (+0x23100)
    //       -- `fmadds f0, f12, f13, f0` (0x82281B9C), the fused range map
    //     `fmuls f3, f0, f3` (0x82281BA4): times the layer's angular-velocity scale
    //     `clrlwi r10, r8, 24 ; cmplwi ; beq` + `fneg f3, f3` (0x82281B24 / 0x82281BAC): negated when the
    //       bool (r8, after three f32 arguments that each consume a GPR) is set
    //     f1 <- the caller's f2 (spawn time), f2 <- the caller's f1 (size scale), r7 = 0 (the regular bank)
    //     alpha 1.0: SpawnParticle's f4 is never written here -- it still holds flt_82001C98 (1.0), the
    //       constant the inlined RandomFloat subtracted (`lfs f4, 0x1C98(r10)` at 0x82281B80)
    //     bl BrnSimpleParticleArray::SpawnParticle(&maSimpleParticles[type], ...)
    // =========================================================================
    void ParticleModule::SpawnWheelSmoke(Vector3 lvPosition,
                                         Vector3 lvVelocity,
                                         Native::ENativeParticleType leParticleType,
                                         f32 lfSizeScale,
                                         f32 lfSpawnTime,
                                         f32 lfAngularVelocityScale,
                                         bool lbReverseRotation)
    {
        // DWARF ParticleModule.cpp:2110 names the one local, lfRandomRotationalSpeed; ARTIST forms the type's
        // array address only at the call (0x82281BB0 / 0x82281BBC), after the inlined RandomFloat.
        f32 lfRandomRotationalSpeed =
            mRandom.RandomFloat(maSimpleParticles[leParticleType].mpStandardParams->mrRotationSpeedMin,
                                maSimpleParticles[leParticleType].mpStandardParams->mrRotationSpeedMax) *
            lfAngularVelocityScale;

        if (lbReverseRotation)
            lfRandomRotationalSpeed = -lfRandomRotationalSpeed;

        maSimpleParticles[leParticleType].SpawnParticle(lvPosition, lvVelocity, lfSpawnTime, lfSizeScale,
                              lfRandomRotationalSpeed, false, 1.0f);
    }

    // DWARF ParticleModule.cpp:2006. ARTIST has no out-of-line copy: EffectsModule::HandleWheels expands it at 0x82296E20..0x82296E40.
    void ParticleModule::AddTrails(Native::TrailEmitterData* lpEmitterData, s8 lu8TrailTypeID, const Vector3 lPoint, const Vector3 lNormal, f32 lfSkidStrength)
    {
        mTrailSystem.AddTrailSegment(lpEmitterData, lPoint, lNormal, lu8TrailTypeID, lfSkidStrength, mRenderData.mfCurrentTime);
    }

    // DWARF ParticleModule.cpp:2731 (fields :2735..:2744, post :2746). ARTIST has no out-of-line copy:
    // EffectsModule::HandleRaceCarRaceCarSparks expands it at 0x82290B2C..0x82290BB4.
    void ParticleModule::SpawnSparksFromPoint(f32 lfCurrentTime,
                                              const Vector3 lPos,
                                              const Vector3 lVelocity,
                                              const Vector3 lNormal,
                                              Native::ESparkArrayID lType,
                                              f32 lrNumSparks,
                                              f32 lrHeightAboveGround,
                                              f32 lrVelocityInheritMin,
                                              f32 lrVelocityInheritMax,
                                              bool lbIsCrashRelated)
    {
        SpawnSparksFromPointEvent lEvent;
        lEvent.mvWorldSpacePoint    = lPos;
        lEvent.mvVelocity           = lVelocity;
        lEvent.mvNormal             = lNormal;
        lEvent.meSparkType          = lType;
        lEvent.mfCurrentTime        = lfCurrentTime;
        lEvent.mfNumSparks          = lrNumSparks;
        lEvent.mfHeightAboveGround  = lrHeightAboveGround;
        lEvent.mfVelocityInheritMin = lrVelocityInheritMin;
        lEvent.mfVelocityInheritMax = lrVelocityInheritMax;
        lEvent.mbIsCrashRelated     = lbIsCrashRelated;

        mInterThreadEventQueue.AddEventSafe(&lEvent, eParticleEvent_SpawnSparksFromPoint, static_cast<s32>(sizeof(lEvent)));
    }

    // DWARF ParticleModule.cpp:2792 (fields :2796..:2805, post :2807). ARTIST has no out-of-line copy:
    // EffectsModule::HandleSparkContacts expands it at 0x82290974..0x82290A2C.
    void ParticleModule::SpawnSparksAlongLine(f32 lfCurrentTime,
                                              const Vector3 lvStartPos,
                                              const Vector3 lvEndPos,
                                              const Vector3 lVelocity,
                                              Native::ESparkArrayID leSparkType,
                                              f32 lrNumSparks,
                                              f32 lrHeightAboveGroundOfStartPos,
                                              bool lbIsCrashing,
                                              f32 lfVelocityInheritanceMin,
                                              f32 lfVelocityInheritanceMax)
    {
        SpawnSparksAlongLineEvent lEvent;
        lEvent.mfCurrentTime                 = lfCurrentTime;
        lEvent.mvStartPos                    = lvStartPos;
        lEvent.mvEndPos                      = lvEndPos;
        lEvent.mvVelocity                    = lVelocity;
        lEvent.meSparkType                   = leSparkType;
        lEvent.mfNumSparks                   = lrNumSparks;
        lEvent.mfHeightAboveGroundOfStartPos = lrHeightAboveGroundOfStartPos;
        lEvent.mbIsCrashing                  = lbIsCrashing;
        lEvent.mfVelocityInheritanceMin      = lfVelocityInheritanceMin;
        lEvent.mfVelocityInheritanceMax      = lfVelocityInheritanceMax;

        mInterThreadEventQueue.AddEventSafe(&lEvent, eParticleEvent_SpawnSparksAlongLine, static_cast<s32>(sizeof(lEvent)));
    }

    // =========================================================================
    // SpawnSparkShowerFromPoint  @0x8228AFC0  (DWARF ParticleModule.h:563) -- 45 instructions.
    //   Straight-line: the transform's four rows (`lvx128` off r4 at +0/+0x10/+0x20/+0x30), v1..v4
    //   and f1..f4, r9 and r10 are stored into a stack SpawnSparkShowerFromPointEvent in field order
    //   (+0x00..+0x94) and posted: AddEventSafe(this + 0x27784, &event, `li r5, 2`, `li r6, 0xA0`).
    //   The console ignores the post's result (a full queue drops the shower).
    // =========================================================================
    void ParticleModule::SpawnSparkShowerFromPoint(const Matrix44Affine& lTransform,
                                                   Vector4 lvLateralAngleMinMaxForwardAngleMinMax,
                                                   Vector4 lvVelocityMinMaxInheritanceMinMax,
                                                   Vector3 lvVelocityToInherit,
                                                   Vector4 lvSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ,
                                                   f32 lfCurrentTime,
                                                   f32 lfGroundPositionY,
                                                   f32 lfVelocityScaleSpeedThreshold,
                                                   f32 lfReflectionAmount,
                                                   u32 luNumToSpawn,
                                                   Native::ESparkArrayID leSparkType)
    {
        SpawnSparkShowerFromPointEvent lEvent;
        lEvent.mTransform                                = lTransform;
        lEvent.mLateralAngleMinMaxForwardAngleMinMax     = lvLateralAngleMinMaxForwardAngleMinMax;
        lEvent.mVelocityMinMaxInheritanceMinMax          = lvVelocityMinMaxInheritanceMinMax;
        lEvent.mVelocityToInherit                        = lvVelocityToInherit;
        lEvent.mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ = lvSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ;
        lEvent.mfCurrentTime                             = lfCurrentTime;
        lEvent.mfGroundPositionY                         = lfGroundPositionY;
        lEvent.mfVelocityScaleSpeedThreshold             = lfVelocityScaleSpeedThreshold;
        lEvent.mfReflectionAmount                        = lfReflectionAmount;
        lEvent.muNumToSpawn                              = luNumToSpawn;
        lEvent.meSparkType                               = leSparkType;

        mInterThreadEventQueue.AddEventSafe(&lEvent, eParticleEvent_SpawnSparkShowerFromPoint,
                                            static_cast<s32>(sizeof(lEvent)));
    }

    // =========================================================================
    // FireDebrisBurst  @0x82289E70  (DWARF ParticleModule.h:569) -- 55 instructions.
    //   The event's debrisparams is default-constructed (`debrisparams::debrisparams(r1+0xA0, 0, 0)`
    //   @0x8227E9A0 -- the null-collection form, which takes the 0xE0-byte default data area) and
    //   then assigned from the caller's (Attrib::Instance::operator= @0x8280DE08). The five vectors
    //   land at +0x00 spawn position (v1), +0x10 emitter half extents (v3), +0x20 velocity to
    //   inherit (v4), +0x30 camera position (v2), +0x40 car colour (v5); the two floats at +0x60 /
    //   +0x64. Posted as type 5 (`li r5, 5`); the local's ~Instance runs after the post.
    //   (Console size 0x70; the host event is wider -- the Instance carries host pointers -- and is
    //   posted at its own sizeof, which is what the drain's type-5 arm reads it back as.)
    // =========================================================================
    void ParticleModule::FireDebrisBurst(Vector3 lvSpawnPosition,
                                         Vector3 lvCameraPosition,
                                         Vector3 lvEmitterHalfExtents,
                                         Vector3 lvVelocityToInherit,
                                         f32 lfCurrentTime,
                                         f32 lfScaleFactor,
                                         const Attrib::Gen::debrisparams& lrDebrisParams,
                                         Vector4 lvCarColour)
    {
        FireDebrisBurstEvent lEvent;
        lEvent.mSpawnPosition      = lvSpawnPosition;
        lEvent.mCameraPosition     = lvCameraPosition;
        lEvent.mDebrisParams       = lrDebrisParams;
        lEvent.mvCarColour         = lvCarColour;
        lEvent.mvVelocityToInherit = lvVelocityToInherit;
        lEvent.mvEmitterHalfExtents = lvEmitterHalfExtents;
        lEvent.mfCurrentTime        = lfCurrentTime;
        lEvent.mfScaleFactor        = lfScaleFactor;

        mInterThreadEventQueue.AddEventSafe(&lEvent, eParticleEvent_FireDebrisBurst,
                                            static_cast<s32>(sizeof(lEvent)));
    }

    // =========================================================================
    // SuspendPlayingEffects  @0x8227A2B8
    //   Raise the suspended latch, then walk all 128 playing slots: any slot that
    //   already has a live dispatch-thread Lion instance has it destroyed
    //   (cLionFX::EffectDestroy) and its pointer cleared, and EVERY slot's cached
    //   description lane (LionEffect +0x08) is zeroed so the resume pass re-resolves it.
    //   ASM: `*(this+36340) = 1`, then a 128-iteration do/while with two cursors --
    //   v2 = this+35828 stepping 4 (mapDispatchThreadLionEffects) and v1 = this+21496
    //   stepping 112 (maPlayingEffects[i] + 8).
    // =========================================================================
    void ParticleModule::SuspendPlayingEffects()
    {
        mbPlayingEffectsSuspended = true;

        for (u32 luCount = 0; luCount < KU_MAX_PLAYING_EFFECTS; ++luCount)
        {
            if (mapDispatchThreadLionEffects[luCount] != 0)
            {
                cLionFX::EffectDestroy(mapDispatchThreadLionEffects[luCount]);
                mapDispatchThreadLionEffects[luCount] = 0;
            }
            maPlayingEffects[luCount].mpLionEffectDefinition = 0;
        }
    }

    // =========================================================================
    // ResumePlayingEffects  @0x8228A320
    //   Walk all 128 slots; for every slot still IN_USE, re-resolve its description
    //   from the collection by the slot's hashed name (LionEffect +0x04) into
    //   the definition lane (+0x08), then flag it CHANGED|CREATE (0xC) so the dispatch
    //   pass re-creates it. Finally drop the suspended latch.
    //   DWARF (_compile/BrnEffectsUnity.cpp, ParticleModule.cpp:1926..:1935): luCount,
    //   lpLionEffect, the const table pointer lpTable / luTableSize (two operator->
    //   calls on the collection handle, 0x822867E0) and the search index luIndex.
    // =========================================================================
    void ParticleModule::ResumePlayingEffects()
    {
        for (u32 luCount = 0; luCount < KU_MAX_PLAYING_EFFECTS; ++luCount)
        {
            LionEffect* const lpLionEffect = &maPlayingEffects[luCount];
            if ((lpLionEffect->muFlags & LionEffect::EPPE_FLAG_IN_USE) == 0)
                continue;

            const ParticleDescription* const* const lpTable = mDescriptionCollection->GetTable();
            const u32 luTableSize = mDescriptionCollection->GetTableSize();
            for (u32 luIndex = 0; luIndex < luTableSize; ++luIndex)
            {
                if (lpTable[luIndex]->muHashedGDBURI == lpLionEffect->muHashedName)
                {
                    lpLionEffect->mpLionEffectDefinition = lpTable[luIndex]->mpLionEffectDefinition;
                    break;
                }
            }

            lpLionEffect->muFlags |= (LionEffect::EPPE_FLAG_CHANGED | LionEffect::EPPE_FLAG_CREATE);   // 0xC
        }

        mbPlayingEffectsSuspended = false;
    }

    // =========================================================================
    // [DIAG] BRN_TSTEP_DIAG=1 -- NOT IN THE X360 BINARY. DELETE-WHEN-STABLE.
    // The published per-frame step (FX-CRASHVFX 2026-09-25): mRenderData.mfCurrentTimeStep as
    // GenerateRenderRequests hands it to every reader -- the spark ring, the trails, the debris jobs
    // (through PreRenderUpdate) and BrnRendererUpdatePostFxMotionBlur -> MotionBlurState::Update, which
    // takes its "reconstruct the previous view" arm when the step is 0.0 and its history-shift arm
    // otherwise (`fcmpu f31, 0.0 ; bne` at 0x823F84E4..0x823F8504). One line at the first publish and at
    // the first publish past sim time 10 / 60 / 300 s: the value, how many 0.0 publishes there have been
    // (the motion blur's reconstruct frames), and the running sum of every published value -- what the
    // field would read without ParticleModule::StartOfFrame's clear (the PC before 2026-09-25).
    // =========================================================================

    // =========================================================================
    // GenerateRenderRequests  @0x82281BD8
    //   Fold this frame's dispatch input (the three light lanes + the environment map +
    //   the white level) into mRenderData, consume the camera-switched latch, stamp the
    //   reduced-frame-rate flag from the dispatch-thread buffer's full-frame-rate bool,
    //   bump the frame counter, and publish the whole record into the dispatch-thread
    //   input buffer.
    //   ASM (offsets from `this`): src+0x10 -> +0x8FD0 (mRenderData.mvSunDirection),
    //   src+0x20 -> +0x8FE0 (mvSunColour), src+0x30 -> +0x8FF0 (mvAmbientColour),
    //   *(this+0x9004) = *(src+0x40) (mpEnvironmentMap), *(this+0x9008) = *(src+0x44)
    //   (mfWhiteLevel); `if (*(this+0x23137)) { *(this+0x23137) = 0; *(this+0x9000) |= 1; }`
    //   (mbHasCameraSwitched -> eRenderDataFlagCameraSwitched); `if (!*(a3+0x99B0))
    //   *(this+0x9000) |= 0x40` (mbIsRenderingAtFullFrameRate -> eRenderDataFlagReducedFrameRate);
    //   `++*(this+0x8E04)` (muCurrentFrame); `memcpy(GetParticleRenderData(a3), this+0x8E00, 528)`.
    //
    //   The console's call is the real memcpy (0x82281CC8, r5 = 0x210) into DWARF's lpDestRenderData
    //   (ParticleModule.cpp:2846), not a typed struct assignment: the record is the whole 528-byte
    //   ParticleRenderData.
    // =========================================================================
    void ParticleModule::GenerateRenderRequests(const ParticleIO::DispatchInputBuffer* lpDispatchInput,
                                                BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
    {
        mRenderData.mvSunDirection    = lpDispatchInput->GetKeyLightDirection();
        mRenderData.mvSunColour       = lpDispatchInput->GetKeyLightColour();
        mRenderData.mvAmbientColour   = lpDispatchInput->GetAverageIrradianceColour();
        mRenderData.mpEnvironmentMap  = lpDispatchInput->GetEnvironmentMap();
        mRenderData.mfWhiteLevel      = lpDispatchInput->GetWhiteLevel();

        if (mbHasCameraSwitched)
        {
            mbHasCameraSwitched = false;
            mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagCameraSwitched;   // 1
        }
        if (!lpDispatchThreadInputBuffer->GetIsRenderingAtFullFrameRate())
            mRenderData.muFlags |= ParticleRenderData::eRenderDataFlagReducedFrameRate; // 0x40

        ++mRenderData.muCurrentFrame;

   // [DIAG] BRN_TSTEP_DIAG, default off
        ParticleRenderData* const lpDestRenderData = lpDispatchThreadInputBuffer->GetParticleRenderData();
        memcpy(lpDestRenderData, &mRenderData, sizeof(ParticleRenderData));
    }

    // =========================================================================
    // THE FRAME'S LION BATCH LIST (X360 the module member at +0x231C4, a
    // LionBatchArray == Array<LionBatch,512>; its trailing count word is the
    // +0x249C4 == 149956 that BuildLionVertexBuffers zeroes and that the ctor
    // stamps -1).
    //




    // ParticleRenderJob::RenderSimpleParticles @0x8291DE88 builds the batch list in TWO passes over
    // two static type lists, and the split between them is the pre-Lion count the quarter-res pass
    // draws before cLionFX::Dispatch: the ten skid-smoke types first, the two impact types after.
    //     0x82101268  { 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 }   (`li r7, 0xA`)
    //     0x82101290  { 1, 2 }                              (`li r7, 2`)
    // (both read out of the image; the ten are eParticleArray_SkidSmokeNormal..Grass2, the two
    // eParticleArray_ImpactSmoke and eParticleArray_CrashImpactDust).
    const u32 KAU_SIMPLE_PRE_LION_TYPES[10]  = { 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u };
    const u32 KAU_SIMPLE_POST_LION_TYPES[2]  = { 1u, 2u };

    namespace
    {

    }

    // =========================================================================
    // PreRenderUpdate  @0x82294760 -- THE PRODUCER, and the first half of the only route in
    // the program from a stamped playing-effect slot to a live Lion emitter.
    //
    // Under the dispatch buffer's WRITE lock:
    //   * publish the frame's time and time step (mRenderData's own +0x08 / +0x0C);
    //   * publish the camera's VIEW and PROJECTION matrices (four lvx128/stvx128 pairs each
    //     from mRenderData.mCgsCamera +0x00 / +0x40);
    //   * reset the changed-effect count, then walk all 128 playing slots and, for each one
    //     that is IN_USE:
    //       - EXPIRE it first: if its mfEffectDeathTime has passed and it is not already flagged
    //         KILL, StopLionEffect(&slot) -- which is what raises KILL and CHANGED, so an
    //         expiring effect is published as a kill in the SAME pass that noticed it;
    //       - if CHANGED, copy the WHOLE 112-byte record into maChangedLionEffects[count++]
    //         and clear CHANGED|CREATE (`*(r31+52) &= 0xFFF3`) on the source slot;
    //       - if that slot carried KILL, LionEffect::Construct(&slot) -- recycling it back to
    //         a free slot the moment its kill has been published.
    //
    // ⚠ THE ORDER OF THE LAST TWO IS LOAD-BEARING AND IT IS EASY TO GET BACKWARDS. The console
    // clears CHANGED|CREATE and then re-reads the flags to decide whether to recycle -- the
    // KILL bit (0x10) survives that mask, which is precisely why the mask is 0xFFF3 and not
    // 0xFFE3. Recycling before the copy would publish a zeroed record; masking KILL out would
    // leak the slot for ever.
    //
    // ⚠ AND THE EXPIRY TEST IS `mfEffectDeathTime < mfCurrentTime`, read off THIS FRAME'S published
    // time (`lfs f13, 0(r23)` with r23 == &mRenderData.mfCurrentTime), not off the Lion clock.
    // StartLionEffect stamps 1.0e10 for an EMITTER_LIFE_INFINITE descriptor, which is what
    // keeps a boost plume alive; a finite one gets `lionTime * (1/3000) + durationMax`.
    //
    // NOT REPRODUCED HERE, and announced rather than dropped: the tail's inter-thread event
    // queue publish (AllocateEventSafe + two memcpys out of mInterThreadEventQueue, which is
    // an asm-sized placeholder in this class), and the perf-monitor bracket (this file's
    // standing reason -- nothing calls LionPerfMon::Construct, so every id is 0).
    // =========================================================================
    void ParticleModule::PreRenderUpdate(BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
    {
        lpDispatchThreadInputBuffer->LockForWrite();

        DispatchThreadUpdateData& lData = *lpDispatchThreadInputBuffer->GetParticleData();   // DWARF :798

        lData.mfCurrentTime     = mRenderData.mfCurrentTime;
        lData.mfCurrentTimeStep = mRenderData.mfCurrentTimeStep;
        lData.mViewMatrix       = mRenderData.mCgsCamera.mView;
        lData.mProjectionMatrix = mRenderData.mCgsCamera.mProjection;
        lData.muChangedEffects  = 0;

        if (!mbPlayingEffectsSuspended)
        {
            for (u32 luIndex = 0; luIndex < KU_MAX_PLAYING_EFFECTS; ++luIndex)
            {
                LionEffect* const lpEffect = &maPlayingEffects[luIndex];   // DWARF :814

                if ((lpEffect->muFlags & LionEffect::EPPE_FLAG_IN_USE) != 0)
                {
                    if (lpEffect->mfEffectDeathTime < mRenderData.mfCurrentTime
                        && (lpEffect->muFlags & LionEffect::EPPE_FLAG_KILL) == 0)
                    {
                        StopLionEffect(lpEffect);
                    }

                    if ((lpEffect->muFlags & LionEffect::EPPE_FLAG_CHANGED) != 0)
                    {
                        lData.maChangedLionEffects[lData.muChangedEffects] = *lpEffect;
                        ++lData.muChangedEffects;

                        lpEffect->muFlags &= static_cast<u16>(~(LionEffect::EPPE_FLAG_CHANGED | LionEffect::EPPE_FLAG_CREATE));

                        if ((lpEffect->muFlags & LionEffect::EPPE_FLAG_KILL) != 0)
                        {
                            lpEffect->Construct();   // the slot goes back to the free pool
                        }
                    }
                }
            }
        }

        // The spawn batch: a 16-byte header, then 80 bytes for each spark.
        if (mDebrisSpawnBufferHeader.mu16DebrisCount != 0)
        {
            u8* lpData = static_cast<u8*>(mInterThreadEventQueue.AllocateEventSafe(
                             eParticleEvent_DebrisBatchSpawn, mDebrisSpawnBufferHeader.mu16DebrisCount * sizeof(DebrisBatchSpawnEvent::DebrisSpawnData) + sizeof(DebrisBatchSpawnEvent)));
            if (lpData != 0)
            {
                CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpData) & 0xF) == 0,
                           "(((uint32_t)lpData) & 0xf) == 0", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 843);
                memcpy(lpData, &mDebrisSpawnBufferHeader, sizeof(DebrisBatchSpawnEvent));
                memcpy(lpData + sizeof(DebrisBatchSpawnEvent), mpDebrisSpawnBuffer,
                       mDebrisSpawnBufferHeader.mu16DebrisCount * sizeof(DebrisBatchSpawnEvent::DebrisSpawnData));
            }
            mDebrisSpawnBufferHeader.mu16DebrisCount = 0;
        }

        lpDispatchThreadInputBuffer->GetParticleInterThreadEventQueue()->Clear();
        lpDispatchThreadInputBuffer->AppendParticleInterThreadEventQueue(&mInterThreadEventQueue);
        mInterThreadEventQueue.Clear();

        lpDispatchThreadInputBuffer->UnlockForWrite();
    }

    // =========================================================================
    // EndOfFrame  @0x82294C30 -- two statements, and the SECOND ONE IS THE ONLY THING IN THIS
    // GAME THAT CAN EVER END A TYRE MARK.
    //
    //     0x82294C38  ori   r10, r10, 0x8DF5      -> mbStalled
    //     0x82294C44  stbx  r4, r11, r10          -> mbStalled = lbStalled
    //     0x82294C40  addi  r3, r3, -0x68F0       -> r3 = this + 0x9710 == &mTrailSystem
    //     0x82294C48  b     TrailSystem::EndOfFrame   (a TAIL call, hence the `b`)
    //
    // ⭐⭐⭐ WHY THIS FUNCTION IS LOAD-BEARING, MEASURED (GitHub issue #17, 2026-09-07).
    // It was DECLARED in ParticleModule.h and never defined, and nothing called it -- which links
    // silently, because an uncalled declaration needs no body. TrailSystem::EndOfFrame is
    // therefore the only body in the trail system that has never run on PC, and it owns three
    // things at once:
    //   * the emitter RELEASE. An emitter idle longer than its 10 s life goes back on the free
    //     stack and its owner is Detatch()ed. Without it the 96-emitter pool DRAINS AND NEVER
    //     REFILLS -- measured over one 165 s run, free 95 -> 84, monotonic, never rising -- so
    //     after 96 attachments AttachTrailEmitter returns null and NO TYRE MARK CAN EVER BE LAID
    //     AGAIN for the rest of the session.
    //   * the only way a wheel's strip can END. The other two new-emitter reasons in
    //     TrailSystem::AddTrailSegment either continue the strip (a full 16-segment emitter is
    //     re-seeded with its predecessor's last segment) or fire on the "too much time passed"
    //     test (`now > mfCurrentTimeStep * 1.5 + lastTrailTime`, AddTrailSegment 0x8228C3B8..
    //     0x8228C3EC), which ends a strip after 1.5 update frames without a mark -- on the console,
    //     where mfCurrentTimeStep is the frame's step (ParticleModule::StartOfFrame, inlined into
    //     BrnGameModule::OnStartOfUpdateFrame @0x823A8BB0, clears it every update frame). Measured
    //     here BEFORE the PC had that clear (the field then grew from boot and the gate never
    //     fired): without the release a wheel kept ONE emitter for ever and the renderer drew a
    //     single quad straight across every stretch the wheel travelled without skidding --
    //     69.7 m laid across a 48.3 s pause in a run of this recipe.
    //   * the segment double buffer's swap + copy.
    //
    // lbStalled is the game module's own `thisFrameFlag || lastFrameFlag` pair
    // (OnEndOfUpdateFrame @0x823DBBA0: `v5 = *(gm+10092520) || *(gm+10092519)`), the same value
    // it hands BrnRendererModule::EndOfFrame. Nothing in the reconstructed tree reads mbStalled
    // yet; it is latched because the console latches it.
    // =========================================================================
    void ParticleModule::EndOfFrame(bool lbStalled)
    {
        mbStalled = lbStalled;
        mTrailSystem.EndOfFrame();
    }

    // =========================================================================
    // [DIAG] BRN_DEBRIS_DIAG=1 -- NOT IN THE X360 BINARY. DELETE-WHEN-STABLE.
    // The debris simulation's live witness: does a spawned piece MOVE? One piece is tracked from
    // the first frame it is seen (the newest-born live piece with bounces left) until it is gone
    // (its bucket left the array's live list, its slot was reborn, or it aged out): its age,
    // position, velocity, spin angle and bounces left -- on the pick, every 5th frame after it,
    // and on every frame a bounce resolves -- with that frame's integrate / collide / bounce counts
    // (BrnDebrisArrayLite.cpp's gauDebrisSim*, read and zeroed here). Capped at 600 lines.
    // =========================================================================

    // =========================================================================
    // DispatchThreadUpdate  @0x8229C5F0 -- THE CONSUMER, and the second half.
    //
    // Under the dispatch buffer's READ lock, for every record PreRenderUpdate published:
    //   KILL   -> cLionFX::EffectDestroy(mapDispatchThreadLionEffects[slot]); clear the slot.
    //   CREATE -> TriggerRegister(0) / ScalerRegister(0) / LocatorRegister(0), then
    //             cLionFX::EffectCreate(record.mpLionEffectDefinition, locator, scaler, trigger, 0).
    //             ⭐ THAT CALL IS THE WHOLE POINT OF THIS FUNCTION: EffectCreate ->
    //             cLionEffectManager::EffectCreate -> cLionParticleEffectManager::
    //             BindingsAttach -> cParticleEmitterManager::Register is the ONLY thing in
    //             the Lion runtime that ever puts an emitter on the used list.
    //   then, for any live instance:
    //             TriggerUpdate(trigger, (flags >> 1) & 1, time)   -- the ENABLED bit, shifted
    //                                                                 down to the run/stop edge
    //             LocatorUpdate(locator, transform, time)          -- the record's 3x4 widened
    //                                                                 to a 4x4 with w = 0,0,0,1
    //             if OVERRIDE_VELOCITY: locator->mVel = record velocity; locator flag bit 1
    //             ScalerUpdate(scaler, record.mfStateBlendFactor)
    //             EffectSetWorldIndex(instance, record.muWorldIndex)
    //
    // ⚠ THE TIME IS THE **PUBLISHED** ONE, CONVERTED TO TICKS ONCE FOR THE WHOLE LOOP
    // (`v34[0] = (s32)(*v7 * 3000.0)` before the loop, then handed to both TriggerUpdate and
    // LocatorUpdate) -- not re-read per record and not the render data's.
    //
    // ⚠ THE THREE REGISTER CALLS TAKE A NULL NAME. LocatorRegister / ScalerRegister /
    // TriggerRegister each carve an anonymous binding object out of the Lion pools; the name
    // parameter is the authoring-time lookup and the runtime never uses it (`li r3, 0` at all
    // three call sites).
    //
    // ⚠ AND THE CREATE ARM IS ASSERTED, NOT GUARDED: the console asserts the slot's instance
    // pointer is null and its description non-null and then does the create regardless, which
    // is why a double-create shows up as an assert rather than as a leak.
    //
    // BeginSimulateDebris @0x82289A98 runs at its console position, right after ProcessEventQueue
    // (FX-CRASHVFX 2026-09-25; it was announced NOT REPRODUCED while the debris jobs were
    // placeholders). It is ahead of the effect loop on the console and does not feed it.
    // ⚠️ CORRECTED 2026-09-06: this list used to also name ProcessEventQueue @0x8229C418
    // "(the module's inter-thread event drain -- its queue is a placeholder)". Both halves of
    // that are now false -- the queue is the real VariableEventQueue<16384,16> and the drain
    // is bodied in ParticleModule_SparkEvents.cpp -- and DispatchThreadUpdate below CALLS it.
    // The log line this function writes already said so; only the banner was stale.
    // =========================================================================
    void LionEffect::LionMatrixConvert(const rw::math::vpu::Matrix44Affine& lMatIn, cMatrix& lmatOut)
    {
        lmatOut.SetAxisX(lMatIn.xAxis.GetX(), lMatIn.xAxis.GetY(), lMatIn.xAxis.GetZ(), 0.0f);
        lmatOut.SetAxisY(lMatIn.yAxis.GetX(), lMatIn.yAxis.GetY(), lMatIn.yAxis.GetZ(), 0.0f);
        lmatOut.SetAxisZ(lMatIn.zAxis.GetX(), lMatIn.zAxis.GetY(), lMatIn.zAxis.GetZ(), 0.0f);
        lmatOut.SetAxisW(lMatIn.wAxis.GetX(), lMatIn.wAxis.GetY(), lMatIn.wAxis.GetZ(), 1.0f);
    }

    void ParticleModule::DispatchThreadUpdate(const BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
    {
        const ParticleRenderData& lRenderData = *lpDispatchThreadInputBuffer->GetParticleRenderData();   // DWARF :1639
        const ParticleCpuMonitors& lCpuMonitors = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miDispatchThreadUpdate);

        const BrnGame::DispatchThreadInputBuffer::CappedInterThreadEventQueue* const lpInterThreadEventQueue =
            lpDispatchThreadInputBuffer->GetParticleInterThreadEventQueue();   // DWARF :1648
        ProcessEventQueue(lpInterThreadEventQueue, lRenderData);

        BeginSimulateDebris(lpDispatchThreadInputBuffer);

        const DispatchThreadUpdateData& lData = *lpDispatchThreadInputBuffer->GetParticleData();   // DWARF :1656

        cTime lCurrentTime;
        lCurrentTime.SetTimeSeconds(lData.mfCurrentTime);

        if (!mbPlayingEffectsSuspended)
        {
            for (u32 luIndex = 0; luIndex < lData.muChangedEffects; ++luIndex)
            {
                const LionEffect& lChangedEffect = lData.maChangedLionEffects[luIndex];
                const u32 luArrayIndex = lChangedEffect.muHandle & LionEffect::KU_HANDLE_INDEX_MASK;

                CGS_ASSERT_AT(luArrayIndex < KU_MAX_PLAYING_EFFECTS, "luArrayIndex < KU_MAX_PLAYING_EFFECTS",
                              CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1630);
                CGS_ASSERT_AT((lChangedEffect.muFlags & (LionEffect::EPPE_FLAG_CHANGED | LionEffect::EPPE_FLAG_IN_USE)) != 0,
                              "lChangedEffect.muFlags & ( LionEffect::ePPEFlagChanged | LionEffect::ePPEFlagInUse )",
                              CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1632);

                if (lChangedEffect.muFlags & LionEffect::EPPE_FLAG_KILL)
                {
                    cLionEffectManager::GetMe()->EffectDestroy(mapDispatchThreadLionEffects[luArrayIndex]);   // 0x8229C770
                    mapDispatchThreadLionEffects[luArrayIndex] = 0;
                }
                else
                {
                    if (lChangedEffect.muFlags & LionEffect::EPPE_FLAG_CREATE)
                    {
                        CGS_ASSERT_AT(mapDispatchThreadLionEffects[luArrayIndex] == 0,
                                      "mapDispatchThreadLionEffects[luArrayIndex] == NULL", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1645);
                        CGS_ASSERT_AT(lChangedEffect.mpLionEffectDefinition != 0,
                                      "lChangedEffect.mpLionEffectDefinition != NULL", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1647);

                        mapDispatchThreadLionEffects[luArrayIndex] = cLionFX::EffectCreate(
                            const_cast<cLionEffectDefinition*>(
                                static_cast<const cLionEffectDefinition*>(lChangedEffect.mpLionEffectDefinition)),
                            cLionFX::LocatorRegister(0), cLionFX::ScalerRegister(0), cLionFX::TriggerRegister(0), 0);
                    }

                    if (mapDispatchThreadLionEffects[luArrayIndex] != 0)
                    {
                        const cLionBindings& binding = mapDispatchThreadLionEffects[luArrayIndex]->GetBindings();

                        const bool lbIsEnabled = (lChangedEffect.muFlags & LionEffect::EPPE_FLAG_ENABLED) != 0;
                        cLionFX::TriggerUpdate(binding.GetpTrigger(), lbIsEnabled, lCurrentTime);

                        cMatrix lLionMat;
                        LionEffect::LionMatrixConvert(lChangedEffect.mTransform, lLionMat);

                        cParticleLocator* lpLocator = binding.GetpLocator();
                        cLionFX::LocatorUpdate(lpLocator, lLionMat, lCurrentTime);

                        if (lChangedEffect.muFlags & LionEffect::EPPE_FLAG_OVERRIDE_VELOCITY)
                        {
                            cVector lLionVector;
                            lLionVector.SetX(lChangedEffect.mVelocity.X());
                            lLionVector.SetY(lChangedEffect.mVelocity.Y());
                            lLionVector.SetZ(lChangedEffect.mVelocity.Z());
                            lLionVector.SetW(0.0f);
                            lpLocator->mVel    = lLionVector;
                            lpLocator->mFlags |= cParticleLocator::E_FLAG_EXTERNAL_VELOCITY;   // `|= 2`
                        }

                        cLionFX::ScalerUpdate(binding.GetpScaler(), lChangedEffect.mfStateBlendFactor, lCurrentTime);
                        cLionFX::EffectSetWorldIndex(mapDispatchThreadLionEffects[luArrayIndex], lChangedEffect.muWorldIndex);
                    }
                }
            }
        }

        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miDispatchThreadUpdate);
    }

    // =========================================================================
    // BeginParticleRenderJob  @0x8228A7C0 -- render thread, the spark half.
    //
    // The console's body, in order:
    //   1. if renderData->muCurrentFrame differs from the module-static last frame
    //      (dword_82CDB404 -- ONE static for the whole game, not a member):
    //        a. SparkFrameDataSet::Update(mParticleRenderJobDataSparks.mSparkFrameDataSet, camera view, camera
    //           projection, renderData->mfCurrentTimeStep) -- the ring advances by a DELTA;
    //        b. per spark array, the three-fsel max of its four lifetimes, then
    //           SparkBank::FreeUnusedBuckets on the regular bank AND the crash bank at
    //           frames[0].mfTimeStamp (`*(this + 151728)` == +0x250B0 == the ring's own
    //           newest timestamp -- so the retire clock is the ring's, not the sim's);
    //        c. remember whether ANY bank still holds a bucket. If none does, the ring is
    //           RESET to the current camera at time 0, collapsing the motion blur so the
    //           next spark does not streak from wherever the camera was minutes ago;
    //           if some do, the reset only happens on the camera-switched flag.
    //   2. clear the two batch arrays, flip and lock the spark and simple-particle vertex
    //      buffers, fill the two job parameter blocks and AddJobs both.
    //
    // ARTIST 8228A7C0: prepare both jobs while their vertex buffers remain locked.
    void ParticleModule::BeginParticleRenderJob(const ParticleRenderData& lRenderData)
    {
        const ParticleCpuMonitors& lCpuMonitors = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miBeginParticleRenderJob);

        static u32 luLastRenderedFrame = 0xFFFFFFFFu;   // DWARF :2144; ARTIST 0x82CDB404
        const bool lbDuplicateFrame = luLastRenderedFrame == lRenderData.muCurrentFrame;
        luLastRenderedFrame = lRenderData.muCurrentFrame;

        if (!lbDuplicateFrame)
        {
            const Matrix44Affine lViewMatrix = lRenderData.mCgsCamera.mView;
            const Matrix44       lProjMatrix = lRenderData.mCgsCamera.mProjection;

            mParticleRenderJobDataSparks.mSparkFrameDataSet.Update(lViewMatrix, lProjMatrix, lRenderData.mfCurrentTimeStep);

            // X360 only (0x8228A8B8..0x8228A994; the PS3 build frees by the current time and has no Reset for idle arrays).
            const f32 lfFrameTimeStamp = mParticleRenderJobDataSparks.mSparkFrameDataSet.GetFrame(0).mfTimeStamp;
            bool lbSparksActive = false;
            for (u32 luSparkArray = 0; luSparkArray < KU_NUM_SPARK_ARRAYS; ++luSparkArray)
            {
                maSparks[luSparkArray].FreeUnusedBuckets(lfFrameTimeStamp);
                const bool lbArrayActive = maSparks[luSparkArray].mRegularBank.mpBuckets != 0
                                        || maSparks[luSparkArray].mCrashBank.mpBuckets != 0;
                lbSparksActive = lbSparksActive || lbArrayActive;
            }

            if (!lbSparksActive)
            {
                mParticleRenderJobDataSparks.mSparkFrameDataSet.Reset(lViewMatrix, lProjMatrix, 0.0f);
            }
            else if (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagCameraSwitched)
            {
                mParticleRenderJobDataSparks.mSparkFrameDataSet.Reset(lViewMatrix, lProjMatrix, lfFrameTimeStamp);
            }
        }

        mParticleRenderJobDataParticles.mSimpleParticleBatchArray.Clear();
        mParticleRenderJobDataSparks.mSparkBatchArray.Clear();

        mVertexBufferManagerSparks.FlipBuffers();
        mVertexBufferManagerParticles.FlipBuffers();

        mParticleRenderJobDataSparks.mDestinationVertexBuffer    = mVertexBufferManagerSparks.Lock();
        mParticleRenderJobDataParticles.mDestinationVertexBuffer = mVertexBufferManagerParticles.Lock();

        mParticleRenderJobDataSparks.mCamera                 = lRenderData.mCgsCamera;
        mParticleRenderJobDataSparks.mpaSimpleParticleArrays = 0;
        mParticleRenderJobDataSparks.mpaSparkArrays          = maSparks;
        mParticleRenderJobDataSparks.mfCurrentTime           = lRenderData.mfCurrentTime;
        mParticleRenderJobDataSparks.mfTimeMultiplier        = lRenderData.mfTimeStepMultiplier;
        mParticleRenderJobDataSparks.mfWhiteLevel            = lRenderData.mfWhiteLevel;
        mParticleRenderJobDataSparks.mbIsCrash               = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0;
        mParticleRenderJobDataSparks.mbRenderParticles       = false;
        mParticleRenderJobDataSparks.mbRenderSparks          = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagRenderSparks) != 0;

        mParticleRenderJobDataParticles.mCamera                 = lRenderData.mCgsCamera;
        mParticleRenderJobDataParticles.mpaSimpleParticleArrays = maSimpleParticles;
        mParticleRenderJobDataParticles.mpaSparkArrays          = 0;
        mParticleRenderJobDataParticles.mfCurrentTime           = lRenderData.mfCurrentTime;
        mParticleRenderJobDataParticles.mfTimeMultiplier        = lRenderData.mfTimeStepMultiplier;
        mParticleRenderJobDataParticles.mfWhiteLevel            = lRenderData.mfWhiteLevel;
        mParticleRenderJobDataParticles.mbIsCrash               = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0;
        mParticleRenderJobDataParticles.mbRenderParticles       = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagRenderSimple) != 0;
        mParticleRenderJobDataParticles.mbRenderSparks          = false;

        CgsSystem::JobManager()->AddJobs(&mParticleRenderJobSparks, 1);
        CgsSystem::JobManager()->AddJobs(&mParticleRenderJobParticles, 1);

        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miBeginParticleRenderJob);
    }

    // ARTIST 8227A320: finish both jobs before unlocking either destination.
    void ParticleModule::WaitOnParticleRenderJob(const ParticleRenderData& data)
    {
        ParticleCpuMonitors& monitors = (data.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(monitors.miWaitOnParticleRenderJob);
        mParticleRenderJobSparks.WaitOn(0, 0, -1);
        mParticleRenderJobParticles.WaitOn(0, 0, -1);
        mVertexBufferManagerSparks.UnLock();
        mVertexBufferManagerParticles.UnLock();
        CgsDev::PerfMonCpu::StopMonitor(monitors.miWaitOnParticleRenderJob);
    }

    void ParticleModule::BuildLionVertexBuffers(const ParticleRenderData& lRenderData)
    {
        const ParticleCpuMonitors& lCpuMonitors = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miBuildLionVertexBuffers);

        const Matrix44Affine lViewMatrix     = lRenderData.mCgsCamera.mView;
        const Matrix44       lViewProjMatrix = lRenderData.mCgsCamera.GetViewProjectionMatrix();

        static u32 luLastRenderedFrame = 0xFFFFFFFFu;   // DWARF :2226; ARTIST 0x82CDB408
        const bool lbDuplicateFrame = luLastRenderedFrame == lRenderData.muCurrentFrame;
        luLastRenderedFrame = lRenderData.muCurrentFrame;

        if (!lbDuplicateFrame)
        {
            mTrailSystem.Update(lRenderData.mfCurrentTimeStep, lRenderData.mfCurrentTime, lViewProjMatrix);

            if (!mbPlayingEffectsSuspended)
            {
                CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miLionUpdate);
                cTime lCurrentTime;
                lCurrentTime.SetTimeSeconds(lRenderData.mfCurrentTime);
                cLionFX::Update(lCurrentTime);
                CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miLionUpdate);
            }
        }

        mLionBatchArray.Clear();
        mVertexBufferManagerLion.FlipBuffers();
        EffectsVertexBufferLocked& lLionVertexBuffer = mVertexBufferManagerLion.Lock();

        if (!mbPlayingEffectsSuspended)
        {
            CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miLionRender);

            rw::collision::Frustum lCameraFrustum;
            lRenderData.mCgsCamera.GetFrustum(lCameraFrustum);

            const rw::collision::Plane lRwPlane0 = lCameraFrustum.GetPlane(2);
            const rw::collision::Plane lRwPlane1 = lCameraFrustum.GetPlane(3);
            const rw::collision::Plane lRwPlane2 = lCameraFrustum.GetPlane(4);
            const rw::collision::Plane lRwPlane3 = lCameraFrustum.GetPlane(5);
            const rw::math::vpu::Vector4 lPackedFrustumLRTBxxxx(lRwPlane0.GetNormal().GetX(), lRwPlane1.GetNormal().GetX(), lRwPlane2.GetNormal().GetX(), lRwPlane3.GetNormal().GetX());
            const rw::math::vpu::Vector4 lPackedFrustumLRTByyyy(lRwPlane0.GetNormal().GetY(), lRwPlane1.GetNormal().GetY(), lRwPlane2.GetNormal().GetY(), lRwPlane3.GetNormal().GetY());
            const rw::math::vpu::Vector4 lPackedFrustumLRTBzzzz(lRwPlane0.GetNormal().GetZ(), lRwPlane1.GetNormal().GetZ(), lRwPlane2.GetNormal().GetZ(), lRwPlane3.GetNormal().GetZ());
            const rw::math::vpu::Vector4 lPackedFrustumLRTBdddd(lRwPlane0.GetDistance(), lRwPlane1.GetDistance(),
                                                              lRwPlane2.GetDistance(), lRwPlane3.GetDistance());
            const Matrix44 lPackedFrustumLRTB(lPackedFrustumLRTBxxxx, lPackedFrustumLRTByyyy,
                                              lPackedFrustumLRTBzzzz, lPackedFrustumLRTBdddd);

            mLionRenderer.SetCameraData(lRenderData.mCameraTransform, lViewMatrix, lViewProjMatrix, lPackedFrustumLRTB);

            cTime lCurrentTime;
            lCurrentTime.SetTimeSeconds(lRenderData.mfCurrentTime);
            if (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagRenderLion)
            {
                cLionFX::Render(lLionVertexBuffer, mLionBatchArray, lCurrentTime, 0, 0x3F);
            }

            CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miLionRender);
        }

        mVertexBufferManagerLion.UnLock();

        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miBuildLionVertexBuffers);
    }

    // =========================================================================
    // RenderFullResParticles  @0x8229AFD0  -- THE RENDER THREAD'S PARTICLE PASS.
    //   Its ONLY caller is BrnRendererModule::Render @0x8240BFA8 (pseudocode :899), on the
    //   render thread, between the corona pass and ResolveMSAA. The argument is the
    //   ParticleRenderData the update thread published into the dispatch-thread input
    //   buffer; the console reaches THIS module through that record's first word
    //   (`v53 = *(_DWORD *)v52`, i.e. mpParticleModule), which is why the call reads
    //   `RenderFullResParticles(renderData->mpParticleModule, renderData)`.
    //
    //   The console body, in order (asm/pseudocode 0x8229AFD0):
    //     v4 = (flags & 0x40) ? &unk_82FAB5D8 : &unk_82FAB598   -- the "Crash"/"Race" monitor set
    //     StartMonitor(v4[8])
    //     v5 = *(renderData + 520)                              -- mfWhiteLevel (+0x208)
    //     if (flags & 0x20) { StartMonitor(v4[9]);
    //                         TrailSystem::Render(this + 38672, v5);
    //                         StopMonitor(v4[9]); }              <-- THE TYRE MARKS
    //     EndSimulateDebris(this, renderData)
    //     if (flags & 4)   { the debris renderer's five arrays + the mgpActiveRenderer assert }
    //     if (flags & 2)   { SparkRenderer::Dispatch(...) }
    //     if (this[143670]) { cLionFX::Dispatch(...) }
    //     StopMonitor(v4[8])
    //
    //   Every branch is reproduced: the trail branch, EndSimulateDebris (since the debris
    //   simulation landed, FX-CRASHVFX 2026-09-25), the debris branch, the spark dispatch and
    //   the Lion dispatch.
    //
    //   THE PERFMON BRACKET IS NOT REPRODUCED, for this file's standing reason: nothing on
    //   this build calls PerfMonCpu::AddMonitor for the render-thread sets, so every id in
    //   both monitor blocks is 0 and a bracket here would time one shared id. (Same call
    //   BrnRendererModule.cpp makes for the corona pass, same paragraph.)
    // =========================================================================
    void ParticleModule::RenderFullResParticles(const ParticleRenderData& lRenderData)
    {
        const ParticleCpuMonitors& lCpuMonitors = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miRenderFullResParticles);

        const f32 lfWhiteLevel = lRenderData.mfWhiteLevel;   // DWARF :2473

        if (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagRenderTrails)
        {
            CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miTrailsRender);
            mTrailSystem.Render(lfWhiteLevel);
            CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miTrailsRender);
        }

        EndSimulateDebris(lRenderData);

        if (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagRenderDebris)
        {
            CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miDebrisRender);

            bool lbIsCrashing = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0;

            mDebrisRenderer.BeginRender(lRenderData.mCgsCamera.GetViewProjectionMatrix(),
                                        lRenderData.mvSunDirection,
                                        lRenderData.mvSunColour,
                                        lRenderData.mvAmbientColour,
                                        lRenderData.mCameraTransform.wAxis);

            for (s32 lnCount = 0; lnCount < static_cast<s32>(KU_NUM_DEBRIS_ARRAYS); ++lnCount)   // DWARF :2513
            {
                mDebrisRenderer.RenderDebrisArray(lRenderData.mfCurrentTime, &maDebris[lnCount],
                                                  static_cast<Native::EDebrisArrayID>(lnCount), lbIsCrashing);
            }

            mDebrisRenderer.EndRender();

            CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miDebrisRender);
        }

        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miSparksDispatch);
        if (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagRenderSparks)
        {
            renderengine::VertexBuffer* const lpSparksVertexBuffer = mVertexBufferManagerSparks.GetVertexBuffer();
            mSparkRenderer.Dispatch(lRenderData.mCgsCamera.mProjection, lpSparksVertexBuffer,
                                    mParticleRenderJobDataSparks.mSparkBatchArray);
        }
        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miSparksDispatch);

        // The junkyard draws its Lion effects here, at full resolution; elsewhere the quarter-res pass does.
        if (mbIsInJunkyard)
        {
            CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miLionDispatch);
            renderengine::VertexBuffer* const lpLionVertexBuffer = mVertexBufferManagerLion.GetVertexBuffer();
            const f32  lfNearPlane                 = lRenderData.mCgsCamera.GetNearClipPlane();
            const f32  lfFarPlane                  = lRenderData.mCgsCamera.GetFarClipPlane();
            const f32  KF_LION_DEPTH_FADE_DISTANCE = 0.6f;   // 0x82004D00
            const bool lbEnableZFade               = false;
            cLionFX::Dispatch(lpLionVertexBuffer, mLionBatchArray, lfWhiteLevel, lbEnableZFade, lfNearPlane, lfFarPlane,
                              KF_LION_DEPTH_FADE_DISTANCE, 0.0f, 0.0f, 0);
            CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miLionDispatch);
        }

        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miRenderFullResParticles);
    }

    // =========================================================================
    // THE DEBRIS SIMULATION (FX-CRASHVFX, crash parity 2026-09-25)
    //
    // BeginSimulateDebris  @0x82289A98 (245 instr, dispatch thread)
    //   1. every array's FreeExpiredBuckets(time, reduced-frame-rate bit) -- the recycle window is
    //      10 s in crash mode, 2 s otherwise;
    //   2. the wait count to 0; and ONLY IF the step is positive (`fcmpu f13, 0.0 ; ble`, so a NaN
    //      step builds no job either):
    //   3. per array, BrnDebrisArrayLite::Initialize into the next free DebrisUpdateJobData
    //      (list head, preset bounciness / drag, collision = the reduced-frame-rate bit -- debris
    //      collides with the crash triangle cache only in crash mode); an array with no live bucket
    //      is skipped, its slot reused by the next;
    //   4. a used slot gets one array, the dispatch buffer's crash triangle cache, the time, the
    //      step and a Random of its own: SetSeed(mRandom.RandomUInt()) (0x82289C24..0x82289DF0 --
    //      the high word of the module's seed, one LCG step, then the eight-slot priming);
    //   5. AddJobs(gJobScheduler @0x830EA650, maDebrisUpdateJob, count) after the count <= 5 check.
    //      ⭐ HERE each job runs to completion in place instead -- the one scheduling difference
    //      (BrnDebrisArrayLite.h). The debris is integrated before the render reads it, as on the
    //      console.
    //
    // THE STEP is DispatchThreadUpdateData+4, read VERBATIM (`lfs f13, 4(r29)` at 0x82289B18): PreRenderUpdate
    // copies it from the render data's mfCurrentTimeStep, the update frame's sum of scaled sim sub-steps
    // (ParticleModule::Update adds each, 0x8228185C..0x82281870; ParticleModule::StartOfFrame, inlined into
    // BrnGameModule::OnStartOfUpdateFrame @0x823A8BB0, clears it every update frame).
    // CORRECTED 2026-09-25 (FX-CRASHVFX): while the PC lacked that clear the field was the seconds since boot --
    // the glass live run scratch/bugtest/runs/fxcrashvfx_glass/20260925_113502 integrated its pieces with
    // dt = 21.8 s at t = 24.3 and every one blew up to inf / NaN within 30 frames -- and 10adbe10 took the first
    // difference of it here (sfLastDebrisTimeStepSum), as the spark ring and the trails did. With the clear
    // restored the difference would be wrong, and it is gone.
    // =========================================================================
    void ParticleModule::BeginSimulateDebris(const BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
    {
        const DispatchThreadUpdateData& lData = *lpDispatchThreadInputBuffer->GetParticleData();   // DWARF :1014
        const BrnEffects::BrnCrashTriangleCache* const lpTriCache = lpDispatchThreadInputBuffer->GetBufferCrashTriangleCache();
        const ParticleRenderData& lRenderData = *lpDispatchThreadInputBuffer->GetParticleRenderData();
        const bool lbIs30fps = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0;
        const bool lbCollisionEnabled = lbIs30fps;

        for (u32 luCount = 0; luCount < KU_NUM_DEBRIS_ARRAYS; ++luCount)
        {
            maDebris[luCount].FreeExpiredBuckets(lData.mfCurrentTime, lbIs30fps);
        }

        muNumDebrisUpdateJobsToWaitOn = 0;

        if (lData.mfCurrentTimeStep > 0.0f)
        {
            for (u32 luCount = 0; luCount < KU_NUM_DEBRIS_ARRAYS; ++luCount)
            {
                const bool lbUpdate = maDebrisUpdateJobData[muNumDebrisUpdateJobsToWaitOn].maDebrisArrays[0].Initialize(
                                          &maDebris[luCount], lbCollisionEnabled);
                if (lbUpdate)
                {
                    maDebrisUpdateJobData[muNumDebrisUpdateJobsToWaitOn].muNumDebrisArrays = 1;
                    maDebrisUpdateJobData[muNumDebrisUpdateJobsToWaitOn].mpTriCache        = lpTriCache;
                    maDebrisUpdateJobData[muNumDebrisUpdateJobsToWaitOn].mfCurrentTime     = lData.mfCurrentTime;
                    maDebrisUpdateJobData[muNumDebrisUpdateJobsToWaitOn].mfTimeStep        = lData.mfCurrentTimeStep;
                    maDebrisUpdateJobData[muNumDebrisUpdateJobsToWaitOn].mRandom.SetSeed(mRandom.RandomUInt());
                    ++muNumDebrisUpdateJobsToWaitOn;
                }
            }

            if (muNumDebrisUpdateJobsToWaitOn != 0)
            {
                CGS_ASSERT_AT(muNumDebrisUpdateJobsToWaitOn <= KU_DEBRISUPDATE_NUMJOBS,
                              "muNumDebrisUpdateJobsToWaitOn <= KU_DEBRISUPDATE_NUMJOBS", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1045);
                CgsSystem::JobManager()->AddJobs(maDebrisUpdateJob, muNumDebrisUpdateJobsToWaitOn);
            }
        }
    }

    // =========================================================================
    // EndSimulateDebris  @0x8227A1F0 (50 instr, render thread) -- the monitor set chosen by the render data's
    // reduced-frame-rate bit (0x8227A1FC `lhz 0x200(r4)`, `rlwinm 0x19,0x19`), StartMonitor on the set's +0x28
    // monitor (WaitOnDebrisUpdateJob, 0x8227A224), the count check (UNSIGNED: an unpaired -1 fails it, as on
    // the console), EA::Jobs::Job::WaitOn per started job (0x8227A288: r4 = r5 = 0, r6 = -1; jobs at this + 0x26400,
    // stride 0x350), StopMonitor, and the count back to -1.
    // =========================================================================
    void ParticleModule::EndSimulateDebris(const ParticleRenderData& lRenderData)
    {
        const ParticleCpuMonitors& lCpuMonitors = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miWaitOnDebrisUpdateJob);
        CGS_ASSERT_AT(muNumDebrisUpdateJobsToWaitOn <= KU_DEBRISUPDATE_NUMJOBS,
                   "muNumDebrisUpdateJobsToWaitOn <= KU_DEBRISUPDATE_NUMJOBS", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1068);
        for (u32 luDebrisUpdateJob = 0; luDebrisUpdateJob < muNumDebrisUpdateJobsToWaitOn; ++luDebrisUpdateJob)
        {
            maDebrisUpdateJob[luDebrisUpdateJob].WaitOn(0, 0, -1);
        }
        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miWaitOnDebrisUpdateJob);
        muNumDebrisUpdateJobsToWaitOn = 0xFFFFFFFFu;
    }

    // ARTIST 82294A20. Locals follow DWARF's variable hints (_compile/BrnEffectsUnity.cpp, the ParticleModule.cpp:2597..:2610
    // entries): lCpuMonitors, lpParticlesVertexBuffer, the pre-Lion and total batch counts, lfNearPlane / lfFarPlane (the
    // Camera accessors DWARF's call list names), lfWhiteLevel, lbIs30fps and lbDoSimpleParticleZFade; r5 is the z-fade target
    // lpZFadeRenderTarget consumed by both simple passes.
    void ParticleModule::RenderQuarterResParticles(const ParticleRenderData& lRenderData, CgsRenderTarget* lpZFadeRenderTarget)
    {
        const ParticleCpuMonitors& lCpuMonitors = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate)
            ? gaCpuMonitors[1] : gaCpuMonitors[0];
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miRenderQuarterResParticles);
        renderengine::VertexBuffer* const lpParticlesVertexBuffer = mVertexBufferManagerParticles.GetVertexBuffer();
        const u32 luSimpleParticleBatchCountPreLion = mParticleRenderJobDataParticles.mSimpleParticleBatchArray.GetPreLionCount();
        const u32 luSimpleParticleBatchCount = mParticleRenderJobDataParticles.mSimpleParticleBatchArray.GetLength();
        const f32 lfNearPlane = lRenderData.mCgsCamera.GetNearClipPlane();
        const f32 lfFarPlane = lRenderData.mCgsCamera.GetFarClipPlane();
        const f32 lfWhiteLevel = lRenderData.mfWhiteLevel;
        const bool lbIs30fps = (lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0;
        const bool lbDoSimpleParticleZFade = lbIs30fps || mbZFadeEnabled;
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miSimpleParticlesDispatch);
        mSimpleParticleRenderer.Dispatch(lpParticlesVertexBuffer, mParticleRenderJobDataParticles.mSimpleParticleBatchArray,
                                         0, luSimpleParticleBatchCountPreLion, lpZFadeRenderTarget, lfNearPlane, lfFarPlane,
                                         lbDoSimpleParticleZFade);
        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miSimpleParticlesDispatch);
        if (!mbIsInJunkyard)
        {
            CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miLionDispatch);
            renderengine::VertexBuffer* const lpLionVertexBuffer = mVertexBufferManagerLion.GetVertexBuffer();   // DWARF :2646
            // DWARF :2649: a function-local const, 0x82004D00 == 0x3F19999A == 0.6 (read with tools/re/x360rd.py), the depth-fade
            // distance handed to cLionFX::Dispatch at 0x82294BC0 (ARTIST loads it with f4 after the GetVertexBuffer call).
            const f32 KF_LION_DEPTH_FADE_DISTANCE = 0.6f;
            cLionFX::Dispatch(lpLionVertexBuffer, mLionBatchArray,
                lfWhiteLevel, false, lfNearPlane, lfFarPlane, KF_LION_DEPTH_FADE_DISTANCE, 0.0f, 0.0f, 0);
            CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miLionDispatch);
        }
        CgsDev::PerfMonCpu::StartMonitor(lCpuMonitors.miSimpleParticlesDispatch);
        mSimpleParticleRenderer.Dispatch(lpParticlesVertexBuffer, mParticleRenderJobDataParticles.mSimpleParticleBatchArray,
                                         luSimpleParticleBatchCountPreLion, luSimpleParticleBatchCount, lpZFadeRenderTarget,
                                         lfNearPlane, lfFarPlane, lbDoSimpleParticleZFade);
        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miSimpleParticlesDispatch);
        CgsDev::PerfMonCpu::StopMonitor(lCpuMonitors.miRenderQuarterResParticles);
    }

    // Native absolute layout pin. Never executed (offsetof checks resolved at compile time inside an
    // uncalled function) -- fails the gate compile if any tail placeholder/pad drifts
    // from the X360 ctor (@0x827E2218) store offsets. The sentinel pair at +0x25CD0/
    // +0x25D08 is anchored off r11 = this + 0x25A80 (stw r10,0x250 / stw r9,0x288;
    // r9==r10==-1).
    //
    // The whole tail (from miLionBatchCount onward, up to the spawn-buffer pointer) is pointer-free (s32 sentinels and
    // u8[] pads/placeholders), so its byte offsets are identical on the X360 4-byte-
    // pointer ABI and on the gate's host ABI. We therefore pin every tail member as a
    // delta from the +0x22190 anchor: each delta == the X360 absolute offset minus
    // 0x22190, which is exactly what the asm proves. (Members BEFORE the anchor contain
    // host-width pointers -- mList / the five ContainedInterface vtables -- whose host
    // size differs from the console's 4 bytes, so their ABSOLUTE host offset is not the
    // console offset and is intentionally not asserted here.)
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mLionBatchArray) == 0x231C4), "ARTIST native mLionBatchArray");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mParticleRenderJobSparks) == 0x249D0), "ARTIST native mParticleRenderJobSparks");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mParticleRenderJobDataSparks) == 0x24D80), "ARTIST native mParticleRenderJobDataSparks");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mParticleRenderJobParticles) == 0x25700), "ARTIST native mParticleRenderJobParticles");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mParticleRenderJobDataParticles) == 0x25A80), "ARTIST native mParticleRenderJobDataParticles");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, maDebrisUpdateJob) == 0x26400), "ARTIST native maDebrisUpdateJob");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, maDebrisUpdateJobData) == 0x27500), "ARTIST native maDebrisUpdateJobData");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, muNumDebrisUpdateJobsToWaitOn) == 0x27780), "ARTIST native muNumDebrisUpdateJobsToWaitOn");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mInterThreadEventQueue) == 0x27784), "ARTIST native mInterThreadEventQueue");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mDebrisSpawnBufferHeader) == 0x2B7A0), "ARTIST native mDebrisSpawnBufferHeader.mu16DebrisCount");
        CGS_STATIC_ASSERT((offsetof(ParticleModule, mpDebrisSpawnBuffer) == 0x2B7B0), "ARTIST native mpDebrisSpawnBuffer");
        CGS_STATIC_ASSERT((sizeof(EA::Jobs::Job) == 0x350), "ARTIST native Job extent");
        CGS_STATIC_ASSERT((sizeof(LionBatchArray) == 0x1804), "ARTIST Lion batch array");
        (void)&_AssertLayout;
    }
}
