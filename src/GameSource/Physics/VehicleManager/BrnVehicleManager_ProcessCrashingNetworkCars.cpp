// =================================================================================================
// GameSource/Physics/VehicleManager/BrnVehicleManager_ProcessCrashingNetworkCars.cpp
//
// The network crash-state stage of the physics conductor, plus the crash sink it calls.
//
//   VehicleManager::ProcessCrashingNetworkCars -- re-drains the driver-input queue at the end of
//   the step and looks ONLY at the network driver records. Each record carries the remote peer's
//   authoritative crash bit, and this stage reconciles it against the local car:
//       remote says "crashing", local car is not  -> commit the crash (SetNetworkCarCrashing)
//       remote says "not crashing", local car is  -> snap the car back onto the remote pose and
//                                                    un-crash it (deactivate the deformation
//                                                    model, reset the vehicle physics)
//   Nothing happens when the two agree. A record whose car is not a NETWORK car ends the drain.
//
//   VehicleManager::SetNetworkCarCrashing -- the remote-crash twin of SetRaceCarCrashing. It
//   latches the car's physics into the crash state, publishes the crash to the game side, and
//   allocates the RaceCarCrashData slot the scoring/UI layer reads. It is deliberately NOT the
//   local sink: there is no invulnerability/suppression gate, no takedown classification and no
//   contact geometry -- the remote peer already decided, so the crash normal it publishes is the
//   basis x-axis constant rather than a measured contact normal.
//
// DORMANT BY DATA ON A SOLO RUN. Both bodies key off E_DRIVER_TYPE_NETWORK records, and nothing
// produces those without a session, so a single-player case walks the queue and finds nothing.
// They are on the frame path regardless -- the stage runs every step.
// =================================================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. VehicleManager::SetNetworkCarCrashing 0x82633F00): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"                 // maTrafficEntityIDs (the traffic-owned id remap)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h"   // the driver queue + the base-deformation accessors
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"         // E_DRIVER_TYPE + BrnNetworkDriverControls
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"        // AddRaceCarCrashEvent / GetGameEventQueue
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"             // the per-car physics record
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationInputInterface.h" // DeactivateDeformationModel
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                               // BitArray<8> / BitArray<32>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                         // GetFirstEvent / GetNextEvent
#include "GameShared/GameClasses/Core/CgsAssert.h"                                       // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                                               // GetVector3_XAxis
#define CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"
namespace BrnPhysics
{
namespace Vehicle
{
    // The crash-data pool is 32 slots wide and the free-list bitset is the same width.
    static const s32 KI_RACE_CAR_CRASH_DATA_COUNT = 32;
#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"
    // EntityId packing: (index << 10) | (E_ENTITYTYPE_RACECAR << 24). The index field is 14 bits.
    static inline CgsSceneManager::EntityId PackRaceCarEntityId(u32 luEntityIndex)
    {
        CgsSceneManager::EntityId lEntityId = (luEntityIndex << 10) | 0x1000000u;
        return lEntityId;
    }

    // =============================================================================================
    // ProcessCrashingNetworkCars
    // =============================================================================================
    void VehicleManager::ProcessCrashingNetworkCars(
            const VehicleDriverInputInterface* lpDriverInputInterface,
            BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
            VehicleOutputInterface* lpVehicleOutputInterface)
    {
        const VehicleDriverInputInterface::UpdateDriverEventQueue* const lpQueue =
            lpDriverInputInterface->GetUpdateDriverQueue();

        const CgsModule::Event* lpEvent = 0;
        s32 liEventSize = 0;
        s32 liEventType = lpQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (liEventType >= 0)
        {
            const CgsModule::Event* const lpThisEvent = lpEvent;

            if (liEventType == E_DRIVER_TYPE_NETWORK)
            {
                const BrnNetworkDriverControls* const lpControls =
                    static_cast<const BrnNetworkDriverControls*>(lpThisEvent);
                const s32 liDriverActiveRaceCarIndex = lpControls->miVehicleID;

                CGS_ASSERT(maeRaceCarTypes[liDriverActiveRaceCarIndex]
                               != BrnWorld::E_RACE_CAR_TYPE_PLAYER,
                           "maeRaceCarTypes[leDriverActiveRaceCarIndex] != "
                           "BrnWorld::E_RACE_CAR_TYPE_PLAYER");

                // A record for a car that is no longer a network car ENDS the drain -- the console
                // leaves the function here rather than skipping the record.
                if (maeRaceCarTypes[liDriverActiveRaceCarIndex] != BrnWorld::E_RACE_CAR_TYPE_NETWORK)
                {
                    break;
                }

                CGS_ASSERT_AT(liDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "leDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3874);
                CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(static_cast<u32>(liDriverActiveRaceCarIndex)),
                           "mUsedRaceCars.IsBitSet( leDriverActiveRaceCarIndex )", CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3875);

                RaceCarPhysics& lrCar = maRaceCarVehicles[liDriverActiveRaceCarIndex];

                if (lpControls->mbCrash)
                {
                    // The remote peer says this car is wrecked. Commit it once.
                    if (!lrCar.mbCrashing)
                    {
                        CgsSceneManager::EntityId lCrasherEntityId = 0u;
                        if (lpControls->meCrasherRaceCarIndex != -1)
                        {
                            CGS_ASSERT_AT(static_cast<u32>(lpControls->meCrasherRaceCarIndex) < (1u << 14),
                                       "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)", CGS_ARTIST_CGSENTITYID_H_FILE, 116);
                            lCrasherEntityId = PackRaceCarEntityId(
                                static_cast<u32>(lpControls->meCrasherRaceCarIndex));
                        }

                        CGS_ASSERT_AT(static_cast<u32>(liDriverActiveRaceCarIndex) < (1u << 14),
                                   "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)", CGS_ARTIST_CGSENTITYID_H_FILE, 116);
                        SetNetworkCarCrashing(
                            PackRaceCarEntityId(static_cast<u32>(liDriverActiveRaceCarIndex)),
                            lCrasherEntityId,
                            0.0f,
                            lpRequestOutputInterface,
                            lpManagerOutputInterface,
                            lpVehicleOutputInterface,
                            lpDeformationInterface);
                    }
                }
                else if (lrCar.mbCrashing)
                {
                    // The remote peer says this car is driving again: snap it onto the record's
                    // pose, drop the deformation model and reset the vehicle physics.
                    lrCar.SetTransform(lpControls->mTransform);
                    lrCar.SetLinearVelocity(lpControls->mLinearVelocity);
                    const Vector3 lvZero(__vspltisw(0));
                    lrCar.SetAngularVelocity(lvZero);
                    lrCar.SetMass(VecFloat(__vspltw(lrCar.GetAttribs()
                                      ->mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.mV, 0)));

                    const EActiveRaceCarIndex leRaceCarIndex =
                        static_cast<EActiveRaceCarIndex>(liDriverActiveRaceCarIndex);
                    lpDeformationInterface->DeactivateDeformationModel(
                        maRaceCarHandlingBodyIDs[liDriverActiveRaceCarIndex],
                        lpDriverInputInterface->GetBaseDeformationAmount(leRaceCarIndex),
                        static_cast<BrnPhysics::Deformation::DeformationResetType>(
                            lpDriverInputInterface->Ge(leRaceCarIndex)));

                    // Both resets run, base first, with the frozen flag cleared between them.
                    // Explicitly qualified: RaceCarPhysics declares its own no-argument Reset, which
                    // would otherwise hide both velocity overloads.
                    lrCar.SimpleVehiclePhysics::Reset(lvZero);
                    lrCar.SetFrozen(false);
                    lrCar.VehiclePhysics::Reset(lvZero);
                }
            }

            liEventType = lpQueue->GetNextEvent(lpThisEvent, &lpEvent, &liEventSize);
        }
    }

    // =============================================================================================
    // SetNetworkCarCrashing
    //
    // lfCrashTime, the request interface and the deformation interface are passed through by the
    // conductor but are not read on this path -- the remote crash carries no contact geometry and
    // queues no deformation work of its own.
    // =============================================================================================
    void VehicleManager::SetNetworkCarCrashing(
            CgsSceneManager::EntityId lVictimEntityId,
            CgsSceneManager::EntityId lCrasherEntityId,
            f32 lfCrashTime,
            BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputInterface* lpVehicleOutputInterface,
            BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
    {
        (void)lfCrashTime;
        (void)lpRequestOutputInterface;
        (void)lpDeformationInterface;

        CGS_ASSERT(((static_cast<u32>(lVictimEntityId) >> 24) & 0xFF) == 1, "Bad Entity id");

        const s32 liVictimIndex = static_cast<s32>((static_cast<u32>(lVictimEntityId) >> 10) & 0x3FFF);
        CGS_ASSERT(liVictimIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "Bad Entity id");

        // A crash for a slot that is not live is dropped outright.
        if (!mUsedRaceCars.IsBitSet(static_cast<u32>(liVictimIndex)))
        {
            return;
        }

        CGS_ASSERT_AT(maeRaceCarTypes[liVictimIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK,
                   "maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK", CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3958);

        // A traffic-owned id is republished as the traffic slot's GLOBAL entity id; a race-car-owned
        // one passes through unchanged. BOTH ids are remapped, each by its OWN index.
        CgsSceneManager::EntityId lRemappedVictimId = lVictimEntityId;
        if (((static_cast<u32>(lVictimEntityId) >> 24) & 0xFF) == 2)
        {
            lRemappedVictimId = mPhysicalTrafficManager.maTrafficEntityIDs[liVictimIndex];
        }

        CgsSceneManager::EntityId lRemappedCrasherId = lCrasherEntityId;
        if (((static_cast<u32>(lCrasherEntityId) >> 24) & 0xFF) == 2)
        {
            const s32 liCrasherIndex = static_cast<s32>((static_cast<u32>(lCrasherEntityId) >> 10) & 0x3FFF);
            lRemappedCrasherId = mPhysicalTrafficManager.maTrafficEntityIDs[liCrasherIndex];
        }

        CGS_ASSERT(((static_cast<u32>(lRemappedVictimId) >> 24) & 0xFF) == 1, "Bad Remapped Entity id");
        CGS_ASSERT(static_cast<s32>((static_cast<u32>(lRemappedVictimId) >> 10) & 0x3FFF)
                       < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "Bad Remapped Entity id");

        // Already recorded? The same victim/crasher pair is committed once: a repeated network
        // record must not re-fire the event or burn a second crash-data slot.
        for (s32 liUsed = mUsedRaceCarCrashesList.GetFirstNonZeroBit();
             liUsed >= 0;
             liUsed = mUsedRaceCarCrashesList.GetNextNonZeroBit(liUsed))
        {
            if (static_cast<u32>(maRaceCarCrashes[liUsed].mRaceCarEntityID) == static_cast<u32>(lVictimEntityId)
                && static_cast<u32>(maRaceCarCrashes[liUsed].mOtherEntityID) == static_cast<u32>(lCrasherEntityId))
            {
                return;
            }
        }

        RaceCarPhysics& lrVictimRecord = maRaceCarVehicles[liVictimIndex];

        // The event + physics latch run only on the first commit; the slot allocation below is a
        // common tail that runs either way.
        if (!lrVictimRecord.mbCrashing)
        {
            lrVictimRecord.SetCrashing();

            // Re-read after the latch: the setter stores the flag unconditionally, so the taken arm
            // is the one that always runs. Kept as the console spells it, not constant-folded.
            const bool lbCrashingAfterLatch = lrVictimRecord.mbCrashing;
            if (lbCrashingAfterLatch)
            {
                lrVictimRecord.mbDeformationModelIsActive = 1;
                lrVictimRecord.ResetDeformableAABB();
            }

            // Both contact vectors are the basis x-axis constant -- a remote crash has no
            // measured contact geometry to publish.
            // RE-SEATED 2026-09-11: the first seat is the VICTIM and the second is the crasher.
            // The old FLAG here guessed the crasher belonged in the leading seat because the
            // modelled surface had no crasher parameter at all; it has one now.
            // The victim's 64-bit VolumeInstanceId (ARTIST r4), rebuilt from the entity word until the victim id is retyped.
            lpManagerOutputInterface->AddRaceCarCrashEvent(
                CgsSceneManager::VolumeInstanceId(static_cast<u64>(static_cast<u32>(lRemappedVictimId)) << 32),
                lRemappedCrasherId,
                rw::math::vpu::GetVector3_XAxis(),
                rw::math::vpu::GetVector3_XAxis(),
                lrVictimRecord.mvSpeedOnLastCrashMPH_TimeCrashing_CounterSteerSideMag_Spare.mV.x,
                /*lbIsPrimaryCrash=*/true,
                lbCrashingAfterLatch,
                /*lbCarIsAI=*/false,
                /*lbCarIsNetwork=*/true,
                BrnGameState::E_TAKEDOWN_NONE);

            RaceCarCrashIoEventRecord lEventRecord;
            lEventRecord.mVictimEntityId  = lRemappedVictimId;
            lEventRecord.mCrasherEntityId = lRemappedCrasherId;
            lEventRecord.mbFlag           = 0;
            lEventRecord.mfReserved       = 0.0f;
            lEventRecord.muVictimIndex    = static_cast<u32>(liVictimIndex);
            lpVehicleOutputInterface->GetGameEventQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lEventRecord), 63, 32);
        }

        // ---- allocate (or overwrite) a RaceCarCrashData slot ----------------------------------
        // The free slot is the first CLEAR bit of the allocation bitset.
        s32 liSlot = -1;
        for (s32 liScan = 0; liScan < KI_RACE_CAR_CRASH_DATA_COUNT; ++liScan)
        {
            if (!mUsedRaceCarCrashesList.IsBitSet(static_cast<u32>(liScan)))
            {
                liSlot = liScan;
                break;
            }
        }
        if (liSlot < 0)
        {
            // Pool full: reuse the OLDEST occupied slot -- the largest mfTimeSinceImpact, the timer
            // UpdateCrashes ages every frame. Only occupied slots are candidates.
            f32 lfOldestTime = 0.0f;
            for (s32 liUsed = mUsedRaceCarCrashesList.GetFirstNonZeroBit();
                 liUsed >= 0;
                 liUsed = mUsedRaceCarCrashesList.GetNextNonZeroBit(liUsed))
            {
                if (maRaceCarCrashes[liUsed].mfTimeSinceImpact > lfOldestTime)
                {
                    lfOldestTime = maRaceCarCrashes[liUsed].mfTimeSinceImpact;
                    liSlot = liUsed;
                }
            }
            // FLAG: the console carries the -1 sentinel straight into the stores below, so a full
            // pool whose every timer is still exactly zero indexes one slot short of the array.
            // Clamped here rather than reproduced -- the write is out of bounds, not merely odd.
            if (liSlot < 0)
            {
                liSlot = 0;
            }
        }

        maRaceCarCrashes[liSlot].mfTimeSinceImpact = 0.0f;
        maRaceCarCrashes[liSlot].mOtherEntityID   = lCrasherEntityId;
        maRaceCarCrashes[liSlot].mRaceCarEntityID  = lVictimEntityId;
        mUsedRaceCarCrashesList.SetBit(static_cast<u32>(liSlot));
    }
}
}
