#pragma once
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"

// CgsSceneManager::SceneManagerIO::InSceneUpdateInterface -- the scene-input write
// interface embedded BY VALUE in the world entity-module IO output buffers
// (RaceCarEntityModuleIO / TriggerEntityModuleIO / PropEntityModuleIO OutputBuffer_*,
// and CgsSceneManager::SceneManagerIO::InputBuffer_Update). It is a large aggregate of
// fixed-capacity EventQueue<> members (mUpdatePositionQueue ... ) plus the producer
// methods that stage one event and append it to the matching queue.
//
// ARTIST Construct (0x822E6550) establishes the order, element types and capacities
// of all 25 queues. DecFIGS repeats their declarations at lines 585–609.
// Clear and Destruct reset those same queue counts (ARTIST 0x822B10C8 / 0x828BA280).
// The offsets beside the members are the native Xbox 360 layout.

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                          // global Matrix44Affine typedef
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"         // CgsSceneManager::EntityId
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h" // CgsSceneManager::VolumeInstanceId
#include "GameShared/GameClasses/Module/CgsEventQueue.h"             // CgsModule::EventQueue<T, N>

// The grounded per-queue element homes (each brings its complete element type by name).
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSetEntityPosition.h"   // InEventSetEntityPosition
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventAddEntity.h"           // InEventAddEntity
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventAddDynamicVolume.h"    // InEventAddDynamicVolume
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventRemoveEntity.h"        // InEventRemoveEntity
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventRemoveForCollision.h"  // InEventRemoveForCollision
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventRemoveVolume.h"        // InEventRemoveVolume
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventRemoveVolumeInstance.h"// InEventRemoveVolumeInstance
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventReplaceDynamicVolume.h"// InEventReplaceDynamicVolume
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventClearCullingTable.h"   // InEventClearCullingTable
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSetEntityRadius.h"     // InEventSetEntityRadius
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventClearEntityPadding.h"  // InEventClearEntityPadding
// The additive sibling queues also embedded in this aggregate (grounded by Construct @0x822E6550):
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventAddForCollision.h"     // InEventAddForCollision
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventAddVolumeInstance.h"   // InEventAddVolumeInstance
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventForceNoPadding.h"      // InEventForceNoPadding
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSetCullingGroupPair.h" // InEventSetCullingGroupPair
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSetPadding.h"          // InEventSetPadding
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventRemoveAllEntities.h"   // InEventRemoveAllEntities
#include "GameShared/GameClasses/SceneManager/CacheManager/CgsTriangleCacheManagerIO.h"     // TriangleCacheManagerIO::InEvent{AddToCache,UpdateCachedPosition,RemoveFromCache}
#include "GameShared/GameClasses/SceneManager/TriangleCollision/CgsTriangleCollisionManagerIO_Events.h" // TriangleCollisionManagerIO::InEvent{AddPolySoupList,ClearPolySoupLists}

namespace rw { namespace collision { class Volume; } }

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    // ---- Additive element records for the three volume-instance queues -------------------
    // No committed element home exists for these three (their explicit-instantiation TUs are
    // still todo), so they are defined here from their producers' asm-attested stores. Each
    // derives from CgsModule::Event, the one event base the DWARF declares (CgsBaseEventQueue.h:46).

    // mSetVolumeInstanceTransformQueue element (producer @0x822CB7E8: `std r4` id @+0x00, then
    // four `lvx128/stvx128` matrix lanes @+0x10). 16-byte aligned (carries the affine matrix),
    // sizeof 0x50 (80). Capacity 1024 pinned by Construct (offset delta 0x8010 -> 0x1C020).
    class CGS_ALIGN(16) InEventSetVolumeInstanceTransform : public CgsModule::Event
    {
    public:
        VolumeInstanceId mVolumeInstanceId; // +0x00 (std r4, 8B)
        // +0x08..0x0F pad to the 16-byte alignment forced by the affine matrix lane.
        Matrix44Affine   mTransform;        // +0x10 (four 16B lvx/stvx lanes, 64B)
    };

    // mSetVolumeInstanceCullingGroupQueue element (producer @0x822B1A98: `std r4` id @+0x00,
    // `stw r5` culling-group id @+0x08). 8-byte aligned, sizeof 0x10 (16). Capacity 1280.
    class InEventSetVolumeInstanceCullingGroup : public CgsModule::Event
    {
    public:
        VolumeInstanceId mVolumeInstanceId; // +0x00 (std r4, 8B)
        InEventAddForCollision::CullingGroup mCullingGroup; // +0x08
    };

    // mAddVolumeInstanceForCachingQueue element (producer @0x8270DA10: `std r30` id @+0x00,
    // `stw r31` cache-options enum word @+0x08). 8-byte aligned, sizeof 0x10 (16). Capacity 64.
    class InEventAddVolumeInstanceForCaching : public CgsModule::Event
    {
    public:
        VolumeInstanceId mVolumeInstanceId; // +0x00 (std r30, 8B)
        EAddForCollisionCacheOptions meCacheOptions; // +0x08
    };

    struct CGS_ALIGN(16) InSceneUpdateInterface
    {
        // ADDITIVE GROW (FLAG -- body owned by InSceneUpdateInterface's own TU): the
        // X360 trigger/prop output-buffer Construct bodies (e.g.
        // BrnWorld::TriggerEntityModuleIO::OutputBuffer_PreScene::Construct @0x822EED90)
        // tail-call InSceneUpdateInterface::Construct on this aggregate. Declared-only here
        // so consuming TUs compile; the owning TU emits the body. No layout change.
        void Construct();

        // Whole-interface count resets (X360 0x822B10C8 / 0x828BA280). Both zero the live count
        // (miLength) of every embedded queue and return `this` (the X360 forwards the pointer;
        // InputBuffer_Update::Construct tail-returns Clear's result). Bodies emitted by this TU.
        void Clear();
        void Destruct();

        // ARTIST 0x822B1518 preserves all 64 bits of the volume ID.
        void AddDynamicVolume(VolumeId lVolumeId, const rw::collision::Volume* lpVolume, u8 lxVolumeTypeFlags);

        void AddEntity(CgsSceneManager::EntityId lEntityId, u32 luEntityTypeFlag, f32 lfBoundingRadius);
        // Full producer signature (X360 @ 0x822B11F8 stages the bounding-sphere CENTRE
        // vmx lane at event +0x00 before the id/flags/radius scalars; the world-entity
        // consumers pass it explicitly). The 3-arg slice above predates this overload.
        void AddEntity(CgsSceneManager::EntityId lEntityId, u32 luEntityTypeFlag,
                       Vector3 lCentre, f32 lfBoundingRadius);

        // ---- the DWARF's own 64-bit ADD half of the collision pair -------------------------
        // ADDED 2026-08-18 (wave Q4, collision seam). Both are the DecFIGS DWARF's ONLY
        // spelling of these two producers -- there is no EntityId form in the DWARF at all:
        //     CgsSceneManagerIO_SceneUpdate.h:388
        //         void AddVolumeInstance(VolumeInstanceId, VolumeId, const Matrix44Affine &);
        //     CgsSceneManagerIO_SceneUpdate.h:418
        //         void AddForCollision(VolumeInstanceId, SetRaceCarCullingGroupEvent::CullingGroup,
        //                              rw::physics::BodyState, Vector3,
        //                              EAddForCollisionCacheOptions);
        // (the same two lines appear five more times in the dumpfile, once per compilation
        //  unit that saw the header; :949/:1312/:1675/:2051 spell CullingGroup through the
        //  InEventAddForCollision typedef instead -- the same u32.)
        //
        // AddVolumeInstance has a REAL out-of-line X360 body, emitted in this struct's own TU, so it is
        // bodied in CgsSceneManagerIO_SceneUpdate.cpp rather than inlined here:
        //     AddVolumeInstance @0x822CB650   (58 insns)
        //
        // This 3-arg form is the console's only AddVolumeInstance producer; there is no
        // EntityId overload.
        void AddVolumeInstance(VolumeInstanceId lVolumeInstanceId, VolumeId lVolumeId,
                               const Matrix44Affine& lrTransform);
        // Header-inline: the asserts carry this header's path (0x82014D00, lines 1062 / 1070), and PropCellManager
        // inlines it at 0x822DF934..0x822DF9B0. The copy 0x822B1860 is the entity unit's.
        void AddForCollision(VolumeInstanceId lVolumeInstanceId,
                             InEventAddForCollision::CullingGroup lCullingGroup,
                             rw::physics::BodyState leBodyState,
                             Vector3 lPadding,
                             EAddForCollisionCacheOptions leCacheOptions)
        {
            CGS_ASSERT_AT(leCacheOptions < E_NUM_CACHE_OPTIONS,
                       "leCacheOptions < E_NUM_CACHE_OPTIONS", KAC_SCENE_UPDATE_ARTIST_FILE, 1062);

            InEventAddForCollision lEvent;
            lEvent.mVolumeInstanceId = lVolumeInstanceId;
            lEvent.mPadding = lPadding;
            lEvent.mCullGroup        = lCullingGroup;        // stw a3 @+0x18
            lEvent.SetBodyState(leBodyState);                // stb @+0x1C, own tripwire
            lEvent.SetCacheOptions(leCacheOptions);          // stb @+0x1D, own tripwire

            CGS_ASSERT_STREAM_AT(mAddForCollisionQueue.GetLength() < mAddForCollisionQueue.GetMaxLength(),
                       "SceneManager.mAddForCollisionQueue too small, increase value in SceneManagerConstants.h",
                                                    KAC_SCENE_UPDATE_ARTIST_FILE, 1070);
            mAddForCollisionQueue.AddEvent(lEvent);
        }

        void RemoveEntity(EntityId lEntityId, bool lbRemoveVolumeInstances);
        void RemoveForCollision(VolumeInstanceId lVolumeInstanceId);
        void RemoveVolumeInstance(VolumeInstanceId lVolumeInstanceId);
        void RemoveVolume(VolumeId lVolumeId);
        void SetVolumeInstanceTransform(CgsSceneManager::EntityId lEntityId, const Matrix44Affine& lrTransform);

        // ARTIST 0x822B15F8 passes the complete volume ID and SDK volume.
        void ReplaceDynamicVolume(VolumeId lVolumeId, const rw::collision::Volume* lpVolume);

        // ADDITIVE GROW: bodies emitted by this TU (X360 producers) -- these were not
        // previously declared. Signatures taken from the producers' asm-attested args.
        void SetEntityRadius(CgsSceneManager::EntityId lEntityId, f32 lfBoundingRadius);
        void ClearCullingTable(bool lbCullAll);
        // ADDITIVE (WorldModule::Prepare @0x827D53B0 stage 3 stages the ten
        // world culling-group pairs). Declaration-only; body with this TU's home
        // (pushes an InEventSetCullingGroupPair onto mSetCullingGroupPairQueue).
        void SetCullingGroupPair(InEventAddForCollision::CullingGroup lGroupA,
                                 InEventAddForCollision::CullingGroup lGroupB, bool lbCull);
        void ClearEntityVolumesPadding(CgsSceneManager::EntityId lEntityId);

        // Merged prop-entity write-side updaters. SetVolumeInstanceTransform(VolumeInstanceId)
        // is the @0x822CB7E8 producer (bodied by this TU -- it targets mSetVolumeInstanceTransformQueue);
        // pointer-/value-used by committed consumers, signatures unchanged.
        void SetEntityPosition(u32 luEntityId, const Matrix44Affine& lTransform);
        // The DWARF's ONE declared spelling (DecFIGS CgsSceneManagerIO_SceneUpdate.h:446, source :346):
        // the X360 producer @0x822B1398 takes the position pre-extracted in v1 and stages
        // InEventSetEntityPosition{ mPosition = v1, mEntityId = r4 } -- no matrix is read. The
        // (u32, const Matrix44Affine&) form above is the tree's MODEL for matrix-holding callers;
        // the replay-prop updaters (PropEntityModule::ReplayUpdateProps/PartsInScene @0x822DB370/
        // @0x822DB900) hand it a bare recorded position, which is this overload. Additive
        // (EntityId has operator u32, existing (u32, matrix) calls keep binding above).
        void SetEntityPosition(CgsSceneManager::EntityId lEntityId, Vector3 lPosition);
        void SetVolumeInstanceTransform(VolumeInstanceId lVolumeInstanceId, const Matrix44Affine& lTransform);

        // ⚠️ SIGNATURE CORRECTED 2026-08-12 (prop-spawn link-closure pass): this was
        // committed as a no-arg call. Both higher rungs say otherwise -- the DecFIGS DWARF
        // declares `void RemoveAllEntities(uint8_t)` (CgsSceneManagerIO_SceneUpdate.h:452)
        // and the X360 stores a payload byte of 3 (== E_ENTITYTYPE_PROP) into the queued
        // event at its only call site, PropZoneManager::RemoveAllPropsAndParts @0x822DEF50
        // (0x822DF038). The parameter is the entity-type OWNER whose entities to drop; the
        // matching payload member is InEventRemoveAllEntities::mu8Owner.
        // Header-inline (DecFIGS line table CgsSceneManagerIO_SceneUpdate.h:842 / :843): ARTIST has no copy,
        // RemoveAllPropsAndParts expands it at 0x822DF020..0x822DF038.
        void RemoveAllEntities(u8 lu8Owner)
        {
            mRemoveAllEntitiesQueue.AllocateEvent()->mu8Owner = lu8Owner;
        }

        // DWARF CgsSceneManagerIO_SceneUpdate.h:1320 (local lAddPolySoupListEvent :1322, the handle, zone and flag
        // stores :1324 / :1325 / :1326): header-inline, ARTIST has no copy; WorldEntityModule::
        // AddCollisionZoneToSceneManager inlines it at 0x822D8268..0x822D82A0.
        void AddPolygonSoupList(CgsResource::ResourceHandle lPolySoupListHandle, s32 liZoneNumber,
                                bool lbRebuildSpacialPartitioning)
        {
            TriangleCollisionManagerIO::InEventAddPolySoupList lAddPolySoupListEvent;

            lAddPolySoupListEvent.mPolySoupListHandle = lPolySoupListHandle;
            lAddPolySoupListEvent.miZoneNumber = liZoneNumber;
            lAddPolySoupListEvent.mbRebuildSpacialPartitioning = lbRebuildSpacialPartitioning;

            mAddPolySoupListQueue.AddEvent(lAddPolySoupListEvent);
        }

        // ADDITIVE GROW: the two remaining volume-instance producers (bodied by this TU). Args
        // are asm-attested (r4 8-byte VolumeInstanceId + a 32-bit second word each).
        void SetVolumeInstanceCullingGroup(VolumeInstanceId lVolumeInstanceId,
                                           InEventAddForCollision::CullingGroup lCullingGroup);
        void AddVolumeInstanceForCaching(VolumeInstanceId lVolumeInstanceId,
                                         EAddForCollisionCacheOptions leCacheOptions);

        // DWARF CgsSceneManagerIO_SceneUpdate.h:472, header-inline: PhysicalBodyPart::AddToScene has it at
        // 0x8260AB7C..0x8260AB98 and PhysicalWheel::AddToScene at 0x8260C770..0x8260C798. No length tripwire.
        void AddCachedObject(s32 liCacheSlot, f32 lfSphereRadius)
        {
            TriangleCacheManagerIO::InEventAddToCache lAddEvent;
            lAddEvent.miCacheSlot = liCacheSlot;
            lAddEvent.mfCacheSphereRadius = lfSphereRadius;
            mAddToCacheQueue.AddEvent(lAddEvent);
        }

        // ---- the TRIANGLE-CACHE reposition producer ------------------------------------------
        // ADDED 2026-08-18 (wave Q round 2, shared-header owner). DWARF
        // CgsSceneManagerIO_SceneUpdate.h:478 -- `void UpdateCachedObjectPosition(int32_t,
        // Vector3, float32_t);` (source line, not the dumpfile line; the dumpfile prints it at
        // its line 506). It sits between AddCachedObject (:472) and RemoveCachedObject (:488),
        // neither of which is declared in this tree yet.
        //
        // A HEADER INLINE, deliberately: there is NO out-of-line body in the X360 export set (I
        // scanned the `name` field of every 0x*.json under .ida-exports/BURNOUT_X360_ARTIST.XEX
        // for "UpdateCachedObjectPosition"/"UpdateCachedPosition" -- the only hits are
        // TriangleCacheManagerIO::InEventUpdateCachedPosition::AddEvent, PhysicsModule::
        // UpdateCachedPositions and TriangleCacheManager::ProcessUpdateCachedPositionEvents,
        // none of them this), and every call site has it fully inlined.
        //
        // BODY, transcribed from the one recovered inlined copy -- BrnPhysics::Props::
        // PropManager::UpdateTriangleCache @0x826119A0, instructions 0x82611B00..0x82611B48:
        //     stw  <slot>, event+0x00                       (0x82611B28)
        //     <16B scratch>.xyz = the caller's Vector3      (0x82611B30 stvx128 v127)
        //     <16B scratch>.w   = the caller's f32 radius   (0x82611B38 stfs f0)
        //     copy that 16B scratch to event+0x10           (0x82611B40/0x82611B44)
        //     bl BaseEventQueue<InEventUpdateCachedPosition>::AddEvent(queue, &event)
        //                                                   (0x82611B48; queue == interface +
        //                                                    0xC5290 == mUpdateCachedPositionQueue)
        // The window's first stores are the event's own zeroing: vspltisw v0,0 and stvx128 v0 into
        // the Vector3Plus member (0x82611B00 / 0x82611B20), and the vrlimi128 at 0x82611B1C takes
        // SetVector3's W lane from that zero. DWARF gives InEventUpdateCachedPosition no constructor
        // and a Vector3Plus() that zeroes regresses nine exact functions (measured), so the producer
        // zeroes the member itself (SetZero) and then writes the lanes through the event's setters.
        //
        // MEASURED, NOT ASSUMED: this producer emits NO "queue too small" tripwire, unlike every
        // sibling producer in this struct. There is no `bl` and no length compare anywhere
        // between the interface fetch at 0x82611AFC and the AddEvent at 0x82611B48.
        //
        // INFERENCE, FLAGGED: both recovered call sites add the 0.1f cache padding
        // (flt_82004014, which I read out of the image: 3D CC CC CD == 0.1f big-endian) to the
        // radius BEFORE the call, so the asm alone cannot prove whether the source put the
        // padding in the caller or in here. The padding is left in the CALLERS because that is
        // what the two call sites of the (still-gated) EmitUpdateTriangleCacheEvent hook do --
        // BrnDetachedWheelManager.cpp:260 and BrnDetachedPartManager.cpp:298-299 both compute
        // `radius + KF_TRIANGLE_CACHE_PADDING + lfSweptDistance` before the call, and the
        // hook's own signature takes an already-padded radius.
        // ⚠️ CORRECTED 2026-08-18 (round 3): this used to call those two "this tree's two
        // already-committed PRODUCERS of the same event". NEITHER IS A PRODUCER. Both call
        // BrnPhysics::Deformation::EmitUpdateTriangleCacheEvent, which is a LOG-ONCE CONDUCTOR
        // GATE with an empty body (BrnDetachedWheelManager.cpp:315-329, declared
        // BrnDetachedWheelManager.h:105, second definition/caller pair in
        // BrnDetachedPartManager.cpp:77/:301); its own banner says "the real bodies are the
        // InEventUpdateCachedPosition / RemoveRigidBody queue AddEvents". There are ZERO
        // committed producers of InEventUpdateCachedPosition in the tree apart from this
        // inline and PropManager_wQ_03.cpp's open-coded block.
        // ⚠️ GATE NOW UNBLOCKED, NOT RETIRED (gotcha 7, reported not fixed -- foreign file):
        // that gate's whole body collapses to one forward to this producer. Conductor to body
        // + retire it; it is not this header's owner's file. If a later wave finds the padding
        // belongs in here instead, the fix is one line here and three at the call sites.
        //
        // NOT LANDED: the DWARF also declares a `VecFloat`-tailed overload at :484
        // (`void UpdateCachedObjectPosition(int32_t, Vector3, VecFloat)`). No X360 call site
        // attests it -- rung 1 decides what exists, and adding an unattested overload against
        // `VecFloat` (== rw::math::vpu::Vector4 in BrnCommonTypes.h) risks making the existing
        // f32 call sites ambiguous for nothing.
        //
        // NAMING NOTE: the DWARF calls the target queue mUpdateCachedObjectPositionQueue
        // (:606); this tree committed it as mUpdateCachedPositionQueue (below, X360 +0xC5290).
        // Not renamed here -- the committed spelling is load-bearing for existing consumers and
        // a rename is not this owner's call.
        void UpdateCachedObjectPosition(s32 liCacheSlot, Vector3 lPosition, f32 lfSphereRadius)
        {
            CgsSceneManager::TriangleCacheManagerIO::InEventUpdateCachedPosition lEvent;
            lEvent.mNewPositionAndRadius.SetZero();                    // vspltisw v0,0 ; stvx128 (ARTIST 0x82611B00 / 0x82611B20)
            lEvent.miCacheSlot = liCacheSlot;                          // stw, event +0x00
            lEvent.SetNewPosition(lPosition);                          // xyz lanes
            lEvent.SetRadius(lfSphereRadius);                          // w lane

            mUpdateCachedPositionQueue.AddEvent(lEvent);               // X360 +0xC5290
        }

        // @ 0x827A9340 -- the whole-interface merge every entity-module -> scene bridge
        // drives (BridgeEntityModulesToSceneModule_PreScene @0x827AB490,
        // BridgePhysicsSceneUpdateToScene @0x827ABA40, ...): append all 25 embedded
        // queues from lrOther onto this one. The X360 tail-returns the pointer; the
        // committed void signature is load-bearing (existing callers) and the returned
        // register is an artifact of the tail branch, so this stays void.
        void Append(const InSceneUpdateInterface& lrOther);

        // Read accessors for the four ENTITY queues the scene manager's
        // BridgeInputSceneUpdateInterfaceToSubModules @0x828D1F88 drains (the X360 walks
        // each queue's base + length inline; named here so the consumer never reaches a
        // queue by offset).
        // DWARF's queue types and read accessors (CgsSceneManagerIO_SceneUpdate.h, in its order).
        typedef CgsModule::EventQueue<InEventSetEntityPosition, 1024> InUpdateEntityPositionQueue;
        typedef CgsModule::EventQueue<InEventSetVolumeInstanceTransform, 1024> InSetVolumeInstanceTransformQueue;
        typedef CgsModule::EventQueue<InEventAddEntity, 5120> InAddEntityQueue;
        typedef CgsModule::EventQueue<InEventAddDynamicVolume, 1280> InAddDynamicVolumeQueue;
        typedef CgsModule::EventQueue<InEventAddForCollision, 1536> InAddForCollisionQueue;
        typedef CgsModule::EventQueue<InEventAddVolumeInstance, 1280> InAddVolumeInstanceQueue;
        typedef CgsModule::EventQueue<InEventForceNoPadding, 64> InForceNoPaddingQueue;
        typedef CgsModule::EventQueue<InEventRemoveEntity, 10000> InRemoveEntityQueue;
        typedef CgsModule::EventQueue<InEventRemoveForCollision, 1536> InRemoveForCollisionQueue;
        typedef CgsModule::EventQueue<InEventRemoveVolume, 1344> InRemoveVolumeQueue;
        typedef CgsModule::EventQueue<InEventRemoveVolumeInstance, 1280> InRemoveVolumeInstanceQueue;
        typedef CgsModule::EventQueue<InEventReplaceDynamicVolume, 64> InReplaceDynamicVolumeQueue;
        typedef CgsModule::EventQueue<InEventSetCullingGroupPair, 64> InSetCullingGroupPairQueue;
        typedef CgsModule::EventQueue<InEventClearCullingTable, 64> InClearCullingTableQueue;
        typedef CgsModule::EventQueue<InEventSetEntityRadius, 512> InSetEntityRadiusQueue;
        typedef CgsModule::EventQueue<InEventSetPadding, 1280> InSetPaddingQueue;
        typedef CgsModule::EventQueue<InEventClearEntityPadding, 16> InClearEntityPaddingQueue;
        typedef CgsModule::EventQueue<InEventSetVolumeInstanceCullingGroup, 1280> InSetVolumeInstanceCullingGroupQueue;
        typedef CgsModule::EventQueue<InEventAddVolumeInstanceForCaching, 64> InAddVolumeInstanceForCachingQueue;
        typedef CgsModule::EventQueue<CgsSceneManager::TriangleCacheManagerIO::InEventAddToCache, 298> InAddCachedObjectQueue;
        typedef CgsModule::EventQueue<CgsSceneManager::TriangleCacheManagerIO::InEventUpdateCachedPosition, 298> InUpdateCachedObjectPositionQueue;
        typedef CgsModule::EventQueue<CgsSceneManager::TriangleCacheManagerIO::InEventRemoveFromCache, 298> InRemoveCachedObjectQueue;
        typedef CgsModule::EventQueue<CgsSceneManager::TriangleCollisionManagerIO::InEventAddPolySoupList, 20> InAddPolySoupListQueue;
        typedef CgsModule::EventQueue<CgsSceneManager::TriangleCollisionManagerIO::InEventClearPolySoupLists, 20> InClearPolySoupListsQueue;
        typedef CgsModule::EventQueue<InEventRemoveAllEntities, 1> InRemoveAllEntitiesQueue;

        const InUpdateEntityPositionQueue& GetUpdatePositionQueue() const { return mUpdatePositionQueue; }
        const InSetVolumeInstanceTransformQueue& GetVolumeInstanceTransformUpdateQueue() const { return mSetVolumeInstanceTransformQueue; }
        const InAddEntityQueue& GetAddEntityQueue() const { return mAddEntityQueue; }
        const InAddDynamicVolumeQueue& GetAddDynamicVolumeQueue() const { return mAddDynamicVolumeQueue; }
        const InAddForCollisionQueue& GetAddForCollisionQueue() const { return mAddForCollisionQueue; }
        const InAddVolumeInstanceQueue& GetAddVolumeInstanceQueue() const { return mAddVolumeInstanceQueue; }
        const InForceNoPaddingQueue& GetForceNoPaddingQueue() const { return mForceNoPaddingQueue; }
        const InRemoveEntityQueue& GetRemoveEntityQueue() const { return mRemoveEntityQueue; }
        const InRemoveForCollisionQueue& GetRemoveForCollisionQueue() const { return mRemoveForCollisionQueue; }
        const InRemoveVolumeQueue& GetRemoveVolumeQueue() const { return mRemoveVolumeQueue; }
        const InRemoveVolumeInstanceQueue& GetRemoveVolumeInstanceQueue() const { return mRemoveVolumeInstanceQueue; }
        const InReplaceDynamicVolumeQueue& GetReplaceDynamicVolumeQueue() const { return mReplaceDynamicVolumeQueue; }
        const InSetCullingGroupPairQueue& GetCullingGroupPairUpdateQueue() const { return mSetCullingGroupPairQueue; }
        const InClearCullingTableQueue& GetClearCullingTableQueue() const { return mClearCullingTableQueue; }
        const InSetEntityRadiusQueue& GetEntityRadiusUpdateQueue() const { return mSetEntityRadiusQueue; }
        const InSetPaddingQueue& GetPaddingUpdateQueue() const { return mSetPaddingQueue; }
        const InClearEntityPaddingQueue& GetClearEntityPaddingQueue() const { return mClearEntityPaddingQueue; }
        const InSetVolumeInstanceCullingGroupQueue& GetVolumeInstanceCullingGroupQueue() const { return mSetVolumeInstanceCullingGroupQueue; }
        const InAddVolumeInstanceForCachingQueue& GetAddVolumeInstanceForCachingQueue() const { return mAddVolumeInstanceForCachingQueue; }
        const InAddCachedObjectQueue& GetAddCachedObjectQueue() const { return mAddToCacheQueue; }
        const InUpdateCachedObjectPositionQueue& GetUpdateCachedObjectPositionQueue() const { return mUpdateCachedPositionQueue; }
        const InRemoveCachedObjectQueue& GetRemoveCachedObjectQueue() const { return mRemoveFromCacheQueue; }
        const InAddPolySoupListQueue& GetAddPolySoupListQueue() const { return mAddPolySoupListQueue; }
        const InClearPolySoupListsQueue& GetClearPolySoupListsQueue() const { return mClearPolySoupListsQueue; }
        const InRemoveAllEntitiesQueue& GetRemoveAllEntitiesQueue() const { return mRemoveAllEntitiesQueue; }

        // ARTIST 0x822E6550 initializes the fixed-capacity queues at these native offsets.
        // DecFIGS CgsSceneManagerIO_SceneUpdate.h:585–609 corroborates their declaration order.
        CgsModule::EventQueue<InEventSetEntityPosition, 1024> mUpdatePositionQueue;  // +0x0
        CgsModule::EventQueue<InEventSetVolumeInstanceTransform, 1024> mSetVolumeInstanceTransformQueue;  // +0x8010
        CgsModule::EventQueue<InEventAddEntity, 5120> mAddEntityQueue;  // +0x1C020
        CgsModule::EventQueue<InEventAddDynamicVolume, 1280> mAddDynamicVolumeQueue;  // +0x44030
        CgsModule::EventQueue<InEventAddForCollision, 1536> mAddForCollisionQueue;  // +0x71040
        CgsModule::EventQueue<InEventAddVolumeInstance, 1280> mAddVolumeInstanceQueue;  // +0x7D050
        CgsModule::EventQueue<InEventForceNoPadding, 64> mForceNoPaddingQueue;  // +0x96060
        CgsModule::EventQueue<InEventRemoveEntity, 10000> mRemoveEntityQueue;  // +0x96270
        CgsModule::EventQueue<InEventRemoveForCollision, 1536> mRemoveForCollisionQueue;  // +0xA9B00
        CgsModule::EventQueue<InEventRemoveVolume, 1344> mRemoveVolumeQueue;  // +0xACB10
        CgsModule::EventQueue<InEventRemoveVolumeInstance, 1280> mRemoveVolumeInstanceQueue;  // +0xAF520
        CgsModule::EventQueue<InEventReplaceDynamicVolume, 64> mReplaceDynamicVolumeQueue;  // +0xB1D30
        CgsModule::EventQueue<InEventSetCullingGroupPair, 64> mSetCullingGroupPairQueue;  // +0xB4140
        CgsModule::EventQueue<InEventClearCullingTable, 64> mClearCullingTableQueue;  // +0xB444C
        CgsModule::EventQueue<InEventSetEntityRadius, 512> mSetEntityRadiusQueue;  // +0xB4498
        CgsModule::EventQueue<InEventSetPadding, 1280> mSetPaddingQueue;  // +0xB54B0
        CgsModule::EventQueue<InEventAddVolumeInstanceForCaching, 64> mAddVolumeInstanceForCachingQueue;  // +0xBF4C0
        CgsModule::EventQueue<InEventClearEntityPadding, 16> mClearEntityPaddingQueue;  // +0xBF8D0
        CgsModule::EventQueue<InEventSetVolumeInstanceCullingGroup, 1280> mSetVolumeInstanceCullingGroupQueue;  // +0xBF920
        CgsModule::EventQueue<CgsSceneManager::TriangleCacheManagerIO::InEventAddToCache, 298> mAddToCacheQueue;  // +0xC4930
        CgsModule::EventQueue<CgsSceneManager::TriangleCacheManagerIO::InEventUpdateCachedPosition, 298> mUpdateCachedPositionQueue;  // +0xC5290
        CgsModule::EventQueue<CgsSceneManager::TriangleCacheManagerIO::InEventRemoveFromCache, 298> mRemoveFromCacheQueue;  // +0xC77E0
        CgsModule::EventQueue<CgsSceneManager::TriangleCollisionManagerIO::InEventAddPolySoupList, 20> mAddPolySoupListQueue;  // +0xC7C94
        CgsModule::EventQueue<CgsSceneManager::TriangleCollisionManagerIO::InEventClearPolySoupLists, 20> mClearPolySoupListsQueue;  // +0xC7DE0
        CgsModule::EventQueue<InEventRemoveAllEntities, 1> mRemoveAllEntitiesQueue;  // +0xC7E3C
    };

    // ----- Teardown: reset every embedded queue's live count (X360 0x828BA280; PS3 inlines it from this header, :672) -----
    // The inline queues own their backing storage, and ARTIST resets the 25 live counts.
    inline void InSceneUpdateInterface::Destruct()
    {
        mUpdatePositionQueue.Destruct();
        mSetVolumeInstanceTransformQueue.Destruct();
        mAddEntityQueue.Destruct();
        mAddDynamicVolumeQueue.Destruct();
        mAddForCollisionQueue.Destruct();
        mAddVolumeInstanceQueue.Destruct();
        mForceNoPaddingQueue.Destruct();
        mRemoveEntityQueue.Destruct();
        mRemoveForCollisionQueue.Destruct();
        mRemoveVolumeQueue.Destruct();
        mRemoveVolumeInstanceQueue.Destruct();
        mReplaceDynamicVolumeQueue.Destruct();
        mSetCullingGroupPairQueue.Destruct();
        mClearCullingTableQueue.Destruct();
        mSetEntityRadiusQueue.Destruct();
        mSetPaddingQueue.Destruct();
        mSetVolumeInstanceCullingGroupQueue.Destruct();
        mAddVolumeInstanceForCachingQueue.Destruct();
        mClearEntityPaddingQueue.Destruct();
        mAddToCacheQueue.Destruct();
        mRemoveFromCacheQueue.Destruct();
        mUpdateCachedPositionQueue.Destruct();
        mAddPolySoupListQueue.Destruct();
        mClearPolySoupListsQueue.Destruct();
        mRemoveAllEntitiesQueue.Destruct();
    }

    // The producers are this header's inlines (DecFIGS CgsSceneManagerIO_SceneUpdate.h; PS3 expands them from its lines 994..1089):
    // their asserts carry the header's path, and ARTIST keeps each copy in the first unit that calls it (0x822B10C8..0x822CB7E8
    // entity modules, 0x8270DA10 traffic, 0x827A9340 and 0x827BAB78 world).
#define KAC_SCENE_UPDATE_ABSOLUTE_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerIO_SceneUpdate.h"

    // ----- Update an entity's scene position (X360 0x822B1398) -----
    // Stages { mPosition = transform translation lane (v1), mEntityId = a2 } and appends to
    // mUpdatePositionQueue. The X360 receives the position pre-extracted in the v1 vmx arg; the
    // committed (u32, const Matrix44Affine&) signature the consumers call extracts it here via Pos().
    inline void InSceneUpdateInterface::SetEntityPosition(u32 luEntityId, const Matrix44Affine& lTransform)
    {
        InEventSetEntityPosition lEvent;
        lEvent.mPosition = lTransform.Pos();   // wAxis translation lane (stvx128 v1)
        lEvent.mEntityId = luEntityId;         // stw a2

        CGS_ASSERT(mUpdatePositionQueue.GetLength() < mUpdatePositionQueue.GetMaxLength(),
                   "SceneManager.mUpdatePositionQueue too small, increase value in SceneManagerConstants.h");
        mUpdatePositionQueue.AddEvent(lEvent);
    }

    // The DWARF-spelled overload (see the header note): the position arrives pre-extracted,
    // exactly as the X360's v1 argument @0x822B1398 -- same event, same queue, same assert.
    inline void InSceneUpdateInterface::SetEntityPosition(CgsSceneManager::EntityId lEntityId, Vector3 lPosition)
    {
        InEventSetEntityPosition lEvent;
        lEvent.mEntityId = lEntityId;
        lEvent.mPosition = lPosition;

        CGS_ASSERT_STREAM_AT(mUpdatePositionQueue.GetLength() < mUpdatePositionQueue.GetMaxLength(),
                   "SceneManager.mUpdatePositionQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 884);
        mUpdatePositionQueue.AddEvent(lEvent);
    }

    // ----- Add an entity to the scene (X360 0x822B11F8) -----
    // Stages { mTransformLane = v1 (caller-supplied, not exposed by this committed 3-arg signature),
    // mEntityId = a2, miField14 = a3, mfField18 = a4 } and appends to mAddEntityQueue.
    inline void InSceneUpdateInterface::AddEntity(CgsSceneManager::EntityId lEntityId, u32 luEntityTypeFlag, f32 lfBoundingRadius)
    {
        InEventAddEntity lEvent;
        lEvent.mEntityId = lEntityId;                            // stw a2 @+0x10
        lEvent.miField14 = static_cast<s32>(luEntityTypeFlag);   // stw a3 @+0x14
        lEvent.mfField18 = lfBoundingRadius;                     // stfs a4 @+0x18
        // mTransformLane (@+0x00, X360 `stvx128 v1`) is the caller-supplied vmx arg; the committed
        // 3-arg signature does not expose it, so it is left as the record's own storage.

        CGS_ASSERT(mAddEntityQueue.GetLength() < mAddEntityQueue.GetMaxLength(),
                   "SceneManager.mAddEntityQueue too small, increase value in SceneManagerConstants.h");
        mAddEntityQueue.AddEvent(lEvent);
    }

    // ARTIST 0x822B1518 and DecFIGS CgsSceneManagerIO_SceneUpdate.h:367.
    inline void InSceneUpdateInterface::AddDynamicVolume(VolumeId lVolumeId, const rw::collision::Volume* lpVolume,
                                                 u8 lxVolumeTypeFlags)
    {
        InEventAddDynamicVolume lEvent;
        lEvent.mVolumeId = lVolumeId;
        lEvent.mxVolumeTypeID = lxVolumeTypeFlags;
        // DecFIGS volume.h:39 aliases the SDK Volume to rw::collision::Volume.
        lEvent.mVolumeBuffer.SetVolume(lpVolume);
        CGS_ASSERT_STREAM_AT(mAddDynamicVolumeQueue.GetLength() < mAddDynamicVolumeQueue.GetMaxLength(),
                   "SceneManager.mAddDynamicVolumeQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 933);
        mAddDynamicVolumeQueue.AddEvent(lEvent);
    }

    // ARTIST 0x822B15F8 and DecFIGS CgsSceneManagerIO_SceneUpdate.h:373.
    inline void InSceneUpdateInterface::ReplaceDynamicVolume(VolumeId lVolumeId, const rw::collision::Volume* lpVolume)
    {
        InEventReplaceDynamicVolume lEvent;
        lEvent.mVolumeId = lVolumeId;
        lEvent.mVolumeBuffer.SetVolume(lpVolume);
        CGS_ASSERT_STREAM_AT(mReplaceDynamicVolumeQueue.GetLength() < mReplaceDynamicVolumeQueue.GetMaxLength(),
                   "SceneManager.mReplaceDynamicVolumeQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 954);
        mReplaceDynamicVolumeQueue.AddEvent(lEvent);
    }

    // ----- Remove an entity from the scene (X360 0x822B12D0) -----
    inline void InSceneUpdateInterface::RemoveEntity(EntityId lEntityId, bool lbRemoveVolumeInstances)
    {
        InEventRemoveEntity lEvent;
        lEvent.mEntityId = lEntityId;   // stw a2 @+0x00
        lEvent.mbRemoveVolumeInstances = lbRemoveVolumeInstances;

        CGS_ASSERT_STREAM_AT(mRemoveEntityQueue.GetLength() < mRemoveEntityQueue.GetMaxLength(),
                   "SceneManager.mRemoveEntityQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 863);
        mRemoveEntityQueue.AddEvent(lEvent);
    }

    // ----- Remove an entity's body from the collision set (X360 0x822B19D0) -----
    // Stages the 64-bit id and appends to mRemoveForCollisionQueue.
    inline void InSceneUpdateInterface::RemoveForCollision(VolumeInstanceId lVolumeInstanceId)
    {
        InEventRemoveForCollision lEvent;
        lEvent.mVolumeInstanceId = lVolumeInstanceId;

        CGS_ASSERT_STREAM_AT(mRemoveForCollisionQueue.GetLength() < mRemoveForCollisionQueue.GetMaxLength(),
                   "SceneManager.mRemoveForCollisionQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1089);
        mRemoveForCollisionQueue.AddEvent(lEvent);
    }

    // ----- Remove a dynamic volume (X360 0x822B16D0) -----
    inline void InSceneUpdateInterface::RemoveVolume(VolumeId lVolumeId)
    {
        InEventRemoveVolume lEvent;
        lEvent.mVolumeId = lVolumeId;

        CGS_ASSERT_STREAM_AT(mRemoveVolumeQueue.GetLength() < mRemoveVolumeQueue.GetMaxLength(),
                   "SceneManager.mRemoveVolumeQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 973);
        mRemoveVolumeQueue.AddEvent(lEvent);
    }

    // ----- Remove a volume instance (X360 0x822B1798) -----
    inline void InSceneUpdateInterface::RemoveVolumeInstance(VolumeInstanceId lVolumeInstanceId)
    {
        InEventRemoveVolumeInstance lEvent;
        lEvent.mVolumeInstanceId = lVolumeInstanceId;

        CGS_ASSERT_STREAM_AT(mRemoveVolumeInstanceQueue.GetLength() < mRemoveVolumeInstanceQueue.GetMaxLength(),
                   "SceneManager.mRemoveVolumeInstanceQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1019);
        mRemoveVolumeInstanceQueue.AddEvent(lEvent);
    }

    // ----- Register a collision volume instance with the scene (X360 0x822CB650) -----
    // ADDED 2026-08-18 (wave Q4, collision seam). The DWARF's ONE spelling of this producer
    // (CgsSceneManagerIO_SceneUpdate.h:388) -- 64-bit VolumeInstanceId + 64-bit VolumeId +
    // the world transform. Decoded instruction by instruction from the raw `assembly` array
    // of .ida-exports/BURNOUT_X360_ARTIST.XEX/0x822CB650.json (Hex-Rays pseudocode not used):
    //
    //   0x822CB664  srdi  r11, r4, 32       ; the embedded entity word (bits [32..63])
    //   0x822CB66C  srwi  r11, r11, 24      ; its owner byte
    //   0x822CB674  cmplwi cr6, r11, 0xC    ; K_MAX_ENTITY_TYPE
    //   0x822CB69C  ble   -> skip           ; assert owner <= 0xC, message built by streaming
    //                                       ; the raw 64-bit id after the literal
    //                                       ; "Burnout Specific: Bad Volume Instance "
    //                                       ; (baked line 0x3E2 == 994)
    //   0x822CB730  std   r4,  event+0x00   ; mVolumeInstanceId
    //   0x822CB738  std   r5,  event+0x08   ; mVolumeId
    //   0x822CB714/28/48/5C/60/6C  four lvx128/stvx128 lanes r6[0x00..0x3F] -> event+0x10
    //   0x822CB744  lwzx  r11, this, 0x7D058 ; miLength  \  the standard "queue too small"
    //   0x822CB750  lwzx  r10, this, 0x7D054 ; miMaxLength >  tripwire, baked line 0x3E8 == 1000
    //   0x822CB770  blt   -> skip                        /
    //   0x822CB7CC  addis r3, this, 8 ; addi r3, r3, -0x2FB0   ; == this + 0x7D050
    //   0x822CB7D8  bl    BaseEventQueue<InEventAddVolumeInstance>::AddEvent
    //
    // this+0x7D050 is mAddVolumeInstanceQueue (the header's own X360 offset comment), and
    // +4/+8 off a queue base are miMaxLength/miLength -- consistent with every sibling
    // producer in this TU. The three console offsets are provenance only: this body reaches
    // the queue BY NAME (gotcha 1 -- 0x7D050 is a console byte offset, not a host one).
    //
    // MEASURED, NOT ASSUMED: the owner tripwire compares against 0xC (VolumeInstanceId::
    // KU_MAX_ENTITY_TYPE), NOT against E_ENTITYTYPE_PROP -- this producer is entity-type
    // agnostic; it is the PROP handles' own operator VolumeInstanceId() that pins owner == 3,
    // and that conversion fires at the CALL SITE, not here.
    inline void InSceneUpdateInterface::AddVolumeInstance(VolumeInstanceId lVolumeInstanceId,
                                                   VolumeId lVolumeId,
                                                   const Matrix44Affine& lrTransform)
    {
        if (lVolumeInstanceId.GetEntityIDOwner() > VolumeInstanceId::KU_MAX_ENTITY_TYPE)
        {
            // ARTIST 0x822CB6E4–0x822CB6FC prints the packed ID in hexadecimal,
            // then restores decimal mode on the shared assertion stream.
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lMessage << "Burnout Specific: Bad Volume Instance " << CgsDev::E_PRINTMODE_HEX
                << lVolumeInstanceId.muId << CgsDev::E_PRINTMODE_DECIMAL;
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(KAC_SCENE_UPDATE_ARTIST_FILE, 994));
            CgsDev::Assert::EndAssert();
        }

        InEventAddVolumeInstance lEvent;
        lEvent.mVolumeInstanceId = lVolumeInstanceId;   // std a2 @+0x00
        lEvent.mVolumeId         = lVolumeId;           // std a3 @+0x08
        lEvent.mTransform        = lrTransform;         // four stvx128 lanes @+0x10

        CGS_ASSERT_STREAM_AT(mAddVolumeInstanceQueue.GetLength() < mAddVolumeInstanceQueue.GetMaxLength(),
                   "SceneManager.mAddVolumeInstanceQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1000);
        mAddVolumeInstanceQueue.AddEvent(lEvent);
    }

    // ----- Set an entity's bounding radius (X360 0x822B1450) -----
    // Stages { mEntityId = a2, mfRadius = a3 } and appends to mSetEntityRadiusQueue.
    inline void InSceneUpdateInterface::SetEntityRadius(CgsSceneManager::EntityId lEntityId, f32 lfBoundingRadius)
    {
        InEventSetEntityRadius lEvent;
        lEvent.mEntityId = lEntityId;         // stw a2 @+0x00
        lEvent.mfRadius  = lfBoundingRadius;   // stfs a3 @+0x04

        CGS_ASSERT_STREAM_AT(mSetEntityRadiusQueue.GetLength() < mSetEntityRadiusQueue.GetMaxLength(),
                   "SceneManager.mSetEntityRadiusQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 905);
        mSetEntityRadiusQueue.AddEvent(lEvent);
    }

    // ----- Clear the culling table (X360 0x827BAB78) -----
    // Stages the single bool flag and appends to mClearCullingTableQueue.
    inline void InSceneUpdateInterface::ClearCullingTable(bool lbCullAll)
    {
        InEventClearCullingTable lEvent;
        lEvent.mbCullAll = lbCullAll;   // stb a2 @+0x00

        CGS_ASSERT_STREAM_AT(mClearCullingTableQueue.GetLength() < mClearCullingTableQueue.GetMaxLength(),
                   "SceneManager.mClearCullingTableQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ABSOLUTE_ARTIST_FILE, 1150);
        mClearCullingTableQueue.AddEvent(lEvent);
    }

    // ----- Clear an entity's volume padding (X360 0x822B1C30) -----
    // Stages the entity handle and appends to mClearEntityPaddingQueue.
    inline void InSceneUpdateInterface::ClearEntityVolumesPadding(CgsSceneManager::EntityId lEntityId)
    {
        InEventClearEntityPadding lEvent;
        lEvent.mEntity = lEntityId;   // stw a2 @+0x00

        CGS_ASSERT_STREAM_AT(mClearEntityPaddingQueue.GetLength() < mClearEntityPaddingQueue.GetMaxLength(),
                   "SceneManager.mClearEntityPaddingQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1193);
        mClearEntityPaddingQueue.AddEvent(lEvent);
    }

    // ----- Set a volume instance's transform (X360 0x822CB7E8) -----
    // Stages { mVolumeInstanceId = a2 (std, 8B), mTransform = *a3 (four vmx lanes, 64B) } and
    // appends to mSetVolumeInstanceTransformQueue.
    inline void InSceneUpdateInterface::SetVolumeInstanceTransform(VolumeInstanceId lVolumeInstanceId, const Matrix44Affine& lTransform)
    {
        InEventSetVolumeInstanceTransform lEvent;
        lEvent.mVolumeInstanceId = lVolumeInstanceId;   // std a2 @+0x00
        lEvent.mTransform        = lTransform;           // four stvx128 lanes @+0x10

        CGS_ASSERT_STREAM_AT(mSetVolumeInstanceTransformQueue.GetLength() < mSetVolumeInstanceTransformQueue.GetMaxLength(),
                   "SceneManager.mSetVolumeInstanceTransformQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1040);
        mSetVolumeInstanceTransformQueue.AddEvent(lEvent);
    }

    // ----- Set a volume instance's culling group (X360 0x822B1A98) -----
    inline void InSceneUpdateInterface::SetVolumeInstanceCullingGroup(VolumeInstanceId lVolumeInstanceId,
                                                               InEventAddForCollision::CullingGroup lCullingGroup)
    {
        InEventSetVolumeInstanceCullingGroup lEvent;
        lEvent.mCullingGroup = lCullingGroup;
        lEvent.mVolumeInstanceId = lVolumeInstanceId;

        CGS_ASSERT_STREAM_AT(mSetVolumeInstanceCullingGroupQueue.GetLength() < mSetVolumeInstanceCullingGroupQueue.GetMaxLength(),
                   "SceneManager.mSetVolumeInstanceCullingGroupQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1110);
        mSetVolumeInstanceCullingGroupQueue.AddEvent(lEvent);
    }

    // ----- Add a volume instance to the triangle cache (X360 0x8270DA10) -----
    // Two non-gating range tripwires guard the cache-options enum (asm `cmpwi 3; blt` and
    // `cmpwi 2; bne`), then stage { mVolumeInstanceId = a2 (std, 8B), meCacheOptions = a3
    // (stw, 4B) } and append to mAddVolumeInstanceForCachingQueue.
    inline void InSceneUpdateInterface::AddVolumeInstanceForCaching(VolumeInstanceId lVolumeInstanceId,
                                                              EAddForCollisionCacheOptions leCacheOptions)
    {
        CGS_ASSERT_AT(leCacheOptions < E_NUM_CACHE_OPTIONS,
                   "leCacheOptions < E_NUM_CACHE_OPTIONS", KAC_SCENE_UPDATE_ABSOLUTE_ARTIST_FILE, 1232);
        CGS_ASSERT_AT(leCacheOptions != E_DO_NOT_ADD_TO_CACHE_MANAGER,
                   "leCacheOptions != E_DO_NOT_ADD_TO_CACHE_MANAGER", KAC_SCENE_UPDATE_ABSOLUTE_ARTIST_FILE, 1233);

        InEventAddVolumeInstanceForCaching lEvent;
        lEvent.mVolumeInstanceId = lVolumeInstanceId;   // std a2 @+0x00
        lEvent.meCacheOptions    = leCacheOptions;      // stw a3 @+0x08

        CGS_ASSERT_STREAM_AT(mAddVolumeInstanceForCachingQueue.GetLength() < mAddVolumeInstanceForCachingQueue.GetMaxLength(),
                   "SceneManager.mAddVolumeInstanceForCachingQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ABSOLUTE_ARTIST_FILE, 1240);
        mAddVolumeInstanceForCachingQueue.AddEvent(lEvent);
    }

    // ----- Enable/disable a culling-group adjacency pair (X360 0x822B1B60) -----
    inline void InSceneUpdateInterface::SetCullingGroupPair(InEventAddForCollision::CullingGroup lGroupA,
                                                    InEventAddForCollision::CullingGroup lGroupB, bool lbCull)
    {
        InEventSetCullingGroupPair lEvent;
        lEvent.mbCull = lbCull;
        lEvent.mCullingGroupA = lGroupA;
        lEvent.mCullingGroupB = lGroupB;

        CGS_ASSERT_STREAM_AT(mSetCullingGroupPairQueue.GetLength() < mSetCullingGroupPairQueue.GetMaxLength(),
                   "SceneManager.mSetCullingGroupPairQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 1133);
        mSetCullingGroupPairQueue.AddEvent(lEvent);
    }

    // (ClearCullingTable @0x827BAB78 already lives earlier in this TU.)

    // ----- One-time bring-up: point every embedded queue at its inline storage -----
    // (X360 0x822E6550: 25 EventQueue<T,N>::Construct calls -- each stores the inline
    // maEvents base, the capacity and a zero live count; the 25 stored queue bases are
    // exactly Clear's queue set. The per-instantiation out-of-line Construct bodies are
    // this tree's EventQueue_*_Construct explicit-instantiation TUs.)
    inline void InSceneUpdateInterface::Construct()
    {
        mUpdatePositionQueue.Construct();
        mSetVolumeInstanceTransformQueue.Construct();
        mAddEntityQueue.Construct();
        mAddDynamicVolumeQueue.Construct();
        mAddForCollisionQueue.Construct();
        mAddVolumeInstanceQueue.Construct();
        mForceNoPaddingQueue.Construct();
        mRemoveEntityQueue.Construct();
        mRemoveForCollisionQueue.Construct();
        mRemoveVolumeQueue.Construct();
        mRemoveVolumeInstanceQueue.Construct();
        mReplaceDynamicVolumeQueue.Construct();
        mSetCullingGroupPairQueue.Construct();
        mClearCullingTableQueue.Construct();
        mSetEntityRadiusQueue.Construct();
        mSetPaddingQueue.Construct();
        mClearEntityPaddingQueue.Construct();
        mSetVolumeInstanceCullingGroupQueue.Construct();
        mAddVolumeInstanceForCachingQueue.Construct();
        mAddToCacheQueue.Construct();
        mUpdateCachedPositionQueue.Construct();
        mRemoveFromCacheQueue.Construct();
        mAddPolySoupListQueue.Construct();
        mClearPolySoupListsQueue.Construct();
        mRemoveAllEntitiesQueue.Construct();
    }

    // ----- Add an entity to the scene, FULL producer signature (X360 0x822B11F8) -----
    // The 3-arg slice above predates the vmx lane being decoded; this is the real
    // producer the world/prop/traffic entity modules call. The bounding-sphere CENTRE is
    // the caller's v1 vmx argument (`stvx128 v1` at event +0x00), then the id / entity-type
    // flag / radius scalars at +0x10 / +0x14 / +0x18.
    inline void InSceneUpdateInterface::AddEntity(CgsSceneManager::EntityId lEntityId, u32 luEntityTypeFlag,
                                           Vector3 lCentre, f32 lfBoundingRadius)
    {
        InEventAddEntity lEvent;
        lEvent.mTransformLane = lCentre;                         // stvx128 v1 @+0x00
        lEvent.mEntityId      = lEntityId;                       // stw a2 @+0x10
        lEvent.miField14      = static_cast<s32>(luEntityTypeFlag); // stw a3 @+0x14
        lEvent.mfField18      = lfBoundingRadius;                // stfs a4 @+0x18

        CGS_ASSERT_STREAM_AT(mAddEntityQueue.GetLength() < mAddEntityQueue.GetMaxLength(),
                   "SceneManager.mAddEntityQueue too small, increase value in SceneManagerConstants.h",
                                                KAC_SCENE_UPDATE_ARTIST_FILE, 825);
        mAddEntityQueue.AddEvent(lEvent);
    }

    // ----- Merge another interface's staged events onto this one (X360 0x827A9340) -----
    // The whole-interface merge the entity-module -> scene bridges run once per phase:
    // each of the 25 embedded queues appends the matching source queue
    // (BaseEventQueue<T>::Append -- a block copy onto the tail plus the length bump).
    // ARTIST 0x827A9340 determines the order of the queue appends.
    inline void InSceneUpdateInterface::Append(const InSceneUpdateInterface& lrSource)
    {
        mSetVolumeInstanceTransformQueue.Append(lrSource.mSetVolumeInstanceTransformQueue);
        mUpdatePositionQueue.Append(lrSource.mUpdatePositionQueue);
        mAddEntityQueue.Append(lrSource.mAddEntityQueue);
        mAddDynamicVolumeQueue.Append(lrSource.mAddDynamicVolumeQueue);
        mAddForCollisionQueue.Append(lrSource.mAddForCollisionQueue);
        mAddVolumeInstanceQueue.Append(lrSource.mAddVolumeInstanceQueue);
        mForceNoPaddingQueue.Append(lrSource.mForceNoPaddingQueue);
        mRemoveEntityQueue.Append(lrSource.mRemoveEntityQueue);
        mRemoveForCollisionQueue.Append(lrSource.mRemoveForCollisionQueue);
        mRemoveVolumeQueue.Append(lrSource.mRemoveVolumeQueue);
        mRemoveVolumeInstanceQueue.Append(lrSource.mRemoveVolumeInstanceQueue);
        mReplaceDynamicVolumeQueue.Append(lrSource.mReplaceDynamicVolumeQueue);
        mSetCullingGroupPairQueue.Append(lrSource.mSetCullingGroupPairQueue);
        mClearCullingTableQueue.Append(lrSource.mClearCullingTableQueue);
        mSetEntityRadiusQueue.Append(lrSource.mSetEntityRadiusQueue);
        mSetPaddingQueue.Append(lrSource.mSetPaddingQueue);
        mSetVolumeInstanceCullingGroupQueue.Append(lrSource.mSetVolumeInstanceCullingGroupQueue);
        mAddVolumeInstanceForCachingQueue.Append(lrSource.mAddVolumeInstanceForCachingQueue);
        mClearEntityPaddingQueue.Append(lrSource.mClearEntityPaddingQueue);
        mAddToCacheQueue.Append(lrSource.mAddToCacheQueue);
        mUpdateCachedPositionQueue.Append(lrSource.mUpdateCachedPositionQueue);
        mRemoveFromCacheQueue.Append(lrSource.mRemoveFromCacheQueue);
        // ARTIST 0x827A94F4 and 0x827A9514 append this queue twice.
        mUpdateCachedPositionQueue.Append(lrSource.mUpdateCachedPositionQueue);
        mAddPolySoupListQueue.Append(lrSource.mAddPolySoupListQueue);
        mClearPolySoupListsQueue.Append(lrSource.mClearPolySoupListsQueue);
        mRemoveAllEntitiesQueue.Append(lrSource.mRemoveAllEntitiesQueue);
    }

    // ----- Reset every embedded queue's live count (X360 0x822B10C8) -----
    // The X360 inlines a `stw 0, miLength(queue)` for each of the 25 embedded queues (the 25
    // zeroed offsets == Construct's 25 queue bases + 8). Each maps to the queue's own Clear()
    // (BaseEventQueue<T>::Clear -> miLength = 0), in the original store order.
    inline void InSceneUpdateInterface::Clear()
    {
        mUpdatePositionQueue.Clear();
        mSetVolumeInstanceTransformQueue.Clear();
        mAddEntityQueue.Clear();
        mAddDynamicVolumeQueue.Clear();
        mAddForCollisionQueue.Clear();
        mAddVolumeInstanceQueue.Clear();
        mForceNoPaddingQueue.Clear();
        mRemoveEntityQueue.Clear();
        mRemoveForCollisionQueue.Clear();
        mRemoveVolumeQueue.Clear();
        mRemoveVolumeInstanceQueue.Clear();
        mReplaceDynamicVolumeQueue.Clear();
        mSetCullingGroupPairQueue.Clear();
        mClearCullingTableQueue.Clear();
        mSetEntityRadiusQueue.Clear();
        mSetPaddingQueue.Clear();
        mSetVolumeInstanceCullingGroupQueue.Clear();
        mAddVolumeInstanceForCachingQueue.Clear();
        mClearEntityPaddingQueue.Clear();
        mAddToCacheQueue.Clear();
        mUpdateCachedPositionQueue.Clear();
        mRemoveFromCacheQueue.Clear();
        mAddPolySoupListQueue.Clear();
        mClearPolySoupListsQueue.Clear();
        mRemoveAllEntitiesQueue.Clear();
    }

    // Size pins for the three volume-instance element records defined by this TU (their stride
    // is load-bearing: it fixes each queue's capacity against Construct's queue-base offsets).
    CGS_STATIC_ASSERT((sizeof(InEventSetVolumeInstanceTransform)     == 80), "InEventSetVolumeInstanceTransform X360 stride 0x50 (id + affine matrix)");
    CGS_STATIC_ASSERT((sizeof(InEventSetVolumeInstanceCullingGroup)  == 16), "InEventSetVolumeInstanceCullingGroup X360 stride 0x10 (id + culling-group word)");
    CGS_STATIC_ASSERT((sizeof(InEventAddVolumeInstanceForCaching)    == 16), "InEventAddVolumeInstanceForCaching X360 stride 0x10 (id + cache-options word)");
}
}
