// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. TriangleCacheManager::ProcessRemoveFromCacheEvents 0x828B2710): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameShared/GameClasses/SceneManager/CacheManager/CgsTriangleCacheManager.h"

#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h" // InSceneUpdateInterface (mAddToCacheQueue / mRemoveFromCacheQueue)
#include "GameShared/GameClasses/Core/CgsAssert.h"                             // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                     // [DIAG] gpDebugPrint

#include <stdlib.h> // [DIAG] getenv -- BRN_PROP_DIAG latch only


#define CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CacheManager/CgsTriangleCacheManager.cpp"

// ============================================================================
// The TriangleCacheManager's per-frame SLOT BOOKKEEPING, reconstructed from
// BURNOUT_X360_ARTIST.XEX. Four functions, all driven (in this order) by
// SceneManagerModule::StartUpdateTriangleCache @0x828C73D8:
//
//   CgsSceneManager::TriangleCacheManager::ProcessRemoveFromCacheEvents      @0x828B2710 (346)
//   CgsSceneManager::TriangleCacheManager::ProcessAddToCacheEvents           @0x828B2C78 (222)
//   CgsSceneManager::TriangleCacheManager::ProcessUpdateCachedPositionEvents @0x828BE898 (279)
//   CgsSceneManager::CacheSlot::UpdateCachedObject                           @0x828BE660 (54)
//
// This is the WRITE side of the cache's slot table: which of the 298 cache slots
// are claimed, where each claimed object is, and which of them need their triangle
// set rebuilt this frame. The READ side (GetTrianglesForCachedObject / the
// SceneManagerIO::TriangleCacheInterface accessors) was already reconstructed and is
// what AddRaceCarTractionLineTests calls.
//
// ⭐⭐ REACHABILITY. All three Process* have TWO console callers:
//   * SceneManagerModule::StartUpdateTriangleCache (CgsSceneManagerModule.cpp), EVERY FRAME;
//   * SceneManagerModule::BridgeInputSceneUpdateInterfaceToSubModules -- the PREPARE path (the
//     bridge runs these three only when its lbPrepare argument is set). It is the one that drains
//     VehicleManager::PrepareTriangleCache's 28 InEventAddToCache out of a scene input buffer that
//     is destroyed in the same call.
// RUNTIME-WITNESSED: ProcessAddToCacheEvents claims 28 slots (8 race cars + 20 traffic) during
// WorldModule::Prepare's physics stage. PROPS CLAIM SLOTS TOO, and by name:
//   * BrnPhysics::Props::PropManager::ProcessAddPropInstanceEvents (PropManager_wQ2_06.cpp:560)
//     posts one InEventAddToCache per whole prop at KI_PROP_CACHE_START_INDEX + slot (28..42);
//   * ...::CreatePart (PropManager_wQ2_04.cpp:361) posts one per part at
//     KI_PROP_PART_CACHE_START_INDEX + slot (43..72);
//   * ...::RemoveProp / RemovePart (PropManager_wQ2_04.cpp:639 / :558) post the matching
//     InEventRemoveFromCache, and ...::RemoveAllPropsAndParts (PropManager_wQ6_01.cpp:250 / :264,
//     landed wave Q6) posts one for every live prop AND every live part on world unload.
// All three TUs are mounted.
// The steady-state used count is therefore 28 + (live physical props) + (live physical parts) and
// is NOT statically re-derivable. It is now MEASURED at run time by the one-shot
// `[Q6-tcache] first prop cache slot seated` line in ProcessAddToCacheEvents below -- read that,
// do not inherit a number from this banner.
// ⚠️ Nothing here fills the cache with TRIANGLES -- that is StartUpdateTriangleCaches
// (CgsTriangleCacheManager_Update.cpp) + the PolygonSoupTesterJob fill path, and it only runs for
// slots marked DIRTY, which needs the position half (PhysicsModule::UpdateCachedPositions).
//
// ⭐⭐ WAVE Q6 ROUND 2 (2026-08-19) -- WHAT THE FOUR "Trying to remove unused triangle cache slot"
// ASSERTS IN scratch/flow_run/20260819_115004/BrnGame.log:11541/:11558/:11575/:11592 ACTUALLY WERE.
// The round-1 follow-up handed to this cluster read "the prop triangle-cache ADD leg is not seating
// slots". MEASURED, and it is NOT: the four asserts are cross-frame DOUBLE REMOVES, and this
// manager was reporting the truth. The proof is static and does not need a boot:
//   1. All four fired from SceneManagerModule::BridgeInputSceneUpdateInterfaceToSubModules (leg 6,
//      the `lbPrepare` arm) on the log's own callstacks, i.e. off BrnWorldModule.cpp:3018's
//      post-physics UpdateScene(..., lbPrepare = true) -- the pass that drains the scene input
//      buffer WorldBridgePhysicsToScene.cpp:53 filled from the PHYSICS module's staged interface.
//   2. In that same log there are exactly FOUR `mUsedProps.IsBitSet( luPropIndex )` asserts
//      (PropManager_wQ2_04.cpp:611) from RemoveProp <- ProcessRemovePropInstanceEvents, and exactly
//      FOUR `Physics: Bad search for a Rigid body`. One-to-one-to-one: twelve asserts, four events.
//   3. RemoveProp posts its InEventRemoveFromCache FIRST (PropManager_wQ2_04.cpp:640),
//      UNCONDITIONALLY, and only then asserts that the prop's own slot was still in use. So a
//      SECOND RemoveProp on an already-retired prop necessarily posts a second remove for a cache
//      slot this manager had already freed -- which is precisely `!mUsedCacheSlots.IsBitSet(slot)`
//      with the add nowhere in this frame's queue.
//   4. ProcessAddPropInstanceEvents posts the ADD through the SAME `lpSceneInput` pointer, in the
//      SAME PropManager::ProcessInputsPreScene call, as the REMOVE that demonstrably arrived. If
//      the remove reaches this manager, the add does too; there is no route on which one survives
//      the buffer hop and the other does not.
// The upstream cause is the one wave Q6 round 1 closed (PropManager::OutputUpdatedProps was an
// inert gate, so ReadUpdatedBodies retired props silently and the world later re-removed them).
// The newest drive run scratch/flow_run/20260819_135113/BrnGame.log has ZERO asserts of all three
// families -- but it also ENDS ~300 log lines before the point at which the 115004 run first fired
// them, so treat that as consistent-with, NOT as proof. The `[Q6-tcache]` lines added below are the
// proof; they name the slot on both legs.
// NOTHING WAS "FIXED" HERE TO SILENCE THOSE ASSERTS. The two changes to the remove leg below make
// it fire MORE, not less, because the console fires more (see the ⭐ decode on that function).
//
// ---------------------------------------------------------------------------
// SOURCES / METHOD (per the standing discipline: read the ASM, not the pseudocode)
// The Hex-Rays output for all three Process* functions is ~80% CgsDev::StrStreamBase
// assert-message formatting, which buries the work; every decode below is off the
// disassembly. The three event record layouts were NOT inferred here -- they are the
// DWARF-authoritative structs already committed in CgsTriangleCacheManagerIO.h, and
// they independently predicted the exact fields the asm reads (mfCacheSphereRadius at
// +4 for Add, mNewPositionAndRadius at +0x10 for Update). The queue member offsets the
// caller folds in (+0xC4930 / +0xC5290) and the one this TU re-derives (+0xC77E0) match
// the offsets already documented on InSceneUpdateInterface's members, so every queue
// here is reached BY NAME.
//
// ⚠️ VMX LOWERING, flagged rather than hidden: the X360 touches CacheSlot's two
// 16-byte sphere fields with lvx128/vrlimi128/stvx128 lane merges. A `vrlimi128 vD,vS,1,0`
// inserts one lane (the w lane) of vS into vD, i.e. it is a single-component write that
// the compiler expressed as a whole-vector read-modify-write. Those are lowered here to
// plain scalar assignments of the field concerned; that is faithful to the source shape
// (Sphere::SetRadius / SetPosition) and observationally identical, but it is NOT a
// store-for-store transcription of the SIMD and is called out at each site.
// ============================================================================

namespace CgsSceneManager
{
    // ========================================================================
    // [DIAG] NOT IN THE X360 BINARY -- wave Q6 round 2 slot-ownership probe.
    //
    // Everything in this block is file-static: the TriangleCacheManager's own layout is pinned by
    // CgsTriangleCacheManager_embed_check.cpp and by the console offsets this TU decodes
    // (mpaCachedObjectSlots at +4, mUsedCacheSlots at +8), so NOT ONE BYTE of diagnostic state may
    // live on the class. The counters below therefore sit beside the code, not inside the object.
    // There is one TriangleCacheManager in the process (SceneManagerModule::mTriangleCacheManager);
    // if a second one is ever constructed these counters merge the two, which is stated here rather
    // than defended, because a merged count still answers the only question they are asked.
    //
    // WHY THEY EXIST: the question "did the prop ADD leg ever seat a slot?" cannot be answered from
    // the used bitmap at the moment the remove asserts -- by then the bit is gone either way. The
    // seat/free tallies distinguish "never seated" (seated == 0) from "seated then freed already"
    // (seated >= 1 && freed >= 1, i.e. a DOUBLE REMOVE upstream), which is exactly the fork the
    // round-1 follow-up left open.
    //
    // The window labels are DIAGNOSTIC LABELS ONLY. GameShared must not depend on GameSource, so
    // the two boundaries are spelled here as diag-local literals rather than by including the prop
    // headers; their provenance is the DWARF (BrnTriangleCacheConstants.h:36 KI_PROP_CACHE_START_
    // INDEX == 28, :37 KI_PROP_PART_CACHE_START_INDEX == 43) and the producers cited in the banner.
    // If a future wave re-homes those constants, this label mapping is the thing to re-check -- a
    // wrong label here would be a wrong comment, not just a cosmetic one.
    // ========================================================================
    namespace
    {
        const s32 KI_DIAG_PROP_WINDOW_FIRST = 28;   // DWARF BrnTriangleCacheConstants.h:36
        const s32 KI_DIAG_PART_WINDOW_FIRST = 43;   // DWARF BrnTriangleCacheConstants.h:37

        const char* DiagSlotOwner( s32 liCacheSlot )
        {
            if ( liCacheSlot >= KI_DIAG_PART_WINDOW_FIRST ) { return "part"; }
            if ( liCacheSlot >= KI_DIAG_PROP_WINDOW_FIRST ) { return "prop"; }
            return "vehicle/traffic";
        }

        // Per-slot lifetime tallies. u16 wraps after 65535 claims of one slot; the counters are only
        // ever read as "zero / non-zero" plus a rough magnitude, so wrap is harmless and is not
        // guarded (guarding it would put a branch on the diag arm for nothing).
        u16 sauDiagSeatCount[KU_MAX_CACHED_OBJECTS] = { 0 };
        u16 sauDiagFreeCount[KU_MAX_CACHED_OBJECTS] = { 0 };

        // The console indexes its 48-byte slot array with an event field whose bounds check is a
        // CGS_ASSERT -- i.e. a tripwire, not a guard. Diagnostics must not inherit that: an
        // out-of-range slot would make this file WRITE out of bounds for no reason other than
        // logging. These three keep the diag arm total, and are the only place in this TU where a
        // bound is enforced rather than asserted.
        bool DiagSlotInRange(s32 liCacheSlot)
        {
            return static_cast<u32>(liCacheSlot) < KU_MAX_CACHED_OBJECTS;
        }
        void DiagCount(u16* lpaCounters, s32 liCacheSlot)
        {
            if (DiagSlotInRange(liCacheSlot)) { ++lpaCounters[liCacheSlot]; }
        }
        s32 DiagRead(const u16* lpaCounters, s32 liCacheSlot)
        {
            return DiagSlotInRange(liCacheSlot) ? static_cast<s32>(lpaCounters[liCacheSlot]) : -1;
        }
    }

    // ------------------------------------------------------------------------
    // ARTIST 0x828BE660 and DecFIGS CgsTriangleCacheManager.cpp:69-88.
    // The inner sphere follows the object. If its bounds escape the cached sphere
    // or the slot is empty, move the cached centre while retaining the cached radius.
    void CacheSlot::UpdateCachedObject(const TriangleCacheManagerIO::InEventUpdateCachedPosition& lrEvent)
    {
        const VecFloat lvfNewSphereRadius(lrEvent.mNewPositionAndRadius.GetPlus().GetFloat());
        const Vector3 lNewSphereCentre = lrEvent.mNewPositionAndRadius.GetVector3();

        mInnerSpherePositionAndRadius.SetVector3(lNewSphereCentre);
        mInnerSpherePositionAndRadius.SetPlus(lvfNewSphereRadius);

        mbIsDirty = false;

        const Vector3 lDisplVec = lNewSphereCentre - mLastCachedSphere.mData.GetVector3();
        const VecFloat lDisplMag = rw::math::vpu::Magnitude(lDisplVec);
        const VecFloat lvfCachedRadius = mLastCachedSphere.mData.GetPlus();
        if ((lDisplMag + lvfNewSphereRadius > lvfCachedRadius) || (miNumCachedTriangleBatches == 0))
        {
            mLastCachedSphere.mData.SetVector3(lNewSphereCentre);
            mbIsDirty = true;
        }
    }

    // CgsTriangleCacheManager.cpp:237 and ARTIST 0x828B2710.
    // Report all matching earlier removes and same-frame adds before the unused-slot
    // assertion. The slot release clears the dirty flag, overflow, sphere and used bit.
    void TriangleCacheManager::ProcessRemoveFromCacheEvents(
        const SceneManagerIO::InSceneUpdateInterface& lrSceneUpdate)
    {
        const CgsModule::EventQueue<TriangleCacheManagerIO::InEventRemoveFromCache,
                                    KU_MAX_CACHED_OBJECTS>& lrRemoveQueue =
            lrSceneUpdate.mRemoveFromCacheQueue;

        for (s32 liEventIndex = 0; liEventIndex < lrRemoveQueue.GetLength(); ++liEventIndex)
        {
            const TriangleCacheManagerIO::InEventRemoveFromCache& lEvent = lrRemoveQueue.GetEvent(liEventIndex);
            if (!mUsedCacheSlots.IsBitSet(lEvent.miCacheSlot))
            {
                for (s32 liRemoveEventIndex = 0; liRemoveEventIndex < liEventIndex; ++liRemoveEventIndex)
                {
                    if (lrRemoveQueue.GetEvent(liRemoveEventIndex).miCacheSlot == lEvent.miCacheSlot)
                    {
                        CGS_FAIL_STREAM_AT("Trying to remove triangle cache slot twice: " << lEvent.miCacheSlot << "\n",
                                           CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE, 255);
                    }
                }
                s32 liAddEventIndex = 0;
                if (lrSceneUpdate.mAddToCacheQueue.GetLength() > 0)
                {
                    const CgsModule::EventQueue<TriangleCacheManagerIO::InEventAddToCache,
                                                KU_MAX_CACHED_OBJECTS>& lrAddQueue = lrSceneUpdate.mAddToCacheQueue;
                    do
                    {
                        if (lrAddQueue.GetEvent(liAddEventIndex).miCacheSlot == lEvent.miCacheSlot)
                        {
                            CGS_FAIL_STREAM_AT("Trying to add and remove triangle cache slot in the same frame: " << lEvent.miCacheSlot << "\n",
                                               CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE, 261);
                        }
                        ++liAddEventIndex;
                    } while (liAddEventIndex < lrSceneUpdate.mAddToCacheQueue.GetLength());
                }
                CGS_FAIL_STREAM_AT("Trying to remove unused triangle cache slot: " << lEvent.miCacheSlot << "\n",
                                   CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE, 263);
            }

            CacheSlot& lrSlot = mpaCachedObjectSlots[lEvent.miCacheSlot];
            lrSlot.mLastCachedSphere.mData.SetVector3(Vector3(__vspltisw(0)));
            lrSlot.mbIsDirty = false;
            lrSlot.miOverflow = 0;
            lrSlot.mLastCachedSphere.mData.SetPlus(VecFloat(__vspltisw(0)));
            mUsedCacheSlots.UnSetBit(lEvent.miCacheSlot);
        }
    }

    // CgsTriangleCacheManager.cpp:288 and ARTIST 0x828B2C78.
    // The slot claim writes the radius in lane W and resets the batch count.
    void TriangleCacheManager::ProcessAddToCacheEvents(
        const CgsModule::EventQueue<TriangleCacheManagerIO::InEventAddToCache,
                                    KU_MAX_CACHED_OBJECTS>& lrQueue)
    {
        for (s32 liEventIndex = 0; liEventIndex < lrQueue.GetLength(); ++liEventIndex)
        {
            const TriangleCacheManagerIO::InEventAddToCache& lEvent = lrQueue.GetEvent(liEventIndex);
            CGS_ASSERT_AT(!mUsedCacheSlots.IsBitSet(lEvent.miCacheSlot),
                "!mUsedCacheSlots.IsBitSet( lEvent.miCacheSlot )", CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE, 298);
            CacheSlot& lrSlot = mpaCachedObjectSlots[lEvent.miCacheSlot];
            lrSlot.mLastCachedSphere.mData.SetPlus(VecFloat(lEvent.mfCacheSphereRadius));
            lrSlot.miNumCachedTriangleBatches = 0;
            mUsedCacheSlots.SetBit(lEvent.miCacheSlot);
        }
    }

    // CgsTriangleCacheManager.cpp:320 and ARTIST 0x828BE898.
    // Report invalid cache-slot state, update the slot and track the largest radius
    // of the slots covered by KI_MAX_RADIUS_TRACKED_SLOTS.
    CGS_STATIC_ASSERT(sizeof(VecFloat) == 0x10, "Native cached radius broadcast size");
    CGS_STATIC_ASSERT(offsetof(TriangleCacheManager, mvfMaxRadiusSoFar) == 0x40,
                      "Native cached maximum radius offset");

    void TriangleCacheManager::ProcessUpdateCachedPositionEvents(
        const CgsModule::EventQueue<TriangleCacheManagerIO::InEventUpdateCachedPosition,
                                    KU_MAX_CACHED_OBJECTS>& lrQueue)
    {
        for (s32 liEventIndex = 0; liEventIndex < lrQueue.GetLength(); ++liEventIndex)
        {
            const TriangleCacheManagerIO::InEventUpdateCachedPosition& lEvent = lrQueue.GetEvent(liEventIndex);
            CGS_ASSERT_STREAM_AT(mUsedCacheSlots.IsBitSet(lEvent.miCacheSlot),
                "Bit not set for event index " << liEventIndex
                << "\n lEvent.miCacheSlot = " << lEvent.miCacheSlot
                << "\n lEvent.mPositionAndRadius = " << Vector4(lEvent.mNewPositionAndRadius.mV)
                << "\n", CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE, 328);

            mpaCachedObjectSlots[lEvent.miCacheSlot].UpdateCachedObject(lEvent);

            if (lEvent.miCacheSlot < KI_MAX_RADIUS_TRACKED_SLOTS)
            {
                if (lEvent.mNewPositionAndRadius.GetPlus() > mvfMaxRadiusSoFar)
                {
                    mvfMaxRadiusSoFar = lEvent.mNewPositionAndRadius.GetPlus();
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                    {
                        (*CgsDev::Log::gpDebugPrint) << "\nNew largest cache radius: " << mvfMaxRadiusSoFar.GetFloat();
                    }
                }
            }
        }
    }
}

#undef CGS_ARTIST_TRIANGLE_CACHE_MANAGER_FILE
