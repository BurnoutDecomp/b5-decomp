// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_CrashResponse.cpp
//
// The four traffic-car response arms VehicleManager::HandleRaceCarTrafficCarPotentialContact
// dispatches, plus the crash latch they share.
//
//   PhysicalTrafficManager::SetTrafficVehicleCrashing  @0x82636E38 (229)
//   PhysicalTrafficManager::SetTrafficVehicleChecked   @0x8262D748 (177)
//   PhysicalTrafficManager::SetTrafficVehicleSlammed   @0x825EFDE8 (188)  .ida-exports HOLE;
//                                                      dumped headless from a COPY of the .i64
//   PhysicalTrafficManager::TestForNearMissFreakOut    @0x82637A30 (148)
//   PhysicalTrafficManager::PhysicallyCrashTrafficCar  @0x825CAC10 ( 42)
//
// No LegacySrc source for any of these (the reference has no physics-side PhysicalTrafficManager).
// ARTIST pseudocode + asm; DecFIGS DWARF for declaration shape.
//
// THE STATE MACHINE, read off the three state stores:
//     E_TRAFFIC_TYPE_POTENTIAL(0) --Slammed/Checked--> E_TRAFFIC_TYPE_PHYSICAL(2)
//                                 --Crashing--------> E_TRAFFIC_TYPE_CRASHING(1)
//   Every arm drops the car's bit in mPotentialTrafficVehicles. SetTrafficVehicleSlammed acts
//   ONLY from POTENTIAL; SetTrafficVehicleCrashing no-ops when already CRASHING;
//   SetTrafficVehicleChecked is unconditional.
//
// RECOVERED CONSTANTS (all dyn-init .data splats reading ZERO in the image; taken from their
//   static-init thunks at 0x82C5BB88..0x82C5BD30 instead):
//     unk_82FB8B50 = 1.0f / unk_82FB9350.x = 1.0f / 1000.0f  (the slam-magnitude scale)
//     unk_83017FE0 = 0.44704f                                (MPH -> m/s)
//     flt_820047C4 = 15.0f, flt_82001C98 = 1.0f, flt_82001DA0 = 0.5f
// =================================================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PhysicalTrafficManager::SetTrafficVehicleChecked 0x8262D748): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/TrafficPhysics.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h"
#define CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"

// ARTIST's __FILE__ for these bodies: they were defined in BrnPhysicalTrafficManager.cpp, compiled
// through the BrnPhysicsUnity2 unity file (string read at 0x820945F0 by PhysicallyCrashTrafficCar).
#define KAC_PHYSICAL_TRAFFIC_MANAGER_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"


namespace BrnPhysics
{
namespace Vehicle
{
// DWARF BrnPhysicalTrafficManager.cpp:2214 / :2215 (namespace BrnPhysics::Vehicle). unk_82FB9350 is
// splat(flt_82009E10 == 1000.0f); its RECIP unk_82FB8B50 is built by the static-init thunk @0x82C5BCF0:
// `lvx 82FB9350 ; lfs .x ; fdivs 1.0(flt_82001C98), x ; vspltw`. SetTrafficVehicleSlammed scales the
// slam magnitude by the RECIP before clamping it to 1.
const VecFloat KVF_SLAM_MAGNITUDE_FOR_MAX_SLAM_STEER(1000.0f);
const VecFloat KVF_SLAM_MAGNITUDE_FOR_MAX_SLAM_STEER_RECIP(1.0f / KVF_SLAM_MAGNITUDE_FOR_MAX_SLAM_STEER);

// -------------------------------------------------------------------------------------------
// PhysicallyCrashTrafficCar  @0x825CAC10 (42)  -- DWARF :451
//
// The console body really does end here: it mints the crashing car's VolumeInstanceId (owner =
// TRAFFIC_VEHICLE, entity index = the traffic slot) and returns -- the tail is
// `bl SetEntityIDEntityIndex ; addi r1 ; b __restgprlr_29` with nothing in between.
// lpDeformationInterface is asserted non-null and never dereferenced. Reproduced as-is.
// -------------------------------------------------------------------------------------------
void PhysicalTrafficManager::PhysicallyCrashTrafficCar(
    u16 lu16TrafficCarIndex,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
{
    CGS_ASSERT_AT(lpDeformationInterface != 0, "NULL != lpDeformationInterface",
        KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2404 /* ARTIST 0x825CAC3C */);
    CGS_ASSERT_AT(lu16TrafficCarIndex < 20u,
        "lu16TrafficCarIndex < ku8TotalMaxNumPhysicalTraffic",
        KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2405 /* ARTIST 0x825CAC64 */);
    (void)lpDeformationInterface;

    if (GetTrafficVehicle(static_cast<s32>(lu16TrafficCarIndex))->mePhysicalTrafficState
            == E_TRAFFIC_TYPE_CRASHING)
    {
        CgsSceneManager::VolumeInstanceId lVolumeId;
        lVolumeId.muId = 0;
        lVolumeId.SetEntityIDOwner(static_cast<u8>(2));   // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
        lVolumeId.SetEntityIDEntityIndex(lu16TrafficCarIndex);
        (void)lVolumeId;
    }
}

// -------------------------------------------------------------------------------------------
// SetTrafficVehicleCrashing  @0x82636E38 (229)  -- DWARF :174
//
// Spine, in asm order:
//   0x82636E9C..EF0  three non-null asserts (mgr / veh / deform)
//   0x82636F0C       GetTrafficVehicle(idx); EARLY OUT when mePhysicalTrafficState == CRASHING
//   0x82636F30..F60  both ids lifted to GLOBAL entity ids through maTrafficEntityIDs when their
//                    owner byte is TRAFFIC_VEHICLE (the bare `lwzx` the friend declaration exists
//                    for), with the crasher's K_INVALID_ENTITY_ID passed straight through
//   0x82636F74       "Traffic entity <id> crashed into itself" tripwire
//   0x82636FFC       state = CRASHING, then mpVehicleBody->SetCrashing() (vtable +8)
//   0x8263705C       mPotentialTrafficVehicles.UnSetBit(idx)     (this + 104576)
//   0x82637060..90   inherit the CRASHER's check owner when this car has none
//   0x826370A0       PhysicallyCrashTrafficCar
//   0x826370B0       AddCrashedTrafficEvent(VolumeInstanceId((u64)globalTrafficId << 32), crasher)
//   0x8263715C       the 32-byte game event (type 63) onto VehicleOutputInterface's queue
// -------------------------------------------------------------------------------------------
void PhysicalTrafficManager::SetTrafficVehicleCrashing(
    CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrashedIntoEntityID,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
{
    CGS_ASSERT_AT(lpManagerOutputInterface != 0, "lpManagerOutputInterface", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2074);
    CGS_ASSERT_AT(lpVehicleOutputInterface != 0, "lpVehicleOutputInterface", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2075);
    CGS_ASSERT_AT(lpDeformationInterface != 0, "lpDeformationInterface", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2076);

    u16 lu16TrafficIndex = lTrafficEntityID.GetEntityIndex();   // :2080
    if (!IsTrafficVehicleCrashed(lu16TrafficIndex))             // :2083
    {
        CgsSceneManager::EntityId lRemappedTrafficEntityID = GetGlobalEntityIDFromPhysicsEntityID(lTrafficEntityID);   // :2089
        CgsSceneManager::EntityId lRemappedCrashedIntoEntityID;                                                        // :2091
        if (lCrashedIntoEntityID.IsValid())
        {
            lRemappedCrashedIntoEntityID = GetGlobalEntityIDFromPhysicsEntityID(lCrashedIntoEntityID);
        }
        else
        {
            lRemappedCrashedIntoEntityID.SetInvalid();
        }

        CGS_ASSERT_STREAM_AT(lRemappedTrafficEntityID != lRemappedCrashedIntoEntityID,
                             "Traffic entity " << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lTrafficEntityID) << " crashed into itself",
                             KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2101);

        CgsSceneManager::VolumeInstanceId lTrafficVolumeInstanceID = 0;   // :2104
        lTrafficVolumeInstanceID.SetEntityId(lRemappedTrafficEntityID);

        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(lu16TrafficIndex);   // :2108
        lpTrafficVehicle->SetPhysicalTrafficState(E_TRAFFIC_TYPE_CRASHING);
        lpTrafficVehicle->GetPhysics()->SetCrashing();                                    // vtable +8
        mPotentialTrafficVehicles.UnSetBit(lu16TrafficIndex);                             // :2113

        // The crasher's check owner is inherited when this car has none.
        if (lCrashedIntoEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)     // :2116
        {
            const PhysicalTrafficVehicle* lpCrashedIntoTraffic = GetTrafficVehicle(lCrashedIntoEntityID.GetEntityIndex());   // :2118
            if (lpCrashedIntoTraffic->HasBeenChecked() && !lpTrafficVehicle->HasBeenChecked())
            {
                lpTrafficVehicle->SetCheckOwner(lpCrashedIntoTraffic->GetCheckOwner());
            }
        }

        PhysicallyCrashTrafficCar(lu16TrafficIndex, lpDeformationInterface);               // :2127
        lpManagerOutputInterface->AddCrashedTrafficEvent(lTrafficVolumeInstanceID, lRemappedCrashedIntoEntityID);

        const PhysicalTrafficVehicle* lpCrashedTrafficVehicle = GetTrafficVehicle(lu16TrafficIndex);   // :2133
        CGS_ASSERT_AT(lpCrashedTrafficVehicle != 0, "lpCrashedTrafficVehicle != NULL", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2134);

        {
            BrnGameState::GameStateModuleIO::VehicleCrashedEvent lVehicleCrashedEvent;     // :2138
            lVehicleCrashedEvent.mCrashedEntityID = lRemappedTrafficEntityID;
            lVehicleCrashedEvent.mCrashedIntoEntityID = lRemappedCrashedIntoEntityID;
            lVehicleCrashedEvent.mbIsTraffic = true;
            lVehicleCrashedEvent.mfTrafficVehicleMass = lpCrashedTrafficVehicle->GetPhysics()->GetMass();
            lVehicleCrashedEvent.mCrashedEntityCgsId = lpCrashedTrafficVehicle->GetCgsID();
            lVehicleCrashedEvent.meActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
            lpVehicleOutputInterface->GetGameEventQueue()->AddGameEvent(lVehicleCrashedEvent);   // :2147
        }

        if (lpCrashedTrafficVehicle->HasNonBrokenJoint())                                  // :2152
        {
            s32 liJointIndex = lpCrashedTrafficVehicle->GetArticulatedJointIndex();        // :2155
            s32 liOtherHalfIndex = mArticulatedJointPool.GetIndexOfOtherHalf(              // :2158
                liJointIndex, lpCrashedTrafficVehicle->GetArticulatedVehicleType());
            SetTrafficVehicleCrashing(GetPhysicsEntityId(liOtherHalfIndex), lCrashedIntoEntityID,
                                      lpManagerOutputInterface, lpVehicleOutputInterface, lpDeformationInterface);
        }
    }
}

// -------------------------------------------------------------------------------------------
// SetTrafficVehicleChecked  @0x8262D748 (177)  -- DWARF :190
//
// The response to E_RCTIR_CHECK_TRAFFIC. Unconditional, and it runs OnChecked first (which
// latches the checking race car and arms the full body's crash state). The posted event is a
// TrafficSlammedEvent with meCrashTrafficType == Slammed(3) -- that is what the asm stores
// (`li r9,3`), NOT Checked(1): the type word distinguishes the EVENT SHAPE, not the arm.
// -------------------------------------------------------------------------------------------
void PhysicalTrafficManager::SetTrafficVehicleChecked(
    CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrasherEntityID,
    const RaceCarPhysics* lpRaceCarPhysics,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
    Vector3 lContactPointOnTraffic)
{
    CGS_ASSERT_AT(lTrafficEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
               "lTrafficEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP, 2319);
    const u16 lu16TrafficIndex = lTrafficEntityID.GetEntityIndex();
    CGS_ASSERT_AT(lu16TrafficIndex < 20u, "lu16TrafficIndex < ku8TotalMaxNumPhysicalTraffic", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2323);

    PhysicalTrafficVehicle* const lpVehicle = GetTrafficVehicle(static_cast<s32>(lu16TrafficIndex));

    lpVehicle->OnChecked(static_cast<EActiveRaceCarIndex>(lCrasherEntityID.GetEntityIndex()),
                         lpRaceCarPhysics, lContactPointOnTraffic);

    lpVehicle->mePhysicalTrafficState = E_TRAFFIC_TYPE_PHYSICAL;

    mPotentialTrafficVehicles.UnSetBit(lu16TrafficIndex);

    // An articulated car is checked as one: the other half of the joint takes the same response
    // first (same crasher, race car, interfaces and contact point). Unlike the slammed and
    // crashing responses there is no state early-out in front of this call.
    if (lpVehicle->HasNonBrokenJoint())
    {
        const s32 liJointIndex = lpVehicle->miJointIndex;   // DWARF :2340 / :2250
        const s32 liOtherHalfIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            liJointIndex, static_cast<s32>(lpVehicle->GetArticulatedVehicleType()));
        SetTrafficVehicleChecked(GetPhysicsEntityId(liOtherHalfIndex), lCrasherEntityID,
                                 lpRaceCarPhysics, lpManagerOutputInterface,
                                 lpVehicleOutputInterface, lpDeformationInterface,
                                 lContactPointOnTraffic);
    }

    // DWARF BrnPhysicalTrafficManager.cpp:2358..2363 (block locals). The CHECKED arm reads the steering side as
    // Sgn(Dot(traffic right axis, (raceCar.w + raceCar.z) - traffic.w)) (0x8262D8C4..0x8262D918).
    const Matrix44Affine lTrafficMatrix = lpVehicle->GetFullTrafficPhysics()->GetTransform();
    const Matrix44Affine lRaceCarMatrix = lpRaceCarPhysics->GetTransform();
    const Vector3 lTrafficToRaceCar = (lRaceCarMatrix.wAxis + lRaceCarMatrix.zAxis) - lTrafficMatrix.wAxis;
    const f32 lfSteerDirection = rw::math::vpu::Sgn(rw::math::vpu::Dot(lTrafficMatrix.xAxis, lTrafficToRaceCar));
    const CgsSceneManager::EntityId lRemappedTrafficEntityID = GetGlobalEntityIDFromPhysicsEntityID(lTrafficEntityID);
    const CgsSceneManager::EntityId lRemappedCrashedIntoEntityID = GetGlobalEntityIDFromPhysicsEntityID(lCrasherEntityID);

    // flt_82001DA0 == 0.5 on the steering lane; flt_82001C98 == 1.0 on the drive lane.
    lpManagerOutputInterface->AddSlammedTrafficEvent(lRemappedTrafficEntityID, lRemappedCrashedIntoEntityID,
                                                     eCrashTrafficType_Slammed,
                                                     lfSteerDirection * 0.5f,
                                                     rw::math::vpu::Sgn(lpRaceCarPhysics->GetSpeed()) * 1.0f);

}

// -------------------------------------------------------------------------------------------
// SetTrafficVehicleSlammed  @0x825EFDE8 (188)  -- DWARF :202
//
// The response to E_RCTIR_SLAM_TRAFFIC. The whole body is guarded on
// `mePhysicalTrafficState == E_TRAFFIC_TYPE_POTENTIAL` (`if (!*(result+32))` @0x825EFE94) -- a
// car that is already PHYSICAL or CRASHING is not re-slammed. No OnChecked here: a slam does not
// latch a check owner.
//
// The steering lane differs from the CHECKED arm: it is scaled by the SLAM MAGNITUDE, clamped to
// one -- `vmulfp v8, v127(magnitude), splat(unk_82FB8B50) ; vminfp v8, v8, 1.0` -- and the drive
// lane is halved (flt_82001DA0 == 0.5 into the drive slot rather than the steering slot).
// -------------------------------------------------------------------------------------------
void PhysicalTrafficManager::SetTrafficVehicleSlammed(
    CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrasherEntityID,
    const SimpleVehiclePhysics* lpRaceCarPhysics,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
    Vector3 lContactPointOnTraffic, VecFloat lvfSlamMagnitude)
{
    // The vehicle output / deformation interfaces and the contact point are only forwarded to
    // the articulated other-half recursion below.

    CGS_ASSERT_AT(lTrafficEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
               "lTrafficEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP, 2227);
    const u16 lu16TrafficIndex = lTrafficEntityID.GetEntityIndex();
    CGS_ASSERT_AT(lu16TrafficIndex < 20u, "lu16TrafficIndex < ku8TotalMaxNumPhysicalTraffic", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2231);

    PhysicalTrafficVehicle* const lpVehicle = GetTrafficVehicle(static_cast<s32>(lu16TrafficIndex));
    if (lpVehicle->mePhysicalTrafficState != E_TRAFFIC_TYPE_POTENTIAL)
        return;

    lpVehicle->mePhysicalTrafficState = E_TRAFFIC_TYPE_PHYSICAL;

    mPotentialTrafficVehicles.UnSetBit(lu16TrafficIndex);

    // An articulated car is slammed as one: the other half of the joint takes the same response
    // first. The POTENTIAL early-out at the top ends the recursion when it comes back here.
    if (lpVehicle->HasNonBrokenJoint())
    {
        const s32 liJointIndex = lpVehicle->miJointIndex;   // DWARF :2340 / :2250
        const s32 liOtherHalfIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            liJointIndex, static_cast<s32>(lpVehicle->GetArticulatedVehicleType()));
        SetTrafficVehicleSlammed(GetPhysicsEntityId(liOtherHalfIndex), lCrasherEntityID,
                                 lpRaceCarPhysics, lpManagerOutputInterface,
                                 lpVehicleOutputInterface, lpDeformationInterface,
                                 lContactPointOnTraffic, lvfSlamMagnitude);
    }

    // DWARF BrnPhysicalTrafficManager.cpp:2269..2274 (block locals). The steering lane is the signed side of the
    // traffic car's right axis (0x825EFF68..0x825EFFE0), scaled by the slam magnitude clamped to one
    // (`vmulfp v8, v127, unk_82FB8B50 ; vminfp v8, v8, 1.0` @0x825EFF98 / 0x825EFFB8).
    const Matrix44Affine lTrafficMatrix = lpVehicle->GetFullTrafficPhysics()->GetTransform();
    const Matrix44Affine lRaceCarMatrix = lpRaceCarPhysics->GetTransform();
    const Vector3 lTrafficToRaceCar = (lRaceCarMatrix.wAxis + lRaceCarMatrix.zAxis) - lTrafficMatrix.wAxis;
    f32 lfSteerDirection = rw::math::vpu::Sgn(rw::math::vpu::Dot(lTrafficMatrix.xAxis, lTrafficToRaceCar));
    lfSteerDirection *= rw::math::vpu::Min(lvfSlamMagnitude * KVF_SLAM_MAGNITUDE_FOR_MAX_SLAM_STEER_RECIP, rw::math::vpu::GetVecFloat_One());
    const CgsSceneManager::EntityId lRemappedTrafficEntityID = GetGlobalEntityIDFromPhysicsEntityID(lTrafficEntityID);
    const CgsSceneManager::EntityId lRemappedCrashedIntoEntityID = GetGlobalEntityIDFromPhysicsEntityID(lCrasherEntityID);

    // flt_82001DA0 == 0.5 on the drive lane.
    lpManagerOutputInterface->AddSlammedTrafficEvent(lRemappedTrafficEntityID, lRemappedCrashedIntoEntityID,
                                                     eCrashTrafficType_Slammed,
                                                     lfSteerDirection,
                                                     rw::math::vpu::Sgn(lpRaceCarPhysics->GetSpeed()) * 0.5f);

}

// -------------------------------------------------------------------------------------------
// TestForNearMissFreakOut  @0x82637A30 (148)  -- DWARF :386
//
// The arm taken when PredictCarCarIntersection says the two cars will NOT actually meet: a race
// car doing >= 60 mph brushing past a traffic car doing >= 15 mph makes that car crash and freak
// out. Gate ladder, in asm order:
//   0x82637AA0/AC0  both contact owners asserted (A == RACECAR, B == TRAFFIC_VEHICLE)
//   0x82637AF0      `60.0 > raceCar.mfSpeedMPH` -> RETURN
//   0x82637B30      the traffic car must be FULLY physical (SIMPLE -> RETURN)
//   0x82637B70      already crashing -> RETURN
//   0x82637BAC      `15.0 > traffic.mfSpeedMPH` -> RETURN
//   0x82637BCC      when the race car is NOT drifting (mu8DriftState == 0), the contact point
//                   must be in FRONT of the traffic car (dot with its forward axis >= 0)
//   0x82637C28      SetTrafficVehicleCrashing, then TrafficPhysics::SetFreakedOut(side, relSpeedSq)
// -------------------------------------------------------------------------------------------
void PhysicalTrafficManager::TestForNearMissFreakOut(
    CgsSceneManager::SceneManagerIO::PotentialContact lContact,
    CgsSceneManager::EntityId lTrafficPhysicsEntityID, CgsSceneManager::EntityId lRaceCarPhysicsEntityID,
    const RaceCarPhysics* lpRaceCarPhysics,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
{
    CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityIDOwner() == 1u,
               "lContact.muVolumeInstanceIdA.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 4101);
    CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityIDOwner() == 2u,
               "lContact.muVolumeInstanceIdB.GetEntityId().GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 4102);

    if (lpRaceCarPhysics->GetSpeedMPH() < 60.0f)   // :4105, 0x82092BC4
        return;

    PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(lTrafficPhysicsEntityID.GetEntityIndex());   // :4110

    if (lpTrafficVehicle->IsSimple())   // :4116
        return;

    TrafficPhysics* lpTrafficPhysics = lpTrafficVehicle->GetFullTrafficPhysics();   // :4121

    // The freak-out only fires on a traffic car that is itself moving.
    if (lpTrafficPhysics->IsCrashing() || lpTrafficPhysics->GetSpeedMPH() < 15.0f)   // :4126, 0x820047C4
        return;

    Matrix44Affine lTrafficTransform = lpTrafficPhysics->GetTransform();   // :4131
    Matrix44Affine lRaceCarTransform = lpRaceCarPhysics->GetTransform();   // :4132
    Vector3 lTrafficToContact = lContact.mPointOnB - lTrafficTransform.Pos();   // :4133

    // Unless the race car drifts, only a contact ahead of the traffic car counts.
    VecFloat lvfContactZOnTraffic = rw::math::vpu::Dot(lTrafficToContact, lTrafficTransform.At());   // :4143
    if (lpRaceCarPhysics->mu8DriftState == 0 && lvfContactZOnTraffic < rw::math::vpu::GetVecFloat_Zero())   // :4152
        return;

    SetTrafficVehicleCrashing(lTrafficPhysicsEntityID, lRaceCarPhysicsEntityID,   // :4165
                              lpManagerOutputInterface, lpVehicleOutputInterface,
                              lpDeformationInterface);

    f32 lfDirection = rw::math::fpu::Sgn<VecFloat>(rw::math::vpu::Dot(lTrafficToContact, lTrafficTransform.Right()));   // :4167
    f32 lfClosingSpeedSq = rw::math::vpu::MagnitudeSquared(lpTrafficPhysics->GetLinearVelocity() - lpRaceCarPhysics->GetLinearVelocity());

    lpTrafficPhysics->SetFreakedOut(lfDirection, lfClosingSpeedSq);   // :4174
}

}   // namespace Vehicle
}   // namespace BrnPhysics

#undef CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H
#undef CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP
