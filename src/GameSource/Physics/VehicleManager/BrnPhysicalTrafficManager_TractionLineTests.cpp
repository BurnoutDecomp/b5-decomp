// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_TractionLineTests.cpp
//
// THE GROUND, FOR TRAFFIC. The traffic leg of the traction-line chain, both halves:
//   PhysicalTrafficManager::AddTrafficTractionLineTests      @0x8261D580 (418 insns)
//   PhysicalTrafficManager::ReadTrafficTractionLineTestResults @0x8262D2B8 (291 insns)
//
// THEY ARE ONE LEG AND MUST NEVER BE SPLIT. All three harvests (race car, traffic, player
// stuck) walk ONE shared result cursor that EndVehicleTractionLineTests copies once and passes in
// turn (BrnVehicleManager_TractionLineTests.cpp @0x82633DA4). An Add without its Read leaves the
// next leg reading this leg's records; a Read without its Add reads the previous leg's.
// The two conductor gates that stood for this pair were retired together with it.
//
// WHY THIS ROUND NEEDS IT: PhysicalTrafficManager::ReadUpdatedBodies applies
// `mLinearVelocity.y -= KF_GRAVITY*dt` to every fully-physical traffic body every frame with
// nothing opposing it. The road reaction arrives ONLY through AddTractionPoint, which is what this
// harvest calls. Without this pair a promoted traffic car falls through the road -- the trap the
// race-car banner records at BrnVehicleManager_ReadUpdatedBodies.cpp:30-35, now armed for traffic.
//
// THE TRAFFIC COMMAND CARRIES **FIVE** LINES, NOT FOUR. Four wheel suspension probes plus a
// fifth, body-origin, straight-down probe whose result feeds
// SimpleVehiclePhysics::SetAboveGroundTestResult -- the above-ground (down-ray) latch this manager
// resets every frame in ResetAboveGroundTestResults and that ValidateTrafficContact reads. The
// `stw r10(5), 0xA8(r30)` at 0x8261D9F4 is the witness (both other producers write 4), and it is
// why StreamCommand::KI_MAX_LINES_PER_COMMAND is 5.
// =================================================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PhysicalTrafficManager::AddTrafficTractionLineTests 0x8261D580): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"  // GetTractionLine / AddTractionPoint / SetAboveGroundTestResult / EVehicleDrivenWheel
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"                       // KI_MAX_ACTIVE_RACE_CARS (the cache-slot bias)

#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithTriangleListStreamJobDesc.h"  // StreamCommand
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"  // TriangleList::CheckAlignment
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"       // TriangleCacheInterface
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"                  // Triangle4::AssertIsValid
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

#include <cstddef>   // offsetof (the record layout gates)
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"
namespace BrnPhysics
{
namespace Vehicle
{
namespace
{
    // The console's downward probe length for the fifth (body-origin) line: flt_82004A20 == 10.0f,
    // splatted and subtracted from the .y lane only (`vspltw v13,v13,0 ; vsubfp ; vrlimi128 v12,
    // v13, 4, 0` at 0x8261D9F0..0x8261DA10 -- mask 4 == insert lane 1 == .y).
    const f32 KF_TRAFFIC_ABOVE_GROUND_PROBE_LENGTH = 10.0f;
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnPhysicalTrafficManager.h"
#define CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h"
    // ---------------------------------------------------------------------------------------
    // The 192-byte line-test RESULT record as the TRAFFIC harvest reads it. Same stride and same
    // seats as the race-car model in BrnVehicleManager_TractionLineTests.cpp, but spelled with
    // FIVE line slots because this leg posts five and reads the fifth:
    //     lbz  r11, 0xB4(result + line)     -> +180 + line   u8   per-line hit flag  (lines 0..3)
    //     lbz  r11, 0xB8(result)            -> +184          u8   line 4's hit flag
    //     lvx128 v1, 16*line (result)       -> +0x00 + 16*l  16B  hit position
    //     lvx128 v2, 16*(line+5) (result)   -> +0x50 + 16*l  16B  hit normal
    //     lwzx r5, 4*(line+40) (result)     -> +0xA0 + 4*l   u32  surface / collision tag
    // The race-car model names +0x40 / +0xB0 "unread"; they are line 4's position and tag, which
    // this leg DOES read (0x8262D524..0x8262D540). File-local descriptive model, not a claim
    // about a shipped identifier -- the stream is untyped on both sides.
    // ---------------------------------------------------------------------------------------
    const s32 KI_TRAFFIC_LINES_PER_COMMAND = 5;

}

// =================================================================================================
// PhysicalTrafficManager::AddTrafficTractionLineTests   @0x8261D580   (418 insns)
//
// One 176-byte stream command per LIVE traffic vehicle, in mUsedTrafficVehicles order. The
// Hex-Rays rendering is dominated by the inlined BitArray<20> walk and its CgsBitArray.h:203
// "invalid index" StrStreamBase assert; read as ASM it is the plain
// GetFirstNonZeroBit/GetNextNonZeroBit walk this file's sibling harvest uses, so it is written
// that way here.
//
// Per live vehicle:
//   1. 0x8261D7xx  the two BOUND asserts h:740 (`liVehicle >= 0`) and h:741, then
//      &mpaTrafficVehicles[i] and the "lpTrafficVehicle->IsFullyPhysical()" assert whose own
// __FILE__/__LINE__ is BrnPhysicalTrafficManager.cpp:1424. IT IS AN ASSERT, NOT A FILTER:
//      the console posts a command for EVERY set bit of mUsedTrafficVehicles and only complains
//      when one is not fully physical. Reproduced as an assert; turning it into a `continue`
//      would desynchronise the shared result cursor the harvest walks.
//   2. the cache window, inlined GetCache/GetNumCachedTriangleBatches over slot i + 8 (it even
//      carries their own asserts, CgsSceneManagerModuleIO.h:1286/:1295 and
//      CgsCachedTriangleList.h:153), so both are CALLED here rather than re-open-coded. The +8 is
//      the race-car block: VehicleManager claims cache slots 0..7 and traffic owns 8..27, exactly
//      as PrepareTriangleCache/UpdateTriangleCache already spell it.
//   3. one command off lpStreamProducer, seated with that window, then the shipped
//      TriangleList::CheckAlignment + per-batch Triangle4::AssertIsValid sweep.
//   4. four wheels: GetTractionLine(wheel, start, end) straight into maLineStart/maLineEnd[w].
//   5. THE FIFTH LINE: start = the body's world position (`lvx128 v0, r27, r15` with r15 == 0x40
//      == mTransform.wAxis), end = the same point with .y lowered by 10.0f.
//   6. miNumLines = 5, and the command counter is bumped once per VEHICLE (the return is a
//      COMMAND count, which is what StartVehicleTractionLineTests adds to miNumSPUTractionLineTests).
//
// lpTractionContactGen IS UNREAD past its null assert -- r4 is never touched again in the 418
// instructions. Declared and asserted, as the console has it.
// =================================================================================================
s32 PhysicalTrafficManager::AddTrafficTractionLineTests(
        CgsSceneManager::CgsCollision::CollisionGenerator* lpTractionContactGen,
        CgsMemory::SimpleDataStreamProducer* lpStreamProducer,
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpCacheInterface)
{
    CGS_ASSERT_AT(lpTractionContactGen != 0, "lpTractionContactGen != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1405);   // .cpp:1405
    CGS_ASSERT_AT(lpStreamProducer != 0, "lpStreamProducer != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1406);           // .cpp:1406
    CGS_ASSERT_AT(lpCacheInterface != 0, "lpCacheInterface != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1407);           // .cpp:1407

    s32 liNumTestsSubmitted = 0;   // :1409
    s8 liTrafficVehicle;           // :1410
    u8 lu8Wheel;                   // :1411
    void* lpCommandAddress;        // :1413
    CgsSceneManager::CgsCollision::LineWithTriangleListStreamJobDesc::StreamCommand* lpCommand;   // :1414

    for (liTrafficVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liTrafficVehicle >= 0;
         liTrafficVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liTrafficVehicle))
    {
        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(liTrafficVehicle);   // :1422
        CGS_ASSERT_AT(lpTrafficVehicle->IsFullyPhysical(), "lpTrafficVehicle->IsFullyPhysical()", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1424);

        // The cache holds the race cars first, then the traffic.
        s32 liCacheSlotIndex = liTrafficVehicle + VehicleManager::KI_MAX_ACTIVE_RACE_CARS;                    // :1427
        const CgsGeometric::Triangle4* lpCachedTriangles = lpCacheInterface->GetCache(liCacheSlotIndex);      // :1430
        s32 liNumCachedTri4s = lpCacheInterface->GetNumCachedTriangleBatches(liCacheSlotIndex);               // :1431
        TrafficPhysics* lpTrafficPhysics = lpTrafficVehicle->GetFullTrafficPhysics();                         // :1434

        lpStreamProducer->AllocateCommand(&lpCommandAddress);
        lpCommand = static_cast<CgsSceneManager::CgsCollision::LineWithTriangleListStreamJobDesc::StreamCommand*>(lpCommandAddress);

        // The command's {mpTriangles, miNumTriangleBatches} pair is the console's TriangleList member.
        CgsSceneManager::CgsCollision::TriangleList* lpTriangleList =
            reinterpret_cast<CgsSceneManager::CgsCollision::TriangleList*>(&lpCommand->mpTriangles);
        lpTriangleList->SetTriangleBuffer(lpCachedTriangles, liNumCachedTri4s);
        lpTriangleList->CheckAlignment();
        lpTriangleList->ValidateTriangles();

        Vector3 lTractionLineStart;   // :1443
        Vector3 lTractionLineEnd;     // :1444
        for (lu8Wheel = 0; lu8Wheel < 4; ++lu8Wheel)
        {
            EVehicleDrivenWheel leWheel = static_cast<EVehicleDrivenWheel>(lu8Wheel);   // :1449
            lpTrafficPhysics->GetTractionLine(leWheel, lTractionLineStart, lTractionLineEnd);
            lpCommand->maLineStart[lu8Wheel] = lTractionLineStart.mV;
            lpCommand->maLineEnd[lu8Wheel] = lTractionLineEnd.mV;
        }

        // The fifth line is the above-ground test.
        lpTrafficPhysics->GetAboveGroundTestLine(lTractionLineStart, lTractionLineEnd);
        lpCommand->maLineStart[4] = lTractionLineStart.mV;
        lpCommand->maLineEnd[4] = lTractionLineEnd.mV;
        lpCommand->miNumLines = 5;

        ++liNumTestsSubmitted;
    }

    return liNumTestsSubmitted;
}

// =================================================================================================
// PhysicalTrafficManager::ReadTrafficTractionLineTestResults   @0x8262D2B8   (291 insns)
//
// One record per command, in the same mUsedTrafficVehicles order Add posted them, off the SHARED
// cursor. Per vehicle:
//   * lines 0..3 whose hit flag (+180+line) is set -> SimpleVehiclePhysics::AddTractionPoint with
//     {position, normal, surface tag}. THAT is what raises Wheel::mRoadContact.mbIsOnGround and
//     gives the suspension something to push against.
//   * line 4's hit flag (+184) -> SetAboveGroundTestResult(position @+0x40, normal @+0x90,
//     tag>>16, tag&0xFFFF) -- the down-ray latch (`lwz r11,0xB0(r30) ; srwi r4,r11,16 ;
//     clrlwi r5,r11,16` at 0x8262D528..0x8262D534).
//   * advance the cursor ONE record, unconditionally -- the stream holds one record per COMMAND
//     and one command was posted per live vehicle, hit or miss.
//
// The doubled type predicate (assert / re-read / assert / assert, .cpp:1501 + h:382 + h:391) is the
// same inlining artifact ReadUpdatedBodies carries, and is kept for the same reason: folding it
// away removes shipped asserts.
// =================================================================================================
void PhysicalTrafficManager::ReadTrafficTractionLineTestResults(
        CgsMemory::SimpleDataStreamResultIterator* lpResultIterator)
{
    s8 liTrafficVehicle;   // :1491
    u8 lu8Wheel;           // :1492

    for (liTrafficVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liTrafficVehicle >= 0;
         liTrafficVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liTrafficVehicle))
    {
        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(liTrafficVehicle);   // :1499
        CGS_ASSERT_AT(lpTrafficVehicle->IsFullyPhysical(), "lpTrafficVehicle->IsFullyPhysical()", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1501);
        TrafficPhysics* lpTrafficPhysics = lpTrafficVehicle->GetFullTrafficPhysics();     // :1503

        const CgsSceneManager::CgsCollision::LineWithTriangleListStreamJobDesc::StreamResult* lpResult =   // :1505
            static_cast<const CgsSceneManager::CgsCollision::LineWithTriangleListStreamJobDesc::StreamResult*>(lpResultIterator->GetCurrent());

        for (lu8Wheel = 0; lu8Wheel < 4; ++lu8Wheel)   // :1511
        {
            if (lpResult->mabHit[lu8Wheel])
            {
                EVehicleDrivenWheel leWheel = static_cast<EVehicleDrivenWheel>(lu8Wheel);   // :1516
                lpTrafficPhysics->AddTractionPoint(leWheel, Vector3(lpResult->maHitPosition[lu8Wheel].mV),
                                                   Vector3(lpResult->maHitNormal[lu8Wheel].mV), lpResult->mauSurfaceTag[lu8Wheel]);
            }
        }

        // The fifth line is the above-ground test.
        if (lpResult->mabHit[4])   // :1527
        {
            lpTrafficPhysics->SetAboveGroundTestResult(Vector3(lpResult->maHitPosition[4].mV), Vector3(lpResult->maHitNormal[4].mV),
                                                       static_cast<u16>(lpResult->mauSurfaceTag[4] >> 16),
                                                       static_cast<u16>(lpResult->mauSurfaceTag[4]));
        }

        lpResultIterator->GetNext();
    }
}
}
}

#undef CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H
