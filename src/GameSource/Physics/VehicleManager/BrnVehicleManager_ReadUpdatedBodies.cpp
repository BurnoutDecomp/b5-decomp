// =================================================================================================
// GameSource/Physics/VehicleManager/BrnVehicleManager_ReadUpdatedBodies.cpp
//
// THE PER-FRAME GRAVITY + INTEGRATION STEP, for race cars AND traffic.
//   VehicleManager::ReadUpdatedBodies          @0x82619A10 (198 insns)
//   PhysicalTrafficManager::ReadUpdatedBodies  @0x825EF608 (334 insns)
//
// THE NAME IS A LIE. "ReadUpdatedBodies" reads NOTHING back from the simulation in either body. The
// X360 VehicleManager body takes the OutUpdateRigidBody queue in r4, stashes it at var_1C and NEVER
// DEREFERENCES IT -- it only forwards it, unread, to the traffic manager's twin, where it is
// consumed by a DEBUG DUPLICATE CHECK and nothing else (the PS3 DWARF of VehicleManager's body, which
// does walk the queue, is the older build: the X360 asm decides).
//
// What these two functions ACTUALLY are: a Burnout race car is a BrnPhysics::ExternalPhysicsBody --
// the game integrates it ITSELF and only publishes the pose to rw::physics. rw::physics'
// SimulationParams::mGravity never touches it, and ExternalPhysicsBody::CalculateNewVelocity loads
// no constants at all. So THIS is the only place gravity enters a car, and the only place a car's
// pose advances. (The identification of the constant is banked at BrnVehicleConstants.h:10-46.)
//
// The shared leg of both bodies is the DWARF local `Vector3 lLinVel` (VehicleManager
// BrnVehicleManager.cpp:4232, PhysicalTrafficManager BrnPhysicalTrafficManager.cpp:2015) with the call
// list operator*, operator-<VectorAxisY>, Vector3::SetY:
//     lLinVel.SetY(lLinVel.Y() - KF_GRAVITY * dt)
// then the body's linear velocity is stored and IntegrateTransform(dt) advances the pose.
// =================================================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PhysicalTrafficManager::ReadUpdatedBodies 0x825EF608): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"    // KVF_GRAVITY
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"
namespace BrnPhysics
{
namespace Vehicle
{

// -------------------------------------------------------------------------------------------
// VehicleManager::ReadUpdatedBodies   @0x82619A10   (DWARF :366; the X360 body, not the PS3 one)
//
//   r19 = this + 44224 == &mUsedRaceCars  (`addis r19,r14,1 ; addi r19,r19,-0x5340`)
//   the two inlined BitArray<8u> scans (first-set-bit, next-set-bit), whose bounds assert
//   (CgsBitArray.h:203) ARTIST bakes only into the NEXT-bit scan (0x82619B5C): there is no assert
//   ahead of the first car.
//   per set slot:  `mulli r11, r31, 0x1460 ; add r11,r11,r14 ; addi r11,r11,0x740`
//                  == &maRaceCarVehicles[slot]  (console stride 5216, base +1856)
//                  `lbz r10, 0x70(r11)` == mbFrozen -> skip when set
//   tail:          r3 = this + 44768, r4 = the (still unread) queue, v1 = dt
//                  -> PhysicalTrafficManager::ReadUpdatedBodies
//
// EVERY SEAT IS REACHED BY NAME. The console's 0x1460 stride is 5216 and the host's
// sizeof(RaceCarPhysics) is 5008 (BrnVehicleManager.h's KU_HOST_DRIFT_AFTER_RACECAR_ARRAY note),
// so an offset-based transcription of this function would have indexed into the wrong car from
// slot 1 onward while still compiling, linking and running.
// -------------------------------------------------------------------------------------------
void VehicleManager::ReadUpdatedBodies(
    const CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody, 200>* lpUpdatedBodies,
    VecFloat lvfSimTimeStep)
{
    // The one CgsBitArray.h:203 assert ARTIST makes here (0x82619B5C) belongs to the inlined GetNextNonZeroBit; the
    // copy this body used to place ahead of each car has no counterpart in the asm (0x82619AE0 reads the car at once).
    for (s32 liRaceCar = mUsedRaceCars.GetFirstNonZeroBit();
         liRaceCar >= 0;
         liRaceCar = mUsedRaceCars.GetNextNonZeroBit(liRaceCar))
    {
        RaceCarPhysics* lpRaceCar = &maRaceCarVehicles[liRaceCar];

        if (!lpRaceCar->IsFrozen())
        {
            Vector3 lLinVel = lpRaceCar->GetLinearVelocity();
            lLinVel.SetY(lLinVel.Y() - KVF_GRAVITY * lvfSimTimeStep);
            lpRaceCar->SetLinearVelocity(lLinVel);
            lpRaceCar->IntegrateTransform(lvfSimTimeStep);
        }
    }

    // The queue is handed on exactly as received -- this function never looked inside it.
    mPhysicalTrafficManager.ReadUpdatedBodies(lpUpdatedBodies, lvfSimTimeStep);
}

// -------------------------------------------------------------------------------------------
// PhysicalTrafficManager::ReadUpdatedBodies   @0x825EF608   (DWARF BrnPhysicalTrafficManager.cpp:1932..2017)
//
// Two halves, and the FIRST is the only consumer of the queue anywhere in this pair:
//
//  1. A DEV DUPLICATE-DETECTION SWEEP (DWARF locals liIndexA / liIndexB :1936/:1937, lBodyIdA :1941,
//     lStrStream :1945). The O(n^2) double loop compares every event's leading 8-byte mID against every
//     other's and fires the streamed assert "Recieved two update events for rigid bodies with the same
//     ID: " << lBodyIdA at :1945 on a match (the stream's two AppendFormat calls "0x%08X" and "%08X" are
//     operator<<(u64), 0x825EF720..0x825EF744). `i == j` is skipped by the console's own
//     `cmpw r22,r24 ; beq`, so the guard is index equality, not id equality.
//
//  2. The same gravity + IntegrateTransform leg as the race-car half, over the used-traffic
//     bitset (`addis r22,r20,2 ; addi r22,r22,-0x6798` == this + 104552 == mUsedTrafficVehicles,
//     capacity 20): DWARF locals liUsedVehicle (:1999), lpTrafficVehicle (:2003), lpTrafficPhysics
//     (:2011) and lLinVel (:2015); its call list names GetTrafficVehicle, IsFullyPhysical and
//     GetFullTrafficPhysics. The body's own mbFrozen (`lbz 0x70`) skips it.
// -------------------------------------------------------------------------------------------
void PhysicalTrafficManager::ReadUpdatedBodies(
    const CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::OutUpdateRigidBody, 200>* lpUpdatedBodies,
    VecFloat lvfSimTimeStep)
{
    CGS_ASSERT_AT(lpUpdatedBodies != 0, "lpUpdatedBodies != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1932);     // :1932

    // ---- 1. the dev duplicate sweep (the queue's ONLY reader) --------------------------------
    for (s32 liIndexA = 0; liIndexA < lpUpdatedBodies->GetLength(); ++liIndexA)
    {
        CgsPhysics::RigidBodyId lBodyIdA = lpUpdatedBodies->GetEvent(liIndexA).mID;

        for (s32 liIndexB = 0; liIndexB < lpUpdatedBodies->GetLength(); ++liIndexB)
        {
            if (liIndexA != liIndexB && lBodyIdA == lpUpdatedBodies->GetEvent(liIndexB).mID)
            {
                CGS_FAIL_STREAM_AT("Recieved two update events for rigid bodies with the same ID: " << CgsDev::E_PRINTMODE_HEXONCE << lBodyIdA,
                                   CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_CPP_FILE, 1945);   // :1945
            }
        }
    }

    // ---- 2. gravity + integrate, per fully-physical traffic vehicle --------------------------
    for (s32 liUsedVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liUsedVehicle >= 0;
         liUsedVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liUsedVehicle))
    {
        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(liUsedVehicle);

        if (lpTrafficVehicle->IsFullyPhysical())
        {
            TrafficPhysics* lpTrafficPhysics = lpTrafficVehicle->GetFullTrafficPhysics();

            if (!lpTrafficPhysics->IsFrozen())
            {
                Vector3 lLinVel = lpTrafficPhysics->GetLinearVelocity();
                lLinVel.SetY(lLinVel.Y() - KVF_GRAVITY * lvfSimTimeStep);
                lpTrafficPhysics->SetLinearVelocity(lLinVel);
                lpTrafficPhysics->IntegrateTransform(lvfSimTimeStep);
            }
        }
    }
}
}
}

