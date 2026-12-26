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
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                               // gpDebugPrint / gxMessageFilterFlags (SetNetworkCarCrashing's trace)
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
            const VehicleDriverInputInterface* lpInputInterface,
            BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
            VehicleOutputInterface* lpVehicleOutputInterface)
    {
        // The locals and their order are DWARF's (BrnVehicleManager.cpp:3841..3877): lpDriverQueue,
        // liId / liSize, lpEvent, then leDriverActiveRaceCarIndex / lpControls, and the two EntityIds
        // built by EntityId::Set (ARTIST inlines its CgsEntityId.h:116 assert at 0x8263CA98 / 0x8263CAC0).
        const VehicleDriverInputInterface::UpdateDriverEventQueue* lpDriverQueue =
            lpInputInterface->GetUpdateDriverQueue();

        s32 liId;
        s32 liSize;
        const CgsModule::Event* lpEvent;
        liId = lpDriverQueue->GetFirstEvent(&lpEvent, &liSize);

        while (liId >= 0)
        {
            if (liId == E_DRIVER_TYPE_NETWORK)
            {
                const BrnNetworkDriverControls* lpControls =
                    static_cast<const BrnNetworkDriverControls*>(lpEvent);
                const EActiveRaceCarIndex leDriverActiveRaceCarIndex =
                    static_cast<EActiveRaceCarIndex>(lpControls->miVehicleID);

                // A record for a car that is no longer a network car ENDS the drain: ARTIST leaves
                // the function from this arm (0x8263CC28 .. 0x8263CC60), asserting first that the
                // car is not the player's (PS3 BrnVehicleManager.cpp:3866 holds the same arm).
                if (maeRaceCarTypes[leDriverActiveRaceCarIndex] != BrnWorld::E_RACE_CAR_TYPE_NETWORK)
                {
                    CGS_ASSERT_AT(maeRaceCarTypes[leDriverActiveRaceCarIndex] != BrnWorld::E_RACE_CAR_TYPE_PLAYER,
                               "maeRaceCarTypes[leDriverActiveRaceCarIndex] != "
                               "BrnWorld::E_RACE_CAR_TYPE_PLAYER", CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3870);
                    return;
                }

                CGS_ASSERT_AT(leDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "leDriverActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3874);
                CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(static_cast<u32>(leDriverActiveRaceCarIndex)),
                           "mUsedRaceCars.IsBitSet( leDriverActiveRaceCarIndex )", CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3875);

                // ARTIST tests mbCrash and mbCrashing as one condition per arm: after the commit arm's
                // mbCrashing test fails (0x8263CA7C), it re-tests mbCrash (0x8263CB04, r10 from
                // 0x8263CA60) before the un-crash arm's mbCrashing test (0x8263CB14), and the first
                // mbCrash test branches straight past that re-test (0x8263CA68 -> 0x8263CB0C).
                if (lpControls->mbCrash && !maRaceCarVehicles[leDriverActiveRaceCarIndex].mbCrashing)
                {
                    // The remote peer says this car is wrecked. Commit it once.
                    CgsSceneManager::EntityId lCrashedIntoEntityID = 0;
                    if (lpControls->meCrasherRaceCarIndex != -1)
                    {
                        lCrashedIntoEntityID.Set(BrnWorld::E_ENTITYTYPE_RACECAR,
                                                 static_cast<u32>(lpControls->meCrasherRaceCarIndex), 0);
                    }

                    CgsSceneManager::EntityId lRaceCarEntityID;
                    lRaceCarEntityID.Set(BrnWorld::E_ENTITYTYPE_RACECAR,
                                         static_cast<u32>(leDriverActiveRaceCarIndex), 0);
                    SetNetworkCarCrashing(
                        lRaceCarEntityID,
                        lCrashedIntoEntityID,
                        0.0f,
                        lpRequestOutputInterface,
                        lpManagerOutputInterface,
                        lpVehicleOutputInterface,
                        lpDeformationInterface);
                }
                else if (!lpControls->mbCrash && maRaceCarVehicles[leDriverActiveRaceCarIndex].mbCrashing)
                {
                    // The remote peer says this car is driving again: snap it onto the record's
                    // pose, drop the deformation model and reset the vehicle physics.
                    maRaceCarVehicles[leDriverActiveRaceCarIndex].mTransform = lpControls->mTransform;   // row by row: 0x8263CB40..0x8263CB64
                    maRaceCarVehicles[leDriverActiveRaceCarIndex].SetLinearVelocity(lpControls->mLinearVelocity);
                    maRaceCarVehicles[leDriverActiveRaceCarIndex].SetAngularVelocity(Vector3(0.0f, 0.0f, 0.0f));
                    maRaceCarVehicles[leDriverActiveRaceCarIndex].SetMass(
                        maRaceCarVehicles[leDriverActiveRaceCarIndex].GetAttribs()->mBaseAttribs.GetMass());

                    // The X360 unity inlines VehicleManager::PhysicallyUncrashRaceCar (DWARF
                    // BrnVehicleManager.cpp:7183; PS3 calls it here with lbResetDeformation = true).
                    PhysicallyUncrashRaceCar(
                        leDriverActiveRaceCarIndex,
                        lpRequestOutputInterface,
                        lpDeformationInterface,
                        lpInputInterface->GetBaseDeformationAmount(leDriverActiveRaceCarIndex),
                        true,
                        static_cast<BrnPhysics::Deformation::DeformationResetType>(
                            lpInputInterface->Ge(leDriverActiveRaceCarIndex)));

                    // VehiclePhysics::Reset() (DWARF VehiclePhysics.cpp:6421): ARTIST inlines it here
                    // (0x8263CBC8..0x8263CBFC: SimpleVehiclePhysics::Reset(0), the frozen flag cleared,
                    // Reset(Vector3(0)), all on the VehiclePhysics base pointer) and keeps no copy. The XDK
                    // keeps this call out of line (D12): 77.3, where the three members written out by hand
                    // scored 91.9, a hand expansion of the helper that the brief refuses.
                    maRaceCarVehicles[leDriverActiveRaceCarIndex].Reset();
                }
            }

            liId = lpDriverQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }

    // =============================================================================================
    // SetNetworkCarCrashing -- ARTIST 0x82633F00, DWARF BrnVehicleManager.cpp:3932 (PS3 line numbers;
    // ARTIST's asserts sit 9 lines later: 3946 / 3947 / 3958 / 3965 / 3966).
    //
    // The remote-crash twin of SetRaceCarCrashing: no suppression gate, no takedown classification
    // and no contact geometry -- the remote peer already decided. The locals and their order are
    // DWARF's; lfNormalStressSquared and the request / deformation interfaces are not read here
    // (PhysicallyCrashRaceCar receives them and does not read them either).
    // =============================================================================================
    void VehicleManager::SetNetworkCarCrashing(
            CgsSceneManager::EntityId lRaceCarEntityID,
            CgsSceneManager::EntityId lCrashedIntoEntityID,
            f32 lfNormalStressSquared,
            BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputInterface* lpVehicleOutputInterface,
            BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
    {
        // Cleared first: ARTIST builds the id as `sldi r27,r24,32` (0x8263442C), with no load of a stack slot
        // or low-half mask in front of SetEntityId. VolumeInstanceId's default constructor leaves the word alone: a
        // clearing constructor in the header cost 40 Director camera functions their inlined constructors (bmcheck
        // 2026-12-10), so the clear is written here.
        CgsSceneManager::VolumeInstanceId lRaceCarVolumeInstanceID(0);

        CGS_ASSERT_STREAM_AT(lRaceCarEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR,
                             "Bad Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lRaceCarEntityID) << "\n",
                             CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3946);
        CGS_ASSERT_STREAM_AT(lRaceCarEntityID.GetEntityIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                             "Bad Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lRaceCarEntityID) << "\n",
                             CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3947);
        EActiveRaceCarIndex leActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(lRaceCarEntityID.GetEntityIndex());

        // A crash for a slot that is not live is dropped outright.
        if (mUsedRaceCars.IsBitSet(static_cast<u32>(leActiveRaceCarIndex)))
        {
            CGS_ASSERT_AT(maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK,
                          "maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK",
                          CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3958);

            // Both ids are remapped through the header-inline lookup (DWARF h:1022).
            CgsSceneManager::EntityId lRemappedRaceCarEntityID = GetGlobalEntityIDFromPhysicsEntityID(lRaceCarEntityID);
            CgsSceneManager::EntityId lRemappedCrashedIntoEntityID = GetGlobalEntityIDFromPhysicsEntityID(lCrashedIntoEntityID);

            CGS_ASSERT_STREAM_AT(lRemappedRaceCarEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR,
                                 "Bad Remapped Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lRemappedRaceCarEntityID) << "\n",
                                 CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3965);
            CGS_ASSERT_STREAM_AT(lRemappedRaceCarEntityID.GetEntityIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                                 "Bad Remapped Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lRemappedRaceCarEntityID) << "\n",
                                 CGS_ARTIST_BRNVEHICLEMANAGER_PROCESSCRASHINGNETWORKCARS_FILE, 3966);
            lRaceCarVolumeInstanceID.SetEntityId(lRemappedRaceCarEntityID);

            // The same (victim, crasher) pair commits once, keyed on the ids as passed in.
            for (s32 liCrash = mUsedRaceCarCrashesList.GetFirstNonZeroBit();
                 liCrash > -1;
                 liCrash = mUsedRaceCarCrashesList.GetNextNonZeroBit(liCrash))
            {
                if (maRaceCarCrashes[liCrash].mRaceCarEntityID == lRaceCarEntityID
                    && maRaceCarCrashes[liCrash].mOtherEntityID == lCrashedIntoEntityID)
                {
                    return;
                }
            }

            // The event and the physics latch run only on the first commit; the slot allocation
            // below is a common tail.
            if (!maRaceCarVehicles[leActiveRaceCarIndex].mbCrashing)
            {
                maRaceCarVehicles[leActiveRaceCarIndex].SetCrashing();
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << " Physically crashing network car " << leActiveRaceCarIndex << "\n";
                }
                bool lbDeformationWasActivated =
                    PhysicallyCrashRaceCar(leActiveRaceCarIndex, lpRequestOutputInterface, lpDeformationInterface);

                // A remote crash has no measured contact geometry: both vectors are the x axis.
                lpManagerOutputInterface->AddRaceCarCrashEvent(
                    lRaceCarVolumeInstanceID,
                    lRemappedCrashedIntoEntityID,
                    rw::math::vpu::GetVector3_XAxis(),
                    rw::math::vpu::GetVector3_XAxis(),
                    maRaceCarVehicles[leActiveRaceCarIndex].GetSpeedOnLastCrashMPH(),
                    /*lbIsPrimaryCrash=*/true,
                    lbDeformationWasActivated,
                    /*lbCarIsAI=*/false,
                    /*lbCarIsNetwork=*/true,
                    BrnGameState::E_TAKEDOWN_NONE);

                BrnGameState::GameStateModuleIO::VehicleCrashedEvent lVehicleCrashedEvent;
                lVehicleCrashedEvent.mCrashedEntityID = lRemappedRaceCarEntityID;
                lVehicleCrashedEvent.mCrashedIntoEntityID = lRemappedCrashedIntoEntityID;
                lVehicleCrashedEvent.mbIsTraffic = false;
                lVehicleCrashedEvent.mfTrafficVehicleMass = 0.0f;
                lVehicleCrashedEvent.meActiveRaceCarIndex = leActiveRaceCarIndex;
                lpVehicleOutputInterface->GetGameEventQueue()->AddGameEvent(lVehicleCrashedEvent);
            }

            // Allocate (or overwrite) a RaceCarCrashData slot: the first clear bit of the allocation
            // bitset, else the occupied slot with the largest time since impact.
            s32 liCrash = mUsedRaceCarCrashesList.GetFirstZeroBit();
            if (liCrash == -1)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "WARNING: Overwriting a RaceCarCrashData class\n";
                }
                f32 lfLongestTimeSinceImpact = 0.0f;
                for (s32 liIndex = mUsedRaceCarCrashesList.GetFirstNonZeroBit();
                     liIndex > -1;
                     liIndex = mUsedRaceCarCrashesList.GetNextNonZeroBit(liIndex))
                {
                    if (maRaceCarCrashes[liIndex].mfTimeSinceImpact > lfLongestTimeSinceImpact)
                    {
                        lfLongestTimeSinceImpact = maRaceCarCrashes[liIndex].mfTimeSinceImpact;
                        liCrash = liIndex;
                    }
                }
            }

            maRaceCarCrashes[liCrash].mfTimeSinceImpact = 0.0f;
            maRaceCarCrashes[liCrash].mOtherEntityID = lCrashedIntoEntityID;
            maRaceCarCrashes[liCrash].mRaceCarEntityID = lRaceCarEntityID;
            mUsedRaceCarCrashesList.SetBit(static_cast<u32>(liCrash));
        }
    }
}
}
