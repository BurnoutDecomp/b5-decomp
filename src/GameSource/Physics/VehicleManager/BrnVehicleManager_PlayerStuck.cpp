// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. VehicleManager::ReadPlayerStuckTractionLineTestResults 0x825C3898): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
// These functions live in BrnVehicleManager.cpp in the original (DWARF); ARTIST asserts with that unity path.
#define BRN_VEHICLEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"
#include <float.h>
// =================================================================================================
// GameSource/Physics/VehicleManager/BrnVehicleManager_PlayerStuck.cpp
//
// THE PLAYER-STUCK LEG of the traction-line chain, plus the two PLAYER-ONLY line-test consumers of
// UpdateVehiclePhysicsPostSimulation. Six console bodies; every one of them stood as a log-once
// conductor gate until 2026-09-03 (aiwave lane P2b), and those six gates were deleted with this
// file (LNK2005 is the tripwire if one reappears):
//   VehicleManager::UpdatePlayerStuckInCollisionTest        @0x825E9DD8   (87 insns)
//   VehicleManager::UpdatePlayerStuckInCollisionSpheres     @0x825C4AB8  (147)
//   VehicleManager::AddPlayerStuckInCollisionLineTests      @0x825E9B28  (171)
//   VehicleManager::ReadPlayerStuckTractionLineTestResults  @0x825C3898  (118)
//   VehicleManager::DoPlayerTractionLineTestsPostSimulation @0x826185A0  (548)
//   VehicleManager::DoPlayerStuckLineTests                  @0x825C3A70 (1041)
//
// WHAT THE LEG DOES (per frame, player car only):
//   Start half (StartVehicleTractionLineTests @0x82629CE0, already real):
//     UpdatePlayerStuckInCollisionTest -> UpdatePlayerStuckInCollisionSpheres keeps a 2 m cache
//     sphere on the car. Leave the sphere: re-centre it and re-arm the 5 s timer. Stay inside it:
//     the timer counts down. Only a car that has sat inside the sphere for 5 s posts the
//     stuck-in-collision command (AddPlayerStuckInCollisionLineTests): four lines between the
//     deformable model's wheel tag points, FL<->RR and FR<->RL, both directions each.
//   End half (EndVehicleTractionLineTests @0x82633CD8, already real):
//     ReadPlayerStuckTractionLineTestResults harvests that one record: if BOTH directions of a
//     diagonal hit world geometry the car is wedged -> mbPlayerCarStuckInCollision = true, which
//     WriteOutVehicleStats @0x8263F460 already turns into a forced reset request (the same
//     place-on-track chain the harness's BRN_CAR_TELEPORT uses). The timer re-arms to 5 s.
//   Post-simulation (UpdateVehiclePhysicsPostSimulation @0x826426E0, already real):
//     DoPlayerTractionLineTestsPostSimulation re-runs the player's four wheel traction lines ON THE
//     PPU against the player's triangle-cache window AFTER the rigid-body step (the SPU harvest fed
//     AddTractionPoint with pre-step geometry), then CalculateNewWheelPlane + StoreLocalWheelPositions.
//     DoPlayerStuckLineTests runs ONE occlusion line per frame round-robin (front plane, rear plane,
//     front sensor) and derives mbIsWedgedInWorld / mbIsFrontRayOccluded, both of which
//     UpdateRaceCarState @0x825EC808 already publishes.
//
// THE LINE-vs-TRIANGLE KERNEL. PostSimulation and DoPlayerStuckLineTests expand
// CgsGeometric::TestLinesAgainstTriangle4 (DWARF CgsLineTests.cpp:846, CgsLineTests.h).
//
// THE EPSILONS ARE NOT ZERO -- A FINDING THAT ALSO CORRECTS ContactGeneratorJob.cpp.
// This TU's two kernel statics live in .bss (unk_82FB9F10 / unk_82FB9EF0, all-zero in the image)
// and are written by DYNAMIC INITIALISERS that sit in an IDA export hole, decoded from the image
// this wave (capstone, big-endian, VA-0x82000000):
//   0x82C5B650  lfs f0, flt_8200D5F0 ; vspltw ; stvx128 -> 0x82FB9F10   == 1.0e-8f  (min determinant)
//   0x82C5B678  lfs f0, flt_82004884 ; vspltw ; stvx128 -> 0x82FB9EF0   == 1.0e-5f  (barycentric tol)
//   0x82C5BA28  lfs f0, flt_82001D9C ; vspltw ; stvx128 -> 0x82FB8FE0   == 2.0f
//               == KVF_STUCK_IN_COLLISION_CACHE_SPHERE_RADIUS (DWARF BrnVehicleManager.cpp:297)
// The job worker's OWN copies (unk_8321D330 / unk_8321D310, which ContactGeneratorJob.cpp carries as
// "KF_MIN_DETERMINANT = 0.0f / KF_BARYCENTRIC_TOLERANCE = 0.0f" on the strength of "no exported
// function writes them") are written the same way from the SAME two rodata floats:
//   0x82C71D50  lfs f0, flt_8200D5F0 -> 0x8321D330   == 1.0e-8f
//   0x82C71D78  lfs f0, flt_82004884 -> 0x8321D310   == 1.0e-5f
// That TU is not this lane's file; the correction is reported to the conductor, not applied here.
// =================================================================================================

#include "GameSource/Physics/VehicleManager/BrnVehicleManagerConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"        // GetTriangleCacheInterface
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"  // EVehicleDrivenWheel, GetTractionLine
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"                     // Wheel::GetPosition
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"                // GetPlayerModelIndex / GetPlayerCarModel
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h" // GetWheelTagPoints

#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithTriangleListStreamJobDesc.h"  // StreamCommand / StreamResult
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"   // CheckAlignment / ValidateTriangles
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"        // TriangleCacheInterface
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"                   // Triangle4 (the SoA block)
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"                 // TestLinesAgainstTriangle4
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"       // AllocateCommand / SimpleDataStreamResultIterator
#include "SharedClasses/World/BrnCollisionTag.h"                                        // KU_COLLISION_FLAG_DRIVEABLE
#include "GameShared/GameClasses/Core/CgsAssert.h"                                      // CGS_ASSERT

#include <cstring>   // std::memcpy (lane reads; the raw-byte sphere seat)

namespace BrnPhysics
{
namespace Vehicle
{
namespace
{
    typedef CgsSceneManager::CgsCollision::LineWithTriangleListStreamJobDesc LineDesc;

    // ---- constants --------------------------------------------------------------------------

    // DWARF BrnVehicleManager.cpp:297 `const VecFloat KVF_STUCK_IN_COLLISION_CACHE_SPHERE_RADIUS` (defined with the other
    // DWARF constants of BrnVehicleManager.cpp, declared in BrnVehicleManager.h).
    // Seat unk_82FB8FE0 (.bss); dyn-init @0x82C5BA28 splats flt_82001D9C == 0x40000000 == 2.0f.
    // Read by UpdatePlayerStuckInCollisionSpheres @0x825C4C58 (`lvx128 v13, r0, r11` then
    // `vrlimi128 v0, v13, 1, 0` -- only the w lane is ever used, as the sphere's radius).

    // DWARF VehiclePhysics.h:52 `const float32_t KF_STUCK_IN_COLLISION_TEST_INTERVAL`; the value is
    // flt_8200426C == 0x40A00000 == 5.0f at every re-arm site (0x825C4CD4 / 0x825C3A60) and in
    // VehiclePhysics::Reset (VehiclePhysics.cpp:1380 carries the same literal). File-local here
    // because the tree has no out-of-line definition of the DWARF's symbol yet.

    // DWARF BrnVehicleConstants.h:42 `const int32_t kiNumStuckInCollisionLineTests = 4` -- the
    // `li r3, 4 ; stw r3, 0xA8(cmd)` at 0x825E9D44/0x825E9D80 (miNumLines) and the four-line
    // harvest in ReadPlayerStuckTractionLineTestResults.
    const s32 KI_NUM_STUCK_IN_COLLISION_LINE_TESTS = 4;

    // The two kernel epsilons of THIS TU (see the banner: .bss seats + their dyn-init writers).
    //   unk_82FB9F10 <- flt_8200D5F0 == 0x322BCC77 == 9.99999994e-09  (det must exceed it)
    //   unk_82FB9EF0 <- flt_82004884 == 0x3727C5AC == 9.99999975e-06  (barycentric slack, x det)

    // flt_8208F5EC == 0x7F7FFFFF: the "no hit yet" distance the per-line best-t is seeded with
    // (0x82618614 in PostSimulation, 0x825C3A98 in DoPlayerStuckLineTests).

    // DoPlayerStuckLineTests' two "is the car moving" cut-offs, compared against SQUARED
    // magnitudes (`vmsum3fp128 v0, v0, v0` then `vcmpgtfp.`):
    //   flt_82093CE4 == 0x3CECBFB2 == 0.0289000012f      vs |angular velocity|^2  (0x825C3A98)
    //                   (== f32(0.17f)*f32(0.17f); the decimal literal 0.0289f encodes 0x3CECBFB1,
    //                   one ULP low -- the image word is what the body compares against)
    //   flt_82001C98 == 0x3F800000 == 1.0f    == 1.0^2   vs |linear velocity|^2   (0x825C3B30)
    // The DWARF names for the unsquared pair (KF_STUCK_LINETEST_ANGULARCUTOFF /
    // KF_STUCK_LINETEST_LINEARCUTOFF) belong to another TU's dump; these are the squared literals
    // this body actually loads.
}

    // =============================================================================================
    // VehicleManager::UpdatePlayerStuckInCollisionTest  @0x825E9DD8  (87 insns)
    // The Start-half entry (StartVehicleTractionLineTests calls it first, before the allocations).
    // One assert on the cache interface (which is otherwise UNREAD -- r4 is never touched again),
    // then the inlined BitArray<8>::IsBitSet on the player's index gates the sphere update.
    // =============================================================================================
    void VehicleManager::UpdatePlayerStuckInCollisionTest(
            const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCacheInterface,
            f32 lfTimeStep)
    {
        CGS_ASSERT_AT(lpTriCacheInterface != 0, "lpTriCacheInterface != NULL", BRN_VEHICLEMANAGER_CPP_FILE, 3334);

        if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            return;
        }

        const u32 luPlayer = static_cast<u32>(mePlayerActiveRaceCarIndex);

        if (mUsedRaceCars.IsBitSet(luPlayer))
        {
            UpdatePlayerStuckInCollisionSpheres(lfTimeStep);
        }
    }

    // =============================================================================================
    // VehicleManager::UpdatePlayerStuckInCollisionSpheres  @0x825C4AB8  (147 insns)
    // THE CACHE SPHERE. mStuckInCollisionTestCacheSphere is {centre.xyz, radius.w}:
    //   0x825C4C68  lvx128 v0, sphere ; vrlimi128 v0, v13, 1, 0 ; stvx128   -> sphere.w = RADIUS
    //   0x825C4C74  vsubfp v0, v9(pos), v0 ; vmsum3fp128 ; vrsqrtefp + 2 NR ; vmul  -> |pos - centre|
    //   0x825C4CB0  vsel (0 where the dot was exactly 0) ; vcmpgtfp. vs vspltw(sphere.w)
    //   hit: 0x825C4CD0  vrlimi128 v9(pos), v0(sphere), 1, 0 ; stvx128  -> centre = pos, w kept
    //        0x825C4CDC  stfs flt_8200426C -> car+0x10F0                  -> timer = 5 s
    //   else 0x825C4CEC  lfs/fsubs/stfs car+0x10F0 -= f31 (dt)
    // `pos` is row 3 of GetGraphicsVehicleTransform (`lvx128 v9, r3, 0x30`).
    // The seat is the header's raw 16-byte model of the DWARF `Sphere` (BrnVehicleManager.h:1087);
    // it is read/written whole through memcpy BY NAME, exactly the console's lvx128/stvx128 pair.
    // =============================================================================================
    void VehicleManager::UpdatePlayerStuckInCollisionSpheres(f32 lfSimTimerTimeStep)
    {
        CGS_ASSERT_AT(mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                   "mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", BRN_VEHICLEMANAGER_CPP_FILE, 3364);     // :3364
        CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(mePlayerActiveRaceCarIndex),
                   "mUsedRaceCars.IsBitSet( mePlayerActiveRaceCarIndex )", BRN_VEHICLEMANAGER_CPP_FILE, 3365);               // :3365

        RaceCarPhysics* lpPlayerCar = &maRaceCarVehicles[mePlayerActiveRaceCarIndex];                    // PS3 :3363
        Vector3 lCurrentPlayerPos = lpPlayerCar->GetGraphicsVehicleTransform().wAxis;                    // PS3 :3364

        // BrnVehicleManager.h still models the DWARF Sphere as raw bytes, hence the casts.
        mStuckInCollisionTestCacheSphere.SetRadius(KVF_STUCK_IN_COLLISION_CACHE_SPHERE_RADIUS);   // PS3 :3367

        Vector3 lDisplVec = lCurrentPlayerPos
            - mStuckInCollisionTestCacheSphere.GetPosition();   // PS3 :3370
        VecFloat lvfDisplMag = rw::math::vpu::Magnitude(lDisplVec);                                      // PS3 :3371

        if (lvfDisplMag > mStuckInCollisionTestCacheSphere.GetRadius())   // PS3 :3374
        {
            mStuckInCollisionTestCacheSphere.SetPosition(lCurrentPlayerPos);
            lpPlayerCar->SetTimeUntilStuckInCollisionTest(KF_STUCK_IN_COLLISION_TEST_INTERVAL);
        }
        else
        {
            f32 lfCurrentTime = lpPlayerCar->GetTimeUntilStuckInCollisionTest();                         // PS3 :3383
            lpPlayerCar->SetTimeUntilStuckInCollisionTest(lfCurrentTime - lfSimTimerTimeStep);
        }
    }

    // =============================================================================================
    // VehicleManager::AddPlayerStuckInCollisionLineTests  @0x825E9B28  (171 insns)
    // THE GENERATION HALF of the stuck leg: ONE 176-byte command, FOUR lines, posted only when the
    // player car exists, has an active deformation model, and has sat in the cache sphere for 5 s.
    //   0x825E9CB8  lwzx r11, lpDeformationManager, 0x12908 ; cmpwi -1   (miPlayerModelIndex, DWARF :367)
    //   0x825E9CD4  lfs f13, 0x1830(car) ; fcmpu vs flt_82001CC0 ; bgt -> post nothing
    //               (0x1830 - 0x740 == 0x10F0 == mfTimeUntilStuckInCollisionTest: "timer > 0 -> no")
    //   0x825E9CF0  GetPlayerCarModel -> GetWheelTagPoints(&lStack[4])  (v42..v45 at sp+0x70..0xA0)
    //   0x825E9D04  GetCache(player) / GetNumCachedTriangleBatches(player)
    //   0x825E9D30  AllocateCommand off mpTractionLineStreamProducer
    //   0x825E9D80  stw 4 -> miNumLines
    //   0x825E9D88  the eight stvx128 (r11 == cmd; line k start @+0x10k, end @+0x50+0x10k):
    //                 +0x00 <- tag0   +0x50 <- tag3      line 0: FL -> RR
    //                 +0x10 <- tag3   +0x60 <- tag0      line 1: RR -> FL
    //                 +0x20 <- tag1   +0x70 <- tag2      line 2: FR -> RL
    //                 +0x30 <- tag2   +0x80 <- tag1      line 3: RL -> FR
    //   0x825E9DA8  mpTriangles / miNumTriangleBatches, then CheckAlignment + ValidateTriangles
    //   0x825E9DBC  li r3, 1  -- ONE command posted (the count StartVehicleTractionLineTests sums)
    // (VehicleManagerDebugComponent::RecordStuckInCollisionLineTest(Vector3*) is DECLARED in the
    //  DWARF (:211) but the X360 body has no call to it -- xrefs_from is exhaustive above -- so no
    //  debug recording happens on the Add side.)
    // =============================================================================================
    s32 VehicleManager::AddPlayerStuckInCollisionLineTests(
            CgsSceneManager::CgsCollision::CollisionGenerator* lpTractionContactGen,
            const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpCacheInterface,
            BrnPhysics::Deformation::DeformationManager* lpDeformationManager)
    {
        CGS_ASSERT_AT(lpTractionContactGen != 0, "lpTractionContactGen != NULL", BRN_VEHICLEMANAGER_CPP_FILE, 2057);     // :2057
        CGS_ASSERT_AT(lpCacheInterface != 0, "lpCacheInterface != NULL", BRN_VEHICLEMANAGER_CPP_FILE, 2058);             // :2058
        CGS_ASSERT_AT(lpDeformationManager != 0, "lpDeformationManager != NULL", BRN_VEHICLEMANAGER_CPP_FILE, 2059);     // :2059

        s32 liPlayerIndex = mePlayerActiveRaceCarIndex;                                                  // PS3 :2061

        if (liPlayerIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID && mUsedRaceCars.IsBitSet(liPlayerIndex)
            && lpDeformationManager->GetPlayerModelIndex() != -1)                                        // PS3 :2063
        {
            RaceCarPhysics* lpPlayerCar = &maRaceCarVehicles[liPlayerIndex];                             // PS3 :2071
            if (lpPlayerCar->GetTimeUntilStuckInCollisionTest() <= 0.0f)                                 // PS3 :2079
            {
                const CgsGeometric::Triangle4* lpCachedTriangles;                                        // PS3 :2081
                s32 liNumCachedTri4s;                                                                    // PS3 :2082
                void* lpCommandAddress;                                                                  // PS3 :2083
                LineDesc::StreamCommand* lpCommand;                                                      // PS3 :2084
                Vector3 laWheelTagPoints[eNumDrivenWheels];                                              // PS3 :2087

                lpDeformationManager->GetPlayerCarModel()->GetWheelTagPoints(laWheelTagPoints);          // PS3 :2089

                lpCachedTriangles = lpCacheInterface->GetCache(liPlayerIndex);
                liNumCachedTri4s = lpCacheInterface->GetNumCachedTriangleBatches(liPlayerIndex);

                mpTractionLineStreamProducer->AllocateCommand(&lpCommandAddress);                        // PS3 :2096
                lpCommand = static_cast<LineDesc::StreamCommand*>(lpCommandAddress);                     // PS3 :2097

                lpCommand->miNumLines = KI_NUM_STUCK_IN_COLLISION_LINE_TESTS;

                // The two wheel diagonals, each in both directions.
                lpCommand->maLineStart[0] = laWheelTagPoints[0];                                         // PS3 :2100
                lpCommand->maLineEnd[0] = laWheelTagPoints[3];
                lpCommand->maLineStart[1] = laWheelTagPoints[3];                                         // PS3 :2103
                lpCommand->maLineEnd[1] = laWheelTagPoints[0];
                lpCommand->maLineStart[2] = laWheelTagPoints[1];                                         // PS3 :2106
                lpCommand->maLineEnd[2] = laWheelTagPoints[2];
                lpCommand->maLineStart[3] = laWheelTagPoints[2];                                         // PS3 :2109
                lpCommand->maLineEnd[3] = laWheelTagPoints[1];

                // The command's {triangles, batch count} pair at +0xA0 is a TriangleList.
                CgsSceneManager::CgsCollision::TriangleList& lrTriangleList =
                    *reinterpret_cast<CgsSceneManager::CgsCollision::TriangleList*>(&lpCommand->mpTriangles);
                lrTriangleList.SetTriangleBuffer(lpCachedTriangles, liNumCachedTri4s);                   // PS3 :2115
                lrTriangleList.CheckAlignment();
                lrTriangleList.ValidateTriangles();

                return 1;
            }
        }

        return 0;                                                                                        // PS3 :2123
    }

    // =============================================================================================
    // VehicleManager::ReadPlayerStuckTractionLineTestResults  @0x825C3898  (118 insns)
    // THE HARVEST HALF. Same three preconditions as the Add (player exists, bit set, timer <= 0)
    // -- NOT the deformation-model test, which is why the record read is null-guarded: a frame
    // where the Add posted nothing leaves the cursor past the end and GetCurrent answers NULL.
    //   0x825C39D4  GetCurrent -> r31 (NULL -> done)
    //   0x825C39F0  mDebugComponent.RecordStuckInCollisionLineTestResult(r31)
    //   0x825C39F4  lbz +0xB4/+0xB5 -> (hit0 && hit1) ; lbz +0xB6/+0xB7 -> (hit2 && hit3)
    //   0x825C3A58  stb 1 -> this+0x2A240 (172608 == mbPlayerCarStuckInCollision) if either
    //   0x825C3A64  stfs flt_8200426C -> car+0x10F0  (timer re-armed to 5 s, hit or miss)
    // NO GetNext: this is the LAST of the three harvests EndVehicleTractionLineTests runs, and
    //    the console does not advance the shared cursor after it. Reproduced.
    // =============================================================================================
    void VehicleManager::ReadPlayerStuckTractionLineTestResults(
            CgsMemory::SimpleDataStreamResultIterator* lpResultIterator)
    {
        if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            return;
        }

        const u32 luPlayer = static_cast<u32>(mePlayerActiveRaceCarIndex);

        if (!mUsedRaceCars.IsBitSet(luPlayer))
        {
            return;
        }

        // DWARF local lpPlayerCar (BrnVehicleManager.cpp:2245): ARTIST forms &maRaceCarVehicles[i]
        // once (0x825C39B8 addi r30,r11,0x740) and reads/writes the timer off it.
        RaceCarPhysics* lpPlayerCar = &maRaceCarVehicles[luPlayer];
        if (lpPlayerCar->GetTimeUntilStuckInCollisionTest() > 0.0f)
        {
            return;
        }

        const LineDesc::StreamResult* const lpResult =
            static_cast<const LineDesc::StreamResult*>(lpResultIterator->GetCurrent());
        if (lpResult == 0)
        {
            return;
        }

        mDebugComponent.RecordStuckInCollisionLineTestResult(lpResult); // 0x825C39F0 -> 0x825B7A48

        // Lines 0/1 are FL<->RR both ways, 2/3 are FR<->RL both ways (see the Add's store map).
        // A diagonal counts only when BOTH directions hit: geometry between the two wheels.
        bool lbStuckAlongFrontLeftToRearRight =
            (lpResult->mabHit[0] != 0) && (lpResult->mabHit[1] != 0);
        bool lbStuckAlongFrontRightToRearLeft =
            (lpResult->mabHit[2] != 0) && (lpResult->mabHit[3] != 0);

        if (lbStuckAlongFrontLeftToRearRight || lbStuckAlongFrontRightToRearLeft)
        {
            mbPlayerCarStuckInCollision = true;
        }

        lpPlayerCar->SetTimeUntilStuckInCollisionTest(KF_STUCK_IN_COLLISION_TEST_INTERVAL);
    }

    // =============================================================================================
    // VehicleManager::DoPlayerTractionLineTestsPostSimulation  @0x826185A0  (548 insns)
    // The player's four wheel traction lines, re-tested on the PPU after the simulation step.
    //   0x826185F0  per wheel: GetTractionLine(wheel, &start[w], &end[w]) ; hit=0 ; best=FLT_MAX ;
    //               normal=0 ; tag=0
    //   0x82618678  v13 = car+0x20 (mTransform.yAxis, the body UP row) ; v0 = car+0x50
    //               (mLinearVelocity) ; vmsum3fp128 ; vxor sign  ->  s = -dot3(vel, up)
    //   0x8261868C  if (s > 0)   [loop-invariant; the console re-tests it per wheel]
    //   0x826186C0      start[w] = up * s * dt + start[w]          (vmaddfp v12, v12, v10, v11)
    //               i.e. a car still moving INTO the ground has its probes lifted by the distance
    //               it will sink this step, so the post-step test starts above the surface.
    //   0x826186D8  GetCache(player) / GetNumCachedTriangleBatches(player), both inlined with their
    //               own asserts (CgsSceneManagerModuleIO.h:1286/:1295, CgsCachedTriangleList.h:153)
    //   0x82618760  TestLinesAgainstTriangle4, expanded: it clears the per-line state again, then runs
    //               the kernel (0x826188B0)
    //   0x82618D9C  per hit wheel: pos = (end - start) * t + start  [start == the LIFTED start]
    //               AddTractionPoint(wheel, v1 = pos, v2 = normal, r5 = tag lane 0)
    //   0x82618E0C  CalculateNewWheelPlane() ; StoreLocalWheelPositions()
    // PPC float-arg rule: f1 (the timestep) is the SECOND declared parameter but r4 is still the
    //    input interface -- the prototype in the DWARF (:1454) and `stfs f1, arg_24` agree.
    // =============================================================================================
    void VehicleManager::DoPlayerTractionLineTestsPostSimulation(const VehicleInputInterface* lpInputInterface, f32 lfTimeStep)
    {
        Vector3 laLinesStart[eNumDrivenWheels];                                                            // :3410
        Vector3 laLinesEnd[eNumDrivenWheels];
        VecFloat lavfMinLineParams[eNumDrivenWheels];
        Vector4 laNormals[eNumDrivenWheels];
        VecFloat lavfSurfaceTags[eNumDrivenWheels];
        bool labIntersections[eNumDrivenWheels];

        const VehicleInputInterface::InTriangleCacheInterface* lpCacheInterface = lpInputInterface->GetTriangleCacheInterface();   // :3418
        uint8_t lu8Wheel;
        RaceCarPhysics* lpPlayerCar = &maRaceCarVehicles[mePlayerActiveRaceCarIndex];                      // :3423
        const VecFloat KF_ZERO = rw::math::vpu::GetVecFloat_Zero();                                        // :3427

        for (lu8Wheel = 0; lu8Wheel < eNumDrivenWheels; ++lu8Wheel)                                        // :3428
        {
            lpPlayerCar->GetTractionLine(static_cast<EVehicleDrivenWheel>(lu8Wheel), laLinesStart[lu8Wheel], laLinesEnd[lu8Wheel]);

            laNormals[lu8Wheel] = rw::math::vpu::GetVector4_Zero();
            lavfMinLineParams[lu8Wheel] = rw::math::fpu::MAX_FLOAT;                                        // :3433
            lavfSurfaceTags[lu8Wheel] = KF_ZERO;
            labIntersections[lu8Wheel] = false;
        }

        // Start each line where the wheel was before the step when the body has sunk towards the ground.
        for (lu8Wheel = 0; lu8Wheel < eNumDrivenWheels; ++lu8Wheel)                                        // :3441
        {
            VecFloat lvfVelocityTowardsWheels = -rw::math::vpu::Dot(lpPlayerCar->GetLinearVelocity(), lpPlayerCar->GetTransform().yAxis);   // :3443
            if (lvfVelocityTowardsWheels > KF_ZERO)
            {
                laLinesStart[lu8Wheel] += lpPlayerCar->GetTransform().yAxis * lvfVelocityTowardsWheels * VecFloat(lfTimeStep);   // :3446
            }
        }

        const CgsGeometric::Triangle4* lpCachedTriangles = lpCacheInterface->GetCache(mePlayerActiveRaceCarIndex);   // :3451
        int32_t liNumCachedTri4s = lpCacheInterface->GetNumCachedTriangleBatches(mePlayerActiveRaceCarIndex);

        CgsGeometric::TestLinesAgainstTriangle4(lpCachedTriangles, liNumCachedTri4s, eNumDrivenWheels, laLinesStart, laLinesEnd,
                                                lavfMinLineParams, laNormals, lavfSurfaceTags, labIntersections);   // :3464

        Vector3 lTractionLine;                                                                             // :3467
        Vector3 lIntersectPoint;
        Vector3 lNormal;
        uint32_t luSurfaceTag;

        for (lu8Wheel = 0; lu8Wheel < eNumDrivenWheels; ++lu8Wheel)                                        // :3473
        {
            if (labIntersections[lu8Wheel])                                                                // :3475
            {
                lTractionLine = laLinesEnd[lu8Wheel] - laLinesStart[lu8Wheel];                             // :3478
                lIntersectPoint = laLinesStart[lu8Wheel] + lTractionLine * lavfMinLineParams[lu8Wheel];
                lNormal = rw::math::vpu::GetXYZ(laNormals[lu8Wheel]);

                rw::math::vpu::detail::VectorIntrinsicUnion lSurfaceTagsIntrinsic;                         // :3483
                lSurfaceTagsIntrinsic.vector = lavfSurfaceTags[lu8Wheel].mV;
                luSurfaceTag = lSurfaceTagsIntrinsic.scalarUInt[0];

                lpPlayerCar->AddTractionPoint(static_cast<EVehicleDrivenWheel>(lu8Wheel), lIntersectPoint, lNormal, luSurfaceTag);   // :3493
            }
        }

        lpPlayerCar->CalculateNewWheelPlane();                                                             // :3498
        lpPlayerCar->StoreLocalWheelPositions();
    }

    // =============================================================================================
    // VehicleManager::DoPlayerStuckLineTests  @0x825C3A70  (1041 insns)
    // ONE occlusion line per frame, round-robin over three probes, on the player car only:
    //   plane 0 (knVehicleRoundRobinFrontPlaneToTest):  midpoint(FL,FR) -> +zAxis * mfFrontRayLength
    //   plane 4 (knVehicleRoundRobinRearPlaneToTest):   midpoint(RL,RR) -> -zAxis * mfRearRayLength
    //   plane 8 (knVehicleRoundRobinFrontSensorToTest): midpoint(FL,FR) -> +zAxis * mfFrontRaySensorLength
    // Wheel seats: +0x1B0/+0x290 == wheel 0/1 + 0x80 (Wheel::mPosition) for the front pair,
    // +0x370/+0x450 == wheel 2/3 + 0x80 for the rear pair (maWheels @+0x130, stride 0xE0).
    //
    // Control word mn8RoundRobinControlWord (+172464):
    //   0x825C3AEC..0x825C3B68  moving? |angVel|^2 > 0.0289 (car+0x60) or |linVel|^2 > 1.0 (car+0x50)
    //   0x825C3B70..0x825C3B80    -> mbIsWedgedInWorld = 0 ; word = (word & 0xF0) | 8
    //                               (both occluded bits cleared, next test = front sensor)
    //   0x825C3B90  plane = word & 12 ; 0/4/8 arms ; 12 -> assert "Unknown state condition" :3188
    //               (and the line stays whatever was on the stack)
    //   0x825C44xx  the kernel, single line, against GetTrianglesForCachedObject(player) x
    //               GetNumCachedTriangleBatches(player)
    //   result: occluded = hit && !((tag >> 16) & 0x2000)   (0x825C4930 lwz ; 0x825C4934 srwi 16 ;
    //           then per plane `rlwinm 19,29,31 ; clrlwi 31` == bit 13 of the HIGH (material) halfword
    //           == BrnWorld::KU_COLLISION_FLAG_DRIVEABLE. The LOW halfword is the group / AI-section
    //           tag -- cf. SimpleVehiclePhysics::AddTractionPoint 0x825D9654 `srwi r23,r5,16` ->
    //           Wheel::SetRoadContact -> RoadContact+0x26, the same material the crash code reads)
    //   0x825C49D0  plane 0: word |= 1  / word &= ~1     (knVehicleRoundRobinFrontPlaneOccluded)
    //   0x825C499C  plane 4: word |= 2  / word &= ~2     (knVehicleRoundRobinRearPlaneOccluded)
    //   0x825C496C  plane 8: mbIsFrontRayOccluded = occluded
    //               plane 12: assert "Unknown plane" :3262
    //   0x825C4A04  mbIsWedgedInWorld = (word & 1) && (word & 2)
    //   0x825C4A34  word &= ~12 ; 0 -> |= 4 ; 4 -> |= 8 ; 8 -> (stays 0) ; else assert "Unknown wheel" :3310
    // (No debug-component recording in this body: the DWARF's RecordStuckInCollisionLineTest is
    //  not called from it -- no store to the component's +0x440..+0x4C0 seats anywhere in the asm.)
    // The "moving" reset happens BEFORE this frame's test, so a car that just stopped runs the
    //    front SENSOR first, then plane 0, then plane 4 -- three frames to the first wedge verdict.
    // =============================================================================================
    void VehicleManager::DoPlayerStuckLineTests(const VehicleInputInterface* lpInputInterface)
    {
        Vector3 lLinesStart;                                                                               // :3109
        Vector4 lNormal;
        Vector3 lLinesEnd;
        VecFloat lvfMinLineParams;
        VecFloat lvfSurfaceTags;
        bool lbIntersections;

        Matrix44Affine lCarTransform;                                                                      // :3116
        int8_t lnCurrentTest;
        int8_t lnControlWordBools;

        rw::math::vpu::detail::VectorIntrinsicUnion lSurfaceTagsIntrinsic;                                 // :3120
        uint32_t luSurfaceTag;
        BrnWorld::CollisionTag lCollisionTag;
        uint16_t luMaterialId;
        uint16_t luGroupId;

        const VehicleInputInterface::InTriangleCacheInterface* lpCacheInterface = lpInputInterface->GetTriangleCacheInterface();   // :3127
        RaceCarPhysics* lpPlayerCarPhysics = &maRaceCarVehicles[mePlayerActiveRaceCarIndex];               // :3130

        lCarTransform = lpPlayerCarPhysics->GetTransform();                                                // :3131

        // A car that still moves is not wedged: start the round robin again at the front sensor.
        if (rw::math::vpu::Dot(lpPlayerCarPhysics->GetAngularVelocity(), lpPlayerCarPhysics->GetAngularVelocity()) > KF_STUCK_LINETEST_ANGULARCUTOFF * KF_STUCK_LINETEST_ANGULARCUTOFF
            || rw::math::vpu::Dot(lpPlayerCarPhysics->GetLinearVelocity(), lpPlayerCarPhysics->GetLinearVelocity()) > KF_STUCK_LINETEST_LINEARCUTOFF * KF_STUCK_LINETEST_LINEARCUTOFF)   // :3135
        {
            lpPlayerCarPhysics->SetIsWedgedInWorld(false);
            mn8RoundRobinControlWord &= ~(knVehicleRoundRobinPlaneBools | knVehicleRoundRobinNextTest);
            mn8RoundRobinControlWord |= knVehicleRoundRobinFrontSensorToTest;
        }

        lnCurrentTest = mn8RoundRobinControlWord & knVehicleRoundRobinNextTest;                            // :3148

        if (lnCurrentTest == knVehicleRoundRobinFrontPlaneToTest)                                          // :3153
        {
            lLinesStart = lpPlayerCarPhysics->GetWheel(eFrontLeftWheel).GetPosition() + lpPlayerCarPhysics->GetWheel(eFrontRightWheel).GetPosition();   // :3156
            lLinesStart *= 0.5f;
            lLinesStart = rw::math::vpu::TransformPoint(lLinesStart, lCarTransform);
            lLinesEnd = lLinesStart + lCarTransform.zAxis * mfFrontRayLength;                              // :3159
        }
        else if (lnCurrentTest == knVehicleRoundRobinFrontSensorToTest)                                    // :3163
        {
            lLinesStart = lpPlayerCarPhysics->GetWheel(eFrontLeftWheel).GetPosition() + lpPlayerCarPhysics->GetWheel(eFrontRightWheel).GetPosition();   // :3166
            lLinesStart *= 0.5f;
            lLinesStart = rw::math::vpu::TransformPoint(lLinesStart, lCarTransform);
            lLinesEnd = lLinesStart + lCarTransform.zAxis * mfFrontRaySensorLength;                        // :3169
        }
        else if (lnCurrentTest == knVehicleRoundRobinRearPlaneToTest)                                      // :3173
        {
            lLinesStart = lpPlayerCarPhysics->GetWheel(eRearLeftWheel).GetPosition() + lpPlayerCarPhysics->GetWheel(eRearRightWheel).GetPosition();   // :3176
            lLinesStart *= 0.5f;
            lLinesStart = rw::math::vpu::TransformPoint(lLinesStart, lCarTransform);
            lLinesEnd = lLinesStart - lCarTransform.zAxis * mfRearRayLength;                               // :3179
        }
        else
        {
            CGS_FAIL_AT("Unknown state condition", BRN_VEHICLEMANAGER_CPP_FILE, 3188);                     // :3184
        }

        const CgsGeometric::Triangle4* lpCachedTriangles = lpCacheInterface->GetCache(mePlayerActiveRaceCarIndex);   // :3189
        int32_t liNumCachedTri4s = lpCacheInterface->GetNumCachedTriangleBatches(mePlayerActiveRaceCarIndex);

        CgsGeometric::TestLinesAgainstTriangle4(lpCachedTriangles, liNumCachedTri4s, 1, &lLinesStart, &lLinesEnd,
                                                &lvfMinLineParams, &lNormal, &lvfSurfaceTags, &lbIntersections);   // :3202

        lSurfaceTagsIntrinsic.vector = lvfSurfaceTags.mV;                                                  // :3209
        luSurfaceTag = lSurfaceTagsIntrinsic.scalarUInt[0];
        luMaterialId = static_cast<uint16_t>(luSurfaceTag >> 16);
        luGroupId = static_cast<uint16_t>(luSurfaceTag);
        lCollisionTag.Construct(luMaterialId, luGroupId);                                                  // :3215

        switch (lnCurrentTest)                                                                             // :3221
        {
            case knVehicleRoundRobinFrontSensorToTest:
                if (lbIntersections && !lCollisionTag.IsDrivable())                                        // :3225
                {
                    lpPlayerCarPhysics->SetIsFrontRayOccluded(true);
                }
                else
                {
                    lpPlayerCarPhysics->SetIsFrontRayOccluded(false);                                      // :3232
                }
                break;
            case knVehicleRoundRobinRearPlaneToTest:
                if (lbIntersections && !lCollisionTag.IsDrivable())
                {
                    mn8RoundRobinControlWord |= knVehicleRoundRobinRearPlaneOccluded;
                }
                else
                {
                    mn8RoundRobinControlWord &= ~knVehicleRoundRobinRearPlaneOccluded;
                }
                break;
            case knVehicleRoundRobinFrontPlaneToTest:
                if (lbIntersections && !lCollisionTag.IsDrivable())                                        // :3245
                {
                    mn8RoundRobinControlWord |= knVehicleRoundRobinFrontPlaneOccluded;
                }
                else
                {
                    mn8RoundRobinControlWord &= ~knVehicleRoundRobinFrontPlaneOccluded;                    // :3251
                }
                break;
            default:
                CGS_FAIL_AT("Unknown plane", BRN_VEHICLEMANAGER_CPP_FILE, 3262);                           // :3258
                break;
        }

        lnControlWordBools = mn8RoundRobinControlWord & knVehicleRoundRobinPlaneBools;                     // :3268
        if ((lnControlWordBools & knVehicleRoundRobinFrontPlaneOccluded) != 0 && (lnControlWordBools & knVehicleRoundRobinRearPlaneOccluded) != 0)
        {
            lpPlayerCarPhysics->SetIsWedgedInWorld(true);
        }
        else
        {
            lpPlayerCarPhysics->SetIsWedgedInWorld(false);                                                 // :3280
        }

        mn8RoundRobinControlWord &= ~knVehicleRoundRobinNextTest;                                          // :3281
        switch (lnCurrentTest)                                                                             // :3286
        {
            case knVehicleRoundRobinFrontPlaneToTest:
                mn8RoundRobinControlWord |= knVehicleRoundRobinRearPlaneToTest;
                break;
            case knVehicleRoundRobinRearPlaneToTest:
                mn8RoundRobinControlWord |= knVehicleRoundRobinFrontSensorToTest;                          // :3293
                break;
            case knVehicleRoundRobinFrontSensorToTest:
                mn8RoundRobinControlWord |= knVehicleRoundRobinFrontPlaneToTest;
                break;
            default:
                CGS_FAIL_AT("Unknown wheel", BRN_VEHICLEMANAGER_CPP_FILE, 3310);                           // :3306
                break;
        }
    }
}
}
