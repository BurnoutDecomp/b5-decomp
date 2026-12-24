#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleImpactConstants.h"        // KAF_SLAM_* / KAF_SHUNT_*
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"   // RaceCarPhysics (mfSlamSteering, mSlamEffect, mbContactingWall, mass/transform accessors)
#include "GameShared/GameClasses/Core/CgsAssert.h"                             // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"                                     // vpu::{Dot, Subtract, Normalize, Mult}
#include "rw/math/vpu/vector4_operation.h"                                     // vpu::Splat
#include "rw/math/fpu/scalar_operation.h"                                      // rw::math::fpu::Clamp (CalculateSlamData's fsel clamps)

#include <cmath>   // std::fabs

// These helpers live in BrnVehicleManager.cpp in the original (DWARF); ARTIST asserts with that unity
// path (string 0x82091150).
#define BRN_VEHICLEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"

// BrnPhysics::Vehicle::VehicleManager -- the car-vs-car impact HELPER family, reconstructed from
// BURNOUT_X360_ARTIST.XEX (physics mount wave B3b, 2026-08-24). These are the declared-only
// callees the takedown chain in BrnVehicleManager.cpp names at its call sites:
//
//   IsPointBetweenTwoParallelPlanes   @0x825C5660  (120B)
//   CheckForVerticalTakedownSituation @0x825C56D8  (216B)
//   CheckForGrindingAndRubbing        @0x825B5450  (208B)
//   GenerateContactSituation          @0x825B5520  (364B)
//   SendImpactMessage                 @0x825EACF0  (184B)
//   CalculateShuntData                @0x825C7880  (824B)
//   CalculateSlamData                 @0x825C7568  (792B)
//   ApplyShunt                        @0x8261A5B0  (392B)
//   ApplySlam                         @0x8261A738  (404B)
//
// Deep-member offset truth (all reached BY NAME here; console bytes for the record):
//   (idx+0x2B28)*4 == this+44192+idx*4        maeRaceCarTypes[idx]
//   this+idx*4+171684                          mafNoImpactTimeSeconds[idx]      (addis/addi -0x5857)
//   this+idx*4+171744 / +171808                mafVulnerableTimeSeconds / mafTotalVulnerableTime
//   this+idx+171716                            maiPhysicsSlamIndex[idx]         (0x29EC4)
//   this+idx+171936/171944/171952              mau8FramesSincePlayerGrindingOther /
//                                              mau8FramesSinceOtherGrindingPlayer / mabRubbingThisUpdate
//   this+172204 / +172315 / +172380            mePlayerActiveRaceCarIndex / mbIsOnlineGameMode /
//                                              meCurrentGameModeType (0x2A0AC / 0x2A11B / 0x2A15C)
//   this+161968+0x420..0x43C                   mDebugComponent.{meLastSlam*/meLastShunt*} stamps
//   car+0x10/0x40/0x50/0xE0                    mTransform(row0=Right,+0x30=Pos)/mLinearVelocity/mfMass
//   car+0x6D0 / +0x1060.z / +0x1362 / +0x13B0  mDeformableAABB / TimeWithoutTraction lane /
//                                              mbContactingWall / mLastLinearVelocity
//   car+0x1128 / +0x1404                       mSlamEffect.mi8SlamNumber / mfSlamSteering
//
// BSS splat constants, recovered from the 0x82C5Bxxx dynamic-init blob (each writer is a
// lfs + vspltw + stvx128 of a scalar literal):
//   0x82FB8280 <- splat(1.0)  [0x82C5BAA0]     0x82FB8050 <- splat(10.0)  [0x82C5B928]
//   0x82FB9F70 <- splat(0.8)  [0x82C5BAC8]     0x82FB9D10 <- splat(0.9)   [0x82C5BC50]
//   0x82FB9D20 <- splat(1.1)  [0x82C5BC78]     0x82FB9D80 <- splat(0.5)   [0x82C5B830]
//   0x82FB83A0 <- splat(5.0)  [0x82C5B858]
//
// FLAG (VMX modelling, stated once): the vrsqrtefp/vrefp + Newton-refinement cascades
// (Normalize, the mass-ratio reciprocal) are reproduced through the named vpu:: scalar/vector
// helpers, not register-for-register; every load-bearing RESULT (dot products, clamps, signs,
// table reads, store targets) is asm-pinned.

namespace BrnPhysics
{
namespace Vehicle
{
    namespace vpu = rw::math::vpu;

    f32 KAF_SLAM_SITUATION_SCALES[4]            = { 0.75f, 0.25f, 1.0f, 2.0f };   // 0x82F2A1A8
    f32 KAF_SLAM_RECOVERY_TIMES[4]              = { 5.0f, 3.0f, 5.0f, 3.0f };     // 0x82F2A1B8
    f32 KAF_SLAM_RECOVERY_TIMES_ROAD_RAGE[4]    = { 5.0f, 3.0f, 5.0f, 3.0f };     // 0x82F2A1C8
    f32 KAF_SLAM_SITUATION_VULNERABLE_TIMES[4]  = { 2.0f, 2.0f, 0.0f, 2.0f };     // 0x82F2A1D8
    f32 KAF_SHUNT_SITUATION_SCALES[4]           = { 1.0f, 1.0f, 1.5f, 2.0f };     // 0x82F2A1E8
    f32 KAF_SHUNT_SITUATION_VULNERABLE_TIMES[4] = { 2.0f, 2.0f, 2.0f, 2.0f };     // 0x82F2A1F8

    namespace
    {
        // sign with zero preserved: the X360 `fcmpu ==0 ? 0 : fsel(x, 1, -1)` idiom
        // (flt_82001C98 = 1.0 / flt_820037C8 = -1.0).
        inline f32 SignOrZero(f32 lfValue)
        {
            if (lfValue == 0.0f)
                return 0.0f;
            return (lfValue >= 0.0f) ? 1.0f : -1.0f;
        }

        // BrnVehicleManager.cpp:524: the sign with zero counted as positive (0x825C7A5C fsel).
        inline f32 SignNonZero(f32 lfValue)
        {
            return (lfValue >= 0.0f) ? 1.0f : -1.0f;
        }
    }

    // ==============================================================================================
    // IsPointBetweenTwoParallelPlanes @0x825C5660. Pure geometry, `this` unread (the X360 call
    // sites leave r3 holding scratch). Signs of the two plane-side tests: the point is between
    // the planes exactly when (planeA - point)*n and (planeB - point)*n fall on OPPOSITE sides
    // (the zero-dot case contributes sign 0, which can only "differ").
    //   NB the old declared signature (point, planeA, planeB) was FLAGGED inferred and was WRONG:
    //   the asm takes FOUR vector args -- the shared plane normal arrives in v4.
    // ==============================================================================================
    bool VehicleManager::IsPointBetweenTwoParallelPlanes(Vector3 lvPoint, Vector3 lvPlaneA,
                                                         Vector3 lvPlaneB, Vector3 lvPlaneNormal)
    {
        const f32 lfSideA = vpu::Dot(lvPlaneA - lvPoint, lvPlaneNormal);   // vmsum3fp128
        const f32 lfSideB = vpu::Dot(lvPlaneB - lvPoint, lvPlaneNormal);

        // fcmpu ==0 -> 0.0, else fsel(x, 1.0, -1.0); return signA != signB.
        return SignOrZero(lfSideA) != SignOrZero(lfSideB);
    }

    // ==============================================================================================
    // CheckForVerticalTakedownSituation @0x825C56D8. Is the contact point inside 80% of the
    // victim's deformable-AABB FOOTPRINT (fore-aft z and lateral x, in the victim's own frame)?
    // 0x82FB9F70 = splat(0.8). Four vcmpgtfp gates, each early-outs false.
    //   NB the old declared signature (lpVictim, lpOther) was FLAGGED inferred and was WRONG:
    //   the second argument is the CONTACT POINT (v1), not the other car.
    // ==============================================================================================
    bool VehicleManager::CheckForVerticalTakedownSituation(RaceCarPhysics* lpVictim,
                                                           Vector3 lvContactPoint)
    {
        // KF_VERTICAL_TAKEDOWN_BOX_OVERLAP (BrnVehicleManager.cpp:5248, 0x82FB9F70 <- splat(flt_8208F9C8)) is the 80% footprint.

        const Matrix44Affine& lrTransform = lpVictim->mTransform;                    // +0x10
        const CgsGeometric::AxisAlignedBox& lrAABB = lpVictim->GetDeformableAABB();  // +0x6D0

        const Vector3 lvOffset = lvContactPoint - lrTransform.wAxis;   // vsubfp v1 - row3

        const f32 lfForward = vpu::Dot(lvOffset, lrTransform.zAxis);   // vmsum3fp (row2)
        const f32 lfLateral = vpu::Dot(lvOffset, lrTransform.xAxis);   // vmsum3fp (row0)

        if (!(lrAABB.mMax.GetZ() * KF_VERTICAL_TAKEDOWN_BOX_OVERLAP.mV.x > lfForward))   // vcmpgtfp (max.z splat)
            return false;
        if (!(lfForward > lrAABB.mMin.GetZ() * KF_VERTICAL_TAKEDOWN_BOX_OVERLAP.mV.x))   // vcmpgtfp (min.z splat)
            return false;
        if (!(lrAABB.mMax.GetX() * KF_VERTICAL_TAKEDOWN_BOX_OVERLAP.mV.x > lfLateral))   // vcmpgtfp (max.x splat)
            return false;
        if (!(lfLateral > lrAABB.mMin.GetX() * KF_VERTICAL_TAKEDOWN_BOX_OVERLAP.mV.x))   // vcmpgtfp (min.x splat)
            return false;

        return true;
    }

    // ==============================================================================================
    // CheckForGrindingAndRubbing @0x825B5450. The player-vs-other grind/rub pre-pass: picks the
    // player side out of the response info, tests both cars' mbContactingWall latches and the
    // two struct speeds, then resets the per-car frames-since counters and raises the rubbing
    // latch on the OTHER car's slot. Returns true when a grind/rub registered this frame.
    // ==============================================================================================
    bool VehicleManager::CheckForGrindingAndRubbing(RaceCarResponseInfo* lpInfo)
    {
        const f32 KF_MIN_GRIND_SPEED = 4.0f;   // flt_8208FA0C

        // DWARF BrnVehicleManager.cpp:5647..:5649: liOtherIndex, lbPlayerContactingWall, lbOtherContactingWall (no pointer locals).
        s32  liOtherIndex;
        bool lbPlayerContactingWall;
        bool lbOtherContactingWall;
        if (lpInfo->mbRaceCarAIsPlayer)              // +0x52
        {
            lbPlayerContactingWall = lpInfo->mpRaceCarA->mbContactingWall;   // +0x24, lbz +0x1362
            lbOtherContactingWall  = lpInfo->mpRaceCarB->mbContactingWall;   // +0x28
            liOtherIndex = static_cast<s32>(lpInfo->meActiveRaceCarIndexB);   // +0x20
        }
        else if (lpInfo->mbRaceCarBIsPlayer)         // +0x53
        {
            lbPlayerContactingWall = lpInfo->mpRaceCarB->mbContactingWall;
            lbOtherContactingWall  = lpInfo->mpRaceCarA->mbContactingWall;
            liOtherIndex = static_cast<s32>(lpInfo->meActiveRaceCarIndexA);   // +0x1C
        }
        else
        {
            return false;   // neither car is the player
        }

        if (lbPlayerContactingWall && lbOtherContactingWall)
            return false;   // both against the wall -- no grind classification

        // Both struct speeds must clear the 4.0 floor (asm reads the fixed A/B slots).
        if (lpInfo->mfRaceCarASpeed < KF_MIN_GRIND_SPEED)    // +0x5C
            return false;
        if (lpInfo->mfRaceCarBSpeed < KF_MIN_GRIND_SPEED)    // +0x60
            return false;

        if (lbOtherContactingWall)
            mau8FramesSincePlayerGrindingOther[liOtherIndex] = 0;   // stbx 0 @ +171936
        if (lbPlayerContactingWall)
            mau8FramesSinceOtherGrindingPlayer[liOtherIndex] = 0;   // stbx 0 @ +171944

        mabRubbingThisUpdate[liOtherIndex] = true;                  // stbx 1 @ +171952
        return true;
    }

    // ==============================================================================================
    // GenerateContactSituation @0x825B5520. Maps the (aggressor type, victim type) pair onto the
    // EImpactSituation the slam/shunt tuning tables index. Four independent `if` ladders exactly
    // as the console emits them (each re-reads the type array), then the two range tripwires.
    // ==============================================================================================
    void VehicleManager::GenerateContactSituation(RaceCarResponseInfo* lpInfo)
    {
        lpInfo->meImpactSitutation = E_IMPACT_SITUATION_INVALID;                                        // :6626

        if (maeRaceCarTypes[lpInfo->meAggressorActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_PLAYER   // :6629
            && maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_AI)
        {
            lpInfo->meImpactSitutation = E_IMPACT_SITUATION_PLAYER_ON_AI;
        }
        if (maeRaceCarTypes[lpInfo->meAggressorActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_AI       // :6636
            && maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_PLAYER)
        {
            lpInfo->meImpactSitutation = E_IMPACT_SITUATION_AI_ON_PLAYER;
        }
        if (maeRaceCarTypes[lpInfo->meAggressorActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_AI       // :6643
            && maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_AI)
        {
            lpInfo->meImpactSitutation = E_IMPACT_SITUATION_AI_ON_AI;
        }
        if ((maeRaceCarTypes[lpInfo->meAggressorActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_PLAYER  // :6650
             && maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK)
            || (maeRaceCarTypes[lpInfo->meAggressorActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK
                && maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_PLAYER))
        {
            lpInfo->meImpactSitutation = E_IMPACT_SITUATION_NETWORK;
        }

        CGS_ASSERT_AT(lpInfo->meImpactSitutation > E_IMPACT_SITUATION_INVALID,
                   "lpInfo->meImpactSitutation > E_IMPACT_SITUATION_INVALID", BRN_VEHICLEMANAGER_CPP_FILE, 6668);   // :6668
        CGS_ASSERT_AT(lpInfo->meImpactSitutation < E_IMPACT_SITUATION_COUNT,
                   "lpInfo->meImpactSitutation < E_IMPACT_SITUATION_COUNT", BRN_VEHICLEMANAGER_CPP_FILE, 6669);     // :6669
    }

    // HasRaceCarHadRecentImpact @0x825B4EB8 is NOT here: the link flagged the duplicate --
    // its real body already lives in the mounted BrnVehicleManagerPlayerStats.cpp (identical
    // mafNoImpactTimeSeconds[idx] > 0 read; the "body unrecovered" note in the header was the
    // TENTH stale banner this campaign).

    // ==============================================================================================
    // ShouldRaceCarCrashOnCarImpact @0x825C6FF8 IS NOT HERE, AND MUST NOT BE RE-ADDED.
    //
    // The CGS_ASSERT(false) trap this file carried from 2026-08-24 until 2026-08-25 was a stop-gap
    // for a 3-argument, signature-INFERRED declaration that turned out to be an ODR FORK of a
    // function this tree already had: the real 5-argument console shape is fully bodied in
    // BrnVehicleManager_RaceCarTrafficContact.cpp:157 and was landed by the traffic wave the day
    // before. The trap's premise ("the real body takes two extra vector args the PC signature never
    // modelled") was correct; its conclusion ("so nothing can call it") was not -- the 5-arg body
    // already modelled them, and HandleRaceCarRaceCarContact was MOUNTED and calling the trap, so
    // it would have fired the instant a second race car touched the player.
    //
    // Both call-site vector builds are now decoded from asm and all four sites in
    // BrnVehicleManager.cpp call the real body. The 3-arg declaration is deleted from
    // BrnVehicleManager.h. The decode lives beside the surviving declaration there.
    // ==============================================================================================

    // ==============================================================================================
    // SendImpactMessage @0x825EACF0. Builds one ImpactEvent on the stack in field order and
    // appends it to the caller-supplied queue (a network-victim impact is reported through the
    // vehicle output interface instead of being applied locally).
    // ==============================================================================================
    void VehicleManager::SendImpactMessage(VehicleOutputInterface::ImpactEventQueue* lpImpactEventQueue,
                                           EImpactType leImpactType,
                                           EActiveRaceCarIndex leAggressorActiveRaceCarIndex,
                                           EActiveRaceCarIndex leVictimActiveRaceCarIndex,
                                           Vector3 lvDirection,
                                           f32 lfMagnitude, f32 lfDuration,
                                           f32 lfSteeringDirection, f32 lfRecoveryTime,
                                           u8 lu8Score)
    {
        CGS_ASSERT_AT(lpImpactEventQueue != 0, "lpImpactEventQueue",
                      BRN_VEHICLEMANAGER_CPP_FILE, 9145);   // li r5,0x23B9

        ImpactEvent lEvent;
        lEvent.mDirection                    = lvDirection;                    // stvx  @+0x00
        lEvent.meImpactType                  = leImpactType;                   // stw   @+0x10
        lEvent.meAggressorActiveRaceCarIndex = leAggressorActiveRaceCarIndex;  // stw   @+0x14
        lEvent.meVictimActiveRaceCarIndex    = leVictimActiveRaceCarIndex;     // stw   @+0x18
        lEvent.mfMagnitude                   = lfMagnitude;                    // stfs  @+0x1C
        lEvent.mfDuration                    = lfDuration;                     // stfs  @+0x20
        lEvent.mfSteeringDirection           = lfSteeringDirection;            // stfs  @+0x24
        lEvent.mfRecoveryTime                = lfRecoveryTime;                 // stfs  @+0x28
        lEvent.muScore                       = lu8Score;                       // stb   @+0x2C

        lpImpactEventQueue->AddEvent(lEvent);
    }

    // ==============================================================================================
    // CalculateShuntData @0x825C7880. Derives the shunt push {direction, magnitude, vulnerable
    // time, steering direction} from the contact normal, the two cars' poses/velocities/masses
    // and the impact situation.
    // ==============================================================================================
    void VehicleManager::CalculateShuntData(RaceCarResponseInfo* lpInfo,
                                            Vector3* lpImpactDirection,
                                            VecFloat* lpvfShuntMagnitude,
                                            f32* lpfVulnerabilitySeconds,
                                            f32* lpfSteeringDirection)
    {
        // DWARF's locals (:8845..:8862).
        Matrix44Affine lContactedTransform;
        EActiveRaceCarIndex leContactedActiveRaceCarIndex = lpInfo->meVictimActiveRaceCarIndex;     // +0xFC
        EActiveRaceCarIndex leAggressorActiveRaceCarIndex = lpInfo->meAggressorActiveRaceCarIndex;  // +0xF8
        const Vector3 lContactNormal = lpInfo->mpContact->mNormal;                                  // contact+0x30
        EImpactSituation leImpactSituation = lpInfo->meImpactSitutation;                            // +0x108
        const RaceCarPhysics* lpAggressorPhysics = &maRaceCarVehicles[leAggressorActiveRaceCarIndex];
        RaceCarPhysics* lpContactedPhysics = &maRaceCarVehicles[leContactedActiveRaceCarIndex];
        f32 lfVulnerabilitySeconds;
        Vector3 lImpactDirection;
        Vector3 lJoiningVector = lpContactedPhysics->GetTransform().wAxis - lpAggressorPhysics->GetTransform().wAxis;
        vpu::MaskScalar lNormalFacing = vpu::CompLessThan(vpu::Dot(lJoiningVector, lContactNormal), vpu::GetVecFloat_Zero());
        VecFloat lvfContactedMass = lpContactedPhysics->GetMass();                                  // +0xE0
        VecFloat lvfAggressorMass = lpAggressorPhysics->GetMass();
        VecFloat lvfClosingSpeed;
        VecFloat lvfShuntMagnitude;
        f32 lfSteeringDirection;
        u8 lu8RaceCarType;
        u8 lu8AggressorRaceCarType;

        CGS_ASSERT_AT(leContactedActiveRaceCarIndex != leAggressorActiveRaceCarIndex,
                   "leContactedActiveRaceCarIndex != leAggressorActiveRaceCarIndex", BRN_VEHICLEMANAGER_CPP_FILE, 8873);   // :8873
        CGS_ASSERT_AT(leImpactSituation < E_IMPACT_SITUATION_COUNT,
                   "leImpactSituation < E_IMPACT_SITUATION_COUNT", BRN_VEHICLEMANAGER_CPP_FILE, 8874);                     // :8874

        lu8AggressorRaceCarType = static_cast<u8>(maeRaceCarTypes[leAggressorActiveRaceCarIndex]);
        lContactedTransform = lpContactedPhysics->GetTransform();

        // Orient the contact normal from the aggressor toward the contacted car.
        lImpactDirection = vpu::Select(lNormalFacing, -lContactNormal, lContactNormal);

        // Project out the contacted car's up axis.
        lImpactDirection -= lContactedTransform.yAxis * vpu::Dot(lContactedTransform.yAxis, lImpactDirection);
        lImpactDirection = vpu::Normalize(lImpactDirection);

        // The closing speed along the push, scaled and weighted by the clamped mass ratio (0x82FB9D10 / 0x82FB9D20).
        lvfClosingSpeed = vpu::Dot(lImpactDirection,
                                   lpAggressorPhysics->GetLinearVelocity() - lpContactedPhysics->GetLinearVelocity());
        lvfShuntMagnitude = lvfClosingSpeed * KF_SHUNT_SPEED_SCALE
            * vpu::Clamp(lvfAggressorMass / lvfContactedMass, KVF_MIN_SHUNT_MASS_FACTOR, KVF_MAX_SHUNT_MASS_FACTOR);   // :8881

        // Steer away from the impact side.
        lfSteeringDirection = -SignNonZero(vpu::Dot(lJoiningVector, lContactedTransform.xAxis));

        if (leImpactSituation != E_IMPACT_SITUATION_INVALID)                            // :8887
        {
            lvfShuntMagnitude *= KAF_SHUNT_SITUATION_SCALES[leImpactSituation];
            lfVulnerabilitySeconds = KAF_SHUNT_SITUATION_VULNERABLE_TIMES[leImpactSituation];   // :8890

            // A boost shunt doubles the push unless the aggressor is an AI car.
            if (lpInfo->meImpactType == E_IMPACT_BOOST_SHUNT                            // :8892
                && lu8AggressorRaceCarType != BrnWorld::E_RACE_CAR_TYPE_AI)
            {
                lvfShuntMagnitude *= vpu::GetVecFloat_Two();
            }
        }
        else
        {
            lfVulnerabilitySeconds = KAF_SHUNT_SITUATION_VULNERABLE_TIMES[0];           // :8899
        }

        // Offline, no network cars, player aggressor: soften.
        if (meCurrentGameModeType == -1                                                 // :8903
            && !lpInfo->mbRaceCarBIsNetworkCar                 // +0x55
            && !lpInfo->mbRaceCarAIsNetworkCar                 // +0x54
            && lu8AggressorRaceCarType == BrnWorld::E_RACE_CAR_TYPE_PLAYER)
        {
            lvfShuntMagnitude *= vpu::GetVecFloat_Half();
            lfVulnerabilitySeconds *= (vpu::GetVecFloat_Half() * vpu::GetVecFloat_Half()).GetFloat();
        }

        lvfShuntMagnitude = vpu::Clamp(lvfShuntMagnitude, KVF_SHUNT_MIN_ACCEL, KVF_SHUNT_MAX_ACCEL);   // :8911, 0x82FB9D80 / 0x82FB83A0

        *lpImpactDirection       = lImpactDirection;                                    // :8914
        *lpvfShuntMagnitude      = lvfShuntMagnitude;                                   // :8915
        *lpfVulnerabilitySeconds = lfVulnerabilitySeconds;                              // :8916
        *lpfSteeringDirection    = lfSteeringDirection;                                 // :8917

        mDebugComponent.RecordShunt(leImpactSituation, lvfShuntMagnitude, lvfClosingSpeed);   // :8920
    }

    // ==============================================================================================
    // CalculateSlamData @0x825C7568. Derives the slam {duration, counter-slam duration, steering
    // sign, recovery time, direction, score byte, vulnerable time} from the two cars' slam
    // steering, masses and the impact situation.
    // ==============================================================================================
    void VehicleManager::CalculateSlamData(RaceCarResponseInfo* lpInfo,
                                           f32* lpfSlamDuration,
                                           f32* lpfAggressorReactionDuration,
                                           f32* lpfSteeringDirection,
                                           f32* lpfRecoveryTime,
                                           Vector3* lpSlamDirection,
                                           u8* lpuImpactScore,
                                           f32* lpfVulnerabilitySeconds)
    {
        // DWARF's locals (:8724..:8745).
        Matrix44Affine lContactedTransform;
        EActiveRaceCarIndex leContactedActiveRaceCarIndex = lpInfo->meVictimActiveRaceCarIndex;      // +0xFC
        EActiveRaceCarIndex leAggressorActiveRaceCarIndex = lpInfo->meAggressorActiveRaceCarIndex;   // +0xF8
        u8 luImpactScore = static_cast<u8>(lpInfo->muImpactScore);
        EImpactSituation leImpactSituation = lpInfo->meImpactSitutation;                             // +0x108
        const RaceCarPhysics* lpAggressorPhysics = &maRaceCarVehicles[leAggressorActiveRaceCarIndex];
        RaceCarPhysics* lpContactedPhysics = &maRaceCarVehicles[leContactedActiveRaceCarIndex];
        Vector3 lJointingVector;
        f32 lfVulnerabilitySeconds;
        f32 lfSlamDuration;
        f32 lfAggressorReactionDuration = 0.0f;
        f32 lfVictumSlamPower;
        f32 lfSteeringDirection;
        f32 lfSlamPower;
        f32 lfMassFactor;
        f32 lfRecoveryTime;
        Vector3 lContactPoint;
        Vector3 lSlamDirection;
        u8 lu8RaceCarType;
        u8 lu8AggressorRaceCarType;

        // The contacted car's next slam number, capped at 2.
        s8 li8SlamNumber = static_cast<s8>(lpContactedPhysics->mSlamEffect.mi8SlamNumber + 1 < 2             // :8745
                                           ? lpContactedPhysics->mSlamEffect.mi8SlamNumber + 1 : 2);
        lu8AggressorRaceCarType = static_cast<u8>(maeRaceCarTypes[leAggressorActiveRaceCarIndex]);           // :8749

        CGS_ASSERT_AT(leContactedActiveRaceCarIndex != leAggressorActiveRaceCarIndex,
                   "leContactedActiveRaceCarIndex != leAggressorActiveRaceCarIndex", BRN_VEHICLEMANAGER_CPP_FILE, 8760);   // :8760
        CGS_ASSERT_AT(leImpactSituation > E_IMPACT_SITUATION_INVALID,
                   "leImpactSituation > E_IMPACT_SITUATION_INVALID", BRN_VEHICLEMANAGER_CPP_FILE, 8761);                   // :8761
        CGS_ASSERT_AT(leImpactSituation < E_IMPACT_SITUATION_COUNT,
                   "leImpactSituation < E_IMPACT_SITUATION_COUNT", BRN_VEHICLEMANAGER_CPP_FILE, 8762);                     // :8762

        lContactedTransform = maRaceCarVehicles[leContactedActiveRaceCarIndex].GetTransform();
        lfSlamPower = lpAggressorPhysics->GetSlamSteering();
        lfSteeringDirection = rw::math::fpu::Sgn(lfSlamPower);

        // The aggressor's steering power, capped at 1.2 and eased: 1 - (1 - power)^4.
        lfSlamPower = rw::math::fpu::Min(lfSteeringDirection * lfSlamPower,                                // PS3 :8764
                                         1.2f /* 0x82009B84 */);
        lfSlamPower = 1.0f - lfSlamPower;                                                                    // PS3 :8766
        lfSlamPower *= lfSlamPower;                                                                          // PS3 :8767
        lfSlamPower *= lfSlamPower;                                                                          // PS3 :8768
        lfSlamPower = 1.0f - lfSlamPower;                                                                    // PS3 :8769

        lfMassFactor = rw::math::fpu::Clamp(static_cast<f32>(lpAggressorPhysics->GetMass() / lpContactedPhysics->GetMass()),
                                            0.9f /* 0x82005450 */, 1.1f /* 0x82004A1C */);

        lSlamDirection = lContactedTransform.xAxis * -lfSteeringDirection;

        lfSlamDuration = lfSlamPower * lfMassFactor * KAF_SLAM_SITUATION_SCALES[leImpactSituation];          // PS3 :8776

        // The aggressor recoils only when the contacted car steers against it.
        lfVictumSlamPower = maRaceCarVehicles[leContactedActiveRaceCarIndex].GetSlamSteering();
        if (lfSteeringDirection * lfVictumSlamPower < -0.1f /* 0x8200D530 */)                                // PS3 :8781
        {
            static f32 KF_VIC_MIN = 0.1f;                                                                    // PS3 :8783, 0x82F2A4F4
            static f32 KF_VIC_MAX = 1.0f;                                                                    // PS3 :8784, 0x82F2A4F0
            static f32 KF_VIC_SCA = 0.5f;                                                                    // PS3 :8785, 0x82F2A4F8
            lfAggressorReactionDuration =
                rw::math::fpu::Clamp(rw::math::fpu::Abs(lfVictumSlamPower * KF_VIC_SCA), KF_VIC_MIN, KF_VIC_MAX);   // PS3 :8788
        }

        // Offline, no network cars, player aggressor: soften both durations.
        if (meCurrentGameModeType == -1                                                                      // PS3 :8792
            && !lpInfo->mbRaceCarBIsNetworkCar
            && !lpInfo->mbRaceCarAIsNetworkCar
            && lu8AggressorRaceCarType == BrnWorld::E_RACE_CAR_TYPE_PLAYER)
        {
            lfAggressorReactionDuration *= 0.7f /* 0x82004C68 */;                                            // PS3 :8796
            lfSlamDuration *= 0.7f;                                                                          // PS3 :8797
        }

        if (meCurrentGameModeType == 3 || meCurrentGameModeType == 8)                                        // PS3 :8801
        {
            lfRecoveryTime = KAF_SLAM_RECOVERY_TIMES_ROAD_RAGE[leImpactSituation];                           // PS3 :8804
        }
        else
        {
            lfRecoveryTime = KAF_SLAM_RECOVERY_TIMES[leImpactSituation];                                     // PS3 :8808
        }

        lfVulnerabilitySeconds = lfSlamDuration + KAF_SLAM_SITUATION_VULNERABLE_TIMES[leImpactSituation];    // PS3 :8812

        mDebugComponent.RecordSlam(leImpactSituation, li8SlamNumber, lfSlamDuration, 0.0f, 0.0f);            // PS3 :8816

        *lpfSlamDuration              = lfSlamDuration;                                                      // PS3 :8820
        *lpfSteeringDirection         = lfSteeringDirection;
        *lpfAggressorReactionDuration = lfAggressorReactionDuration;
        *lpfRecoveryTime              = lfRecoveryTime;
        *lpuImpactScore               = luImpactScore;
        *lpfVulnerabilitySeconds      = lfVulnerabilitySeconds;
        *lpSlamDirection              = lSlamDirection;                                                      // PS3 :8826
    }

    // ==============================================================================================
    // ApplyShunt @0x8261A5B0. Calculate the shunt, then either report it over the network (the
    // victim is a NETWORK car) or apply it locally: AddShunt + AddSlam on the victim's physics,
    // the physics-slam slot bookkeeping, and (except for nudges) the vulnerability arm.
    // ==============================================================================================
    void VehicleManager::ApplyShunt(RaceCarResponseInfo* lpInfo)
    {
        Vector3  lImpactDirection;                                                                           // :5870
        VecFloat lvfShuntMagnitude;                                                                          // :5871
        f32      lfVulnerabilitySeconds;                                                                     // :5872
        f32      lfSteeringDirection;                                                                        // :5873

        CalculateShuntData(lpInfo, &lImpactDirection, &lvfShuntMagnitude, &lfVulnerabilitySeconds, &lfSteeringDirection);   // :5880

        if (maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK)        // :5882
        {
            // Report the shunt to the network victim's owner; 0xFF is the network-shunt score.
            SendImpactMessage(&lpInfo->mpVehicleOutputInterface->GetImpactEventQueue(),                      // :5894
                              lpInfo->meImpactType,
                              mePlayerActiveRaceCarIndex,
                              lpInfo->meVictimActiveRaceCarIndex,
                              lImpactDirection,
                              lvfShuntMagnitude.GetFloat(),
                              0.2f /* 0x82004744 */,
                              lfSteeringDirection,
                              1.0f /* 0x82001C98 */,
                              0xFFu);
        }
        else
        {
            s8 liAttackerIndex = static_cast<s8>(GetChainedAttackerIndex(lpInfo->meVictimActiveRaceCarIndex,   // :5898
                lpInfo->meAggressorActiveRaceCarIndex));

            // The push, then the steering slam that rides it; the slam's slot replaces the shunt's.
            maiPhysicsSlamIndex[lpInfo->meVictimActiveRaceCarIndex] =                                        // :5908
                maRaceCarVehicles[lpInfo->meVictimActiveRaceCarIndex].AddShunt(lvfShuntMagnitude, lImpactDirection,
                                                                               KVF_MAX_SHUNT_SPEED_INCREASE, liAttackerIndex);
            maiPhysicsSlamIndex[lpInfo->meVictimActiveRaceCarIndex] =                                        // :5919
                maRaceCarVehicles[lpInfo->meVictimActiveRaceCarIndex].AddSlam(mbIsOnlineGameMode, 0.2f, lfSteeringDirection,
                                                                              1.0f, liAttackerIndex);

            if (lpInfo->meImpactType != E_IMPACT_NUDGE)                                                      // :5922
            {
                mafVulnerableTimeSeconds[lpInfo->meVictimActiveRaceCarIndex] = lfVulnerabilitySeconds;       // :5925
                mafTotalVulnerableTime[lpInfo->meVictimActiveRaceCarIndex]   = lfVulnerabilitySeconds;       // :5926
            }
        }
    }

    // ==============================================================================================
    // ApplySlam @0x8261A738. Calculate the slam, then either report it over the network (the
    // victim is a NETWORK car) or apply it locally: AddSlam on the victim, the victim's slam
    // steering reset, the offline counter-slam on the aggressor, and (except trading paint)
    // the vulnerability arm.
    // ==============================================================================================
    void VehicleManager::ApplySlam(RaceCarResponseInfo* lpInfo)
    {
        Vector3 lSlamDirection;                                                                              // :8613
        f32     lfSlamDuration;                                                                              // :8614
        f32     lfAggressorReactionDuration;                                                                 // :8615
        f32     lfSteeringDirection;                                                                         // :8616
        f32     lfRecoveryTime;                                                                              // :8617
        f32     lfVulnerabilityTime;                                                                         // :8618
        u8      luImpactScore;                                                                               // :8619

        CalculateSlamData(lpInfo, &lfSlamDuration, &lfAggressorReactionDuration, &lfSteeringDirection, &lfRecoveryTime,   // :8628
                          &lSlamDirection, &luImpactScore, &lfVulnerabilityTime);

        if (maeRaceCarTypes[lpInfo->meVictimActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK)        // :8631
        {
            VehicleOutputInterface::ImpactEventQueue* lpImpactEventQueue =                                   // :8612
                &lpInfo->mpVehicleOutputInterface->GetImpactEventQueue();
            SendImpactMessage(lpImpactEventQueue,                                                            // :8643
                              lpInfo->meImpactType,
                              mePlayerActiveRaceCarIndex,
                              lpInfo->meVictimActiveRaceCarIndex,
                              lSlamDirection,
                              0.0f,                  // a slam has no push magnitude
                              lfSlamDuration, lfSteeringDirection, lfRecoveryTime,
                              luImpactScore);
        }
        else
        {
            s8 liAwardedAggressor = static_cast<s8>(GetChainedAttackerIndex(lpInfo->meVictimActiveRaceCarIndex,   // :8647
                lpInfo->meAggressorActiveRaceCarIndex));

            maiPhysicsSlamIndex[lpInfo->meVictimActiveRaceCarIndex] =                                        // :8658
                maRaceCarVehicles[lpInfo->meVictimActiveRaceCarIndex].AddSlam(mbIsOnlineGameMode, lfSlamDuration,
                                                                              lfSteeringDirection, lfRecoveryTime,
                                                                              liAwardedAggressor);
            maRaceCarVehicles[lpInfo->meVictimActiveRaceCarIndex].ClearSlamSteering();

            // Offline only: the aggressor recoils the other way.
            if (!mbIsOnlineGameMode)                                                                         // :8662
            {
                maRaceCarVehicles[lpInfo->meAggressorActiveRaceCarIndex].AddSlam(                            // :8669
                    mbIsOnlineGameMode, lfAggressorReactionDuration, -lfSteeringDirection, lfRecoveryTime,
                    static_cast<s8>(lpInfo->meVictimActiveRaceCarIndex));
            }

            if (lpInfo->meImpactType != E_IMPACT_TRADING_PAINT)                                              // :8672
            {
                mafVulnerableTimeSeconds[lpInfo->meVictimActiveRaceCarIndex] = lfVulnerabilityTime;          // :8675
                mafTotalVulnerableTime[lpInfo->meVictimActiveRaceCarIndex]   = lfVulnerabilityTime;          // :8676
            }
        }
    }

    // DWARF BrnVehicleManager.cpp:9829. ARTIST has no copy: ApplyShunt and ApplySlam expand it, each with its assert (line 9840).
    EActiveRaceCarIndex VehicleManager::GetChainedAttackerIndex(EActiveRaceCarIndex leVictimActiveRaceCarIndex,
                                                                EActiveRaceCarIndex leAggressorActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leVictimActiveRaceCarIndex != leAggressorActiveRaceCarIndex,
                   "leVictimActiveRaceCarIndex != leAggressorActiveRaceCarIndex", BRN_VEHICLEMANAGER_CPP_FILE, 9840);
        return leAggressorActiveRaceCarIndex;
    }
}
}
