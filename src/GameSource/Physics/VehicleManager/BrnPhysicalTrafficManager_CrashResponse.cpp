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
namespace
{

    // MPH -> m/s (unk_83017FE0, the same splat SimpleVehiclePhysics.h:422 already names).
    const f32 KF_CRASHRESP_MPH_TO_MPS = 0.447039992f;

    // unk_82FB8B50, recovered from the static-init thunk @0x82C5BCF0: splat(1.0f / unk_82FB9350),
    // and unk_82FB9350 is splat(flt_82009E10 == 1000.0f). SetTrafficVehicleSlammed scales the
    // slam magnitude by this before clamping it to 1.
    const f32 KF_SLAM_MAGNITUDE_SCALE = 1.0f / 1000.0f;

    // flt_820047C4 -- the near-miss freak-out only fires on a traffic car that is itself moving.
    const f32 KF_NEAR_MISS_MIN_TRAFFIC_SPEED_MPH = 15.0f;

    // flt_82002138's sibling in TestForNearMissFreakOut's first gate: the race car has to be
    // doing at least this to make anything freak out (the `60.0 > speed` early-out).
    const f32 KF_NEAR_MISS_MIN_RACECAR_SPEED_MPH = 60.0f;

    // EntityId in this tree is the packed word (BrnCommonTypes.h:28), not CgsSceneManager's
    // class -- the owner/index extractions are the same `srwi 24` / `extrwi 14,8` pair every
    // sibling body in this directory spells out.
    inline u32 EntityOwnerOf(CgsSceneManager::EntityId lEntityId) { return static_cast<u32>(lEntityId) >> 24; }
    inline u16 EntityIndexOf(CgsSceneManager::EntityId lEntityId)
    {
        return static_cast<u16>((static_cast<u32>(lEntityId) >> 10) & 0x3FFFu);
    }

    // The console's two spellings of the sign agree on every input, NaN included:
    //   the CHECKED / SLAMMED arms (0x8262D908..0x8262D914, 0x825EFFD0..0x825EFFDC and the drive
    //   lanes 0x8262D9C8..0x8262D9E4 / 0x825F0090..0x825F00A8) -- `vcmpgtfp x,0 ; vcmpgefp x,0 ;
    //   vsel(0, 1, >) ; vsel(-1, that, >=)`;
    //   the NEAR MISS (0x82637C30) -- rw::math::fpu::Sgn<VecFloat> @0x825BC920: `vcmpeqfp. 0` ->
    //   0.0 (flt_82001CC0), `vcmpgefp. 0` -> 1.0 (flt_82001C98), else -1.0 (flt_820037C8).
    // So: +1 above zero, 0 at either zero, and -1 below zero AND for a NaN, which fails both
    // compares and takes the -1 select (FX-TRAFFIC5: this helper used to return 0 for a NaN).
    // Never fold this to copysign (that would return +1 at 0).
    inline f32 SignumLane(f32 lfValue)
    {
        if (lfValue > 0.0f)  return 1.0f;
        if (lfValue >= 0.0f) return 0.0f;
        return -1.0f;
    }

    // ARTIST uses vmsum3fp and full-register add/subtract for these operations.
    inline f32 Dot3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(const Vector3& lrA, const Vector3& lrB)
    {
        return __vmsum3fp(lrA.mV, lrB.mV).x;
    }

    inline Vector3 Sub3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(const Vector3& lrA, const Vector3& lrB)
    {
        return Vector3(__vsubfp(lrA.mV, lrB.mV));
    }

    inline Vector3 Add3(const Vector3& lrA, const Vector3& lrB)
    {
        return Vector3(__vaddfp(lrA.mV, lrB.mV));
    }

    // The "which side of the traffic car did the race car come from" scalar both the CHECKED and
    // the SLAMMED arm compute, instruction-identical (0x8262D8C4..0x8262D918 /
    // 0x825EFF60..0x825EFFC0): project (raceCarPos + raceCarForward - trafficPos) onto the
    // traffic car's RIGHT axis and take its signum.
    inline f32 SteeringSideSignum(const SimpleVehiclePhysics& lrRaceCarBody,
                                  const SimpleVehiclePhysics& lrTrafficBody)
    {
        const Matrix44Affine lRaceCar = lrRaceCarBody.GetTransform();
        const Matrix44Affine lTraffic = lrTrafficBody.GetTransform();
        const Vector3 lvAhead = Add3(lRaceCar.wAxis, lRaceCar.zAxis);
        return SignumLane(Dot3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lTraffic.xAxis, Sub3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lvAhead, lTraffic.wAxis)));
    }
}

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
    CgsSceneManager::EntityId lTrafficEntityID, CgsSceneManager::EntityId lCrasherEntityID,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
{
    CGS_ASSERT_AT(lpManagerOutputInterface != 0, "lpManagerOutputInterface", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2074);
    CGS_ASSERT_AT(lpVehicleOutputInterface != 0, "lpVehicleOutputInterface", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2075);
    CGS_ASSERT_AT(lpDeformationInterface != 0, "lpDeformationInterface", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2076);

    const u16 lu16TrafficIndex = EntityIndexOf(lTrafficEntityID);

    PhysicalTrafficVehicle* lpVehicle = GetTrafficVehicle(static_cast<s32>(lu16TrafficIndex));
    if (lpVehicle->mePhysicalTrafficState == E_TRAFFIC_TYPE_CRASHING)
        return;

    const CgsSceneManager::EntityId lGlobalTrafficID =
        (EntityOwnerOf(lTrafficEntityID) == 2u) ? maTrafficEntityIDs[lu16TrafficIndex] : lTrafficEntityID;

    CgsSceneManager::EntityId lGlobalCrasherID = lCrasherEntityID;
    if (static_cast<u32>(lCrasherEntityID) != 0xFFFFFFFFu && EntityOwnerOf(lCrasherEntityID) == 2u)
        lGlobalCrasherID = maTrafficEntityIDs[EntityIndexOf(lCrasherEntityID)];

    // BrnPhysicalTrafficManager.cpp:2101 -- the console streams the id into the message.
    CGS_ASSERT_AT(static_cast<u32>(lGlobalTrafficID) != static_cast<u32>(lGlobalCrasherID),
               "Traffic entity  crashed into itself", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP, 2101);

    lpVehicle = GetTrafficVehicle(static_cast<s32>(lu16TrafficIndex));
    SimpleVehiclePhysics* const lpBody = lpVehicle->mpVehicleBody;
    lpVehicle->mePhysicalTrafficState = E_TRAFFIC_TYPE_CRASHING;
    lpBody->SetCrashing();                                     // vtable +8

    mPotentialTrafficVehicles.UnSetBit(lu16TrafficIndex);

    if (EntityOwnerOf(lCrasherEntityID) == 2u)
    {
        PhysicalTrafficVehicle* const lpCrasher =
            GetTrafficVehicle(static_cast<s32>(EntityIndexOf(lCrasherEntityID)));
        if (lpCrasher->miCheckOwner != -1 && lpVehicle->miCheckOwner == -1)
        {
            // asm: the CRASHER's own check owner is what gets latched (r4 is loaded from
            // lpCrasher+0x33 and never rewritten before the call).
            lpVehicle->SetCheckOwner(static_cast<EActiveRaceCarIndex>(lpCrasher->miCheckOwner));
        }
    }

    PhysicallyCrashTrafficCar(lu16TrafficIndex, lpDeformationInterface);

    CgsSceneManager::VolumeInstanceId lTrafficVolumeID;
    lTrafficVolumeID.muId = static_cast<u64>(static_cast<u32>(lGlobalTrafficID)) << 32;
    lpManagerOutputInterface->AddCrashedTrafficEvent(lTrafficVolumeID, lGlobalCrasherID);

    lpVehicle = GetTrafficVehicle(static_cast<s32>(lu16TrafficIndex));
    CGS_ASSERT_AT(lpVehicle != 0, "lpCrashedTrafficVehicle != NULL", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2134);
    CGS_ASSERT_AT(lpVehicle->mCgsID != 0, "mCgsID != kCGSID_NULL", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H, 438);   // BrnPhysicalTrafficVehicle.h:438

    // The 32-byte game event the console pushes at VehicleOutputInterface + 0x65F0 with type 63.
    // Field seats are the six stores at 0x826370F4..0x82637158, verbatim.
    struct TrafficCrashedGameEvent : public CgsModule::Event
    {
        u32 muGlobalTrafficID;   // +0x00
        u32 muGlobalCrasherID;   // +0x04
        u64 mCgsID;              // +0x08
        u8  mu8Crashing;         // +0x10
        f32 mfMass;              // +0x14
        s32 miReserved;          // +0x18  (`li r11,-1`)
    };
    TrafficCrashedGameEvent lEvent;
    lEvent.muGlobalTrafficID = static_cast<u32>(lGlobalTrafficID);
    lEvent.muGlobalCrasherID = static_cast<u32>(lGlobalCrasherID);
    lEvent.mCgsID            = lpVehicle->mCgsID;
    lEvent.mu8Crashing       = 1;
    lEvent.mfMass            = lpVehicle->mpVehicleBody->GetMass().GetFloat();
    lEvent.miReserved        = -1;
    lpVehicleOutputInterface->GetGameEventQueue()->AddEvent(
        reinterpret_cast<const CgsModule::Event*>(&lEvent), 63, 32);


    // An articulated car crashes as one: the other half of the joint takes the same response.
    // The CRASHING early-out at the top ends the recursion when it comes back to this half.
    if (lpVehicle->HasNonBrokenJoint())
    {
        const s32 liOtherHalfIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            lpVehicle->miJointIndex, static_cast<s32>(lpVehicle->GetArticulatedVehicleType()));
        SetTrafficVehicleCrashing(GetPhysicsEntityId(liOtherHalfIndex), lCrasherEntityID,
                                  lpManagerOutputInterface, lpVehicleOutputInterface,
                                  lpDeformationInterface);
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
    CGS_ASSERT_AT(EntityOwnerOf(lTrafficEntityID) == 2u,
               "EntityOwnerOf(lTrafficEntityID) == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP, 2319);
    const u16 lu16TrafficIndex = EntityIndexOf(lTrafficEntityID);
    CGS_ASSERT_AT(lu16TrafficIndex < 20u, "lu16TrafficIndex < ku8TotalMaxNumPhysicalTraffic", KAC_PHYSICAL_TRAFFIC_MANAGER_FILE, 2323);

    PhysicalTrafficVehicle* const lpVehicle = GetTrafficVehicle(static_cast<s32>(lu16TrafficIndex));

    lpVehicle->OnChecked(static_cast<EActiveRaceCarIndex>(EntityIndexOf(lCrasherEntityID)),
                         lpRaceCarPhysics, lContactPointOnTraffic);

    lpVehicle->mePhysicalTrafficState = E_TRAFFIC_TYPE_PHYSICAL;

    mPotentialTrafficVehicles.UnSetBit(lu16TrafficIndex);

    // An articulated car is checked as one: the other half of the joint takes the same response
    // first (same crasher, race car, interfaces and contact point). Unlike the slammed and
    // crashing responses there is no state early-out in front of this call.
    if (lpVehicle->HasNonBrokenJoint())
    {
        const s32 liOtherHalfIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            lpVehicle->miJointIndex, static_cast<s32>(lpVehicle->GetArticulatedVehicleType()));
        SetTrafficVehicleChecked(GetPhysicsEntityId(liOtherHalfIndex), lCrasherEntityID,
                                 lpRaceCarPhysics, lpManagerOutputInterface,
                                 lpVehicleOutputInterface, lpDeformationInterface,
                                 lContactPointOnTraffic);
    }

    const TrafficPhysics* const lpFull = lpVehicle->GetFullTrafficPhysics();
    const f32 lfSteeringSide = SteeringSideSignum(*lpRaceCarPhysics, *lpFull);

    const CgsSceneManager::EntityId lGlobalTrafficID =
        (EntityOwnerOf(lTrafficEntityID) == 2u) ? maTrafficEntityIDs[lu16TrafficIndex] : lTrafficEntityID;
    const CgsSceneManager::EntityId lGlobalCrasherID =
        (EntityOwnerOf(lCrasherEntityID) == 2u) ? maTrafficEntityIDs[EntityIndexOf(lCrasherEntityID)]
                                            : lCrasherEntityID;

    // flt_82001DA0 == 0.5 on the steering lane; flt_82001C98 == 1.0 on the drive lane.
    const f32 lfDriveDirection = SignumLane(lpRaceCarPhysics->GetSpeedMPH().GetFloat() * KF_CRASHRESP_MPH_TO_MPS) * 1.0f;

    lpManagerOutputInterface->AddSlammedTrafficEvent(lGlobalTrafficID, lGlobalCrasherID,
                                                     eCrashTrafficType_Slammed,
                                                     lfSteeringSide * 0.5f,
                                                     lfDriveDirection);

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

    CGS_ASSERT_AT(EntityOwnerOf(lTrafficEntityID) == 2u,
               "EntityOwnerOf(lTrafficEntityID) == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP, 2227);
    const u16 lu16TrafficIndex = EntityIndexOf(lTrafficEntityID);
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
        const s32 liOtherHalfIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            lpVehicle->miJointIndex, static_cast<s32>(lpVehicle->GetArticulatedVehicleType()));
        SetTrafficVehicleSlammed(GetPhysicsEntityId(liOtherHalfIndex), lCrasherEntityID,
                                 lpRaceCarPhysics, lpManagerOutputInterface,
                                 lpVehicleOutputInterface, lpDeformationInterface,
                                 lContactPointOnTraffic, lvfSlamMagnitude);
    }

    const TrafficPhysics* const lpFull = lpVehicle->GetFullTrafficPhysics();
    const f32 lfSteeringSide = SteeringSideSignum(*lpRaceCarPhysics, *lpFull);

    const __vector4 lvScale = Vector4(KF_SLAM_MAGNITUDE_SCALE, KF_SLAM_MAGNITUDE_SCALE,
                                       KF_SLAM_MAGNITUDE_SCALE, KF_SLAM_MAGNITUDE_SCALE).mV;
    const __vector4 lvOne = Vector4(1.0f, 1.0f, 1.0f, 1.0f).mV;
    const f32 lfMagnitude = __vminfp(__vmulfp(lvfSlamMagnitude.mV, lvScale), lvOne).x;

    const CgsSceneManager::EntityId lGlobalTrafficID =
        (EntityOwnerOf(lTrafficEntityID) == 2u) ? maTrafficEntityIDs[lu16TrafficIndex] : lTrafficEntityID;
    const CgsSceneManager::EntityId lGlobalCrasherID =
        (EntityOwnerOf(lCrasherEntityID) == 2u) ? maTrafficEntityIDs[EntityIndexOf(lCrasherEntityID)]
                                            : lCrasherEntityID;

    const f32 lfDriveDirection = SignumLane(lpRaceCarPhysics->GetSpeedMPH().GetFloat() * KF_CRASHRESP_MPH_TO_MPS) * 0.5f;

    lpManagerOutputInterface->AddSlammedTrafficEvent(lGlobalTrafficID, lGlobalCrasherID,
                                                     eCrashTrafficType_Slammed,
                                                     lfSteeringSide * lfMagnitude,
                                                     lfDriveDirection);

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

    if (KF_NEAR_MISS_MIN_RACECAR_SPEED_MPH > lpRaceCarPhysics->GetSpeedMPH().GetFloat())
        return;

    PhysicalTrafficVehicle* const lpVehicle =
        GetTrafficVehicle(static_cast<s32>(EntityIndexOf(lTrafficPhysicsEntityID)));

    CGS_ASSERT_AT(lpVehicle->mu8PhysicalType < PhysicalTrafficVehicle::E_PHYSICAL_TRAFFIC_TYPE_COUNT,
               "leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT", CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H, 382);
    if (lpVehicle->mu8PhysicalType == PhysicalTrafficVehicle::E_PHYSICAL_TRAFFIC_TYPE_SIMPLE)
        return;

    TrafficPhysics* const lpFull = lpVehicle->GetFullTrafficPhysics();
    if (lpFull->IsCrashing())
        return;
    if (KF_NEAR_MISS_MIN_TRAFFIC_SPEED_MPH > lpFull->GetSpeedMPH().GetFloat())
        return;

    const Matrix44Affine lTraffic = lpFull->GetTransform();
    const Vector3 lvContactFromTraffic = Sub3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lContact.mPointOnB, lTraffic.wAxis);

    // `lbz r8, 0x1352(r27)` == RaceCarPhysics::mu8DriftState. A drifting car skips the
    // in-front test entirely (a drift brushes past sideways).
    if (lpRaceCarPhysics->mu8DriftState == 0)
    {
        if (Dot3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lvContactFromTraffic, lTraffic.zAxis) < 0.0f)
            return;
    }

    SetTrafficVehicleCrashing(lTrafficPhysicsEntityID, lRaceCarPhysicsEntityID,
                              lpManagerOutputInterface, lpVehicleOutputInterface,
                              lpDeformationInterface);

    // rw::math::fpu::Sgn on the lateral offset, then the SQUARED relative speed. Both land in
    // the same stack slot on the console (`stvx128 v1 ; lfs f1` then `vmsum3fp ; stvx128 ; lfs f2`).
    const f32 lfSide = SignumLane(Dot3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lvContactFromTraffic, lTraffic.xAxis));
    const Vector3 lvRelative = Sub3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lpFull->GetLinearVelocity(), lpRaceCarPhysics->GetLinearVelocity());
    const f32 lfSeverity = Dot3_BRNPHYSICALTRAFFICMANAGERCRASHRESPONSE(lvRelative, lvRelative);

    lpFull->SetFreakedOut(lfSide, lfSeverity);

}

}   // namespace Vehicle
}   // namespace BrnPhysics

#undef CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H
#undef CGS_ARTIST_FILE_BRNPHYSICALTRAFFICMANAGER_CPP
