// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. DeformationManager::BridgeBodyPartCarContactsToSimulation 0x825DD7D0): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"
#include "GameSource/Physics/DeformationManager/BrnDeformationDebugComponent.h"
#define CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/BrnDeformationManager.cpp"
// ============================================================================
// BrnPhysics::Deformation::DeformationManager -- manager lifecycle + per-frame event
// ingress (mgr-core group).
//
//   Construct  @0x82621510   Destruct @0x82603F78   Prepare @0x82630230   Release @0x82603F60
//   ProcessEvents @0x82644E38
//   ProcessAddDeformationModelEvents        @0x82644828
//   ProcessRemoveDeformationModelEvents     @0x82641A00
//   ProcessDeactivateDeformationModelEvents @0x82641C58
//   OutputData @0x826225D8
//
// The X360 build is VMX128 + heavily inlined (the BitArray bit math, the per-model
// resource resolution, the assert StrStream formatting are all inline). Per the project
// convention (cf. BrnDeformableObject.cpp / BrnPhysicalTrafficManager.cpp) the bodies
// below are the DE-SIMD'd, BY-NAME equivalents written against the frozen header members
// -- no __asm, no raw `*(this + N)` offset pokes. The control flow, branches, early-outs,
// loop bounds, constants and the assert MESSAGES are reproduced exactly from the X360
// pseudocode/asm; the file/line baked into the X360 asserts is intentionally dropped (the
// CGS_ASSERT macro supplies the host file/line).
//
// The packed entity-id convention (shared with BrnPhysicalTrafficManager.cpp): an id word
// packs  owner = (word >> 24) & 0xFF  and  index = (word >> 10) & 0x3FFF.
// ============================================================================
#include <new>   // placement new (Prepare constructs the 28 models in the allocated pool storage)
#include "rw/rwcore_structs.h"   // rw::IResourceAllocator / Resource / BaseResourceDescriptors (the pool carve)

#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"        // CgsDev::PerfMonCpu
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                        // gpDebugPrint / gxMessageFilterFlags (Prepare's pool announcement)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationInputInterface.h"  // DeformationInputInterface (event queues)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h" // DeformableObject (homed callee)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h" // StreamedDeformationSpec
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPenetrationSolver.h"        // PenetrationSolver (AddArticulatedJointContacts, walls leg 4)
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                                               // PhysicsModuleIO::OutputBuffer (walls leg 4)
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"                     // PotentialContactInterface + queue [12] (walls leg 4)
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"                    // PotentialContact (queue [12] events, walls leg 4)
#include "rw/math/vpu/vector3_operation.h"                                                       // Negate (the `vxor` sign mask, walls leg 12)

// DWARF BrnDeformationManager.cpp:32 (global scope), ARTIST 0x82F2A338 = -1; Construct is its only user.
s32 giTrace = -1;

namespace BrnPhysics
{
namespace Deformation
{
    // The packed-entity-id owner tags this TU's asserts test against (BrnWorld::E_ENTITYTYPE_*;
    // the enum is not in-tree -- the high byte values are the asm-attested constants, matching
    // BrnPhysicalBodyPartPool.cpp / BrnPhysicalTrafficManager.cpp). FLAG: enum un-homed.
    static const u32 KU_ENTITYTYPE_RACECAR               = 1;
    static const u32 KU_ENTITYTYPE_TRAFFIC_VEHICLE       = 2;

    // The deformation-pool capacities the Construct memset loops + the add/remove bounds asserts
    // pin (8 race cars, 20 traffic, 600+1 global traffic). Local names; the table extents are
    // the frozen-header array bounds (ma8RaceCarToModelIndex[8] / ma8TrafficToModelIndex[20] /
    // ma8GlobalTrafficToModelIndex[600]; ARTIST Construct clears 0x258 bytes).
    static const s32 KI_MAX_NUM_RACE_CARS                = 8;    // Vehicle::ku8MaxNumRaceCars
    static const s32 KI_MAX_NUM_PHYSICAL_TRAFFIC         = 20;   // Vehicle::ku8TotalMaxNumPhysicalTraffic
    static const s32 KI_MAX_TOTAL_TRAFFIC                = 600;  // BrnTraffic::KU_MAX_TOTAL_TRAFFIC

    // ===================================================================================
    // DECLARE-ONLY cross-TU surface (FLAG). The home TUs for these callees are not yet in-tree,
    // so they are declared here with their asm-attested operation and called BY NAME (compiles
    // under `cl /c`; resolved at link when the owning TU lands). NONE of these are fabricated
    // behaviour -- each stands in for a single inlined X360 operation:
    //
    //   * AllocateDeformableModelPool -- Prepare's typed pool allocation through the rw allocator
    //     (X360 builds a 28*sizeof(DeformableObject) descriptor + calls the allocator; the call
    //     returns the pool base). The descriptor build + allocator vtable call are cross-TU.
    // ===================================================================================
    // (Prepare registers the static component with DebugComponent::Register directly and builds its model-pool
    // descriptor in place, on DWARF's locals: the former DeformationDebugComponent_Register /
    // AllocateDeformableModelPool stand-ins are retired.)

    // ConstructUpdate/IK/PostPhysics PerformanceMonitors are the static DeformableObject members DWARF
    // declares (ARTIST's Construct calls them with NO object): BrnDeformableObject.h declares them static
    // and BrnDeformationConstructShims.cpp defines them. (DeformableObject_ClearVariables, the fourth
    // old stand-in, is retired: Prepare calls the public DWARF DeformableObject::Construct, which runs
    // ClearVariables -- crash parity G23-D4.)

    // -----------------------------------------------------------------------------------
    // Destruct  @0x82603F78
    //
    // Tear the manager + its collision generator down. Asserts the static debug component's
    // manager back-pointer is still wired, clears it, destructs the base collision generator,
    // then clears the manager's live-slot set.
    // -----------------------------------------------------------------------------------
    void DeformationManager::Destruct()
    {
        mDebugComponent.Destruct();
        mModelsAdded.Destruct();
    }

    // -----------------------------------------------------------------------------------
    // SetWorldBodyId  (DWARF BrnDeformationManager.h:156)
    //
    // ⭐ BODIED 2026-08-19 (wave Q6 round 4). It was DECLARED-ONLY -- an LNK2019 waiting for its
    // first caller, which is exactly what BrnPhysics::PhysicsModule::Prepare stage 8 now is.
    //
    // NO STANDALONE X360 SYMBOL: the console inlines it, and the one place it is inlined is also
    // its whole attestation -- PhysicsModule::Prepare @0x825ADE38..0x825ADE54, immediately after
    // PrepareWorldRigidBody returns:
    //     lis  r11, 6 ; ori r11, r11, 0x9BB8   // 0x69BB8 == 433080 == PhysicsModule::mWorldRigidBodyId
    //     lis  r10, 5 ; ori r10, r10, 0xF498   // 0x5F498 == 390296
    //     ldx  r11, r30, r11                   // an EIGHT-byte load...
    //     stdx r11, r30, r10                   // ...and an EIGHT-byte store
    // 390296 - 314272 (PhysicsModule's mDeformationManager anchor) == 76024, which is this class's
    // own `mWorldRigidBodyId` seat (see this header's +76024 note and its adjacency assert). One
    // 8-byte store of the argument, nothing else -- so the body is that store and no more. The
    // 8-byte width is corroboration, not assumption: it is the SAME `stdx` pairing that settled
    // both handles' widths on the PhysicsModule side.
    // -----------------------------------------------------------------------------------

    // -----------------------------------------------------------------------------------
    // Prepare  @0x82630230
    //
    // Per-level prepare: register the debug component, allocate the pool of 28 DeformableObjects
    // through the resource allocator, placement-construct each, clear their per-object scratch +
    // ClearVariables, then reset the live-slot set + the IK round-robin cursor.
    // -----------------------------------------------------------------------------------
    bool DeformationManager::Prepare(rw::IResourceAllocator* lpAllocator)
    {
        // The static debug component joins the debug menu tree (ARTIST 0x8263024C calls DebugComponent::Register
        // with &mDebugComponent).
        mDebugComponent.Register();

        CGS_ASSERT_AT(lpAllocator != 0, "lpAllocator != NULL", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 147);

        // DWARF locals :152 / :157 / :160. The pool is 28 * sizeof(DeformableObject) = 0xB5200 bytes (0x8263027C),
        // announced under message filter bit 0 (0x82630288..0x826302DC), then carved with alignment 16
        // (0x8263031C) under the name "DeformationModels" (0x8209B920) through the allocator's DoAllocate slot.
        const s32 liModelsSize = static_cast<s32>(KU_MAX_DEFORMATION_MODELS * sizeof(DeformableObject));
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "DeformationManager: array of deformation models required " << liModelsSize << " bytes\n";
        }
        rw::ResourceDescriptor lModelsResDesc(static_cast<u32>(liModelsSize), 16);
        rw::Resource lModelsRes = lpAllocator->DoAllocate(lModelsResDesc, "DeformationModels");

        // The array placement-new: ARTIST 0x82630350..0x82630370 constructs models 27..0 only when the pool
        // pointer is non-null, then the assert below tests the stored pointer (it has no early return).
        mpaModels = new (lModelsRes.m_baseResources[0]) DeformableObject[KU_MAX_DEFORMATION_MODELS];

        CGS_ASSERT_AT(mpaModels != 0, "mpaModels != NULL", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 166);

        // Construct every model (crash parity G23-D4, 2026-09-23): 0x826303B4..0x826303CC is the
        // inlined DeformableObject::Construct (PS3 out of line @0x6BEFC4) -- six stores
        // (mHandlingBodyID +0x6710, mbActive +0x6722, mbHasDeformedThisFrame +0x6728,
        // mbIKUpdateRequired +0x6729, miNumBrokenWheels +0x6770, mbResetDeformationNextUpdate
        // +0x6730) and then `bl ClearVariables`. The old comment said those pokes were "folded into"
        // ClearVariables; neither console's ClearVariables makes them, so the tree left six fields
        // holding the allocator's bytes.
        for (u32 lu = 0; lu < KU_MAX_DEFORMATION_MODELS; ++lu)
        {
            mpaModels[lu].Construct();
        }

        // The tail, store for store (0x826303DC..0x82630410; PS3 Prepare 0x739BC8 the same):
        //   0x826303F8/FC  std 0 -> this+0x12880 (twice)   mModelsAdded
        //   0x82630404     std 0 -> this+0x12870           the inlined DetachedWheelManager::Prepare
        //                                                  (its used-set; PS3 calls it @0x6B4C60)
        //   0x8263040C     std 0 -> this+0xBBE0            mStateOutput.mxLiveSlots (this+0x30 + 48048)
        //   0x82630410     stw 0 -> this+0x12B80           miLastBodyToHaveIKUpdate
        // (crash parity G23-D3: the two middle stores used to sit behind a FLAG calling them "not
        // reachable by name" -- both members are named; the wheel manager's Prepare result is ignored
        // by the console.) Prepare does NOT touch miPlayerModelIndex (seeded to -1 once, in Construct).
        mModelsAdded.UnSetAll();
        mModelsAdded.Prepare();
        mDetachedWheelManager.Prepare();
        mStateOutput.mxLiveSlots.UnSetAll();
        miLastBodyToHaveIKUpdate = 0;

        return true;
    }

    // -----------------------------------------------------------------------------------
    // Release  @0x82603F60
    //
    // Per-level release. The X360 simply clears the live-slot set and returns true.
    // -----------------------------------------------------------------------------------
    bool DeformationManager::Release()
    {
        mModelsAdded.UnSetAll();
        return true;
    }

    // -----------------------------------------------------------------------------------
    // ProcessEvents  @0x82644E38  (private)
    //
    // Per-scene-update dispatch of the deformation event queues, in order: deactivate, remove,
    // add, validate. Then, if the input interface flagged a player-scratch reset, zero the
    // player model's per-sensor scratch (ResetScratching) and re-run its IK + skinning. Finally clear every
    // input queue's length (they are drained).
    // -----------------------------------------------------------------------------------
    void DeformationManager::ProcessEvents(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                           DeformationInputInterface* lpInputInterface,
                                           CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        ProcessDeactivateDeformationModelEvents(lpSimInput, lpInputInterface, lpSceneInterface);
        ProcessRemoveDeformationModelEvents(lpSimInput, lpInputInterface, lpSceneInterface);
        ProcessAddDeformationModelEvents(lpSimInput, lpInputInterface, lpSceneInterface);
        ProcessValidateDeformationModelEvents(lpInputInterface);

        if (lpInputInterface->ShouldResetPlayerScratches())
        {
            DeformableObject* lpPlayerModel = GetPlayerCarModel();
            CGS_ASSERT_AT(lpPlayerModel != 0, "lpPlayerModel", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 586);

            // Zero every deformation sensor's scratch, then re-blend (crash parity G24-D1,
            // 2026-09-23): 0x82644ED0..0x82644F04 is the inlined DeformableObject::ResetScratching
            // (PS3 calls it out of line @0x6B9D7C; ProcessEvents is its only caller) -- spec+0x652
            // sensors, `stfs 0.0, 0x1AF4(model + 0x1B0*i)` == maDeformationSensors[i].mfScratchAmount.
            // The old FLAG here called it a per-driven-point clear "folded into
            // UpdateSkinningOffsets"; the stride and base make it per-SENSOR, and
            // UpdateSkinningOffsets never clears it -- so the respray re-blended the old scratch.
            lpPlayerModel->ResetScratching();
            const VecFloat lvfZero(__vspltisw(0));
            lpPlayerModel->UpdateIK(lvfZero);   // 0x82644F0C vspltisw v1,0
            lpPlayerModel->UpdateSkinningOffsets();
        }

        // Drain every input queue (the X360 zeroes each queue's miLength directly -- the queues
        // are consumed). ClearAllQueues is the by-name equivalent (additive interface accessor).
        lpInputInterface->Clear();
    }

    // -----------------------------------------------------------------------------------
    // ProcessAddDeformationModelEvents  @0x82644828  (private)
    //
    // Drain the add-model queue: for each event whose entity is not already mapped to a model,
    // claim a free model slot, resolve + COM-transform its streamed spec, mark the slot live,
    // record its global id + the race-car / traffic index-table mapping, and Prepare the model.
    // -----------------------------------------------------------------------------------
    void DeformationManager::ProcessAddDeformationModelEvents(
            CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
            const DeformationInputInterface* lpInputInterface,
            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        // DWARF locals :242..:245.
        AddDeformationModelEvent lEvent;
        const DeformationInputInterface::AddDeformationModelEventQueue* lpAddEvents =
            lpInputInterface->GetAddDeformationModelEventQueue();
        s32 i;
        s32 lModelIndex;

        for (i = 0; i < lpAddEvents->GetLength(); ++i)
        {
            lEvent = lpAddEvents->GetEvent(i);

            // The lookup key is the handling body's (physics) entity id, 0x82644938..0x826449D8; mGlobalEntityId is
            // the scene's. An entity that already has a model is skipped.
            CgsSceneManager::EntityId lHandlingBodyEntityId = lEvent.mHandlingBodyID.GetEntityId();   // :253
            if (FindModelIndexByEntityID(lHandlingBodyEntityId) == -1)
            {
                lModelIndex = mModelsAdded.GetFirstZeroBit();
                CGS_ASSERT_STREAM_AT(lModelIndex >= 0,
                    "Ran out of slots to add deformation model", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 264);

                // The spec moves to the event's centre-of-mass frame; the offset is negated (vxor 0x82644B00).
                CgsResource::ResourcePtr<StreamedDeformationSpec> lResPtr(lEvent.mModelHandle);   // :267
                StreamedDeformationSpec* lpSpec = lResPtr.GetMemoryResource();                    // :268
                lpSpec->TransformToNewCOMSpace(-lEvent.mCOMOffset);

                mModelsAdded.SetBit(lModelIndex);
                ++miNumUsedModels;
                maGlobalEntityIDs[lModelIndex] = lEvent.mGlobalEntityId;

                CGS_ASSERT_AT(lHandlingBodyEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ||
                              lHandlingBodyEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                           "lHandlingBodyEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                           "lHandlingBodyEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 278);
                CGS_ASSERT_AT(lModelIndex >= 0 && lModelIndex < static_cast<s32>( KU_MAX_DEFORMATION_MODELS ),
                           "lModelIndex >= 0 && lModelIndex < static_cast<int32_t>( KU_MAX_DEFORMATION_MODELS )", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 280);

                if (lHandlingBodyEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
                {
                    const u16 lu16RaceCarIndex = lHandlingBodyEntityId.GetEntityIndex();   // :285
                    CGS_ASSERT_AT(lu16RaceCarIndex < KI_MAX_NUM_RACE_CARS,
                               "lu16RaceCarIndex < Vehicle::ku8MaxNumRaceCars", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 287);
                    ma8RaceCarToModelIndex[lu16RaceCarIndex] = static_cast<s8>(lModelIndex);
                }
                else
                {
                    CGS_ASSERT_AT(lEvent.mGlobalEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                               "lEvent.mGlobalEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 293);

                    const u16 lu16TrafficPhysicsIndex = lHandlingBodyEntityId.GetEntityIndex();     // :295
                    const u16 lu16TrafficGlobalIndex  = lEvent.mGlobalEntityId.GetEntityIndex();    // :296
                    CGS_ASSERT_AT(lu16TrafficPhysicsIndex < KI_MAX_NUM_PHYSICAL_TRAFFIC,
                               "lu16TrafficPhysicsIndex < Vehicle::ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 298);
                    CGS_ASSERT_AT(lu16TrafficGlobalIndex < KI_MAX_TOTAL_TRAFFIC,
                               "lu16TrafficGlobalIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 299);
                    ma8TrafficToModelIndex[lu16TrafficPhysicsIndex]      = static_cast<s8>(lModelIndex);
                    ma8GlobalTrafficToModelIndex[lu16TrafficGlobalIndex] = static_cast<s8>(lModelIndex);
                }

                mpaModels[lModelIndex].Prepare(lpSimInput, static_cast<u16>(lModelIndex), lEvent, lpSceneInterface,
                                               &mDetachedPartManager, &mDetachedWheelManager, mRandom);

                // The original indexes the sensor by the model: both consoles store one row, this + 0x60 + 0x700 * lModelIndex
                // (0x82644DB8..0x82644DDC, PS3 0x76AF48..0x76AF74), beside a 20-count loop that uses nothing. Past model 19
                // the row falls in the next records, as on the console.
                for (s32 liSensor = 0; liSensor < static_cast<s32>(CarState::KU_MAX_SENSORS); ++liSensor)   // :315
                {
                    mStateOutput.maCarStates[lModelIndex].maSensors[lModelIndex].mDisplacementDelta = rw::math::vpu::GetVector3_Zero();
                }
            }
        }
    }

    // -----------------------------------------------------------------------------------
    // ProcessRemoveDeformationModelEvents  @0x82641A00  (private)
    //
    // Drain the remove-model queue: for each event whose entity maps to a live model, Release the
    // model, clear its live-slot bit, decrement the live count, unmap its id table and clear the
    // per-class index-table entry.
    // -----------------------------------------------------------------------------------
    void DeformationManager::ProcessRemoveDeformationModelEvents(
            CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
            const DeformationInputInterface* lpInputInterface,
            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        // DWARF BrnDeformationManager.cpp:340..:342: lEvent (a copy of the queued event), lpRemoveEvents, i.
        // ARTIST 0x82641A00 re-reads the queue length at every iteration (`lwz r10, 8(r29)` at 0x82641C3C) and keeps the
        // handling body's EntityId in one register for the model lookup, the race-car test and both index extractions.
        RemoveDeformationModelEvent lEvent;
        const DeformationInputInterface::RemoveDeformationModelEventQueue* lpRemoveEvents =
            lpInputInterface->GetRemoveDeformationModelEventQueue();
        for (s32 i = 0; i < lpRemoveEvents->GetLength(); ++i)
        {
            lEvent = lpRemoveEvents->GetEvent(i);
            const CgsSceneManager::EntityId lHandlingBodyEntityId = lEvent.mHandlingBodyID.GetEntityId();   // :352
            const s32 liModelIndex = FindModelIndexByEntityID(lHandlingBodyEntityId);                        // :350
            if (liModelIndex == -1)
                continue;

            CGS_ASSERT_AT(liModelIndex >= 0 && liModelIndex < static_cast<s32>(KU_MAX_DEFORMATION_MODELS),
                       "liModelIndex >= 0 && liModelIndex < static_cast<int32_t>( KU_MAX_DEFORMATION_MODELS )", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 358);

            // Tear the model's sim + scene presence down.
            mpaModels[liModelIndex].Release(lpSimInput, lpSceneInterface,
                                            &mDetachedPartManager, &mDetachedWheelManager);

            // Clear the live-slot bit (CgsBitArray.h:241 bounds tripwire).
            mModelsAdded.UnSetBit(static_cast<u32>(liModelIndex));
            --miNumUsedModels;

            // :372 the model's global traffic index, read before the slot is invalidated (EntityId::SetInvalid).
            const uint16_t lu16VehicleGlobalIndex = maGlobalEntityIDs[liModelIndex].GetEntityIndex();
            maGlobalEntityIDs[liModelIndex].SetInvalid();

            // Clear the per-class index-table entry. Race cars: the race-car table by the handling
            // id index. Traffic: both the physics-index table and the global-traffic table.
            if (lHandlingBodyEntityId.GetOwner() == KU_ENTITYTYPE_RACECAR)
            {
                const uint16_t lu16RaceCarIndex = lHandlingBodyEntityId.GetEntityIndex();                   // :379
                CGS_ASSERT_AT(lu16RaceCarIndex < static_cast<u32>(KI_MAX_NUM_RACE_CARS),
                           "lu16RaceCarIndex < Vehicle::ku8MaxNumRaceCars", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 381);
                ma8RaceCarToModelIndex[lu16RaceCarIndex] = -1;
            }
            else
            {
                const uint16_t lu16TrafficPhysicsIndex = lHandlingBodyEntityId.GetEntityIndex();            // :387
                CGS_ASSERT_AT(lu16TrafficPhysicsIndex < static_cast<u32>(KI_MAX_NUM_PHYSICAL_TRAFFIC),
                           "lu16TrafficPhysicsIndex < Vehicle::ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 389);
                CGS_ASSERT_AT(lu16VehicleGlobalIndex < static_cast<u32>(KI_MAX_TOTAL_TRAFFIC),
                           "lu16VehicleGlobalIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 390);
                ma8TrafficToModelIndex[lu16TrafficPhysicsIndex] = -1;
                ma8GlobalTrafficToModelIndex[lu16VehicleGlobalIndex] = -1;
            }
        }
    }

    // -----------------------------------------------------------------------------------
    // ProcessDeactivateDeformationModelEvents  @0x82641C58  (private)
    //
    // Drain the deactivate-model queue: for each event whose entity maps to a live model, reset
    // that model's deformation (without removing it). The reset's "flag" is true only for the
    // player race car (owner == RACECAR && index == 0).
    // -----------------------------------------------------------------------------------
    void DeformationManager::ProcessDeactivateDeformationModelEvents(
            CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
            const DeformationInputInterface* lpInputInterface,
            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        // DWARF BrnDeformationManager.cpp:452..:470 locals: lEvent :454 (a copy of the queued event: ARTIST copies its
        // 16 bytes to the stack, 0x82641CB4..0x82641CC0), lpDeactivateEvents :455, i :457, liModelIndex :458,
        // lbForceFullIKSolve :470. The queue length is re-read at every iteration (0x82641D38 `lwz r11,8(r25)`).
        DeactivateDeformationModelEvent lEvent;
        const DeformationInputInterface::DeactivateDeformationModelEventQueue* lpDeactivateEvents =
            lpInputInterface->GetDeactivateDeformationModelEventQueue();
        for (s32 i = 0; i < lpDeactivateEvents->GetLength(); ++i)
        {
            lEvent = lpDeactivateEvents->GetEvent(i);

            const s32 liModelIndex = FindModelIndexByEntityID(lEvent.mHandlingBodyID.GetEntityId());
            if (liModelIndex != -1)
            {
                // The reset flag is set only for the player race car: owner byte == RACECAR (1) and the
                // packed index == 0 (the player slot). Any other case clears it.
                bool lbForceFullIKSolve = (lEvent.mHandlingBodyID.GetEntityIDOwner() == KU_ENTITYTYPE_RACECAR) &&
                                          (lEvent.mHandlingBodyID.GetEntityId().GetEntityIndex() == 0u);

                // Reset the model's deformation in place (keep the slot live). The damage/time + reset
                // type come from the event; mRandom passes as the last arg.
                mpaModels[liModelIndex].ResetDeformation(
                    lpSimInput, lpSceneInterface, &mDetachedPartManager, &mDetachedWheelManager,
                    VecFloat(lEvent.mfInitialDamageAmount),
                    lEvent.meDeformationResetType, lbForceFullIKSolve, mRandom);
            }
        }
    }

    // -----------------------------------------------------------------------------------
    // PostSceneUpdate  @0x82644F40  (26 insns -- ⭐ ADDED 2026-08-14, walls wave)
    //
    // The manager's per-scene-update tick: the two perfmon monitors (miTotalDeformationPerfMon
    // @this+76676, miPostSceneUpdatePerfMon @this+76680 -- `addis r30,r31,1 ; addi r30,r30,0x2B84`
    // / `...0x2B88`) bracket the ProcessEvents call, outer first, inner stopped first. That is the
    // whole function.
    // -----------------------------------------------------------------------------------
    void DeformationManager::PostSceneUpdate(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                             DeformationInputInterface* lpInputInterface,
                                             CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        CgsDev::PerfMonCpu::StartMonitor(miTotalDeformationPerfMon);      // 0x82644F68
        CgsDev::PerfMonCpu::StartMonitor(miPostSceneUpdatePerfMon);       // 0x82644F78

        ProcessEvents(lpSimInput, lpInputInterface, lpSceneInterface);    // 0x82644F8C

        CgsDev::PerfMonCpu::StopMonitor(miPostSceneUpdatePerfMon);        // 0x82644F94
        CgsDev::PerfMonCpu::StopMonitor(miTotalDeformationPerfMon);       // 0x82644F9C
    }

    // -----------------------------------------------------------------------------------
    // ProcessValidateDeformationModelEvents  @0x825DB0E0  (44 insns -- ⭐ ADDED 2026-08-14,
    // walls wave; the last of ProcessEvents' four drains to be bodied)
    //
    // Drain the validate queue (EventQueue<Vehicle::ValidateRaceCarEvent, 8> @interface+3856 --
    // `addi r27, r4, 0xF10`): for each event whose HIGH dword of mVolumeInstanceID maps to a live
    // model (`ld r11,8(r31) ; srdi r11,r11,32` -> FindModelIndexByEntityID), REFRESH that model's
    // cached spec pointer:
    //   * mbValidate != 0 -> mpaModels[i].ValidateDeformationModel(lEvent.mModelHandle)  (DWARF call; header-inline,
    //     0x825DB14C `ld r10,0x10(r31)` copies the handle by value, then `lwz r9,0(r10)`)
    //   * mbValidate == 0 -> mpaModels[i].InvalidateDeformationModel()  (DWARF call; 0x825DB174 stores NULL)
    // DWARF BrnDeformationManager.cpp:409 locals: lpEventQueue :411, liIndex :412, lEvent :418, liModelIndex :420.
    // The loop re-reads the queue length every pass (0x825DB178 `lwz r11,8(r27)`).
    // -----------------------------------------------------------------------------------
    void DeformationManager::ProcessValidateDeformationModelEvents(const DeformationInputInterface* lpInputInterface)
    {
        const CgsModule::EventQueue<BrnPhysics::Vehicle::ValidateRaceCarEvent, 8>* lpEventQueue =
            &lpInputInterface->GetValidateDeformationModelEvents();

        for (s32 liIndex = 0; liIndex < lpEventQueue->GetLength(); ++liIndex)   // 0x825DB110..0x825DB184
        {
            const BrnPhysics::Vehicle::ValidateRaceCarEvent& lEvent = lpEventQueue->GetEvent(liIndex);
            const s32 liModelIndex = FindModelIndexByEntityID(lEvent.mVolumeInstanceID.GetEntityId());
            if (liModelIndex >= 0)                                             // 0x825DB138
            {
                if (lEvent.mbValidate)                                         // 0x825DB140
                    mpaModels[liModelIndex].ValidateDeformationModel(lEvent.mModelHandle);
                else
                    mpaModels[liModelIndex].InvalidateDeformationModel();
            }
        }
    }

    // -----------------------------------------------------------------------------------
    // OutputData -- ⭐ SPLIT OUT 2026-08-14 (deformation-mount wave) to the slice
    // BrnDeformationManager_Output.cpp, exactly as the walls-wave census prescribed. That slice
    // is mounted and carries the real body; see its banner for OutputData's own closure.
    // -----------------------------------------------------------------------------------

    // ==========================================================================================
    // GetPlayerCarModel @ 0x825B44F0  (DWARF spelling truncates to "GetPlaye")
    // ⭐ MOVED HERE 2026-08-14 (deformation-mount wave) from the still-unmounted
    // BrnDeformationManager_Contacts.cpp -- this TU mounts this wave and the mount needs it.
    //
    // The player car's deformable model. Asserts the player's deformation model is active
    // (miPlayerModelIndex >= 0), then returns &mpaModels[miPlayerModelIndex].
    // ==========================================================================================
    DeformableObject* DeformationManager::GetPlayerCarModel()
    {
        // ARTIST 0x825B4514..0x825B4588 streams the message and names this header with line 677 (assert_kind:
        // stream, "..\\..\\..\\GameSource\\Physics/DeformationManager/BrnDeformationManager.h").
        CGS_ASSERT_STREAM_AT(miPlayerModelIndex >= 0,
                             "Trying to access deformable object for player when it isn't active",
                             CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE, 677);
        return &mpaModels[miPlayerModelIndex];
    }

    // ⚠️ DeformationManager::_AssertLayout IS NOT HOMED HERE. This TU is UNMOUNTED (see
    // build_game_exe.bat's `rem BrnDeformationManager.cpp  25 unresolved`), so a gate placed
    // here would never be compiled -- it was, briefly, and a tamper test caught it passing with
    // the very defect it was written to catch. It lives in the MOUNTED
    // BrnDeformationManager_Construct.cpp instead. Do not re-home it here until this TU mounts.

    // =============================================================================================
    // WALLS LEG 4 (2026-08-14): the per-frame conductor pair + the articulated-joint feeder land.
    // =============================================================================================

    // The dev-menu deformation-debug master toggle (home: BrnDeformationConstructShims.cpp,
    // default false == the X360 .bss byte). Update's player-IK arm reads it, as on console.
    extern bool kbAllowDeformationDebug;

    namespace
    {
        // BrnPhysics::KI_MAX_NUM_OF_IK_AND_LOCATOR_UPDATES -- the per-frame IK budget for
        // non-player models. IMAGE-READ ground truth: X360 .data dword_82F2A238 == 2 (the manager
        // Update's `lwz r11, dword_82F2A238` compare operand); PS3 names the global verbatim.
        // DWARF BrnPhysicsPerformanceLimits.h:25 declares it a plain int32_t (not const), which is
        // why ARTIST loads it from .data rather than folding the 2.
        s32 KI_MAX_NUM_OF_IK_AND_LOCATOR_UPDATES = 2;
    }

    // =============================================================================================
    // Update @0x82649B40 (1021; PS3 0x765DB0, 925 -- the PS3 names every member) -- THE PER-STEP
    // DEFORMATION CONDUCTOR. Flow (both consoles agree; monitors are the +76676.. member ids):
    //   StartMonitor(miTotalDeformationPerfMon); StartMonitor(miUpdatePerfMon);
    //   (1) per live model: clear mbHasDeformedThisFrame (model+26408 = 0);
    //   (2) StartMonitor(miUpdateModelsPerfMon); per live model:
    //         if (model.Update(simIn, simOut, physIn, physOut, timeStep, &partMgr, &wheelMgr,
    //                          contacts, mRandom, gameMode))
    //             lUpdatedModels.SetBit(i), ++liNumUpdated;
    //       StopMonitor;
    //   (3) StartMonitor(miUpdateIkAndDetachingPerfMon);
    //       the PLAYER model IK's every updated frame (or under the debug toggle) and its bit is
    //       cleared from the budget set;
    //   (4) round-robin min(KI_MAX_NUM_OF_IK_AND_LOCATOR_UPDATES, liNumUpdated) other models
    //       through miLastBodyToHaveIKUpdate (GetNextNonZeroBit, wrap via GetFirstNonZeroBit;
    //       asserts :788 "miLastBodyToHaveIKUpdate != -1" and :789 "... != miPlayerModelIndex");
    //       StopMonitor;
    //   (5) StartMonitor(miUpdateDetachedPartsPerfMon); the detached-part pool RW step
    //       (X360 inlines DetachedPartManager::Update == mPartPool.UpdateRWBodies); StopMonitor;
    //   (6) the miNumUsedModels == live-bit-count tripwire (:817);
    //   StopMonitor(miUpdatePerfMon); StopMonitor(miTotalDeformationPerfMon).
    // =============================================================================================
    // =============================================================================================
    // UpdateSensorDisplacements (189 insns) -- ⭐⭐⭐ BODIED 2026-08-16 (walls leg 10); it had
    // no body before that, only an inert log-once gate.
    //
    // The whole function is two perf-mon monitors around a walk of the live-model set, calling
    // DeformableObject::UpdateSensorDisplacements on each with the SAME time step:
    //   0x82604028  StartMonitor(*(this+76676))            ; miTotalDeformationPerfMon
    //   0x8260403C  StartMonitor(*(this+76684))            ; miUpdateSensorDisplPerfMon
    //   0x8260404C..0x826042CC  the inlined BitArray<28> GetFirstNonZeroBit / GetNextNonZeroBit
    //                           walk over mModelsAdded (this+75904), with the CgsBitArray.h:203
    //                           "invalid index : N < 28" tripwire inside the walk
    //   0x826040F4  vmr128 v1, v127                        ; re-splat the saved VecFloat argument
    //   0x826040FC  bl DeformableObject::UpdateSensorDisplacements(26496 * index + *(this+76032))
    //                                                      ; 26496 == sizeof(DeformableObject),
    //                                                      ; this+76032 == mpaModels
    //   0x826042D8/E0  StopMonitor in the reverse order
    //
    // ⛔⛔ WHY THE STUB WAS EXPENSIVE. PhysicsModule::Update calls this EVERY FRAME
    // (BrnPhysicsModuleUpdateFunctions.cpp:541), so the stub was a textbook silent drop: it
    // compiled, linked, ran, copied nothing, and left every sensor's
    // mPointDisplacement_BiggestImpulseThisFrame at the zero ClearVariables set it. That vector is
    // the denominator of ValidateAndAddContact's impact-time latch, so with it zero the latch's
    // `basis > 0` gate could never pass and NO contact -- wall or floor -- could ever become a
    // deformation impulse. Witnessed live before the fix as `disp 0.000000 0.000000 0.000000` on
    // every one of 24 wall-face contacts taken at 30.4 m/s.
    // =============================================================================================
    void DeformationManager::UpdateSensorDisplacements(VecFloat lvfTimeStep)
    {
        CgsDev::PerfMonCpu::StartMonitor(miTotalDeformationPerfMon);
        CgsDev::PerfMonCpu::StartMonitor(miUpdateSensorDisplPerfMon);

        for ( s32 liModel = mModelsAdded.GetFirstNonZeroBit(); liModel != -1;
              liModel = mModelsAdded.GetNextNonZeroBit(liModel) )
        {
            mpaModels[liModel].UpdateSensorDisplacements(lvfTimeStep);
        }

        CgsDev::PerfMonCpu::StopMonitor(miUpdateSensorDisplPerfMon);
        CgsDev::PerfMonCpu::StopMonitor(miTotalDeformationPerfMon);
    }

    void DeformationManager::Update(CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
                                    CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimOutput,
                                    const PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
                                    PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer,
                                    PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface,
                                    VecFloat lvfTimeStep, s32 leGameMode)
    {
        CgsDev::PerfMonCpu::StartMonitor(miTotalDeformationPerfMon);
        CgsDev::PerfMonCpu::StartMonitor(miUpdatePerfMon);

        // DWARF :712..:714. The models whose Update asked for an IK solve.
        CgsContainers::BitArray<28u> lUpdateIKNeeded;
        s32 liNumModelsRequiringIKUpdate;
        s32 liBodyIndex;

        for (liBodyIndex = mModelsAdded.GetFirstNonZeroBit(); liBodyIndex != -1;
             liBodyIndex = mModelsAdded.GetNextNonZeroBit(liBodyIndex))
        {
            mpaModels[liBodyIndex].ClearHasDeformedThisFrame();
        }

        lUpdateIKNeeded.UnSetAll();
        CgsDev::PerfMonCpu::StartMonitor(miUpdateModelsPerfMon);
        for (liNumModelsRequiringIKUpdate = 0, liBodyIndex = mModelsAdded.GetFirstNonZeroBit(); liBodyIndex != -1;
             liBodyIndex = mModelsAdded.GetNextNonZeroBit(liBodyIndex))
        {
            if (mpaModels[liBodyIndex].Update(lpSimInput, lpSimOutput, lpPhysicsModuleInputBuffer, lpPhysicsModuleOutputBuffer,
                                              lvfTimeStep, &mDetachedPartManager, &mDetachedWheelManager,
                                              lpPotentialContactsInterface, mRandom, leGameMode))
            {
                lUpdateIKNeeded.SetBit(liBodyIndex);
                ++liNumModelsRequiringIKUpdate;
            }
        }
        CgsDev::PerfMonCpu::StopMonitor(miUpdateModelsPerfMon);

        // The player's model is solved every frame it needs it. The first value is overwritten when the debug switch is
        // compiled in; its bounds check is still there (0x8264A2A8..0x8264A3CC, then the full test 0x8264A3D4..0x8264A568).
        CgsDev::PerfMonCpu::StartMonitor(miUpdateIkAndDetachingPerfMon);
        bool lbUpdatePlayerIK = miPlayerModelIndex != -1 && lUpdateIKNeeded.IsBitSet(miPlayerModelIndex);   // :753
        lbUpdatePlayerIK = miPlayerModelIndex != -1 && (lUpdateIKNeeded.IsBitSet(miPlayerModelIndex) || kbAllowDeformationDebug);
        if (lbUpdatePlayerIK)
        {
            mpaModels[miPlayerModelIndex].UpdateIKAndLocators(lpSimInput, lpPhysicsModuleOutputBuffer, lvfTimeStep,
                                                              &mDetachedPartManager, &mDetachedWheelManager, &mRandom);
            lUpdateIKNeeded.UnSetBit(miPlayerModelIndex);
            --liNumModelsRequiringIKUpdate;
        }

        // The others take turns, KI_MAX_NUM_OF_IK_AND_LOCATOR_UPDATES a frame.
        s32 liNumBodiesToUpdateIK = rw::math::vpu::Min(liNumModelsRequiringIKUpdate, KI_MAX_NUM_OF_IK_AND_LOCATOR_UPDATES);   // :776
        for (s32 liUpdatedBodies = 0; liUpdatedBodies < liNumBodiesToUpdateIK; ++liUpdatedBodies)   // :778
        {
            miLastBodyToHaveIKUpdate = lUpdateIKNeeded.GetNextNonZeroBit(miLastBodyToHaveIKUpdate);
            if (miLastBodyToHaveIKUpdate == -1)
            {
                miLastBodyToHaveIKUpdate = lUpdateIKNeeded.GetFirstNonZeroBit();
            }
            CGS_ASSERT_AT(miLastBodyToHaveIKUpdate != -1,
                       "miLastBodyToHaveIKUpdate != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 788);
            CGS_ASSERT_AT(miLastBodyToHaveIKUpdate != miPlayerModelIndex,
                       "miLastBodyToHaveIKUpdate != miPlayerModelIndex", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 789);

            mpaModels[miLastBodyToHaveIKUpdate].UpdateIKAndLocators(lpSimInput, lpPhysicsModuleOutputBuffer, lvfTimeStep,
                                                                    &mDetachedPartManager, &mDetachedWheelManager, &mRandom);
        }
        CgsDev::PerfMonCpu::StopMonitor(miUpdateIkAndDetachingPerfMon);

        CgsDev::PerfMonCpu::StartMonitor(miUpdateDetachedPartsPerfMon);
        mDetachedPartManager.Update(lpSimInput, lvfTimeStep);
        CgsDev::PerfMonCpu::StopMonitor(miUpdateDetachedPartsPerfMon);

        s32 liNumModels = 0;   // :808
        for (liBodyIndex = 0; liBodyIndex < static_cast<s32>(KU_MAX_DEFORMATION_MODELS); ++liBodyIndex)
        {
            if (mModelsAdded.IsBitSet(liBodyIndex))
            {
                ++liNumModels;
            }
        }
        CGS_ASSERT_AT(miNumUsedModels == liNumModels, "miNumUsedModels == liNumModels", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 817);

        CgsDev::PerfMonCpu::StopMonitor(miUpdatePerfMon);
        CgsDev::PerfMonCpu::StopMonitor(miTotalDeformationPerfMon);
    }

    // =============================================================================================
    // UpdatePostPhysics @0x82630420 (236; PS3 0x767800, 827) -- the post-physics conductor:
    //   StartMonitor(miTotalDeformationPerfMon); StartMonitor(miUpdatePostPhysicsPerfMon);
    //   sceneIface = physModOut->GetSceneInputInterface();
    //   SolvePenetration(ioStack, contacts);          (the two-pass positional solve + read-back)
    //   StartMonitor(miPostPhysicsUpdateModelsPerfMon);
    //     per live model: model.UpdatePostPhysics(sceneIface);
    //   StopMonitor;
    //   StartMonitor(miPostPhysicsUpdateDetachedPartsManPerfMon);
    //     mDetachedPartManager pool AddPartsToScene(sceneIface);
    //     mDetachedPartManager.UpdatePostPhysics(simOut, sceneIface, spyData, contacts);
    //     mDetachedWheelManager.UpdatePostPhysics(simOut, sceneIface);
    //   StopMonitor; StopMonitor; StopMonitor.
    // =============================================================================================
    void DeformationManager::UpdatePostPhysics(const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimOutput,
                                               PhysicsModuleIO::OutputBuffer* lpOutputBuffer,
                                               ContactSpy::ContactSpyData* lpContactSpyData,
                                               IOBufferStack* lpIOBufferStack,
                                               const PhysicsModuleIO::PotentialContactInterface* lpContacts)
    {
        CgsDev::PerfMonCpu::StartMonitor(miTotalDeformationPerfMon);
        CgsDev::PerfMonCpu::StartMonitor(miUpdatePostPhysicsPerfMon);

        // DWARF BrnDeformationManager.cpp:844 lists lpOutputInterface and its call; ARTIST makes the call
        // (0x82630478, GetDeformationOutputInterface 0x825A0128) and never reads the result.
        DeformationOutputInterface* lpOutputInterface = lpOutputBuffer->GetDeformationOutputInterface();

        // The module-output scene interface, through the same reinterpret seam the mounted
        // PhysicsModule::Update read-backs use (the storage member is opaque on the host).
        CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface =
            reinterpret_cast<CgsSceneManager::SceneManagerIO::InSceneUpdateInterface*>(
                lpOutputBuffer->GetSceneInputInterface());

        SolvePenetration(lpIOBufferStack, lpContacts);

        CgsDev::PerfMonCpu::StartMonitor(miPostPhysicsUpdateModelsPerfMon);
        for ( s32 liModel = mModelsAdded.GetFirstNonZeroBit(); liModel != -1;
              liModel = mModelsAdded.GetNextNonZeroBit(liModel) )
        {
            mpaModels[liModel].UpdatePostPhysics(lpSceneInterface);
        }
        CgsDev::PerfMonCpu::StopMonitor(miPostPhysicsUpdateModelsPerfMon);

        CgsDev::PerfMonCpu::StartMonitor(miPostPhysicsUpdateDetachedPartsManPerfMon);
        mDetachedPartManager.AddPartsToScene(lpSceneInterface);
        // ⭐ THE CAST IS GONE 2026-09-06 (contact-spy wave). This read
        // `reinterpret_cast<ContactSpyData*>(lpContactSpyData)` and was flagged "fork to
        // reconcile": the whole chain below it was declared over a PHANTOM
        // Deformation::ContactSpyData. Bodying PhysicalBodyPart::AddContactSpy made the pointer
        // load-bearing (it has to reach mHingedPartContactQueue by name), so the phantom was
        // retired and the chain now carries BrnPhysics::ContactSpy::ContactSpyData end to end.
        mDetachedPartManager.UpdatePostPhysics(lpSimOutput, lpSceneInterface,
                                               lpContactSpyData,
                                               lpContacts);
        mDetachedWheelManager.UpdatePostPhysics(lpSimOutput, lpSceneInterface);
        CgsDev::PerfMonCpu::StopMonitor(miPostPhysicsUpdateDetachedPartsManPerfMon);

        CgsDev::PerfMonCpu::StopMonitor(miUpdatePostPhysicsPerfMon);
        CgsDev::PerfMonCpu::StopMonitor(miTotalDeformationPerfMon);
    }

    // =============================================================================================
    // AddArticulatedJointContacts @0x825DB190 (162; PS3 0x739FAC, 566 -- names + asserts) -- drain
    // the articulated-joint (traffic cab/trailer) contact queue [12] into the penetration solver.
    // Per event: assert BOTH volume-instance owners are TRAFFIC_VEHICLE (:1033/:1034); map both
    // entity words to model indices (the same table lookups FindModelIndexByEntityID inlines,
    // with its own :701/:710 bounds asserts); stream "Failed to find deformation model for cab"
    // on a -1 (:1039/:1040, fire-and-continue -- the console adds the contact regardless);
    // AddVehicleContact(pointOnA, pointOnB, normal, cabModel, trailerModel).
    // Queue [12] is EMPTY offline (no articulated traffic on the junkyard path) -- a live,
    // empty walk.
    // =============================================================================================
    void DeformationManager::AddArticulatedJointContacts(PenetrationSolver* lpPenetrationSolver,
                                                         const PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface)
    {
        // DWARF :1017 / :1020. The length is re-read each time round (0x825DB400).
        s32 liEvent;
        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpArticulatedJointContacts =
            &lpPotentialContactsInterface->GetArticulatedJointQueue();

        for (liEvent = 0; liEvent < lpArticulatedJointContacts->GetLength(); ++liEvent)
        {
            const CgsSceneManager::SceneManagerIO::PotentialContact& lContact = lpArticulatedJointContacts->GetEvent(liEvent);   // :1026
            CgsSceneManager::EntityId lCabEntityId = lContact.muVolumeInstanceIdA.GetEntityId();       // :1030
            CgsSceneManager::EntityId lTrailerEntityId = lContact.muVolumeInstanceIdB.GetEntityId();   // :1031
            CGS_ASSERT_AT(lCabEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lCabEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1033);
            CGS_ASSERT_AT(lTrailerEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lTrailerEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1034);

            s32 liCabModelIndex = FindModelIndexByEntityID(lCabEntityId);           // :1036
            s32 liTrailerModelIndex = FindModelIndexByEntityID(lTrailerEntityId);   // :1037
            // The second message names the cab as well, and prints the cab's id (0x825DB368 / 0x825DB38C).
            CGS_ASSERT_STREAM_AT(liCabModelIndex != -1,
                                 "Failed to find deformation model for cab " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lCabEntityId) << "\n",
                                 CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1039);
            CGS_ASSERT_STREAM_AT(liTrailerModelIndex != -1,
                                 "Failed to find deformation model for cab " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lCabEntityId) << "\n",
                                 CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1040);

            lpPenetrationSolver->AddVehicleContact(lContact.mPointOnA, lContact.mPointOnB, lContact.mNormal,
                                                   liCabModelIndex, liTrailerModelIndex);
        }
    }

}
}

// ============================================================================
// FOLDED FROM BrnDeformationManager_wG12_VerifyPartIndices.cpp (wave G12) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// GameSource/Physics/DeformationManager/BrnDeformationManager_wG12_VerifyPartIndices.cpp
//
// DeformationManager::VerifyPartIndices -- the set-bit walk over mModelsAdded (the live-model
// slot mask), called every frame from PhysicsModule::Update, ::PostSceneUpdate and
// ::HandleGameActionsPostScene. THE LOOP BODY IS EMPTY ON PURPOSE: the console emits no call,
// no load and no store inside the walk, so whatever per-slot checking the debug build once did
// left no instruction behind. Do not invent one. In effect this is a no-op sweep.
// ============================================================================

namespace BrnPhysics
{
namespace Deformation
{
    void DeformationManager::VerifyPartIndices()
    {
        // GetFirstNonZeroBit/GetNextNonZeroBit return KI_INVALID_BITINDEX (-1) when there is
        // nothing left.
        for (s32 liModelIndex = mModelsAdded.GetFirstNonZeroBit();
             liModelIndex != CgsContainers::BitArray<28u>::KI_INVALID_BITINDEX;
             liModelIndex = mModelsAdded.GetNextNonZeroBit(liModelIndex))
        {
            // Empty on purpose -- see the banner.
            (void)liModelIndex;
        }
    }
}
}

// ============================================================================
// FOLDED FROM BrnDeformationManager_wG_ResetModelEvent.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// BrnPhysics::Deformation::DeformationManager -- the single-model RESET slice: the body-shop
// arm of PhysicsModule::HandleGameActionsPostScene calls it to reset one model's deformation.

namespace BrnPhysics
{
namespace Deformation
{
    // FLAG: the console has no branch after the `index == -1` assert and indexes the model pool
    // at -1, one model stride below the pool base. The assert is reproduced as-is; the wild read
    // that follows it is replaced by the early-out below, because a player reaches this path by
    // driving into a body shop with an entity that owns no deformation model.
    void DeformationManager::ProcessResetDeformationModelEvent(
            CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface,
            CgsSceneManager::EntityId lEntityId)
    {
        const s32 liModelIndex = FindModelIndexByEntityID(lEntityId);

        CGS_ASSERT_STREAM_AT(liModelIndex != -1, "Failed to find deformation model to deactivate", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 505);

        // No guard after the assert: ARTIST 0x82641D78 falls straight into the reset with the index as found (a PC
        // `return` on -1 was an invention). Zero time vector: the 0.0f literal at 0x82001CC0 splatted
        // (0x82641E08 `lfs`, 0x82641E10 `stfs`, `vspltw`), the raw -1 reset type the console passes (the enum names only
        // E_DEFORMATION_RESET_NONE == 0), flag clear, the manager's own generator.
        mpaModels[liModelIndex].ResetDeformation(
            lpSimInput, lpSceneInterface, &mDetachedPartManager, &mDetachedWheelManager,
            VecFloat(0.0f),
            static_cast<DeformationResetType>(-1), false, mRandom);
    }

    // ARTIST 0x82641E50 (export hole; named by ResetDeformation's caller xref).
    // The post-scene caller runs this sweep even when its game-action queue is empty.
    void DeformationManager::ProcessDebugResetDeformationModels(
            CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimInput,
            CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneInterface)
    {
        for (s32 liModelIndex = mModelsAdded.GetFirstNonZeroBit();
             liModelIndex != -1;
             liModelIndex = mModelsAdded.GetNextNonZeroBit(liModelIndex))
        {
            if (mpaModels[liModelIndex].ShouldResetDeformationNextUpdate())
            {
                // The time argument is VecFloat(0.0f): ARTIST loads 0.0f from 0x82001CC0 (lfs f31,0x1cc0(r10) @0x82641F18),
                // stores it and splats it (lvewx / spltw @0x82641F7C / 0x82641F84); DWARF lists no local for it.
                mpaModels[liModelIndex].ResetDeformation(
                    lpSimInput, lpSceneInterface, &mDetachedPartManager, &mDetachedWheelManager,
                    VecFloat(0.0f),
                    static_cast<DeformationResetType>(0), false, mRandom);
            }

            // 0x82641F90..FA0 reloads the pool and clears the request after the call.
            mpaModels[liModelIndex].ResetDeformationNextUpdate(false);
        }
    }
}
}

// FOLDED FROM BrnDeformationManager_Construct.cpp
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // CgsDev::PerfMonCpu::AddMonitor
#include "GameSource/Physics/DeformationManager/BrnDeformationDebugComponent.h"  // complete type for the static mDebugComponent

// ==================================================================================================
// BrnPhysics::Deformation::DeformationManager::Construct -- SPLIT OUT of BrnDeformationManager.cpp.
// BUILD-MECHANICS SPLIT ONLY: the body and its banner comment were MOVED verbatim, not retyped or
// re-derived. Same precedent as RaceCarPhysics_Construct.cpp / TrafficPhysics_Construct.cpp /
// BrnVehicleManager_Construct.cpp. PhysicsModule::Construct calls it every boot.
//
// Four of the symbols Construct needs are defined in BrnDeformationConstructShims.cpp:
//     DeformableObject_ConstructUpdatePerformanceMonitors
//     DeformableObject_ConstructUpdateIKAndLocatorsPerformanceMonitors
//     DeformableObject_ConstructPostPhysicsPerformanceMonitors
//     DeformationManager::mDebugComponent
//
// BrnDeformationManager.cpp is mounted as well, so re-merging is a plain move of this body and text.
// ==================================================================================================

namespace BrnPhysics
{
namespace Deformation
{
    // The Construct memset loop bounds (duplicated from BrnDeformationManager.cpp; `static const`
    // so each TU keeps its own copy -- no ODR surface). Values are the frozen-header array extents.




    // -----------------------------------------------------------------------------------
    // Construct  @0x82621510   [EXECUTED in goal trace]
    //
    // One-time manager construction: build the static debug component, construct the embedded
    // detached-part pool and detached-wheel manager, seed the private RNG, mark no models live + no
    // pool + no player, unmap every slot's global entity id, clear the race-car / traffic /
    // global-traffic index tables to -1, and register the ~24 CPU performance monitors in their
    // exact order.
    // -----------------------------------------------------------------------------------
    void DeformationManager::Construct()
    {
        mDebugComponent.Construct(this);

        mModelsAdded.Construct();
        mDetachedPartManager.Construct();
        mDetachedWheelManager.Construct();
        mRandom.Construct();

        mpaModels = 0;   // 0x8262177C
        for (u32 i = 0; i < KU_MAX_DEFORMATION_MODELS; ++i)   // DWARF :67
        {
            maGlobalEntityIDs[i].SetInvalid();
        }

        // Every index table starts at -1 == no model (0x8262179C..0x826217FC; DWARF :73 / :79 / :85).
        for (u8 lu8RaceCar = 0; lu8RaceCar < KI_MAX_NUM_RACE_CARS; ++lu8RaceCar)
        {
            ma8RaceCarToModelIndex[lu8RaceCar] = -1;
        }
        for (s32 lu8Traffic = 0; lu8Traffic < KI_MAX_NUM_PHYSICAL_TRAFFIC; ++lu8Traffic)
        {
            ma8TrafficToModelIndex[lu8Traffic] = -1;
        }
        for (u32 luGlobalTraffic = 0; luGlobalTraffic < KI_MAX_TOTAL_TRAFFIC; ++luGlobalTraffic)
        {
            ma8GlobalTrafficToModelIndex[luGlobalTraffic] = -1;
        }

        miNumUsedModels          = 0;
        miPlayerModelIndex       = -1;
        miLastBodyToHaveIKUpdate = 0;

        // Register the CPU performance monitors in console order (page 15, minimum 0, budget
        // 10.0 ms, scaled).
        miTotalDeformationPerfMon                                = CgsDev::PerfMonCpu::AddMonitor("Total deformation",            CgsDev::E_PMP_15, false, 10.0f, true);
        miPostSceneUpdatePerfMon                                 = CgsDev::PerfMonCpu::AddMonitor("  Post scene update",          CgsDev::E_PMP_15, false, 10.0f, true);
        miUpdateSensorDisplPerfMon                               = CgsDev::PerfMonCpu::AddMonitor("  Update sensor displ.",       CgsDev::E_PMP_15, false, 10.0f, true);
        miUpdatePerfMon                                          = CgsDev::PerfMonCpu::AddMonitor("  Update",                     CgsDev::E_PMP_15, false, 10.0f, true);
        miUpdateModelsPerfMon                                    = CgsDev::PerfMonCpu::AddMonitor("     Update models",           CgsDev::E_PMP_15, false, 10.0f, true);
        DeformableObject::ConstructUpdatePerformanceMonitors();
        miUpdateIkAndDetachingPerfMon                            = CgsDev::PerfMonCpu::AddMonitor("     Upd.IK & detaching",      CgsDev::E_PMP_15, false, 10.0f, true);
        DeformableObject::ConstructUpdateIKAndLocatorsPerformanceMonitors();
        miUpdateDetachedPartsPerfMon                             = CgsDev::PerfMonCpu::AddMonitor("    Update detached parts",    CgsDev::E_PMP_15, false, 10.0f, true);
        miUpdateSkinnedJointsPerfMon                             = CgsDev::PerfMonCpu::AddMonitor("    Update skinned joints",    CgsDev::E_PMP_15, false, 10.0f, true);
        miUpdatePostPhysicsPerfMon                               = CgsDev::PerfMonCpu::AddMonitor("  Post physics update",        CgsDev::E_PMP_15, false, 10.0f, true);
        miPostPhysicsUpdateModelsPerfMon                         = CgsDev::PerfMonCpu::AddMonitor("     Update Models",           CgsDev::E_PMP_15, false, 10.0f, true);
        DeformableObject::ConstructPostPhysicsPerformanceMonitors();
        miPostPhysicsUpdateDetachedPartsManPerfMon               = CgsDev::PerfMonCpu::AddMonitor("     Update Detached Parts Man", CgsDev::E_PMP_15, false, 10.0f, true);
        miPostPhysicsProcessJointSpiesPerfMon                    = CgsDev::PerfMonCpu::AddMonitor("     Process Joint Spies",     CgsDev::E_PMP_15, false, 10.0f, true);
        miPostPhysicsUpdateAddContactsToPenSolverPerfMon         = CgsDev::PerfMonCpu::AddMonitor("       Add conts to PenSlvr",  CgsDev::E_PMP_15, false, 10.0f, true);
        miPostPhysicsUpdateSolvePenetrationPerfMon               = CgsDev::PerfMonCpu::AddMonitor("       Solve Penetrations",    CgsDev::E_PMP_15, false, 10.0f, true);
        miPostPhysicsUpdateReadTransformsFromPenSolverPerfMon    = CgsDev::PerfMonCpu::AddMonitor("       Read from Pen Solver",  CgsDev::E_PMP_15, false, 10.0f, true);
        miFixUpRaceCarTrafficContact                             = CgsDev::PerfMonCpu::AddMonitor("Fixup RaceCar Traf contact",   CgsDev::E_PMP_15, false, 10.0f, true);

        if (giTrace == -1)   // 0x82621AE8..0x82621AF8 (PS3 :124..:126)
        {
            giTrace = 0;
        }
    }

    // ==================================================================================================
    // DeformationManager::_AssertLayout -- NOT A GAME FUNCTION. Never called; nothing but
    // static_asserts. Added 2026-08-04 (task #141). DeformationManager had NO layout gate of any
    // kind, which is exactly how a FOUR-byte `::RigidBodyId` stand-in (BrnCommonTypes.h:28) sat in
    // the EIGHT-byte mWorldRigidBodyId seat without a single check firing.
    //
    // ⛔⛔ HOMED HERE, DELIBERATELY, AND THE REASON IS THE WHOLE POINT OF THE GATE.
    // It was first written into BrnDeformationManager.cpp -- which is UNMOUNTED (this very file's
    // banner above records the measured 25-unresolved trial link, and build_game_exe.bat carries it
    // only as a `rem`). A gate in an unmounted TU is not compiled, so it cannot fail. The tamper
    // test below caught it passing WITH the defect in place. This TU is mounted, so this gate runs.
    // ⚠️ If BrnDeformationManager.cpp is ever mounted, this stays here -- two definitions would be
    // a duplicate symbol.
    //
    // ⚠️ ADJACENCY (prev + sizeof(prev)) AGAINST THE CONSOLE OFFSETS, NEVER A TOTAL sizeof.
    // A total-size assert on this pointer-bearing, over-aligned class is absorbed by padding and by
    // the members that widen on x64, and would be green with the defect present.
    //
    // ⭐⭐ EVERY TERM IS `sizeof(DeformationManager::<member>)`, NEVER `sizeof(<Type>)`.
    // The first draft spelled the types (`sizeof(CgsPhysics::RigidBodyId)`) and was therefore
    // INVARIANT under the defect -- re-typing the member could not move an assert that names the
    // type directly. Such a gate only restates the header back to itself.
    //
    // Console offsets, all attested in committed asm notes:
    //   mModelsAdded       @ +75904   BrnDeformationDebugComponent.cpp:736
    //   mpaModels          @ +76032   BrnDeformationManager_Contacts.cpp:13, DebugComponent.cpp:737
    //   miNumUsedModels    @ +76036   this file, Construct
    //   miPlayerModelIndex @ +76040   this file, Construct
    // ⚠️ BrnDeformationManager_Contacts.cpp:16 also claims "the mModelsAdded words @ +18976".
    // That value is IMPOSSIBLE and is deliberately NOT used: it sits below mDetachedPartManager
    // (+48112), which PRECEDES mModelsAdded in DWARF member order (:360 vs :362). +75904 is the
    // only value consistent with both the member order and the attested mpaModels seat.
    //
    // Every member below is host-stable (no pointer participates), so the console arithmetic is
    // valid arithmetic on the x64 host too. mpaModels itself is only ever the RESULT of the chain,
    // never a term -- it is a pointer and widens.
    //
    // ⭐ TAMPER-TESTED 2026-08-04, and the FIRST version PASSED that test -- i.e. it was worthless
    // -- for both reasons above. Re-pointing mWorldRigidBodyId at the 4-byte `::RigidBodyId`
    // stand-in now fails the build on BOTH of the last two asserts (the size one and the
    // adjacency one, 76024 + 4 == 76028 != 76032): a real gate fails in a cascade.
    // ⛔ If you edit this function, re-run that tamper test. A gate that has never been made to
    // fail is not a gate.
    // ==================================================================================================
    void DeformationManager::_AssertLayout()
    {
        // mModelsAdded is one 64-bit BitArray field (CgsBitArray.h:22, 28 bits -> 1 field).
        CGS_STATIC_ASSERT((75904u + sizeof(((DeformationManager*)0)->mModelsAdded) == 75912u),
                      "DeformationManager: maGlobalEntityIDs must abut mModelsAdded at +75912");

        // 28 scene-entity ids, 4 bytes each.
        CGS_STATIC_ASSERT((sizeof(((DeformationManager*)0)->maGlobalEntityIDs) == 112u),
                      "DeformationManager: maGlobalEntityIDs is 28 * 4 bytes");
        CGS_STATIC_ASSERT((75912u + sizeof(((DeformationManager*)0)->maGlobalEntityIDs) == 76024u),
                      "DeformationManager: mWorldRigidBodyId must abut maGlobalEntityIDs at +76024");

        // ⭐ THE LOAD-BEARING PAIR. The rigid-body handle packs the owning EntityId in the HIGH
        // dword and the body index in the LOW dword (CgsRigidBody.h:3-5), so a 4-byte seat keeps
        // the index and discards the owning entity with no diagnostic at all. These are the two
        // asserts the 4-byte stand-in must fail.
        CGS_STATIC_ASSERT((sizeof(((DeformationManager*)0)->mWorldRigidBodyId) == 8u),
                      "DeformationManager: mWorldRigidBodyId is EIGHT bytes -- it is "
                      "CgsPhysics::RigidBodyId, not the 4-byte BrnCommonTypes.h stand-in");
        CGS_STATIC_ASSERT((76024u + sizeof(((DeformationManager*)0)->mWorldRigidBodyId) == 76032u),
                      "DeformationManager: mpaModels sits at its attested +76032 ONLY if "
                      "mWorldRigidBodyId is 8 bytes; at 4 the chain lands on +76028");
    }
}
}

// FOLDED FROM BrnDeformationManager_ContactBridges.cpp
// ============================================================================
// GameSource/Physics/DeformationManager/BrnDeformationManager_ContactBridges.cpp
//
// BrnPhysics::Deformation::DeformationManager -- the contact-BRIDGE slice consumed by
// PhysicsModule::BridgeContactsToSimulation @0x825A99E8.
// Slice TU: home BrnDeformationManager.cpp / the _Contacts group is still unmounted (its
// SolvePenetration / UpdateTriangleCache tail carries ~19 unresolved of its own). Fold back
// when the home mounts.
//
// CONTENTS:
//   * ReadPotentialVehicleWorldContact @0x82604590 -- moved from
//     BrnDeformationManager_Contacts.cpp (this TU is mounted; that one is not); rewritten on
//     DWARF's locals, with the "Un-normalised" tripwire as the console's streamed
//     IsZero(Magnitude(n) - 1, 0.01) assert (round 39).
//   * FindModelIndexByGlobalEntityID @0x825B45B0 -- MOVED VERBATIM (same reason; callee of
//     the above).
//   * ReadPotentialContact @0x826053F8 -- reconstructed from the
//     BURNOUT_X360_ARTIST.XEX asm with the PS3 DecFIGS out-of-line body @0x6F048C as the
//     structural oracle (debug names lPotentialContact/lContactId/lpSimInput,
//     liModelIndexA/B from its baked asserts).
//   * BridgeBodyPartCarContactsToSimulation @0x825DD7D0 + BridgeDetachedWheelCar-
//     ContactsToSimulation -- REAL (landed 2026-09-20; 348/392 console lines each). They
//     drain the two DETACHED part/wheel-vs-car potential-contact queues into the
//     simulation's add-contact queue.
//   * AddRaceCarBodyPartPair @0x82605928 + AddHingedBodyPartPairs @0x82605A98 -- REAL.
//     AddRaceCarWheelPair @0x82605BE8 is a NAMED GATE (one missing cylinder-vs-box appender).
//
// This TU is LIVE: PhysicsModule::Update @0x825B0640 is a real body and the three pair feeders
// run every frame from VehicleManager::StartVehicleContactGeneration.
// ============================================================================

#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint / gxMessageFilterFlags (the boot gates)

#include "GameShared/GameClasses/Core/CgsAssert.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"             // PotentialContact
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h" // DeformableObject (+ DeformationSensor)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"              // VehiclePhysics (GetTransform + the timer bank)
#include "rw/math/vpu/vector3_operation.h"                                                // Normalize / IsValid
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsPrimitivePairListBuilder.h" // PrimitivePairListBuilder::AddPrimitivePair (+ CgsGeometric::Box)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"     // IKBodyPart::GetPartPoolIndex (the hinged-panel walk)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.h"  // PhysicalWheel::GetVolumeInstanceId (the detached-wheel bridge)
#include "GameShared/GameClasses/Geometric/Primitives/CgsCylinder.h"                     // CgsGeometric::Cylinder (AddRaceCarWheelPair's wheel primitive)
#include <cstdlib>                                                                        // getenv (the opt-in [wheel-car] witness)
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"            // PotentialContactInterface::GetDetached*Queue (the two drained queues)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"                // InputBuffer::GetAddContactQueue
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"               // InAddPotentialContact (the queued record)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                            // EntityId::Set (the proxy-body id pack)

namespace BrnPhysics
#define CGS_ARTIST_BRNCONTACTID_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\ContactSpies/BrnContactId.h"
#define CGS_ARTIST_BRNDEFORMATIONMANAGER_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/BrnDeformationManager.h"
{
namespace Deformation
{
    namespace
    {
        // Owner byte of a packed VolumeInstanceId (bits [56..63]; see the _Contacts TU banner).
        inline u32 GetVolumeInstanceOwner(const CgsSceneManager::VolumeInstanceId& lrId)
        {
            return static_cast<u32>(lrId.muId >> 56) & 0xFFu;
        }

        // Race-car / total-traffic index bounds (FindModelIndexByGlobalEntityID asserts).
        const u32 KU_OWNER_RACECAR         = 1;      // BrnWorld::E_ENTITYTYPE_RACECAR
        const u32 KU_OWNER_TRAFFIC_VEHICLE = 2;      // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
        const u32 KU_MAX_NUM_RACE_CARS     = 8;      // Vehicle::ku8MaxNumRaceCars
        const u32 KU_MAX_TOTAL_TRAFFIC     = 0x258;  // BrnTraffic::KU_MAX_TOTAL_TRAFFIC (600)

        // The two contact-BRIDGE owner sets and pool bounds (the bodies' own assert strings).
        const u32 KU_OWNER_RACECAR_DEFORMABLE_PART_BRNDEFORMATIONMANAGER = 6;   // BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART
        const u32 KU_OWNER_TRAFFIC_DEFORMABLE_PART_BRNDEFORMATIONMANAGER = 7;   // BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART
        const u32 KU_OWNER_DETACHED_RACECAR_WHEEL  = 9;   // BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL
        const u32 KU_OWNER_DETACHED_TRAFFIC_WHEEL  = 10;  // BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL

        // The PROXY ("dummy car") owners the two bridges retarget the car's handling body onto
        // before handing the contact to the simulation. Same retarget PropManager::
        // RoutePropVsRaceCarContactToDummyCar performs for a prop-vs-car contact.
        const u32 KU_OWNER_PROP_COLLISION_RACECAR  = 11;  // BrnWorld::E_ENTITYTYPE_PROP_COLLISION_RACECAR
        const u32 KU_OWNER_PROP_COLLISION_TRAFFIC  = 12;  // BrnWorld::E_ENTITYTYPE_PROP_COLLISION_TRAFFIC

        const u32 KU_MAX_DETACHED_PARTS      = 0x32;   // 50   (`cmplwi r31, 0x32`)
        const u32 KU_MAX_DETACHED_WHEELS     = 0x70;   // 112  (`cmplwi r31, 0x70`)
        // The model-pool bound (0x1C == 28) is the namespace-scope
        // BrnPhysics::Deformation::KU_MAX_DEFORMATION_MODELS homed by BrnDeformationState.h --
        // not re-declared here (a file-local copy makes every use ambiguous).
    }
}
}

// The detached-wheel bridge's maximum tolerated penetration before it rebuilds the
// contact off the car's own body axis: DWARF BrnDeformationManager.cpp:2435
// `const VecFloat KF_MAX_PENETRATION_FIX_PER_FRAME` at global scope (the dump's `namespace ::`), a broadcast vector
// filled by a start-up thunk
// (ARTIST _cinit 0x82CD188C, thunk 0x82C5D268: lfs flt_82002138 == 0.0099999998f, vspltw, stvx128 -> 0x82FB8240),
// read by BridgeDetachedWheelCarContactsToSimulation 0x825DDD48. ("KF_MAX_WHEEL_PENETRATION" was a name made up
// from its use.)
const VecFloat KF_MAX_PENETRATION_FIX_PER_FRAME(0.0099999998f);

namespace BrnPhysics
{
namespace Deformation
{
    namespace
    {
        // Pair-builder feeder constants, read off the three bodies' asm.
        const f32 KF_PART_VS_CAR_CONTACT_PADDING  = 0.5f;   // flt_82001DA0 @0x82605A88
        const f32 KF_WHEEL_VS_CAR_CONTACT_PADDING = 0.5f;   // flt_82001DA0 @0x82605DFC
        const s32 KI_MAX_PARTS_PER_MODEL          = 50;     // `cmpwi r26, 0x32` (maPartStates[50])
    }

    // ==========================================================================================
    // ReadPotentialVehicleWorldContact @ 0x82604590   (DWARF BrnDeformationManager.cpp:1164; locals
    // lInverseVehicleTransform :1166, liModelIndexA :1167, lSensor :1193, lStrStream :1196)
    //
    // Route one potential VEHICLE-vs-WORLD contact into the owning car's deformation sensor. The
    // asm: validity-gate the contact (assert + ignore if any lane of the normal is NaN); look up
    // the car's model slot from muVolumeInstanceIdA's entity; assert the owner tags (A == racecar /
    // traffic, B == world); fetch the model's deformation sensor for that volume instance and the
    // model's inverse (world -> model) transform; assert the normal is normalised; then
    // DeformationSensor::ValidateAndAddContact with no other vehicle / other sensor.
    // ==========================================================================================
    void DeformationManager::ReadPotentialVehicleWorldContact(
        const CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact,
        BrnPhysics::ContactId lContactId,
        CgsPhysics::PhysicsSimulationIO::InputBuffer* /*lpSimInput*/)
    {
        Matrix44Affine lInverseVehicleTransform;
        s32 liModelIndexA;

        // Initial validity gate on the contact NORMAL (+0x20): 0x826045AC addi r25,r23,0x20 ;
        // 0x826045BC lvx128 ; lanes 0/1/2 self-compared (vcmpeqfp.) -- any NaN lane asserts and
        // the contact is ignored. The same r25 feeds the |n|^2 tripwire (0x8260473C) and the
        // streamed normal (0x82604888); PS3 0x73A884 `li r0,0x20 ; lvx v1,lPotentialContact,r0`.
        if (!rw::math::vpu::IsValid(lPotentialContact.mNormal))
        {
            CGS_FAIL_AT("Invalid contact added to deformation. Ignoring...\n", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1173);
            return;
        }

        // The model lookup keys off muVolumeInstanceIdA's entity id (the high dword of the packed
        // 64-bit id): 0x82604650 ld r11,0x30(r23) ; rldicl r11,r11,32,32 -> FindModelIndexByGlobalEntityID.
        liModelIndexA = FindModelIndexByGlobalEntityID(lPotentialContact.muVolumeInstanceIdA.GetEntityId());
        if (liModelIndexA == -1)
        {
            CGS_FAIL_AT("liModelIndexA != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1179);
            return;
        }

        // Owner-tag tripwires (non-gating): A must be a racecar / traffic vehicle, B must be world
        // (0x826046A0 / 0x826046E0: ld ; rldicl 32 ; srwi 24 = the entity id's owner byte).
        CGS_ASSERT_AT(lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ||
                      lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                   "lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                   "lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1189);
        CGS_ASSERT_AT(lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD,
                   "lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1190);

        // The car's deformation sensor for the contacted volume instance (0x82604728), then the
        // model's inverse (world -> model) transform handed to ValidateAndAddContact (the PS3
        // body's own argument is named lInverseVehicleTransform).
        DeformationSensor& lSensor =
            mpaModels[liModelIndexA].GetDeformationSensorFromVolumeInstance(lPotentialContact.muVolumeInstanceIdA);
        mpaModels[liModelIndexA].GetInverseTransform(lInverseVehicleTransform);

        // Normalised-normal tripwire (non-gating): ARTIST 0x826047E4..0x82604860 is
        // IsZero(Magnitude(n) - 1.0, 0.01) (0.01f from 0x82002138); the streamed message is
        // "Un-normalised vehicle-world contact: " << normal << "\n" << "Car transform: " << the car's
        // transform (0x82604888..0x82604904, five operator<< calls).
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsZero(rw::math::vpu::Magnitude(lPotentialContact.mNormal) - rw::math::vpu::GetVecFloat_One(), 0.01f),
                   "Un-normalised vehicle-world contact: " << lPotentialContact.mNormal << "\n" << "Car transform: " <<
                   mpaModels[liModelIndexA].GetVehiclePhysics()->ExternallySimulatedBody::GetTransform(), CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1198);

        // A vehicle-world contact has no other vehicle and no other sensor.
        lSensor.ValidateAndAddContact(lInverseVehicleTransform, lPotentialContact, lContactId, 0, 0);
    }

    // FindModelIndexByGlobalEntityID @ 0x825B45B0: header-inline now (BrnDeformationManager.h, beside
    // FindModelIndexByEntityID); its asserts cite that header (:730 / :736 / :745).

    // ==========================================================================================
    // ReadPotentialContact @ 0x826053F8   (NEW this wave; PS3 DecFIGS 0x6F048C)
    //
    // Route one potential VEHICLE-vs-VEHICLE contact into car A's deformation sensor (with car B
    // supplied as the "other" vehicle/sensor pair), then -- if the sensor accepted it -- clear
    // BOTH cars' contact cool-down lane. The asm:
    //   * owner tripwire :1872 (both owners racecar / traffic; fire-and-continue);
    //   * model lookups through FindModelIndexByEntityID (the PHYSICAL-id tables -- the PS3
    //     inlines its racecar/traffic table reads with bounds asserts h:701/h:710);
    //   * :1885/:1886 -1 tripwires (fire-and-continue);
    //   * the inlined world->model-A affine inverse (see BuildWorldToModel above) handed to
    //     DeformationSensor::ValidateAndAddContact as its transform argument;
    //   * sensors resolved through GetDeformationSensorFromVolumeInstance (out-of-line on the
    //     X360 @0x825B2xxx; the PS3 inlines its spec-count/wheel-map remap, h:1041/:1050/:1051);
    //   * on acceptance: `vrlimi128 v0, v127(zero), 4, 0` at BOTH cars' vehicle-physics
    //     +4192 (X360) / the vperm<0,5,2,3> zero-merge at +4176 (PS3) == zero the Y lane of
    //     mvTimeStandingStill_CoolDown_TimeWithoutTraction_TimeWithTraction -- the
    //     "TimeSinceLastRaceCarContact cool-down" reset the declaration's own banner names.
    // ==========================================================================================
    // ⛔ THE UNUSED lpSimInput IS FAITHFUL -- DO NOT "FIX" IT (verified 2026-08-29).
    // A 2026-08-29 lead read the commented-out parameter as a dropped side effect and named it
    // the cause of the empty traffic contact queue. It is not. On the X360 this is a THREE-
    // argument function: the prologue saves r3/r4/r5 only (`mr r30,r4` @0x8260540C, `mr r28,r3`
    // @0x82605414, `mr r25,r5` @0x82605418), and across all 135 instructions r6 is never read --
    // the single later use of the saved r5 is `mr r6,r25` @0x826055B0, the ContactId going into
    // ValidateAndAddContact. The declaration keeps the parameter because the DWARF and every
    // sibling Read*/Bridge* in this family carry it; the body has nothing to do with it.
    // ⇒ The race-car-vs-traffic loss is NOT here. See the retraction in
    // BrnPhysicsModuleBridgeFunctions.cpp's ProcessContactSpy banner for what it actually is.
    void DeformationManager::ReadPotentialContact(
        const CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact,
        BrnPhysics::ContactId lContactId,
        CgsPhysics::PhysicsSimulationIO::InputBuffer* /*lpSimInput: never read (0x826053FC..0x82605418 keep r3 / r4 / r5)*/)
    {
        CGS_ASSERT_AT(( lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE) &&
                      ( lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE ),
                   "( lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                   "lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE) && "
                   "( lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                   "lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1872);

        // DWARF :1874..:1879. Both ids are the physics (handling body) ids here.
        s32 liModelIndexA = FindModelIndexByEntityID(lPotentialContact.muVolumeInstanceIdA.GetEntityId());
        s32 liModelIndexB = FindModelIndexByEntityID(lPotentialContact.muVolumeInstanceIdB.GetEntityId());
        CGS_ASSERT_AT(liModelIndexA != -1, "liModelIndexA != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1885);
        CGS_ASSERT_AT(liModelIndexB != -1, "liModelIndexB != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1886);

        DeformableObject* lpOtherVehicleBody = &mpaModels[liModelIndexB];
        Matrix44Affine lInverseTransformA;
        mpaModels[liModelIndexA].GetInverseTransform(lInverseTransformA);   // before the first sensor call, 0x82605520..0x8260558C
        DeformationSensor* lpOtherDeformationSensor =
            &lpOtherVehicleBody->GetDeformationSensorFromVolumeInstance(lPotentialContact.muVolumeInstanceIdB);
        DeformationSensor* lpSensorA =
            &mpaModels[liModelIndexA].GetDeformationSensorFromVolumeInstance(lPotentialContact.muVolumeInstanceIdA);

        bool lbWillCollide = lpSensorA->ValidateAndAddContact(lInverseTransformA, lPotentialContact, lContactId,
                                                              lpOtherVehicleBody, lpOtherDeformationSensor);   // DWARF :1896
        if (lbWillCollide)
        {
            mpaModels[liModelIndexA].ResetCoolDown();
            mpaModels[liModelIndexB].ResetCoolDown();
        }
    }

    // =================================================================================================
    // DeformationManager::BridgeBodyPartCarContactsToSimulation
    //
    // Drain custom potential-contact queue [3] -- DETACHED body part vs car -- into the simulation's
    // add-contact queue. Live every frame from PhysicsModule::BridgeContactsToSimulation, which is
    // itself reached every frame from PhysicsModule::Update.
    //
    // Per queued contact, in the console's order:
    //   * an 80-byte stack copy of the record (the console's ten-doubleword copy loop);
    //   * the three material constants (0.5 / 0.5 / 0.5, all from one float);
    //   * owner tripwires -- A is a racecar/traffic DEFORMABLE PART (:2366), B is a racecar/
    //     traffic vehicle (:2369) -- and the part-slot bound muPolyTagA < 50 (:2373);
    //   * the pool gate: an unused part slot SKIPS the contact entirely (the whole tail sits
    //     inside `if (IsPartIndexUsed)`);
    //   * the event's A-side id <- the part's own packed 64-bit handle, read whole from +0x1D0;
    //   * mIDB <- the contacted car model's PROXY body id (see BuildProxyCarBodyId), reached
    //     through muPolyTagB with the model-slot bound (:2381), the bit-array index tripwire
    //     and the mModelsAdded live-slot tripwire (:2382);
    //   * the geometry: normal NEGATED into the event (the console's sign-bit splat over all
    //     four lanes), and a CROSSED (penetrating) pair collapsed -- if dot3(mPointOnB - mPointOnA,
    //     mNormal) is negative the event's mPointOnB is replaced by mPointOnA (threshold 0.0f);
    //   * muTag <- the event index tagged with this queue's owner byte, 0x03000000, behind the
    //     ContactId range tripwire (BrnContactId.h:122);
    //   * the queue-headroom tripwire (:2412) then the bounds-gated AddEventSafe.
    // =================================================================================================
    void DeformationManager::BridgeBodyPartCarContactsToSimulation(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const BrnPhysics::PhysicsModuleIO::InputBuffer* /*lpInputBuffer: never read, ARTIST keeps r3 / r4 / r6 only*/,
        PhysicsModuleIO::PotentialContactInterface* lpContactInterface)
    {
        // DWARF :2350..:2353.
        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpDetachedPartCarContactQueue =
            &lpContactInterface->GetDetachedBodyPartCarQueue();
        CgsSceneManager::SceneManagerIO::PotentialContact lContact;
        s32 liNumEvents = lpDetachedPartCarContactQueue->GetLength();

        for (s32 liI = 0; liI < liNumEvents; ++liI)
        {
            CgsPhysics::PhysicsSimulationIO::InAddPotentialContact lAddContactEvent;

            lContact = lpDetachedPartCarContactQueue->GetEvent(liI);
            lAddContactEvent.mDynamicFriction = 0.5f;   // 0x82001DA0
            lAddContactEvent.mStaticFriction  = 0.5f;
            lAddContactEvent.mRestitution     = 0.5f;

            CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART ||
                          lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART,
                       "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || "
                       "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2366);
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ||
                          lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                       "lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2369);
            CGS_ASSERT_AT(lContact.muPolyTagA < KU_MAX_DETACHED_PARTS,
                       "lContact.muPolyTagA < KU_MAX_DETACHED_PARTS", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2373);
            if (!mDetachedPartManager.IsPartIndexUsed(lContact.muPolyTagA))
            {
                continue;
            }

            PhysicalBodyPart* lpPart = mDetachedPartManager.GetPartFromIndex(static_cast<u16>(lContact.muPolyTagA));   // DWARF :2379
            lAddContactEvent.mIDA = lpPart->GetRigidBodyId().GetBaseRigidBodyID();
            CGS_ASSERT_AT(lContact.muPolyTagB < KU_MAX_DEFORMATION_MODELS,
                       "lContact.muPolyTagB < BrnPhysics::Deformation::KU_MAX_DEFORMATION_MODELS", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2381);
            CGS_ASSERT_AT(mModelsAdded.IsBitSet(lContact.muPolyTagB),
                       "mModelsAdded.IsBitSet(lContact.muPolyTagB)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2382);

            // The event names the car's prop-collision proxy body, not its handling body (owner 1 -> 11, 2 -> 12).
            lAddContactEvent.mIDB = mpaModels[lContact.muPolyTagB].GetHandlingBodyID();
            if (lAddContactEvent.mIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
            {
                lAddContactEvent.mIDB.Set(BrnWorld::E_ENTITYTYPE_PROP_COLLISION_RACECAR,
                                          lAddContactEvent.mIDB.GetEntityId().GetEntityIndex(), 0, 0, 0);
            }
            else
            {
                CGS_ASSERT_AT(lAddContactEvent.mIDB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                           "lAddContactEvent.mIDB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2392);
                lAddContactEvent.mIDB.Set(BrnWorld::E_ENTITYTYPE_PROP_COLLISION_TRAFFIC,
                                          lAddContactEvent.mIDB.GetEntityId().GetEntityIndex(), 0, 0, 0);
            }

            // A pair that already penetrates along the normal is sent as one point (0x825DDC50..0x825DDC64).
            lAddContactEvent.mNormal = -lContact.mNormal;
            f32 lfSeparation = rw::math::vpu::Dot(lContact.mPointOnB - lContact.mPointOnA, lContact.mNormal);   // DWARF :2398
            if (lfSeparation < 0.0f)
            {
                lContact.mPointOnB = lContact.mPointOnA;
            }

            ContactId lContactId;   // DWARF :2405
            lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_DETACHED_BODYPART_WITH_CAR, liI, 0);

            lAddContactEvent.mPointOnA = lContact.mPointOnA;
            lAddContactEvent.mPointOnB = lContact.mPointOnB;
            lAddContactEvent.muTag     = lContactId;

            CGS_ASSERT_AT(lpSimModuleInputBuffer->GetAddContactQueue()->GetLength() + 1 < lpSimModuleInputBuffer->GetAddContactQueue()->GetMaxLength(),
                       "lpSimModuleInputBuffer->GetAddContactQueue()->GetLength() + 1 < "
                       "lpSimModuleInputBuffer->GetAddContactQueue()->GetMaxLength()", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2412);
            lpSimModuleInputBuffer->GetAddContactQueue()->AddEventSafe(lAddContactEvent);
        }
    }

    // =================================================================================================
    // DeformationManager::BridgeDetachedWheelCarContactsToSimulation
    //
    // The detached-WHEEL sibling of the body above: drain custom potential-contact queue [4] into
    // the simulation's add-contact queue. Live every frame from the same caller. Same shape as the
    // part bridge with four differences, all console-attested:
    //   * the owner set on side A is DETACHED_RACECAR_WHEEL / DETACHED_TRAFFIC_WHEEL (:2458) and
    //     the slot bound is muPolyTagA < 112 (:2465);
    //   * the slot lookup is DetachedWheelManager::IsSlotUsed / GetWheel; the console calls
    //     IsSlotUsed TWICE -- once as the gate, once as GetWheel's own inlined tripwire
    //     (BrnDetachedWheelManager.h:114) -- and the A-side id is the wheel's packed handle,
    //     read whole from +0x70;
    //   * the materials are 0.9 / 0.5 / 0.8, not the part bridge's 0.5 / 0.5 / 0.5;
    //   * instead of collapsing a separating pair, a DEEPLY penetrating one is REBUILT: when the
    //     separation is worse than -0.01, the contact normal is replaced by the car's own body
    //     RIGHT axis (mTransform.xAxis of the model's vehicle physics) signed to agree with the
    //     original normal, the depth is clamped to 0.01, and mPointOnB is re-derived as
    //     mPointOnA - normal*depth. This is what stops a wheel that has ended up inside a car
    //     from being pushed out along a garbage mesh normal.
    //   ⚠️ Note the model-slot leg carries NO KU_MAX_DEFORMATION_MODELS assert of its own here
    //     (the part bridge's :2381) -- only the bit-array index tripwire. Reproduced as issued.
    // =================================================================================================
    void DeformationManager::BridgeDetachedWheelCarContactsToSimulation(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const BrnPhysics::PhysicsModuleIO::InputBuffer* /*lpInputBuffer: never read*/,
        PhysicsModuleIO::PotentialContactInterface* lpContactInterface)
    {
        // DWARF :2442..:2445.
        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpDetachedWheelCarContactQueue =
            &lpContactInterface->GetDetachedWheelCarQueue();
        CgsSceneManager::SceneManagerIO::PotentialContact lContact;
        s32 liNumEvents = lpDetachedWheelCarContactQueue->GetLength();

        for (s32 liI = 0; liI < liNumEvents; ++liI)
        {
            CgsPhysics::PhysicsSimulationIO::InAddPotentialContact lAddContactEvent;

            lContact = lpDetachedWheelCarContactQueue->GetEvent(liI);
            lAddContactEvent.mRestitution     = 0.80000001f;   // 0x8208F9C8
            lAddContactEvent.mDynamicFriction = 0.5f;          // 0x82001DA0
            lAddContactEvent.mStaticFriction  = 0.89999998f;   // 0x82005450

            CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL ||
                          lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL,
                       "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || "
                       "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2458);
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ||
                          lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || "
                       "lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2461);
            CGS_ASSERT_AT(lContact.muPolyTagA < KU_MAX_DETACHED_WHEELS,
                       "lContact.muPolyTagA < KU_MAX_DETACHED_WHEELS", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2465);
            if (!mDetachedWheelManager.IsSlotUsed(static_cast<u16>(lContact.muPolyTagA)))
            {
                continue;
            }

            const PhysicalWheel* lpWheel = mDetachedWheelManager.GetWheel(static_cast<u16>(lContact.muPolyTagA));   // DWARF :2471
            lAddContactEvent.mIDA = lpWheel->GetVolumeInstanceId().muId;
            CGS_ASSERT_AT(mModelsAdded.IsBitSet(lContact.muPolyTagB),
                       "mModelsAdded.IsBitSet(lContact.muPolyTagB)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2473);

            // The event names the car's prop-collision proxy body, not its handling body (owner 1 -> 11, 2 -> 12).
            lAddContactEvent.mIDB = mpaModels[lContact.muPolyTagB].GetHandlingBodyID();
            if (lAddContactEvent.mIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
            {
                lAddContactEvent.mIDB.Set(BrnWorld::E_ENTITYTYPE_PROP_COLLISION_RACECAR,
                                          lAddContactEvent.mIDB.GetEntityId().GetEntityIndex(), 0, 0, 0);
            }
            else
            {
                CGS_ASSERT_AT(lAddContactEvent.mIDB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                           "lAddContactEvent.mIDB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2483);
                lAddContactEvent.mIDB.Set(BrnWorld::E_ENTITYTYPE_PROP_COLLISION_TRAFFIC,
                                          lAddContactEvent.mIDB.GetEntityId().GetEntityIndex(), 0, 0, 0);
            }

            // A pair deeper than the limit is moved to the car's side axis and at most the limit deep (0x825DE1FC..0x825DE274).
            VecFloat lvfSeparation = rw::math::vpu::Dot(lContact.mPointOnB - lContact.mPointOnA, lContact.mNormal);   // DWARF :2489
            if (lvfSeparation < -KF_MAX_PENETRATION_FIX_PER_FRAME)
            {
                Matrix44Affine lVehicleMat;   // DWARF :2494
                mpaModels[lContact.muPolyTagB].GetTransform(lVehicleMat);
                VecFloat lvfDotX = rw::math::vpu::Dot(lContact.mNormal, lVehicleMat.GetX());   // DWARF :2497
                lContact.mNormal   = lVehicleMat.GetX() * rw::math::vpu::Sgn(lvfDotX);
                lContact.mPointOnB = lContact.mPointOnA - lContact.mNormal * rw::math::vpu::Min(KF_MAX_PENETRATION_FIX_PER_FRAME, -lvfSeparation);
            }

            ContactId lContactId;   // DWARF :2505
            lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_DETACHED_WHEEL_WITH_CAR, liI, 0);

            lAddContactEvent.mPointOnA = lContact.mPointOnA;
            lAddContactEvent.mPointOnB = lContact.mPointOnB;
            lAddContactEvent.muTag     = lContactId;
            lAddContactEvent.mNormal   = -lContact.mNormal;

            CGS_ASSERT_AT(lpSimModuleInputBuffer->GetAddContactQueue()->GetLength() + 1 < lpSimModuleInputBuffer->GetAddContactQueue()->GetMaxLength(),
                       "lpSimModuleInputBuffer->GetAddContactQueue()->GetLength() + 1 < "
                       "lpSimModuleInputBuffer->GetAddContactQueue()->GetMaxLength()", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2513);
            lpSimModuleInputBuffer->GetAddContactQueue()->AddEventSafe(lAddContactEvent);
        }
    }

    // =================================================================================================
    // The three pair-builder feeders StartVehicleContactGeneration @0x8262AEE8 calls.
    // AddHingedBodyPartPairs is called UNCONDITIONALLY for EVERY overlapping car-car pair
    // (BrnVehicleManagerContactGeneration.cpp:321), race-car-vs-traffic included. The third
    // (AddRaceCarWheelPair) is a NAMED GATE with one missing leaf, see there.
    //
    // Common shape: resolve the car's deformable model, take its aligned deformed bounding box, take
    // the part's oriented bounding box, and append ONE box-vs-box record to the caller's builder with
    // (part pool slot, car model index) as the two primitive tags. StartVehicleContactGeneration
    // collides the finished builders at the end of its overlap walk.
    // =================================================================================================

    // -------------------------------------------------------------------------------------------------
    // AddRaceCarBodyPartPair @0x82605928 (92)  -- one DETACHED body part vs one car.
    //   0x82605938  the part's pool slot == the LOW 16 bits of the packed volume-instance id
    //               (`clrlwi r31, r5, 16` over the whole 64-bit id the caller loads with `ld r5,8(r21)`;
    //               VolumeInstanceId packs {entityWord<<32 | subA<<16 | subB}, so this is muSubB)
    //   0x82605954  IsPartIndexUsed / GetPart on mDetachedPartManager (console this+48112 == mPartPool)
    //   0x8260597C  mbJoinedToVehicle (+0x1E4) -> STILL HINGED, so AddHingedBodyPartPairs owns it
    //   0x82605990  FindModelIndexByEntityID, -1 == the car has no deformable model, nothing to pair
    //   0x826059C8  the tags: `ld 0x1D0(part)` (mRigidBodyId) low byte == GetPoolIndex, and the model
    //               index as a u16; padding flt_82001DA0 == 0.5f
    // -------------------------------------------------------------------------------------------------
    void DeformationManager::AddRaceCarBodyPartPair(CgsSceneManager::EntityId lEntityId,
                                                    CgsSceneManager::VolumeInstanceId lVolumeInstanceId,
                                                    PrimitivePairListBuilder* lpBuilder)
    {
        const u16 lu16PoolSlot = static_cast<u16>(lVolumeInstanceId.muId & 0xFFFFu);

        if (!mDetachedPartManager.IsPartIndexUsed(lu16PoolSlot))
        {
            return;
        }
        PhysicalBodyPart* lpPart = mDetachedPartManager.GetPartFromIndex(lu16PoolSlot);
        if (lpPart == 0 || lpPart->IsJoinedToVehicle())
        {
            return;
        }

        const s32 liModelIndex = FindModelIndexByEntityID(lEntityId);
        if (liModelIndex == -1)
        {
            return;
        }

        CgsGeometric::Box lPartBox;
        lpPart->GetBoundingBox(&lPartBox);
        CgsGeometric::Box lCarBox;
        mpaModels[liModelIndex].GetAlignedDeformedBoundingBox(&lCarBox);

        const u8 luPartIndex = lpPart->GetPoolIndex();   // DWARF :2185
        CGS_ASSERT_AT(luPartIndex < PhysicalBodyPartPool::KU_MAX_DETACHED_PARTS,
                   "luPartIndex < (int32_t)KU_MAX_DETACHED_PARTS", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2186);                            // :2186
        // ARTIST 0x82605A18..0x82605A58: "Bad Part index: " << luPartIndex << "\n" (strings 0x820972E0 / 0x82001CC4).
        CGS_ASSERT_STREAM_AT(mDetachedPartManager.IsPartIndexUsed(luPartIndex), "Bad Part index: " << luPartIndex << "\n", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2187);   // :2187

        lpBuilder->AddPrimitivePair(&lPartBox, &lCarBox, KF_PART_VS_CAR_CONTACT_PADDING,
                                    luPartIndex, static_cast<u16>(liModelIndex));
    }

    // -------------------------------------------------------------------------------------------------
    // AddHingedBodyPartPairs @0x82605A98 (84)  -- every STILL-HINGED panel of car A vs car B's body
    // box, and every still-hinged panel of car B vs car A's. Two fixed 50-iteration walks
    // (`cmpwi r26, 0x32`), gated on maPartStates[i] == E_PART_STATE_HINGED (`lbzx` == 3), reading the
    // panel's pool slot out of maIKParts[i].miPartPoolIndex (`lhz` at stride 0x10, then `extsh`).
    // Padding is the pooled 1.0f at 0x82001C98 (loaded at 0x82605B20), not the 0.5f its two siblings use.
    //
    // CONSOLE DEFECT, REPRODUCED: BOTH loops pass modelIndex A as the SECOND primitive tag
    // (`clrlwi r8, r28, 16` at 0x82605B50 AND 0x82605BB0; r28 is loaded once at 0x82605AB8 and never
    // re-derived). The second loop's records therefore name car A while carrying car B's box. Kept as
    // issued -- the tag is a debug/attribution field on the pair record, not a lookup key.
    // -------------------------------------------------------------------------------------------------
    // DWARF BrnDeformationManager.cpp:2209 locals: liModelIndexA/B :2211/:2215, lpModelA/B :2212/:2216, lCarBoxA/B
    // :2213/:2217, liPartIndex :2240/:2256, liPartPoolIndex :2245/:2261, lpHingedPart :2246/:2262,
    // lHingedPartBoundingBox :2247/:2263.
    void DeformationManager::AddHingedBodyPartPairs(CgsSceneManager::EntityId lVehicleA, CgsSceneManager::EntityId lVehicleB,
                                                    PrimitivePairListBuilder* lpPrimPairList)
    {
        const s32 liModelIndexA = FindModelIndexByEntityID(lVehicleA);
        const s32 liModelIndexB = FindModelIndexByEntityID(lVehicleB);
        if (liModelIndexA == -1 || liModelIndexB == -1)
        {
            return;
        }

        DeformableObject* lpModelA = &mpaModels[liModelIndexA];
        DeformableObject* lpModelB = &mpaModels[liModelIndexB];

        CgsGeometric::Box lCarBoxA;
        CgsGeometric::Box lCarBoxB;
        lpModelA->GetAlignedDeformedBoundingBox(&lCarBoxA);
        lpModelB->GetAlignedDeformedBoundingBox(&lCarBoxB);

        // car A's hinged panels vs car B's body box (0x82605B28..0x82605B78)
        for (s32 liPartIndex = 0; liPartIndex < KI_MAX_PARTS_PER_MODEL; ++liPartIndex)
        {
            if (lpModelA->GetPartState(liPartIndex) == DeformableObject::E_PART_STATE_HINGED)
            {
                const s32 liPartPoolIndex = lpModelA->GetIKPartDebug(liPartIndex).GetPartPoolIndex();
                PhysicalBodyPart* lpHingedPart = mDetachedPartManager.GetPartFromIndex(static_cast<u16>(liPartPoolIndex));
                CgsGeometric::Box lHingedPartBoundingBox;
                lpHingedPart->GetBoundingBox(&lHingedPartBoundingBox);
                // The padding is the pooled 1.0f at 0x82001C98 (loaded at 0x82605B20); its two siblings use 0.5f.
                lpPrimPairList->AddPrimitivePair(&lHingedPartBoundingBox, &lCarBoxB, 1.0f,
                                                 static_cast<u16>(liPartPoolIndex),
                                                 static_cast<u16>(liModelIndexA));
            }
        }

        // car B's hinged panels vs car A's body box (0x82605B88..0x82605BD8)
        for (s32 liPartIndex = 0; liPartIndex < KI_MAX_PARTS_PER_MODEL; ++liPartIndex)
        {
            if (lpModelB->GetPartState(liPartIndex) == DeformableObject::E_PART_STATE_HINGED)
            {
                const s32 liPartPoolIndex = lpModelB->GetIKPartDebug(liPartIndex).GetPartPoolIndex();
                PhysicalBodyPart* lpHingedPart = mDetachedPartManager.GetPartFromIndex(static_cast<u16>(liPartPoolIndex));
                CgsGeometric::Box lHingedPartBoundingBox;
                lpHingedPart->GetBoundingBox(&lHingedPartBoundingBox);
                // A, per the defect note: both loops pass model A's index (0x82605B50 and 0x82605BB0).
                lpPrimPairList->AddPrimitivePair(&lHingedPartBoundingBox, &lCarBoxA, 1.0f,
                                                 static_cast<u16>(liPartPoolIndex),
                                                 static_cast<u16>(liModelIndexA));
            }
        }
    }

    // -------------------------------------------------------------------------------------------------
    // AddRaceCarWheelPair @0x82605BE8 (137 insns) -- a torn-off wheel vs a car body.
    // ⭐ LANDED 2026-09-23 (crash parity G22-D1). Until now this was a GATE that logged once and
    // appended nothing, so detached wheels passed straight through every car (rivals, traffic, the
    // player) and BridgeDetachedWheelCarContactsToSimulation had nothing to drain. Its blocker, the
    // CYLINDER-vs-BOX AddPrimitivePair overload @0x828149F8, is bodied in CgsPrimitivePairListBuilder.
    //   0x82605BF8  slot = (u16)volumeInstanceId            (clrlwi r29,r5,16)
    //   0x82605C14  !DetachedWheelManager::IsSlotUsed(slot) -> return   (manager at this+0x11CE0)
    //   0x82605C2C  wheel = Get(slot); null -> return
    //   0x82605C44  model = FindModelIndexByEntityID(entity); -1 -> return
    //   0x82605C58..0x82605CE4  the wheel cylinder, inlined: rows (-r2, r1, r0, r3), +0x40 =
    //               wheel+0x7C (radius), +0x44 = wheel+0x78 (half height) == PhysicalWheel::GetCylinder
    //   0x82605CE8..0x82605D68  the car box, inlined: deformable AABB of model+0x194C's physics,
    //               half = (max-min)*0.5 - unk_82FB95E0 (0.1, 0.3, 0.05), centre transformed, fatness
    //               0 -> Box::Set == DeformableObject::GetAlignedDeformedBoundingBox
    //   0x82605D6C..0x82605DDC  (u8)wheel id (ld 0x70, clrlwi 24) == slot, else "Bad Pool Index: " (:0x914)
    //   0x82605DE0..0x82605E00  builder->AddPrimitivePair(&cyl, &box, 0.5 (flt_82001DA0),
    //               (u8)wheel pool index, (u16)model)
    // Both inlined blocks are de-inlined to the named helpers per the project's inlining rule.
    // -------------------------------------------------------------------------------------------------
    void DeformationManager::AddRaceCarWheelPair(CgsSceneManager::EntityId lRaceCarId,
                                                 CgsSceneManager::VolumeInstanceId lWheelId,
                                                 PrimitivePairListBuilder* lpPrimPairList)
    {
        BurnoutWheelBodyID lWheelBodyId;   // DWARF :2289
        lWheelBodyId.Set(lWheelId.muId);

        if (!mDetachedWheelManager.IsSlotUsed(lWheelBodyId.GetPartPoolIndex()))
        {
            return;
        }
        const PhysicalWheel* lpWheel = mDetachedWheelManager.GetWheel(lWheelBodyId.GetPartPoolIndex());   // DWARF :2298
        if (lpWheel == 0)
        {
            return;
        }

        s32 liModelIndex = FindModelIndexByEntityID(lRaceCarId);   // DWARF :2303
        if (liModelIndex == -1)
        {
            return;
        }

        CgsGeometric::Cylinder lWheelVol;   // DWARF :2312
        lpWheel->GetCylinder(lWheelVol);

        // The car's deformed box, centred in its own frame (0x82605CE8..0x82605D68).
        CgsGeometric::AxisAlignedBox lCarAABB;   // DWARF :2315..:2320
        CgsGeometric::Box lCarBox;
        mpaModels[liModelIndex].GetDeformedBoundingBox(&lCarAABB);
        Matrix44Affine lCarBoxTransform;
        mpaModels[liModelIndex].GetTransform(lCarBoxTransform);
        Vector3 lOffset;
        lOffset = (lCarAABB.GetMin() + lCarAABB.GetMax()) * rw::math::vpu::GetVecFloat_Half();
        lCarBoxTransform.SetW(lCarBoxTransform.GetW() + rw::math::vpu::TransformVector(lOffset, lCarBoxTransform));
        lCarBox.Set(lCarBoxTransform, (lCarAABB.GetMax() - lCarAABB.GetMin()) * rw::math::vpu::GetVecFloat_Half() - KVF_CAR_BBOX_SHRINK, 0.0f);

        // The wheel's u8 pool byte against the id's u16 slot (0x82605D70 / 0x82605D74).
        CGS_ASSERT_STREAM_AT(lpWheel->GetPoolIndex() == lWheelBodyId.GetPartPoolIndex(), "Bad Pool Index: " << lpWheel->GetPoolIndex() << "\n", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 2324)

        lpPrimPairList->AddPrimitivePair(&lWheelVol, &lCarBox, KF_WHEEL_VS_CAR_CONTACT_PADDING,
                                         lpWheel->GetPoolIndex(), static_cast<u16>(liModelIndex));
    }
}
}

// FOLDED FROM BrnDeformationManager_VehicleContactFixUp.cpp
// ============================================================================
// GameSource/Physics/DeformationManager/BrnDeformationManager_VehicleContactFixUp.cpp
//
// BrnPhysics::Deformation::DeformationManager -- the vehicle-vs-vehicle contact
// FIX-UP family (the big-five #1 closure under PhysicsModule::FixUpVehicleContacts):
//     FixUpVehicleContactByInterpolation     @ 0x82604DE0   (389 insns)
//     FixUpVehicleContactWithBoxes           @ 0x825DBCA0   (966 insns)
//     FixUpVehicleContact                    @ 0x825DCBB8   (668 insns)
//     GetInterpolatedContactPointAndNormal   @ 0x82604948   (293 insns)
//     CalculateTangentPoints                 @ 0x825DB418   (545 insns)
//     ProjectSphereContactOntoBox            (no X360 out-of-line copy -- header-inline on
//                                             console, its :771/:810 asserts cite the .h;
//                                             PS3 DecFIGS out-of-line @0x7A5118)
//     ProjectLineOntoPlane                   (inlined on X360; PS3 out-of-line @0x6B80C8)
//
// SLICE TU (home BrnDeformationManager.cpp, still unmounted with ~25 unresolved);
// fold back when the home TU mounts. Same slice pattern as _Construct/_ContactFixups.
//
// SOURCES. Every body is reconstructed against the BURNOUT_X360_ARTIST.XEX asm
// (offsets, constants, assert lines); the PS3 DecFIGS internal build keeps the
// helpers OUT-OF-LINE with full debug names, which is what pins the parameter
// names, the helper-call structure (which X360 inlined) and the local names the
// X360's own streamed asserts corroborate (lVelocityA / lCarBNormal /
// lbRaceCarHitSideOfTraffic / lAToBDist / lCosTheta ...). The de-SIMD'd math is
// written over the vendor rw::math::vpu API (Dot/Normalize/TransformPoint/...),
// the same house style as CameraUtils.cpp / BrnDeformationSensor.cpp.
//
// VMX -> scalar notes (recurring idioms, cited once here):
//   vmsum3fp128 a,b            == Dot(a,b) (3-lane)
//   vrsqrtefp + 2x Newton      == 1/sqrt   (Normalize / Magnitude)
//   vrefp + 2x Newton          == 1/x      (ProjectLineOntoPlane's divide)
//   vandc x, sign-splat        == fabs(x)
//   vrlimi mask 4 with zero    == v.y = 0  (flatten to the horizontal plane)
//   vspltw lane3               == a sphere's .w radius broadcast
//   per-lane self-compare      == RwMathVPU::IsValid (NaN tripwire)
// ============================================================================

#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"

#include <cmath>   // std::sin / std::cos / std::fabs -- std::sin / std::cos stand in for the console's
                   // inlined XM sin/cos minimax polynomials (the XMVectorSinCos follow-up).
#include "SDKs/XboxMath/XMVectorACos.h"   // XboxMath::XMVectorACos (X360 0x821F0980), the tangent angle

#include "rw/math/vpu/vector3_operation.h"                                                // Dot / Normalize / Negate / operator+-
#include "rw/math/vpu/matrix44affine_operation.h"                                         // TransformPoint / TransformVector / InverseOfMatrixWithOrthonormal3x3

#include "GameShared/GameClasses/Core/CgsAssert.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"                 // CgsDev::PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                        // CgsGeometric::Sphere
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"             // PotentialContact
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h" // DeformableObject
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h" // DeformationSensor (mpSpec / GetLocalSpaceSphere)
#include "SharedClasses/Physics/Deformation/BrnSensorSpec.h"                              // SensorSpec (mau8NextBoundarySensor)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"              // VehiclePhysics (GetTransform/GetLinearVelocity)

namespace BrnPhysics
{
namespace Deformation
{
    namespace
    {
        // rw::math::fpu::EPSILON, lane 0 of stru_8208F620 == FLT_EPSILON (1.1920929e-07f).
        const f32 KF_RW_EPSILON = 1.1920928955078125e-07f;

        // The console keeps this as a dynamically-
        // initialised `const VecFloat BrnPhysics::Deformation::KVF_PROJECTSPHERE_RADIUS_PADDING`
        // (DWARF BrnDeformationManager.h:12, X360 .data @0x82FB9660), so the raw image bytes read
        // 0.0f -- the PRE-INIT value. Its static initialiser IS in the image, at 0x82C5B7E0:
        //     lis  r11, flt_820047C8@ha / lfs f0, flt_820047C8@l(r11) / stfs f0, -0x10(r1)
        //     lis  r11, unk_82FB9660@ha / lvlx v0 / addi r11, r11, unk_82FB9660@l
        //     vspltw v0, v0, 0          / stvx128 v0, r0, r11
        // and flt_820047C8 == 0x3D4CCCCD == 0.05f. (The earlier lis/addi scan missed it because
        // 0x9660 has the high bit set, so the pair is emitted as lis 0x82FC / addi -0x69A0.)
        //
        // It MATTERS: the out-normal band below is `radius - padding`, and the moved contact point
        // sits EXACTLY at `radius` along the dominant box axis by construction. With padding 0 the
        // dominant axis fails `|axisDot| > radius` on a coin-flip of FP rounding, the axis sum comes
        // out {0,0,0}, and Normalize(zero) returns zero -- a NON-UNIT contact normal that trips
        // :1568/:1580 here, BrnDeformationSensor_ValidateAndAddContact's |normal|==1 gate and the
        // bridge's "Un-normalised race car-traffic car contact". 0.05 m of slack is what makes the
        // face the point was projected onto always count.

        inline f32 Sign(f32 lfValue)   // vcmpgtfp/vcmpgefp + vsel chain: >0 -> +1, ==0 -> 0, <0 -> -1
        {
            return lfValue > 0.0f ? 1.0f : (lfValue >= 0.0f ? 0.0f : -1.0f);
        }

        // ARTIST 0x82604A84..0x82604A88 loads the complete packed sphere row.
        inline Vector4 LocalSphereVec(const DeformationSensor& lrSensor)
        {
            return Vector4(lrSensor.GetLocalSpaceSphere()->mData.mV);
        }

        inline Vector3 SphereCentre(const Vector4& lrPosRadius)
        {
            return Vector3(lrPosRadius.mV);
        }

        inline bool IsValid3(const Vector3& lrV)   // per-lane self-compare NaN tripwire
        {
            return lrV.mV.x == lrV.mV.x && lrV.mV.y == lrV.mV.y && lrV.mV.z == lrV.mV.z;
        }

        // v.y = 0 then Normalize -- the vrlimi(4, zero) + vrsqrtefp idiom both interpolation
        // fallback arms share.
        inline Vector3 NormalizeFlattened(Vector3 lVector)
        {
            lVector.mV = __vrlimi(lVector.mV, __vspltisw(0), 4, 0);
            return rw::math::vpu::Normalize(lVector);
        }
    }

    // ==========================================================================================
    // ProjectLineOntoPlane  (X360: inlined into ByInterpolation's tail; PS3 out-of-line @0x6B80C8)
    //
    //   t = Dot(lPointOnPlane - lPointOnLine, lPlaneNormal) / Dot(lLineDir, lPlaneNormal)
    //   return lPointOnLine + lLineDir * t
    // (the console divide is vrefp + two Newton refines).
    // ==========================================================================================
    Vector3 DeformationManager::ProjectLineOntoPlane(Vector3 lPointOnLine, Vector3 lLineDir,
                                                     Vector3 lPointOnPlane, Vector3 lPlaneNormal)
    {
        VecFloat lvfT = rw::math::vpu::Dot(lPointOnPlane - lPointOnLine, lPlaneNormal) / rw::math::vpu::Dot(lLineDir, lPlaneNormal);   // DWARF :1432
        return lPointOnLine + lLineDir * lvfT;
    }

    // ==========================================================================================
    // ProjectSphereContactOntoBox  (header-inline on console -- its asserts cite
    // BrnDeformationManager.h:771/:810; PS3 out-of-line @0x7A5118 pins the signature)
    //
    // Slide the contact point along lNormal until it sits on the sphere's surface as measured
    // along the box axis most aligned with the normal, then report which box faces the moved
    // point pokes out of as the out normal.
    // ==========================================================================================
    Vector3 DeformationManager::ProjectSphereContactOntoBox(const CgsGeometric::Sphere& lWorldSphere,
                                                            Vector3 lNormal, Vector3 lContactPoint,
                                                            Matrix44Affine::InParam lBoxTransform,
                                                            Vector3* lpNormalOut) const
    {
        const Vector3 lSpherePos = SphereCentre(Vector4(lWorldSphere.mData.mV));
        const f32     lfRadius   = lWorldSphere.mData.mV.w;

        CGS_ASSERT(rw::math::vpu::Dot(lNormal, lContactPoint - lSpherePos) > 0.0f,
                   "RwMathVPU::Dot( lNormal, lContactPoint - lWorldSphere.GetPosition() ) > RwMathVPU::GetVecFloat_Zero()");   // BrnDeformationManager.h:771

        // lDirectionToResolvePlusDot: the box axis row whose |dot lNormal| is largest, carrying
        // its dot in the "plus" lane (the vperm<0,1,2,7> + two vcmpgtfp/vsel chain).
        Vector3 lDirection = lBoxTransform.xAxis;
        f32     lfDot      = rw::math::vpu::Dot(lBoxTransform.xAxis, lNormal);
        {
            const f32 lfDotY = rw::math::vpu::Dot(lBoxTransform.yAxis, lNormal);
            if (std::fabs(lfDotY) > std::fabs(lfDot))
            {
                lDirection = lBoxTransform.yAxis;
                lfDot      = lfDotY;
            }
            const f32 lfDotZ = rw::math::vpu::Dot(lBoxTransform.zAxis, lNormal);
            if (std::fabs(lfDotZ) > std::fabs(lfDot))
            {
                lDirection = lBoxTransform.zAxis;
                lfDot      = lfDotZ;
            }
        }
        // The console compares |dot| against rw::math::fpu::EPSILON (stru_8208F620 lane 0).
        CGS_ASSERT(!(KF_RW_EPSILON >= std::fabs(lfDot)),
                   "!RwMathVPU::IsZero( lDirectionToResolvePlusDot.GetPlus() )");   // BrnDeformationManager.h:810

        // Move the point along lNormal by |(radius - |distance along the axis|) / dot|.
        const f32 lfDistAlong = std::fabs(rw::math::vpu::Dot(lContactPoint - lSpherePos, lDirection));
        const f32 lfStep      = std::fabs((lfRadius - lfDistAlong) * (1.0f / lfDot));
        const Vector3 lResult = lContactPoint + lNormal * lfStep;

        // Out normal: sum the box axes the moved point sits outside of (|axis dot| beyond
        // radius - KVF_PROJECTSPHERE_RADIUS_PADDING), each signed toward the point's side.
        const Vector3 lFromCentre = lResult - lSpherePos;
        const f32     lfLimit     = lfRadius - KVF_PROJECTSPHERE_RADIUS_PADDING.GetFloat();

        Vector3 lSum(__vspltisw(0));
        const f32 lfAxisDotX = rw::math::vpu::Dot(lFromCentre, lBoxTransform.xAxis);
        if (std::fabs(lfAxisDotX) > lfLimit) lSum = lSum + lBoxTransform.xAxis * Sign(lfAxisDotX);
        const f32 lfAxisDotY = rw::math::vpu::Dot(lFromCentre, lBoxTransform.yAxis);
        if (std::fabs(lfAxisDotY) > lfLimit) lSum = lSum + lBoxTransform.yAxis * Sign(lfAxisDotY);
        const f32 lfAxisDotZ = rw::math::vpu::Dot(lFromCentre, lBoxTransform.zAxis);
        if (std::fabs(lfAxisDotZ) > lfLimit) lSum = lSum + lBoxTransform.zAxis * Sign(lfAxisDotZ);

        *lpNormalOut = rw::math::vpu::Normalize(lSum);
        return lResult;
    }

    // ==========================================================================================
    // CalculateTangentPoints @ 0x825DB418
    //
    // The external tangent line between two spheres, in the horizontal plane: flatten both
    // centres to their common average height, rotate the A->B direction about the world Y axis
    // by theta = acos((rA - rB) / |AToB|) toward lPointOnSide, and emit the two touch points
    // (centre + dir * radius) plus the tangent direction. The console's acos is a real
    // XMVectorACos call (XboxMath::XMVectorACos here) and the sin/cos pair an inlined XM minimax
    // polynomial, for which std::sin / std::cos still stand in.
    // ==========================================================================================
    void DeformationManager::CalculateTangentPoints(CgsGeometric::Sphere lSphereAIn,
                                                    CgsGeometric::Sphere lSphereBIn,
                                                    Vector3 lPointOnSide, Vector3* lpResultA,
                                                    Vector3* lpResultB, Vector3* lpOutNormal)
    {
        // ARTIST 0x825DB430..0x825DB4E8: retain the sphere's radius lane
        // while inserting the mean Y computed via the reciprocal estimate sequence.
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 two = __vcfsx(__vspltisw(2), 0);
        __vector4 half = __vrefp(two);
        __vector4 error = __vnmsubfp(half, two, one);
        half = __vmaddfp(half, error, half);
        error = __vnmsubfp(half, two, one);
        half = __vmaddfp(half, error, half);
        const __vector4 meanY = __vmulfp(half, __vaddfp(__vspltw(lSphereAIn.mData.mV, 1),
                                                        __vspltw(lSphereBIn.mData.mV, 1)));
        const Vector3 lCentreA(__vrlimi(lSphereAIn.mData.mV, meanY, 4, 0));
        const Vector3 lCentreB(__vrlimi(lSphereBIn.mData.mV, meanY, 4, 0));
        const f32 lfRadiusA = lSphereAIn.mData.mV.w;
        const f32 lfRadiusB = lSphereBIn.mData.mV.w;

        // ARTIST 0x825DB4F4..0x825DB5C4: magnitude with the zero guard,
        // reciprocal refinement and component clamp before XMVectorACos.
        const __vector4 delta = __vsubfp(lCentreB.mV, lCentreA.mV);
        const __vector4 lenSq = __vmsum3fp(delta, delta);
        const __vector4 zero = __vspltisw(0);
        const __vector4 halfFloat = __vcfsx(__vspltisw(1), 1);
        __vector4 rsqrt = __vrsqrtefp(lenSq);
        __vector4 rsqrtError = __vnmsubfp(lenSq, __vmulfp(rsqrt, rsqrt), one);
        rsqrt = __vmaddfp(__vmulfp(rsqrt, halfFloat), rsqrtError, rsqrt);
        rsqrtError = __vnmsubfp(lenSq, __vmulfp(rsqrt, rsqrt), one);
        rsqrt = __vmaddfp(__vmulfp(rsqrt, halfFloat), rsqrtError, rsqrt);
        const __vector4 distance = __vsel(__vmulfp(lenSq, rsqrt), zero, __vcmpeqfp(zero, lenSq));
        __vector4 invDistance = __vrefp(distance);
        error = __vnmsubfp(invDistance, distance, one);
        invDistance = __vmaddfp(invDistance, error, invDistance);
        error = __vnmsubfp(invDistance, distance, one);
        invDistance = __vmaddfp(invDistance, error, invDistance);
        const Vector3 lAToBDir(__vmulfp(invDistance, delta));
        const __vector4 radiusDelta = __vsubfp(__vspltw(lCentreA.mV, 3), __vspltw(lCentreB.mV, 3));
        const __vector4 cosTheta = __vminfp(one, __vmaxfp(__vcfsx(__vspltisw(-1), 0),
                                                          __vmulfp(invDistance, radiusDelta)));
        const f32 lfTheta = XboxMath::XMVectorACos(cosTheta.x);

        // Rotate lAToBDir about the world Y axis by theta; if the rotated direction points away
        // from lPointOnSide (Dot(lPointOnSide - lCentreA, rotated) < 0), rotate by -theta instead
        // (the console re-runs the sin/cos polynomial on the negated angle).
        f32 lfSin = std::sin(lfTheta);
        const f32 lfCos = std::cos(lfTheta);
        Vector3 lRotated(lAToBDir.mV.x * lfCos + lAToBDir.mV.z * lfSin,
                             lAToBDir.mV.y,
                             lAToBDir.mV.z * lfCos - lAToBDir.mV.x * lfSin);
        if (rw::math::vpu::Dot(lPointOnSide - lCentreA, lRotated) < 0.0f)
        {
            lfSin    = -lfSin;   // sin(-theta); cos unchanged
            {
                const Vector3 lAggregateValue(lAToBDir.mV.x * lfCos + lAToBDir.mV.z * lfSin,
                                lAToBDir.mV.y,
                                lAToBDir.mV.z * lfCos - lAToBDir.mV.x * lfSin);
                lRotated = lAggregateValue;
            }
        }

        // Flatten + normalize the tangent direction, emit the touch points.
        const Vector3 lTangentDir = NormalizeFlattened(lRotated);
        *lpResultA  = lCentreA + lTangentDir * lfRadiusA;
        *lpResultB  = lCentreB + lTangentDir * lfRadiusB;
        *lpOutNormal = lTangentDir;

        // Console streams "Bad normal: " + SphereA/SphereB/PointOnSide/lAToB/lAToBDist/lAToBDir/
        // lCosTheta/lTheta/ResultA/lResultB through gpcMessageBuffer; lowered to CGS_ASSERT with
        // the static prefix per the standing rule.
        CGS_ASSERT_AT(IsValid3(lTangentDir), "Bad normal: ", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1409);   // BrnDeformationManager.cpp:1409
    }

    // ==========================================================================================
    // GetInterpolatedContactPointAndNormal @ 0x82604948
    //
    // In the model's local space: pick the sensor's boundary neighbour on the side of the other
    // car; if none faces it, report the plain sphere-surface point (FALSE). If the other car sits
    // closer to the neighbour's sphere than to this one's, keep the incoming point (FALSE).
    // Otherwise interpolate: the external tangent line between the two sensor spheres through
    // the contact point (CalculateTangentPoints), returning its touch point + direction (TRUE).
    // Outputs are transformed back to world space either way.
    // ==========================================================================================
    bool DeformationManager::GetInterpolatedContactPointAndNormal(DeformableObject* lpModel,
                                                                  s32 liSensorIndex,
                                                                  Vector3 lWorldPosIn,
                                                                  Vector3 lOtherSensorPos,
                                                                  Vector3* lpOutWorldPos,
                                                                  Vector3* lpInOutNormal)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(*lpInOutNormal), "RwMathVPU::IsValid(*lpInOutNormal)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1238);

        // Everything below is in the car's frame (DWARF :1241..:1247).
        Matrix44Affine lInvTrans;
        lpModel->GetInverseTransform(lInvTrans);
        Vector3 lLocalPos = rw::math::vpu::TransformPoint(lWorldPosIn, lInvTrans);
        Vector3 lBaseSpherePos = lpModel->GetDeformationSensor(liSensorIndex)->GetLocalSpaceSphere()->GetPosition();
        Vector3 lOtherSensorPosLocal = rw::math::vpu::TransformPoint(lOtherSensorPos, lInvTrans);

        // The boundary neighbour on the other car's side, if there is one. A NaN dot keeps the neighbour (0x82604AE8 / 0x82604B2C).
        s32 liNeighbourIndex = lpModel->GetDeformationSensor(liSensorIndex)->mpSpec->mau8NextBoundarySensor[0];
        DeformationSensor* lpNeighbour = 0;
        if (liNeighbourIndex != liSensorIndex)
        {
            Vector3 lVecToNeighbour = lOtherSensorPosLocal - lBaseSpherePos;   // DWARF :1254
            lpNeighbour = lpModel->GetDeformationSensor(liNeighbourIndex);
            if (rw::math::vpu::Dot(lpNeighbour->GetLocalSpaceSphere()->GetPosition() - lBaseSpherePos, lVecToNeighbour) < rw::math::vpu::GetVecFloat_Zero())
            {
                liNeighbourIndex = lpModel->GetDeformationSensor(liSensorIndex)->mpSpec->mau8NextBoundarySensor[1];
                lpNeighbour = 0;
                if (liNeighbourIndex != liSensorIndex)
                {
                    lpNeighbour = lpModel->GetDeformationSensor(liNeighbourIndex);
                    if (rw::math::vpu::Dot(lpNeighbour->GetLocalSpaceSphere()->GetPosition() - lBaseSpherePos, lVecToNeighbour) < rw::math::vpu::GetVecFloat_Zero())
                    {
                        lpNeighbour = 0;
                    }
                }
            }
        }

        // DWARF :1272..:1275.
        Vector3 lNewPos;
        Vector3 lNormal;
        bool lbInterpolated;
        Matrix44Affine lCarTrans;
        lpModel->GetTransform(lCarTrans);

        if (lpNeighbour)
        {
            // Which of the two spheres is the other car closer to, height ignored (DWARF :1286..:1289)?
            VecFloat lvfBaseRadius = lpModel->GetDeformationSensor(liSensorIndex)->GetLocalSpaceSphere()->GetRadius();
            VecFloat lvfNeighbourRadius = lpNeighbour->GetLocalSpaceSphere()->GetRadius();
            Vector3 lVecToBase = lOtherSensorPosLocal - lBaseSpherePos;
            lVecToBase.SetY(rw::math::vpu::GetVecFloat_Zero());
            Vector3 lVecToNeighbour = lOtherSensorPosLocal - lpNeighbour->GetLocalSpaceSphere()->GetPosition();
            lVecToNeighbour.SetY(rw::math::vpu::GetVecFloat_Zero());

            if (rw::math::vpu::Magnitude(lVecToNeighbour) - lvfNeighbourRadius < rw::math::vpu::Magnitude(lVecToBase) - lvfBaseRadius)
            {
                Vector3 lOffsetFromSensor = lLocalPos - lBaseSpherePos;   // DWARF :1281
                lOffsetFromSensor.SetY(rw::math::vpu::GetVecFloat_Zero());
                lNormal = rw::math::vpu::Normalize(lOffsetFromSensor);
                lNewPos = lLocalPos;
                lbInterpolated = false;
            }
            else
            {
                // DWARF :1302..:1305.
                Vector3 lSphereAEdge;
                Vector3 lSphereBEdge;
                CgsGeometric::Sphere lLocalSphereA;
                CgsGeometric::Sphere lLocalSphereB;
                lLocalSphereA.Set(lBaseSpherePos, lvfBaseRadius);
                lLocalSphereB.Set(lpNeighbour->GetLocalSpaceSphere()->GetPosition(), lpNeighbour->GetLocalSpaceSphere()->GetRadius());
                CalculateTangentPoints(lLocalSphereA, lLocalSphereB, lLocalPos, &lSphereAEdge, &lSphereBEdge, &lNormal);
                lNewPos = lSphereAEdge;
                lbInterpolated = true;
            }
        }
        else
        {
            Vector3 lOffsetFromSensor = lLocalPos - lBaseSpherePos;   // DWARF :1327
            lOffsetFromSensor.SetY(rw::math::vpu::GetVecFloat_Zero());
            lNormal = rw::math::vpu::Normalize(lOffsetFromSensor);
            lNewPos = lBaseSpherePos + lNormal * lpModel->GetDeformationSensor(liSensorIndex)->GetLocalSpaceSphere()->GetRadius();
            lbInterpolated = false;
        }

        *lpOutWorldPos = rw::math::vpu::TransformPoint(lNewPos, lCarTrans);
        *lpInOutNormal = rw::math::vpu::TransformVector(lNormal, lCarTrans);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(*lpInOutNormal), "RwMathVPU::IsValid(*lpInOutNormal)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1337);
        return lbInterpolated;
    }

    // ==========================================================================================
    // FixUpVehicleContactByInterpolation @ 0x82604DE0
    //
    // The racecar-vs-vehicle dispatcher: bail to the box fix-up when either car is rolled over;
    // otherwise try to interpolate each side's contact point/normal across its sensor-sphere
    // chain (only where the contact normal is near-horizontal against that car's up axis and
    // the sensor has distinct boundary neighbours); if neither side even attempts, fall back to
    // the box fix-up. Otherwise re-seat the contact from the deeper side's sphere and project
    // both points back onto the (new-normal) contact plane along the ORIGINAL normal.
    // ==========================================================================================
    void DeformationManager::FixUpVehicleContactByInterpolation(
        CgsSceneManager::SceneManagerIO::PotentialContact& lPotentialContact,
        CgsSceneManager::VolumeInstanceId lRaceCarVolInstId,
        CgsSceneManager::VolumeInstanceId lTrafficVolInstId)
    {
        CgsDev::PerfMonCpu::StartMonitor(miFixUpRaceCarTrafficContact);

        CGS_ASSERT_AT((lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE) ||
                      (lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR),
                   "(lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)"
                   " || (lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1606);

        Vector3 lOriginalNormal = lPotentialContact.mNormal;   // DWARF :1623
        s32 liRaceCarModelIndex = FindModelIndexByEntityID(lRaceCarVolInstId.GetEntityId());
        s32 liTrafficModelIndex = FindModelIndexByEntityID(lTrafficVolInstId.GetEntityId());
        CGS_ASSERT_AT(liRaceCarModelIndex != -1, "liRaceCarModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1631);
        CGS_ASSERT_AT(liTrafficModelIndex != -1, "liTrafficModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1632);

        DeformableObject* lpRaceCarModel = &mpaModels[liRaceCarModelIndex];
        DeformableObject* lpTrafficModel = &mpaModels[liTrafficModelIndex];
        CgsGeometric::Sphere lRaceCarSphere;   // DWARF :1617 / :1618
        CgsGeometric::Sphere lTrafficSphere;
        lTrafficSphere = lpTrafficModel->GetDeformationSphereFromVolumeInstance(lTrafficVolInstId);
        lRaceCarSphere = lpRaceCarModel->GetDeformationSphereFromVolumeInstance(lRaceCarVolInstId);
        Matrix44Affine lRaceCarTransform;
        Matrix44Affine lTrafficTransform;
        lpRaceCarModel->GetTransform(lRaceCarTransform);
        lpTrafficModel->GetTransform(lTrafficTransform);

        // A car rolled past 60 degrees goes to the box fix-up.
        if (rw::math::vpu::Dot(lRaceCarTransform.GetY(), rw::math::vpu::GetVector3_YAxis()) < rw::math::vpu::GetVecFloat_Half() ||
            rw::math::vpu::Dot(lTrafficTransform.GetY(), rw::math::vpu::GetVector3_YAxis()) < rw::math::vpu::GetVecFloat_Half())
        {
            FixUpVehicleContactWithBoxes(lPotentialContact, lRaceCarVolInstId, lTrafficVolInstId);
            CgsDev::PerfMonCpu::StopMonitor(miFixUpRaceCarTrafficContact);
            return;
        }

        // DWARF :1657..:1662.
        bool lbFailedInterpolationChecks = true;
        Vector3 lPointOnRaceCar    = lPotentialContact.mPointOnA;
        Vector3 lPointOnTrafficCar = lPotentialContact.mPointOnB;
        Vector3 lRaceCarNormal     = -lPotentialContact.mNormal;
        Vector3 lTrafficNormal     = lPotentialContact.mNormal;

        // Each side in turn: the contact normal is near that car's horizontal and the sensor has a boundary neighbour.
        s32 liTrafficSensorIndex = static_cast<u8>(lTrafficVolInstId.muId) - 1;   // DWARF :1664
        if (rw::math::vpu::Abs(rw::math::vpu::Dot(lTrafficNormal, lTrafficTransform.GetY())) < rw::math::vpu::GetVecFloat_Half() &&
            (lpTrafficModel->GetDeformationSensor(liTrafficSensorIndex)->mpSpec->mau8NextBoundarySensor[0] != liTrafficSensorIndex ||
             lpTrafficModel->GetDeformationSensor(liTrafficSensorIndex)->mpSpec->mau8NextBoundarySensor[1] != liTrafficSensorIndex))
        {
            lbFailedInterpolationChecks = false;
            bool lbUsedInterpolatedTrafficNormal =   // DWARF :1655
                GetInterpolatedContactPointAndNormal(lpTrafficModel, liTrafficSensorIndex, lPointOnTrafficCar,
                                                     lRaceCarSphere.GetPosition(), &lPointOnTrafficCar, &lTrafficNormal);
            if (!lbUsedInterpolatedTrafficNormal)
            {
                lTrafficNormal.SetY(rw::math::vpu::GetVecFloat_Zero());
                lTrafficNormal = rw::math::vpu::Normalize(lTrafficNormal);
                CGS_ASSERT_AT(rw::math::vpu::IsValid(lTrafficNormal), "RwMathVPU::IsValid(lTrafficNormal)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1685);
            }
        }

        s32 liRaceCarSensorIndex = static_cast<u8>(lRaceCarVolInstId.muId) - 1;   // DWARF :1689
        if (rw::math::vpu::Abs(rw::math::vpu::Dot(lRaceCarNormal, lRaceCarTransform.GetY())) < rw::math::vpu::GetVecFloat_Half() &&
            (lpRaceCarModel->GetDeformationSensor(liRaceCarSensorIndex)->mpSpec->mau8NextBoundarySensor[0] != liRaceCarSensorIndex ||
             lpRaceCarModel->GetDeformationSensor(liRaceCarSensorIndex)->mpSpec->mau8NextBoundarySensor[1] != liRaceCarSensorIndex))
        {
            lbFailedInterpolationChecks = false;
            bool lbUsedInterpolatedRaceCarNormal =   // DWARF :1656
                GetInterpolatedContactPointAndNormal(lpRaceCarModel, liRaceCarSensorIndex, lPointOnRaceCar,
                                                     lTrafficSphere.GetPosition(), &lPointOnRaceCar, &lRaceCarNormal);
            if (!lbUsedInterpolatedRaceCarNormal)
            {
                lRaceCarNormal.SetY(rw::math::vpu::GetVecFloat_Zero());
                lRaceCarNormal = rw::math::vpu::Normalize(lRaceCarNormal);
                CGS_ASSERT_AT(rw::math::vpu::IsValid(lRaceCarNormal), "RwMathVPU::IsValid(lRaceCarNormal)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1710);
            }
        }

        if (lbFailedInterpolationChecks)
        {
            FixUpVehicleContactWithBoxes(lPotentialContact, lRaceCarVolInstId, lTrafficVolInstId);
            CgsDev::PerfMonCpu::StopMonitor(miFixUpRaceCarTrafficContact);
            return;
        }

        lPotentialContact.mPointOnB = lPointOnTrafficCar;
        lPotentialContact.mPointOnA = lPointOnRaceCar;

        // The contact takes the normal of the side it is deeper in (DWARF :1726 / :1727).
        VecFloat lvfDistUsingTraffic = rw::math::vpu::Dot(lPointOnTrafficCar - lRaceCarSphere.GetPosition(), -lTrafficNormal) - lRaceCarSphere.GetRadius();
        VecFloat lvfDistUsingRaceCar = rw::math::vpu::Dot(lPointOnRaceCar - lTrafficSphere.GetPosition(), -lRaceCarNormal) - lTrafficSphere.GetRadius();
        if (lvfDistUsingTraffic < lvfDistUsingRaceCar)
        {
            lPotentialContact.mNormal   = lTrafficNormal;
            lPotentialContact.mPointOnA = lRaceCarSphere.GetPosition() - lTrafficNormal * lRaceCarSphere.GetRadius();
        }
        else
        {
            lPotentialContact.mNormal   = -lRaceCarNormal;
            lPotentialContact.mPointOnB = lTrafficSphere.GetPosition() + lPotentialContact.mNormal * lTrafficSphere.GetRadius();
        }

        // Both points slide along the original normal onto the new contact plane.
        lPotentialContact.mPointOnA = ProjectLineOntoPlane(lRaceCarSphere.GetPosition(), -lOriginalNormal,
                                                           lPotentialContact.mPointOnA, lPotentialContact.mNormal);
        lPotentialContact.mPointOnB = ProjectLineOntoPlane(lTrafficSphere.GetPosition(), lOriginalNormal,
                                                           lPotentialContact.mPointOnB, -lPotentialContact.mNormal);
        CgsDev::PerfMonCpu::StopMonitor(miFixUpRaceCarTrafficContact);
    }

    // ==========================================================================================
    // FixUpVehicleContactWithBoxes @ 0x825DBCA0
    //
    // The box fallback: project both contact points onto their car's box along +-mNormal, then
    // choose the final normal -- if the (projected) racecar point sits INSIDE the traffic box
    // on the side the normal points to (lbRaceCarHitSideOfTraffic), snap the normal to the
    // traffic box's lateral X axis; otherwise keep whichever projected face normal opposes the
    // relative velocity harder.
    // ==========================================================================================
    void DeformationManager::FixUpVehicleContactWithBoxes(
        CgsSceneManager::SceneManagerIO::PotentialContact& lrContact,
        CgsSceneManager::VolumeInstanceId lRaceCarVolInstId,
        CgsSceneManager::VolumeInstanceId lTrafficVolInstId)
    {
        const u32 luOwnerA = static_cast<u32>(lRaceCarVolInstId.muId >> 56) & 0xFFu;
        const u32 luOwnerB = static_cast<u32>(lTrafficVolInstId.muId >> 56) & 0xFFu;
        CGS_ASSERT_AT(luOwnerA == 1u && (luOwnerB == 2u || luOwnerB == 1u),
                   "lRaceCarVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && (lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE || "
                   "lTrafficVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1456);   // :1456

        const CgsSceneManager::EntityId lEntityRaceCarModelIndex = static_cast<u32>(lRaceCarVolInstId.muId >> 32);
        const s32 liRaceCarModelIndex = FindModelIndexByEntityID(lEntityRaceCarModelIndex);
        const CgsSceneManager::EntityId lEntityTrafficModelIndex = static_cast<u32>(lTrafficVolInstId.muId >> 32);
        const s32 liTrafficModelIndex = FindModelIndexByEntityID(lEntityTrafficModelIndex);
        CGS_ASSERT_AT(liRaceCarModelIndex != -1, "liRaceCarModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1484);   // :1484
        CGS_ASSERT_AT(liTrafficModelIndex != -1, "liTrafficModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1485);   // :1485

        DeformableObject* lpRaceCarModel = &mpaModels[liRaceCarModelIndex];
        DeformableObject* lpTrafficModel = &mpaModels[liTrafficModelIndex];

        const CgsGeometric::Sphere lTrafficSphere =
            lpTrafficModel->GetDeformationSphereFromVolumeInstance(lTrafficVolInstId);
        const CgsGeometric::Sphere lRaceCarSphere =
            lpRaceCarModel->GetDeformationSphereFromVolumeInstance(lRaceCarVolInstId);

        const Matrix44Affine& lRaceCarTransform = lpRaceCarModel->GetVehiclePhysics()->GetTransform();
        const Matrix44Affine& lTrafficTransform = lpTrafficModel->GetVehiclePhysics()->GetTransform();

        const Vector3 lNormal = lrContact.mNormal;
        Vector3 lRaceCarNormal(__vspltisw(0));
        Vector3 lTrafficNormal(__vspltisw(0));

        lrContact.mPointOnA = ProjectSphereContactOntoBox(lRaceCarSphere, rw::math::vpu::Negate(lNormal),
                                                          lrContact.mPointOnA, lRaceCarTransform,
                                                          &lRaceCarNormal);
        lrContact.mPointOnB = ProjectSphereContactOntoBox(lTrafficSphere, lNormal,
                                                          lrContact.mPointOnB, lTrafficTransform,
                                                          &lTrafficNormal);

        // The projected racecar point + the contact normal in TRAFFIC local space, tested
        // against the traffic body's box half extents (vehPhys+0x6A0).
        const Matrix44Affine lTrafficInverse =
            rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lTrafficTransform);
        const Vector3 lPointOnRaceCarLocal =
            rw::math::vpu::TransformPoint(lTrafficInverse, lrContact.mPointOnA);
        const Vector3 lNormalTrafficLocal =
            rw::math::vpu::TransformVector(lTrafficInverse, lrContact.mNormal);
        const Vector3 lHalfExtents = lpTrafficModel->GetHalfExtents();

        // ⚠️ THE X TEST IS NOT THE Y/Z TEST -- the console's three vcmpgefp. have DIFFERENT operand
        // order and the tree had all three the same way round. Verbatim:
        //   0x825DC508  vcmpgefp. v0, v12(|local.x|), v0(halfExtents.x)   -> |local.x| >= hx
        //   0x825DC538  vcmpgefp. v0, v0(halfExtents.y), v12(|local.y|)   -> hy >= |local.y|
        //   0x825DC568  vcmpgefp. v0, v0(halfExtents.z), v13(|local.z|)   -> hz >= |local.z|
        // which is what the name says: the race car's point is BEYOND the traffic box laterally
        // while still level with it and alongside it -- it hit the SIDE. (Inside-the-box on all
        // three axes would be a containment test, and would snap the normal to +-xAxis for
        // head-on hits too.)
        const bool lbRaceCarHitSideOfTraffic =
            std::fabs(lPointOnRaceCarLocal.mV.x) >= lHalfExtents.mV.x &&
            lHalfExtents.mV.y >= std::fabs(lPointOnRaceCarLocal.mV.y) &&
            lHalfExtents.mV.z >= std::fabs(lPointOnRaceCarLocal.mV.z) &&
            (lPointOnRaceCarLocal.mV.x * lNormalTrafficLocal.mV.x) > 0.0f;

        if (lbRaceCarHitSideOfTraffic)
        {
            // Snap the normal to the traffic box's lateral axis, signed by which side was hit.
            lrContact.mNormal = lTrafficTransform.xAxis * Sign(lPointOnRaceCarLocal.mV.x);
        }
        else
        {
            const Vector3 lVelocityA = lpRaceCarModel->GetVehiclePhysics()->GetLinearVelocity();
            const Vector3 lVelocityB = lpTrafficModel->GetVehiclePhysics()->GetLinearVelocity();
            const Vector3 lRelativeVelocity = lVelocityB - lVelocityA;

            const f32 lvfRelativeVelocityDotA = std::fabs(rw::math::vpu::Dot(lRelativeVelocity, lRaceCarNormal));
            const f32 lvfRelativeVelocityDotB = std::fabs(rw::math::vpu::Dot(lRelativeVelocity, lTrafficNormal));

            lrContact.mNormal = lvfRelativeVelocityDotB > lvfRelativeVelocityDotA
                                    ? rw::math::vpu::Negate(lRaceCarNormal)
                                    : lTrafficNormal;

            // Console streams mNormal/lNormal/the dots/velocities/lPointOnRaceCarLocal/
            // lRaceCarNormal/lTrafficNormal/lbRaceCarHitSideOfTraffic/lTrafficTransform; lowered
            // per the standing rule.
            CGS_ASSERT_AT(rw::math::vpu::Dot(lrContact.mNormal, lNormal) > 0.0f,
                       "lPotentialContact.mNormal: ", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1568);   // :1568
        }

        // Common exit gate -- streams the full local set incl. both spheres and
        // "lpTrafficModel->GetHalfExtents(): "; lowered per the standing rule.
        CGS_ASSERT_AT(rw::math::vpu::Dot(lrContact.mNormal, lNormal) > 0.0f,
                   "\n lPotentialContact.mNormal: ", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1580);   // :1580
    }

    // ==========================================================================================
    // FixUpVehicleContact @ 0x825DCBB8
    //
    // The car-vs-car (or traffic-vs-traffic) box fix-up: project both contact points onto their
    // car's box along +-mNormal, then keep whichever projected face normal opposes the relative
    // velocity harder. (The traffic-vs-traffic contacts arrive here from the driver's queue-[0]
    // walk with both ids already rewritten to physics space.)
    // ==========================================================================================
    void DeformationManager::FixUpVehicleContact(
        CgsSceneManager::SceneManagerIO::PotentialContact& lrContact,
        CgsSceneManager::VolumeInstanceId lCarAVolInstId,
        CgsSceneManager::VolumeInstanceId lCarBVolInstId)
    {
        const u32 luOwnerA = static_cast<u32>(lCarAVolInstId.muId >> 56) & 0xFFu;
        const u32 luOwnerB = static_cast<u32>(lCarBVolInstId.muId >> 56) & 0xFFu;
        CGS_ASSERT((luOwnerA == 1u && luOwnerB == 1u) || (luOwnerA == 2u && luOwnerB == 2u),
                   "( lCarAVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lCarBVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR ) || "
                   "( lCarAVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && lCarBVolInstId.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )");   // :1772

        const CgsSceneManager::EntityId lEntityCarAModelIndex = static_cast<u32>(lCarAVolInstId.muId >> 32);
        const s32 liCarAModelIndex = FindModelIndexByEntityID(lEntityCarAModelIndex);
        const CgsSceneManager::EntityId lEntityCarBModelIndex = static_cast<u32>(lCarBVolInstId.muId >> 32);
        const s32 liCarBModelIndex = FindModelIndexByEntityID(lEntityCarBModelIndex);
        CGS_ASSERT_AT(liCarAModelIndex != -1, "liCarAModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1798);   // :1798
        CGS_ASSERT_AT(liCarBModelIndex != -1, "liCarBModelIndex != -1", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1799);   // :1799

        DeformableObject* lpCarAModel = &mpaModels[liCarAModelIndex];
        DeformableObject* lpCarBModel = &mpaModels[liCarBModelIndex];

        const CgsGeometric::Sphere lCarBSphere =
            lpCarBModel->GetDeformationSphereFromVolumeInstance(lCarBVolInstId);
        const CgsGeometric::Sphere lCarASphere =
            lpCarAModel->GetDeformationSphereFromVolumeInstance(lCarAVolInstId);

        const Matrix44Affine& lCarATransform = lpCarAModel->GetVehiclePhysics()->GetTransform();
        const Matrix44Affine& lCarBTransform = lpCarBModel->GetVehiclePhysics()->GetTransform();

        const Vector3 lNormal = lrContact.mNormal;
        Vector3 lCarANormal(__vspltisw(0));
        Vector3 lCarBNormal(__vspltisw(0));

        lrContact.mPointOnA = ProjectSphereContactOntoBox(lCarASphere, rw::math::vpu::Negate(lNormal),
                                                          lrContact.mPointOnA, lCarATransform,
                                                          &lCarANormal);
        lrContact.mPointOnB = ProjectSphereContactOntoBox(lCarBSphere, lNormal,
                                                          lrContact.mPointOnB, lCarBTransform,
                                                          &lCarBNormal);

        const Vector3 lVelocityA = lpCarAModel->GetVehiclePhysics()->GetLinearVelocity();
        const Vector3 lVelocityB = lpCarBModel->GetVehiclePhysics()->GetLinearVelocity();
        const Vector3 lRelativeVelocity = lVelocityB - lVelocityA;

        const f32 lvfRelativeVelocityDotA = std::fabs(rw::math::vpu::Dot(lRelativeVelocity, lCarANormal));
        const f32 lvfRelativeVelocityDotB = std::fabs(rw::math::vpu::Dot(lRelativeVelocity, lCarBNormal));

        lrContact.mNormal = lvfRelativeVelocityDotB > lvfRelativeVelocityDotA
                                ? rw::math::vpu::Negate(lCarANormal)
                                : lCarBNormal;

        // Console streams mNormal/lNormal/the dots/lRelativeVelocity/lVelocityA/lVelocityB/
        // lCarANormal/lCarBNormal/lCarATransform/lCarBTransform; lowered per the standing rule.
        CGS_ASSERT_AT(rw::math::vpu::Dot(lrContact.mNormal, lNormal) > 0.0f,
                   "lPotentialContact.mNormal: ", CGS_ARTIST_BRNDEFORMATIONMANAGER_FILE, 1848);   // :1848
    }
}
}
