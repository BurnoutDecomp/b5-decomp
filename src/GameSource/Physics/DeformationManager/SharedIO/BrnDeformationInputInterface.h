#pragma once

// The deformation input interface: a per-frame buffer of fixed-capacity event
// queues that game systems push deformation requests onto (the deformation system
// drains them). Member set, order and types recovered from the DecFIGS DWARF
// (BrnDeformationInputInterface.h) and confirmed against the X360 Construct
// @0x825A95E0 (each queue's byte offset matches: the queues are accessed by name,
// not offset — this PC build is x64 so absolute offsets differ). This header
// currently declares only the two functions in this TU (Construct,
// AddDeformationModel); the remaining accessors/mutators are reconstructed with
// their own TUs.
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationEvents.h"  // Add/Remove/Deactivate/SetModelCollision/SetModelCullingGroup events
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"          // BrnPhysics::Vehicle::ValidateRaceCarEvent
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                          // CgsModule::EventQueue
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

namespace BrnPhysics
{
    // The embedding host -- declared only for the friend declaration below.
    class PhysicsModule;

    namespace Deformation
    {
        class DeformationInputInterface
        {
        public:
            void Construct();

            // Queues a new deformable model for simulation; returns the model's
            // slot index (the queue length after insertion, minus one).
            u32 AddDeformationModel(ResourceHandle lModelHandle,
                                    RigidBodyId lHandlingBodyID,
                                    CgsSceneManager::EntityId lGlobalEntityId,
                                    BrnPhysics::Vehicle::VehiclePhysics* lpVehiclePhysics,
                                    Vector3 lvCOMOffset,
                                    const Matrix44Affine& lInitialWorldSpaceTransform,
                                    Vector3 lvInitialWorldSpaceVelocity,
                                    Vector3 lvInitialWorldSpaceAngularVelocity,
                                    f32 lfInitialDamageAmount,
                                    DeformationResetType leBaseDeformationType,
                                    bool lbUseSweptSphereTests)
            {
                AddDeformationModelEvent lEvent;
                lEvent.mModelHandle                      = lModelHandle;
                lEvent.mHandlingBodyID                   = lHandlingBodyID;
                lEvent.mGlobalEntityId                   = lGlobalEntityId;
                lEvent.mCOMOffset                        = lvCOMOffset;
                lEvent.mInitialWorldSpaceTransform       = lInitialWorldSpaceTransform;
                lEvent.mInitialWorldSpaceVelocity        = lvInitialWorldSpaceVelocity;
                lEvent.mInitialWorldSpaceAngularVelocity = lvInitialWorldSpaceAngularVelocity;
                lEvent.mpVehiclePhysics                  = lpVehiclePhysics;
                lEvent.mfInitialDamageAmount             = lfInitialDamageAmount;
                lEvent.meBaseDeformationType             = leBaseDeformationType;
                lEvent.mbDoSweptSphereTests              = lbUseSweptSphereTests;

                mAddDeformationModelQueue.AddEvent(lEvent);
                return mAddDeformationModelQueue.GetLength() - 1;
            }

            // ⭐ ADDED 2026-08-11 (create-drain wave). Both are DWARF-declared on this class
            // (DecFIGS BrnDeformationInputInterface.h:58 `uint32_t RemoveDeformationModel(RigidBodyId)`
            // and :76 `uint32_t DeactivateDeformationModel(RigidBodyId, float32_t,
            // BrnPhysics::Deformation::DeformationResetType)`), and neither has a standalone X360
            // symbol -- the console INLINES both inside VehicleManager::ProcessRemoveEvents
            // @0x826160C8, at the two raw seats this class already documents:
            //     0x826163CC  addi r3, lpDeformationInterface, 0xD40   == +3392, the deactivate queue
            //     0x826164AC  addi r3, lpDeformationInterface, 0xC90   == +3216, the remove queue
            // each followed by a 16-byte stack event and a BaseEventQueue<T>::AddEvent. Reached
            // BY NAME here so the drain never spells those two offsets.
            // The return is the queue length after insertion minus one -- the same "slot index"
            // convention AddDeformationModel already uses (and ProcessRemoveEvents discards it,
            // exactly as the console does).
            // Header-inline: ARTIST has no standalone symbol for either (the universe holds only Construct and
            // AddDeformationModel of this class) and inlines both at each post, e.g. PhysicallyUncrashTrafficCar
            // 0x825F02A8 / 0x825F02B8 (the stack event, `addi r3, interface, 0xD40 / 0xC90`, BaseEventQueue::AddEvent).
            u32 RemoveDeformationModel(RigidBodyId lHandlingBodyID)
            {
                RemoveDeformationModelEvent lEvent;
                lEvent.mHandlingBodyID = lHandlingBodyID;

                mRemoveDeformationModelQueue.AddEvent(lEvent);
                return mRemoveDeformationModelQueue.GetLength() - 1;
            }
            u32 DeactivateDeformationModel(RigidBodyId lHandlingBodyID,
                                           f32 lfInitialDamageAmount,
                                           DeformationResetType leDeformationResetType)
            {
                DeactivateDeformationModelEvent lEvent;
                lEvent.mHandlingBodyID        = lHandlingBodyID;
                lEvent.mfInitialDamageAmount  = lfInitialDamageAmount;
                lEvent.meDeformationResetType = leDeformationResetType;

                mDeactivateDeformationModelQueue.AddEvent(lEvent);
                return mDeactivateDeformationModelQueue.GetLength() - 1;
            }

            // DWARF BrnDeformationInputInterface.h:67 `int32_t InvalidateDeformationModel(VolumeInstanceId)` and :70
            // `int32_t ValidateDeformationModel(VolumeInstanceId, ResourceHandle)`, header-inline: ARTIST has no
            // standalone symbol for either and VehicleManager::ProcessValidationEvents 0x825E9010 expands both,
            // building the event on its stack (`stb 1 / 0, 0x50(r1)` mbValidate, `std r10, 0x58(r1)` the volume id,
            // `std r11, 0x60(r1)` the model handle) and calling BaseEventQueue<ValidateRaceCarEvent>::AddEvent
            // (0x822C7BD0) on this+0xF10. The graphics handle stays unwritten; the result is AddEvent's success flag.
            s32 InvalidateDeformationModel(CgsSceneManager::VolumeInstanceId lVolumeInstanceId)
            {
                BrnPhysics::Vehicle::ValidateRaceCarEvent lEvent;
                lEvent.mbValidate = false;
                lEvent.mVolumeInstanceID = lVolumeInstanceId;
                return mValidateDeformationModelEventQueue.AddEvent(lEvent) ? 1 : 0;
            }
            s32 ValidateDeformationModel(CgsSceneManager::VolumeInstanceId lVolumeInstanceId, ResourceHandle lModelHandle)
            {
                BrnPhysics::Vehicle::ValidateRaceCarEvent lEvent;
                lEvent.mbValidate = true;
                lEvent.mVolumeInstanceID = lVolumeInstanceId;
                lEvent.mModelHandle = lModelHandle;
                return mValidateDeformationModelEventQueue.AddEvent(lEvent) ? 1 : 0;
            }

            // DWARF BrnDeformationInputInterface.h:119 / :125 (locals lEvent at :289 / :301): the typed posts of
            // the two collision queues. ARTIST has no standalone symbol for either; VehicleManager::
            // ProcessCollisionEvents 0x825E8F28 inlines both (the 8-byte event built on the stack, then
            // BaseEventQueue<T>::AddEvent).
            void SetDeformationModelCollision(RigidBodyId lHandlingBodyID, bool lbCollide)
            {
                SetModelCollisionEvent lEvent;
                lEvent.mbCollide       = lbCollide;
                lEvent.mHandlingBodyID = lHandlingBodyID;

                mSetModelCollisionEventQueue.AddEvent(lEvent);
            }
            void SetDeformationModelCullingGroup(RigidBodyId lHandlingBodyID, SetModelCullingGroupEvent::CullingGroup lGroup)
            {
                SetModelCullingGroupEvent lEvent;
                lEvent.mHandlingBodyID = lHandlingBodyID;
                lEvent.mCullGroup      = lGroup;

                mSetModelCullingGroupEventQueue.AddEvent(lEvent);
            }

            // ADDITIVE GROW (flagged by DeformationManager mgr-core group): the manager's
            // per-frame event processors (DeformationManager::ProcessAdd/Remove/Deactivate-
            // DeformationModelEvents, ProcessEvents) drain these request queues every scene
            // update. The X360 reads them at fixed sub-offsets off the interface base
            // (add @+0, remove @+3216, deactivate @+3392, the reset-scratches flag @+5056);
            // these by-name const accessors expose exactly those reads without changing the
            // class layout or its existing Construct/AddDeformationModel semantics. The
            // ValidateRaceCar / SetModelCollision / SetModelCullingGroup queues belong to the
            // sibling processors and gain their own accessors when those TUs land.
            // DWARF: the queue typedef and pointer-returning const accessor.
            typedef CgsModule::EventQueue<AddDeformationModelEvent, 20> AddDeformationModelEventQueue;
            const AddDeformationModelEventQueue* GetAddDeformationModelEventQueue() const
            {
                return &mAddDeformationModelQueue;
            }
            const CgsModule::EventQueue<RemoveDeformationModelEvent, 20>& GetRemoveDeformationModelQueue() const
            {
                return mRemoveDeformationModelQueue;
            }
            const CgsModule::EventQueue<DeactivateDeformationModelEvent, 28>& GetDeactivateDeformationModelQueue() const
            {
                return mDeactivateDeformationModelQueue;
            }
            bool ShouldResetPlayerScratches() const { return mbResetPlayerScratches; }

            // DWARF BrnDeformationInputInterface.h:121 / :131: the queue typedef and its pointer-returning const accessor, the
            // form ProcessRemoveDeformationModelEvents' local `lpRemoveEvents` (BrnDeformationManager.cpp:341) takes.
            typedef CgsModule::EventQueue<RemoveDeformationModelEvent, 20> RemoveDeformationModelEventQueue;
            const RemoveDeformationModelEventQueue* GetRemoveDeformationModelEventQueue() const
            {
                return &mRemoveDeformationModelQueue;
            }

            // DWARF BrnDeformationInputInterface.h:134: the deactivate queue's typedef and pointer-returning const
            // accessor, the form ProcessDeactivateDeformationModelEvents' local `lpDeactivateEvents`
            // (BrnDeformationManager.cpp:455) takes.
            typedef CgsModule::EventQueue<DeactivateDeformationModelEvent, 28> DeactivateDeformationModelEventQueue;
            const DeactivateDeformationModelEventQueue* GetDeactivateDeformationModelEventQueue() const
            {
                return &mDeactivateDeformationModelQueue;
            }

            // ⭐ ADDED 2026-08-11 (create-drain wave) -- NON-CONST overloads of four accessors the
            // DWARF already declares const (BrnDeformationInputInterface.h:131 / :134 / :137 /
            // :140 / :143). ⚠ FLAG: the const forms are DWARF-attested; these WRITE forms are
            // ADDITIVE. They exist because the vehicle manager's maintenance arms POST into these
            // queues, and the X360 emits every one of those posts as a bare
            // `addi r3, <interface>, <offset>` + `bl BaseEventQueue<T>::AddEvent` -- i.e. the
            // console reaches the queue itself, not a wrapper. The offsets it uses are exactly the
            // seats below:
            //     +3216  ProcessRemoveEvents @0x826164AC  (`addi r3,r10,0xC90`)
            //     +3392  ProcessRemoveEvents @0x826163CC  (`addi r3,r10,0xD40`)
            //     +3856  ProcessValidationEvents @0x825E903C (`addi r29,r5,0xF10`)
            //     +4128  ProcessCollisionEvents @0x825E8F54 (`addi r29,r27,0x1020`)
            //     +4592  ProcessCollisionEvents @0x825E8FB8 (`addi r29,r27,0x11F0`)
            // Reached BY NAME here so those console byte offsets never appear in a body.
            //
            // ⛔ WHY NOT THE DWARF's TYPED MUTATORS at these five seats: some of the console call
            // sites DO NOT WRITE EVERY FIELD of the event they post -- the validate post writes
            // only mbValidate / mVolumeInstanceID / mModelHandle. A typed mutator would have to
            // invent values for the rest, which is the "compensating for a partial reconstruction"
            // shape. The call sites build the event exactly as the console does instead, and say so.
            // Note also that the console itself reaches the QUEUE at these seats -- every one of
            // the five is a bare `addi r3,<interface>,<offset>` + `bl BaseEventQueue<T>::AddEvent`,
            // with no wrapper frame -- so a queue accessor is the literal shape, not a shortcut.
            //
            // ⚠️ ONE HALF OF THAT ARGUMENT WAS RETIRED 2026-08-11 (merge of the two create-drain
            // waves). It used to also claim "the deactivate post writes only mHandlingBodyID". It
            // does not: mfInitialDamageAmount (0.0f) and meDeformationResetType (-1) are
            // LOOP-INVARIANT and the compiler HOISTED their stores out of the drain loop into
            // ProcessRemoveEvents' prologue (`lfs f31, flt_82001CC0` @0x82616118 / `li r11,-1`
            // @0x8261611C, stored to var_C8/var_C4 @0x82616128/0x82616138 -- the same 16-byte
            // stack event var_D0 the loop then fills field 0 of). The console posts a FULLY
            // initialised deactivate event, and the caller now writes all three fields. That makes
            // `DeactivateDeformationModel` above -- the DWARF's own typed mutator, taking exactly
            // those three -- a faithful alternative spelling for that one seat, not an inventing
            // one. It is kept declared and bodied; the drain's queue-accessor spelling is left as
            // committed and boot-verified, and the two must not both be used for the same post.
            CgsModule::EventQueue<RemoveDeformationModelEvent, 20>& GetRemoveDeformationModelQueue()
            {
                return mRemoveDeformationModelQueue;
            }
            CgsModule::EventQueue<DeactivateDeformationModelEvent, 28>& GetDeactivateDeformationModelQueue()
            {
                return mDeactivateDeformationModelQueue;
            }
            CgsModule::EventQueue<BrnPhysics::Vehicle::ValidateRaceCarEvent, 8>& GetValidateDeformationModelEvents()
            {
                return mValidateDeformationModelEventQueue;
            }
            // ⭐ ADDITIVE const overload (2026-08-14, walls wave): the consumer drain
            // DeformationManager::ProcessValidateDeformationModelEvents @0x825DB0E0 reads the
            // queue through a `const DeformationInputInterface*` (`addi r27, r4, 0xF10` -- the
            // same +3856 seat), so it needs the const-qualified read exactly as the add/remove/
            // deactivate queues already have one above.
            const CgsModule::EventQueue<BrnPhysics::Vehicle::ValidateRaceCarEvent, 8>& GetValidateDeformationModelEvents() const
            {
                return mValidateDeformationModelEventQueue;
            }
            CgsModule::EventQueue<SetModelCollisionEvent, 28>& GetSetModelCollisionEvents()
            {
                return mSetModelCollisionEventQueue;
            }
            CgsModule::EventQueue<SetModelCullingGroupEvent, 28>& GetSetModelCullingGroupEvents()
            {
                return mSetModelCullingGroupEventQueue;
            }

            // Drop every queued event + clear the reset-scratches flag (the X360 zeroes each
            // queue's miLength directly at the tail of DeformationManager::ProcessEvents once the
            // queues are drained). Pure length resets -- the inline buffers are untouched.
            void Clear()   // DWARF BrnDeformationInputInterface.h:52
            {
                mAddDeformationModelQueue.Clear();
                mRemoveDeformationModelQueue.Clear();
                mDeactivateDeformationModelQueue.Clear();
                mValidateDeformationModelEventQueue.Clear();
                mSetModelCollisionEventQueue.Clear();
                mSetModelCullingGroupEventQueue.Clear();
                mbResetPlayerScratches = false;
            }

            // DWARF :146 (PS3 body :346); PhysicsModule::HandleGameActions expands it at 0x825A78A4.
            void ResetPlayerScratches() { mbResetPlayerScratches = true; }

            friend class BrnPhysics::PhysicsModule;

        private:
            CgsModule::EventQueue<AddDeformationModelEvent, 20>        mAddDeformationModelQueue;          // X360 +0
            CgsModule::EventQueue<RemoveDeformationModelEvent, 20>     mRemoveDeformationModelQueue;       // X360 +3216
            CgsModule::EventQueue<DeactivateDeformationModelEvent, 28> mDeactivateDeformationModelQueue;   // X360 +3392
            CgsModule::EventQueue<BrnPhysics::Vehicle::ValidateRaceCarEvent, 8> mValidateDeformationModelEventQueue; // X360 +3856
            CgsModule::EventQueue<SetModelCollisionEvent, 28>         mSetModelCollisionEventQueue;        // X360 +4128
            CgsModule::EventQueue<SetModelCullingGroupEvent, 28>      mSetModelCullingGroupEventQueue;     // X360 +4592
            bool mbResetPlayerScratches;                                                                   // X360 +5056

            void LockNativeLayout_()
            {
                CGS_STATIC_ASSERT((sizeof(DeformationInputInterface) == 0x13D0), "ARTIST deformation input extent");
                CGS_STATIC_ASSERT((offsetof(DeformationInputInterface, mRemoveDeformationModelQueue) == 0xC90), "ARTIST remove deformation queue");
                CGS_STATIC_ASSERT((offsetof(DeformationInputInterface, mDeactivateDeformationModelQueue) == 0xD40), "ARTIST deactivate deformation queue");
                CGS_STATIC_ASSERT((offsetof(DeformationInputInterface, mValidateDeformationModelEventQueue) == 0xF10), "ARTIST validate deformation queue");
                CGS_STATIC_ASSERT((offsetof(DeformationInputInterface, mSetModelCollisionEventQueue) == 0x1020), "ARTIST deformation collision queue");
                CGS_STATIC_ASSERT((offsetof(DeformationInputInterface, mSetModelCullingGroupEventQueue) == 0x11F0), "ARTIST deformation culling queue");
                CGS_STATIC_ASSERT((offsetof(DeformationInputInterface, mbResetPlayerScratches) == 0x13C0), "ARTIST scratch-reset flag");
            }
        };
    }
}
