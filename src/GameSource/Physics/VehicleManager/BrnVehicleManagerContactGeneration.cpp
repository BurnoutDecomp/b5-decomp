// ============================================================================
// GameSource/Physics/VehicleManager/BrnVehicleManagerContactGeneration.cpp
//
// BrnPhysics::Vehicle::VehicleManager -- the per-frame vehicle contact-generation driver.
// Home TU per the body's OWN baked assert path
// ("...gamesource\unity\../Physics/VehicleManager/BrnVehicleManagerContactGeneration.cpp") and
// the DecFIGS dwarfdump TU listing.
//
// Entry: StartVehicleContactGeneration @0x8262AEE8 (~1228 insns), reconstructed from the
// BURNOUT_X360_ARTIST.XEX asm with the PS3 DecFIGS out-of-line build @0x78A754 as the structural
// oracle (its mangle is the signature authority; it keeps the accessors the X360 inlines
// out-of-line). Driven every non-catchup frame by PhysicsModule::Update @0x825B0640.
// ============================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. VehicleManager::DoRaceCarWorldContactValidation 0x825EB6C8): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"                               // IOBufferStack::CreateIOBuffer<T>
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"         // SimpleDataStreamProducer (Begin)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventOutOverlapPair.h"    // OutOverlapPair (promoted ids)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"          // TriangleCacheInterface
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h" // CollisionGenerator (+ the collide-stream family)
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"                           // Box::Set + BoxOverlappingTest (the unhide tail's OBB re-test)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsSphereList.h"       // SphereList (DoRaceCarWorld's sphere pass)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsSweptSphereList.h"  // SweptSphereList (the swept pass)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"     // TriangleList (CheckAlignment/ValidateTriangles)
#include "GameSource/World/BrnEntityTypes.h"                                              // BrnWorld::E_ENTITYTYPE_* (the owner ids EntityId::Set takes)
#include "GameSource/Physics/BrnContactGenerationList.h"                                  // ContactGenList
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"                  // DeformationManager (Add*Pair, FindModelIndexByEntityID, GetDeformableObject)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h" // DeformableObject (GetVehiclePhysics)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"              // VehiclePhysics (IsFrozen through the ExternallySimulatedBody base)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"     // SimpleVehiclePhysics (DoCarCar's GetVehiclePhysics receiver)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"              // RaceCarPhysics
#include "rw/math/vpu/vector3_operation.h"                                                // Magnitude / operator- (DoCarCar's relative-speed padding)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"                 // Start/StopMonitor (DoRaceCarWorldContactValidation's own monitor)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"  // CollisionResultList / PrimitiveTestResult (the harvest)
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"              // PotentialContactInterface::AddEvent(u32, ...) + the queue accessors
#include "SDKs/EATech/eajobs/job.h"                                                       // EA::Jobs::Job::WaitOn (EndVehicleContactGeneration)

#define CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManagerContactGeneration.cpp"
namespace BrnPhysics
{
namespace Vehicle
{
    const s32 liMaxNumPrimPairTests = 300;   // DWARF BrnVehicleManagerContactGeneration.cpp:46

    namespace
    {
        inline CgsSceneManager::EntityId MakeEntityId(u32 luValue)
        {
            CgsSceneManager::EntityId lId = luValue;
            return lId;
        }
        // ---- StartPartContactGeneration's own literals (2026-08-27, detach-3 wave) ----------------
        // Its three CollidePrimitivePairList calls bake `li r5, 0x64` (100 results), `li r7, 0`
        // (tag B) and tag A 3 / 4 / 2 in that order (0x8262C280 / 0x8262C2C8 / 0x8262C310); its
        // stream factory bakes `li r4, 0x64`.
        const u16 KU16_PART_COLLIDE_MAX_RESULTS = 100;
        const u16 KU16_PART_COLLIDE_USER_TAG_B  = 0;
        const u32 KU_PART_VS_CAR_USER_TAG_A     = 3;
        const u32 KU_WHEEL_VS_CAR_USER_TAG_A    = 4;
        const u32 KU_HINGED_VS_CAR_USER_TAG_A   = 2;
        const s32 KI_PART_STREAM_MAX_COMMANDS   = 100;

        // The three AddEntry key words, `lis`-materialised whole (0x8262C290..0x8262C2A0 etc.):
        // owner 6 == RACECAR_DEFORMABLE_PART, 9 == the detached wheel, 1 == RACECAR.
        const u32 KU_ENTITY_WORD_RACECAR_DEFORMABLE_PART = 0x06000000u;
        const u32 KU_ENTITY_WORD_DETACHED_WHEEL          = 0x09000000u;
        const u32 KU_ENTITY_WORD_RACECAR                 = 0x01000000u;
    }

    // The unhide OBB re-test does NOT use each car's true half extents: it grows them by this
    // factor first, so a car is not made visible the instant its real hull clears its partner.
    // A SILENT-ZERO CONSTANT in the image -- the slot the body loads reads as four zero words
    // because a startup initialiser splats this value into all four lanes; the value comes from
    // that initialiser's source float, not from the slot.
    // DWARF BrnVehicleManagerContactGeneration.cpp:59 `const VecFloat KVF_BOX_SIZE_MODIFIER`: _cinit 0x82CD1694, thunk
    // 0x82C5BCA0 (lfs flt_82005448 == 1.05f, vspltw, stvx128 -> 0x82FB9C40); read by EndVehicleContactGeneration 0x8261AC38.
    const VecFloat KVF_BOX_SIZE_MODIFIER(1.05f);

    // ==========================================================================================
    // StartVehicleContactGeneration @ 0x8262AEE8   (PS3 DecFIGS 0x78A754 -- signature authority)
    //
    // Kick this frame's vehicle contact generation:
    //   1) Prepare the five primitive-pair builders (wheel, part, hinged, traffic-simple-traffic,
    //      racecar-simple-traffic -- the console's call order) with capacity 600 out of the
    //      per-frame linear allocator.
    //   2) Create the ContactGenList + CollisionGenerator IO buffers ("Contact Gen List" /
    //      "Contact Generator"), Construct the list (the console CreateIOBuffer runs
    //      T::Construct; the PC template placement-news only -- the InputBuffer precedent),
    //      Prepare the generator on its embedded 2 MB arena, clear mOverlappingRaceCars +
    //      miFirstPartContactGenEntry + miNumTrafficSphereWorldTests, and create the
    //      sphere-sphere collide stream.
    //   3) Walk the scene's overlap pairs:
    //        * car-vs-car pairs: rewrite traffic ids global->physical (unmapped == skip), skip
    //          same-articulated-train traffic pairs (both joints unbroken + same joint index),
    //          canonicalise the pair so the race car is side A (queue index 7/8/13 == exactly
    //          the custom-queue index the bridge drains), for racecar-racecar pairs mark the
    //          symmetric mOverlappingRaceCars bits and skip type-2/type-2 or hidden cars, then
    //          DoCarCarContactGeneration + AddHingedBodyPartPairs;
    //        * part-vs-car / wheel-vs-car pairs: overflow-gate the builder, rewrite the car's
    //          traffic id, then AddRaceCarBodyPartPair / AddRaceCarWheelPair with the OTHER
    //          side's full volume-instance id.
    //   4) Collide the two simple-traffic pair lists that have tests (queue-marker AddEntry
    //      pairs (TRAFFIC,TRAFFIC) / (RACECAR,TRAFFIC)), create the two triangle-cache collide
    //      streams, then run the per-race-car (skip frozen) and per-traffic world contact
    //      generation over the used-car bitsets.
    //   5) Begin the three stream producers and kick the three collide jobs (the job handles
    //      land in the mp*StreamJob members).
    // ==========================================================================================
    void VehicleManager::StartVehicleContactGeneration(
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCache,
        const CgsModule::EventQueue<CgsSceneManager::SceneManagerIO::OutOverlapPair, 128>* lpOverlapPairs,
        f32 lfTimeStep,
        BrnPhysics::Deformation::DeformationManager* lpDefMan,
        CgsModule::IOBufferStack* lpInputStack,
        CgsMemory::LinearMalloc* lpMalloc,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* /*lpPotentialContactsInterface*/ )
    {
        typedef CgsSceneManager::SceneManagerIO::OutOverlapPair OutOverlapPair;

        // ---- (1) the five pair-list builders, console call order --------------------------------
        mDetachedWheelPrimPairBuilder.Prepare(lpMalloc, 600);      // :71, +172488
        mDetachedPartPrimPairBuilder.Prepare(lpMalloc, 600);       // :72, +172476
        mHingedPartVsVehiclePairBuilder.Prepare(lpMalloc, 600);    // :73, +172500
        mTrafficSimpleTrafficPrimPairBuilder.Prepare(lpMalloc, 600); // :75, +172552
        mRaceCarSimpleTrafficPrimPairBuilder.Prepare(lpMalloc, 600); // :76, +172564

        // ---- (2) the two IO buffers + the generator arena + the cleared state -------------------
        lpInputStack->CreateIOBuffer(&mpContactGenList, "Contact Gen List");                 // :78
        CGS_ASSERT_AT(mpContactGenList != 0, "mpContactGenList", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 79);                            // :79
        // CreateIOBuffer already ran it; ARTIST runs it again here (0x8262AFFC..0x8262B030 stw 0, 0xC08 / stb 1, 0).
        mpContactGenList->Construct();                                                          // :80
        miFirstPartContactGenEntry = 0;                                                         // :81, +172516

        lpInputStack->CreateIOBuffer(&mpContactGenerator, "Contact Generator");              // :84
        mpContactGenerator->Prepare();                                                          // :86

        mOverlappingRaceCars.Construct();                                                       // :89, +172544
        mOverlappingRaceCars.UnSetAll();                                                        // a second store (0x8262B06C)
        miNumTrafficSphereWorldTests = 0;                                                       // :93, +172580

        mpSphereSphereStreamProducer =                                                          // :96, +172520
            mpContactGenerator->CreateCollideSphereListWithSphereListStream(100);

        // ---- (3) the overlap-pair walk ----------------------------------------------------------
        for (s32 liPairLoop = 0; liPairLoop < lpOverlapPairs->GetLength(); ++liPairLoop)        // :101
        {
            const OutOverlapPair& lPair = lpOverlapPairs->GetEvent(liPairLoop);                 // :103

            if ((lPair.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR           // :105
                 || lPair.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
                && (lPair.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR
                    || lPair.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE))
            {
                // ---- car vs car: the ORIGINAL (global) ids ride to DoCarCarContactGeneration beside the physics ids.
                CgsSceneManager::VolumeInstanceId lVolumeInstanceIDA = lPair.muVolumeInstanceIdA;         // :110
                CgsSceneManager::VolumeInstanceId lVolumeInstanceIDB = lPair.muVolumeInstanceIdB;         // :111
                CgsSceneManager::EntityId lCarAPhysicsId = lPair.muVolumeInstanceIdA.GetEntityId();       // :112
                CgsSceneManager::EntityId lCarBPhysicsId = lPair.muVolumeInstanceIdB.GetEntityId();       // :113
                u16 luQueueId = 7;                                                                        // :116

                if (lCarAPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)                  // :119
                {
                    if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lCarAPhysicsId, &lCarAPhysicsId))
                    {
                        continue;
                    }
                    luQueueId = 0;
                }

                if (lCarBPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)                  // :131
                {
                    if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lCarBPhysicsId, &lCarBPhysicsId))
                    {
                        continue;
                    }

                    // Both traffic: skip a pair on the same unbroken articulated train (cab + trailer).
                    if (lCarAPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)              // :139
                    {
                        u16 lu16TrafficIndexA = lCarAPhysicsId.GetEntityIndex();                          // :141
                        u16 lu16TrafficIndexB = lCarBPhysicsId.GetEntityIndex();                          // :142
                        const PhysicalTrafficVehicle* lpTrafficA =
                            mPhysicalTrafficManager.GetTrafficVehicle(lu16TrafficIndexA);                 // :145
                        const PhysicalTrafficVehicle* lpTrafficB =
                            mPhysicalTrafficManager.GetTrafficVehicle(lu16TrafficIndexB);                 // :146
                        if (lpTrafficA->HasNonBrokenJoint() && lpTrafficB->HasNonBrokenJoint()
                            && lpTrafficA->GetArticulatedJointIndex() == lpTrafficB->GetArticulatedJointIndex())
                        {
                            continue;
                        }
                    }
                    luQueueId = 13;   // traffic-traffic -> custom queue [13]
                }

                // Canonicalise: the race car is side A.
                if (lCarBPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)                          // :161
                {
                    CgsSceneManager::EntityId lTempId = lCarAPhysicsId;
                    lCarAPhysicsId = lCarBPhysicsId;
                    lCarBPhysicsId = lTempId;
                    lVolumeInstanceIDA = lPair.muVolumeInstanceIdB;
                    lVolumeInstanceIDB = lPair.muVolumeInstanceIdA;
                }

                CGS_ASSERT_AT(!(lCarAPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE &&
                                lCarBPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR),
                           "!( lCarAPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && "
                           "lCarBPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR )", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 174);     // :174

                if (lCarAPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR &&                        // :177
                    lCarBPhysicsId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
                {
                    luQueueId = 8;    // racecar-traffic -> custom queue [8]
                }

                // Two race cars: mark the symmetric overlap bits, then skip type-2/type-2 and hidden cars.
                if (lPair.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR &&     // :184
                    lPair.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
                {
                    EActiveRaceCarIndex leRaceCarA =
                        static_cast<EActiveRaceCarIndex>(lPair.muVolumeInstanceIdA.GetEntityIDEntityIndex());   // :188
                    EActiveRaceCarIndex leRaceCarB =
                        static_cast<EActiveRaceCarIndex>(lPair.muVolumeInstanceIdB.GetEntityIDEntityIndex());   // :189

                    mOverlappingRaceCars.SetBit(leRaceCarA * 8 + leRaceCarB);                             // :192
                    mOverlappingRaceCars.SetBit(lPair.muVolumeInstanceIdB.GetEntityIDEntityIndex() * 8    // :193
                                                + lPair.muVolumeInstanceIdA.GetEntityIDEntityIndex());

                    if (maeRaceCarTypes[lPair.muVolumeInstanceIdA.GetEntityIDEntityIndex()] == 2          // :195
                        && maeRaceCarTypes[lPair.muVolumeInstanceIdB.GetEntityIDEntityIndex()] == 2)
                    {
                        continue;
                    }
                    if (IsRaceCarHidden(leRaceCarA) || IsRaceCarHidden(leRaceCarB))
                    {
                        continue;
                    }
                }

                DoCarCarContactGeneration(lVolumeInstanceIDA.GetEntityId(), lVolumeInstanceIDB.GetEntityId(),   // :217
                                          lCarAPhysicsId, lCarBPhysicsId,
                                          lpDefMan,
                                          mpContactGenList,
                                          mpContactGenerator,
                                          mpSphereSphereStreamProducer,
                                          luQueueId,
                                          lfTimeStep);
                lpDefMan->AddHingedBodyPartPairs(lCarAPhysicsId, lCarBPhysicsId,              // :219
                                                             &mHingedPartVsVehiclePairBuilder);
            }
            else
            {
                // ---- deformation part / detached wheel vs car -----------------------------------
                bool lbAIsPart = lPair.muVolumeInstanceIdA.GetEntityIDOwner() == 6u                       // :224
                    || lPair.muVolumeInstanceIdA.GetEntityIDOwner() == 7u;
                bool lbBIsPart = lPair.muVolumeInstanceIdB.GetEntityIDOwner() == 6u                       // :227
                    || lPair.muVolumeInstanceIdB.GetEntityIDOwner() == 7u;
                bool lbAIsCar = lPair.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR   // :230
                    || lPair.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE;
                bool lbBIsCar = lPair.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR   // :233
                    || lPair.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE;
                bool lbAIsWheel = lPair.muVolumeInstanceIdA.GetEntityIDOwner() == 9u                      // :236
                    || lPair.muVolumeInstanceIdA.GetEntityIDOwner() == 10u;
                bool lbBIsWheel = lPair.muVolumeInstanceIdB.GetEntityIDOwner() == 9u                      // :239
                    || lPair.muVolumeInstanceIdB.GetEntityIDOwner() == 10u;

                if ((lbAIsPart && lbBIsCar) || (lbBIsPart && lbAIsCar))                                   // :242
                {
                    if (mDetachedPartPrimPairBuilder.GetNumTests() < liMaxNumPrimPairTests)               // :245
                    {
                        // The car side's id goes in as its physics id (an unmapped traffic car is skipped), the
                        // part side as its full volume-instance id.
                        if (lbAIsCar)                                                                     // :247
                        {
                            CgsSceneManager::EntityId lPhysicsCarId = lPair.muVolumeInstanceIdA.GetEntityId();   // :249
                            if (lPhysicsCarId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)       // :250
                            {
                                if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lPhysicsCarId, &lPhysicsCarId))
                                {
                                    continue;
                                }
                            }
                            lpDefMan->AddRaceCarBodyPartPair(lPhysicsCarId, lPair.muVolumeInstanceIdB,   // :260
                                                                         &mDetachedPartPrimPairBuilder);
                        }
                        else
                        {
                            CgsSceneManager::EntityId lPhysicsCarId = lPair.muVolumeInstanceIdB.GetEntityId();   // :264
                            if (lPhysicsCarId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)       // :265
                            {
                                if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lPhysicsCarId, &lPhysicsCarId))
                                {
                                    continue;
                                }
                            }
                            lpDefMan->AddRaceCarBodyPartPair(lPhysicsCarId, lPair.muVolumeInstanceIdA,   // :276
                                                                         &mDetachedPartPrimPairBuilder);
                        }
                    }
                    else
                    {
                        CGS_FAIL_AT("Too many part Vs. Car contact tests\n", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 281);                  // :281
                    }
                }
                else if ((lbAIsWheel && lbBIsCar) || (lbBIsWheel && lbAIsCar))                            // :286
                {
                    if (mDetachedWheelPrimPairBuilder.GetNumTests() < liMaxNumPrimPairTests)              // :289
                    {
                        if (lbAIsCar)                                                                     // :291
                        {
                            CgsSceneManager::EntityId lPhysicsCarId = lPair.muVolumeInstanceIdA.GetEntityId();   // :293
                            if (lPhysicsCarId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)       // :294
                            {
                                if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lPhysicsCarId, &lPhysicsCarId))
                                {
                                    continue;
                                }
                            }
                            lpDefMan->AddRaceCarWheelPair(lPhysicsCarId, lPair.muVolumeInstanceIdB,   // :304
                                                                      &mDetachedWheelPrimPairBuilder);
                        }
                        else
                        {
                            CgsSceneManager::EntityId lPhysicsCarId = lPair.muVolumeInstanceIdB.GetEntityId();   // :308
                            if (lPhysicsCarId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)       // :309
                            {
                                if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lPhysicsCarId, &lPhysicsCarId))
                                {
                                    continue;
                                }
                            }
                            lpDefMan->AddRaceCarWheelPair(lPhysicsCarId, lPair.muVolumeInstanceIdA,   // :320
                                                                      &mDetachedWheelPrimPairBuilder);
                        }
                    }
                    else
                    {
                        CGS_FAIL_AT("Too many wheel Vs. Car contact tests\n", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 325);                 // :325
                    }
                }
            }
        }

        // ---- (4) the two simple-traffic pair lists + the triangle-cache streams -----------------
        if (mTrafficSimpleTrafficPrimPairBuilder.GetNumTests() != 0)                            // :336, +172558
        {
            mpContactGenerator->CollidePrimitivePairList(&mTrafficSimpleTrafficPrimPairBuilder, // :342
                                                         200, 11,
                                                         0);
            CgsSceneManager::EntityId lTrafficFakeId;                                           // :345
            lTrafficFakeId.Set(BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, 0, 0);
            mpContactGenList->AddEntry(lTrafficFakeId, lTrafficFakeId, 0, 0);                   // :352
        }
        if (mRaceCarSimpleTrafficPrimPairBuilder.GetNumTests() != 0)                            // :356, +172570
        {
            mpContactGenerator->CollidePrimitivePairList(&mRaceCarSimpleTrafficPrimPairBuilder, // :362
                                                         200, 11,
                                                         0);
            CgsSceneManager::EntityId lRaceCarFakeId;                                           // :365
            CgsSceneManager::EntityId lTrafficFakeId;                                           // :366
            lRaceCarFakeId.Set(BrnWorld::E_ENTITYTYPE_RACECAR, 0, 0);
            lTrafficFakeId.Set(BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, 0, 0);
            mpContactGenList->AddEntry(lRaceCarFakeId, lTrafficFakeId, 0, 0);                   // :375
        }

        mpSphereTriangleStreamProducer =                                                        // :382, +172524
            mpContactGenerator->CreateCollideSphereListWithTriangleListStream(100);
        mpSweptSphereTriangleStreamProducer =                                                   // :383, +172528
            mpContactGenerator->CreateCollideSweptSphereListWithTriangleListStream(100);

        // ---- the per-race-car world pass (skip frozen cars) -------------------------------------
        for (s32 liRaceCar = mUsedRaceCars.GetFirstNonZeroBit();                                // :385
             liRaceCar >= 0;
             liRaceCar = mUsedRaceCars.GetNextNonZeroBit(liRaceCar))
        {
            CgsSceneManager::EntityId lCarId;                                                   // :390
            lCarId.Set(BrnWorld::E_ENTITYTYPE_RACECAR, liRaceCar, 0);                           // :391
            if (!lpDefMan->IsFrozen(lCarId))                                        // :394
            {
                DoRaceCarWorldContactGeneration(liRaceCar, lpDefMan, lpTriCache,
                                                mpContactGenList, mpContactGenerator,
                                                mpSphereTriangleStreamProducer,
                                                mpSweptSphereTriangleStreamProducer,
                                                5u);   // the baked queue selector (`li 5` stack arg)
            }
        }

        // ---- the per-traffic world pass ---------------------------------------------------------
        const PhysicalTrafficManager::TotalPhysicalTrafficBitArray* lpUsedTrafficVehicles =     // :409
            mPhysicalTrafficManager.GetUsedTrafficVehiclesArray();
        for (s32 liTrafficCar = lpUsedTrafficVehicles->GetFirstNonZeroBit();                    // :412
             liTrafficCar >= 0;
             liTrafficCar = lpUsedTrafficVehicles->GetNextNonZeroBit(liTrafficCar))
        {
            DoTrafficCarWorldContactGeneration(liTrafficCar, lpDefMan, lpTriCache,   // :424
                                               mpContactGenList, mpContactGenerator,
                                               mpSphereTriangleStreamProducer,
                                               9u,   // the baked queue selector (`li 9`) == the bridge's traffic-world queue
                                               lpMalloc);
        }

        // ---- (5) begin the three producers, kick the three collide jobs -------------------------
        mpSphereTriangleStreamProducer->Begin();                                                // :427
        mpSweptSphereTriangleStreamProducer->Begin();                                           // :428
        mpSphereSphereStreamProducer->Begin();                                                  // :429

        mpSphereTriangleStreamJob =                                                             // :436, +172536
            mpContactGenerator->RunCollideSphereListWithTriangleListStream(mpSphereTriangleStreamProducer, 0);
        mpSweptSphereTriangleStreamJob =                                                        // :437, +172540
            mpContactGenerator->RunCollideSweptSphereListWithTriangleListStream(mpSweptSphereTriangleStreamProducer, 0);
        mpSphereSphereStreamJob =                                                               // :438, +172532
            mpContactGenerator->RunCollideSphereListWithSphereListStream(mpSphereSphereStreamProducer);
    }

    // ==============================================================================================
    // DoCarCarContactGeneration @0x8261BB38 (251).
    // PS3 DecFIGS 0x75C0C8 (its mangle is the signature authority; the DWARF also names every
    // local this body uses: lpSpheresA/B, liNumSpheresA/B, lfPadding, lVelocityCarA/B,
    // lbAIsSimpleTraffic/lbBIsSimpleTraffic, lpSimplePhysicsA/B).
    //
    // ONE overlapping car pair per call, per frame, already canonicalised by the driver so a race
    // car is side A. Two arms, chosen by whether EITHER car is a SIMPLE traffic vehicle:
    //   * NEITHER simple (race-car-vs-race-car, and race-car-vs-full-traffic) — post ONE
    //     sphere-list-vs-sphere-list command into this frame's sphere-sphere collide stream from
    //     both cars' deformation spheres MINUS THE LAST FOUR, then mark the pair in the
    //     contact-gen list so the harvest (AddContactResultsToQueue) knows an entry exists for it.
    //   * EITHER simple — box-vs-box into one of the two simple-traffic pair builders, which
    //     StartVehicleContactGeneration collides at the end of its overlap walk. Real, but
    //     UNREACHABLE by construction: the create path never allocates a SIMPLE slot.
    //
    // ARGUMENT ORDER IS THE CONSOLE'S, AND THE SLOTS LOOK WRONG AT A GLANCE (gotcha 3).
    // The X360 reads the stream producer as `lwz r10, arg_54` and the queue id as
    // `lhz r8, arg_5E` — a 10-byte gap that reads like a skipped parameter. It is not: the
    // Xbox 360 parameter save area uses 8-BYTE doubleword slots with the value RIGHT-JUSTIFIED
    // (big-endian), so a 4-byte producer sits at slot+4 (0x50+4 == 0x54) and a 2-byte queue id at
    // slot+6 (0x58+6 == 0x5E) — CONSECUTIVE slots, u16 BEFORE the f32, exactly as the DWARF
    // declares and as this header already had it. Calibrated twice before trusting it:
    // DoRaceCarWorldContactGeneration's 8th argument is `lwz arg_54` (same slot 0x50), and this
    // body's own caller spills its 4th register parameter to `arg_34` == slot 0x30 + 4. Read as
    // 4-byte slots instead, the u16 would have to be the 10th parameter and the f32 the 9th —
    // the same reading that produces a silently swapped pair. lfTimeStep is the 10th parameter,
    // rides f1, and its reserved slot (0x60) is never written by the caller.
    //
    // The asm, top to bottom (every callee REAL except the one named in the gated arm):
    //   0x8261BB88  assert !(A is TRAFFIC && B is RACECAR)                            (:794)
    //   0x8261BBC0  lbAIsSimpleTraffic = A is traffic && IsTrafficVehicleSimple(A)    (@0x825B4A98)
    //   0x8261BBF0  lbBIsSimpleTraffic = B is traffic && IsTrafficVehicleSimple(B)
    //   0x8261BC20  GetVehiclePhysics(A) / GetVehiclePhysics(B)                       (@0x825B4F50)
    //   0x8261BC34  BOTH frozen (+0x70 == mbFrozen) -> nothing to generate, return
    //   0x8261BC68  GetSpheresForCar x2 into the two zero-seeded out slots (@0x825C2260),
    //               assert lpSpheresA (:877) / lpSpheresB (:878) — the getter returns -1
    //               gracefully WITHOUT writing the slot, so these are the caller's null tests
    //   0x8261BD08  padding = Magnitude(velB - velA) * lfTimeStep, floored at 0.5f by an `fsel`
    //   0x8261BDAC  AddSphereListWithSphereListToStream(A, B, 200, padding, queueId, 0, stream)
    //   0x8261BDC4  ContactGenList::AddEntry(lCarIdA, lCarIdB, 1, 1)                  (@0x825B59B0)
    //   0x8261BDD4  the SIMPLE arm: GetSimpleVehicleBox x2, the self-overlap assert (:857), then
    //               AddPrimitivePair(boxA, boxB, 0.5f, indexA, indexB) into the builder the
    //               owner byte selects (+172564 race-car-vs-simple, +172552 traffic-vs-simple)
    //
    // WHAT THIS CHANGES AT RUNTIME, PLAINLY: the sphere-sphere collide stream carried ZERO
    // commands for the whole campaign because this producer was a gate. It now carries one per
    // overlapping car pair per frame, so RunCollideSphereListWithSphereListStream stops
    // early-returning null and the type-8 worker actually runs. Nothing else in the chain moved.
    // ==============================================================================================
    void VehicleManager::DoCarCarContactGeneration(
        CgsSceneManager::EntityId lCarIdA, CgsSceneManager::EntityId lCarIdB,
        CgsSceneManager::EntityId lCarPhysicsIdA, CgsSceneManager::EntityId lCarPhysicsIdB,
        BrnPhysics::Deformation::DeformationManager* lpDefMan,
        BrnPhysics::ContactGenList* lpContactGenList,
        CgsSceneManager::CgsCollision::CollisionGenerator* lpContactGenerator,
        CgsMemory::SimpleDataStreamProducer* lpSphereSphereStream,
        u16 lu16QueueID, f32 lfTimeStep)
    {
        typedef CgsSceneManager::CgsCollision::SphereList SphereList;

        // DWARF's locals (:778..:789). Both sphere pointers are cleared before the first test (0x8261BB64 /
        // 0x8261BB6C `stw 0`): GetSpheresForCar may leave them unwritten.
        const CgsGeometric::Sphere* lpSpheresA = 0;
        const CgsGeometric::Sphere* lpSpheresB = 0;
        s32 liNumSpheresA;
        s32 liNumSpheresB;
        CgsSceneManager::EntityId lCarId;
        f32 lfPadding;
        Vector3 lVelocityCarA;
        Vector3 lVelocityCarB;

        // The driver canonicalises every pair so a race car is side A (0x8261BB88).
        CGS_ASSERT_AT(!(lCarPhysicsIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE &&
                        lCarPhysicsIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR),
                   "!( lCarPhysicsIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && "
                   "lCarPhysicsIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR )", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 794);          // :794

        // A SIMPLE traffic vehicle carries no deformation spheres -- it collides as one oriented box.
        bool lbAIsSimpleTraffic = lCarPhysicsIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE                                       // :798
            && mPhysicalTrafficManager.IsTrafficVehicleSimple(lCarPhysicsIdA);
        bool lbBIsSimpleTraffic = lCarPhysicsIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE                                       // :801
            && mPhysicalTrafficManager.IsTrafficVehicleSimple(lCarPhysicsIdB);

        // GetVehiclePhysics returns the shared SimpleVehiclePhysics base of both branch types; the in-tree accessor
        // still returns void* (see BrnVehicleManager.h), so the cast is the caller's.
        SimpleVehiclePhysics* lpSimplePhysicsA = static_cast<SimpleVehiclePhysics*>(GetVehiclePhysi(lCarPhysicsIdA));
        SimpleVehiclePhysics* lpSimplePhysicsB = static_cast<SimpleVehiclePhysics*>(GetVehiclePhysi(lCarPhysicsIdB));

        // Two frozen bodies cannot generate a contact worth solving (0x8261BC34).
        if (!lpSimplePhysicsA->IsFrozen() || !lpSimplePhysicsB->IsFrozen())                  // :824
        {
            if (!lbAIsSimpleTraffic && !lbBIsSimpleTraffic)                                   // :830
            {
                // ---- the SPHERE-SPHERE arm (0x8261BC68..0x8261BDC4) -----------------------------
                liNumSpheresA = lpDefMan->GetSpheresForCar(lCarPhysicsIdA, &lpSpheresA);
                liNumSpheresB = lpDefMan->GetSpheresForCar(lCarPhysicsIdB, &lpSpheresB);
                CGS_ASSERT_AT(lpSpheresA != 0, "lpSpheresA", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 877);
                CGS_ASSERT_AT(lpSpheresB != 0, "lpSpheresB", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 878);

                SphereList lSphereListA;                                                      // :880
                lSphereListA.mpSpheres    = const_cast<CgsGeometric::Sphere*>(lpSpheresA);
                lSphereListA.miNumSpheres = liNumSpheresA - 4;

                SphereList lSphereListB;                                                      // :884
                lSphereListB.mpSpheres    = const_cast<CgsGeometric::Sphere*>(lpSpheresB);
                lSphereListB.miNumSpheres = liNumSpheresB - 4;

                // The contact padding is how far the two cars close on each other this step, floored at 0.5f
                // (0x8261BDA4 fsubs / 0x8261BDA8 fsel: the Max of the two).
                lVelocityCarA = lpSimplePhysicsA->GetLinearVelocity();   // lvx [A+0x50]
                lVelocityCarB = lpSimplePhysicsB->GetLinearVelocity();   // lvx [B+0x50]
                lfPadding = rw::math::vpu::Magnitude(lVelocityCarB - lVelocityCarA) * lfTimeStep;

                lpContactGenerator->AddSphereListWithSphereListToStream(                      // :904
                    &lSphereListA, &lSphereListB,
                    200,        // li r6, 0xC8
                    rw::math::vpu::Max(0.5f /* 0x82001DA0 */, lfPadding),
                    lu16QueueID,                     // lhz r8, arg_5E -- the driver's 7 / 8 / 13
                    0,          // li r9, 0
                    lpSphereSphereStream);           // lwz r10, arg_54

                // The pair's marker entry, carrying the ORIGINAL (global) ids -- entry i belongs to result list i,
                // which is the lockstep AddContactResultsToQueue walks.
                lpContactGenList->AddEntry(lCarIdA, lCarIdB,
                                           1, 1);
            }
            else
            {
                // ---- the SIMPLE-TRAFFIC arm (0x8261BDD4..0x8261BF14): box against box ------------
                CgsGeometric::Box lSimpleBoxA;                                                // :832
                CgsGeometric::Box lSimpleBoxB;                                                // :833
                lpSimplePhysicsA->GetSimpleVehicleBox(lSimpleBoxA);
                lpSimplePhysicsB->GetSimpleVehicleBox(lSimpleBoxB);

                if (lCarPhysicsIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)               // :842
                {
                    mRaceCarSimpleTrafficPrimPairBuilder.AddPrimitivePair(&lSimpleBoxA, &lSimpleBoxB,
                                                                          0.5f /* 0x82001DA0 */,
                                                                          lCarPhysicsIdA.GetEntityIndex(),
                                                                          lCarPhysicsIdB.GetEntityIndex());
                }
                else
                {
                    u16 lu16TrafficAIndex = lCarPhysicsIdA.GetEntityIndex();                  // :854
                    u16 lu16TrafficBIndex = lCarPhysicsIdB.GetEntityIndex();                  // :855
                    // Strings 0x8209A03C, 0x82094348, 0x8209433C, 0x82094358, 0x82001CC4; the ids print in hex.
                    CGS_ASSERT_STREAM_AT(lu16TrafficAIndex != lu16TrafficBIndex,
                               "Traffic vehicle overlapped with itself: A) ID "
                               << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lCarIdA)
                               << ", index " << lu16TrafficAIndex
                               << ", physics ID " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lCarPhysicsIdA)
                               << ", B) ID " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lCarIdB)
                               << ", index " << lu16TrafficBIndex
                               << ", physics ID " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lCarPhysicsIdB)
                               << "\n",
                               CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 857);
                    mTrafficSimpleTrafficPrimPairBuilder.AddPrimitivePair(&lSimpleBoxA, &lSimpleBoxB,
                                                                          0.5f /* 0x82001DA0 */,
                                                                          lu16TrafficAIndex, lu16TrafficBIndex);
                }
            }
        }
    }

    // ==============================================================================================
    // DoRaceCarWorldContactGeneration @0x825EB140 (131).
    //
    // One live unfrozen race car per call, per frame: take the car's window into the triangle
    // cache, take its deformation spheres from the live model table, and post ONE
    // sphere-list-vs-triangle-list command into this frame's collide stream — swept (continuous)
    // spheres when the car is fast enough (IsUsingSweptSpheres), in-place spheres otherwise. Then
    // mark the car in the contact-gen list so EndVehicleContactGeneration's harvest knows a world
    // entry exists for it.
    //
    // The asm, top to bottom:
    //   0x825EB168  index < 0x4000 tripwire            (the inlined EntityId build, CgsEntityId.h:116)
    //   0x825EB190  interface GetCache (inlined: assert "mpTriangleCacheManager != NULL" + forward)
    //   0x825EB1DC  GetNumCachedTriangleBatches
    //   0x825EB1F0  assert lpCachedTriangles           (:943 — the cache MUST hold this car;
    //                                                   PrepareTriangleCache registered it at create)
    //   0x825EB218  IsUsingSweptSpheres(entityId)
    //   0x825EB234  out-slot zero-initialised, THEN GetSpheresForCar / GetSweptSpheresForCar —
    //               the plain getter returns -1 gracefully WITHOUT writing the slot, so the
    //               assert "lpSpheres" (:952 / :979) is the caller's own null test on the slot.
    //   0x825EB280  TriangleList::CheckAlignment + ValidateTriangles over the {cache, batches} pair
    //   0x825EB2B0  AddSphereListWithTriangleListToStream(spheres, tris, 200, 2.0f, queueIdx, 1,
    //               sphere stream)      — or the swept twin with 0.5f into the swept stream
    //   0x825EB344  ContactGenList::AddEntry(EntityId{0}, EntityId{car}, 0, 1)  (@0x825B59B0 —
    //               the WORLD marker entry: side A owner 0 == E_ENTITYTYPE_WORLD)
    //
    // WHAT THIS CHANGES AT RUNTIME, STATED PLAINLY: commands now FLOW — one per live car per
    // frame — and the Run* dispatcher drains them into ContactGeneratorJob::Execute, where case 6
    // (ExecuteSphereListWithTriangleListStream @0x829235C8) is a LOUD NAMED GATE: the sphere-vs-
    // Triangle4 contact kernel (IntersectTriangle4Sphere_HackyBurnoutVersion @0x829238E8-family)
    // is the next leg. Contacts are NOT generated yet, and nothing pretends they are — the gate
    // line in the log is the honest witness that the plumbing carried a real command.
    // ==============================================================================================
    void VehicleManager::DoRaceCarWorldContactGeneration(
        s32 liRaceCarIndex, BrnPhysics::Deformation::DeformationManager* lpDefMan,
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCache,
        BrnPhysics::ContactGenList* lpContactGenList,
        CgsSceneManager::CgsCollision::CollisionGenerator* lpContactGenerator,
        CgsMemory::SimpleDataStreamProducer* lpSphereTriangleStream,
        CgsMemory::SimpleDataStreamProducer* lpSweptSphereTriangleStream,
        u32 luResultListTag)
    {
        typedef CgsSceneManager::CgsCollision::TriangleList    TriangleList;
        typedef CgsSceneManager::CgsCollision::SphereList      SphereList;
        typedef CgsSceneManager::CgsCollision::SweptSphereList SweptSphereList;

        // DWARF's locals, in source order (BrnVehicleManagerContactGeneration.cpp:934..1000).
        s32 liNumSpheres;                                                                    // :934
        CgsSceneManager::EntityId lCarId;                                                    // :935
        // EntityId::Set's own index tripwire (CgsEntityId.h:116, 0x825EB168).
        lCarId.Set(BrnWorld::E_ENTITYTYPE_RACECAR, liRaceCarIndex, 0);

        // The car's window into the shared triangle cache (the interface's GetCache is DWARF's
        // GetCachedTriangles; it inlines the "mpTriangleCacheManager != NULL" tripwire the asm carries at 0x825EB1A4).
        const CgsGeometric::Triangle4* lpCachedTriangles = lpTriCache->GetCache(liRaceCarIndex);   // :940
        s32 liNumCached4TriangleStructs = lpTriCache->GetNumCachedTriangleBatches(liRaceCarIndex); // :941
        CGS_ASSERT_AT(lpCachedTriangles != 0, "lpCachedTriangles", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 943);              // :943

        if (!lpDefMan->IsUsingSweptSpheres(lCarId))
        {
            // ---- the in-place sphere pass (0x825EB23C..0x825EB2B0) --------------------------
            const CgsGeometric::Sphere* lpSpheres = 0;    // 0x825EB234 stw 0 (the callee may not write it)
            liNumSpheres = lpDefMan->GetSpheresForCar(lCarId, &lpSpheres);
            CGS_ASSERT_AT(lpSpheres != 0, "lpSpheres", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 952);                          // :952

            SphereList lSphereList;
            lSphereList.mpSpheres    = const_cast<CgsGeometric::Sphere*>(lpSpheres);
            lSphereList.miNumSpheres = liNumSpheres;

            TriangleList lTriList;
            lTriList.SetTriangleBuffer(lpCachedTriangles, liNumCached4TriangleStructs);          // DWARF CgsTriangleList.h:78
            lTriList.CheckAlignment();
            lTriList.ValidateTriangles();

            lpContactGenerator->AddSphereListWithTriangleListToStream(
                &lSphereList, &lTriList,
                200,                    // li r6, 0xC8
                2.0f /* 0x82001D9C */,          // lfs f1, flt_82001D9C (2.0f)
                luResultListTag,                             // lwz r8, arg_54 (the baked `li 5`)
                1,                                           // li r9, 1
                lpSphereTriangleStream);                     // mr r10, r24
        }
        else
        {
            // ---- the swept (continuous) pass (0x825EB2B8..0x825EB32C) -----------------------
            const CgsGeometric::SweptSphere* lpSpheres = 0;
            liNumSpheres = lpDefMan->GetSweptSpheresForCar(lCarId, &lpSpheres);
            CGS_ASSERT_AT(lpSpheres != 0, "lpSpheres", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 979);                     // :979

            SweptSphereList lSphereList;
            // DWARF CgsSweptSphereList.h:48 types the member `SweptSphere* mpaSweptSpheres` (non-const) while this
            // function's lpSpheres (:974) is `const SweptSphere*`.
            lSphereList.mpaSweptSpheres = const_cast<CgsGeometric::SweptSphere*>(lpSpheres);
            lSphereList.miNumSpheres    = liNumSpheres;

            TriangleList lTriList;
            lTriList.SetTriangleBuffer(lpCachedTriangles, liNumCached4TriangleStructs);
            lTriList.CheckAlignment();
            lTriList.ValidateTriangles();

            lpContactGenerator->AddSweptSphereListWithTriangleListToStream(
                &lSphereList, &lTriList,
                200,
                0.5f /* 0x82001DA0 */,    // lfs f1, flt_82001DA0 (0.5f)
                luResultListTag,
                1,
                lpSweptSphereTriangleStream);                // mr r10, r23
        }

        // 0x825EB330..0x825EB344: the world marker entry -- side A owner 0 (E_ENTITYTYPE_WORLD),
        // side B this car, flags (0, 1).
        CgsSceneManager::EntityId lWorldId;                                                  // :1000
        lWorldId.Set(BrnWorld::E_ENTITYTYPE_WORLD, 0, 0);
        lpContactGenList->AddEntry(lWorldId, lCarId, 0, 1);
    }

    // ==============================================================================================
    // DoTrafficCarWorldContactGeneration @0x8261BF28 (226).
    // Body from an .ida-exports HOLE, dumped headless from a COPY of the ARTIST .i64.
    //
    // One live physical traffic car per call, per frame. THREE arms, and only the middle one needs
    // the deformation model:
    //   SIMPLE (mu8PhysicalType == 1)   -> GetSimpleVehicleBox into a 1-slot local pair builder,
    //                                      CollidePrimitiveListAgainstTriangleList (tag 10).
    //   FULL, sphere budget left        -> the deformation spheres into this frame's sphere-triangle
    //                                      collide stream (tag == the caller's queue index, 9), or,
    //                                      when the car uses swept spheres, one synchronous
    //                                      swept-sphere batch (CollideSweptSphereListWithTriangleList,
    //                                      same tag).
    //   FULL, budget exhausted (>= 21)  -> the deformed BBox into the same 1-slot builder path, and
    //                                      mbUsingBoxWithWorld is latched TRUE for this frame.
    // Then ONE ContactGenList marker entry: side A owner 0 (WORLD), side B the car's GLOBAL id
    // (not the physical one -- GetGlobalTrafficEntityId @0x8261C288), flags (0, 1).
    //
    // The asm, top to bottom:
    //   0x8261BF64  assert lpMalloc != NULL                                              (:1108)
    //   0x8261BF98  PhysicalTrafficManager::GetPhysicsEntityId(index)      (this+44768 == the mgr)
    //   0x8261BFAC  the traffic-vehicle accessor (IDA GetTrafficInterest_0 == an ICF fold)
    //   0x8261BFEC  the inlined TriangleCacheInterface::GetCache(index + 8) + its
    //               "mpTriangleCacheManager != NULL" tripwire, then GetNumCachedTriangleBatches
    //   0x8261C008  assert lpCachedTriangles                                             (:1128)
    //   0x8261C02C  read mu8PhysicalType (+0x32), CLEAR mbUsingBoxWithWorld (+0x34), then the
    //               type tripwire (BrnPhysicalTrafficVehicle.h:382) -- that store order is the asm's
    //   0x8261C060  the three arms; 0x8261C288 the marker entry
    //
    // EVERY per-frame contact generator appends EXACTLY ONE ContactGenList entry and carves EXACTLY
    // ONE CollisionResultList, and AddContactResultsToQueue walks the two in lockstep. The early
    // return below therefore returns BEFORE the marker entry, never between the two.
    // ==============================================================================================
    void VehicleManager::DoTrafficCarWorldContactGeneration(
        s32 liTrafficCarIndex, BrnPhysics::Deformation::DeformationManager* lpDefMan,
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCache,
        BrnPhysics::ContactGenList* lpContactGenList,
        CgsSceneManager::CgsCollision::CollisionGenerator* lpContactGenerator,
        CgsMemory::SimpleDataStreamProducer* lpSphereTriangleStream,
        u32 luResultListTag, CgsMemory::LinearMalloc* lpMalloc)
    {
        typedef CgsSceneManager::CgsCollision::TriangleList TriangleList;
        typedef CgsSceneManager::CgsCollision::SphereList   SphereList;
        typedef CgsSceneManager::CgsCollision::SweptSphereList SweptSphereList;
        typedef CgsSceneManager::CgsCollision::PrimitivePairListBuilder PrimitivePairListBuilder;

        CGS_ASSERT_AT(lpMalloc != 0, "lpMalloc != NULL", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1108);                            // :1108

        const f32 kfBoxTrafficPadding = 0.0f;   // :1111, flt_82001CC0
        s32 liNumSpheres;                                                                          // :1114
        CgsSceneManager::EntityId lCarId;                                                          // :1115
        PhysicalTrafficVehicle* lpTrafficVehicle;                                                  // :1116

        lCarId = mPhysicalTrafficManager.GetPhysicsEntityId(liTrafficCarIndex);
        lpTrafficVehicle = mPhysicalTrafficManager.GetTrafficVehicle(liTrafficCarIndex);

        // Traffic rides the shared triangle cache at slot 8 + index; race cars hold 0..7.
        const CgsGeometric::Triangle4* lpCachedTriangles =                                         // :1125
            lpTriCache->GetCache(liTrafficCarIndex + 8);
        s32 liNumCached4TriangleStructures =                                                       // :1126
            lpTriCache->GetNumCachedTriangleBatches(liTrafficCarIndex + 8);
        CGS_ASSERT_AT(lpCachedTriangles != 0, "lpCachedTriangles", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1128);                        // :1128

        lpTrafficVehicle->SetUsingBoxWithWorld(false);                             // stb 0x34(r29)

        if (lpTrafficVehicle->IsSimple())
        {
            // ---- the SIMPLE arm (0x8261C064..0x8261C0CC) -- no deformation model involved ------
            CgsGeometric::Box lSimpleTrafficBox;                                                   // :1137
            TriangleList lTriList;                                                                 // :1138
            PrimitivePairListBuilder lPrimPairList;                                                // :1139

            lpTrafficVehicle->GetPhysics()->GetSimpleVehicleBox(lSimpleTrafficBox);
            lPrimPairList.Prepare(lpMalloc, 1);
            lPrimPairList.AddPrimitive(&lSimpleTrafficBox, kfBoxTrafficPadding, 0);

            lTriList.SetTriangleBuffer(lpCachedTriangles, liNumCached4TriangleStructures);
            lTriList.CheckAlignment();
            lTriList.ValidateTriangles();

            lpContactGenerator->CollidePrimitiveListAgainstTriangleList(
                &lPrimPairList, &lTriList, 100,
                10, 0, true);    // li r9, 1
        }
        else if (miNumTrafficSphereWorldTests >= 21)   // cmpwi 0x15
        {
            // sphere budget spent this frame: one deformed BBox against the cache instead
            CgsGeometric::Box lDeformedBox;                                                        // :1167
            TriangleList lTriList;                                                                 // :1168
            PrimitivePairListBuilder lPrimPairList;                                                // :1169

            lpDefMan->GetDeformedBBox(lCarId, &lDeformedBox);
            lPrimPairList.Prepare(lpMalloc, 1);
            lPrimPairList.AddPrimitive(&lDeformedBox, kfBoxTrafficPadding, 0);

            lTriList.SetTriangleBuffer(lpCachedTriangles, liNumCached4TriangleStructures);
            lTriList.CheckAlignment();
            lTriList.ValidateTriangles();

            lpContactGenerator->CollidePrimitiveListAgainstTriangleList(
                &lPrimPairList, &lTriList, 100,
                10, 0, true);
            lpTrafficVehicle->SetUsingBoxWithWorld(true);                          // stb 1, 0x34(r29)
        }
        else
        {
            ++miNumTrafficSphereWorldTests;                                        // stw @0x8261C168

            if (!lpDefMan->IsUsingSweptSpheres(lCarId))
            {
                // in-place spheres -> this frame's sphere-triangle collide stream
                const CgsGeometric::Sphere* lpSpheres = 0;                                         // :1200
                liNumSpheres = lpDefMan->GetSpheresForCar(lCarId, &lpSpheres);
                CGS_ASSERT_AT(lpSpheres != 0, "lpSpheres", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1205);                        // :1205

                SphereList lSphereList;                                                            // :1208
                lSphereList.mpSpheres    = const_cast<CgsGeometric::Sphere*>(lpSpheres);
                lSphereList.miNumSpheres = liNumSpheres;

                TriangleList lTriList;                                                             // :1212
                lTriList.SetTriangleBuffer(lpCachedTriangles, liNumCached4TriangleStructures);
                lTriList.CheckAlignment();
                lTriList.ValidateTriangles();

                lpContactGenerator->AddSphereListWithTriangleListToStream(
                    &lSphereList, &lTriList,
                    200,                     // li r6, 0xC8
                    2.0f /* 0x82001D9C */,           // flt_82001D9C (2.0f)
                    luResultListTag,                                 // r8 == the baked li 9
                    1,                                            // li r9, 1
                    lpSphereTriangleStream);                      // mr r10, r20
            }
            else
            {
                // swept spheres -> one synchronous swept-sphere batch against the cache
                const CgsGeometric::SweptSphere* lpSpheres = 0;                                    // :1226
                liNumSpheres = lpDefMan->GetSweptSpheresForCar(lCarId, &lpSpheres);
                CGS_ASSERT_AT(lpSpheres != 0, "lpSpheres", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1231);                   // :1231

                SweptSphereList lSphereList;                                                       // :1234
                lSphereList.mpaSweptSpheres = const_cast<CgsGeometric::SweptSphere*>(lpSpheres);
                lSphereList.miNumSpheres    = liNumSpheres;

                TriangleList lTriList;                                                             // :1238
                lTriList.SetTriangleBuffer(lpCachedTriangles, liNumCached4TriangleStructures);
                lTriList.CheckAlignment();
                lTriList.ValidateTriangles();

                lpContactGenerator->CollideSweptSphereListWithTriangleList(
                    &lSphereList, &lTriList,
                    200,                 // 200
                    0.0f /* 0x82001CC0 */,         // 0.0f
                    luResultListTag,                             // tag A == the caller's queue (9)
                    1);                                       // tag B
            }
        }

        // 0x8261C288..0x8261C2A4: the WORLD marker entry, carrying the car's GLOBAL entity id.
        CgsSceneManager::EntityId lWorldId;                                                        // :1268
        lWorldId.Set(BrnWorld::E_ENTITYTYPE_WORLD, 0, 0);
        lpContactGenList->AddEntry(
            lWorldId, mPhysicalTrafficManager.GetGlobalTrafficEntityId(static_cast<u16>(liTrafficCarIndex)), 0, 1);
    }

    // VehicleManager::IsRaceCarHidden @0x825C2EA0 lives in
    // BrnVehicleManager_WriteOutVehicleStats.cpp beside its per-frame caller, not here.

    // ==============================================================================================
    // AddContactResultsToQueue @0x825EB350 (222) — THE HARVEST.
    // PS3 DecFIGS 0x70F454 (392; the mangle is the signature authority). DWARF h:1116.
    //
    // Walk the contact-gen entries [0, miFirstPartContactGenEntry) — the pre-part window the
    // vehicle passes appended this frame. Result list i BELONGS to entry i: every
    // Do*ContactGeneration appends exactly one ContactGenList entry and carves exactly one
    // CollisionResultList (PrepareNewPrimitiveTestResultsList returns mu16NumUsedResultLists++),
    // so the two indices advance in lockstep by construction. For each of the list's
    // mu16NumResults 80-byte PrimitiveTestResults, build one 76-byte PotentialContact and post it
    // to maCustomEventQueues[UserTagA] (== 5 on the race-car world path — Start's baked queue
    // selector riding the list's tag):
    //   mPointOnA <- record.mPrimitive0Contact (+0x20, the TRIANGLE contact point)
    //   mPointOnB <- record.mPrimitive1Contact (+0x30, the SPHERE contact point)
    //   mNormal   <- NEGATED (vxor 0x80000000 splat, all four lanes) record normal:
    //               UserTagB != 0 selects mPrimitive0Normal (+0x00), else mPrimitive1Normal (+0x10)
    //               (the world path passes UserTagB == 1 -> the triangle-side normal, flipped so
    //                it points A->B == triangle->sphere == world->car)
    //   muVolumeInstanceIdA/B <- the entry's entity word (high 32) | (the entry's per-side volume-
    //               instance base offset + the record's primitive index) — both consoles load the
    //               entry word as a 32-bit read of the BE muId's high half
    //   muPolyTagA/B <- record.muPrimitive0Tag/muPrimitive1Tag (+0x40/+0x44)
    //   mu16PrimitiveIndexA/B <- record.muPrimitive0Index/muPrimitive1Index RAW (+0x48/+0x4A)
    // "Bad Part index" tripwire (:1317): on the part queue (UserTagA == 1) a triangle-side tag
    // >= 50 is not a valid part index.
    // ==============================================================================================
    void VehicleManager::AddContactResultsToQueue(
        CgsSceneManager::CgsCollision::CollisionGenerator* lpContactGenerator,
        BrnPhysics::ContactGenList* lpContactGenList,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface)
    {
        typedef CgsSceneManager::CgsCollision::CollisionResultList CollisionResultList;
        typedef CgsSceneManager::CgsCollision::PrimitiveTestResult PrimitiveTestResult;
        typedef CgsSceneManager::SceneManagerIO::PotentialContact  PotentialContact;

        s32 liNumTests = miFirstPartContactGenEntry;                                       // :1290, +172516
        s32 liTestLoop;                                                                    // :1291
        u32 liQueueID;                                                                     // :1292
        for (liTestLoop = 0; liTestLoop < liNumTests; ++liTestLoop)
        {
            CollisionResultList lResultList = lpContactGenerator->GetResultList(static_cast<u16>(liTestLoop));   // :1295
            liQueueID = lResultList.mu32UserTagA;
            u32 luUseNormal = lResultList.mu16UserTagB;                                    // :1298

            for (u16 liResult = 0; liResult < lResultList.mu16NumResults; ++liResult)      // :1300
            {
                const PrimitiveTestResult& lResult = lResultList.GetPrimitiveTestResult(liResult);               // :1302
                PotentialContact lContact;                                                 // :1303
                const ContactGenList::ContactGenEntry& lTestEntry = lpContactGenList->GetEntry(liTestLoop);      // :1304

                if (luUseNormal == 0)                                                      // :1306
                {
                    lContact.mNormal = -lResult.mPrimitive1Normal;
                }
                else
                {
                    lContact.mNormal = -lResult.mPrimitive0Normal;
                }

                // The part queue's triangle-side tag is a part index (strings 0x8209A20C, 0x82001CC4).
                CGS_ASSERT_STREAM_AT(!(liQueueID == 1 && lResult.muPrimitive0Tag >= 50),
                           "Bad Part index: " << lResult.muPrimitive0Tag << "\n",
                           CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1317);

                lContact.mPointOnA = lResult.mPrimitive0Contact.GetVector3();   // triangle point
                lContact.mPointOnB = lResult.mPrimitive1Contact.GetVector3();   // sphere point
                lContact.muPolyTagA = lResult.muPrimitive0Tag;                             // :1321
                lContact.muPolyTagB = lResult.muPrimitive1Tag;                             // :1322
                lContact.mu16PrimitiveIndexA = lResult.muPrimitive0Index;                  // :1323
                lContact.mu16PrimitiveIndexB = lResult.muPrimitive1Index;                  // :1324
                lContact.muVolumeInstanceIdA.Set(lTestEntry.mIdA.GetEntityId(),
                                                 static_cast<u8>(lTestEntry.mIdAVolInstOffset + lResult.muPrimitive0Index));
                lContact.muVolumeInstanceIdB.Set(lTestEntry.mIdB.GetEntityId(),
                                                 static_cast<u8>(lTestEntry.mIdBVolInstOffset + lResult.muPrimitive1Index));

                lpPotentialContactsInterface->AddEvent(liQueueID, lContact);               // 0x825E73D0
            }
        }
    }

    // ==============================================================================================
    // EndVehicleContactGeneration @0x8261AC38 (661).
    //
    // The async-generation join + harvest, mirroring Start step (5) in reverse:
    //   1) WaitOn the three collide-stream jobs (+172536 sphere-tri, +172540 swept, +172532
    //      sphere-sphere — null-guarded; on this single-threaded build the batches already ran
    //      inline and WaitOn's null-backend guard returns immediately, the checked traction-leg
    //      precedent);
    //   2) End() the three stream producers (+172524/+172528/+172520 — the console inlines
    //      DataStreamCommandPoster::End(producer+0x80) + the mbIsStreaming drop, which is
    //      byte-for-byte SimpleDataStreamProducer::End());
    //   3) AddContactResultsToQueue — the harvest (above);
    //   4) the HIDE_ONLINE unhide tail: give every race car still flagged hidden one chance per
    //      frame to come back. Walking mHiddenRaceCars, a car is made visible only when ALL of:
    //        * it no longer overlaps ANY partner this frame's overlap pass paired it with. That is
    //          re-tested geometrically, not taken from the pair list: each side is turned into an
    //          oriented box from its graphics transform and its body-space half extents grown by
    //          KVF_BOX_SIZE_MODIFIER (zero fatness), and the two are run through
    //          CgsGeometric::BoxOverlappingTest -- so the partner bit in mOverlappingRaceCars only
    //          selects WHO to test, and a car that is merely near but no longer intersecting
    //          passes;
    //        * mRaceCarsAddedForCollision has it (it is already in the collision world);
    //        * mNetworkCarsAddedForCollisionThisFrame does NOT (it was not (re-)added this frame);
    //        * mNetworkCarsRecievedFirstUpdate has it (a network car with no state yet stays out);
    //        * mauNetworkCarHiddenFramesRemaining[car] has run down to zero.
    //      Any failed gate instead burns one frame off that countdown (when it is non-zero) and
    //      leaves the car hidden. A player car in the junk yard holds the whole tail: the car stays
    //      hidden AND the countdown is not decremented. Unhiding logs
    //      "HIDE_ONLINE: Making race car N, type T visible and collidable" and clears the bit.
    //      RECONSTRUCTED 2026-09-20 (contact-wave lane C); its loud named gate is gone with it.
    //      ⚠️ STILL DORMANT ON THIS BUILD, and that is a property of the CALLERS, not of this code:
    //      the only in-tree writer of mHiddenRaceCars is Construct's UnSetAll, so no bit is ever
    //      set offline and the walk finds nothing. It lands now because it is the console's
    //      behaviour and every member and callee it needs is real and attested; it will start
    //      doing work the moment the network hide path (SetNetworkRaceCarHidden and the
    //      mRaceCarsAddedForCollision / mNetworkCars* bookkeeping) lands.
    // ==============================================================================================
    void VehicleManager::EndVehicleContactGeneration(
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* /*lpTriCache*/,
        const CgsModule::EventQueue<CgsSceneManager::SceneManagerIO::OutOverlapPair, 128>* /*lpOverlapPairs*/,
        f32 /*lfTimeStep*/,
        BrnPhysics::Deformation::DeformationManager* /*lpDefMan*/,
        CgsModule::IOBufferStack* /*lpInputStack*/,
        CgsMemory::LinearMalloc* /*lpMalloc*/,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface)
    {
        // ---- (1) join the three collide jobs (the console's order: sphere-tri, swept, ss) ------
        if (mpSphereTriangleStreamJob)      { mpSphereTriangleStreamJob->WaitOn(); }      // +172536
        if (mpSweptSphereTriangleStreamJob) { mpSweptSphereTriangleStreamJob->WaitOn(); } // +172540
        if (mpSphereSphereStreamJob)        { mpSphereSphereStreamJob->WaitOn(); }        // +172532

        // ---- (2) close the three producers (the console's order: sphere-tri, swept, ss) --------
        mpSphereTriangleStreamProducer->End();        // +172524
        mpSweptSphereTriangleStreamProducer->End();   // +172528
        mpSphereSphereStreamProducer->End();          // +172520

        // ---- (3) THE HARVEST -------------------------------------------------------------------
        AddContactResultsToQueue(mpContactGenerator, mpContactGenList, lpPotentialContactsInterface);

        // ---- (4) the HIDE_ONLINE unhide tail ----------------------------------------------------
        for (s32 liHiddenRaceCarIndex = mHiddenRaceCars.GetFirstNonZeroBit();                   // :482
             liHiddenRaceCarIndex != -1;
             liHiddenRaceCarIndex = mHiddenRaceCars.GetNextNonZeroBit(liHiddenRaceCarIndex))
        {
            bool lbOverlappingSomething = false;                                                // :484
            for (s32 liOverlappedIndex = 0; liOverlappedIndex < 8; ++liOverlappedIndex)   // :487
            {
                // mOverlappingRaceCars is the symmetric 8x8 matrix StartVehicleContactGeneration fills (8 * carA + carB).
                if (liHiddenRaceCarIndex != liOverlappedIndex)                                  // :490
                {
                    if (mOverlappingRaceCars.IsBitSet(liHiddenRaceCarIndex * 8 + liOverlappedIndex))   // :493
                    {
                        RaceCarPhysics* lpRaceCar1 = &maRaceCarVehicles[liHiddenRaceCarIndex];      // :497
                        RaceCarPhysics* lpRaceCar2 = &maRaceCarVehicles[liOverlappedIndex];         // :498

                        // The boxes are grown a little, so a car does not appear the instant its hull clears its partner.
                        Vector3 lHalfExtents1 = lpRaceCar1->GetHalfExtent() * KVF_BOX_SIZE_MODIFIER;   // :500
                        Vector3 lHalfExtents2 = lpRaceCar2->GetHalfExtent() * KVF_BOX_SIZE_MODIFIER;   // :501

                        Matrix44Affine lTransform1 = lpRaceCar1->GetGraphicsVehicleTransform();     // :503
                        Matrix44Affine lTransform2 = lpRaceCar2->GetGraphicsVehicleTransform();     // :504

                        CgsGeometric::Box lCar1Box;                                                 // :507
                        CgsGeometric::Box lCar2Box;                                                 // :508
                        lCar1Box.Set(lTransform1, lHalfExtents1, rw::math::vpu::GetVecFloat_Zero());   // :510
                        lCar2Box.Set(lTransform2, lHalfExtents2, rw::math::vpu::GetVecFloat_Zero());   // :511

                        if (CgsGeometric::BoxOverlappingTest(lCar1Box, lCar2Box).GetBool())
                        {
                            lbOverlappingSomething = true;
                            break;
                        }
                    }
                }
            }

            u32 luHiddenFramesRemaining = mauNetworkCarHiddenFramesRemaining[liHiddenRaceCarIndex];   // :527
            if (!lbOverlappingSomething                                                         // :529
                && mRaceCarsAddedForCollision.IsBitSet(liHiddenRaceCarIndex)
                && !mNetworkCarsAddedForCollisionThisFrame.IsBitSet(liHiddenRaceCarIndex)
                && mNetworkCarsRecievedFirstUpdate.IsBitSet(liHiddenRaceCarIndex)
                && luHiddenFramesRemaining == 0)
            {
                // A player car in the junk yard holds the car hidden without spending a frame of the countdown.
                if (!mbPlayerCarInJunkYard)
                {
                    if (CgsDev::Message::gxMessageFilterFlags & 1)                              // :536
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "HIDE_ONLINE: "
                            << "Making race car " << liHiddenRaceCarIndex
                            << ", type " << static_cast<s32>(maeRaceCarTypes[liHiddenRaceCarIndex])
                            << " visible and collidable\n";
                    }
                    mHiddenRaceCars.UnSetBit(liHiddenRaceCarIndex);
                }
            }
            else if (luHiddenFramesRemaining != 0)                                              // :542
            {
                --mauNetworkCarHiddenFramesRemaining[liHiddenRaceCarIndex];                     // :544
            }
        }
    }

    // ==============================================================================================
    // StartPartContactGeneration @0x8262C220 (114) -- COMPLETE 2026-08-27 (detach-3 wave).
    //
    // The PART half of the frame's contact generation, the twin of StartVehicleContactGeneration
    // above. It was a PARTIAL body: only its first store (the miFirstPartContactGenEntry boundary
    // stamp the harvest walks) was real, and everything after it was a log-once gate.
    //
    // The whole tail is now transcribed from the raw asm (0x8262C268..0x8262C3DC):
    //   1) the THREE pair-list collides -- detached-part-vs-car, detached-wheel-vs-car and
    //      hinged-part-vs-car -- each gated on its own builder's GetNumTests(), each followed by the
    //      ContactGenList entry that keys its result list. StartVehicleContactGeneration FILLS those
    //      three builders (AddRaceCarBodyPartPair / AddRaceCarWheelPair / AddHingedBodyPartPairs);
    //      this is where they are collided and drained;
    //   2) the part-vs-WORLD collide stream is created and seated in mpBodyPartWithWorldStream;
    //   3) the two DeformationManager world-contact-generation walks run into it -- the reason this
    //      function exists, and what puts a detached part in front of the road triangles at all;
    //   4) Begin() the producer and dispatch the collide job.
    //
    // ⚠️ THE THREE TAGS ARE luUserTagA VALUES, NOT FLAGS -- 3 / 4 / 2, the same parameter
    // StartVehicleContactGeneration passes 11 in. They ride the CollisionResultList header into the
    // harvest, which uses them to route each result list to a PotentialContactInterface queue. The
    // fourth argument is lu16UserTagB and is 0 on all three (`li r7, 0`).
    // ==============================================================================================
    void VehicleManager::StartPartContactGeneration(
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriangleCacheInterface,
        f32 /*lfTimeStep*/,
        BrnPhysics::Deformation::DeformationManager* lpDeformationManager,
        CgsModule::IOBufferStack* /*lpIOBufferStack*/,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* /*lpPotentialContactInterface*/,
        CgsMemory::LinearMalloc* lpLinearMalloc)
    {
        // The boundary stamp: the vehicle-pass entry count. Everything this function appends lands
        // after it, and EndPartContactGeneration harvests exactly [stamp, GetNumEntries()).
        miFirstPartContactGenEntry = mpContactGenList->GetNumEntries();          // +172516

        // ---- (1) the three pair-list collides ----------------------------------------------------
        if (mDetachedPartPrimPairBuilder.GetNumTests() != 0)                     // +172482
        {
            mpContactGenerator->CollidePrimitivePairList(&mDetachedPartPrimPairBuilder,
                                                         KU16_PART_COLLIDE_MAX_RESULTS,
                                                         KU_PART_VS_CAR_USER_TAG_A,
                                                         KU16_PART_COLLIDE_USER_TAG_B);
            mpContactGenList->AddEntry(MakeEntityId( KU_ENTITY_WORD_RACECAR_DEFORMABLE_PART ),
                                       MakeEntityId( KU_ENTITY_WORD_RACECAR ), 0, 0);
        }
        if (mDetachedWheelPrimPairBuilder.GetNumTests() != 0)                    // +172494
        {
            mpContactGenerator->CollidePrimitivePairList(&mDetachedWheelPrimPairBuilder,
                                                         KU16_PART_COLLIDE_MAX_RESULTS,
                                                         KU_WHEEL_VS_CAR_USER_TAG_A,
                                                         KU16_PART_COLLIDE_USER_TAG_B);
            mpContactGenList->AddEntry(MakeEntityId( KU_ENTITY_WORD_DETACHED_WHEEL ),
                                       MakeEntityId( KU_ENTITY_WORD_RACECAR ), 0, 0);
        }
        if (mHingedPartVsVehiclePairBuilder.GetNumTests() != 0)                  // +172506
        {
            mpContactGenerator->CollidePrimitivePairList(&mHingedPartVsVehiclePairBuilder,
                                                         KU16_PART_COLLIDE_MAX_RESULTS,
                                                         KU_HINGED_VS_CAR_USER_TAG_A,
                                                         KU16_PART_COLLIDE_USER_TAG_B);
            mpContactGenList->AddEntry(MakeEntityId( KU_ENTITY_WORD_RACECAR_DEFORMABLE_PART ),
                                       MakeEntityId( KU_ENTITY_WORD_RACECAR ), 0, 0);
        }

        // ---- (2) the part-vs-WORLD collide stream ------------------------------------------------
        // sub_82811DD0 == CreateCollidePrimitiveListWithTriangleListStream (the identity is MEASURED,
        // see the banner in CgsCollisionGenerator.h). The producer is seated BEFORE the two walks
        // because they post their commands straight into it.
        mpBodyPartWithWorldStream =
            mpContactGenerator->CreateCollidePrimitiveListWithTriangleListStream(
                KI_PART_STREAM_MAX_COMMANDS);                                   // +172576

        // ---- (3) THE TWO WORLD WALKS -- what actually puts a detached part on the road ------------
        // Argument order read register-for-register off 0x8262C34C..0x8262C388: r4 the tri-cache,
        // r5 *mpContactGenList, r6 *mpContactGenerator, r7 the stream, r8 the malloc.
        lpDeformationManager->DoBodyPartWorldContactGeneration(lpTriangleCacheInterface,
                                                              mpContactGenList, mpContactGenerator,
                                                              mpBodyPartWithWorldStream,
                                                              lpLinearMalloc);
        lpDeformationManager->DoDetachedWheelWorldContactGeneration(lpTriangleCacheInterface,
                                                                    mpContactGenList, mpContactGenerator,
                                                                    mpBodyPartWithWorldStream,
                                                                    lpLinearMalloc);

        // ---- (4) begin the producer and dispatch -------------------------------------------------
        // The console INLINES SimpleDataStreamProducer::Begin here (the six mShared field copies at
        // 0x8262C398..0x8262C3C4, the &mCommandPoster store at +0x18, the mbIsStreaming byte at
        // +0x100, then the bl to DataStreamCommandPoster::Begin) -- byte-for-byte the committed
        // body in CgsSimpleDataStreamProducer_Begin.cpp.
        mpBodyPartWithWorldStream->Begin();
        mpContactGenerator->RunCollidePrimitiveListWithTriangleListStream(mpBodyPartWithWorldStream);
    }

    // ==============================================================================================
    // EndPartContactGeneration @0x8261B690 (276) -- BODIED 2026-08-27 (detach-3 wave). Its loud named
    // conductor gate was deleted in the same commit; that gate was its only definition, so nothing
    // else had to be retired with it.
    //
    // The PART harvest, and the last link in the chain: without it every contact
    // StartPartContactGeneration just produced is computed and thrown away.
    //
    //   1) Finish() the generator and End() the part-vs-world stream producer (the console inlines
    //      SimpleDataStreamProducer::End as DataStreamCommandPoster::End(producer+0x80) plus the
    //      mbIsStreaming drop -- 0x8261B6C4..0x8261B6E4);
    //   2) walk the contact-gen entries [miFirstPartContactGenEntry, GetNumEntries()) -- exactly the
    //      window the Start stamped -- and post one PotentialContact per result;
    //   3) tail-call PhysicalTrafficManager::AddArticulatedJointContacts, the articulated-traffic
    //      (cab + trailer) joint contacts.
    //
    // ⚠️⚠️ IT IS **NOT** AddContactResultsToQueue WITH A DIFFERENT WINDOW, and reusing that body
    // would have been wrong in two measured ways. Read against 0x8261BA00..0x8261BA78:
    //   * THE NORMAL SOURCE IS ALWAYS mPrimitive1Normal (+0x10). Both arms of the tag branch issue
    //     `lvx128 v?, r31, r10` with r10 == 0x10; the tag does NOT select between +0x00 and +0x10 the
    //     way it does in the vehicle harvest.
    //   * THE NEGATION IS CONDITIONAL. mu16UserTagB == 0 negates (vspltisw/vslw/vxor -- the
    //     0x80000000 splat); mu16UserTagB != 0 passes the normal through unflipped. The vehicle
    //     harvest negates unconditionally.
    //   * THE VOLUME-INSTANCE IDS ARE COPIED VERBATIM. `ld 0(entry+8)` / `ld 8(entry+8)` -- the two
    //     whole 8-byte ids straight out of the ContactGenEntry, with NO
    //     "+ mIdAVolInstOffset + primitive index" arithmetic. The part path already encodes the part
    //     in the handle DoBodyPartWorldContactGeneration keyed the entry on.
    //
    // Argument mapping: r3 this, f1 lfTimeStep (the r4 GPR slot is reserved for it), r5 the
    // DeformationManager, r6 the IOBufferStack, r7 the PotentialContactInterface (`stw r7, arg_34`
    // at 0x8261B6A0, reloaded at every use). The DeformationManager and IOBufferStack parameters are
    // UNUSED in the console body -- checked in the asm, not assumed.
    // ==============================================================================================
    void VehicleManager::EndPartContactGeneration(
        f32 /*lfTimeStep*/,
        BrnPhysics::Deformation::DeformationManager* /*lpDefMan*/,
        CgsModule::IOBufferStack* /*lpInputStack*/,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface)
    {
        typedef CgsSceneManager::CgsCollision::CollisionResultList CollisionResultList;
        typedef CgsSceneManager::CgsCollision::PrimitiveTestResult PrimitiveTestResult;
        typedef CgsSceneManager::SceneManagerIO::PotentialContact  PotentialContact;

        // ---- (1) join / close ---------------------------------------------------------------------
        mpContactGenerator->Finish();                                            // +172472
        mpBodyPartWithWorldStream->End();                                        // +172576

        // ---- (2) the harvest window ---------------------------------------------------------------
        s32 liNumTests = mpContactGenList->GetNumEntries() - miFirstPartContactGenEntry;   // :682
        s32 liTestLoop;                                                                    // :683
        s32 liContactGenTestIndex = miFirstPartContactGenEntry;                            // :684, +172516
        u32 liQueueID;                                                                     // :685
        for (liTestLoop = 0; liTestLoop < liNumTests; ++liTestLoop, ++liContactGenTestIndex)
        {
            // Result list i belongs to entry i: every Do*ContactGeneration appends exactly one entry and carves
            // exactly one result list.
            CollisionResultList lResultList = mpContactGenerator->GetResultList(static_cast<u16>(liContactGenTestIndex));   // :688
            liQueueID = lResultList.mu32UserTagA;
            CGS_ASSERT_STREAM_AT(liQueueID < static_cast<u32>(BrnPhysics::PhysicsModuleIO::PotentialContactInterface::KI_CUSTOM_QUEUE_COUNT), "Bad queue id: " << liQueueID << "\n",
                       CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 691);
            u32 luUseNormal = lResultList.mu16UserTagB;                                    // :692
            CGS_ASSERT_STREAM_AT(lResultList.mu16NumResults <= lResultList.mu16MaxNumResults,
                       "Bad num results: " << lResultList.mu16NumResults,
                       CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 694);

            for (u16 liResult = 0; liResult < lResultList.mu16NumResults; ++liResult)      // :695
            {
                const PrimitiveTestResult& lResult = lResultList.GetPrimitiveTestResult(liResult);                // :697
                PotentialContact lContact;                                                 // :698
                const ContactGenList::ContactGenEntry& lTestEntry = mpContactGenList->GetEntry(liContactGenTestIndex);   // :699

                // Always the part side's normal, negated only when tag B is zero.
                if (luUseNormal == 0)                                                      // :701
                {
                    lContact.mNormal = -lResult.mPrimitive1Normal;                         // :703
                }
                else
                {
                    lContact.mNormal = lResult.mPrimitive1Normal;                          // :707
                }

                lContact.muPolyTagA = lResult.muPrimitive0Tag;                             // :711
                lContact.muPolyTagB = lResult.muPrimitive1Tag;                             // :712
                lContact.mu16PrimitiveIndexA = lResult.muPrimitive0Index;                  // :713
                lContact.mu16PrimitiveIndexB = lResult.muPrimitive1Index;                  // :714
                // The two ids verbatim out of the entry.
                lContact.muVolumeInstanceIdA = lTestEntry.mIdA;
                lContact.muVolumeInstanceIdB = lTestEntry.mIdB;
                lContact.mPointOnA = lResult.mPrimitive0Contact.GetVector3();   // +0x20, triangle point
                lContact.mPointOnB = lResult.mPrimitive1Contact.GetVector3();   // +0x30, part point

                lpPotentialContactsInterface->AddEvent(liQueueID, lContact);                // :716, 0x825E73D0
            }
        }

        // ---- (3) the articulated-joint tail -------------------------------------------------------
        // The console's tail call. The receiver is attested twice over: the `this + 44768` it
        // builds is the same embedded-manager base the already-committed GetUpdatedVehicleBodies
        // tail call uses. It produces the articulated-TRAFFIC (cab + trailer) joint contacts; it is
        // orthogonal to the detached car parts harvested above.
        mPhysicalTrafficManager.AddArticulatedJointContacts(lpPotentialContactsInterface);
    }

    // ==============================================================================================
    // DoRaceCarWorldContactValidation @0x825EB6C8 (416). PS3 DecFIGS 0x70FA74 (804).
    //
    // Drain the RAW race-car-vs-world queue [5] the harvest just filled; every surviving contact
    // is appended to the VALIDATED queue [6] the bridge (BridgeContactsToSimulation ->
    // ReadPotentialVehicleWorldContact) and crash prediction consume. Per contact:
    //   * assert owners (A == WORLD :1400, B == RACECAR :1401 — the harvest posts (world, car));
    //   * SwapEntityOrder (the committed inline: swap points/ids/tags/indices, negate the normal)
    //     so the CAR is side A downstream;
    //   * assert the car is live in mUsedRaceCars (:1409 "Recieved a potential contact for an
    //     inactive race car");
    //   * NaN-check the normal before (:1410) and after (:1415) validation;
    //   * IsRaceCarCrashing bypasses validation entirely (crashing cars keep every contact);
    //     otherwise ValidateRaceCarWorldContact (@0x825C6088, the slice TU) gates — and may
    //     REWRITE the contact in place (wall-normal flatten / wheel-plane projection);
    //   * append survivors to [6] via the same out-of-line AddEvent(6, ...) shape the console
    //     inlines here (overflow warning with the literal 6 + bounds-gated AddEventSafe).
    // Bracketed by the manager's OWN monitor miRaceCarWorldContactValidationPM (+172460) — the
    // caller's miPhysicsUpdateValidateRaceCarWorldContactPM bracket in PhysicsModule::Update is a
    // SECOND, outer monitor; both are the console's.
    // The DeformationManager* parameter is UNUSED in both console bodies (checked, not assumed).
    // ==============================================================================================
    void VehicleManager::DoRaceCarWorldContactValidation(
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactInterface,
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCache,
        f32 lfTimeStep,
        BrnPhysics::Deformation::DeformationManager* /*lpDefMan*/)
    {
        typedef CgsSceneManager::SceneManagerIO::PotentialContact PotentialContact;
        typedef BrnPhysics::PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue Queue;

        CgsDev::PerfMonCpu::StartMonitor(miRaceCarWorldContactValidationPM);     // +172460

        CGS_ASSERT_AT(lpPotentialContactInterface != 0, "lpPotentialContactInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1382); // :1382
        CGS_ASSERT_AT(lpTriCache != 0, "lpTriCache != NULL", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1383);                                   // :1383
        CGS_ASSERT_AT(lpPotentialContactInterface->GetRaceCarWithWorldQueueValidated().GetLength() == 0,
                   "lpPotentialContactInterface->GetRaceCarWithWorldQueueValidated()->GetLength() == 0", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1384); // :1384

        const Queue* lpRaceCarWorldContacts = &lpPotentialContactInterface->GetRaceCarWithWorldQueue();   // :1387, [5]
        for (s32 liEvent = 0; liEvent < lpRaceCarWorldContacts->GetLength(); ++liEvent)                   // :1390
        {
            PotentialContact lContact = lpRaceCarWorldContacts->GetEvent(liEvent);                        // :1397, 80-byte copy

            CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD,
                       "lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1400);   // :1400
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR,
                       "lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1401); // :1401

            lContact.SwapEntityOrder();   // (world, car) -> (car, world); normal sign-flips

            s32 liRaceCar = lContact.muVolumeInstanceIdA.GetEntityId().GetEntityIndex();                  // :1407
            CGS_ASSERT_STREAM_AT(mUsedRaceCars.IsBitSet(liRaceCar),
                "Recieved a potential contact for an inactive race car", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1409);  // :1409 [sic]
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lContact.mNormal),
                       "Normal is invalid before call to Validate\n", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1410);            // :1410

            // A crashing car keeps every contact; otherwise Validate gates it and may rewrite it in place.
            if (IsRaceCarCrashing(liRaceCar) || ValidateRaceCarWorldContact(&lContact, lpTriCache, lfTimeStep))   // :1413
            {
                CGS_ASSERT_AT(rw::math::vpu::IsValid(lContact.mNormal),
                           "Normal is invalid after call to Validate\n", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1415);             // :1415
                lpPotentialContactInterface->AddEvent(6u, lContact);
            }
        }

        CgsDev::PerfMonCpu::StopMonitor(miRaceCarWorldContactValidationPM);                               // :1438
    }

    // ==============================================================================================
    // DoTrafficWorldContactOrdering @0x825C8F18 (143).
    // Called EVERY FRAME from PhysicsModule::Update.
    //
    // HOME: this TU. Every one of this body's baked assert __FILE__ strings is
    // ".../Physics/VehicleManager/BrnVehicleManagerContactGeneration.cpp"
    // (:1458/:1475/:1476/:1493/:1494), and progress/identity.json gives the same primary_file.
    //
    // WHAT IT DOES: every traffic-vs-world contact is PRODUCED with the WORLD as side A --
    // DoTrafficCarWorldContactGeneration's marker entry is AddEntry(EntityId{0}, trafficGlobalId,
    // 0, 1), so the harvest posts (WORLD, TRAFFIC) records. The solver wants the vehicle first, so
    // this pass walks BOTH traffic-world queues and swaps every record end for end, negating the
    // normal with it. That is exactly PotentialContact::SwapEntityOrder (header-inline,
    // CgsPotentialContact.h:60) -- the X360 inlines it here as the vxor 0x80000000 splat plus the
    // lvx/stvx + ld/std + lwz/stw + lhz/sth field exchange, one for one.
    //
    // THE TWO QUEUES, index-proven off the asm's own base offsets:
    //   a2 + 1474720 == 16 +  9 * 0x28010  -> maCustomEventQueues[9]  GetTrafficWithWorldQueue
    //   a2 + 1638576 == 16 + 10 * 0x28010  -> maCustomEventQueues[10] GetSimpleTrafficWithWorldQueue
    // [10] is the box arm's queue: DoTrafficCarWorldContactGeneration's two
    // CollidePrimitiveListAgainstTriangleList calls pass user tag A == 10 (li r7, 0xA), [9] is the
    // sphere arm's (StartVehicleContactGeneration's baked li 9). The two loops are the console's own
    // two statements, kept separate so each keeps its own assert line pair.
    // ==============================================================================================
    void VehicleManager::DoTrafficWorldContactOrdering(
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactInterface)
    {
        typedef CgsSceneManager::SceneManagerIO::PotentialContact PotentialContact;
        typedef BrnPhysics::PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue
                CustomPotentialContactQueue;

        CGS_ASSERT_AT(lpPotentialContactInterface != 0, "lpPotentialContactInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1458);   // :1458

        CustomPotentialContactQueue* lpTrafficWorldContacts = &lpPotentialContactInterface->GetTrafficWithWorldQueue();   // :1460
        s32 liEvent;                                                                                             // :1466
        for (liEvent = 0; liEvent < lpTrafficWorldContacts->GetLength(); ++liEvent)                              // :1469
        {
            PotentialContact& lContact = lpTrafficWorldContacts->GetEvent(liEvent);                              // :1472
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD,
                       "lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == "
                       "BrnWorld::E_ENTITYTYPE_WORLD", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1475);                                     // :1475
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == "
                       "BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1476);                           // :1476
            lContact.SwapEntityOrder();
        }

        CustomPotentialContactQueue* lpSimpleTrafficWorldContacts = &lpPotentialContactInterface->GetSimpleTrafficWithWorldQueue();   // :1483
        for (liEvent = 0; liEvent < lpSimpleTrafficWorldContacts->GetLength(); ++liEvent)                        // :1488
        {
            PotentialContact& lContact = lpSimpleTrafficWorldContacts->GetEvent(liEvent);                        // :1490
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD,
                       "lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == "
                       "BrnWorld::E_ENTITYTYPE_WORLD", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1493);                                     // :1493
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == "
                       "BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNVEHICLEMANAGERCONTACTGENERATION_FILE, 1494);                           // :1494
            lContact.SwapEntityOrder();
        }
    }
}
}
