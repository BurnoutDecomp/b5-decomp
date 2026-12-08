// ============================================================================
// GameSource/Physics/DeformationManager/BrnDeformationManager_Contacts.cpp
//
// BrnPhysics::Deformation::DeformationManager -- the per-frame CONTACT + QUERY spine
// of the deformation manager. This TU group bodies the manager's contact-routing,
// penetration-solve, triangle-cache, contact-fixup and per-car spatial-query methods,
// reconstructed STORE-FOR-STORE / BRANCH-FOR-BRANCH from the X360 ARTIST.XEX asm in
// scratchpad/wave5/dos_manager.txt (each function's @addr is cited at its body).
//
// LAYOUT NOTE: the X360 manager keeps a fixed pool of up to KU_MAX_DEFORMATION_MODELS
// (28) DeformableObject models (mpaModels, 26496-byte console stride); parallel id/index
// tables; and a BitArray<28> (mModelsAdded) marking live slots. Every access here is BY
// MEMBER NAME -- the console-relative byte offsets in the asm (mpaModels @ +76032,
// miPlayerModelIndex @ +76040, ma8RaceCarToModelIndex @ +76044,
// ma8GlobalTrafficToModelIndex @ +76072, mDetachedPartManager @ +48112,
// mDetachedWheelManager @ +72928, the mModelsAdded words @ +18976) do NOT reproduce on
// the x64 host, so they are translated to the named members the frozen header pins. The
// asm's `26496 * index + mpaModels` is `&mpaModels[index]`; the inlined BitArray
// lowest-set-bit walk (`field*64 + 63 - clz64(field & -field)`) is the committed
// BitArray<28>::GetFirstNonZeroBit / GetNextNonZeroBit; the heavy `vcmpeqfp.`/`vmsum3fp`
// SIMD blocks are the per-lane self-compare NaN tripwires (RwMathVPU::IsValid),
// assert-path-only and non-gating -- reproduced as CGS_ASSERT(vpu::IsValid(...), "<msg>").
// ============================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. DeformationManager::SolvePenetration 0x82621B08): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                         // gpDebugPrint (the solve boot witness)
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"                                       // CgsModule::IOBufferStack::CreateIOBuffer<T>
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"                          // CgsDev::PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"                     // CgsSceneManager::SceneManagerIO::PotentialContact (FLAG: newly homed)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"                          // CgsPhysics::PhysicsSimulationIO::OutContactSpy (CreateDetached* in-spy)
#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"                                   // ContactSpy::PhysicalCarPartContact (+EBodyParts placeholder)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"         // DeformableObject (+ DeformationSensor via its includes)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPenetrationSolver.h"        // PenetrationSolver
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.h"         // PhysicalBodyPart
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.h"            // PhysicalWheel
#include "rw/math/vpu/vector3_operation.h"                                                        // rw::math::vpu::IsValid(Vector3)

// ---- the part/wheel world-contact-generation forwarders (2026-08-27, detach-3 wave) ------------
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"  // CollisionGenerator (the real one)
#include "GameSource/Physics/BrnContactGenerationList.h"                                           // ContactGenList
#define CGS_ARTIST_BRNDEFORMATIONMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/BrnDeformationManager.cpp"
namespace BrnPhysics
{
namespace Deformation
{
    // The result-list tag each walk hands to DeformableObject: "li r10, 1" in the body-part wrapper
    // @0x82622B28, the register left at 0 in the wheel wrapper @0x82622E08. See the banner below.
    static const u32 KU_BODY_PART_RESULT_LIST_TAG      = 1u;
    static const u32 KU_DETACHED_WHEEL_RESULT_LIST_TAG = 0u;
}
}
#define CGS_ARTIST_BRNPENETRATIONSOLVER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\deformationmanager\\deformationphysics\\BrnPenetrationSolver.h"
namespace BrnPhysics
{
namespace Deformation
{
    // ------------------------------------------------------------------------------------------
    // Local file-scope constants + helpers (reconstructed from the asm; no fabricated rodata).
    // ------------------------------------------------------------------------------------------
    namespace
    {
        // Pool capacity tripwire bound (KU_MAX_DEFORMATION_MODELS == 28).
        const s32 KI_MAX_DEFORMATION_MODELS = 28;

        // BrnWorld::EEntityType owner-byte selectors the asm compares the volume-instance owner
        // bytes against (the full BrnWorld::EEntityType enum is not homed in-tree; these mirror the
        // values baked into the asm assert strings).
        const u32 KU_OWNER_WORLD                   = 0;  // BrnWorld::E_ENTITYTYPE_WORLD
        const u32 KU_OWNER_RACECAR_BRNDEFORMATIONMANAGERCONTACTS                 = 1;  // BrnWorld::E_ENTITYTYPE_RACECAR
        const u32 KU_OWNER_TRAFFIC_VEHICLE_BRNDEFORMATIONMANAGERCONTACTS         = 2;  // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
        const u32 KU_OWNER_RACECAR_DEFORMABLE_PART_BRNDEFORMATIONMANAGERCONTACTS = 6;  // BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART
        const u32 KU_OWNER_TRAFFIC_DEFORMABLE_PART_BRNDEFORMATIONMANAGERCONTACTS = 7;  // BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART
        const u32 KU_OWNER_DETACHED_RACECAR_WHEEL_BRNDEFORMATIONMANAGERCONTACTS  = 9;  // BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL
        const u32 KU_OWNER_DETACHED_TRAFFIC_WHEEL_BRNDEFORMATIONMANAGERCONTACTS  = 10; // BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL

        // Detached-pool capacity bounds (the asm asserts muPolyTagA against these).
        const u32 KU_MAX_DETACHED_PARTS_BRNDEFORMATIONMANAGERCONTACTS  = 0x32; // 50
        const u32 KU_MAX_DETACHED_WHEELS_BRNDEFORMATIONMANAGERCONTACTS = 0x70; // 112

        // Race-car / total-traffic index bounds (FindModelIndexByGlobalEntityID asserts).
        const u32 KU_MAX_NUM_RACE_CARS_BRNDEFORMATIONMANAGERCONTACTS   = 8;     // Vehicle::ku8MaxNumRaceCars
        const u32 KU_MAX_TOTAL_TRAFFIC_BRNDEFORMATIONMANAGERCONTACTS   = 0x258; // BrnTraffic::KU_MAX_TOTAL_TRAFFIC_BRNDEFORMATIONMANAGERCONTACTS (600)

        // The owner byte of a packed VolumeInstanceId == high byte of the embedded entity word ==
        // bits [56..63] of the 64-bit id (CgsVolumeInstanceId.h: owner at bits [24..31] of the high
        // dword). The X360 reads this as HIBYTE(*(contact + idOffset)).
        inline u32 GetVolumeInstanceOwner_BRNDEFORMATIONMANAGERCONTACTS(const CgsSceneManager::VolumeInstanceId& lrId)
        {
            return static_cast<u32>(lrId.muId >> 56) & 0xFFu;
        }

        // RwMathVPU::IsValid(Vector3) -- per-lane self-compare NaN tripwire (the asm's vspltw +
        // vcmpeqfp. over lanes x/y/z). A lane is valid iff it equals itself (not NaN).
        inline bool IsValidVec3(const Vector3& lrV)
        {
            return rw::math::vpu::IsValid(lrV);
        }

        // RwMathVPU::IsValid(Matrix44Affine) -- the four affine rows' xyz lanes are each
        // self-compared (the penetration solve validates the model transform row-by-row). Non-gating.
        inline bool IsValidMatrix(const Matrix44Affine& lrM)
        {
            return IsValidVec3(lrM.xAxis) && IsValidVec3(lrM.yAxis)
                && IsValidVec3(lrM.zAxis) && IsValidVec3(lrM.wAxis);
        }
    }

    // ==========================================================================================
    // ReadPotentialVehicleWorldContact @ 0x82604590 -- ⭐ MOVED 2026-08-06 (big-five #2 wave) to
    // the MOUNTED slice TU BrnDeformationManager_ContactBridges.cpp: it is a direct callee of
    // PhysicsModule::BridgeContactsToSimulation and this TU is still unmounted. Body verbatim
    // there (one flagged tripwire upgrade, documented at the body). Fold back when this TU mounts.
    // ==========================================================================================
    // ==========================================================================================
    // SolvePenetration @ 0x82621B08
    //
    // Run the shared penetration solver over every live model this frame. Create the solver IO
    // buffer; for each live model: validate its transform, add it to the solver as an object, and
    // push its stored contacts into the solver (vs all other models). Add the articulated-joint
    // contacts, Solve(), then read the solved transforms back into each live model's rigid body.
    // The three perf-monitor regions (add / solve / read-back) bracket the three phases.
    // ==========================================================================================
    void DeformationManager::SolvePenetration(
        IOBufferStack* lpIOBufferStack,
        const PhysicsModuleIO::PotentialContactInterface* lpContacts)
    {
        // Build a PenetrationSolver in the IO-buffer stack. FLAG (cross-TU type-namespace mismatch
        // to reconcile at consolidation): the frozen header types lpIOBufferStack as the local
        // placeholder BrnPhysics::Deformation::IOBufferStack*, whereas the buffer-stack API lives on
        // CgsModule::IOBufferStack (the DWARF type the asm calls CreateIOBuffer/DestroyIOBuffer on).
        // The placeholder must be unified with CgsModule::IOBufferStack; the calls below use that API.
        PenetrationSolver* lpSolver = 0;
        lpIOBufferStack->CreateIOBuffer<PenetrationSolver>(&lpSolver, "PenetrationSolver");

        // ---- PHASE 1: add each live model + its stored contacts to the solver. ----
        CgsDev::PerfMonCpu::StartMonitor(miPostPhysicsUpdateAddContactsToPenSolverPerfMon);

        // The WORLD pseudo-body first (crash parity G23-D1, 2026-09-23): an inlined
        // AddObject(KI_MAX_DEFORMATION_MODELS, identity, 0) at 0x82621B44..0x82621C1C, every solve.
        // Rows built on the stack from f13 = flt_82001C98 (1.0) and f0 = flt_82001CC0 (0.0) --
        // (1,0,0,0) (0,1,0,0) (0,0,1,0) (0,0,0,0), every w lane 0, a zero translation -- and stored
        // with stvx128 to solver+0x710/+0x720/+0x730/+0x740 == maObjectTransforms[28] (Solve indexes
        // 64*idx+0x10); then `vspltisw v10,0 ; li r5,0x910 ; stvx128 v10,r21,r5` ==
        // mavfBodyWeighting[28] (16*idx+0x750) = 0. PS3 SolvePenetration 0x74A08C makes the same
        // stores (+1808 rows, +2320 zero). CreateIOBuffer<PenetrationSolver> writes only the two
        // counts, so without this the slot kept whatever the IO-buffer stack held. (Today nothing
        // reads slot 28: Solve's world loop reads only miIndexA -- 1:1 hygiene.) The SDK affine
        // identity is exactly those rows (its wAxis is all zero).
        Matrix44Affine lWorldTransform;
        lWorldTransform.SetIdentity();
        const VecFloat lvfWorldWeight(0.0f);
        lpSolver->AddObject(KI_MAX_DEFORMATION_MODELS, lWorldTransform, lvfWorldWeight);

        for (s32 liModelIndex = mModelsAdded.GetFirstNonZeroBit();
             liModelIndex >= 0;
             liModelIndex = mModelsAdded.GetNextNonZeroBit(liModelIndex))
        {
            // NOTE (asm-faithful): the Phase-1 add loop body begins directly with the model
            // transform load + RwMathVPU::IsValid tripwire (asm @0x82621B08, BrnDeformationManager.cpp:947);
            // there is NO 'liObjectIndex < KI_MAX_PENETRATION_BODIES' bound assert at the top of this
            // loop. (That assert exists ONLY in the Phase-3 read-back loop below, BrnPenetrationSolver.h:221,
            // asm guard 'v114 >= 29'.) The 'invalid index : ' FireAssert seen in the Phase-1 asm belongs to
            // the inlined BitArray GetNextNonZeroBit walk (CgsBitArray.h:203), not the loop body.
            DeformableObject& lrModel = mpaModels[liModelIndex];

            Matrix44Affine lTransform;
            lrModel.GetTransform(lTransform);
            CGS_ASSERT_AT(IsValidMatrix(lTransform), "RwMathVPU::IsValid( lTransform )", CGS_ARTIST_BRNDEFORMATIONMANAGER_CPP_FILE, 947);

            // The per-object weighting is the model's weight factor (the asm splats the w-lane of
            // *(model+6476)+4176 -- the model's rigid-body weight).
            lpSolver->AddObject(liModelIndex, lTransform, lrModel.GetWeightFactor());
            // (lpDefObjBase = the model-pool base, liWorldObjectIndex = the WORLD pseudo-body
            // index, liObjectIndex = this car's model index -- DWARF names; see the callee's
            // ⭐ 2026-08-23 note, the old liBodyIndex/liWorldIndex pair was the wrong way round.)
            lrModel.AddContactsToPenetrationSolver(lpSolver, mpaModels,
                                                   KI_MAX_DEFORMATION_MODELS, liModelIndex);
        }

        // The articulated-joint contacts (traffic joints etc.) go in after the per-model contacts.
        AddArticulatedJointContacts(lpSolver, lpContacts);

        CgsDev::PerfMonCpu::StopMonitor(miPostPhysicsUpdateAddContactsToPenSolverPerfMon);

        // ---- PHASE 2: solve all accumulated penetrations. ----
        // ⭐ 2026-08-14 (walls leg 4): Solve() is called TWICE, back-to-back -- two relaxation
        // passes. Cross-witnessed on BOTH consoles (X360 0x82622110 + 0x82622114 are consecutive
        // `bl Solve`; the PS3 twin @0x74A08C shows the same pair). The single-call body that sat
        // here unmounted was the under-relaxed variant; fixed at mount time.
        CgsDev::PerfMonCpu::StartMonitor(miPostPhysicsUpdateSolvePenetrationPerfMon);
        lpSolver->Solve();
        lpSolver->Solve();
        CgsDev::PerfMonCpu::StopMonitor(miPostPhysicsUpdateSolvePenetrationPerfMon);

        // ---- PHASE 3: read the solved transforms back into each live model's rigid body. ----
        CgsDev::PerfMonCpu::StartMonitor(miPostPhysicsUpdateReadTransformsFromPenSolverPerfMon);
        for (s32 liModelIndex = mModelsAdded.GetFirstNonZeroBit();
             liModelIndex >= 0;
             liModelIndex = mModelsAdded.GetNextNonZeroBit(liModelIndex))
        {
            CGS_ASSERT_AT(liModelIndex < KI_MAX_PENETRATION_BODIES,
                       "liObjectIndex < KI_MAX_PENETRATION_BODIES", CGS_ARTIST_BRNPENETRATIONSOLVER_H_FILE, 221);

            // The solved transform for this object; the asm validity-tests its four rows before
            // storing it back into the model's rigid-body transform.
            const Matrix44Affine* lpSolvedTransform = lpSolver->GetUpdatedTransform(liModelIndex);
            CGS_ASSERT_AT(IsValidMatrix(*lpSolvedTransform), "RwMathVPU::IsValid( *lpTransform )", CGS_ARTIST_BRNDEFORMATIONMANAGER_CPP_FILE, 983);



            mpaModels[liModelIndex].SetTransform(lpSolvedTransform);
        }
        CgsDev::PerfMonCpu::StopMonitor(miPostPhysicsUpdateReadTransformsFromPenSolverPerfMon);

        // Tear the solver IO buffer back down.
        lpIOBufferStack->DestroyIOBuffer<PenetrationSolver>(&lpSolver);
    }

    // ==========================================================================================
    // UpdateTriangleCache @ 0x826230E8
    //
    // Update the scene triangle cache for every detached part + detached wheel. Asserts the
    // per-update scene input buffer is non-null, then forwards its scene-update interface to both
    // detached managers' UpdateTriangleCache (the asm fetches the interface once per manager).
    // ==========================================================================================
    void DeformationManager::UpdateTriangleCache(InputBuffer_Update* lpSimInputUpdate)
    {
        CGS_ASSERT_AT(lpSimInputUpdate != NULL,
                   "lpSceneInputBuffer_Update != NULL",
                                         "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/BrnDeformationManager.cpp", 2077);

        mDetachedPartManager.UpdateTriangleCache(lpSimInputUpdate->GetInSceneUpdateInterface());
        mDetachedWheelManager.UpdateTriangleCache(lpSimInputUpdate->GetInSceneUpdateInterface());
    }

    // ==========================================================================================
    // FixupBodyPartVehicleContact @0x825A0B88 / FixupWheelVehicleContact @0x825A0D98 /
    // CreateDetachedWheelContactEvent @0x825B95B0 / CreateDetachedPartContactEvent @0x825DD628
    // MOVED 2026-08-06 (bridge de-facade wave) to the mounted slice TU
    // BrnDeformationManager_ContactFixups.cpp: the de-facaded contact-spy bridge
    // (PhysicsModule::ProcessContactSpy / StoreContact) links against exactly these four, while
    // the REST of this TU (ReadPotentialVehicleWorldContact / SolvePenetration /
    // UpdateTriangleCache / the spatial queries) still carries ~19 unresolved externals of its
    // own (DeformableObject / PenetrationSolver / DeformationSensor / detached-manager
    // update methods). Bodies are verbatim there; fold back when this TU mounts.
    // ==========================================================================================

    // ==========================================================================================
    // GetSweptSpheresForCar @0x825C22D0 / IsUsingSweptSpheres @0x825C2338
    // MOVED 2026-08-14 (walls leg 1) to the mounted slice TU
    // BrnDeformationManager_ContactQueries.cpp -- DoRaceCarWorldContactGeneration @0x825EB140
    // (now real) calls them per live race car per frame, alongside the newly-lifted
    // GetSpheresForCar @0x825C2260 (an export hole; NOT the swept sibling's shape -- it returns
    // -1 gracefully with no assert). Bodies are verbatim there; fold back when this TU mounts.
    // ==========================================================================================

    // ==========================================================================================
    // GetDeformedBBox @ 0x825E87A0
    //
    // The deformed bounding box for the car with entity id lEntityId. const. Looks up the model
    // slot, asserts it is live, and forwards to DeformableObject::GetBoundingBox. (FindModelIndexBy-
    // EntityID is const; mpaModels is a const pointer in a const method but its pointees stay
    // mutable, so GetBoundingBox -- a non-const model method -- is reachable, matching the X360.)
    // ==========================================================================================
    void DeformationManager::GetDeformedBBox(CgsSceneManager::EntityId lEntityId, CgsGeometric::Box* lpBoxOut) const
    {
        const s32 liIndex = FindModelIndexByEntityID(lEntityId);
        CGS_ASSERT_AT(liIndex != -1,
            "liIndex != -1",
                "..\\..\\..\\GameSource\\Physics/DeformationManager/BrnDeformationManager.h", 551 /* ARTIST 0x825E87CC */);

        mpaModels[liIndex].GetBoundingBox(lpBoxOut);
    }

    // ==========================================================================================
    // FindModelIndexByGlobalEntityID @ 0x825B45B0 -- ⭐ MOVED 2026-08-06 (big-five #2 wave) to the
    // MOUNTED slice TU BrnDeformationManager_ContactBridges.cpp (callee of the moved
    // ReadPotentialVehicleWorldContact). Verbatim. Fold back when this TU mounts.
    // ==========================================================================================
    // ==========================================================================================
    // GetPlayerCarModel @ 0x825B44F0 -- ⭐ MOVED 2026-08-14 (deformation-mount wave) to the now-
    // MOUNTED home TU BrnDeformationManager.cpp (it was the one symbol the mount needed from this
    // still-unmounted slice). Verbatim. Fold back when this TU mounts.
    // ==========================================================================================
    // ==========================================================================================
    // DoBodyPartWorldContactGeneration      @0x82622B28 (184 insns)
    // DoDetachedWheelWorldContactGeneration @0x82622E08 (184 insns)
    //
    // ⭐⭐ BODIED 2026-08-27 (detach-3 wave). BOTH HAD NO DEFINITION ANYWHERE -- not a gate, not a
    // stub, nothing: their declarations named a phantom `VehicleInTriangleCacheInterface` no TU could
    // define, so the only caller (VehicleManager::StartPartContactGeneration) could not have called
    // them even if its tail had been written. See the evidence block at BrnDeformationManager.h:277.
    //
    // The pair are byte-identical walks apart from three constants. Each iterates mModelsAdded -- a
    // BitArray<28> whose lowest-set-bit scan the console inlines as the `field*64 + 63 - clz64(x&-x)`
    // idiom this TU's banner already documents, i.e. GetFirstNonZeroBit / GetNextNonZeroBit -- and
    // forwards to the matching DeformableObject method on mpaModels[bit] (`26496 * bit + *mpaModels`).
    // The three differences, read off the two asm listings side by side:
    //     body part : callee DeformableObject::DoBodyPartWorldContactGeneration,
    //                 manager arg = mDetachedPartManager  (this+48112, the pseudocode's +12028 dwords),
    //                 result-list tag = 1
    //     wheel     : callee DeformableObject::DoDetachedWheelWorldContactGeneration,
    //                 manager arg = mDetachedWheelManager (this+72928, the pseudocode's +18232 dwords),
    //                 result-list tag = 0
    // The CgsBitArray.h:203 "invalid index : N < 28" tripwire the console's inlined scan carries is
    // inside the committed GetNextNonZeroBit, so it is not restated here.
    //
    // ⚠️ The tag is NOT a flag word. It reaches DeformableObject as luResultListTag and is asserted
    // > 0 there ("luResultListTag > 0", BrnDeformableObject.cpp:3675) -- but ONLY on the hinged-part
    // arm, which the wheel path does not have. That is why 0 is correct for the wheel walk and would
    // be a live assert on the body-part one.
    // ==========================================================================================
    void DeformationManager::DoBodyPartWorldContactGeneration(
        const VehicleInTriangleCacheInterface* lpTriCache,
        ContactGenList* lpGenList,
        CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
        CgsMemory::SimpleDataStreamProducer* lpProducer,
        CgsMemory::LinearMalloc* lpAlloc) const
    {
        // ARTIST ends the walk on `cmpwi r31,0 ; blt` (0x82622BAC), an index test of `>= 0`.
        for (s32 liModel = mModelsAdded.GetFirstNonZeroBit();
             liModel >= 0;
             liModel = mModelsAdded.GetNextNonZeroBit(liModel))
        {
            mpaModels[liModel].DoBodyPartWorldContactGeneration(
                lpTriCache, lpGenList, lpGen, lpProducer,
                &mDetachedPartManager,
                KU_BODY_PART_RESULT_LIST_TAG,
                lpAlloc);
        }
    }

    void DeformationManager::DoDetachedWheelWorldContactGeneration(
        const VehicleInTriangleCacheInterface* lpTriCache,
        ContactGenList* lpGenList,
        CgsSceneManager::CgsCollision::CollisionGenerator* lpGen,
        CgsMemory::SimpleDataStreamProducer* lpProducer,
        CgsMemory::LinearMalloc* lpAlloc) const
    {
        // ARTIST ends the walk on `cmpwi r31,0 ; blt` (0x82622E8C), an index test of `>= 0`.
        for (s32 liModel = mModelsAdded.GetFirstNonZeroBit();
             liModel >= 0;
             liModel = mModelsAdded.GetNextNonZeroBit(liModel))
        {
            mpaModels[liModel].DoDetachedWheelWorldContactGeneration(
                lpTriCache, lpGenList, lpGen, lpProducer,
                &mDetachedWheelManager,
                KU_DETACHED_WHEEL_RESULT_LIST_TAG,
                lpAlloc);
        }
    }

}
}
