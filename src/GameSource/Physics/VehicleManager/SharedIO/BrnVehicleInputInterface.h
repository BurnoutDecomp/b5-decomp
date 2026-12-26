#pragma once

// ============================================================================
// BrnPhysics::Vehicle::VehicleInputInterface
//   GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h
//   (DWARF home BrnVehicleInputInterface.h:51)
//
// The per-frame request bundle the world/game-state modules push to the vehicle manager: the
// scene line-test results + triangle-cache interface, the create/remove/reset/validate race-car
// event queues, the traffic create/remove/crash event queues, the impact-event queue and the
// added-for-collision bit array. Reconstructed from BURNOUT_X360_ARTIST.XEX + the DecFIGS DWARF.
// Member names/types/order verbatim from the DWARF (BrnVehicleInputInterface.h:261..281); this
// is the real full member set (the previous NOMINAL 256-byte blob is replaced). Embedded BY VALUE
// in the RaceCarEntityModuleIO / WorldModuleIO buffers.
// ============================================================================

#include "GameSource/World/BrnEntityTypes.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT (SetRaceCarsAddedForCollision's tripwire)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                          // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                        // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModuleIO.h"          // CgsSceneManager::SceneManagerIO::OutEventLineTestNearestResult
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"  // CgsSceneManager::SceneManagerIO::TriangleCacheInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"          // the create/remove/reset/traffic/impact event structs
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// The header's own path spelling, as ARTIST's SetRaceCarsAddedForCollision loads it (0x827AB2CC, line 254).
#ifndef CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H
#define CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H "..\\..\\..\\GameSource\\Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"
#endif

namespace BrnPhysics
{
namespace Vehicle
{
    struct CGS_ALIGN(16) VehicleInputInterface
    {
        // ---- embedded-queue / interface typedefs (DWARF, homed via the includes above) --------
        typedef CgsModule::EventQueue<CgsSceneManager::SceneManagerIO::OutEventLineTestNearestResult, 2000> InLineTestResultQueue; // BrnPhysicsToSceneQueueIO.h:45
        typedef CgsSceneManager::SceneManagerIO::TriangleCacheInterface   InTriangleCacheInterface;   // BrnPhysicsToSceneQueueIO.h:48
        typedef CgsModule::EventQueue<CreateRaceCarEvent, 8>              CreateRaceCarEventQueue;               // :38
        typedef CgsModule::EventQueue<RemoveRaceCarEvent, 8>             RemoveRaceCarEventQueue;               // :39
        typedef CgsModule::EventQueue<ResetVehicleEvent, 16>            ResetRaceCarEventQueue;                // :52
        typedef CgsModule::EventQueue<ValidateRaceCarEvent, 8>          ValidateRaceCarEventQueue;             // :41
        typedef CgsModule::EventQueue<SetRaceCarCollisionEvent, 10>     SetRaceCarCollisionEventQueue;         // :42
        typedef CgsModule::EventQueue<SetRaceCarCullingGroupEvent, 10>  SetRaceCarCullingGroupEventQueue;      // :43
        typedef CgsModule::EventQueue<VehicleAddedForCollisionEvent, 64> NetworkCarsAddRemoveForCollisionQueue; // :50
        typedef CgsModule::EventQueue<CreatePhysicalTrafficEvent, 25>   CreateTrafficEventQueue;               // :44
        typedef CgsModule::EventQueue<CreateArticulatedTrafficEvent, 10> CreateArticulatedTrafficEventQueue;   // :46
        typedef CgsModule::EventQueue<SetTrafficCrashingEvent, 25>      SetTrafficCrashingEventQueue;          // :48
        typedef CgsModule::EventQueue<RemoveTrafficEvent, 25>           RemoveTrafficEventQueue;               // :47
        typedef CgsModule::EventQueue<UpdateNetworkTrafficEvent, 20>    UpdateNetworkTrafficEventQueue;        // :40
        typedef CgsModule::EventQueue<ImpactEvent, 16>                 ImpactEventQueue;                      // BrnVehicleEvents.h:575
        typedef CgsContainers::BitArray<8u>                            RaceCarBitArray;                       // :38

        // ---- wave-7 bodied ledger functions ---------------------------------------------------
        // @0x822CC1E8: enqueue a spawn-race-car request; returns the just-added slot index.
        s32  CreateRaceCar(VolumeInstanceId lVolumeInstanceId, Matrix44Affine::InParam lInitialTransform,
                           Vector3 lInitialVelocity, Vector3 lAngularVelocity,
                           u64 lCarAssetAttribKey, ResourceHandle lModelHandle,   // 64-bit: see BrnVehicleEvents.h
                           ResourceHandle lGraphicsHandle, BrnWorld::ERaceCarType leRaceCarType,
                           f32 lfDeformAmount,
                           BrnPhysics::Deformation::DeformationResetType leBaseDeformationType,
                           bool lbDisablePhysicsStateReset, s32 liCarStrengthStat);

        // @ INLINED (no standalone X360 symbol; body recovered from its only caller,
        // ActiveRaceCar::RemoveHandlingModel @0x822D4070). DWARF
        // BrnVehicleInputInterface.h:126 `int32_t RemoveRaceCar(VolumeInstanceId)`.
        // Enqueue a destroy-race-car request for a body previously created by CreateRaceCar.
        // Header-only inline, same shape as AddLineTestResult above -- it emits no out-of-line
        // symbol, so nothing new reaches the link.
        // [FLAG] the returned value is AddEvent's success flag widened to the DWARF's int32_t;
        // nothing reads it (the console's caller tail-returns r3 and discards it).
        s32 RemoveRaceCar(VolumeInstanceId lVolumeInstanceId)
        {
            RemoveRaceCarEvent lEvent;
            lEvent.mVolumeInstanceID = lVolumeInstanceId;
            return mRemoveRaceCarEventQueue.AddEvent(lEvent) ? 1 : 0;
        }

        // DWARF BrnVehicleInputInterface.h:129 `int32_t InvalidateRaceCar(VolumeInstanceId)`, header-inline:
        // ARTIST's only caller, ActiveRaceCar::OnResourcesInvalidated (0x822EB500), builds the event on its
        // stack (`stb 0, 0x50(r1)` mbValidate, `std r10, 0x58(r1)` the volume id) and calls the named
        // BaseEventQueue<ValidateRaceCarEvent>::AddEvent (0x822C7BD0) on this+0x20190. The two handles stay
        // unwritten. The result is AddEvent's success flag widened to the DWARF's int32_t, never read.
        s32 InvalidateRaceCar(VolumeInstanceId lVolumeInstanceId)
        {
            ValidateRaceCarEvent lEvent;
            lEvent.mbValidate = false;
            lEvent.mVolumeInstanceID = lVolumeInstanceId;
            return mValidateRaceCarEventQueue.AddEvent(lEvent) ? 1 : 0;
        }

        // DWARF BrnVehicleInputInterface.h:132 `int32_t ValidateRaceCar(VolumeInstanceId, ResourceHandle, ResourceHandle)`,
        // header-inline like InvalidateRaceCar: ARTIST has no out-of-line copy. Its only user,
        // ActiveRaceCar::ValidateHandlingModel (DWARF BrnActiveRaceCar.cpp:1215), is inlined into
        // RaceCarEntityModule::UpdateSerialiser 0x82306120, which builds the event on its stack
        // (`stb 1, 0x50(r1)` mbValidate, the volume id at +8, the model handle at +0x10, the graphics
        // handle at +0x18; 0x82306394..0x823063A4) and calls the named BaseEventQueue<ValidateRaceCarEvent>::
        // AddEvent (0x822C7BD0) on this+0x20190. The result is AddEvent's success flag as an int32_t, never read.
        s32 ValidateRaceCar(VolumeInstanceId lVolumeInstanceId, ResourceHandle lModelHandle, ResourceHandle lGraphicsHandle)
        {
            ValidateRaceCarEvent lEvent;
            lEvent.mbValidate = true;
            lEvent.mVolumeInstanceID = lVolumeInstanceId;
            lEvent.mModelHandle = lModelHandle;
            lEvent.mGraphicsHandle = lGraphicsHandle;
            return mValidateRaceCarEventQueue.AddEvent(lEvent) ? 1 : 0;
        }


        // ---- wave-T3 (PHYSICAL TRAFFIC) producers ---------------------------------------------
        // @0x8271C600 (240). DWARF BrnVehicleInputInterface.h:141. THE world->physics spawn hop
        // for a promoted traffic car: fills a CreatePhysicalTrafficEvent and appends it to
        // mCreateTrafficEventQueue (console this+132976). Four baked asserts at the console's own
        // header lines :483/:484/:485/:486. The DWARF return is void; the console leaves
        // AddEvent's result in r3 and its one caller (TrafficEntityModule::AddVehicleToPhysics
        // @0x827427C0) does not read it.
        void CreatePhysicalTraffic(VolumeInstanceId lVolumeInstanceId, CgsSceneManager::EntityId lCrasherId,
                                   Matrix44Affine::InParam lInitialTransform,
                                   Vector3 lInitialVelocity, Vector3 lAngularVelocity,
                                   u64 lCarAssetAttribKey,       // Attribute::Key -- 8 bytes
                                   ResourceHandle lModelHandle,
                                   ETrafficType leTrafficType, bool lbIsCab, CgsID lCgsID);

        // THE DEMOTION TWIN of CreatePhysicalTraffic (wave T3 round 3). The console inlines
        // this at its single call site -- TrafficEntityModule::CleanUpCrashedVehiclePhysics
        // @0x82720A6C `bl RemoveTrafficEvent::AddEvent` on the interface + 0x22118, which is
        // mRemoveCrashedTrafficEventQueue -- so it emits no out-of-line symbol, exactly like
        // RemoveRaceCar above. PhysicalTrafficManager::ProcessRemoveEvents drains it and
        // frees the physical slot.
        void RemovePhysicalTraffic(VolumeInstanceId lVolumeInstanceId)
        {
            RemoveTrafficEvent lEvent;
            lEvent.mVolumeInstanceID = lVolumeInstanceId;
            mRemoveCrashedTrafficEventQueue.AddEvent(lEvent);
        }

        // DWARF BrnVehicleInputInterface.h:148 `int32_t UpdateNetworkTraffic(VolumeInstanceId,
        // Matrix44Affine)` (crash parity FX-NETCRASH 2026-09-24, G64-D2). No out-of-line X360 symbol:
        // inlined at its one caller, CrashModule::HandleNetworkCrashingTraffic --
        //   0x827CBD1C  bl OutputBuffer_PreScene::GetVehicleInputInterface (write lock)
        //   0x827CBD24  addis r3,r3,2 ; addi r3,r3,0x21F0   == +139760 mUpdateNetworkTrafficEventQueue
        //   0x827CBD30..0x827CBD4C  std the 8-byte id at var_520, stvx128 x4 the transform at +0x10
        //   0x827CBD50  bl BaseEventQueue<UpdateNetworkTrafficEvent>::AddEvent @0x827C2950
        // PhysicalTrafficManager::ProcessUpdateNetworkTrafficEvents drains the queue.
        // [FLAG] the return is unobservable (the only caller discards r3); it follows the DWARF
        // int32_t sibling whose body IS out of line, CreateRaceCar @0x822CC288..0x822CC294
        // (`lwzx` the queue length ; `addi r3, r11, -1` == the just-added slot).
        s32 UpdateNetworkTraffic(VolumeInstanceId lVolumeInstanceId, Matrix44Affine lTransform)
        {
            UpdateNetworkTrafficEvent lEvent;
            lEvent.mVolumeInstanceID = lVolumeInstanceId;
            lEvent.mTransform        = lTransform;
            mUpdateNetworkTrafficEventQueue.AddEvent(lEvent);
            return mUpdateNetworkTrafficEventQueue.GetLength() - 1;
        }

        // @0x8271C9C0 (478). DWARF :144. The trailer (cab + trailer) twin. Validates and queues
        // both halves for the articulated physical-traffic drain.
        void CreateArticulatedTraffic(VolumeInstanceId lVolumeInstanceId_Cab,
                                      Matrix44Affine::InParam lInitialTransform_Cab,
                                      Vector3 lInitialVelocity_Cab, Vector3 lAngularVelocity_Cab,
                                      u64 lAssetAttribKey_Cab, ResourceHandle lModelHandle_Cab,
                                      CgsID lCgsId_Cab,
                                      VolumeInstanceId lVolumeInstanceId_Trailer,
                                      Matrix44Affine::InParam lInitialTransform_Trailer,
                                      Vector3 lInitialVelocity_Trailer,
                                      Vector3 lAngularVelocity_Trailer,
                                      u64 lAssetAttribKey_Trailer,
                                      ResourceHandle lModelHandle_Trailer,
                                      CgsID lCgsId_Trailer,
                                      ETrafficType leTrafficType);

        // @0x822CC2A0: enqueue a reset-vehicle request.
        // [teleport] PARAMETER NAMES CORRECTED 2026-08-21 -- the LEADING u8 is the unused slot,
        // not the trailing bool, and the three bools are ResetTransform / ResetDeformation /
        // ResettingAfterWreck in THAT order with the f32 between the last two. Full asm derivation
        // in the .cpp body's banner (the PPC float-arg GPR skip is what hid it).
        void ResetRaceCar(u32 luRaceCarIndex, Matrix44Affine::InParam lInitialTransform,
                          Vector3 lInitialVelocity, Vector3 lAngularVelocity,
                          u8 lu8VehicleListIndexUnused,
                          bool lbResetTransform, bool lbResetDeformation,
                          f32 lfRoadRageHowCloseToWrecked, bool lbResettingAfterWreck,
                          BrnPhysics::Deformation::DeformationResetType leDeformationResetType);

        // @0x8271D138 / @0x8271D1B8: enqueue a "traffic vehicle (not) crashing" event.
        void SetTrafficCrashing(CgsSceneManager::EntityId lEntityId);
        void SetTrafficNotCrashing(CgsSceneManager::EntityId lEntityId);

        // @0x822B4770: mark an active-race-car slot as added-for-collision.
        void SetRaceCarAddedForCollision(EActiveRaceCarIndex leRaceCarIndex);

        // DWARF BrnVehicleInputInterface.h:166 `void SetRaceCarCollision(EntityId, bool)` and :171
        // `void SetRaceCarCullingGroup(EntityId, InEventAddForCollision::CullingGroup)` (crash parity
        // FX-RCEM4 2026-09-24, reviewer A on 65eadffe). No out-of-line X360 symbol: both are inlined
        // at their one caller, the shared tail of ActiveRaceCar::Update_PreScene -- the event is
        // built on the stack (entity word at var_40, payload at var_3C) and handed to
        //   0x822EB120  bl BaseEventQueue<SetRaceCarCollisionEvent>::AddEvent    r3 = this + 0x202A0
        //   0x822EB154  bl BaseEventQueue<SetRaceCarCullingGroupEvent>::AddEvent r3 = this + 0x202FC
        // i.e. mSetRaceCarCollisionEventQueue (+131744) / mSetRaceCarCullingGroupEventQueue (+131836),
        // the queues VehicleManager::ProcessCollisionEvents @0x825E8F28 drains. Header-only inlines,
        // same shape as RemoveRaceCar / RemovePhysicalTraffic above.
        void SetRaceCarCollision(CgsSceneManager::EntityId lBodyId, bool lbCollide)
        {
            SetRaceCarCollisionEvent lEvent;
            lEvent.mBodyId   = lBodyId;       // stw var_40
            lEvent.mbCollide = lbCollide;     // stb var_3C
            mSetRaceCarCollisionEventQueue.AddEvent(lEvent);
        }
        void SetRaceCarCullingGroup(CgsSceneManager::EntityId lBodyId, SetRaceCarCullingGroupEvent::CullingGroup lCullingGroup)
        {
            SetRaceCarCullingGroupEvent lEvent;
            lEvent.mBodyId       = lBodyId;       // stw var_40
            lEvent.mCullingGroup = lCullingGroup; // stw var_3C
            mSetRaceCarCullingGroupEventQueue.AddEvent(lEvent);
        }

        // This interface embeds FIFTEEN EventQueues by value, every one of which needs its
        // mpEvents pointed at its own inline storage; without this call the first post asserts
        //   [ASSERT 1] mpEvents != NULL              (CgsBaseEventQueue.h:35)
        //   [ASSERT 2] EventQueue::AddEvent - Reached Max length  (:36)
        // and the process dies. The console has TEN callers of this function.
        void Construct();

        // Append the other interface's staged events onto this one (queue-merge).
        // ADDITIVE GROW: real X360 symbol (BrnPhysics::Vehicle::VehicleInputInterface::
        // Append, called by WorldModule::BridgeCrashModuleToPhysicsModule); body in
        // BrnVehicleInputInterface.cpp.
        void Append(const VehicleInputInterface& lrOther);

        // @0x82592FD0 operator= is IMPLICIT: DWARF BrnVehicleInputInterface.h declares no copy
        // assignment, so ARTIST's body is the compiler's member-wise one (each EventQueue member's own
        // operator= clears the queue and Appends the source's events; the manager pointer and the
        // BitArray copy by value).

        // THE LAST HOP OF THE CHAIN THAT
        // FEEDS EVERY VEHICLE LINE TEST. Real out-of-line X360 symbol @0x8279B978 (25 insns),
        // DWARF-declared at BrnVehicleInputInterface.h:171; body in the sibling .cpp.
        //
        // NOTE WHAT DOES **NOT** CARRY IT: VehicleInputInterface::Append @0x823C87C0 is a
        // FOURTEEN-QUEUE merge that emits NO store for mTriangleCacheInterface (confirmed in
        // its asm -- the 14 `bl`s are all *Event_::Append). So the four world->physics bridges
        // that call Append never seed the cache; this dedicated entry point, driven once per
        // frame by WorldModule::BridgeSceneQueryResultsToPhysics @0x827A8FDC, is the only path.
        void AppendTriangleCacheInterface(const InTriangleCacheInterface* lpTriangleCacheInterface);

        // DWARF-declared (BrnVehicleInputInterface.h,
        // `void AddLineTestResult(OutEventLineTestNearestResult)` -- BY VALUE, and the console agrees:
        // BridgeSceneQueryResultsToPhysics copies the 64-byte event off the variable queue into a
        // stack temporary (`ld/std` x8 loop @0x827A8F74) before the call). No out-of-line symbol --
        // the X360 INLINES it to `BaseEventQueue<OutEventLineTestNearestResult>::AddEvent(this+0, &tmp)`
        // (`bl sub_827A5780` with r3 still the interface base, i.e. &mLineTestResultsQueue at +0), so
        // it is a header-only inline here, same shape as the accessors above.
        void AddLineTestResult(CgsSceneManager::SceneManagerIO::OutEventLineTestNearestResult lResult)
        {
            mLineTestResultsQueue.AddEvent(lResult);
        }

        // DWARF BrnVehicleInputInterface.h:187 `void AddImpactEvent(ImpactEvent *)` and :248 `void
        // ClearImpactEventQueue()`. ARTIST keeps no out-of-line copy of either (neither the universe nor
        // the PS3 symbols list one): NetworkAggressiveDrivingManager::HandleReceivingMessages 0x825703C0
        // inlines them as `BaseEventQueue<ImpactEvent>::AddEvent(this + 0x22840, &event)` (0x825709A8..B0)
        // and the length reset `stwx r0, this, 0x22848` (0x8257043C).
        void AddImpactEvent(ImpactEvent* lpImpactEvent)
        {
            mImpactEventQueue.AddEvent(*lpImpactEvent);
        }
        void ClearImpactEventQueue()
        {
            mImpactEventQueue.Clear();
        }

        // Read access to the embedded triangle-cache interface (mTriangleCacheInterface, the second
        // member, at X360 byte +128016 == 16-byte InLineTestResultQueue header + 2000*64). The X360
        // inlines this as a raw `this + 128016` at its call sites (e.g. the crash-prediction driver
        // HandleCrashPredictionForRaceCarAndWorld). ADDITIVE inline accessor (header-only; no
        // out-of-line symbol), so host addressing stays layout-correct without the X360 byte offset.
        const InTriangleCacheInterface* GetTriangleCacheInterface() const { return &mTriangleCacheInterface; }

        // Both accessors are DWARF-attested
        // (BrnVehicleInputInterface.h:186 GetLineTestResults / :216 GetImpactEventQueue); the
        // X360 inlines them as `this + 0` and `this + 141376` at the UpdateVehiclePhysics call
        // sites (asm 0x82645640 / 0x826452A0..B0). ADDITIVE header-only inlines -- host
        // addressing stays layout-correct without the console byte offsets.
        const InLineTestResultQueue* GetLineTestResults() const { return &mLineTestResultsQueue; }
        const ImpactEventQueue*      GetImpactEventQueue() const { return &mImpactEventQueue; }
        // The write twin: NetworkAggressiveDrivingManager adds network impacts to the
        // network output buffer's copy of this queue.
        ImpactEventQueue*            GetImpactEventQueue()       { return &mImpactEventQueue; }

        // Same ADDITIVE header-only inline as the two
        // above: the X360 reaches this queue as a raw `this + 128032` -- the pair
        // `addis r3,r4,2 ; addi r3,r3,-0xBE0` at the head of
        // VehicleManager::ProcessCreateEvents @0x82616770, which then reads the length at
        // +128040 (`lwz r11, 8(r3)`, i.e. BaseEventQueue::miLength) to bound its drain loop.
        // 128032 == 16 (InLineTestResultQueue header) + 2000*64 (its payload) + 16
        // (mTriangleCacheInterface) == the seat of mCreateRaceCarEventQueue, so the accessor is
        // the same member the console addresses, reached by name instead of by that offset.
        const CreateRaceCarEventQueue* GetCreateRaceCarEventQueue() const { return &mCreateRaceCarEventQueue; }

        // FOUR MORE OF THE SAME SHAPE -- every one is
        // DWARF-declared (BrnVehicleInputInterface.h:192 / :219 / :195 / :198 / :228), every one is
        // inlined by the X360 as a raw `this + <byte offset>` at the maintenance-arm drain that
        // reads it, and every offset below is that raw literal reproduced by NAME:
        //   mRemoveRaceCarEventQueue                  +129328  ProcessRemoveEvents @0x826160E4
        //                                                      (`addis r3,r4,2 ; addi r3,r3,-0x6D0`)
        //   mValidateRaceCarEventQueue                +131472  ProcessValidationEvents @0x825E901C
        //                                                      (`addis r27,r4,2 ; addi r27,r27,0x190`)
        //   mSetRaceCarCollisionEventQueue            +131744  ProcessCollisionEvents @0x825E8F3C
        //                                                      (`addis r30,r28,2 ; addi r30,r30,0x2A0`)
        //   mSetRaceCarCullingGroupEventQueue         +131836  ProcessCollisionEvents @0x825E8FA8
        //                                                      (`addis r30,r28,2 ; addi r30,r30,0x2FC`)
        //   mNetworkCarsAddedRemovedForCollisionQueue +131928  RecordNetworkRaceCarsAddedForCollision
        //                                                      @0x825C7F08 (`addis r3,r31,2 ; addi r3,r3,0x358`)
        // THE FIVE LITERALS CROSS-CHECK THE WHOLE MEMBER RUN, which is why they are quoted: run
        // the declared element sizes forward from mCreateRaceCarEventQueue's attested +128032 and
        // every one of them is hit with ZERO slack:
        //   128032 + (16 + 8*160) = 129328   mRemoveRaceCarEventQueue
        //          + (16 + 8*8)   = 129408   mResetRaceCarEventQueue
        //          + (16 + 16*128) = 131472  mValidateRaceCarEventQueue
        //          + (16 + 8*32)  = 131744   mSetRaceCarCollisionEventQueue
        //          + 92           = 131836   mSetRaceCarCullingGroupEventQueue   (12 + 10*8)
        //          + 92           = 131928   mNetworkCarsAddedRemovedForCollisionQueue
        // the reset step used to read `(16 + 16*112) = 131216`, and every
        // sum after it was mislabelled (131216 + 272 is 131488, not the attested 131472 -- the chain
        // did not close). sizeof(ResetVehicleEvent) on the console is **128, not 112**: u32 index (4)
        // + pad to the struct's own 16-byte alignment (16) + Matrix44Affine (64 -> 80) + two Vector3
        // (32 -> 112) + three bools + f32 + the DeformationResetType enum (-> 124), and the
        // `alignas(16)` on the struct tail-pads that 124 up to 128. With 128 the reset queue is
        // (16 + 16*128) = 2064 bytes and lands mValidateRaceCarEventQueue exactly on its attested
        // +131472. (The 12-byte queue headers are the 4-aligned element types -- BaseEventQueue<T>
        // is {T*, s32, s32}, so the inline array starts at +12 when T needs no more than 4-byte
        // alignment and at +16 when it needs 16.)
        const RemoveRaceCarEventQueue*   GetRemoveRaceCarEvents() const   { return &mRemoveRaceCarEventQueue; }

        // [teleport] ADDED 2026-08-21 (gateui r9, the reset-drain wave). Same shape and the
        // same derivation as the five above: DWARF-declared (BrnVehicleInputInterface.h, the
        // Get*Events run), no out-of-line X360 symbol, and inlined by the console at its ONE
        // consumer -- VehicleManager::ProcessResetEvents @0x82617820 opens with
        //     0x82617B08  result = (a2 + 129408)          -- the pseudocode's own literal
        //     0x82617E58  lwz r11, 8(result)              -- BaseEventQueue::miLength
        // and 129408 is EXACTLY this member's seat in the run the banner above computes
        // (128032 + (16 + 8*160) = 129328, + (16 + 8*8) = 129408). The Append body in the
        // sibling .cpp already cites the same +0x1F980. Reached by NAME here.
        const ResetRaceCarEventQueue*    GetResetRaceCarEvents() const    { return &mResetRaceCarEventQueue; }
        const ValidateRaceCarEventQueue* GetValidateRaceCarEvents() const { return &mValidateRaceCarEventQueue; }
        const SetRaceCarCollisionEventQueue* GetSetRaceCarCollisionEvents() const
        {
            return &mSetRaceCarCollisionEventQueue;
        }
        const SetRaceCarCullingGroupEventQueue* GetSetRaceCarCullingGroupEvents() const
        {
            return &mSetRaceCarCullingGroupEventQueue;
        }
        const NetworkCarsAddRemoveForCollisionQueue* GetNetworkCarsAddRemoveForCollisionQueue() const
        {
            return &mNetworkCarsAddedRemovedForCollisionQueue;
        }
        // The declared `void RecordNetworkCarAddedOrRemovedForCollision(const VehicleAddedForCollisionEvent&)`.
        // No out-of-line console copy: ActiveRaceCar::SendAddedRemovedNetworkCarForCollisionEvents
        // inlines it as BaseEventQueue<VehicleAddedForCollisionEvent>::AddEvent on this member.
        void RecordNetworkCarAddedOrRemovedForCollision(const VehicleAddedForCollisionEvent& lrEvent)
        {
            mNetworkCarsAddedRemovedForCollisionQueue.AddEvent(lrEvent);
        }
        // THE REMOVE QUEUE'S SEAT WAS DERIVED TWICE, 2026-08-11, by two independent waves reading
        // the same three instructions -- and the cross-check caught an arithmetic slip. The second
        // wave quoted the same `addis r3,r4,2 ; addi r3,r3,-0x6D0 ; lwz r11,8(r3)` prologue but
        // evaluated it as +130352 (and as mCreateRaceCarEventQueue's +128032 plus a 2320-byte
        // queue). Both are wrong by 1024: 0x20000 == 131072, 131072 - 0x6D0 (1744) == **129328**,
        // which is 128032 + (16 + 8*160) == +1296, the create queue's real size. The seat above is
        // the correct one, and it is the only one either body reaches -- BY NAME, through
        // GetRemoveRaceCarEvents(), which is the DWARF's own spelling (:192). No second accessor
        // under a different name is added: one member, one attested name.

        // BOTH ARE DWARF-DECLARED, not invented:
        // DecFIGS BrnVehicleInputInterface.h:245 `const RaceCarBitArray* GetRaceCarsAddedForCollision() const`
        // and :252 `void SetRaceCarsAddedForCollision(const RaceCarBitArray*)`. Neither has an
        // out-of-line X360 symbol; the pair is inlined at the tail of
        // WorldModule::BridgeEntityModulesToPhysicsModule_PrePhysics @0x827AAEC0:
        //   0x827AB2B0  ori  r31, r10, 0x2B50            -- 142160, the member's console seat
        //   0x827AB2C4  cmplwi r30, 0 / bne              -- the SETTER's own tripwire...
        //   0x827AB2CC  "lpRaceCarsAddedForCollision != NULL"  (X360 BrnVehicleInputInterface.h:254)
        //   0x827AB2EC  ld r11, 0(src) ; stdx r11, dst, r31   -- one 8-byte BitArray<8> copy
        // The console's assert sits INSIDE the setter (its parameter is what is tested), which is
        // why it fires on an address that can never be null -- reproduced as shipped.
        const RaceCarBitArray* GetRaceCarsAddedForCollision() const { return &mRaceCarsAddedForCollision; }
        void SetRaceCarsAddedForCollision(const RaceCarBitArray* lpRaceCarsAddedForCollision)
        {
            CGS_ASSERT_AT(lpRaceCarsAddedForCollision != 0, "lpRaceCarsAddedForCollision != NULL",
                CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 254);
            mRaceCarsAddedForCollision = *lpRaceCarsAddedForCollision;
        }

        // The three
        // TRAFFIC queue readers, DWARF-attested (BrnVehicleInputInterface.h:207 / :225 / :201) and
        // spelled with the DWARF's own names. Same shape as the race-car readers above: header
        // inlines with no out-of-line X360 symbol, folded at their call sites as a bare
        // `addis/addi` off the interface --
        //     0x8264970C  addis r4, r29, 2 ; addi r4, r4, 0x770   == +132976 mCreateTrafficEventQueue
        //     0x82649734  addis r4, r29, 2 ; addi r4, r4, 0x1590  == +136592 mCreateArticulatedTrafficEventQueue
        //     0x82649AA0  addis r4, r26, 2 ; addi r4, r4, 0x2118  == +139544 mRemoveCrashedTrafficEventQueue
        // (PhysicalTrafficManager::ProcessCreateEvents / ::ProcessTrafficMaintenanceEvents).
        // Each is the same member the console addresses, reached by name instead of by that offset.
        const CreateTrafficEventQueue* GetCreateTrafficBodyEvents() const
        {
            return &mCreateTrafficEventQueue;
        }
        // DWARF h:91 / h:95, header-inline (AddVehicleToPhysics 0x82742674..0x82742694 and 0x827428C4..0x827428E4).
        bool IsRoomForPhysicalTraffic() const
        {
            return mCreateTrafficEventQueue.GetLength() < mCreateTrafficEventQueue.GetMaxLength();
        }
        bool IsRoomForArticulatedTraffic() const
        {
            return mCreateArticulatedTrafficEventQueue.GetLength() < mCreateArticulatedTrafficEventQueue.GetMaxLength();
        }
        const CreateArticulatedTrafficEventQueue* GetCreateArticulatedTrafficQueue() const
        {
            return &mCreateArticulatedTrafficEventQueue;
        }
        const RemoveTrafficEventQueue* GetRemoveTrafficEvents() const
        {
            return &mRemoveCrashedTrafficEventQueue;
        }

        // The other two traffic readers, same family, same DWARF block
        // (BrnVehicleInputInterface.h:204 / :210), added 2026-08-29 with the
        // ProcessTrafficEvents un-gate. Both are header inlines the X360 folds at their call
        // sites into a bare `addis/addi` off the interface, exactly like the three above --
        //     0x82640F0C  addis r16, r30, 2 ; addi r16, r16, 0x2048  == +139336
        //                 (mSetTrafficCrashingEventQueue's miLength; the queue itself is +139328)
        //     0x8262CFxx  the same pair at +0x22278 / +0x22280        == +139768 / +139776
        //                 (mUpdateNetworkTrafficEventQueue)
        // reached here by name (PhysicalTrafficManager::ProcessSetTrafficCrashingEvents /
        // ::ProcessUpdateNetworkTrafficEvents).
        const SetTrafficCrashingEventQueue* GetSetTrafficCrashingEvents() const
        {
            return &mSetTrafficCrashingEventQueue;
        }
        const UpdateNetworkTrafficEventQueue* GetUpdateNetworkTrafficEvents() const
        {
            return &mUpdateNetworkTrafficEventQueue;
        }

    private:
        InLineTestResultQueue                 mLineTestResultsQueue;                     // :261
        InTriangleCacheInterface              mTriangleCacheInterface;                   // :262
        CreateRaceCarEventQueue               mCreateRaceCarEventQueue;                  // :265
        RemoveRaceCarEventQueue               mRemoveRaceCarEventQueue;                  // :266
        ResetRaceCarEventQueue                mResetRaceCarEventQueue;                   // :267
        ValidateRaceCarEventQueue             mValidateRaceCarEventQueue;                // :268
        SetRaceCarCollisionEventQueue         mSetRaceCarCollisionEventQueue;            // :269
        SetRaceCarCullingGroupEventQueue      mSetRaceCarCullingGroupEventQueue;         // :270
        NetworkCarsAddRemoveForCollisionQueue mNetworkCarsAddedRemovedForCollisionQueue; // :271
        CreateTrafficEventQueue               mCreateTrafficEventQueue;                  // :274
        CreateArticulatedTrafficEventQueue    mCreateArticulatedTrafficEventQueue;       // :275
        SetTrafficCrashingEventQueue          mSetTrafficCrashingEventQueue;             // :276
        RemoveTrafficEventQueue               mRemoveCrashedTrafficEventQueue;           // :277
        UpdateNetworkTrafficEventQueue        mUpdateNetworkTrafficEventQueue;           // :278
        ImpactEventQueue                      mImpactEventQueue;                         // :280
        RaceCarBitArray                       mRaceCarsAddedForCollision;                // :281
    };
}
}


namespace BrnPhysics { namespace Vehicle {
    // @0x822CC1E8, DWARF BrnVehicleInputInterface.h:343. ARTIST emits this copy inside the entity unit.
    inline s32 VehicleInputInterface::CreateRaceCar(
            VolumeInstanceId lVolumeInstanceId,
            Matrix44Affine::InParam   lInitialTransform,
            Vector3          lInitialVelocity,
            Vector3          lAngularVelocity,
            u64              lCarAssetAttribKey,
            ResourceHandle   lModelHandle,
            ResourceHandle   lGraphicsHandle,
            BrnWorld::ERaceCarType leRaceCarType,
            f32              lfDeformAmount,
            BrnPhysics::Deformation::DeformationResetType leBaseDeformationType,
            bool             lbDisablePhysicsStateReset,
            s32              liCarStrengthStat)
    {
        CreateRaceCarEvent lEvent;
        lEvent.mVolumeInstanceID          = lVolumeInstanceId;
        lEvent.mInitialTransform          = lInitialTransform;
        lEvent.mInitialVelocity           = lInitialVelocity;
        lEvent.mAngularVelocity           = lAngularVelocity;
        lEvent.mCarAssetAttribKey         = lCarAssetAttribKey;
        lEvent.mModelHandle               = lModelHandle;
        lEvent.mGraphicsHandle            = lGraphicsHandle;
        lEvent.meRaceCarType              = leRaceCarType;
        lEvent.mfDeformAmount             = lfDeformAmount;
        lEvent.meBaseDeformationType      = leBaseDeformationType;
        lEvent.mbDisablePhysicsStateReset = lbDisablePhysicsStateReset;
        lEvent.miCarStrengthStat          = liCarStrengthStat;

        mCreateRaceCarEventQueue.AddEvent(lEvent);
        return mCreateRaceCarEventQueue.GetLength() - 1;
    }

    // @0x822CC2A0, DWARF BrnVehicleInputInterface.h:454. The compiler sees here that the transform is only
    // copied: PlaceOnTrackManager::PrePhysicsUpdate keeps two of its rows in v126 / v127 (0x822F7534).
    inline void VehicleInputInterface::ResetRaceCar(
            u32              luRaceCarIndex,
            Matrix44Affine::InParam lInitialTransform,
            Vector3          lInitialVelocity,
            Vector3          lAngularVelocity,
            u8               lu8VehicleListIndexUnused,
            bool             lbResetTransform,
            bool             lbResetDeformation,
            f32              lfRoadRageHowCloseToWrecked,
            bool             lbResettingAfterWreck,
            BrnPhysics::Deformation::DeformationResetType leDeformationResetType)
    {
        ResetVehicleEvent lEvent;
        lEvent.miRaceCarIndex              = luRaceCarIndex;
        lEvent.mInitialTransform           = lInitialTransform;
        lEvent.mInitialVelocity            = lInitialVelocity;
        lEvent.mAngularVelocity            = lAngularVelocity;
        lEvent.mbResetTransform            = lbResetTransform;
        lEvent.mbResetDeformation          = lbResetDeformation;
        lEvent.mbResettingAfterWreck       = lbResettingAfterWreck;
        lEvent.mfRoadRageHowCloseToWrecked = lfRoadRageHowCloseToWrecked;
        lEvent.meDeformationResetType      = leDeformationResetType;
        (void)lu8VehicleListIndexUnused;   // r6 -- read by nothing; see the banner

        mResetRaceCarEventQueue.AddEvent(lEvent);
    }

    // @0x822B4770, inside the entity unit.
    inline void VehicleInputInterface::SetRaceCarAddedForCollision(EActiveRaceCarIndex leRaceCarIndex)
    {
        mRaceCarsAddedForCollision.SetBit(static_cast<u32>(leRaceCarIndex));
    }

    // @0x823C87C0.
    inline void VehicleInputInterface::Append(const VehicleInputInterface& lrOther)
    {
        mLineTestResultsQueue.Append(lrOther.mLineTestResultsQueue);                            // +0
        mCreateRaceCarEventQueue.Append(lrOther.mCreateRaceCarEventQueue);                      // +0x1F420
        mRemoveRaceCarEventQueue.Append(lrOther.mRemoveRaceCarEventQueue);                      // +0x1F930
        mResetRaceCarEventQueue.Append(lrOther.mResetRaceCarEventQueue);                        // +0x1F980
        mCreateTrafficEventQueue.Append(lrOther.mCreateTrafficEventQueue);                      // +0x20770
        mSetTrafficCrashingEventQueue.Append(lrOther.mSetTrafficCrashingEventQueue);            // +0x22040
        mRemoveCrashedTrafficEventQueue.Append(lrOther.mRemoveCrashedTrafficEventQueue);        // +0x22118
        mUpdateNetworkTrafficEventQueue.Append(lrOther.mUpdateNetworkTrafficEventQueue);        // +0x221F0
        mImpactEventQueue.Append(lrOther.mImpactEventQueue);                                    // +0x22840
        mValidateRaceCarEventQueue.Append(lrOther.mValidateRaceCarEventQueue);                  // +0x20190
        mSetRaceCarCollisionEventQueue.Append(lrOther.mSetRaceCarCollisionEventQueue);          // +0x202A0
        mSetRaceCarCullingGroupEventQueue.Append(lrOther.mSetRaceCarCullingGroupEventQueue);    // +0x202FC
        mCreateArticulatedTrafficEventQueue.Append(lrOther.mCreateArticulatedTrafficEventQueue);// +0x21590
        mNetworkCarsAddedRemovedForCollisionQueue.Append(
            lrOther.mNetworkCarsAddedRemovedForCollisionQueue);                                 // +0x20358
    }

    // @0x8271C600  VehicleInputInterface::CreatePhysicalTraffic
    //   Fill the spawn event and append it to mCreateTrafficEventQueue. Field order is the
    //   parameter order (DWARF BrnVehicleInputInterface.h:141); the event layout is
    //   BrnVehicleEvents.h:223 (sizeof 144, key @0x70, handle @0x78, type @0x80, cab @0x84,
    //   CgsID @0x88), and the asm stores land on exactly those seats.
    //   PPC: r4/r5/r6(ptr)/r7/r8/r9/r10 + v1/v2 + one 8-byte stack slot (arg_70 = lCgsID);
    //   the floats ride VMX, so they cost no GPR.
    inline void VehicleInputInterface::CreatePhysicalTraffic(
            VolumeInstanceId lVolumeInstanceId,
            CgsSceneManager::EntityId         lCrasherId,
            Matrix44Affine::InParam lInitialTransform,
            Vector3          lInitialVelocity,
            Vector3          lAngularVelocity,
            u64              lCarAssetAttribKey,
            ResourceHandle   lModelHandle,
            ETrafficType     leTrafficType,
            bool             lbIsCab,
            CgsID            lCgsID)
    {
        // Header-inline on the original: ARTIST asserts on BrnVehicleInputInterface.h:483..486.
        CGS_ASSERT_AT(leTrafficType < E_TRAFFIC_TYPE_COUNT,
                   "leTrafficType < BrnPhysics::Vehicle::E_TRAFFIC_TYPE_COUNT", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 483);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialTransform),
                   "rw::math::IsValid( lInitialTransform )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 484);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialVelocity),
                   "rw::math::IsValid( lInitialVelocity )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 485);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAngularVelocity),
                   "rw::math::IsValid( lAngularVelocity )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 486);
        CreatePhysicalTrafficEvent lEvent;
        lEvent.mVolumeInstanceID  = lVolumeInstanceId;
        lEvent.mCrasherID         = lCrasherId;
        lEvent.mInitialTransform  = lInitialTransform;
        lEvent.mInitialVelocity   = lInitialVelocity;
        lEvent.mAngularVelocity   = lAngularVelocity;
        lEvent.mCarAssetAttribKey = lCarAssetAttribKey;
        lEvent.mModelHandle       = lModelHandle;
        lEvent.meTrafficType      = leTrafficType;
        lEvent.mbIsCab            = lbIsCab;
        lEvent.mCgsID             = lCgsID;

        mCreateTrafficEventQueue.AddEvent(lEvent);
    }

    // @0x8271C9C0 (478) VehicleInputInterface::CreateArticulatedTraffic.
    // Validate and enqueue the cab/trailer spawn payload in the original field order.
    inline void VehicleInputInterface::CreateArticulatedTraffic(
            VolumeInstanceId lVolumeInstanceId_Cab,
            Matrix44Affine::InParam lInitialTransform_Cab,
            Vector3 lInitialVelocity_Cab,
            Vector3 lAngularVelocity_Cab,
            u64 lAssetAttribKey_Cab,
            ResourceHandle lModelHandle_Cab,
            CgsID lCgsId_Cab,
            VolumeInstanceId lVolumeInstanceId_Trailer,
            Matrix44Affine::InParam lInitialTransform_Trailer,
            Vector3 lInitialVelocity_Trailer,
            Vector3 lAngularVelocity_Trailer,
            u64 lAssetAttribKey_Trailer,
            ResourceHandle lModelHandle_Trailer,
            CgsID lCgsId_Trailer,
            ETrafficType leTrafficType)
    {
        CGS_ASSERT_AT(lVolumeInstanceId_Cab != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID,
                   "lVolumeInstanceID_Cab != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 525);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialTransform_Cab),
                   "RwMathVPU::IsValid( lInitialTransform_Cab )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 526);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialVelocity_Cab),
                   "RwMathVPU::IsValid( lInitialVelocity_Cab )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 527);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAngularVelocity_Cab),
                   "RwMathVPU::IsValid( lAngularVelocity_Cab )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 528);
        CGS_ASSERT_AT(lCgsId_Cab != 0, "lCgsId_Cab != kCGSID_NULL", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 529);

        CGS_ASSERT_AT(lVolumeInstanceId_Trailer != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID,
                   "lVolumeInstanceID_Trailer != CgsSceneManager::K_INVALID_VOLUME_INSTANCE_ID", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 530);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialTransform_Trailer),
                   "RwMathVPU::IsValid( lInitialTransform_Trailer )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 531);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lInitialVelocity_Trailer),
                   "RwMathVPU::IsValid( lInitialVelocity_Trailer )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 532);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAngularVelocity_Trailer),
                   "RwMathVPU::IsValid( lAngularVelocity_Trailer )", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 533);
        CGS_ASSERT_AT(lCgsId_Trailer != 0, "lCgsId_Trailer != kCGSID_NULL", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 534);
        CGS_ASSERT_AT(leTrafficType >= E_TRAFFIC_TYPE_POTENTIAL
                       && leTrafficType < E_TRAFFIC_TYPE_COUNT,
                   "leTrafficType >= E_TRAFFIC_TYPE_POTENTIAL && leTrafficType < E_TRAFFIC_TYPE_COUNT", CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 535);

        CreateArticulatedTrafficEvent lEvent;
        lEvent.mVolumeInstanceID_Cab = lVolumeInstanceId_Cab;
        lEvent.mInitialTransform_Cab = lInitialTransform_Cab;
        lEvent.mInitialVelocity_Cab = lInitialVelocity_Cab;
        lEvent.mAngularVelocity_Cab = lAngularVelocity_Cab;
        lEvent.mAssetAttribKey_Cab = lAssetAttribKey_Cab;
        lEvent.mModelHandle_Cab = lModelHandle_Cab;
        lEvent.mCgsId_Cab = lCgsId_Cab;
        lEvent.mVolumeInstanceID_Trailer = lVolumeInstanceId_Trailer;
        lEvent.mInitialTransform_Trailer = lInitialTransform_Trailer;
        lEvent.mInitialVelocity_Trailer = lInitialVelocity_Trailer;
        lEvent.mAngularVelocity_Trailer = lAngularVelocity_Trailer;
        lEvent.mAssetAttribKey_Trailer = lAssetAttribKey_Trailer;
        lEvent.mModelHandle_Trailer = lModelHandle_Trailer;
        lEvent.mCgsId_Trailer = lCgsId_Trailer;
        lEvent.meTrafficType = leTrafficType;

        mCreateArticulatedTrafficEventQueue.AddEvent(lEvent);
    }

    // @0x8271D138  VehicleInputInterface::SetTrafficCrashing
    //   Enqueues a 'traffic vehicle is now crashing' event. Asserts the entity is a traffic vehicle
    //   (owner byte == 2), then appends a SetTrafficCrashingEvent with mbCrashing = true.
    inline void VehicleInputInterface::SetTrafficCrashing(CgsSceneManager::EntityId lEntityId)
    {
        const CgsSceneManager::EntityId lSceneEntityId(static_cast<u32>(lEntityId));
        CGS_ASSERT_AT(lSceneEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                      "lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE",
                      CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 565);

        SetTrafficCrashingEvent lEvent;
        lEvent.mEntityId  = lEntityId;
        lEvent.mbCrashing = true;
        mSetTrafficCrashingEventQueue.AddEvent(lEvent);
    }

    // @0x8271D1B8  VehicleInputInterface::SetTrafficNotCrashing
    //   As SetTrafficCrashing but with mbCrashing = false, routed through the SAME queue.
    inline void VehicleInputInterface::SetTrafficNotCrashing(CgsSceneManager::EntityId lEntityId)
    {
        const CgsSceneManager::EntityId lSceneEntityId(static_cast<u32>(lEntityId));
        CGS_ASSERT_AT(lSceneEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                      "lEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE",
                      CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 579);

        SetTrafficCrashingEvent lEvent;
        lEvent.mEntityId  = lEntityId;
        lEvent.mbCrashing = false;
        mSetTrafficCrashingEventQueue.AddEvent(lEvent);
    }

    inline void VehicleInputInterface::AppendTriangleCacheInterface(
        const InTriangleCacheInterface* lpTriangleCacheInterface)
    {
        CGS_ASSERT_AT(lpTriangleCacheInterface != 0, "lpTriangleCacheInterface != NULL",
                      CGS_ARTIST_FILE_BRNVEHICLEINPUTINTERFACE_H, 627);   // inline in the header on the original: li r5,0x273
        mTriangleCacheInterface.Append(lpTriangleCacheInterface);
    }
}}


namespace BrnPhysics { namespace Vehicle {
    inline void VehicleInputInterface::Construct()
    {
        // ARTIST's call order, 0x822E66B8..0x822E6764 (not declaration order: the XDK never reorders
        // calls, and the triangle-cache store sits between the twelfth and thirteenth queue).
        mLineTestResultsQueue.Construct();
        mCreateRaceCarEventQueue.Construct();
        mRemoveRaceCarEventQueue.Construct();
        mResetRaceCarEventQueue.Construct();
        mCreateTrafficEventQueue.Construct();
        mSetTrafficCrashingEventQueue.Construct();
        mRemoveCrashedTrafficEventQueue.Construct();
        mUpdateNetworkTrafficEventQueue.Construct();
        mImpactEventQueue.Construct();
        mValidateRaceCarEventQueue.Construct();
        mSetRaceCarCollisionEventQueue.Construct();
        mSetRaceCarCullingGroupEventQueue.Construct();

        // 0x822E6740 lis r11,1 / 0x822E6748 ori r11,r11,0xF410 / 0x822E6754 stwx r30(=0),r31,r11:
        // this+128016 == mTriangleCacheInterface.mpTriangleCacheManager -- the inlined
        // TriangleCacheInterface::Construct (DWARF CgsSceneManagerModuleIO.h:572; no out-of-line
        // X360 symbol). Crash parity G27-D1: the comment was here, the store was not, and PC IO
        // buffers are not zero-filled, so the pointer kept whatever the IO stack held.
        mTriangleCacheInterface.mpTriangleCacheManager = 0;

        mCreateArticulatedTrafficEventQueue.Construct();
        mNetworkCarsAddedRemovedForCollisionQueue.Construct();

        // asm `*(a1 + 142160) = 0` -- mRaceCarsAddedForCollision (BitArray<8>), stored twice
        // (0x822E6770 / 0x822E6774): Construct() then an inline UnSetAll(), as the PS3 line table of
        // VehicleInputInterface::Construct (0x1B4FB0) shows (one `bl BitArray<8>::Construct`, one
        // inline store attributed to CgsBitArray.h:326).
        mRaceCarsAddedForCollision.Construct();
        mRaceCarsAddedForCollision.UnSetAll();
    }
}}
