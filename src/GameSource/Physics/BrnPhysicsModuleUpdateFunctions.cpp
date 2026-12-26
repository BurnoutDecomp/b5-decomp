// ============================================================================
// GameSource/Physics/BrnPhysicsModuleUpdateFunctions.cpp
//
// BrnPhysics::PhysicsModule -- the per-frame Update helper functions' home TU
// (the console path baked into this TU's asserts is
// "...\gamesource\unity\../Physics/BrnPhysicsModuleUpdateFunctions.cpp").
// The dossier keys this function to BrnPhysicsModule.cpp; the baked :915 path
// above is the byte-grounded correction.
//
// This slice: FixUpVehicleContacts @ 0x825A6010 (1067 insns) -- the big-five
// opener of the PhysicsModule::Update subtree. Reconstructed from the
// BURNOUT_X360_ARTIST.XEX asm; the PS3 DecFIGS out-of-line build (@0x699058)
// corroborates the structure call-for-call (it keeps GetPhysicsEntityIDFrom-
// GlobalEntityID and the queue GetEvent out-of-line where the X360 inlines /
// out-of-lines differently).
//
// PhysicsModule::Update @0x825B0640 (1,999 insns)
// is bodied below: this TU is the per-frame physics conductor.
// ============================================================================

#include "GameSource/Physics/BrnPhysicsModule.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                 // CGS_ASSERT_AT
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                // CgsSceneManager::EntityId
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h" // PotentialContact (muVolumeInstanceIdA/B)
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"  // the three custom-queue accessors
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"            // VehicleManager::GetPhysicsEntityIDFromGlobalEntityID
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"    // DeformationManager::FixUpVehicleContact[ByInterpolation]

#include "GameSource/Physics/BrnPhysicsModuleIO.h"                          // PhysicsModuleIO::{InputBuffer,OutputBuffer}
#include "GameSource/Physics/VehicleManager/BrnVehicleManagerIO.h"          // Vehicle::VehicleManagerOutputBuffer
// (Props::PropRaceCarContactBuffer arrives complete through BrnPhysicsModule.h ->
//  BrnPropManager.h, its DWARF home -- defined there 2026-08-09.)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"    // CgsPhysics::PhysicsSimulationIO::{InputBuffer,OutputBuffer}
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"                 // CgsModule::IOBufferStack (CreateIOBuffer/DestroyIOBuffer)
#ifndef CGS_ARTIST_CGSMODULEUTILS_FILE
#define CGS_ARTIST_CGSMODULEUTILS_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h"   // ARTIST 0x82072B10
#endif
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"                   // CgsModule::Lock/UnlockBuffersForIO
#include "GameShared/GameClasses/Memory/CgsIOStackLinearMalloc.h"           // CgsMemory::IOStackLinearMalloc<1048576>
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h" // CgsCollision::CollisionGenerator
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // CgsDev::PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // gpDebugPrint / gxMessageFilterFlags (the [pausebit] witnesses + the prop-diag trace)
// ARTIST's baked __FILE__ for this TU (0x8208D048): the unity path of BrnPhysicsModuleUpdateFunctions.cpp.
#define KAC_PHYSICS_UPDATE_FUNCTIONS_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/BrnPhysicsModuleUpdateFunctions.cpp"
#define CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/BrnPhysicsModuleUpdateFunctions.cpp"
namespace BrnPhysics
{


    // ==========================================================================================
    // FixUpVehicleContacts @ 0x825A6010
    //
    // Deform-fix every vehicle-vs-vehicle potential contact this frame:
    //   1) the racecar-vs-traffic queue ([8]): assert the (RACECAR, TRAFFIC_VEHICLE) owner pair,
    //      rewrite the traffic B id GLOBAL->PHYSICAL, then FixUpVehicleContactByInterpolation;
    //   2) the racecar-vs-racecar queue ([7]): assert (RACECAR, RACECAR), no rewrite,
    //      FixUpVehicleContactByInterpolation;
    //   3) the scene-manager contact queue ([0]): FILTER (no assert) for (TRAFFIC, TRAFFIC)
    //      pairs, rewrite BOTH ids GLOBAL->PHYSICAL, then FixUpVehicleContact.
    // ==========================================================================================
    void PhysicsModule::FixUpVehicleContacts(
        PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface)
    {
        CGS_ASSERT_AT(lpPotentialContactsInterface != 0, "lpPotentialContactsInterface != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 915);

        s32 liContact;

        PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarTrafficQueue;
        PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarRaceCarQueue;
        PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpSceneManagerContacts;

        lpRaceCarTrafficQueue = &lpPotentialContactsInterface->GetRaceCarWithTrafficQueue();
        for (liContact = 0; liContact < lpRaceCarTrafficQueue->GetLength(); ++liContact)
        {
            CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact = lpRaceCarTrafficQueue->GetEvent(liContact);

            CgsSceneManager::VolumeInstanceId lRaceCarVolInstId;
            CgsSceneManager::VolumeInstanceId lTrafficVolInstId;
            CgsSceneManager::EntityId lTrafficGlobalId;
            CgsSceneManager::EntityId lTrafficPhysicsId;

            lRaceCarVolInstId = lPotentialContact.muVolumeInstanceIdA;
            lTrafficVolInstId = lPotentialContact.muVolumeInstanceIdB;

            CGS_ASSERT_AT(lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                "lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 947);

            lTrafficGlobalId = lTrafficVolInstId.GetEntityId();
            lTrafficPhysicsId = mVehicleManager.GetPhysicsEntityIDFromGlobalEntityID(lTrafficGlobalId);
            lTrafficVolInstId.SetEntityId(lTrafficPhysicsId);

            mDeformationManager.FixUpVehicleContactByInterpolation(lPotentialContact, lRaceCarVolInstId, lTrafficVolInstId);
        }

        lpRaceCarRaceCarQueue = &lpPotentialContactsInterface->GetRaceCarWithRaceCarQueue();
        for (liContact = 0; liContact < lpRaceCarRaceCarQueue->GetLength(); ++liContact)
        {
            CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact = lpRaceCarRaceCarQueue->GetEvent(liContact);

            CGS_ASSERT_AT(lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR,
                "lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 975);

            mDeformationManager.FixUpVehicleContactByInterpolation(lPotentialContact, lPotentialContact.muVolumeInstanceIdA, lPotentialContact.muVolumeInstanceIdB);
        }

        lpSceneManagerContacts = &lpPotentialContactsInterface->GetSceneManagerContactQueue();
        for (liContact = 0; liContact < lpSceneManagerContacts->GetLength(); ++liContact)
        {
            CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact = lpSceneManagerContacts->GetEvent(liContact);

            CgsSceneManager::VolumeInstanceId lVolInstIdA;
            CgsSceneManager::VolumeInstanceId lVolInstIdB;

            lVolInstIdA = lPotentialContact.muVolumeInstanceIdA;
            lVolInstIdB = lPotentialContact.muVolumeInstanceIdB;

            if (lVolInstIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && lVolInstIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
            {
                CgsSceneManager::EntityId lTrafficAGlobalId;
                CgsSceneManager::EntityId lTrafficAPhysicsId;

                CgsSceneManager::EntityId lTrafficBGlobalId;
                CgsSceneManager::EntityId lTrafficBPhysicsId;

                lTrafficAGlobalId = lVolInstIdA.GetEntityId();
                lTrafficBGlobalId = lVolInstIdB.GetEntityId();

                lTrafficAPhysicsId = mVehicleManager.GetPhysicsEntityIDFromGlobalEntityID(lTrafficAGlobalId);
                lTrafficBPhysicsId = mVehicleManager.GetPhysicsEntityIDFromGlobalEntityID(lTrafficBGlobalId);

                lVolInstIdA.SetEntityId(lTrafficAPhysicsId);
                lVolInstIdB.SetEntityId(lTrafficBPhysicsId);

                mDeformationManager.FixUpVehicleContact(lPotentialContact, lVolInstIdA, lVolInstIdB);
            }
        }
    }

    // ==========================================================================================
    // PhysicsModule::Update @ 0x825B0640  (1,999 insns) -- THE CONDUCTOR.       2026-08-09
    //
    // Reconstructed from the BURNOUT_X360_ARTIST.XEX asm (every bl decoded from the image
    // bytes; the accessor identities were re-derived from each callee's own return-offset
    // `addi`, NOT from the truncated export names) with the PS3 DecFIGS out-of-line build
    // @0x69FD28 corroborating the call sequence and every callee signature by mangled name.
    //
    // Structure (console order, kept 1:1):
    //   * four argument asserts (:244..:247)
    //   * mContactData.Clear() (ten inlined miLength stores) + VehicleManager::CheckState
    //   * five CreateIOBuffer legs (sim in/out, VehManager, PotentialContacts,
    //     PropRaceCarContacts), lock + SetConstQueue, the two timer products,
    //     HandleGameActions, the camera latch
    //   * the NON-CATCHUP block ((lUpdateSet & 1) == 0): contact generation start/end,
    //     traction line tests, prop generation, racecar-world validation, traffic ordering,
    //     FixUpVehicleContacts, crash prediction, the super-slow-motion latch, UpdateDrivers,
    //     ProcessWheelContacts (empty as shipped), UpdateVehiclePhysics, UpdateVehicleEffects,
    //     part/prop generation end, the request bridge, SetTimeStep, sensor displacements,
    //     BridgeContactsToSimulation, ClearSnappedNetworkCarContacts, DeformationManager::
    //     Update, BridgeUpdatedVehiclesToSimulation, THE SIM STEP (mSimulationModule.Update),
    //     the three NaN-validation sweeps over the sim's spy queues, sim-input recreate,
    //     ReadUpdatedBodies, UpdateVehiclePhysicsPostSimulation, deformation post-physics +
    //     OutputData + ProcessDeformationStates, ProcessCrashingNetworkCars
    //   * the shared tail: WriteOutVehicleStats, ProcessResetEvents, prop read-back (catchup
    //     path skips it), BridgeVehicleManagerToSimulation_PostPhysics, ProcessInput (catchup)
    //     or the contact-spy leg (BridgeSimulationToOutput + ProcessContactSpies +
    //     UpdateFatalCrashFlags), BridgeVehicleManagerToOutput, DestroyIOBuffer x5.
    //
    // CATCHUP (lUpdateSet & 1): the console's network-catchup fast path -- locks the sim
    // output READ up front, skips the whole generation/step block, and calls the sim's
    // ProcessInput instead of the spy leg at the tail. Reconstructed as shipped even though
    // nothing sets the bit on PC yet.
    //
    // The streamed dev asserts (gpcMessageBuffer + StrStream hex ids) are LOWERED to
    // plain CGS_ASSERT with the console's message prefix -- the committed physics-TU
    // convention (see BrnPhysicsModuleBridgeFunctions.cpp:371).
    //
    // HONEST-CLOSURE NOTE: several callees below stood as LOUD one-shot inert gates when
    // this banner was written; no such gate is left in the tree. The CALL SEQUENCE here is
    // complete and faithful either way -- no call is dropped, no order changed.
    // ==========================================================================================
    void PhysicsModule::Update( CgsModule::IOBufferStack* lpInputBufferStack,
                                CgsModule::IOBufferStack* lpOutputBufferStack,
                                const PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
                                PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
                                BrnUpdateSet lUpdateSet )
    {
        bool lbSimPaused = (lUpdateSet & 1) != 0;

        CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 244);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 245);
        CGS_ASSERT_AT(lpPhysicsModuleInputBuffer != 0, "lpPhysicsModuleInputBuffer != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 246);
        CGS_ASSERT_AT(lpPhysicsModuleOutputBuffer != 0, "lpPhysicsModuleOutputBuffer != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 247);

        // ARTIST 0x825B0724..0x825B079C: every contact and run list starts the update empty.
        mContactData.Clear();

        mVehicleManager.CheckState();

        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer = 0;
        CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimModuleOutputBuffer = 0;
        Vehicle::VehicleManagerOutputBuffer* lpVehManagerOutputBuffer = 0;
        PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface = 0;
        Props::PropRaceCarContactBuffer* lpPropRaceCarContactBuffer = 0;
        CgsMemory::IOStackLinearMalloc<1048576>* lpPropPrimitiveMalloc;
        CgsMemory::IOStackLinearMalloc<1048576>* lpVehiclePrimitiveMalloc;

        lpInputBufferStack->CreateIOBuffer(&lpSimModuleInputBuffer, "Simulation");
        lpOutputBufferStack->CreateIOBuffer(&lpSimModuleOutputBuffer, "Simulation");
        lpOutputBufferStack->CreateIOBuffer(&lpVehManagerOutputBuffer, "VehManager");
        lpOutputBufferStack->CreateIOBuffer(&lpPotentialContactsInterface, "PotentialContacts");
        lpOutputBufferStack->CreateIOBuffer(&lpPropRaceCarContactBuffer, "PropRaceCarContacts");

        const CgsPhysics::PhysicsSimulationIO::OutputBuffer* const_lpSimModuleOutputBuffer = lpSimModuleOutputBuffer;

        lpPhysicsModuleInputBuffer->LockForRead();
        lpPhysicsModuleOutputBuffer->LockForWrite();

        lpPotentialContactsInterface->LockForWrite();
        lpPotentialContactsInterface->SetConstQueue(lpPhysicsModuleInputBuffer->GetPotentialContactQueue());
        lpPotentialContactsInterface->UnlockForWrite();

        const CgsSystem::TimerStatus& lTimerStatus = *lpPhysicsModuleInputBuffer->GetTimerInterface()->GetSimTimerStatus();

        f32 lfSimTimerTimeStep = lTimerStatus.GetCurrentTimeStep();
        f32 lfGameTimerTimeStep = lpPhysicsModuleInputBuffer->GetTimerInterface()->GetGameTimerStatus()->GetCurrentTimeStep();

        HandleGameActions(lpPhysicsModuleInputBuffer->GetGameActionQueue(), lpPhysicsModuleOutputBuffer);

        Matrix44Affine lCameraMatrix = lpPhysicsModuleInputBuffer->GetCameraInput()->GetTransform();
        mVehicleManager.UpdateCameraMatrix(&lCameraMatrix);

        lpVehManagerOutputBuffer->LockForWrite();

        if (!lbSimPaused)
        {
            mVehicleManager.CheckState();

            lpPotentialContactsInterface->LockForWrite();

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateContactGenAsyncPM);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateDoVehicleContactGenStartPM);

            mDeformationManager.VerifyPartIndices();

            lpInputBufferStack->CreateIOBuffer(&lpVehiclePrimitiveMalloc, "Vehicle prim alloc");
            lpVehiclePrimitiveMalloc->Prepare();
            lpVehiclePrimitiveMalloc->GetMalloc()->SetAlignment(16);

            mVehicleManager.StartVehicleContactGeneration(
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface()->GetTriangleCacheInterface(),
                lpPhysicsModuleInputBuffer->GetOverlapPairsQueue(),
                lfSimTimerTimeStep,
                &mDeformationManager,
                lpInputBufferStack,
                lpVehiclePrimitiveMalloc->GetMalloc(),
                lpPotentialContactsInterface);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateDoVehicleContactGenStartPM);

            mVehicleManager.StartVehicleTractionLineTests(
                lpInputBufferStack,
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface(),
                &mDeformationManager,
                lfSimTimerTimeStep);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateDoPartContactGenStartPM);
            mVehicleManager.StartPartContactGeneration(
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface()->GetTriangleCacheInterface(),
                lfSimTimerTimeStep,
                &mDeformationManager,
                lpInputBufferStack,
                lpPotentialContactsInterface,
                lpVehiclePrimitiveMalloc->GetMalloc());

            mDeformationManager.VerifyPartIndices();

            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateDoPartContactGenStartPM);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateDoPropContactGenStartPM);

            CgsSceneManager::CgsCollision::CollisionGenerator* lpPropContactGenerator;
            lpInputBufferStack->CreateIOBuffer(&lpPropContactGenerator, "Prop-world contact generator");
            lpInputBufferStack->CreateIOBuffer(&lpPropPrimitiveMalloc, "Prop linear alloc");
            lpPropPrimitiveMalloc->Prepare();
            lpPropPrimitiveMalloc->GetMalloc()->SetAlignment(16);

            mPropManager.BeginPropWorldContactGeneration(
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface()->GetTriangleCacheInterface(),
                lpPropContactGenerator,
                lpPropPrimitiveMalloc->GetMalloc(),
                lfSimTimerTimeStep);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateDoPropContactGenStartPM);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateDoVehicleContactGenEndPM);
            mVehicleManager.EndVehicleContactGeneration(
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface()->GetTriangleCacheInterface(),
                lpPhysicsModuleInputBuffer->GetOverlapPairsQueue(),
                lfSimTimerTimeStep,
                &mDeformationManager,
                lpInputBufferStack,
                lpVehiclePrimitiveMalloc->GetMalloc(),
                lpPotentialContactsInterface);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateDoVehicleContactGenEndPM);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateValidateRaceCarWorldContactPM);
            mVehicleManager.DoRaceCarWorldContactValidation(
                lpPotentialContactsInterface,
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface()->GetTriangleCacheInterface(),
                lfSimTimerTimeStep,
                &mDeformationManager);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateValidateRaceCarWorldContactPM);

            mVehicleManager.DoTrafficWorldContactOrdering(lpPotentialContactsInterface);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateFixUpVehContactsPM);
            FixUpVehicleContacts(lpPotentialContactsInterface);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateFixUpVehContactsPM);

            lpPotentialContactsInterface->UnlockForWrite();
            lpPotentialContactsInterface->LockForRead();

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateCrashPredictionPM);
            mVehicleManager.DoCrashPrediction(
                lpInputBufferStack,
                lpOutputBufferStack,
                lfSimTimerTimeStep,
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface(),
                lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface(),
                &mDeformationInput,
                lpPotentialContactsInterface);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateCrashPredictionPM);

            mVehicleManager.CheckState();

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateVehiclePhysicsPM);

            Vehicle::RaceCarPhysics* lpPlayerCarPhysics = mVehicleManager.GetRaceCarPhysics(mVehicleManager.GetRigidBodyId(0));

            if (lpPlayerCarPhysics != 0 && lpPlayerCarPhysics->HasCrashedThisFrame() && !mVehicleManager.GetForceNoSlowMo())
            {
                miFramesToForceSuperSlowMotion = 3;
            }

            if (miFramesToForceSuperSlowMotion > 0)
            {
                --miFramesToForceSuperSlowMotion;
                lfSimTimerTimeStep *= 0.001f /* 0x82013F90 */;
            }

            mVehicleManager.ResetForceNoSlowMo();

            mVehicleManager.UpdateDrivers(
                lfSimTimerTimeStep,
                reinterpret_cast<const Vehicle::VehicleDriverInputInterface*>(lpPhysicsModuleInputBuffer->GetVehicleDriverInterface()),
                lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface(),
                &mDeformationInput,
                lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface());

            mVehicleManager.ProcessWheelContacts(lfSimTimerTimeStep, lpPotentialContactsInterface);

            mVehicleManager.CheckState();

            mVehicleManager.UpdateVehiclePhysics(
                lpInputBufferStack,
                lpOutputBufferStack,
                lUpdateSet,
                lTimerStatus.GetTime(),
                lfSimTimerTimeStep,
                lfGameTimerTimeStep,
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface(),
                lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface(),
                &mDeformationInput,
                mbIsOnlineGameMode,
                mWorldEntityId);

            mVehicleManager.CheckState();

            mVehicleManager.UpdateVehicleEffects(
                reinterpret_cast<const Vehicle::VehicleEffectsInputInterface*>(lpPhysicsModuleInputBuffer->GetVehicleEffectsInputInterface()));

            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateVehiclePhysicsPM);

            lpVehManagerOutputBuffer->UnlockForWrite();

            lpPotentialContactsInterface->UnlockForRead();
            lpPotentialContactsInterface->LockForWrite();

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateDoPartContactGenEndPM);
            mVehicleManager.EndPartContactGeneration(
                lfSimTimerTimeStep,
                &mDeformationManager,
                lpInputBufferStack,
                lpPotentialContactsInterface);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateDoPartContactGenEndPM);

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateDoPropContactGenEndPM);
            mPropManager.EndPropWorldContactGeneration(lpPotentialContactsInterface, lpPropContactGenerator, mWorldEntityId);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateDoPropContactGenEndPM);

            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateContactGenAsyncPM);

            lpInputBufferStack->DestroyIOBuffer(&lpPropPrimitiveMalloc);
            lpInputBufferStack->DestroyIOBuffer(&lpPropContactGenerator);
            mVehicleManager.FreeAllocations(lpInputBufferStack);
            lpInputBufferStack->DestroyIOBuffer(&lpVehiclePrimitiveMalloc);

            lpPotentialContactsInterface->UnlockForWrite();
            lpPotentialContactsInterface->LockForRead();

            {
                CgsModule::LockBuffersForIO(lpSimModuleInputBuffer);
                CgsModule::LockBuffersForIO(lpPropRaceCarContactBuffer);

                const Vehicle::VehicleManagerOutputBuffer* lpConstVehManagerOutputBuffer = lpVehManagerOutputBuffer;

                lpVehManagerOutputBuffer->LockForRead();
                BridgeVehicleManagerRequestsToSimulation(lpSimModuleInputBuffer, lpConstVehManagerOutputBuffer->GetVehicleOutputRequestInterface());
                lpVehManagerOutputBuffer->UnlockForRead();

                lpSimModuleInputBuffer->SetTimeStep(lfSimTimerTimeStep);

                mDeformationManager.VerifyPartIndices();

                CgsDev::PerfMonCpu::StartMonitor(miDeformationManagerPM);
                mDeformationManager.UpdateSensorDisplacements(lfSimTimerTimeStep);
                CgsDev::PerfMonCpu::StopMonitor(miDeformationManagerPM);

                mDeformationManager.VerifyPartIndices();

                CgsDev::PerfMonCpu::StartMonitor(miPhysicsBridgeContactsPM);
                BridgeContactsToSimulation(
                    lpSimModuleInputBuffer,
                    lpPhysicsModuleInputBuffer,
                    lpPotentialContactsInterface,
                    lpPropRaceCarContactBuffer);
                CgsDev::PerfMonCpu::StopMonitor(miPhysicsBridgeContactsPM);

                mVehicleManager.ClearSnappedNetworkCarContacts(&mDeformationManager);

                CgsModule::UnlockBuffersForIO(lpPropRaceCarContactBuffer);
                CgsModule::UnlockBuffersForIO(lpSimModuleInputBuffer);
                lpPotentialContactsInterface->UnlockForRead();
            }

            mVehicleManager.CheckState();

            lpSimModuleInputBuffer->LockForWrite();
            lpSimModuleOutputBuffer->LockForWrite();
            lpPotentialContactsInterface->LockForRead();
            CgsDev::PerfMonCpu::StartMonitor(miDeformationManagerPM);
            mDeformationManager.Update(
                lpSimModuleInputBuffer,
                lpSimModuleOutputBuffer,
                lpPhysicsModuleInputBuffer,
                lpPhysicsModuleOutputBuffer,
                lpPotentialContactsInterface,
                lfSimTimerTimeStep,
                meCurrentGameMode);
            CgsDev::PerfMonCpu::StopMonitor(miDeformationManagerPM);
            lpPotentialContactsInterface->UnlockForRead();
            lpSimModuleOutputBuffer->UnlockForWrite();

            BridgeUpdatedVehiclesToSimulation(lpSimModuleInputBuffer, lpPhysicsModuleInputBuffer);
            lpSimModuleInputBuffer->UnlockForWrite();

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateSimulationPM);
            mSimulationModule.Update(
                lpInputBufferStack,
                lpOutputBufferStack,
                lpSimModuleInputBuffer,
                lpSimModuleOutputBuffer);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateSimulationPM);

            {
                lpSimModuleOutputBuffer->LockForWrite();

                s32 i;
                CgsPhysics::PhysicsSimulationIO::OutputBuffer::OutContactSpyQueue* lpContactSpyQueue = lpSimModuleOutputBuffer->GetContactSpyQueue();

                for (i = 0; i < lpContactSpyQueue->GetLength(); ++i)
                {
                    CgsPhysics::PhysicsSimulationIO::OutContactSpy lEvent = lpContactSpyQueue->GetEvent(i);

                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mNormal),
                    CgsDev::E_PRINTMODE_HEX << "Contact normal IDA: 0x" << lEvent.mIDA << " IDB: 0x" << lEvent.mIDB << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 632);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mPointOnA),
                    CgsDev::E_PRINTMODE_HEX << "Contact point on A IDA: 0x" << lEvent.mIDA << " IDB: 0x" << lEvent.mIDB << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 633);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mPointOnB),
                    CgsDev::E_PRINTMODE_HEX << "Contact point on B IDA: 0x" << lEvent.mIDA << " IDB: 0x" << lEvent.mIDB << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 634);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mFrictionStress),
                    CgsDev::E_PRINTMODE_HEX << "Contact friction IDA: 0x" << lEvent.mIDA << " IDB: 0x" << lEvent.mIDB << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 635);
                }

                CgsPhysics::PhysicsSimulationIO::OutputBuffer::OutDriveSpyQueue* lpDriveSpyQueue = lpSimModuleOutputBuffer->GetDriveSpyQueue();

                for (i = 0; i < lpDriveSpyQueue->GetLength(); ++i)
                {
                    CgsPhysics::PhysicsSimulationIO::OutDriveSpy lEvent = lpDriveSpyQueue->GetEvent(i);

                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mAngularDistanceToKey),
                    CgsDev::E_PRINTMODE_HEX << "Drive ang dist to key IDA: 0x" << lEvent.mID << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 644);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mAngularStress),
                    CgsDev::E_PRINTMODE_HEX << "Drive ang stress IDA: 0x" << lEvent.mID << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 645);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mLinearStress),
                    CgsDev::E_PRINTMODE_HEX << "Drive lin stress IDA: 0x" << lEvent.mID << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 646);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mLinearDistanceToKey),
                    CgsDev::E_PRINTMODE_HEX << "Drive lin dist to key IDA: 0x" << lEvent.mID << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 647);
                }

                CgsPhysics::PhysicsSimulationIO::OutputBuffer::OutJointSpyQueue* lpJointSpyQueue = lpSimModuleOutputBuffer->GetJointSpyQueue();

                for (i = 0; i < lpJointSpyQueue->GetLength(); ++i)
                {
                    CgsPhysics::PhysicsSimulationIO::OutJointSpy lEvent = lpJointSpyQueue->GetEvent(i);

                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mAngularStress),
                    CgsDev::E_PRINTMODE_HEX << "Joint ang stress IDA: 0x" << lEvent.mID << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 657);
                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lEvent.mLinearStress),
                    CgsDev::E_PRINTMODE_HEX << "Joint lin stress IDA: 0x" << lEvent.mID << "\n", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 658);
                }

                lpSimModuleOutputBuffer->UnlockForWrite();
            }

            lpInputBufferStack->DestroyIOBuffer(&lpSimModuleInputBuffer);
            lpInputBufferStack->CreateIOBuffer(&lpSimModuleInputBuffer, "Simulation");

            lpSimModuleOutputBuffer->LockForRead();
            lpVehManagerOutputBuffer->LockForWrite();

            mVehicleManager.CheckState();

            CgsDev::PerfMonCpu::StartMonitor(miPhysicsUpdateReadUpdatedBodiesPM);
            mVehicleManager.ReadUpdatedBodies(const_lpSimModuleOutputBuffer->GetUpdateRigidBodyQueue(), lfSimTimerTimeStep);
            CgsDev::PerfMonCpu::StopMonitor(miPhysicsUpdateReadUpdatedBodiesPM);

            mDeformationManager.VerifyPartIndices();

            mVehicleManager.UpdateVehiclePhysicsPostSimulation(
                lpPhysicsModuleInputBuffer->GetVehicleInputInterface(),
                lpSimModuleOutputBuffer,
                lfSimTimerTimeStep,
                reinterpret_cast<BrnGameState::GameStateModuleIO::GameEventQueue*>(
                    lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface()->GetGameEventQueue()));

            mVehicleManager.CheckState();

            CgsDev::PerfMonCpu::StartMonitor(miDeformationManagerPM);
            mDeformationManager.UpdatePostPhysics(
                lpSimModuleOutputBuffer,
                lpPhysicsModuleOutputBuffer,
                &mContactData,
                lpInputBufferStack,
                lpPotentialContactsInterface);
            CgsDev::PerfMonCpu::StopMonitor(miDeformationManagerPM);

            mDeformationManager.VerifyPartIndices();

            mDeformationManager.VerifyPartIndices();

            mDeformationManager.OutputData(
                lpPhysicsModuleOutputBuffer->GetDeformationOutputInterfaceForEntityModules(),
                lpPhysicsModuleOutputBuffer->GetDeformationOutputInterface());

            mDeformationManager.VerifyPartIndices();

            mVehicleManager.ProcessDeformationStates(lpPhysicsModuleOutputBuffer->GetDeformationOutputInterface());

            mDeformationManager.VerifyPartIndices();

            mVehicleManager.ProcessCrashingNetworkCars(
                reinterpret_cast<const Vehicle::VehicleDriverInputInterface*>(lpPhysicsModuleInputBuffer->GetVehicleDriverInterface()),
                lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface(),
                &mDeformationInput,
                lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface());

            mVehicleManager.CheckState();
        }
        else
        {
            lpSimModuleOutputBuffer->LockForRead();
        }

        mVehicleManager.WriteOutVehicleStats(lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface());

        mVehicleManager.ProcessResetEvents(
            lpPhysicsModuleInputBuffer->GetVehicleInputInterface(),
            lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
            lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface(),
            &mDeformationInput);

        mVehicleManager.CheckState();

        lpVehManagerOutputBuffer->UnlockForWrite();

        CgsModule::LockBuffersForIO(lpSimModuleInputBuffer);

        if (!lbSimPaused)
        {
            CgsDev::PerfMonCpu::StartMonitor(miPropManagerPM);
            mPropManager.ReadUpdatedBodies(
                const_lpSimModuleOutputBuffer->GetUpdateRigidBodyQueue(),
                reinterpret_cast<CgsSceneManager::SceneManagerIO::InSceneUpdateInterface*>(lpPhysicsModuleOutputBuffer->GetSceneInputInterface()),
                lpSimModuleInputBuffer,
                lfSimTimerTimeStep);

            mPropManager.OutputUpdatedProps(lpPhysicsModuleOutputBuffer);

            CgsDev::PerfMonCpu::StopMonitor(miPropManagerPM);
        }

        CgsDev::PerfMonCpu::StartMonitor(miDeformationMaintenancePM);
        mVehicleManager.CheckState();
        CgsDev::PerfMonCpu::StopMonitor(miDeformationMaintenancePM);

        lpSimModuleOutputBuffer->UnlockForRead();

        lpPhysicsModuleOutputBuffer->UnlockForWrite();

        mVehicleManager.CheckState();

        lpVehManagerOutputBuffer->LockForRead();
        BridgeVehicleManagerToSimulation_PostPhysics(lpSimModuleInputBuffer, lpVehManagerOutputBuffer);
        lpVehManagerOutputBuffer->UnlockForRead();
        CgsModule::UnlockBuffersForIO(lpSimModuleInputBuffer);

        mSimulationModule.ProcessInput(lpSimModuleInputBuffer);

        if (!lbSimPaused)
        {
            lpSimModuleInputBuffer->LockForRead();

            mVehicleManager.CheckState();

            mVehicleManager.ReadUpdatedBodyProperties(lpSimModuleInputBuffer->GetChangeRigidBodyInertiaQueue());

            mVehicleManager.CheckState();

            lpSimModuleInputBuffer->UnlockForRead();
            lpPhysicsModuleInputBuffer->UnlockForRead();

            CgsDev::PerfMonCpu::StartMonitor(miContactSpyListGenerationPM);

            CgsModule::LockBuffersForIO(lpPhysicsModuleOutputBuffer, lpPhysicsModuleInputBuffer, lpSimModuleOutputBuffer);
            lpPotentialContactsInterface->LockForRead();
            lpPropRaceCarContactBuffer->LockForRead();
            BridgeSimulationToOutput(
                lpPhysicsModuleOutputBuffer,
                lpPotentialContactsInterface,
                lpPropRaceCarContactBuffer,
                lpSimModuleOutputBuffer,
                lfSimTimerTimeStep);
            lpPropRaceCarContactBuffer->UnlockForRead();
            lpPotentialContactsInterface->UnlockForRead();
            CgsModule::UnlockBuffersForIO(lpPhysicsModuleOutputBuffer, lpPhysicsModuleInputBuffer, lpSimModuleOutputBuffer);

            lpVehManagerOutputBuffer->LockForWrite();
            lpPhysicsModuleOutputBuffer->LockForWrite();

            mVehicleManager.ProcessContactSpies(
                &mContactData,
                lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface(),
                lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface(),
                &mDeformationInput,
                &mDeformationManager,
                lfSimTimerTimeStep);

            mVehicleManager.UpdateFatalCrashFlags(lpPhysicsModuleOutputBuffer->GetVehicleOutputInterface());

            lpVehManagerOutputBuffer->UnlockForWrite();
            lpPhysicsModuleOutputBuffer->UnlockForWrite();

            CgsDev::PerfMonCpu::StopMonitor(miContactSpyListGenerationPM);
        }
        else
        {
            lpPhysicsModuleInputBuffer->UnlockForRead();
        }

        CgsModule::LockBuffersForIO(lpPhysicsModuleOutputBuffer, lpVehManagerOutputBuffer);
        BridgeVehicleManagerToOutput(lpPhysicsModuleOutputBuffer, lpVehManagerOutputBuffer);
        CgsModule::UnlockBuffersForIO(lpPhysicsModuleOutputBuffer, lpVehManagerOutputBuffer);

        mVehicleManager.CheckState();

        lpInputBufferStack->DestroyIOBuffer(&lpSimModuleInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpPropRaceCarContactBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpPotentialContactsInterface);
        lpOutputBufferStack->DestroyIOBuffer(&lpVehManagerOutputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpSimModuleOutputBuffer);

        mVehicleManager.CheckState();
    }

    // =============================================================================================
    // PostSceneUpdate  @0x825ABC10  (278 insns; own asserts BrnPhysicsModuleUpdateFunctions.cpp
    // :68..:71).
    //
    // THE ONLY ROAD TO THE CREATE PATH. VehicleManager::ProcessCreateEvents is the only writer
    // in the XEX that SETS a bit in mUsedRaceCars; its one caller is
    // ProcessVehicleMaintenanceEvents, and that one's one caller is this function.
    //
    // Two things worth stating where the code is:
    //   1. mVehicleManager.SetPlayerActiveRaceCarIndex is called from here. Construct leaves the
    //      physics vehicle manager's mePlayerActiveRaceCarIndex at -1, and the mounted
    //      UpdateVehiclePhysics indexes maRaceCarDrivers with it UNGUARDED
    //      (`maRaceCarDrivers[mePlayerActiveRaceCarIndex].meDriverType`). This leg is what the
    //      console uses to make that index valid.
    //   2. mSimulationModule.ProcessInput runs here, on a Simulation buffer created and destroyed
    //      inside this call. The only thing that fills its add-rigid-body queue is
    //      BridgeVehicleManagerToSimulation_PostScene below.
    //
    // Console structure, statement for statement (asm 0x825ABC10..0x825AC060):
    //   StartMonitor(miPhysicsPreSceneUpdatePM)   [+433096, `addis r16,r30,7 ; addi -0x6438`]
    //   4 null asserts, CheckState
    //   CreateIOBuffer "Simulation" (input stack) + "VehManager" (output stack)
    //   LockForWrite(out) / LockForRead(in) / LockForWrite(vehManager)
    //   ProcessVehicleMaintenanceEvents(<the four interfaces + both stacks + mDeformationInput>)
    //   LockForWrite(sim)
    //   HandleGameActionsPostScene
    //   StartMonitor(miDeformationManagerPM)      [+433132, `addi -0x6414`]
    //     VerifyPartIndices / DeformationManager::PostSceneUpdate / VerifyPartIndices
    //   StopMonitor ; UnlockForWrite(vehManager)
    //   StartMonitor(miPropManagerPM)             [+433172, `addi -0x63EC`]
    //     PropManager::ProcessInputsPreScene(..., lUpdateSet & 1, sim)
    //   StopMonitor ; UnlockForWrite(out) ; LockForRead(out) ; LockForRead(vehManager)
    //   BridgeVehicleManagerToSimulation_PostScene ; UnlockForRead x2 ; UnlockForWrite(sim)
    //   the player-index / player-model-index arm
    //   UnlockForRead(in) ; mSimulationModule.ProcessInput(sim) ; DestroyIOBuffer x2
    //   CheckState ; StopMonitor
    //
    // Every `this`-relative operand above was resolved to a NAMED member before it was written:
    // 0x4AA0 -> mVehicleManager, `addis 5/-0x3460` -> mDeformationManager, `addis 6/-0x890` ->
    // mDeformationInput, `addis 6/+0x3630` -> mPropManager, 0x230 -> mSimulationModule, and the
    // three perf handles to their names in BrnPhysicsModule.h's 27-handle run. No console byte
    // offset survives into the code.
    // =============================================================================================
    void PhysicsModule::PostSceneUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                                         CgsModule::IOBufferStack* lpOutputBufferStack,
                                         const PhysicsModuleIO::InputBuffer* lpInput,
                                         PhysicsModuleIO::OutputBuffer* lpOutput,
                                         BrnUpdateSet lUpdateSet )
    {
        CgsDev::PerfMonCpu::StartMonitor(miPhysicsPreSceneUpdatePM);

        CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 68);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 69);
        CGS_ASSERT_AT(lpInput != 0, "lpInput != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 70);
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput != NULL", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 71);

        bool lbSimPaused = (lUpdateSet & 1) != 0;

        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer = 0;
        Vehicle::VehicleManagerOutputBuffer* lpVehManagerOutputBuffer = 0;

        mVehicleManager.CheckState();

        lpInputBufferStack->CreateIOBuffer(&lpSimModuleInputBuffer, "Simulation");
        lpOutputBufferStack->CreateIOBuffer(&lpVehManagerOutputBuffer, "VehManager");

        lpOutput->LockForWrite();
        lpInput->LockForRead();

        lpVehManagerOutputBuffer->LockForWrite();

        mVehicleManager.ProcessVehicleMaintenanceEvents(
            lpInputBufferStack,
            lpOutputBufferStack,
            lpInput->GetVehicleInputInterface(),
            lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface(),
            lpOutput->GetVehicleManagerOutputInterface(),
            lpOutput->GetVehicleOutputInterface(),
            &mDeformationInput);

        CgsModule::LockBuffersForIO(lpSimModuleInputBuffer);

        HandleGameActionsPostScene(
            lpInput->GetGameActionQueue(),
            lpSimModuleInputBuffer,
            reinterpret_cast<CgsSceneManager::SceneManagerIO::InSceneUpdateInterface*>(lpOutput->GetSceneInputInterface()));

        CgsDev::PerfMonCpu::StartMonitor(miDeformationManagerPM);

        mDeformationManager.VerifyPartIndices();

        mDeformationManager.PostSceneUpdate(
            lpSimModuleInputBuffer,
            &mDeformationInput,
            reinterpret_cast<CgsSceneManager::SceneManagerIO::InSceneUpdateInterface*>(lpOutput->GetSceneInputInterface()));

        mDeformationManager.VerifyPartIndices();

        CgsDev::PerfMonCpu::StopMonitor(miDeformationManagerPM);

        lpVehManagerOutputBuffer->UnlockForWrite();

        CgsDev::PerfMonCpu::StartMonitor(miPropManagerPM);
        mPropManager.ProcessInputsPreScene(
            lpInput->GetPropManagerInputInterface(),
            reinterpret_cast<CgsSceneManager::SceneManagerIO::InSceneUpdateInterface*>(lpOutput->GetSceneInputInterface()),
            lbSimPaused,
            lpSimModuleInputBuffer);
        CgsDev::PerfMonCpu::StopMonitor(miPropManagerPM);

        lpOutput->UnlockForWrite();

        lpOutput->LockForRead();
        lpVehManagerOutputBuffer->LockForRead();
        BridgeVehicleManagerToSimulation_PostScene(lpSimModuleInputBuffer, lpVehManagerOutputBuffer);

        lpVehManagerOutputBuffer->UnlockForRead();
        lpOutput->UnlockForRead();

        CgsModule::UnlockBuffersForIO(lpSimModuleInputBuffer);

        if (lpInput->GetRCEntityOutputInterface()->IsPlayerCarActive())
        {
            mVehicleManager.SetPlayerActiveRaceCarIndex(lpInput->GetRCEntityOutputInterface()->GetPlayerActiveRaceCarIndex());
            mDeformationManager.SetPlayerRaceCarEntityId(lpInput->GetRCEntityOutputInterface()->GetPlayerRaceCarEntityId());
        }
        else
        {
            mVehicleManager.SetPlayerActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID);
            mDeformationManager.SetPlayerRaceCarEntityId(CgsSceneManager::K_INVALID_ENTITY_ID);
        }

        lpInput->UnlockForRead();

        mSimulationModule.ProcessInput(lpSimModuleInputBuffer);

        lpInputBufferStack->DestroyIOBuffer(&lpSimModuleInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpVehManagerOutputBuffer);

        mVehicleManager.CheckState();

        CgsDev::PerfMonCpu::StopMonitor(miPhysicsPreSceneUpdatePM);
    }

    // =============================================================================================
    // GenerateSceneQueries (19 insns) -- the whole body.
    //
    //   0x825A1438  StartMonitor(*(this + 433124))          == miGenerateSceneQueriesPM
    //   0x825A1448  assert(lpOutputBuffer != NULL)  "lpPhysicsModuleOutputBuffer != NULL"  (:195)
    //   0x825A1468  IOBuffer::LockForWrite(lpOutputBuffer)
    //   0x825A1470  v5 = lpOutputBuffer->GetVehicleOutputRequestInterface()   (@0x8259FF30, +16)
    //   0x825A1478  VehicleManager::GenerateAboveGroundLineTests(this + 19104, v5)
    //   0x825A1480  IOBuffer::UnlockForWrite(lpOutputBuffer)
    //   0x825A149C  StopMonitor(*(this + 433124))
    //
    // ⚠️ Hex-Rays prints this as `GenerateSceneQueries(int a1, int a2)` and DROPS the BrnUpdateSet
    // third argument, which the declaration (and WorldModule::Update's call site) carries. The
    // body genuinely does not read it -- there is no `clrlwi` on r5 anywhere in the 19 instructions
    // -- so it is accepted and consumed here, not quietly removed from the signature.
    // The two PerfMonCpu calls are ARTIST's (0x825A1448 / 0x825A149C) and stay: the module's own monitor
    // miGenerateSceneQueriesPM (BrnPhysicsModule.cpp:114) is a separate one from WorldModule::Update's
    // miPhysicsModuleGenerateSceneQueriesPM around the call; leaving them out (this file did) is a difference.
    // =============================================================================================
    void PhysicsModule::GenerateSceneQueries(PhysicsModuleIO::OutputBuffer* lpOutputBuffer,
                                             BrnUpdateSet lUpdateSet)
    {
        (void)lUpdateSet;   // the console's r5; the body never reads it

        // ARTIST 0x825A1438..0x825A149C: the module's own monitor brackets the whole body (+433124), and the
        // assert falls through to the lock (no early return).
        CgsDev::PerfMonCpu::StartMonitor(miGenerateSceneQueriesPM);
        CGS_ASSERT_AT(lpOutputBuffer != 0, "lpPhysicsModuleOutputBuffer != NULL",
                      KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 195 /* ARTIST 0x825A145C */);
        lpOutputBuffer->LockForWrite();
        mVehicleManager.GenerateAboveGroundLineTests(
            lpOutputBuffer->GetVehicleOutputRequestInterface());
        lpOutputBuffer->UnlockForWrite();
        CgsDev::PerfMonCpu::StopMonitor(miGenerateSceneQueriesPM);
    }

    // @0x8259C910 (DWARF BrnPhysicsModuleUpdateFunctions.cpp:1356): HandleGameActions' player-stats arm (0x825A76BC).
    // The assert is at :1358 (li r5,0x54E) with this TU's baked path (0x8208D048).
    void PhysicsModule::HandlePlayerStatsUpdate(const BrnGameState::GameStateModuleIO::SendCarStatsAction* lpSendCarStatsAction)
    {
        CGS_ASSERT_AT(lpSendCarStatsAction != NULL, "lpSendCarStatsAction", KAC_PHYSICS_UPDATE_FUNCTIONS_FILE, 1358);
        mVehicleManager.ApplyPlayerStats(lpSendCarStatsAction);
    }
}

#undef CGS_ARTIST_FILE
