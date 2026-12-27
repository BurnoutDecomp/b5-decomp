
#define CGS_ARTIST_ABS_BRNAIDRIVER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIDriver.h"
#define CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIDriver.cpp"
#define CGS_ARTIST_FILE_BRNAICAR_H "..\\..\\..\\GameSource\\World/AI/BrnAICar.h"
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS (the mph tunables)
#include "rw/math/fpu/trig.h"                             // rw::math::fpu::DegToRad (the angle tunables)
#include "rw/math/fpu/scalar_operation.h"                 // rw::math::fpu::Cos
#include "SDKs/EATech/include/rw/math/vpu/trig.h"          // rw::math::vpu::Cos (XMVectorCos, the three cosine tunables)
#include "rw/math/vpu/vector2_operation.h"                 // vpu::Normalize / IsZero (Vector2)
#include "GameSource/World/AI/BrnAICar.h"                  // AICar (named members + accessors)
#include "GameSource/World/AI/BrnAIUtils.h"                // StepTo / Find{Signed,Unsigned}AngleBetween2DVectors
#include "GameSource/World/AI/BrnAIAggression.h"           // AIAggression (the embedded sub-machine)
#include "GameSource/World/AI/Route/BrnRacingLine.h"       // RacingLine (the embedded sub-object)
#include "GameSource/World/AI/Route/BrnRoute.h"            // Route / RouteNode (the car's route, AICar+0)
#include "GameSource/World/AI/PID/BrnPIDController.h"      // PIDController (the two embedded controllers)

#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include <vectorintrinsics.h>
#include <cmath>   // std::sqrt (de-SIMD'd 2D normalise), std::isfinite (RwMath::IsValid)

// FOLDED FROM BrnAIDriver_Update.cpp
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameSource/World/AI/BrnAICar.h"                  // AICar (named members + accessors)
#include "GameSource/World/AI/BrnAIUtils.h"                // Find{Signed,Unsigned}AngleBetween2DVectors
#include "GameSource/World/AI/BrnAIAggression.h"           // AIAggression (the embedded sub-machine)
#include "GameSource/World/AI/Route/BrnRacingLine.h"       // RacingLine
#include "GameSource/World/AI/Route/BrnRoute.h"            // Route / RouteNode
#include "GameSource/World/AI/PID/BrnPIDController.h"      // PIDController::Prepare
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficAIInterfaces.h" // BrnTraffic::BrnTrafficIO::TrafficAIEntity

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"         // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "rw/math/vpu/vector3_operation.h"                 // vpu::Magnitude / vpu::Dot
#include "rw/math/vpu/vector2_operation.h"                 // vpu::Magnitude (2-lane: GetIndexOfFurthestVehicle)
#include "rw/math/fpu/scalar_operation.h"                   // fpu::SgnNonZero (StartDrift)

#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclesteeringattribs.h"
#include <cstdlib>
#include <cmath>   // std::sqrt, std::fabs, std::isfinite

// BrnAI::AIDriver -- the STEERING + CAR-CONTROL link. This TU (BrnAIDriver.cpp + the partfile
// BrnAIDriver_Update.cpp) bodies the members that turn a navigation target (heading + desired
// speed) into the car's physics inputs (steer / throttle / brake / hand-brake + boost).
// Reconstructed store-for-store from the X360 asm; the inlined SIMD 2D-vector normalise
// (vrsqrtefp + two Newton-Raphson refine steps) and the inlined vector lerps are reversed into
// the logical scalar/Vector2 maths they implement. Every call into a collaborator is a NAMED CALL.
//
// COLLABORATOR HOMES (all committed and reached BY NAME -- this file no longer performs any
// `this + <guest offset>` reinterpret_cast):
//   * AICar (BrnAICar.h) carries every field these bodies read as a named member.
//   * The embedded sub-objects are named members of AIDriver: mSteeringFan (@0x710),
//     mPIDController / mPIDControllerDrift (@0x1B34 / @0x1B98) sit at their guest offsets;
//     RacingLine and AIAggression are embedded at their native offsets and reached
//     through GetRacingLine() / GetAggression().
//   * The car's Route is the AICar's own base (AICar::GetRoute()); node x/y come from
//     Route::GetNode(i)->GetX()/GetY().
//   * StepTo and Find{Signed,Unsigned}AngleBetween2DVectors are declared in BrnAIUtils.h and
//     bodied in BrnAIUtils.cpp / BrnAIUtils_Angles.cpp.
//
// TUNABLES: the DWARF file-scope set of BrnAIDriver.cpp (:39..:161), defined below in its order.


namespace BrnAI
{
    // ====================================================================================
    // File-scope tunables, DWARF BrnAIDriver.cpp:39..:161 (names, order, const/volatile). ARTIST
    // compiled this file second in BrnWorldAIUnity (after BrnAICar.cpp), and keeps three kinds:
    //   * statically initialised consts in the TU's .rdata, in definition order from 0x820C41B8
    //     (:44 1, :45 0.75, :51 4, :52 8, :56 0.85, :57 0.95, :58 0.75, :63 0.75, :68 25, :69 50, :76 8,
    //     :77 3, :82 1.5, :85 16, :86 75, :90 2, :91 5, :92 0.75, :96 40000, :103 0, :110 10,
    //     :116 1.1, :117 10, :119 0.9, .., :136 3 (0x820C421C), :139 1 (0x820C4220), :140 0.1,
    //     :141 0.02, :142 0.03, :152 5 (0x820C4230), :154 3). Unreferenced ones are not emitted,
    //     so the DWARF names with no slot (:61, :65, :75, :113, :123, :159..:161) have
    //     no recoverable value and are left out. Reads of a non-volatile one go to the TU's pooled
    //     copy of its value; the two volatiles are read from their own slots (0x820C41D4,
    //     0x820C420C, 0x820C4214).
    //   * the three braking angles, `DegToRad(n)` folded by the compiler into .data
    //     (0x82F3038C/90/94 = 30, 45, 90 degrees in radians);
    //   * dynamically initialised ones, written by the CRT init bank in declaration order
    //     (0x82C687C0..0x82C68B08) into .bss: `mph * CgsCore::KF_MPH_TO_MPS`, the range
    //     KF_MAX_BRAKING_ANGLE - KF_MIN_BRAKING_ANGLE (0x82C68820), the volatile DegToRad(4)
    //     (0x82C68840 stores the folded 0.0698132 at 0x8300D7AC) and three Cos(DegToRad(n))
    //     (XMVectorCos calls 0x82C68918/0x82C68968/0x82C68A18). Their readers load them from
    //     storage (e.g. UpdateStuck 0x827664C0 lfs 0x8300D818).
    // ====================================================================================
    const f32       KF_MIN_BRAKING_ANGLE         = rw::math::fpu::DegToRad(30.0f);   // :39 .data 0x82F3038C
    const f32       KF_SIGNIFICANT_BRAKING_ANGLE = rw::math::fpu::DegToRad(45.0f);   // :40 .data 0x82F30390
    const f32       KF_MAX_BRAKING_ANGLE         = rw::math::fpu::DegToRad(90.0f);   // :41 .data 0x82F30394

    const f32       KF_AI_MAX_BRAKING_SPEED_PROPORTION = 1.0f;                                   // :44 rdata 0x820C41B8
    const f32       KF_AI_MIN_BRAKING_SPEED_PROPORTION = 0.75f;                                  // :45 rdata 0x820C41BC
    const f32       KF_AI_MIN_BRAKING_SPEED            = 60.0f * CgsCore::KF_MPH_TO_MPS;         // :46 bss 0x8300D748

    const f32       KF_BOOST_TO_CLOSE_SPEED_GAP = 5.0f * CgsCore::KF_MPH_TO_MPS;                 // :48 bss 0x8300DB20

    const f32       K_PROXIMITY_CLOSE           = 4.0f;                                          // :51
    const f32       K_PROXIMITY_FAR             = 8.0f;                                          // :52
    const f32       K_PROXIMITY_SPEED_REDUCTION = 10.0f * CgsCore::KF_MPH_TO_MPS;                // :53 bss 0x8300DC34

    const f32       K_MIN_HARD_SHOULDER            = 0.85f;                                      // :56
    const f32       K_MAX_HARD_SHOULDER            = 0.95f;                                      // :57
    const f32       KF_AI_HARD_SHOULDER_PROPORTION = 0.75f;                                      // :58

    const f32       KF_BRAKING_ANGLE_RANGE = KF_MAX_BRAKING_ANGLE - KF_MIN_BRAKING_ANGLE;         // :60 bss 0x8300DC38

    volatile const f32       KF_BRAKE_DURING_DRIFT = 0.75f;                                      // :63 rdata 0x820C41D4

    const f32       K_ROAD_RAGE_SPREAD_HNG = 25.0f;                                              // :68
    const f32       K_NORMAL_SPREAD_HNG    = 50.0f;                                              // :69

    volatile const f32       KF_MAX_DRIFT_UNNECESSARY_ANGLE = rw::math::fpu::DegToRad(4.0f);     // :72 bss 0x8300D7AC

    const f32       KF_BE_KIND_AFTER_CRASH_DELAY     = 8.0f;                                     // :76
    const f32       KF_BE_KIND_AFTER_AI_DRIVEN_DELAY = 3.0f;                                     // :77

    const f32       KF_BRAKING_ANTICIPATION_TIME   = 1.5f;                                       // :82
    const f32       KF_BRAKING_MIN_LOOK_AHEAD_DIST = 16.0f;                                      // :85
    const f32       KF_BRAKING_MAX_LOOK_AHEAD_DIST = 75.0f;                                      // :86

    const f32       KF_MAX_SPEED_FOR_BEING_STUCK   = 10.0f * CgsCore::KF_MPH_TO_MPS;             // :89 bss 0x8300D818
    const f32       KF_AI_TIME_TO_START_TURNING    = 2.0f;                                       // :90
    const f32       KF_AI_TIME_FOR_BEING_STUCK     = 5.0f;                                       // :91
    const f32       KF_PLAYER_TIME_FOR_BEING_STUCK = 0.75f;                                      // :92

    const f32       KF_MAX_DIST_SQUARED_FOR_AI_AVOIDANCE = 40000.0f;                             // :96

    const f32       KF_BRAKING_START_DIFF = 20.0f * CgsCore::KF_MPH_TO_MPS;                      // :99 bss 0x8300D96C
    const f32       KF_BRAKING_MAX_DIFF   = 40.0f * CgsCore::KF_MPH_TO_MPS;                      // :100 bss 0x8300DB0C

    const f32       KF_ACCELERATION_START_DIFF = 0.0f;                                           // :103 rdata 0x820C4204
    const f32       KF_ACCELERATION_MAX_DIFF   = 20.0f * CgsCore::KF_MPH_TO_MPS;                 // :104 bss 0x8300D9A8

    const f32       KF_BOOST_UP_TO_DESIRED_SPEED_OFFSET = 50.0f * CgsCore::KF_MPH_TO_MPS;        // :107 bss 0x8300DB24

    const f32       KF_RACE_STUCK_FREE_TIME = 10.0f;                                             // :110

    volatile const f32       KF_TIME_LOOK_AHEAD_FOR_DRIFT = 1.1f;                                // :116 rdata 0x820C420C
    const f32       KF_MIN_DISTANT_LOOK_AHEAD_FOR_DRIFT   = 10.0f;                               // :117

    volatile const f32       K_DRIFT_TRIGGER = 0.9f;                                             // :119 rdata 0x820C4214
    const f32       K_MIN_DRIFT_SPEED        = 30.0f * CgsCore::KF_MPH_TO_MPS;                   // :120 bss 0x8300DBE4

    const f32       KF_TRIGGER_TURN = rw::math::vpu::Cos(rw::math::vpu::VecFloat(rw::math::fpu::DegToRad(60.0f)));   // :127 bss 0x8300D74C (init 0x82C68918: bl XMVectorCos @0x82C6893C, angle 1.0472 = 0x820C8BE4)

    const f32       KF_QUICKTURN_DROP_OUT         = rw::math::vpu::Cos(rw::math::vpu::VecFloat(rw::math::fpu::DegToRad(30.0f)));   // :129 bss 0x8300DC00 (init 0x82C68968: XMVectorCos, angle 0.523599 = 0x82020A88)
    const f32       KF_QUICKTURN_SLOWNESS_DROPOUT = 10.0f * CgsCore::KF_MPH_TO_MPS;              // :130 bss 0x8300D6FC
    const f32       KF_QUICKTURN_SLOWNESS_DROPIN  = 30.0f * CgsCore::KF_MPH_TO_MPS;              // :131 bss 0x8300D960

    // :133 has no initialiser in the bank (static on the console; dynamic on PS3, whose DWARF
    // records no value): the 1.0 in .rdata 0x820C4218 between :119 and :136, the only slot
    // there (:123 KF_MAX_DIST_SQUARED_FROM_PARAM_BEFORE_RESET, PS3 400, is unreferenced). It is
    // the throttle/brake ceiling of DoSlowTurn's two `1.0 - t` arms.
    const f32       KF_MAX_SLOW_TURN_ACCELERATION      = 1.0f;                                   // :133 rdata 0x820C4218
    const f32       KF_SLOW_TURN_SPEED                 = 20.0f * CgsCore::KF_MPH_TO_MPS;         // :134 bss 0x8300D718
    const f32       KF_SLOW_TURN_DROP_OUT              = rw::math::vpu::Cos(rw::math::vpu::VecFloat(rw::math::fpu::DegToRad(20.0f)));  // :135 bss 0x8300D710 (init 0x82C68A18: XMVectorCos, angle 0.349066 = 0x8201ED84)
    const f32       KF_SLOW_TURN_DIRECTION_CHANGE_TIME = 3.0f;                                   // :136 rdata 0x820C421C

    const f32       KF_AI_STEERING_STEP                   = 1.0f;                                // :139
    const f32       KF_PLAYER_STEERING_STEP               = 0.1f;                                // :140
    const f32       KF_PLAYER_ROLLING_START_STEERING_STEP = 0.02f;                               // :141
    const f32       KF_PLAYER_DRIVE_THRU_STEERING_STEP    = 0.03f;                               // :142

    const f32       KF_STOP_BRAKE_SPEED = 5.0f * CgsCore::KF_MPH_TO_MPS;                         // :144 bss 0x8300D984

    const f32       KF_NO_BOOST_SPEED     = 40.0f * CgsCore::KF_MPH_TO_MPS;                      // :147 bss 0x8300D81C
    const f32       KF_ALWAYS_BOOST_SPEED = 130.0f * CgsCore::KF_MPH_TO_MPS;                     // :148 bss 0x8300D750
    const f32       KF_FORCED_BOOST_SPEED = 150.0f * CgsCore::KF_MPH_TO_MPS;                     // :149 bss 0x8300D7A4

    const f32       KF_PRE_AGGRESSION_DELAY = 5.0f;                                              // :152

    const f32       KF_MINIMUM_BOOST_TIME = 3.0f;                                                // :154

    const f32       KF_BEHIND_SHUNT_MARKED_MAN_MIN_SPEED  = 90.0f * CgsCore::KF_MPH_TO_MPS;      // :156 bss 0x8300D774
    const f32       KF_BEHIND_SHUNT_MIN_SPEED_DIFFERENCE  = 10.0f * CgsCore::KF_MPH_TO_MPS;      // :157 bss 0x8300D934

    // :160..:167, rdata 0x820C4238..0x820C424C in this order (:159, :162 and :169 have no slot: no
    // X360 reader). ChooseAggressiveSteeringFan reads the slam-rivals pair (15 at 0x820C4238
    // anchored; 100 off the earlier 100 at 0x820C3FAC) and the swerving distance, and
    // ChooseRaceSteeringFan the crash ones (0.1 at 0x820C424C, 50 at 0x820C4244; the 0 offset folds).
    const f32       KF_ROAD_RAGE_MIN_SLAM_RIVALS_DISTANCE          = 15.0f;                      // :160 rdata 0x820C4238
    const f32       KF_ROAD_RAGE_MAX_SLAM_RIVALS_DISTANCE          = 100.0f;                     // :161 rdata 0x820C423C
    const f32       KF_DISTANCE_AWAY_FROM_PLAYER_TO_ALLOW_SWERVING = 5.0f;                       // :163 rdata 0x820C4240

    const f32       KF_CRASH_DISTANCE        = 50.0f;                                            // :165 rdata 0x820C4244
    const f32       KF_SCHEDULE_CRASH_OFFSET = 0.0f;                                             // :166 rdata 0x820C4248
    const f32       KF_SCHEDULE_CRASH_FACTOR = 0.1f;                                             // :167 rdata 0x820C424C

    // :171, rdata 0x820C4250 (the 6.0 UpdatePlayerTimers caps mfPlayerSlowSpeedTime with, read there
    // directly at 0x827703A8; the PID gains :2798.. follow it at 0x820C4254).
    const f32       KF_PLAYER_SLOW_SPEED_AGGRESSIVE_TIME = 6.0f;

    static inline f32 NativeVmxMadd(f32 a, f32 b, f32 c)
    {
        const __vector4 va = { a, a, a, a };
        const __vector4 vb = { b, b, b, b };
        const __vector4 vc = { c, c, c, c };
        return __vmaddfp(va, vb, vc).x;
    }

    static inline f32 NativeVmxSub(f32 a, f32 b)
    {
        const __vector4 va = { a, a, a, a };
        const __vector4 vb = { b, b, b, b };
        return __vsubfp(va, vb).x;
    }

    // ====================================================================================
    // TU-LOCAL helpers.
    // ====================================================================================

    // rw::math::fpu::Clamp<float>(x, lo, hi) exactly as the X360 inlines it -- the DecFIGS DWARF
    // lists fpu::Clamp<float> in CalculateSteeringAngle, AttemptToDriveAtDesiredSpeed,
    // ProximitySpeed and CorneringTopSpeed, and each is the same two-fsel ladder:
    //   fsubs t,lo,x ; fsel t,t,lo,x    t = (lo - x >= 0) ? lo : x   (lo == 0: `fneg ; fsel`)
    //   fsubs u,hi,t ; fsel r,u,t,hi    r = (hi - t >= 0) ? t  : hi
    // e.g. CalculateSteeringAngle 0x8277D0B8..0x8277D0C4 (lo -1.0 flt_820037C8, hi f31 == 1.0
    // flt_82001C98), AttemptToDriveAtDesiredSpeed 0x82770780..0x82770790 / 0x827707CC..0x827707DC.
    // fsel takes its THIRD operand when the test is unordered, so a NaN x passes the floor and
    // comes back as hi -- not as NaN, which is what the old `if (x < lo) ... if (x > hi) ...`
    // spelling returned (crash parity FX-AINAN2). Spelt here, in the TU, rather than through the
    // shared rw::math::fpu::Clamp, so the AI call sites keep the console form whatever that
    // shared header's spelling is.
    static inline f32 ClampFsel(f32 lfValue, f32 lfLow, f32 lfHigh)
    {
        const f32 lfFloored = ((lfLow - lfValue) >= 0.0f) ? lfLow : lfValue;
        return ((lfHigh - lfFloored) >= 0.0f) ? lfFloored : lfHigh;
    }

    // clamp(x, 0, 1) -- the fpu::Clamp<float>(x, 0.0f, 1.0f) ladder above (NaN -> 1.0).
    static inline f32 Saturate(f32 lfValue)
    {
        return ClampFsel(lfValue, 0.0f, 1.0f);
    }

    s32 AIDriver::miUpdateBehaviourPM = -1;        // DWARF BrnAIDriver.h:629; .data 0x82F30178
    s32 AIDriver::miCalculateCarControlsPM = -1;   // DWARF BrnAIDriver.h:630; .data 0x82F3017C

}

// =================================================================================================
// BrnAIDriver.cpp PARTFILE -- the Update-path callees.
//
// BrnAIDriver.cpp bodies the spine (Construct / SetAICar / Prepare / Update / UpdateBehaviour /
// UpdateSteeringAngle / CalculateSteeringAngle / CalculateCarControls / ComputeRouteDirection /
// GetTargetPosition / AttemptToDriveAtDesiredSpeed / CorneringTopSpeed / ProximitySpeed /
// ChooseRaceSteeringFan / SetDrivingFanBiases / IsInvulnerable / IsOnStartLine). This file bodies
// everything that spine calls. The DWARF tunables are defined at the top of the file; nothing here duplicates a
// symbol from the other (one body per symbol -- LNK2005 checked).
//
// THE KEYSTONE'S CALLEE ORDER -- BrnAI::AIDriver::Update @0x8279AEB0, with the asm address of each
// call. Register map from the asm + AIModule::UpdateDrivers @0x8279B334:
//   r3 = this, f1 = lfTimeStep, r4 = SKIPPED (f1's GPR slot, PPC float-arg rule),
//   r5 = (slot == AIModule::miLineUpdateTokenCounter), v1 = player car position,
//   r6 = lpPlayerCar, r7 = mbDoInRangeCatchup, r8 = &AIModule::mRandom.
//
//   0x8279AEE8  if (!mbIsActive (0x1D69) || !lpPlayerCar) -> clear the 8 control fields, return
//   0x8279AF00  UpdatePlayerTimers(dt, lpPlayerCar)                        @0x82770320  [this file]
//   0x8279AF08  SetDrivingFanBiases(lpPlayerCar)                           @0x82770428  [spine]
//   0x8279AF10  if (mRacingLine.mbIsInitialised (0x1AF0)):
//   0x8279AF18    AICar::GetPosition(mpCar); BrnMath::Flatten
//   0x8279AF40    mRacingLine.mbCentreLineHereKnown (0x1AF1) =
//                   RacingLineGenerator::GetCentreCentreLineHere(this+0x1B30, this+0xF20,
//                                                                this+0x1B00, this+0x1B10)
//                 else mbCentreLineHereKnown = 0                                        [A6 gate]
//   0x8279AF60  if (mpCar->mbIsCrashing (0x1542)):
//   0x8279AF74      UpdateBehaviour(dt)                                    @0x8279A680  [spine]
//   0x8279AF84      mfInvulnerableTime (0x1D0C) = 2.0
//                 else:
//   0x8279AF9C      if (mfInvulnerableTime > 0) mfInvulnerableTime -= dt
//   0x8279AFB8      m2DCarPos (0x1CD0) = 2D(mpCar->GetPosition())
//   0x8279AFD8      mfCarSpeed (0x1D00) = mpCar->GetSpeed()
//   0x8279AFEC      if (mpCar->mbIsInAir (0x1541)) { clear the 8 control fields;
//   0x8279B020                                       UpdateSteeringAngle(0.0) }          [spine]
//                   else:
//   0x8279B03C        CalcDistanceFromPlayer(v1 = player position)         @0x8276E1C8  [this file]
//   0x8279B044        InitialiseRacingLine()                               @0x82792DF0  [this file]
//   0x8279B054        UpdateBehaviour(dt)                                  @0x8279A680  [spine]
//   0x8279B070        if (mbIsRacingLineInitialised (0x1D68)) {
//   0x8279B07C          if (!mbCurrentRouteComplete (0x1D6A)) GenerateRacingLine(dt) @0x8277C4E8 [this file]
//   0x8279B090          if (mbIsRacingLineInitialised) UpdateBrakingAnticipationData() @0x827964C0 [this file]
//                     }
//   0x8279B0A8        CalculateCarControls(dt, v1, r7, r8)                 @0x827998C0  [spine]
//   0x8279B0C4        assert(RwMath::IsValid(mfSteeringAngle))  (:823)
//
// and from there:
//   CalculateCarControls -> CalculateDesiredSpeed @0x827934C0 -> HardShoulderSpeed @0x827930B8
//                                                              -> ProximitySpeed   @0x82770800
//                                                              -> CorneringTopSpeed @0x8277D0F0
//                                                              -> SteeringFan::GetSpeedRatio @0x82779B90
//                        -> DoDrivingBehaviour @0x82799660 -> CalculateSteeringAngle @0x8277CD18
//                                                          -> CheckForSpeedMatch @0x82793020
//                                                          -> AttemptToDriveAtDesiredSpeed @0x827706D8
//                                                             -> CheckForBoosting @0x827705E0
//                                                          -> EstimateNeedForDrifting @0x82793438
//                                                          -> Determine180Turn @0x8277C758
//                                                          -> StartDrift @0x8277C870
//                                                          -> AttemptToDriveAtDesiredSpeedInDrift @0x8277C8E0
//                                                          -> DetermineDriftSteeringAngle @0x827931D0
//                        -> DoSlowTurn @0x8277CA88
//   UpdateBehaviour      -> UpdateStuck @0x82766440 -> (IsStuck @0x82766670 is called by AIModule)
//                        -> UpdateQuickTurn @0x8278B100 / DoSlowTurnBehaviour @0x8277C968
//                        -> AIAggression::Update
//
// FOUR of these have NO IDA export (.ida-exports has no .json and names.tsv has no row); their
// bodies below were read straight from the image bytes with capstone, and each carries its address
// range in the banner: CalculateDesiredSpeed @0x827934C0..0x82793560, DoDrivingBehaviour
// @0x82799660..0x827998BC, UpdateBrakingAnticipationData @0x827964C0..0x827965E4 and
// CalcDistanceFromPlayer @0x8276E1C8..0x8276E26C.
// =================================================================================================

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIDriver.cpp".


namespace BrnAI
{
    // ====================================================================================
    // IsInvulnerable @0x82765740
    //
    // Whether the AI car is currently protected from takedowns. Asserts mpCar is bound. When the
    // car is BEHIND the player (meRelativeLocation < 2 -- E_RELATIVE_BEHIND_* == 0/1): invulnerable
    // if it is more than 30m away OR the invuln timer is still positive. When AHEAD of the player
    // (meRelativeLocation >= 2): invulnerable only while the invuln timer is positive. The X360
    // tests meRelativeLocation for exact ==1 / ==0 (both branch to the distance arm), which is the
    // Hex-Rays `< 2u` form.
    // ====================================================================================
    // IsInvulnerable @0x82765740 is header-inline (BrnAIDriver.h, DWARF h:331 / assert :930).

    // ====================================================================================
    // IsOnStartLine @0x82765800
    //
    // Whether the AI car is sitting on the start line. Returns false when no car is bound. Asserts
    // the car is not INACTIVE (a start-line query on a dead car is a logic error), then returns the
    // car's own on-start-line flag (car+0x1547).
    // ====================================================================================
    bool AIDriver::IsOnStartLine()
    {
        if (mpCar)
            return GetCar()->IsOnStartLine();   // Assert and direct bool load at 0x8276581C..0x82765848.

        return false;
    }

    // ================================================================================
    // CalcDistanceFromPlayer @0x8276E1C8 .. 0x8276E26C  (NO IDA export -- image bytes)
    //
    // mfDistanceToPlayer = |mpCar->GetPosition() - lPlayerCarPosition| (the vrsqrtefp + 2 refine
    // magnitude idiom, with the vsel that yields 0 for a zero-length delta).
    // ================================================================================
    void AIDriver::CalcDistanceFromPlayer(Vector3 lPlayerCarPosition)
    {
        // No local: ARTIST subtracts straight off GetPosition's returned temporary (lvx128 0(r3)).
        mfDistanceToPlayer = rw::math::vpu::Magnitude(mpCar->GetPosition() - lPlayerCarPosition);   // stfs 0x1D08
    }

    // ====================================================================================
    // Construct @0x82792B70
    //
    // Zero/seed the controller block at allocation: clears the stuck/distance/desired/top-speed
    // scalars, sets the invuln + finish-line-state timers to -1.0, NULLs mpCar, clears every
    // control output + flag, zeroes SIX 2D steering vectors (mFinalFacing@0x1CC0 is NOT cleared)
    // and constructs the embedded
    // AIAggression sub-machine (the X360 also registers two PerfMon timers once; that diagnostic
    // is presentation-only and intentionally omitted from this slice).
    // ====================================================================================
    void AIDriver::Construct()
    {
        // Statement order of the PS3 line table (BrnAIDriver.cpp :194..:223; DecFIGS 0x9BAEC4).
        mpCar             = 0;    // 0x1CE0  :194
        mbIsRacingLineInitialised = 0;      // 0x1D68  :195
        mbIsActive            = 0;          // 0x1D69  :196
        mbCurrentRouteComplete = 0;         // 0x1D6A  :197
        miCurrentRacingLineNodeIndex = 0;   // 0x1D60  :201
        mfStuckTime           = 0.0f;       // 0x1D04
        mfDistanceToPlayer    = 0.0f;       // 0x1D08  :203
        mfInvulnerableTime    = -1.0f;      // 0x1D0C  :204
        mfDesiredSpeed        = 0.0f;       // 0x1D10  :205
        mfStartLineWheelSpinTime = -1.0f;   // 0x1D20 (stfs flt_820037C8)  :206

        // X360 zeroes SIX 2D vectors via stvx (r10=0x1C70, r9=0x1C80, r8=0x1C90, r7=0x1CA0,
        // r6=0x1CB0, r5=0x1CD0). mFinalFacing @0x1CC0 is deliberately NOT cleared here.
        mSteeringTargetVector.SetZero();    // 0x1C70
        mTargetRacingLinePos.SetZero();     // 0x1C80
        mTargetRoadDir.SetZero();           // 0x1C90
        mBrakingAnticipationPos.SetZero();  // 0x1CA0
        mBrakingRoadDir.SetZero();          // 0x1CB0
        m2DCarPos.SetZero();                // 0x1CD0

        mfCarSpeed            = 0.0f;       // 0x1D00  :217
        mfAngleToBrakingTarget = 0.0f;      // 0x1CFC  :219
        mfPlayerSlowSpeedTime = 0.0f;       // 0x1D58  :220
        ClearAIControls();                  // 0x1D28/2C/18/30/66/6B/64/65 (header :458)
        mfSteeringAngle       = 0.0f;       // 0x1D24  :223 (ARTIST 0x82792C0C inline)

        GetAggression()->Construct(this);   // mAggression.Construct(this) (the host-side member)

        if (miUpdateBehaviourPM == -1)
        {
            miUpdateBehaviourPM = CgsDev::PerfMonCpu::AddMonitor("Driver, Update behaviour", CgsDev::E_PMP_7, false, 3.0f /* 0x820C4154 */, true);
            miCalculateCarControlsPM = CgsDev::PerfMonCpu::AddMonitor("Driver, Calculate car controls", CgsDev::E_PMP_7, false, 3.0f /* 0x820C4154 */, true);
        }
    }

    // ====================================================================================
    // Prepare @0x82792CA8
    //
    // Per-race-entry init: store the sections-data pointer + active-car index, reset the
    // attrib-sys values, clear the per-race timers/flags/nearby-vehicle count/drift state, clear
    // the racing-line section cache, draw this driver's centre-line-ahead threshold from the
    // supplied Random (AIModule::mRandom, &AIModule+294784 from AIModule::Prepare @0x82798070)
    // into the embedded RacingLine, and prepare the embedded SteeringFan.
    // ====================================================================================
    void AIDriver::Prepare(AISectionsData* lpSectionsData, s32 leRelatedActiveCarIndex,
                           CgsNumeric::Random* lpRandom)
    {
        mpSectionsData = lpSectionsData;                                   // PS3 :252
        ResetAttribSysValues();                                            // :254
        SetRelatedActiveCarIndex(leRelatedActiveCarIndex);
        ClearNearbyVehicles();                                             // :256
        SetPerpendicularTarget(0.0f);
        DontDrift();                                                       // :264
        SetDriftState(E_DRIFT_STATE_NORMAL_DRIVING);                       // :265

        GetRacingLine().ClearSectionCache();                               // :269
        GetRacingLine().SetInitialised(false);
        GetRacingLine().mbCentreLineHereKnown = false;                     // :271

        // :274, the draw picks a spot between KF_CENTRE_LINE_AHEAD_CLOSE (0x820C3DDC) and _FAR (0x820C3DE0). The only other
        // writer is AICar::OnModeStart's player-only pair (0x8277BEBC / 0x8277BEC4), the only reader is
        // SteeringFan::IncludeCentreLineTracking (0x82786D00 / 0x82786D04).
        GetRacingLine().SetCentreLineAhead(rw::math::vpu::Lerp(KF_CENTRE_LINE_AHEAD_CLOSE, KF_CENTRE_LINE_AHEAD_FAR, lpRandom->RandomFloat()));

        mActiveRouteTimeStamp = 0;                                         // :276
        mSteeringFan.Prepare();                                            // :278

        mfBoostTimeRemaining      = 0.0f;                                  // :280
        mbBoosting                = 0;                                     // :281
        mfPlayerTimeSinceCrash    = 0.0f;                                  // :283
        mfPlayerTimeSinceAIDriven = 0.0f;                                  // :284
        mfPlayerSlowSpeedTime     = 0.0f;                                  // :285
        SetAggressionVictimCar(NULL);
        SetAggressionVictim(-1);
    }

    // ================================================================================
    // UpdatePlayerTimers @0x82770320
    //
    // Three per-frame timers about the PLAYER, kept on this driver:
    //   mfPlayerSlowSpeedTime  -- climbs (capped at 6 s) while the player is slower than THIS
    //                             car's "decent" speed and is not protected; decays to 0 otherwise
    //                             (the two fsel pairs @0x827703B0 / @0x827703C0 are min/max).
    //   mfPlayerTimeSinceCrash -- 0 while the player is crashing, else += dt.
    //   mfPlayerTimeSinceAIDriven -- += dt while the player car is AI-driven, else 0.
    // With no player car both "time since" timers are zeroed and nothing else runs.
    // ================================================================================
    void AIDriver::UpdatePlayerTimers(f32 lfTimeStep, AICar* lpPlayerCar)
    {
        if (lpPlayerCar == 0)
        {
            mfPlayerTimeSinceCrash    = 0.0f;   // 0x1D34
            mfPlayerTimeSinceAIDriven = 0.0f;   // 0x1D38
            return;
        }

        // 0x82770378 `fcmpu playerSpeed, decent ; bge` -> the decay arm WITHOUT asking
        // IsPlayerProtected. bge is bc 4,lt: taken on >= AND on unordered, so only an ordered
        // `speed < decent` gets as far as the protection test (FX-AINAN2; `>=` sent a NaN on).
        // No locals: DWARF BrnAIDriver.cpp:440 lists none for this function (D18: the named
        // speed locals swapped the timer fadds operands).
        if (!(lpPlayerCar->GetSpeed() < mpCar->GetDecentSpeed()) || IsPlayerProtected(lpPlayerCar))
        {
            // decay, floored at 0 (fsel f0, f0, f0, 0.0)
            mfPlayerSlowSpeedTime = rw::math::fpu::Max(mfPlayerSlowSpeedTime - lfTimeStep, 0.0f);
        }
        else
        {
            // climb, capped at 6 s (fsel f0, (sum - 6.0), 6.0, sum); DWARF calls fpu::Max then fpu::Min
            mfPlayerSlowSpeedTime = rw::math::fpu::Min(mfPlayerSlowSpeedTime + lfTimeStep, KF_PLAYER_SLOW_SPEED_AGGRESSIVE_TIME);
        }

        if (lpPlayerCar->IsCrashing())              // lbz 0x1542
            mfPlayerTimeSinceCrash = 0.0f;
        else
            mfPlayerTimeSinceCrash = mfPlayerTimeSinceCrash + lfTimeStep;

        if (lpPlayerCar->mbIsDrivenByPlayer)        // lbz 0x154A
            mfPlayerTimeSinceAIDriven = mfPlayerTimeSinceAIDriven + lfTimeStep;
        else
            mfPlayerTimeSinceAIDriven = 0.0f;
    }

    // ================================================================================
    // DoRoundRobinWork @0x82796340
    //
    // The AIModule hands each active driver a slice of the per-frame line work:
    //   E_ROUND_ROBIN_FAN (0): one full SteeringFan::UpdateWeightings pass, worth 1 unit;
    //   E_ROUND_ROBIN_HNG (1): up to FOUR RacingLineGenerator::SpreadHNGBackOneStep steps,
    //                          stopping early when the spread reports it is done; the return is
    //                          the number of steps actually taken (the loop counts BEFORE the
    //                          break, so a finished spread contributes 0).
    // ================================================================================
    // DWARF locals: liIterations (cpp:360) for the whole body; liRepeatSpread (:364) and the
    // const KI_STEPS_PER_FRAME (:366) in the HNG block. The FAN pass counts as one iteration:
    // ARTIST returns `li r3,1` after UpdateWeightings (0x827963BC).
    s32 AIDriver::DoRoundRobinWork(ERoundRobinType leType)
    {
        s32 liIterations = 0;

        if (leType == E_ROUND_ROBIN_HNG)
        {
            const s32 KI_STEPS_PER_FRAME = 3;   // `cmpwi 3 / ble` at 0x82796388: up to four steps
            for (s32 liRepeatSpread = 0; liRepeatSpread <= KI_STEPS_PER_FRAME; ++liRepeatSpread)
            {
                if (mRacingLineGenerator.SpreadHNGBackOneStep(&GetRacingLine()))
                    break;
                ++liIterations;
            }
        }
        else if (leType == E_ROUND_ROBIN_FAN)
        {
            // X360: UpdateWeightings(this+1808 == mSteeringFan, mpCar (0x1CE0), this+3872 ==
            // mRacingLine, this+6960 == mRacingLineGenerator, this == &mNearbyVehicles,
            // *(this+7408) == meAggressionVictim (0x1CF0)).
            mSteeringFan.UpdateWeightings(mpCar, &GetRacingLine(), &mRacingLineGenerator,
                                          GetNearbyVehicles(),
                                          static_cast<EGlobalRaceCarIndex>(meAggressionVictim));
            ++liIterations;
        }

        return liIterations;
    }

    // DWARF BrnAIDriver.cpp:401; no ARTIST copy, inlined everywhere.
    AIAggression* AIDriver::GetAggression()
    {
        return &mAggression;
    }

    // ================================================================================
    // IsPlayerProtected @0x827660C8
    //
    // "Leave the player alone for now." Two arms, both keyed on the player's
    // mbIsDrivenByPlayer and on THIS car's mfRaceTimer (car+0x14FC):
    //   * early-out FALSE when the player is a ROAD-RAGE-style route finder (meRouteFindingStyle
    //     == 2), this car is still in the first 5 s of its race, and the player car is NOT
    //     AI-driven -- i.e. a human player at the start of a road rage IS fair game;
    //   * otherwise protected while the player car is not AI-driven, or this car is still in its
    //     first 5 s, or the player crashed less than 8 s ago, or has been AI-driven for under 3 s.
    // ================================================================================
    bool AIDriver::IsPlayerProtected(AICar* lpPlayerCar)
    {
        if (lpPlayerCar->IsInRoadRage())                                                       // PS3 :419
        {
            if (mpCar->mfRaceTimer < KF_PRE_AGGRESSION_DELAY && !lpPlayerCar->mbIsDrivenByPlayer)   // :423, :427
                return false;
        }

        if (!lpPlayerCar->mbIsDrivenByPlayer)                                                  // :435
            return true;

        if (mpCar->mfRaceTimer < KF_PRE_AGGRESSION_DELAY)                                      // :440
            return true;

        if (mfPlayerTimeSinceCrash < KF_BE_KIND_AFTER_CRASH_DELAY)                             // :446
            return true;

        if (mfPlayerTimeSinceAIDriven < KF_BE_KIND_AFTER_AI_DRIVEN_DELAY)                      // :452
            return true;

        return false;
    }

    // ================================================================================
    // ChooseAggressiveSteeringFan @0x82766150
    //
    // The bias-mode ladder for an AGGRESSIVE route-finding style (ROAD_RAGE / MARKED_MAN). Every
    // "% 2" / "% 3" below is the console's own opponent-index stagger, which keeps the pack from
    // all attacking on the same frame (the asm spells them as the mulhw/subfe reciprocal idioms).
    // ================================================================================
    EBiasMode AIDriver::ChooseAggressiveSteeringFan(AICar* lpPlayerCar)
    {
        CGS_ASSERT_AT(lpPlayerCar != 0, "lpPlayerCar", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 493);   // :493

        // The player is crashing and this car drew an odd opponent index -> pile in.
        if (lpPlayerCar->IsCrashing() && (mpCar->miOpponentIndex % 2) != 0)                    // PS3 :496
            return eBiasMode_Slam;

        if (IsPlayerProtected(lpPlayerCar)                                                     // :502
            && (mpCar->mfBuzzDistanceToPlayer < 10.0f || mpCar->meRelativeLocation == E_RELATIVE_BEHIND_APPROACHING))
            return eBiasMode_Race;

        if (mpCar->meRelativeLocation == E_RELATIVE_BEHIND_APPROACHING
            || mpCar->meRelativeLocation == E_RELATIVE_INFRONT_APPROACHING)                    // :509
        {
            // 0x82766220 `fcmpu slowTime, 6.0 ; blt -> skip`: taken only on an ordered <, so a
            // NaN slow-speed time is considered (FX-AINAN2; `>=` skipped it).
            if (!(mfPlayerSlowSpeedTime < KF_PLAYER_SLOW_SPEED_AGGRESSIVE_TIME)
                && mpCar->GetSpeed() > lpPlayerCar->GetSpeed() + KF_BEHIND_SHUNT_MIN_SPEED_DIFFERENCE)   // :514
                return mpCar->mfBuzzDistanceToPlayer < 10.0f ? eBiasMode_SlamDangerous : eBiasMode_Slam;

            if (mpCar->IsInMarkedMan() && lpPlayerCar->GetSpeed() < KF_BEHIND_SHUNT_MARKED_MAN_MIN_SPEED)   // :521
                return mpCar->mfBuzzDistanceToPlayer < 10.0f ? eBiasMode_SlamDangerous : eBiasMode_Slam;
        }

        if (mpCar->meRelativeLocation == E_RELATIVE_INFRONT_APPROACHING)                       // :530
            return eBiasMode_Race;

        if (mpCar->meRelativeLocation == E_RELATIVE_INFRONT_SEPARATING
            && mpCar->mfBuzzDistanceToPlayer > KF_DISTANCE_AWAY_FROM_PLAYER_TO_ALLOW_SWERVING) // :536
        {
            if (mpCar->IsInMarkedMan())                                                        // :540
                return eBiasMode_Race;
            if (mpCar->mfBuzzDistanceToPlayer > KF_ROAD_RAGE_MAX_SLAM_RIVALS_DISTANCE)         // :546
                return eBiasMode_Race;
            if (mpCar->mfBuzzDistanceToPlayer > KF_ROAD_RAGE_MIN_SLAM_RIVALS_DISTANCE)         // :550
                return (mpCar->miOpponentIndex % 3) != 0 ? eBiasMode_SlamRivals : eBiasMode_Race;   // andi. r3, r11, 5
            return (mpCar->miOpponentIndex % 2) != 0 ? eBiasMode_HitOncoming : eBiasMode_Race;      // rlwinm r3, r11, 0,29,30
        }

        return eBiasMode_Race;                                                                 // :564
    }

    // ====================================================================================
    // ChooseRaceSteeringFan @0x82766370
    //
    // Pick the SteeringFan bias mode for RACE mode from the car's mode/relative state. Returns 0
    // (default) unless: the route-finding style is non-default (!=3 and !=0), the relative-location
    // is neither 0 nor 1, and a positive schedule gate puts the car ahead within
    // clamp(gate*0.1, 0, 1)*50 -> 1 (overtake bias); else if the relative-location is 3 and
    // (opponentIndex % 3) != 0 -> 5; else 0.
    // ====================================================================================
    EBiasMode AIDriver::ChooseRaceSteeringFan(AICar* lpPlayerCar)
    {
        (void)lpPlayerCar;   // ARTIST passes the player's car on (0x827705B8 keeps r4) and never reads it

        if (mpCar->IsInPursuit() || mpCar->IsInFreeRoam())                                     // PS3 :594
            return eBiasMode_Race;

        // asm @0x8276638C/0x82766394: two exact equality tests (==1, ==0), not a relational compare.
        if (mpCar->meRelativeLocation == E_RELATIVE_BEHIND_SEPARATING
            || mpCar->meRelativeLocation == E_RELATIVE_BEHIND_APPROACHING)                     // :600
            return eBiasMode_Race;

        if (mpCar->mafScheduleOffsets[E_GRAPH_TYPE_AHEAD] > 0.0f)                                                   // :607
        {
            const f32 lfCrashFactor = rw::math::vpu::Clamp(
                (mpCar->mafScheduleOffsets[E_GRAPH_TYPE_AHEAD] - KF_SCHEDULE_CRASH_OFFSET) * KF_SCHEDULE_CRASH_FACTOR, 0.0f, 1.0f);   // :609
            if (mpCar->mfDistanceAheadOfPlayer > 0.0f
                && mpCar->mfDistanceAheadOfPlayer < lfCrashFactor * KF_CRASH_DISTANCE)         // :611
                return eBiasMode_RaceDangerous;
        }

        if (mpCar->meRelativeLocation == E_RELATIVE_INFRONT_SEPARATING && (mpCar->miOpponentIndex % 3) != 0)   // :619
            return eBiasMode_SlamRivals;

        return eBiasMode_Race;
    }

    // ====================================================================================
    // SetDrivingFanBiases @0x82770428
    //
    // Select + weight the SteeringFan contributors for the car's current mode. Priority ladder
    // (each rung sets a bias-mode constant on the fan):
    //   - player-driven-AI-not-this, forced-standard or behaviour 2 -> bias 8;
    //   - behaviour 1                                                -> bias 4;
    //   - else by the aggression-machine state (this+0x1C00): state 3 & player NOT protected ->
    //     bias 2; state 13 -> bias 9; otherwise choose aggressive vs race fan from the car's
    //     route-finding style (style 2 or 6 -> aggressive, else race) and SetBiasMode with it.
    // ====================================================================================
    void AIDriver::SetDrivingFanBiases(AICar* lpPlayerCar)
    {
        if (mpCar->IsPlayerCar() && !mpCar->mbIsDrivenByPlayer
            && (mpCar->ForceStandardRoute() || mpCar->meBehaviour == 2))                       // PS3 :639..:645
        {
            mSteeringFan.SetBiasMode(eBiasMode_DontCentreWithinHNG);
        }
        else if (mpCar->meBehaviour == 1)                                                      // :656
        {
            mSteeringFan.SetBiasMode(eBiasMode_CloseToPlayer);
        }
        else if (GetAggression()->GetAggressionState() == E_AI_AGGRESSION_STATE_ATTACK_SLAM
                 && !IsPlayerProtected(lpPlayerCar))                                           // :661
        {
            mSteeringFan.SetBiasMode(eBiasMode_Slam);
        }
        else if (GetAggression()->GetAggressionState() == E_AI_AGGRESSION_STATE_VEER_EXTREME)  // :665
        {
            mSteeringFan.SetBiasMode(eBiasMode_VeerAwayFromPlayer);
        }
        else if (mpCar->IsInAggressiveGameMode())                                              // :669
        {
            mSteeringFan.SetBiasMode(ChooseAggressiveSteeringFan(lpPlayerCar));
        }
        else
        {
            mSteeringFan.SetBiasMode(ChooseRaceSteeringFan(lpPlayerCar));   // :675
        }
    }

    // ====================================================================================
    // Update @0x8279AEB0  -- the per-frame spine.
    //
    // Gate: only run when mbIsActive && a valid player car was supplied; otherwise clear the four
    // control outputs + their flags and bail. When active: refresh the player timers + choose/bias
    // the SteeringFan; (if the racing line is generating) sample the centre-line; if the car is
    // crashing, just decay the invuln timer and tick the behaviour once; else store the car's 2D
    // position + speed and -- unless showtime-frozen -- run the full pipeline (distance-from-player,
    // racing-line init, UpdateBehaviour, (re)generate the line + braking anticipation, then
    // CalculateCarControls) and assert the steering angle is finite.
    // ====================================================================================
    void AIDriver::Update(f32 lfTimeStep, bool lbLineUpdateToken, Vector3 lPlayerCarPosition,
                          AICar* lpPlayerCar, bool lbDoInRangeCatchup, CgsNumeric::Random* lpRandom)
    {
        // r5 (lbLineUpdateToken == (slot == AIModule::miLineUpdateTokenCounter)) is set up by the
        // caller but never read by the console body.
        (void)lbLineUpdateToken;

        if (mbIsActive && lpPlayerCar)
        {
            UpdatePlayerTimers(lfTimeStep, lpPlayerCar);
            SetDrivingFanBiases(lpPlayerCar);

            // 0x8279AF0C..0x8279AF50: while the racing line is initialised, cache the centre
            // line under the car; otherwise clear the "known" flag.
            if (GetRacingLine().mbIsInitialised)
            {
                // X360 @0x8279AF1C..0x8279AF44: v1 = BrnMath::Flatten(mpCar->GetPosition()) and
                // `vmr v2, v1` -- BOTH vector arguments are the flattened car position (the same
                // shape SteeringFan::CachePointAhead @0x8279145C uses, where both are
                // mCentreTarget). r5 = this+0x1B00 == RacingLine::mCentreHere, r6 = this+0x1B10 ==
                // RacingLine::mCentreAhead; r3 = this+0x1B30 (generator), r4 = this+0xF20 (line).
                const Vector2 lCar2D = BrnMath::Flatten(mpCar->GetPosition());   // ARTIST 0x8279AF2C bl Flatten
                GetRacingLine().mbCentreLineHereKnown =
                    mRacingLineGenerator.GetCentreCentreLineHere(&GetRacingLine(),
                                                                 lCar2D,
                                                                 lCar2D,
                                                                 GetRacingLine().mCentreHere,
                                                                 GetRacingLine().mCentreAhead);
            }
            else
            {
                GetRacingLine().mbCentreLineHereKnown = false;   // stb 0, 0x1AF1
            }

            if (mpCar->IsCrashing())                       // *(car+0x1542)
            {
                CgsDev::PerfMonCpu::StartMonitor(miUpdateBehaviourPM);   // ARTIST 0x8279AF6C
                UpdateBehaviour(lfTimeStep, lpPlayerCar);
                CgsDev::PerfMonCpu::StopMonitor(miUpdateBehaviourPM);    // ARTIST 0x8279AF84
                mfInvulnerableTime = BrnWorld::KF_RACE_CAR_POST_RESET_INVULNERABLE_TIME;  // 0x1D0C
            }
            else
            {
                if (mfInvulnerableTime > 0.0f)
                    mfInvulnerableTime = mfInvulnerableTime - lfTimeStep;

                Convert3DVectorTo2D(mpCar->GetPosition(), m2DCarPos);   // 0x1CD0 (world x, world z): DWARF BrnAIDriver.cpp:782 (PS3 line table); inlined, ARTIST 0x8279AFC4..D0 lvx + vrlimi pair, no Flatten call
                mfCarSpeed = mpCar->GetSpeed();            // 0x1D00

                // lbz 0x1541(car) == mbIsInAir -- an airborne car keeps its controls cleared.
                if (mpCar->mbIsInAir)
                {
                    mfAccelerator = 0.0f;  mbUseForcedSpeed = 0;
                    mfBrake       = 0.0f;  mbBoosting       = 0;
                    mfForcedSpeed = 0.0f;  mbWantToExitDrift = 0;
                    mfHandBrake   = 0.0f;  mbWantToEnterDrift = 0;
                    UpdateSteeringAngle(0.0f);
                }
                else
                {
                    CalcDistanceFromPlayer(lPlayerCarPosition);
                    InitialiseRacingLine();
                    CgsDev::PerfMonCpu::StartMonitor(miUpdateBehaviourPM);   // ARTIST 0x8279B038
                    UpdateBehaviour(lfTimeStep, lpPlayerCar);
                    CgsDev::PerfMonCpu::StopMonitor(miUpdateBehaviourPM);    // ARTIST 0x8279B050

                    if (mbIsRacingLineInitialised)
                    {
                        if (!mbCurrentRouteComplete)
                            GenerateRacingLine(lfTimeStep);
                        if (mbIsRacingLineInitialised)
                            UpdateBrakingAnticipationData();
                    }

                    CgsDev::PerfMonCpu::StartMonitor(miCalculateCarControlsPM);   // ARTIST 0x8279B094
                    CalculateCarControls(lfTimeStep, lPlayerCarPosition, lbDoInRangeCatchup, lpRandom);
                    CgsDev::PerfMonCpu::StopMonitor(miCalculateCarControlsPM);    // ARTIST 0x8279B0B4

                    CGS_ASSERT_AT(rw::math::vpu::IsValid(rw::math::vpu::VecFloat(mfSteeringAngle)), "RwMath::IsValid( mfSteeringAngle )", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 823);
                }
            }
        }
        else
        {
            mfAccelerator = 0.0f;  mbUseForcedSpeed = 0;
            mfBrake       = 0.0f;  mbBoosting       = 0;
            mfForcedSpeed = 0.0f;  mbWantToExitDrift = 0;
            mfHandBrake   = 0.0f;  mbWantToEnterDrift = 0;
        }
    }

    // ====================================================================================
    // SetAICar @0x827963C8
    //
    // Bind this driver to a car: assert the car is non-NULL and not already bound, store mpCar,
    // clear the car's drive-state slot, wire the car back to this driver, initialise the racing
    // line, then seed the per-car timers/flags and reset the attrib-sys values.
    // ====================================================================================
    void AIDriver::SetAICar(AICar* lpCar)
    {
        CGS_ASSERT_AT(lpCar != 0, "Driver given NULL car", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 838);
        CGS_ASSERT_AT(mpCar == 0,
                   "Shouldn't be reassigning an AI driver directly to another car.", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 841);

        // DWARF calls AICar::SetState and ResetStuckTime (both header-inline). The car is reached
        // through mpCar after the store: ARTIST re-reads 0x1CE0 for SetDriver (0x82796440) and for the
        // aggression Prepare (0x82796458) because the state store through the car may alias it.
        mpCar = lpCar;
        mpCar->SetState(E_AI_CAR_STATE_IN_RANGE);           // *(car+0x14C8) = 0
        mpCar->SetDriver(this);                             // X360 @0x82796444
        InitialiseRacingLine();

        ResetStuckTime();                   // 0x1D04
        mbIsActive         = 1;             // 0x1D69 (driver becomes active on bind)
        mfDistanceToPlayer = 0.0f;          // 0x1D08
        mfInvulnerableTime = -1.0f;         // 0x1D0C

        // BLOCKED (out of this TU's file scope): X360 @0x82796480-0x827964B0 also seeds the
        // embedded AIAggression block here directly (mpCar, mfStateTime=-1, meAggressionState=0,
        // mpTargetCar=NULL, mpPlayerCar=NULL, mbTargetPosValid=false, meSpeedMatchType=Disabled,
        // mfRelativePositionAhead/mfRecentHitTimer/mfContinuousContactTimer/mfHangingAroundTimer=0,
        // mfNonSpeedMatchedSpeed=flt_8300DC64). Every one of those is a PRIVATE AIAggression data
        // member (BrnAIAggression.h has no public setter for this "seed for new car" bundle), so
        // this TU cannot write them without a new method declared on AIAggression -- out of scope.

        // 0x82796480..0x827964B0: the twelve aggression stores (mpCar = car, state OUT_OF_RANGE, timers) --
        // homed by lane A8 as AIAggression::Prepare(AICar*); the call was missing here (run4 AV:
        // AIAggression::Update @0x82799ABC `lwz r11,8(agg) ; lbz 0x1549(r11)` on a null mpCar).
        GetAggression()->Prepare(mpCar);

        ResetAttribSysValues();
    }

    // ================================================================================
    // InitialiseRacingLine @0x82792DF0
    //
    // Bring the racing line up for the car's CURRENT route. Clears the three "line is up" flags
    // and the last-known section, then (only with a usable route) drops the section cache when
    // the route time stamp moved, zeroes the four steering/braking 2D vectors, picks the HNG
    // spread distance (25 m while FIGHTING with a valid aggression target, else 50 m), asks the
    // generator to build the line and raises mbIsRacingLineInitialised.
    // ================================================================================
    void AIDriver::InitialiseRacingLine()
    {
        mbIsRacingLineInitialised = 0;                                     // PS3 :879
        mbCurrentRouteComplete    = 0;                                     // :880
        GetRacingLine().SetInitialised(false);                             // :881
        GetRacingLine().miLastKnownSectionID = 0x7FFF;   // :882

        const Route* lpRoute;                                              // DWARF :884

        if (mpCar->HasValidRoute())                                        // :887
        {
            if (mpCar->miRouteTimeStamp != mActiveRouteTimeStamp)          // :893
            {
                GetRacingLine().ClearSectionCache();
                GetRacingLine().SetInitialised(false);
                mActiveRouteTimeStamp = mpCar->miRouteTimeStamp;           // :899
            }

            lpRoute = mpCar->GetRoute();
            CGS_ASSERT_AT(lpRoute != NULL, "AI car doesn't have a route", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 905);

            if (lpRoute->GetStatus() != Route::E_STATUS_UNINITIALISED)     // :908
            {
                miCurrentRacingLineNodeIndex = 0;                          // :915

                mTargetRacingLinePos.SetZero();
                mTargetRoadDir.SetZero();
                mBrakingAnticipationPos.SetZero();
                mBrakingRoadDir.SetZero();
                mfAngleToBrakingTarget = 0.0f;                             // :922

                const s32 liRouteNode = mpCar->GetNextRouteNodeIndex() - 2;   // DWARF :926

                if (mpCar->meBehaviour == static_cast<EAIBehaviour>(4) && GetAggression()->IsTargetPosValid())   // :933
                {
                    GetRacingLine().mfSpreadDistance = K_ROAD_RAGE_SPREAD_HNG;   // :935, 25.0
                }
                else
                {
                    GetRacingLine().mfSpreadDistance = K_NORMAL_SPREAD_HNG;      // :939, 50.0
                }

                mRacingLineGenerator.InitialiseRacingLine(&GetRacingLine(), mpCar, liRouteNode, mpSectionsData);   // :947

                mbIsRacingLineInitialised = 1;                             // :950
                mSteeringTargetVector.SetZero();

                CGS_ASSERT_AT(GetRacingLine().IsInitialised(), "Racing line not initialised properly", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 954);
            }
        }
    }

    // ================================================================================
    // GenerateRacingLine @0x8277C4E8
    //
    // Snapshot the car's position into the racing line and either hand the line the aggression
    // target (FIGHTING with a valid target -> "default to slam player", and while the machine is
    // ATTACK_SLAM copy the default perpendicular offset into the road placement) or reset the
    // offset. Either way the route is marked complete so the line is generated once per route.
    // ================================================================================
    void AIDriver::GenerateRacingLine(f32 lfTimeStep)
    {
        (void)lfTimeStep;   // the console body takes no float

        CGS_ASSERT_AT(mpCar != 0, "AI driver trying to make a racing line without a car", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 993);   // :993
        CGS_ASSERT_AT(GetRacingLine().mbIsInitialised, "Racing line not initialised properly", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 994);  // :994

        // stvx128 v0, r31, 6736 == this+0x1A50 == mRacingLine.mCarPos (RacingLine +0xB30)
        GetRacingLine().mCarPos = mpCar->GetPosition();

        if (mpCar->meBehaviour == static_cast<EAIBehaviour>(4) && GetAggression()->IsTargetPosValid())
        {
            mbCurrentRouteComplete = 1;                                  // stb 1, 0x1D6A
            mRacingLineGenerator.RaceLineDefaultsToSlamPlayer(&GetRacingLine(),
                                                              GetAggression()->GetTargetPos());   // @0x827656D0, sret r3 used directly (mr r11, r3)
            if (GetAggression()->GetAggressionState() == E_AI_AGGRESSION_STATE_ATTACK_SLAM)
            {
                // this+6724 = this+6704 == mfRoadPlacement = mfDefaultPerpendicularOffset
                GetRacingLine().mfRoadPlacement = GetRacingLine().mfDefaultPerpendicularOffset;
            }
        }
        else
        {
            mbCurrentRouteComplete = 1;                                                // PS3 :1027
            mRacingLineGenerator.RaceDefaultsLineToAutoCentre(&GetRacingLine());       // :1029
        }
    }

    // ================================================================================
    // UpdateBrakingAnticipationData @0x827964C0 .. 0x827965E4  (NO IDA export -- image bytes)
    //
    // Where the car will be in 1.5 s (clamped into 16..75 m along the racing line) and which way
    // the road runs there; those two feed CorneringTopSpeed. With no racing line, fall back on
    // "one car-length straight ahead" along the car's USEFUL direction. Either way the road
    // direction is 2D-normalised on the way out (the vrsqrtefp + 2 refine steps at 0x827965AC).
    // ================================================================================
    void AIDriver::UpdateBrakingAnticipationData()
    {
        if (!FindPositionInFuture(mBrakingAnticipationPos, mBrakingRoadDir,
                                  KF_BRAKING_ANTICIPATION_TIME,            // 1.5
                                  KF_BRAKING_MAX_LOOK_AHEAD_DIST,          // 75
                                  KF_BRAKING_MIN_LOOK_AHEAD_DIST))         // PS3 :1050, 16
        {
            CGS_ASSERT_AT(mpCar != NULL, "No car available", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 1058);

            // The console copies the whole registers: X and Y (up) into the two lanes (0x82796570 / 0x82796580).
            // DWARF: Vector2::operator=(VectorIntrinsicInParam), twice.
            mBrakingAnticipationPos = (GetCar()->GetPosition() + GetCar()->GetUsefulDirection()).mV;   // :1060
            mBrakingRoadDir = GetCar()->GetUsefulDirection().mV;        // :1061
        }

        mBrakingRoadDir = rw::math::vpu::Normalize(mBrakingRoadDir);       // :1064
    }

    // ================================================================================
    // GetQuickTurnSteering @0x8277C600
    //
    // Which way to spin the wheel for a 180. Returns +1 or -1 (fsel on flt_82001C98 / flt_820037C8).
    // With the centre line under the car known, the sign is the 2D cross of the car's normalised
    // facing with (mRacingLine.mCentreHere - carPosition2D); otherwise it is the sign of the
    // signed angle from that facing to lVectorToTarget.
    // ================================================================================
    f32 AIDriver::GetQuickTurnSteering(Vector2 lVectorToTarget)
    {
        Vector2 l2DDirection;
        Convert3DVectorTo2D(mpCar->GetDirection(), l2DDirection);   // ARTIST 0x8277C638..48 (DWARF h:1082)
        l2DDirection = rw::math::vpu::Normalize(l2DDirection);

        if (GetRacingLine().mbCentreLineHereKnown)                      // lbz 0x1AF1 (this+6897)
        {
            Vector2 l2dCarPos;
            Convert3DVectorTo2D(mpCar->GetPosition(), l2dCarPos);   // ARTIST 0x8277C6B8..D0 (DWARF h:1090)
            Vector2 lVectorToCentre;                                // DWARF h:1094
            lVectorToCentre.mV = __vsubfp(GetRacingLine().mCentreHere.mV, l2dCarPos.mV);
            const f32 lfDirection = __vsubfp(__vmulfp(__vspltw(l2DDirection.mV, 0), __vspltw(lVectorToCentre.mV, 1)),
                                             __vmulfp(__vspltw(l2DDirection.mV, 1), __vspltw(lVectorToCentre.mV, 0))).x; // ARTIST 0x8277C6DC..F4
            return rw::math::fpu::SgnNonZero(lfDirection);
        }

        const f32 lfAngleToTarget = FindSignedAngleBetween2DVectors(l2DDirection, lVectorToTarget);
        return rw::math::fpu::SgnNonZero(lfAngleToTarget);   // DWARF fpu::SgnNonZero<float>: fsel a, 1.0, -1.0 (ARTIST 0x8277C70C)
    }

    // ================================================================================
    // UpdateQuickTurn @0x8278B100
    //
    // Leave the quick turn once the car's normalised USEFUL direction points at the driving
    // target (dot > cos(30 deg)) or the car has fallen below 10 mph. NOTE the dot is taken
    // against the UNNORMALISED (target - carPosition) delta -- that is the console's own maths.
    // ================================================================================
    void AIDriver::UpdateQuickTurn()
    {
        f32 lfFinalDirection;                                                         // DWARF :1128
        Vector2 l2DDirection;                                                         // :1132
        Convert3DVectorTo2D(mpCar->GetUsefulDirection(), l2DDirection);               // ARTIST 0x8278B124..48
        l2DDirection = rw::math::vpu::Normalize(l2DDirection);
        Vector2 lTarget;                                                              // :1138
        lTarget = GetTargetPosition();
        Vector2 lDirectionToTarget;                                                   // :1141
        Vector2 l2DCarPos;                                                            // :1142
        Convert3DVectorTo2D(GetCar()->GetPosition(), l2DCarPos);                         // ARTIST 0x8278B1B4..BC
        lDirectionToTarget = lTarget - l2DCarPos;                                     // ARTIST 0x8278B1C0
        lfFinalDirection = rw::math::vpu::Dot(l2DDirection, lDirectionToTarget);

        if (lfFinalDirection > KF_QUICKTURN_DROP_OUT                                // flt_8300DC00 == cos(30 deg)
            || mpCar->GetSpeed() < KF_QUICKTURN_SLOWNESS_DROPOUT)    // flt_8300D6FC == 10 mph
        {
            CGS_ASSERT_STREAM_AT(mpCar->mePreviousBehaviour != static_cast<EAIBehaviour>(5),
                       "Nested quick turns!\n", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 1151);                          // :1151, streamed (ARTIST 0x8278B21C..90, DWARF lStrStream)
            mpCar->SetBehaviour(mpCar->mePreviousBehaviour);      // @0x82764DE0
        }
    }

    // ================================================================================
    // Determine180Turn @0x8277C758
    //
    // When the route doubles back on the car (dot(routeDirection, carFacing) < -0.5) push it into
    // a QUICK TURN (behaviour 5, above 30 mph, with the steering lock GetQuickTurnSteering picks)
    // or a SLOW TURN (behaviour 6, below it). The behaviour is written directly, NOT through
    // AICar::SetBehaviour (the console stores mePreviousBehaviour / meBehaviour / the timer here).
    // ================================================================================
    void AIDriver::Determine180Turn()
    {
        Vector2 lDirection;   // DWARF :1168 -- the route direction
        if (!ComputeRouteDirection(lDirection))
            return;

        // DWARF lists no local for the flattened facing: 0x8277C7A0 GetDirection, 0x8277C7A8 bl Flatten (out of
        // line), then 0x8277C7EC vcmpgtfp. splat(-KF_TRIGGER_TURN), dot -- SDK operator<(VecFloat, const float&)
        // with the {-K,0,0,0} stack splat of 0x8277C7C0..D0.
        if (!(rw::math::vpu::Dot(lDirection, BrnMath::Flatten(mpCar->GetDirection())) < -KF_TRIGGER_TURN))   // flt_8300D74C == cos(60 deg)
            return;

        // 0x8277C810 fcmpu ; bge: the slow arm (6) is the fall-through, so a NaN speed takes the quick-turn arm.
        if (GetCar()->GetSpeed() < KF_QUICKTURN_SLOWNESS_DROPIN)        // flt_8300D960 == 30 mph
        {
            GetCar()->SetBehaviour(static_cast<EAIBehaviour>(6));        // 0x8277C818
        }
        else
        {
            mQuickTurnSteeringLock = GetQuickTurnSteering(lDirection);   // stfs 0x1CF8
            GetCar()->SetBehaviour(static_cast<EAIBehaviour>(5));        // 0x8277C830 / 0x8277C838..4C
        }
    }

    // DWARF BrnAIDriver.cpp:1200; no ARTIST copy, inlined in UpdateBehaviour (the materialised bool at 0x8279A728 and 0x8279A784).
    bool AIDriver::SwapToFighting()
    {
        if (GetAggression()->IsSuitableForAggression())                    // PS3 :1202
        {
            return true;
        }

        return false;
    }

    // ====================================================================================
    // UpdateBehaviour @0x8279A680
    //
    // Tick the per-car behaviour state machine (meBehaviour @ car+5300). If the car is crashing,
    // force the CRASHING(7) behaviour first (saving the previous). Then dispatch on meBehaviour:
    //   0/9/10  -> clear the stuck timer;   1/2/8 -> no-op (return);
    //   3/4     -> stuck<->reverse toggle by the reverse flag, tick aggression + UpdateStuck;
    //   5       -> UpdateQuickTurn;         6 -> slow-turn behaviour + UpdateStuck;
    //   7       -> zero all controls + steering, then (if no longer crashing) restore behaviour 3;
    //   else    -> assert "Unknown AI behaviour".
    //
    // ROLLING_START (1) IS A NO-OP HERE and this file NEVER releases it: cases 1/2/8 branch
    // straight to the epilogue (asm 0x8279A724 -> loc_8279A86C). The driver cannot leave
    // behaviour 1 -- only the module can, through AICar::OnModeStartRacing @0x82765C50
    // (behaviour <- CRUISING, mbIsStartingRace <- 0), which AIModule::OnModeStartRacing
    // @0x8276E4B0 calls for every active in-mode car from exactly two places: the
    // full-rolling-start arm of E_ACTION_STOP_MODE_INTRO (asm 0x827922DC, `li r4, 1`) and
    // E_ACTION_START_PLAYING_MODE (asm 0x8279231C, `li r4, 0`). Nothing here waits on
    // mbIsStartingRace or IsOnStartLine. During behaviour 1 CalculateCarControls still runs
    // DoDrivingBehaviour, so the car DOES drive -- at AICar::CalcDesiredSpeed @0x82796078's
    // meBehaviour==1 arm (opponent-rank-scaled speed), which is what makes a rolling start roll.
    // ====================================================================================
    void AIDriver::UpdateBehaviour(f32 lfTimeStep, AICar* lpPlayerCar)
    {
        AICar* lpThisCar = GetCar();                                       // DWARF :1226

        if (lpThisCar->IsCrashing())                                       // PS3 :1228
        {
            lpThisCar->SetBehaviour(E_AI_BEHAVIOUR_CRASHING);
        }

        switch (lpThisCar->meBehaviour)                                    // :1234
        {
            case 0:
            case 9:
            case 10:
                ResetStuckTime();
                break;

            case 1:
            case 2:
            case 8:
                break;

            case 3:
                if (SwapToFighting())                                      // :1256
                {
                    lpThisCar->SetBehaviour(E_AI_BEHAVIOUR_FIGHTING);
                }

                if (meAggressionVictim != -1)                              // :1261
                {
                    GetAggression()->Update(lfTimeStep, GetAggressionVictimCar());   // :1263
                }

                UpdateStuck(lfTimeStep);                                   // :1267
                break;

            case 4:
                if (!SwapToFighting())                                     // :1273
                {
                    lpThisCar->SetBehaviour(E_AI_BEHAVIOUR_CRUISING);
                }

                GetAggression()->Update(lfTimeStep, lpPlayerCar);          // :1278
                UpdateStuck(lfTimeStep);                                   // :1281
                break;

            case 5:
                UpdateQuickTurn();                                         // :1288
                break;

            case 6:
                DoSlowTurnBehaviour();                                     // :1294
                UpdateStuck(lfTimeStep);                                   // :1295
                break;

            case 7:
                ClearAIControls();
                UpdateSteeringAngle(0.0f);                                 // :1304
                ResetStuckTime();
                if (!lpThisCar->IsCrashing())                              // :1307
                {
                    lpThisCar->SetBehaviour(E_AI_BEHAVIOUR_CRUISING);
                }
                break;

            default:
                CGS_FAIL_AT("Unknown AI behaviour", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 1318);
                break;
        }
    }

    // ================================================================================
    // UpdateStuck @0x82766440
    //
    // Accumulate mfStuckTime while the car is crawling; once it has been stuck for 2 s (and it is
    // not already doing a slow turn, and its behaviour is not 0) push the car into behaviour 6
    // (SLOW TURN). The accumulate arm is skipped only for a DEFAULT-style (style 0) car that is
    // already in behaviour 6.
    //
    // THIS IS THE ONLY WAY INTO SLOW_TURN FOR A CAR WITH NO ROUTE. The other producer,
    // Determine180Turn @0x8277C758, opens with ComputeRouteDirection @0x82766500 and returns
    // early when the route has no nodes (asm 0x8277C788), so with `route 0` it can never fire.
    // Run6 (scratch/aiwave/run6/BrnGame.log): rival slot 1 entered FIGHTING at t~4.6 s at
    // 2.3 m/s, never passed 4.12 m/s (KF_MAX_SPEED_FOR_BEING_STUCK is 4.4704 m/s == 10 mph), so
    // mfStuckTime ran uninterrupted and this arm fired 2 s later, exactly as the console would.
    // With a real desired speed the car clears 10 mph inside the first second and mfStuckTime is
    // reset to 0 every frame, so the console never reaches this arm off a standing start.
    // ================================================================================
    void AIDriver::UpdateStuck(f32 lfTimeStep)
    {
        AICar* lpCar = mpCar;
        const f32 lfSpeed = lpCar->GetSpeed();
        const s32 liBehaviour = static_cast<s32>(lpCar->meBehaviour);     // lwz 0x14B4

        // 0x82766494 `fcmpu stuckTime, 2.0 ; blt -> skip` and 0x827664C8 `fcmpu speed, 10 mph ;
        // bge -> reset`: blt is not taken on unordered and bge is, so a NaN stuck time turns the
        // car and a NaN speed resets the timer (FX-AINAN2; both `>=` did the opposite).
        if (liBehaviour != 6 && liBehaviour != 0 && !(mfStuckTime < KF_AI_TIME_TO_START_TURNING))  // 2.0
        {
            lpCar->mfBehaviourTimer    = 0.0f;                             // stfs 0x14E0
            lpCar->mePreviousBehaviour = static_cast<EAIBehaviour>(liBehaviour);  // stw 0x14B8
            lpCar->meBehaviour         = static_cast<EAIBehaviour>(6);      // stw 0x14B4, 6
        }

        if (lpCar->GetRouteFindingStyle() != static_cast<ERouteFindingStyle>(0) || liBehaviour != 6)
        {
            // The accumulate arm comes first (ARTIST 0x827664CC bge -> the reset placed after it).
            if (lfSpeed < KF_MAX_SPEED_FOR_BEING_STUCK)                    // flt_8300D818 == 10 mph
                mfStuckTime = mfStuckTime + lfTimeStep;
            else
                mfStuckTime = 0.0f;                                        // 0x1D04
        }
    }

    // ================================================================================
    // FindPositionInFuture @0x82792F80
    //
    // Where the car will be lfTime seconds from now, clamped into [lfMinDistance, lfMaxDistance]:
    //   d = clamp(speed * lfTime, lfMinDistance, lfMaxDistance)   (the two fsel pairs)
    // then hand that distance and m2DCarPos (this+7376) to the racing-line generator. Returns
    // false outright when the racing line is not initialised (lbz 0x1AF0).
    // ================================================================================
    bool AIDriver::FindPositionInFuture(Vector2& lrOutPosition, Vector2& lrOutDirection,
                                        f32 lfTime, f32 lfMaxDistance, f32 lfMinDistance)
    {
        if (!GetRacingLine().mbIsInitialised)                       // lbz 0x1AF0 (this+6896)
            return false;

        const f32 lfSpeed = mpCar->GetSpeed();
        f32 lfDistance = lfSpeed * lfTime;
        // fpu::Clamp<float> (DWARF), spelt as the two fsels because fsel picks its THIRD operand
        // on an unordered test (f30 = lfMinDistance, f31 = lfMaxDistance):
        // 0x82792FFC fsel f0, (min - dist), min, dist  == max(dist, min)  -- NaN keeps the NaN
        lfDistance = ((lfMinDistance - lfDistance) >= 0.0f) ? lfMinDistance : lfDistance;
        // 0x82793004 fsel f1, (max - dist), dist, max  == min(dist, max)  -- NaN becomes max
        // (FX-AINAN2: the old `if ((max - dist) < 0) dist = max` kept a NaN distance)
        lfDistance = ((lfMaxDistance - lfDistance) >= 0.0f) ? lfDistance : lfMaxDistance;

        return mRacingLineGenerator.GetPointFarAhead(&GetRacingLine(), lfDistance, m2DCarPos,
                                                     lrOutPosition, lrOutDirection);
    }

    // ================================================================================
    // StartDrift @0x8277C870
    //
    // Enter a drift: full brake, latch the enter flag, steer hard toward the side the cached
    // drift angle points at (fsel on mfAngleForDrift -> +-1), release the hand brake, then full
    // throttle. NOTE the store order -- the accelerator is written AFTER UpdateSteeringAngle.
    // ================================================================================
    void AIDriver::StartDrift()
    {
        mfBrake            = 1.0f;   // stfs flt_82001C98, 0x1D2C
        mbWantToEnterDrift = 1;      // stb  1, 0x1D65
        mbWantToExitDrift  = 0;      // stb  0, 0x1D64

        mfHandBrake = 0.0f;          // stfs flt_82001CC0, 0x1D30
        // DWARF BrnAIDriver.cpp:1450: rw::math::fpu::SgnNonZero<float> (fsel f1, a, 1.0, -1.0).
        UpdateSteeringAngle(rw::math::fpu::SgnNonZero(mfAngleForDrift));
        mfAccelerator = 1.0f;        // stfs flt_82001C98, 0x1D28
    }

    // ================================================================================
    // AttemptToDriveAtDesiredSpeedInDrift @0x8277C8E0
    //
    // While drifting the throttle is binary: no forced speed, no boost, and full throttle while
    // the fan's speed ratio says the line ahead is straight enough (>= 0.75), else full brake.
    // ================================================================================
    void AIDriver::AttemptToDriveAtDesiredSpeedInDrift()
    {
        mbUseForcedSpeed = 0;        // stb 0, 0x1D66
        mbBoosting       = 0;        // stb 0, 0x1D6B

        // 0x8277C90C `fcmpu ratio, flt_820C41D4 (0.75) ; bge` -> the full-throttle arm; bge is taken
        // on >= AND on unordered (FX-AINAN2), so a NaN ratio takes the else arm. The brake arm is
        // the if-arm: ARTIST falls through into it (0x8277C914).
        if (mSteeringFan.GetSpeedRatio() < KF_BRAKE_DURING_DRIFT)  // flt_820C41D4 == 0.75
        {
            mfBrake       = 1.0f;    // 0x1D2C
            mfAccelerator = 0.0f;    // 0x1D28
        }
        else
        {
            mfBrake       = 0.0f;
            mfAccelerator = 1.0f;
        }
    }

    // DWARF BrnAIDriver.cpp:1433 and :1505; no ARTIST copies, inlined in Prepare (0x82792CEC) and DoDrivingBehaviour (0x82799808).
    void AIDriver::DontDrift()
    {
        mbWantToEnterDrift = 0;                                            // PS3 :1435, 0x1D65
        mfHandBrake        = 0.0f;                                         // :1436, 0x1D30
    }

    void AIDriver::AttemptToSlowDownFromDrift()
    {
        mbUseForcedSpeed = 0;                                              // PS3 :1507, 0x1D66
        mbBoosting       = 0;                                              // :1511, 0x1D6B
        mfBrake          = 0.0f;                                           // :1512, 0x1D2C
        mfAccelerator    = 0.0f;                                           // :1513, 0x1D28
        mfHandBrake      = 0.0f;                                           // :1514, 0x1D30
    }

    // ================================================================================
    // CheckForSpeedMatch @0x82793020
    //
    // When the car has a speed-selection method AND the aggression machine is speed-matching
    // (mAggression.meSpeedMatchType != Disabled, driver+0x1C58), take the matched speed but never
    // let it fall below this car's own "decent" speed, publish it as mfForcedSpeed and -- only
    // while the desired speed is below the car's top speed -- also drive the desired speed with
    // it. mbUseForcedSpeed records the answer.
    // ================================================================================
    bool AIDriver::CheckForSpeedMatch(f32 lfTimeStep)
    {
        // DWARF :1529 (no locals; GetCar, rw::math::vpu::Max<float>). PS3 0xA04874 / ARTIST: the flag is
        // stored on both paths and returned from the member.
        if (GetCar()->meSpeedSelectionMethod != 0 && mAggression.IsSpeedMatching())
        {
            mfForcedSpeed = rw::math::vpu::Max(GetCar()->GetDecentSpeed(),
                                               mAggression.CalcSpeedMatchSpeed(mfDesiredSpeed, lfTimeStep));
            if (mfDesiredSpeed < mfTopSpeed)
            {
                mfDesiredSpeed = mfForcedSpeed;
            }
            mbUseForcedSpeed = true;
        }
        else
        {
            mbUseForcedSpeed = false;
        }
        return mbUseForcedSpeed;
    }

    // ================================================================================
    // CheckForBoosting @0x827705E0
    //
    // Three arms:
    //   * driving a FORCED speed  -> boost when already above 150 mph, or when the forced speed
    //                                is more than 5 mph above the current speed;
    //   * below the desired speed and above 40 mph -> boost when the desired speed is above
    //                                130 mph, or the gap to it is more than 50 mph;
    //   * otherwise -> boost only while the aggression machine is SPURT_FORWARD (state 12).
    // ================================================================================
    bool AIDriver::CheckForBoosting()
    {
        const f32 lfCarSpeed = mpCar->GetSpeed();                          // DWARF :1574

        if (mbUseForcedSpeed)                                              // PS3 :1577
        {
            if (lfCarSpeed > KF_FORCED_BOOST_SPEED)                        // :1580, flt_8300D7A4 == 150 mph
            {
                return true;
            }

            if (mfForcedSpeed > lfCarSpeed + KF_BOOST_TO_CLOSE_SPEED_GAP)  // :1586, flt_8300DB20 == 5 mph
            {
                return true;
            }

            return false;
        }

        if (lfCarSpeed < mfDesiredSpeed && lfCarSpeed > KF_NO_BOOST_SPEED)   // :1596, flt_8300D81C == 40 mph
        {
            if (mfDesiredSpeed > KF_ALWAYS_BOOST_SPEED)                    // :1599, flt_8300D750 == 130 mph
            {
                return true;
            }

            if (lfCarSpeed < mfDesiredSpeed - KF_BOOST_UP_TO_DESIRED_SPEED_OFFSET)   // :1605, flt_8300DB24 == 50 mph
            {
                return true;
            }

            return false;
        }

        if (GetAggression()->BoostWouldLookGood())                         // :1615
        {
            return true;
        }

        return false;                                                      // :1621
    }

    // ====================================================================================
    // AttemptToDriveAtDesiredSpeed @0x827706D8  -- the SPEED ACTUATOR.
    //
    // lfSpeedDelta is this frame's allowed speed change. Clears accel/brake/handbrake. The
    // boost-time slot doubles as a force-boost timer: if >0, count it down by lfSpeedDelta and
    // mark not-boosting; else if CheckForBoosting(), latch a 3.0s boost window and set boosting;
    // else clear boosting. Then close the speed loop: if currentSpeed < desiredSpeed, ramp the
    // ACCELERATOR up across the KF_ACCELERATION_MAX_DIFF (20 mph) band; if currentSpeed >
    // desiredSpeed, ramp the BRAKE up across the [KF_BRAKING_START_DIFF, KF_BRAKING_MAX_DIFF]
    // (20 .. 40 mph) band. Each ramp = clamp(gap/width, 0, 1) --
    // i.e. the ramp GROWS with the speed gap (asm: fsel max(x,0) then fsel min(.,1); no '1-x').
    // ====================================================================================
    void AIDriver::AttemptToDriveAtDesiredSpeed(f32 lfTimeStep)
    {
        const f32 lfBoostTimer = mfBoostTimeRemaining;       // 0x1D44
        mfBrake       = 0.0f;                                 // 0x1D2C
        mfAccelerator = 0.0f;                                 // 0x1D28
        mfHandBrake   = 0.0f;                                 // 0x1D30

        // 0x82770700 `fcmpu timer, 0.0 ; ble` -> the CheckForBoosting arm. ble is bc 4,gt: taken
        // on <= AND on unordered, so only an ordered `timer > 0` counts down (FX-AINAN2; `<=`
        // sent a NaN timer to the count-down arm).
        if (lfBoostTimer > 0.0f)
        {
            mfBoostTimeRemaining = lfBoostTimer - lfTimeStep;
            mbBoosting = 1;
        }
        else if (CheckForBoosting())
        {
            mfBoostTimeRemaining = KF_MINIMUM_BOOST_TIME;  // flt_820C4154 == 3.0 s
            mbBoosting = 1;
        }
        else
        {
            mbBoosting = 0;
        }

        const f32 lfSpeed   = mpCar->GetSpeed();
        const f32 lfDesired = mfDesiredSpeed;                 // 0x1D10

        if (lfSpeed < lfDesired)
        {
            // under speed -> accelerate. ramp = clamp((desired - speed) / 20 mph, 0, 1).
            // PS3 0x9C8B34 shows the braking arm's shape; KF_ACCELERATION_START_DIFF is 0.0, so the
            // subtractions fold away (0x820C4204 is never read).
            mfAccelerator = rw::math::fpu::Clamp(((lfDesired - lfSpeed) - KF_ACCELERATION_START_DIFF)
                                                 / (KF_ACCELERATION_MAX_DIFF - KF_ACCELERATION_START_DIFF),
                                                 0.0f, 1.0f);   // 0x1D28
        }
        else if (lfSpeed > lfDesired)
        {
            // over speed -> brake across the [20 mph, 40 mph] over-speed band.
            mfBrake = rw::math::fpu::Clamp(((lfSpeed - lfDesired) - KF_BRAKING_START_DIFF)
                                           / (KF_BRAKING_MAX_DIFF - KF_BRAKING_START_DIFF),
                                           0.0f, 1.0f);          // 0x1D2C
        }
    }

    // DWARF BrnAIDriver.cpp:1699; no ARTIST copy, the `stw N, 0x1CEC(this)` stores.
    void AIDriver::SetDriftState(EDriftState leState)
    {
        meDriftState = leState;
    }

    // ================================================================================
    // DoDrivingBehaviour @0x82799660 .. 0x827998BC  (NO IDA export -- image bytes)
    //
    // The drift state machine that runs under behaviours 1-4 and 10. Always steers first, then
    // dispatches on meDriftState (0x1CEC):
    //   0 NORMAL_DRIVING: speed-match + drive at the desired speed; if the car IS drifting go to
    //                     DRIFTING; if a drift is wanted go to START_DRIFT; then Determine180Turn.
    //   1 START_DRIFT   : same speed work; car drifting -> DRIFTING; drift no longer wanted ->
    //                     NORMAL_DRIVING; else StartDrift().
    //   2 DRIFTING      : latch mbWantToEnterDrift, drive-at-speed-in-drift, drop to
    //                     NORMAL_DRIVING if the car stopped drifting, and go to EXIT_DRIFTING
    //                     once the drift steering angle falls under 4 degrees.
    //   3 EXIT_DRIFTING : clear every control + drift flag, raise mbWantToExitDrift, and return
    //                     to NORMAL_DRIVING once the car has stopped drifting.
    //   default         : assert "AI Driver in bad Drift state" (:1817).
    // ================================================================================
    void AIDriver::DoDrivingBehaviour(f32 lfTimeStep)
    {
        CalculateSteeringAngle(lfTimeStep);                                // PS3 :1718, 0x82799678

        switch (GetDriftState())                                           // :1720, lwz 0x1CEC
        {
            case E_DRIFT_STATE_NORMAL_DRIVING:                             // 0x827996B0
                CheckForSpeedMatch(lfTimeStep);                            // :1726
                AttemptToDriveAtDesiredSpeed(lfTimeStep);                  // :1728

                if (mpCar->IsDrifting())                                   // :1731
                {
                    SetDriftState(E_DRIFT_STATE_DRIFTING);                 // :1733
                }

                if (EstimateNeedForDrifting())                             // :1736
                {
                    SetDriftState(E_DRIFT_STATE_START_DRIFT);              // :1738
                }

                Determine180Turn();                                        // :1741
                break;

            case E_DRIFT_STATE_START_DRIFT:                                // 0x82799710
                CheckForSpeedMatch(lfTimeStep);                            // :1749
                AttemptToDriveAtDesiredSpeed(lfTimeStep);                  // :1750

                if (mpCar->IsDrifting())                                   // :1754
                {
                    SetDriftState(E_DRIFT_STATE_DRIFTING);                 // :1757
                }
                else if (!EstimateNeedForDrifting())                       // :1759
                {
                    SetDriftState(E_DRIFT_STATE_NORMAL_DRIVING);
                }
                else
                {
                    StartDrift();                                          // :1771
                }
                break;

            case E_DRIFT_STATE_DRIFTING:                                   // 0x82799784
                mbWantToEnterDrift = 1;                                    // :1781, 0x1D65
                mbWantToExitDrift  = 0;                                    // :1782, 0x1D64
                AttemptToDriveAtDesiredSpeedInDrift();                     // :1784

                if (!mpCar->IsDrifting())                                  // :1786
                {
                    SetDriftState(E_DRIFT_STATE_NORMAL_DRIVING);           // :1789
                }

                if (ExitDriftIfAlligned())                                 // :1792, bool temp r30 @0x827997D0..D4
                {
                    SetDriftState(E_DRIFT_STATE_EXIT_DRIFTING);            // :1795
                }
                break;

            case E_DRIFT_STATE_EXIT_DRIFTING:                              // 0x827997F4
                AttemptToSlowDownFromDrift();                              // :1803
                NoDriftRequired();                                         // :1804

                if (!mpCar->IsDrifting())                                  // :1806
                {
                    SetDriftState(E_DRIFT_STATE_NORMAL_DRIVING);           // :1809
                }
                break;

            default:
                // The conditional level around the assert keeps operator<< a call (ARTIST 0x82799898).
                CGS_ASSERT_STREAM_AT(false, "AI Driver in bad Drift state",
                                   CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 1817);
                break;
        }
    }

    // ================================================================================
    // ExitDriftIfAlligned (DWARF BrnAIDriver.cpp:1833; no out-of-line copy in ARTIST)
    //
    // Inlined into DoDrivingBehaviour's DRIFTING arm: ARTIST 0x827997B0..D4 measures the moving
    // drift steering angle (li r4,0 = CAR_MOVING), takes fabs and compares it against
    // KF_MAX_DRIFT_UNNECESSARY_ANGLE (lfs 0x8300D7AC), leaving the result in a bool.
    // ================================================================================
    bool AIDriver::ExitDriftIfAlligned()
    {
        const f32 lfAbsDriftAngleMoving = rw::math::fpu::Abs(DetermineDriftSteeringAngle(E_DRIFT_DIRECTION_SELECTION_CAR_MOVING));
        return lfAbsDriftAngleMoving < KF_MAX_DRIFT_UNNECESSARY_ANGLE;               // 0x8300D7AC
    }

    // ================================================================================
    // DoSlowTurnBehaviour @0x8277C968
    //
    // Leave the slow turn once the car's facing has come back within 20 degrees of the route
    // direction: restore behaviour 3 (CRUISING), clear the stuck timer and centre the wheel.
    //
    // THE EXIT IS GATED ON THE ROUTE. asm 0x8277C97C..0x8277C988: ComputeRouteDirection first,
    // and on false the body branches to loc_8277CA7C -- the epilogue -- WITHOUT testing
    // KF_SLOW_TURN_DROP_OUT. So a car that is put into SLOW_TURN while its route has no nodes
    // stays in SLOW_TURN for ever; there is no timer, no drop-out angle and no speed test that
    // can rescue it. That is console behaviour, not a host deviation: on the console a routeless
    // stuck car is recovered from OUTSIDE the driver, by AIModule::ProcessRequestInterface
    // @0x8278A7A8's 8-slot sweep, which sees AIDriver::IsStuck() and pushes a synthetic
    // ResetOnTrackRequest, then zeroes mfStuckTime (asm 0x8278A86C..0x8278A92C).
    // ================================================================================
    void AIDriver::DoSlowTurnBehaviour()
    {
        Vector2 lDirection;   // DWARF :1857 -- the route direction
        if (!ComputeRouteDirection(lDirection))
            return;

        AICar* lpAICar = mpCar;   // DWARF :1862

        // DWARF lists no local for the flattened facing: 0x8277C998 GetDirection, 0x8277C9A0 bl Flatten (out of
        // line), then 0x8277C9EC vcmpgtfp. dot, splat(KF_SLOW_TURN_DROP_OUT) (the {K,0,0,0} stack splat of
        // SDK operator>(VecFloat, const float&) 0x8277C9AC..E8).
        if (!(rw::math::vpu::Dot(lDirection, BrnMath::Flatten(lpAICar->GetDirection())) > KF_SLOW_TURN_DROP_OUT))   // flt_8300D710 == cos(20 deg)
            return;

        CGS_ASSERT_STREAM_AT(mpCar->mePreviousBehaviour != E_AI_BEHAVIOUR_SLOW_TURN,
                             "Nested slow turns!\n", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 1866);

        lpAICar->mePreviousBehaviour = lpAICar->meBehaviour;           // stw 0x14B8
        lpAICar->mfBehaviourTimer    = 0.0f;                           // stfs 0x14E0
        lpAICar->meBehaviour         = static_cast<EAIBehaviour>(3);   // stw 0x14B4, 3
        mfStuckTime                  = 0.0f;                           // stfs 0x1D04
        UpdateSteeringAngle(0.0f);
    }

    // ================================================================================
    // DoSlowTurn @0x8277CA88
    //
    // The behaviour-6 controls: steer AWAY from the side the route is on (the sign of
    // dot(routeDirection, carRight), negated by the vxor with the sign mask), then alternate
    // between a throttle phase and a brake phase every 3 seconds of behaviour time:
    //   phase = (s32)(mpCar->mfBehaviourTimer * 0.33333334)
    //   phase even -> mfAccelerator = 1 - clamp( speed / 20 mph, 0, 1)
    //   phase odd  -> mfBrake       = 1 - clamp(-speed / 20 mph, 0, 1)   (the console negates)
    // With no usable route the wheel is simply centred.
    //
    // NOTE the no-route arm (asm 0x8277CBC4) calls UpdateSteeringAngle(0.0f) and jumps to the
    // epilogue: it never reaches either throttle phase, so mfAccelerator and mfBrake keep the
    // zeroes CalculateCarControls wrote at its head. A routeless car in SLOW_TURN therefore
    // reports gas 0 / brake 0 / steer 0 every frame and coasts to a stop -- run6's `behaviour 6
    // ... gas 0.000000 ... speed 0.076035` line, reproduced exactly.
    // ================================================================================
    void AIDriver::DoSlowTurn(f32 lfTimeStep)
    {
        (void)lfTimeStep;   // the console reads only mpCar->mfBehaviourTimer here

        AICar* lpCar = mpCar;

        Vector2 lRouteDirection;
        if (ComputeRouteDirection(lRouteDirection))
        {
            // DWARF DoSlowTurn lists no local for the flattened right vector: 0x8277CAC8 GetRight, 0x8277CAD0 bl Flatten,
            // 0x8277CAF4 bl SgnNonZero<VecFloat> (0x8276A360), then the vxor with the 0x80000000 sign mask == negate.
            UpdateSteeringAngle(-rw::math::fpu::SgnNonZero(
                rw::math::vpu::Dot(lRouteDirection, BrnMath::Flatten(lpCar->GetRight()))));

            // PS3 0x9E9F04 divides by 3.0 (:136 KF_SLOW_TURN_DIRECTION_CHANGE_TIME); the XDK multiplies by
            // the folded reciprocal.
            const s32 liPhase = static_cast<s32>(lpCar->mfBehaviourTimer / KF_SLOW_TURN_DIRECTION_CHANGE_TIME);
            if ((liPhase % 2) == 0)
            {
                mfAccelerator = KF_MAX_SLOW_TURN_ACCELERATION
                              - rw::math::fpu::Clamp(lpCar->GetSpeed() / KF_SLOW_TURN_SPEED, 0.0f, 1.0f);      // flt_8300D718; stfs 0x1D28
            }
            else
            {
                mfBrake = KF_MAX_SLOW_TURN_ACCELERATION
                        - rw::math::fpu::Clamp(-(lpCar->GetSpeed() / KF_SLOW_TURN_SPEED), 0.0f, 1.0f);   // the console's fneg; stfs 0x1D2C
            }
        }
        else
        {
            UpdateSteeringAngle(0.0f);                                 // 0x8277CBC4 (the no-route arm sits after the main body)
        }
    }

    // ====================================================================================
    // CalculateCarControls @0x827998C0  -- THROTTLE/BRAKE/STEER DISPATCH.
    //
    // Clears the control outputs + flags, computes the desired speed (CalculateDesiredSpeed ->
    // mfDesiredSpeed), then dispatches on the CAR's behaviour (car+5300):
    //   0  (drive-to-line): CalculateSteeringAngle; if speed past KF_STOP_BRAKE_SPEED, force a
    //                       full brake (brake=1, forcedSpeed=0, useForcedSpeed=1);
    //   1-4,10 (driving)  : DoDrivingBehaviour;
    //   5  (quick turn)   : UpdateSteeringAngle(mQuickTurnSteeringLock);
    //   6  (slow turn)    : DoSlowTurn;
    //   7  (crashing)     : leave controls cleared;
    //   8  (launch/boost) : full accelerate (accel=1), forcedSpeed=-1, no boost/steer;
    //   9  (settle)       : CalculateSteeringAngle; light 0.2 brake;
    //   else              : assert "AI driver with unknown behaviour".
    // Finally asserts the steering angle is finite.
    // ====================================================================================
    void AIDriver::CalculateCarControls(f32 lfTimeStep, Vector3 lPlayerCarPosition,
                                        bool lbDoInRangeCatchup, CgsNumeric::Random* lpRandom)
    {
        // r6 (the module's Random) is set up by the caller and never read by the console body.
        (void)lpRandom;

        mfAccelerator      = 0.0f;  // 0x1D28
        mfBrake            = 0.0f;  // 0x1D2C
        mbUseForcedSpeed   = 0;     // 0x1D66
        mfForcedSpeed      = 0.0f;  // 0x1D18
        mbBoosting         = 0;     // 0x1D6B
        mfHandBrake        = 0.0f;  // 0x1D30
        mbWantToExitDrift  = 0;     // 0x1D64
        mbWantToEnterDrift = 0;     // 0x1D65

        // X360 @0x827998E4 `mr r4, r5` -- CalculateDesiredSpeed(v1 = the player position it was
        // handed, r4 = lbDoInRangeCatchup). Neither is read by that body (see the partfile).
        CalculateDesiredSpeed(lPlayerCarPosition, lbDoInRangeCatchup);   // -> mfDesiredSpeed

        switch (mpCar->meBehaviour)
        {
            case 0:
                CalculateSteeringAngle(lfTimeStep);
                if (mpCar->GetSpeed() > KF_STOP_BRAKE_SPEED)   // flt_8300D984 == 5 mph
                {
                    mfForcedSpeed    = 0.0f;       // 0x1D18
                    mfBrake          = 1.0f;       // 0x1D2C
                    mbUseForcedSpeed = 1;          // 0x1D66
                }
                break;

            case 1:
            case 2:
            case 3:
            case 4:
            case 10:
                DoDrivingBehaviour(lfTimeStep);
                break;

            case 5:
                UpdateSteeringAngle(mQuickTurnSteeringLock);     // 0x1CF8
                break;

            case 6:
                DoSlowTurn(lfTimeStep);
                break;

            case 7:
                break;

            case 8:
                mfBrake            = 0.0f;     // 0x1D2C (stfs f31)
                mbBoosting         = 0;        // 0x1D6B
                mbWantToExitDrift  = 0;        // 0x1D64
                mfAccelerator      = 1.0f;     // 0x1D28 (flt_82001C98 == 1.0)
                mbWantToEnterDrift = 1;        // 0x1D65
                mfSteeringAngle    = -1.0f;    // 0x1D24 (flt_820037C8 == -1.0) -- launch hard left
                break;

            case 9:
                CalculateSteeringAngle(lfTimeStep);
                mbUseForcedSpeed = 0;          // 0x1D66
                mfBrake          = 0.2f;   // 0x1D2C (flt_820C4300 == 0.2)
                break;

            default:
                CGS_FAIL_AT("AI driver with unknown behaviour", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2015);
                break;
        }

        CGS_ASSERT_AT(rw::math::vpu::IsValid(rw::math::vpu::VecFloat(mfSteeringAngle)), "RwMath::IsValid( mfSteeringAngle )", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2022);
    }

    // ====================================================================================
    // GetTargetPosition @0x8277CBF8  (sret Vector2)
    //
    // Where to aim THIS frame. When the car wants a direct-target line (mbIsDrivenByPlayer-style
    // flag @car+5450): aim at the car's position offset by its normalised facing (a unit-ahead
    // look point). Otherwise delegate to the SteeringFan's GetDrivingTarget. Returns the 2D point.
    // ====================================================================================
    Vector2 AIDriver::GetTargetPosition()
    {
        Vector2 l2dTargetPos;   // DWARF :2038 (the result; no lpCar local in the DWARF)

        if (mpCar->mbIsDrivenByPlayer)                           // lbz 0x154A(car)
        {
            // X360 @0x8277CC48..0x8277CC58: the POSITION is flattened with the same vrlimi pair
            // (lane0 <- .x, lane1 <- .z) before the unit facing is added
            // (`vmaddcfp128 v0, v13, v0, v127` @0x8277CCC4). ⛔ FIXED 2026-09-04 (aiwave R7): the
            // host read lPos.y (world height) into the ground lane.
            // The normalise's LAST multiply is fused with the position add: the rsqrt chain
            // (0x8277CC88..0x8277CCC0, `vmulfp128` squares, `vaddfp`, `vrsqrtefp` + two Newton
            // steps, no zero guard) leaves y2 in v0, then `vmaddcfp128 v0, v13(dir.xz), v0(y2),
            // v127(pos.xz)` @0x8277CCC4 == pos + dir * y2 with ONE rounding per lane.
            // [FX-AIBUZZ 2026-09-24 (FX-TAILS-A follow-up): was pos + Normalize2D(dir) -- the product
            //  dir * y2 rounded on its own, then the add]
            Convert3DVectorTo2D(mpCar->GetPosition(), l2dTargetPos);        // ARTIST 0x8277CC48..58 (PS3 line 2047)
            Vector2 lForward2D;
            Convert3DVectorTo2D(mpCar->GetDirection(), lForward2D);         // ARTIST 0x8277CC64..80 (DWARF h:2042)
            const __vector4 product = __vmulfp(lForward2D.mV, lForward2D.mV);
            const __vector4 dot = __vaddfp(__vspltw(product, 0), __vspltw(product, 1));
            const __vector4 one = __vcfsx(__vspltisw(1), 0);
            const __vector4 half = __vcfsx(__vspltisw(1), 1);
            __vector4 estimate = __vrsqrtefp(dot);
            __vector4 correction = __vnmsubfp(dot, __vmulfp(estimate, estimate), one);
            estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
            correction = __vnmsubfp(dot, __vmulfp(estimate, estimate), one);
            estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
            l2dTargetPos.mV = __vmaddfp(lForward2D.mV, estimate, l2dTargetPos.mV);
        }
        else
        {
            // X360 asm: SteeringFan::GetDrivingTarget(out, this+1808 (== mSteeringFan @0x710),
            // car, this+3872 (== mRacingLine @0xF20), this+6960 (== mRacingLineGenerator @0x1B30),
            // this (the driver's NearbyVehicles @0x000), 0).
            l2dTargetPos = mSteeringFan.GetDrivingTarget(mpCar,
                                                    &GetRacingLine(),
                                                    &mRacingLineGenerator,
                                                    GetNearbyVehicles(),
                                                    false);
        }



        return l2dTargetPos;
    }

    // ====================================================================================
    // CalculateSteeringAngle @0x8277CD18  -- THE CORE STEERING MATHS.
    //
    // When the racing line is initialised:
    //   1. heading = normalise2D( useful-or-plain car direction );
    //   2. target  = GetTargetPosition();  steeringTargetVector = normalise2D(target - 2DCarPos)
    //      (asserts the raw target delta is finite);
    //   3. angle   = FindSignedAngleBetween2DVectors( heading, steeringTargetVector ) -> stored to
    //      mfCalculatedSteeringAngle (asserts finite);
    //   4. PID step: choose the drift vs normal controller by the car's useful-direction flag;
    //      pid.Record(angle, dt); out = pid.GetOutput();
    //   5. mfPIDOutput = clamp( out, -1, +1 );  then UpdateSteeringAngle( mfPIDOutput ).
    // ====================================================================================
    void AIDriver::CalculateSteeringAngle(f32 lfTimeStep)
    {
        if (!mbIsRacingLineInitialised)
            return;

        // 1. current heading (DWARF l2DCarVelocity, :2084): SetZero, then the XZ ground plane of the
        //    useful or plain direction (Convert3DVectorTo2D inlined, the vrlimi pair @0x8277CD78/8C
        //    over the zeroed v127), then BOTH ground lanes tested against EPSILON
        //    (flt_820C3B70 == 1.1920929e-7, SDK IsZero(Vector2, VecFloat), @0x8277CD94..0x8277CE28).
        //    When BOTH lanes are within epsilon the vector is REPLACED with (1, 0) before the
        //    normalise (@0x8277CE44..0x8277CE58 stores 1.0/0.0/0/0 over it).
        Vector2 l2DCarVelocity;
        l2DCarVelocity.SetZero();
        if (GetCar()->mbIsDrifting)   // lbz 0x1544(car) == mbIsDrifting
            Convert3DVectorTo2D(GetCar()->GetUsefulDirection(), l2DCarVelocity);
        else
            Convert3DVectorTo2D(GetCar()->GetDirection(), l2DCarVelocity);

        if (rw::math::vpu::IsZero(l2DCarVelocity))
            l2DCarVelocity.Set(1.0f, 0.0f);
        l2DCarVelocity = rw::math::vpu::Normalize(l2DCarVelocity);

        // 2. target delta -> steering target vector. The RAW delta is stored to
        //    mSteeringTargetVector first (`stvx128 v0, r0, r30` @0x8277CED8) and only overwritten
        //    with the normalised one on the non-degenerate path (@0x8277D030).
        Vector2 l2dTargetPos;                                    // DWARF :2105
        l2dTargetPos = GetTargetPosition();
        mSteeringTargetVector = l2dTargetPos - m2DCarPos;        // 0x1C70 (raw)
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mSteeringTargetVector), "Invalid target vector", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2112);

        // The SAME per-lane epsilon test on the delta (@0x8277CF48..0x8277CFE0), but here a
        // degenerate delta SKIPS the normalise AND the angle call entirely: the asm branches to
        // 0x8277D080 with f30 still holding flt_82001CC0 == 0.0, so the PID records a ZERO error.
        f32 lfAngleToTarget = 0.0f;
        if (!rw::math::vpu::IsZero(mSteeringTargetVector))
        {
            mSteeringTargetVector = rw::math::vpu::Normalize(mSteeringTargetVector);         // 0x1C70 (normalised)

            // 3. signed planar angle heading -> steering target.
            lfAngleToTarget = FindSignedAngleBetween2DVectors(l2DCarVelocity, mSteeringTargetVector);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(rw::math::vpu::VecFloat(lfAngleToTarget)), "RwMath::IsValid( lfAngleToTarget )", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2127);
        }
        mfCalculatedSteeringAngle = lfAngleToTarget;             // 0x1D50

        // 4. Each arm records and clamps its own controller (PS3 :2132..:2140; ARTIST 0x8277D080..0x8277D0C8 merges the tails).
        //    fpu::Clamp<float> (DWARF) is the fsel ladder 0x8277D0B8..0x8277D0C4: a NaN output steers +1.0.
        if (GetCar()->IsDrifting())
        {
            mPIDControllerDrift.Record(lfAngleToTarget, lfTimeStep);                                       // 0x1B98
            mfPIDOutput = rw::math::fpu::Clamp(mPIDControllerDrift.GetOutput(), -1.0f, 1.0f);              // 0x1D54
        }
        else
        {
            mPIDController.Record(lfAngleToTarget, lfTimeStep);                                            // 0x1B34
            mfPIDOutput = rw::math::fpu::Clamp(mPIDController.GetOutput(), -1.0f, 1.0f);
        }

        UpdateSteeringAngle(mfPIDOutput);
    }

    // ================================================================================
    // HardShoulderSpeed @0x827930B8
    //
    // Slow to 75 % of the input speed as the car drifts onto the hard shoulder: t = clamp(
    // (roadPercentage - 0.85) * 10.000004, 0, 1); return lerp(inputSpeed, inputSpeed * 0.75, t).
    // ================================================================================
    f32 AIDriver::HardShoulderSpeed(f32 lfTopSpeed)
    {
        f32 lfPosition = mRacingLineGenerator.GetRoadPositionAsPercentage(&GetRacingLine(), mpCar);   // DWARF :2158
        lfPosition = (lfPosition - K_MIN_HARD_SHOULDER) / (K_MAX_HARD_SHOULDER - K_MIN_HARD_SHOULDER);   // :2160

        return rw::math::fpu::Lerp(lfTopSpeed, lfTopSpeed * KF_AI_HARD_SHOULDER_PROPORTION,
                                   rw::math::fpu::Clamp(lfPosition, 0.0f, 1.0f));
    }

    // ====================================================================================
    // ProximitySpeed @0x82770800
    //
    // Clamp the target speed by how close the car is to its proximity reference. t = clamp(
    // (proximityRef - 4.0) * 0.25, 0, 1). v = max( (currentSpeed - speedRef - 10 mph),
    // lfMinSpeed*0.5 ). Returns the lerp v + (lfMinSpeed - v) * t (drops toward lfMinSpeed as the
    // proximity ref grows; asm @0x827708C4/0x827708C8: vsubfp minSpeed-v, vmaddfp (minSpeed-v)*t+v).
    // ====================================================================================
    f32 AIDriver::ProximitySpeed(f32 lfTopSpeed)
    {
        const f32 lfProximity = rw::math::fpu::Clamp((GetRacingLine().mfImmediateDistanceToTrafficImpact - K_PROXIMITY_CLOSE)
                                                     / (K_PROXIMITY_FAR - K_PROXIMITY_CLOSE), 0.0f, 1.0f);          // DWARF :2179

        f32 lfSlowerThanTrafficAhead = mpCar->GetSpeed() - GetRacingLine().mfImmmediateApproachSpeedOfTrafficAhead
                                     - K_PROXIMITY_SPEED_REDUCTION;                                                 // DWARF :2189
        const f32 lfMinimumSpeed = lfTopSpeed * 0.5f;                                                               // DWARF :2193
        if (lfSlowerThanTrafficAhead < lfMinimumSpeed)                                                              // :2195
        {
            lfSlowerThanTrafficAhead = lfMinimumSpeed;                                                              // :2197
        }

        const f32 lfProximityTopSpeed = rw::math::vpu::Lerp(lfSlowerThanTrafficAhead, lfTopSpeed, lfProximity);     // DWARF :2200
        return lfProximityTopSpeed;                                                                                 // :2205
    }

    // ================================================================================
    // FindFinalDriftDirection @0x82793138
    //
    // Ask the racing-line generator for a point (speed * 1.1) metres ahead, floored at 10 m,
    // measured from m2DCarPos (this+7376).
    // ================================================================================
    bool AIDriver::FindFinalDriftDirection(Vector2& lrOutDirection)
    {
        f32 lfPointAhead = mpCar->GetSpeed() * KF_TIME_LOOK_AHEAD_FOR_DRIFT;   // DWARF :2220; * 1.1
        if (lfPointAhead < KF_MIN_DISTANT_LOOK_AHEAD_FOR_DRIFT)                                   // flt_820C4150 == 10
            lfPointAhead = KF_MIN_DISTANT_LOOK_AHEAD_FOR_DRIFT;

        // DWARF :2228 Vector2 lDummy, zeroed through the inlined rw::math::vpu::Vector2::SetZero (ARTIST
        // 0x82793180 vspltisw v0,0 / 0x827931A0 stvx128 into the stack slot handed to GetPointFarAhead).
        // DWARF/X360 argument order (CachePointAhead @0x82791424..44 is the attesting call site):
        // (lpRacingLine r4, lfDistanceAhead f1, lFrom2D v1, lrOutPosition r6, lrOutDirection r7).
        Vector2 lDummy;
        lDummy.SetZero();
        return mRacingLineGenerator.GetPointFarAhead(&GetRacingLine(), lfPointAhead, m2DCarPos,
                                                     lDummy, lrOutDirection) != false;   // ARTIST normalises the result (0x827931A8)
    }

    // DWARF BrnAIDriver.cpp:2252; no ARTIST copy, inlined in DoDrivingBehaviour (0x8279981C).
    void AIDriver::NoDriftRequired()
    {
        mfAngleForDrift    = 0.0f;                                         // PS3 :2254, 0x1D4C
        mbDriftingRequired = 0;                                            // :2255, 0x1D67
        mbWantToExitDrift  = 1;                                            // :2259, 0x1D64
        mbWantToEnterDrift = 0;                                            // :2260, 0x1D65
    }

    // ====================================================================================
    // ComputeRouteDirection @0x82766500
    //
    // Where to aim along the ROUTE: needs a valid route with >1 node. Take the car's next route
    // node; if it is node 0 (or earlier) aim toward node 1, else aim FROM the previous node TO the
    // next node. The direction is normalise2D(toNode - fromNode), written to lrOutDirection.
    // Returns true on success, false when there is no usable route.
    // ====================================================================================
    bool AIDriver::ComputeRouteDirection(Vector2& lrOutDirection)
    {
        const AICar* lpAICar = mpCar;                                      // DWARF :2277

        if (lpAICar->HasValidRoute())
        {
            const Route* lpRoute = lpAICar->GetRoute();                    // DWARF :2281

            // :2283, 0x82766548: a one-node route has no direction.
            if (lpRoute->GetNodeCount() > 1)
            {
                const s32        liNextRouteNodeIndex = lpAICar->GetNextRouteNodeIndex();       // DWARF :2285
                const RouteNode* lpNextNode = lpRoute->GetNode(liNextRouteNodeIndex);           // DWARF :2286
                Vector2          lRouteVector;                                                  // DWARF :2287

                if (liNextRouteNodeIndex > 0)                              // :2290
                {
                    lRouteVector = lpNextNode->GetPosition() - lpRoute->GetNode(liNextRouteNodeIndex - 1)->GetPosition();
                }
                else
                {
                    lRouteVector = lpRoute->GetNode(1)->GetPosition() - lpNextNode->GetPosition();
                }

                lrOutDirection = rw::math::vpu::Normalize(lRouteVector);   // :2298
                return true;                                               // :2299
            }
        }

        return false;
    }

    // ================================================================================
    // DetermineDriftSteeringAngle @0x827931D0
    //
    // Signed planar angle from the car's chosen direction (velocity for CAR_MOVING, facing for
    // CAR_FACING) to the racing line's final drift direction. Every early-out returns an
    // EXPLICIT 0.0 (loc_827931F4: `lfs f1, flt_82001CC0`):
    //   0x827931E8  racing line not initialised (lbz 0x1AF0)             -> 0.0
    //   0x8279322C  CAR_MOVING: lFrom = (vel.x, vel.z) (vrlimi128 8,0 / 4,1); when BOTH lanes fail
    //               |lane| > flt_820C3B70 (vandc sign mask, vcmpgtfp, 0x82793270..0x827932E0) the
    //               `b 0x827932F8` at 0x827932E4 takes the FACING instead
    //   0x827932F8  CAR_FACING (and that fallback): lFrom = (dir.x, dir.z) from GetDirection
    //   0x82793310..0x827933AC  the SAME per-lane test on the chosen vector, both selections:
    //               degenerate -> `bne loc_827931F4` -> 0.0, BEFORE FindFinalDriftDirection
    //   0x827933F8  FindFinalDriftDirection(this+0x1C70 == mSteeringTargetVector) false -> 0.0
    //   0x82793420  FindSignedAngleBetween2DVectors(normalised lFrom, mSteeringTargetVector)
    // (The rsqrt normalise is split around the FindFinalDriftDirection call on the console; it is
    // a pure function of lFrom, so it is written once here.) `!(|x| > eps)` keeps vcmpgtfp's NaN
    // lanes on the degenerate side.
    // ================================================================================
    f32 AIDriver::DetermineDriftSteeringAngle(EDriftDirectionSelection leSelection)
    {
        if (!GetRacingLine().mbIsInitialised)                       // lbz 0x1AF0
            return 0.0f;                                            // loc_827931F4

        Vector2 l2DCarVelocity;                                     // DWARF :2321
        if (leSelection == E_DRIFT_DIRECTION_SELECTION_CAR_MOVING)  // cmpwi r4,0
        {
            l2DCarVelocity.SetZero();                               // ARTIST 0x82793234 vspltisw v11,0
            Convert3DVectorTo2D(mpCar->GetVelocity(), l2DCarVelocity);   // @0x8276B570
            if (rw::math::vpu::IsZero(l2DCarVelocity))
                leSelection = E_DRIFT_DIRECTION_SELECTION_CAR_FACING;         // b 0x827932F8: a still car faces
        }
        if (leSelection == E_DRIFT_DIRECTION_SELECTION_CAR_FACING)
            Convert3DVectorTo2D(mpCar->GetDirection(), l2DCarVelocity);       // @0x8276B488

        if (rw::math::vpu::IsZero(l2DCarVelocity))
            return 0.0f;                                            // bne loc_827931F4 @0x827933AC
        l2DCarVelocity = rw::math::vpu::Normalize(l2DCarVelocity);

        // The out slot the X360 hands FindFinalDriftDirection is this+7280 == mSteeringTargetVector.
        if (!FindFinalDriftDirection(mSteeringTargetVector))
            return 0.0f;

        return FindSignedAngleBetween2DVectors(l2DCarVelocity, mSteeringTargetVector);
    }

    // ================================================================================
    // EstimateNeedForDrifting @0x82793438
    //
    // Below 30 mph never drift. Otherwise measure the drift steering angle from the car's MOVING
    // direction, cache it in mfAngleForDrift, and want a drift once |angle| exceeds 0.9 rad.
    // ================================================================================
    bool AIDriver::EstimateNeedForDrifting()
    {
        if (mpCar->GetSpeed() < K_MIN_DRIFT_SPEED)              // flt_8300DBE4 == 30 mph
            return false;

        const f32 lfAngle = DetermineDriftSteeringAngle(E_DRIFT_DIRECTION_SELECTION_CAR_MOVING);
        mfAngleForDrift = lfAngle;                                  // stfs 0x1D4C
        return std::fabs(lfAngle) > K_DRIFT_TRIGGER;         // 0.89999998
    }

    // ====================================================================================
    // CorneringTopSpeed @0x8277D0F0
    //
    // Clamp the target speed by how sharp the upcoming corner is. Computes two unsigned planar
    // angles -- between the car's useful direction and mBrakingRoadDir, and between that SAME
    // useful direction and the (m2DCarPos -> mBrakingAnticipationPos) racing-line direction --
    // whose MAX is the cornering angle, stored to mfAngleToBrakingTarget (asm @0x8277D238/0x8277D258:
    // fsubs is only the fsel condition, fsel picks max(angle1, angle2), not the difference). A ramp
    // clamp((angle - BASE)/RANGE, 0, 1) lerps from inputSpeed toward (inputSpeed * SCALE) to form
    // the cornering speed cap, returned to the caller (X360 returns it via fp1).
    // ====================================================================================
    f32 AIDriver::CorneringTopSpeed(f32 lfInputSpeed)
    {
        // DWARF :2428 l2DCarVelocity holds the car's useful DIRECTION (the name is the original's): SetZero, then
        // the XZ plane (ARTIST 0x8277D134..0x8277D15C vspltisw v12,0 + the vrlimi pair), normalised.
        Vector2 l2DCarVelocity;
        l2DCarVelocity.SetZero();
        Convert3DVectorTo2D(mpCar->GetUsefulDirection(), l2DCarVelocity);
        l2DCarVelocity = rw::math::vpu::Normalize(l2DCarVelocity);
        const f32 lfAngleBetweenDirections = FindUnsignedAngleBetween2DVectors(mBrakingRoadDir, l2DCarVelocity); // 0x1CB0, DWARF :2439

        // DWARF :2443 lCarToBrakingPos. The SECOND FindUnsignedAngleBetween2DVectors call reuses the
        // normalised useful direction (v2 := v125, the first normalise result) as its second argument.
        const Vector2 lCarToBrakingPos = rw::math::vpu::Normalize(mBrakingAnticipationPos - m2DCarPos);
        const f32 lfAngleToPosition = FindUnsignedAngleBetween2DVectors(lCarToBrakingPos, l2DCarVelocity);   // DWARF :2444

        // ARTIST 0x8277D238/0x8277D258: `fsubs a - b ; fsel` == SDK fpu::Max<float>(a, b).
        mfAngleToBrakingTarget = rw::math::fpu::Max(lfAngleBetweenDirections, lfAngleToPosition);   // 0x1CFC

        const f32 lfCornerSeverityRatio = rw::math::fpu::Clamp((mfAngleToBrakingTarget - KF_MIN_BRAKING_ANGLE)   // flt_82F3038C, 30 deg, DWARF :2453
                                                               / KF_BRAKING_ANGLE_RANGE,                         // flt_8300DC38, 60 deg
                                                               0.0f, 1.0f);

        // The lerp runs from lfTopSpeed * KF_AI_MAX_BRAKING_SPEED_PROPORTION (1.0, so the multiply folds
        // away and 0x820C41B8 is never read) to lfTopSpeed * KF_AI_MIN_BRAKING_SPEED_PROPORTION (0.75, read
        // from the TU's pooled 0.75 at 0x820C41FC): SDK VecFloat Lerp, vsubfp + vmaddfp (0x8277D254/0x8277D2A0).
        const f32 lfMinCornerSpeed = lfInputSpeed * KF_AI_MIN_BRAKING_SPEED_PROPORTION;   // DWARF :2461, flt_820C41FC
        const f32 lfMaxCornerSpeed = lfInputSpeed * KF_AI_MAX_BRAKING_SPEED_PROPORTION;   // DWARF :2462
        return rw::math::vpu::Lerp(lfMaxCornerSpeed, lfMinCornerSpeed, lfCornerSeverityRatio).GetFloat();   // :2470
    }

    // ================================================================================
    // CalculateDesiredSpeed @0x827934C0 .. 0x82793560  (NO IDA export -- image bytes)
    //
    // The speed the controls chase this frame. Start at the car's own desired speed
    // (AICar::mfSpeedOutOfRange, the CalcDesiredSpeed result), cap it by the three limiters in
    // turn (hard shoulder, proximity, cornering) and finally scale by how straight the chosen
    // steering-fan ray is:
    //   mfTopSpeed      = mpCar->mfSpeedOutOfRange
    //   f31 = HardShoulderSpeed(mfTopSpeed) ; f30 = ProximitySpeed(mfTopSpeed)
    //   f1  = CorneringTopSpeed(mfTopSpeed)
    //   mfDesiredSpeed  = min(f1, f31)                      (fsel @0x82793514)
    //   mfDesiredSpeed  = min(mfDesiredSpeed, f30)          (fsel @0x82793520)
    //   mfDesiredSpeed *= mSteeringFan.GetSpeedRatio() * 0.75 + 0.25
    // Neither parameter is read by the console body (the caller sets them up because the DWARF
    // signature is CalculateDesiredSpeed(Vector3, bool)).
    // ================================================================================
    void AIDriver::CalculateDesiredSpeed(Vector3 lPlayerCarPosition, bool lbDoInRangeCatchup)
    {
        (void)lPlayerCarPosition;
        (void)lbDoInRangeCatchup;

        mfTopSpeed = mpCar->GetDesiredSpeed();            // lfs 0x14E8(car) -> stfs 0x1D14

        // DWARF (_compile/BrnWorldAIUnity.cpp) locals :2488/:2491/:2494/:2500 and two
        // rw::math::fpu::Min<float> calls (fsel 0x82793514 / 0x82793520; the console stores
        // mfDesiredSpeed after each, 0x82793518 / 0x82793524).
        const f32 lfHardShoulderTopSpeed = HardShoulderSpeed(mfTopSpeed);
        const f32 lfProximityTopSpeed    = ProximitySpeed(mfTopSpeed);
        const f32 lfCorneringTopSpeed    = CorneringTopSpeed(mfTopSpeed);

        mfDesiredSpeed = rw::math::fpu::Min(lfCorneringTopSpeed, lfHardShoulderTopSpeed);
        mfDesiredSpeed = rw::math::fpu::Min(mfDesiredSpeed, lfProximityTopSpeed);

        const f32 lfSteeringFan = mSteeringFan.GetSpeedRatio();     // @0x82779B90 (r3 = this + 0x710)
        mfDesiredSpeed = (lfSteeringFan * 0.75f + 0.25f) * mfDesiredSpeed;
    }

    // ================================================================================
    // IsStuck @0x82766670
    //
    // Has this car been crawling long enough to be reported stuck? Never in the first 10 s of a
    // race for a non-default route finder, never while inactive, and the threshold is 0.75 s for
    // the (AI-shadowed) PLAYER car and 5 s for everyone else.
    // ================================================================================
    bool AIDriver::IsStuck()
    {
        f32 lfStuckTime = KF_AI_TIME_FOR_BEING_STUCK;                      // DWARF :2517, 5.0 (f31 loaded at 0x82766690, before the assert)

        CGS_ASSERT_AT(mpCar != NULL, "mpCar != NULL", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2519);

        if (!mpCar->IsInFreeRoam() && mpCar->mfRaceTimer < KF_RACE_STUCK_FREE_TIME)   // :2522, flt_820C4150 == 10.0
        {
            return false;
        }

        if (mpCar->IsPlayerCar() && !mpCar->IsDrivenByPlayer())            // :2527
        {
            lfStuckTime = KF_PLAYER_TIME_FOR_BEING_STUCK;                  // flt_820C41FC == 0.75
        }

        return mbIsActive && mfStuckTime > lfStuckTime;                    // :2533
    }

    // ================================================================================
    // GetIndexOfFurthestVehicle @0x8277D2E0 (DWARF BrnAIDriver.cpp:2549..2566)
    //
    // Nominates the avoidance slot to evict when the 16-slot list is full (AddNearbyTraffic-
    // ToAvoidance `bl` @0x8277D594, AddNearbyAIToAvoidance @0x8277D834; both drop the candidate on
    // -1). Export hole, read with ppcdis + vmx128.py raw fields; the PS3 twin @0xA02810 is the same
    // code:
    //   0x8277D2FC  vmr128 v123, v1                         lNewPosition
    //   0x8277D308  bl AICar::GetPosition (mpCar @+0x1CE0)  lCarPosition
    //   0x8277D330  vrlimi128 v12,v13,8,0 (0x19886F10) ; 0x8277D344 vrlimi128 v124,v13,4,1
    //               (0x1B846F5C)                            lCar2DPosition = (pos.x, pos.z)
    //   0x8277D34C  vsubfp128 v0 = v123 - v124 ; x*x + y*y ; vrsqrtefp + 2 Newton-Raphson ; * lenSq ;
    //               vsel 0 when lenSq == 0 -> f31           the candidate's distance from the car
    //   0x8277D318  li r23,-1 ; 0x8277D320 li r30,0 ; 0x8277D324 r24 = this+0x10 (&mVehicle[0].mCentre)
    //   0x8277D3CC  loop while r30 < miCount (lwz 0x700 every pass: NearbyVehicles::GetCount inlined
    //               with its :2912/:2913 asserts; GetVehiclePointer's :2942/:2943 asserts inside)
    //   0x8277D460  the same 2D magnitude of mVehicle[i].mCentre - lCar2DPosition
    //   0x8277D4C8  fcmpu f0,f31 ; 0x8277D4CC ble skip (raw 0x40990008 = bc 4,cr6.gt) ;
    //               mr r23,r30  (r24 += 0x70, r30 += 1)
    //   0x8277D4E0  mr r3,r23
    // f31 is NEVER rewritten inside the loop (PS3 identical), so the answer is the LAST entry
    // farther from the car than the candidate -- not the farthest one -- and -1 when none is.
    // ble is taken whenever GT is clear -- on <, == AND UNORDERED -- so only an ORDERED `d > ref`
    // nominates: a NaN entry distance (or a NaN candidate distance) is skipped. (FX-NANPOL
    // 2026-09-24: the earlier `!(d <= ref)` nominated an unordered entry.)
    // ================================================================================
    s32 AIDriver::GetIndexOfFurthestVehicle(Vector2 lNewPosition)
    {
        Vector3 lCarPosition;                                        // DWARF :2551 (a value)
        lCarPosition = mpCar->GetPosition();
        Vector2 lCar2DPosition;                                      // DWARF :2554
        Convert3DVectorTo2D(lCarPosition, lCar2DPosition);   // DWARF BrnAIUtils.cpp:138, inlined: ARTIST 0x8277D330..44

        const f32 lDistanceToDriver = rw::math::vpu::Magnitude(lNewPosition - lCar2DPosition);   // ARTIST 0x8277D34C

        s32       lCacheIndex = -1;
        const f32 lfFurthest  = lDistanceToDriver;
        for (s32 lNewIndex = 0; lNewIndex < mNearbyVehicles.GetCount(); ++lNewIndex)
        {
            const f32 lfNewSeperation = rw::math::vpu::Magnitude(mNearbyVehicles.GetVehiclePointer(lNewIndex)->mCentre - lCar2DPosition);

            if (lfNewSeperation > lfFurthest)
                lCacheIndex = lNewIndex;
        }
        return lCacheIndex;
    }

    // ================================================================================
    // AddNearbyTrafficToAvoidance @0x8277D4F8
    //
    // Copy one traffic entity into the avoidance list: its velocity and centre verbatim, type
    // E_NEARBY_TRAFFIC(0), no race-car index (-1), and four HNG boundary lines around the closed
    // quad formed by bounding-box corners 2, 3, 7 and 6 (the entity reads at +80 / +96 / +160 /
    // +144 == maBBCorners[2] / [3] / [7] / [6], each flattened to 2D).
    // ================================================================================
    bool AIDriver::AddNearbyTrafficToAvoidance(const BrnTraffic::BrnTrafficIO::TrafficAIEntity* lpEntity)
    {
        CGS_ASSERT_AT(mNearbyVehicles.GetCount() >= 0, "mNearbyVehicles.GetCount() >= 0", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2591);   // :2591
        CGS_ASSERT_AT(mNearbyVehicles.GetCount() <= NearbyVehicles::KI_MAX_NEARBY_VEHICLES,
                   "mNearbyVehicles.GetCount() <= KI_MAX_NEARBY_TRAFFIC", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2592);                // :2592

        s32 lNewIndex;                                                          // DWARF :2594
        if (mNearbyVehicles.IsFull())                                           // PS3 :2596
        {
            lNewIndex = GetIndexOfFurthestVehicle(lpEntity->mCentre);           // :2600, v1 = entity+16
            if (lNewIndex == -1)                                                // :2602
            {
                return false;
            }
        }
        else
        {
            lNewIndex = mNearbyVehicles.GetCount();                             // :2610
            mNearbyVehicles.Next();                                             // :2612
        }

        NearbyVehicle* lpVehicle = mNearbyVehicles.GetVehiclePointer(lNewIndex);   // DWARF :2615

        lpVehicle->mCentre   = lpEntity->mCentre;                 // stvx v0, r3, 16
        lpVehicle->mVelocity = lpEntity->mVelocity;               // stvx v0, r0, r3
        lpVehicle->mType                = E_NEARBY_TRAFFIC;                       // stw  0, +32
        lpVehicle->meGlobalRaceCarIndex = static_cast<EGlobalRaceCarIndex>(-1);   // stw -1, +36

        // DWARF :2624 laFlattenedCorners; the four lines are SetVerts inlined (ARTIST 0x8277D5CC..)
        Vector2 laFlattenedCorners[4];
        Convert3DVectorTo2D(lpEntity->maBBCorners[2], laFlattenedCorners[0]);   // lvx r31, 80
        Convert3DVectorTo2D(lpEntity->maBBCorners[3], laFlattenedCorners[1]);   // lvx r31, 96
        Convert3DVectorTo2D(lpEntity->maBBCorners[7], laFlattenedCorners[2]);   // lvx r31, 160
        Convert3DVectorTo2D(lpEntity->maBBCorners[6], laFlattenedCorners[3]);   // lvx r31, 144
        lpVehicle->maHNGLines[0].SetVerts(laFlattenedCorners[0], laFlattenedCorners[1]);
        lpVehicle->maHNGLines[1].SetVerts(laFlattenedCorners[1], laFlattenedCorners[2]);
        lpVehicle->maHNGLines[2].SetVerts(laFlattenedCorners[2], laFlattenedCorners[3]);
        lpVehicle->maHNGLines[3].SetVerts(laFlattenedCorners[3], laFlattenedCorners[0]);
        return true;
    }

    // ================================================================================
    // AddNearbyAIToAvoidance @0x8277D6E0
    //
    // Copy one rival (or the player) into the avoidance list. Rejected outright when the other car
    // is more than 200 m away, or is BEHIND this car (dot of the separation with this car's useful
    // direction < 0) and is not the player. The stored velocity is the other car's velocity, or
    // its useful direction when it is barely moving (|v|^2 < 1). The type is E_NEARBY_PLAYER(2)
    // for the player car and E_NEARBY_AI(1) otherwise, and the four HNG lines box the car's centre
    // by +-2 m in x and y.
    // ================================================================================
    bool AIDriver::AddNearbyAIToAvoidance(const AICar* lpCar)
    {
        // ARTIST 0x8277D708/0x8277D71C: the driver's car is fetched FIRST (right-to-left argument
        // order), then the other car; v127 = other - mine.
        const Vector3 lDiffThemToUs = lpCar->GetPosition() - mpCar->GetPosition();   // DWARF :2651
        const f32 lfDistBetweenCarsSquared = rw::math::vpu::MagnitudeSquared(lDiffThemToUs);   // DWARF :2652, vmsum3fp128 + stvx/lfs (0x8277D72C..38)

        if (lfDistBetweenCarsSquared > KF_MAX_DIST_SQUARED_FOR_AI_AVOIDANCE)  // :96, read from the 40000 __real 0x8201C220 (IsPlayerBuzzable loads it first)
            return false;

        const f32 lfDot = rw::math::vpu::Dot(lDiffThemToUs, mpCar->GetUsefulDirection());   // DWARF :2660, 0x8277D758
        if (lfDot < 0.0f && !lpCar->mbIsPlayer)         // lbz 0x1549
            return false;

        CGS_ASSERT_AT(mNearbyVehicles.GetCount() >= 0, "mNearbyVehicles.GetCount() >= 0", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2674);    // :2674
        CGS_ASSERT_AT(mNearbyVehicles.GetCount() <= NearbyVehicles::KI_MAX_NEARBY_VEHICLES,
                   "mNearbyVehicles.GetCount() <= KI_MAX_NEARBY_TRAFFIC", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2675);                 // :2675

        Vector2 lCentrePos;                                         // DWARF :2677
        Convert3DVectorTo2D(lpCar->GetPosition(), lCentrePos);       // the console re-fetches it (ARTIST 0x8277D7EC..14)

        s32 lNewIndex;                                              // DWARF :2680
        if (mNearbyVehicles.IsFull())                               // PS3 :2682
        {
            lNewIndex = GetIndexOfFurthestVehicle(lCentrePos);      // :2686
            if (lNewIndex == -1)                                    // :2688
            {
                return false;
            }
        }
        else
        {
            lNewIndex = mNearbyVehicles.GetCount();                 // :2696
            mNearbyVehicles.Next();                                 // :2698
        }

        NearbyVehicle* lpNearby = mNearbyVehicles.GetVehiclePointer(lNewIndex);   // DWARF :2701

        // DWARF :2703. vcmpgtfp 1.0 > |v|^2 -> the car is barely moving, use its useful direction instead.
        const f32 KF_TOO_SLOW_FOR_MEANINGFUL_SPEED = 1.0f;         // ARTIST 0x8277D89C lfs 0x82001C98
        if (rw::math::vpu::MagnitudeSquared(lpCar->GetVelocity()) < KF_TOO_SLOW_FOR_MEANINGFUL_SPEED)
            Convert3DVectorTo2D(lpCar->GetUsefulDirection(), lpNearby->mVelocity);   // stvx r31 (0x8277D910)
        else
            Convert3DVectorTo2D(lpCar->GetVelocity(), lpNearby->mVelocity);

        // DWARF :2715/:2716 local statics, built on first use (.bss 0x8300DC90 / 0x8300DC80, guard
        // bits 1 / 2 of 0x8300DCA0; 0x8277D8F8..0x8277D974).
        static const Vector2 K_BB_X_OFFSET(2.0f, 0.0f);
        static const Vector2 K_BB_Z_OFFSET(0.0f, 2.0f);

        lpNearby->mCentre = lCentrePos;                            // PS3 :2719, stvx v127, r31, 16
        if (lpCar->IsPlayerCar())                                  // :2721
        {
            lpNearby->mType = E_NEARBY_PLAYER;                     // :2723, stw +32
        }
        else
        {
            lpNearby->mType = E_NEARBY_AI;                         // :2727
        }
        lpNearby->meGlobalRaceCarIndex =
            static_cast<EGlobalRaceCarIndex>(lpCar->miRaceCarIndex);   // stw +36 (car+0x14C4)

        // ARTIST 0x8277D9B4..D4 computes the four corners in full registers (DWARF :2733).
        Vector2 laFlattenedCorners[4];
        laFlattenedCorners[0] = (lCentrePos - K_BB_X_OFFSET) + K_BB_Z_OFFSET;
        laFlattenedCorners[1] = (lCentrePos + K_BB_X_OFFSET) + K_BB_Z_OFFSET;
        laFlattenedCorners[2] = (lCentrePos + K_BB_X_OFFSET) - K_BB_Z_OFFSET;
        laFlattenedCorners[3] = (lCentrePos - K_BB_X_OFFSET) - K_BB_Z_OFFSET;

        lpNearby->maHNGLines[0].SetVerts(laFlattenedCorners[0], laFlattenedCorners[1]);
        lpNearby->maHNGLines[1].SetVerts(laFlattenedCorners[1], laFlattenedCorners[2]);
        lpNearby->maHNGLines[2].SetVerts(laFlattenedCorners[2], laFlattenedCorners[3]);
        lpNearby->maHNGLines[3].SetVerts(laFlattenedCorners[3], laFlattenedCorners[0]);
        return true;
    }

    // DWARF BrnAIDriver.cpp:2755; no ARTIST copy, inlined in Prepare (0x82792CE8).
    void AIDriver::ClearNearbyVehicles()
    {
        mNearbyVehicles.Reset();
    }

    // ================================================================================
    // ResetAttribSysValues @0x8278B2B0
    //
    // Re-seed the per-car steering tunables from the AttribSys. Always resets the two PID
    // controllers first; then, with a car bound, reads the burnoutcarasset -> physicsvehiclehandling
    // (RefSpec @+0x158) -> physicsvehiclesteeringattribs (RefSpec @+0x18) chain and takes
    //   mfTimeToLookAheadForDrift        = steering data +0x34
    //   mfMinDistanceToLookAheadForDrift = steering data +0x30
    // With no car it uses the two rodata defaults (1.1 / 10.0).
    // ================================================================================
    void AIDriver::ResetAttribSysValues()
    {
        ResetPIDTuningState();                                    // @0x8277DA48

        // `NULL != GetCar()`: ARTIST's signed compare (cmpwi 0x8278B2CC), as in ResetPIDTuningState.
        if (NULL != GetCar())
        {
            // ARTIST8278B2D4..8278B344: keyed car -> handling -> steering. DWARF locals
            // lBaseCarAsset (cpp:2774), lHandling (:2775), lSteeringAttribs (:2776).
            Attrib::Gen::burnoutcarasset lBaseCarAsset(mpCar->mCarAssetAttribKey, 0);
            Attrib::Gen::physicsvehiclehandling lHandling(
                const_cast<Attrib::Collection*>(const_cast<Attrib::RefSpec&>(lBaseCarAsset.PhysicsVehicleHandlingAsset()).GetCollection()), 0);
            Attrib::Gen::physicsvehiclesteeringattribs lSteeringAttribs(
                const_cast<Attrib::Collection*>(lHandling.PhysicsVehicleSteeringAttribs().GetCollection()), 0);
            mfTimeToLookAheadForDrift = lSteeringAttribs.AiLookAheadTimeForDrift();
            mfMinDistanceToLookAheadForDrift = lSteeringAttribs.AiMinLookAheadDistanceForDrift();

            return;
        }

        mfMinDistanceToLookAheadForDrift = KF_MIN_DISTANT_LOOK_AHEAD_FOR_DRIFT;   // stfs 0x1D40
        mfTimeToLookAheadForDrift        = KF_TIME_LOOK_AHEAD_FOR_DRIFT;    // stfs 0x1D3C
    }

    // ================================================================================
    // ResetPIDTuningState @0x8277DA48
    //
    // Re-Prepare the two steering PID controllers with their fixed {P, I, D} triples:
    //   mPIDController      (this+0x1B34) = {1.5, 0.0, 0.5}
    //   mPIDControllerDrift (this+0x1B98) = {2.0, 0.0, 1.0}
    // The console ALSO constructs and immediately destructs the burnoutcarasset ->
    // physicsvehiclehandling -> physicsvehiclesteeringattribs Attrib chain when a car is bound
    // (0x8277DA68..0x8277DAC4) WITHOUT reading a single field out of it -- the whole block is the
    // Attrib layer's own validation/lifetime sequence, preserved before the PID prepares.
    // ================================================================================
    // DWARF BrnAIDriver.cpp:2798..2804: the gains are file-scope constants defined just above this
    // function (ARTIST AI unity .rdata 0x820C4254..0x820C4268 = 1.5, 0.0, 0.5, 2.0, 0.0, 1.0).
    const f32 KF_P      = 1.5f;     // :2798
    const f32 KF_I      = 0.0f;     // :2799
    const f32 KF_D      = 0.5f;     // :2800
    const f32 KF_DRIFTP = 2.0f;     // :2802
    const f32 KF_DRIFTI = 0.0f;     // :2803
    const f32 KF_DRIFTD = 1.0f;     // :2804

    void AIDriver::ResetPIDTuningState()
    {
        // `NULL != GetCar()` (DWARF: GetCar is called) is the signed compare ARTIST has (cmpwi
        // 0x8277DA60); DWARF locals lBaseCarAsset (cpp:2812), lHandling (:2813), lSteeringAttribs (:2814).
        if (NULL != GetCar())
        {
            //8277DA68..8277DAC4: preserve both validation and balanced instance lifetimes.
            Attrib::Gen::burnoutcarasset lBaseCarAsset(mpCar->mCarAssetAttribKey, 0);
            Attrib::Gen::physicsvehiclehandling lHandling(
                const_cast<Attrib::Collection*>(const_cast<Attrib::RefSpec&>(lBaseCarAsset.PhysicsVehicleHandlingAsset()).GetCollection()), 0);
            Attrib::Gen::physicsvehiclesteeringattribs lSteeringAttribs(
                const_cast<Attrib::Collection*>(lHandling.PhysicsVehicleSteeringAttribs().GetCollection()), 0);
        }

        // DWARF: non-const float32_t[3] lafPIDCoefficients (cpp:2817) / lafDriftPIDCoefficients (:2818).
        f32 lafPIDCoefficients[3]      = { KF_P, KF_I, KF_D };  // ARTIST 0x8277DAD4 loads 0x82004D04, the unit's first 1.5f (one symbol per float value)
        f32 lafDriftPIDCoefficients[3] = { KF_DRIFTP, KF_DRIFTI, KF_DRIFTD };

        mPIDController.Prepare(lafPIDCoefficients);           // r3 = this + 0x1B34
        mPIDControllerDrift.Prepare(lafDriftPIDCoefficients); // r3 = this + 0x1B98
    }

    //
    // CalculateSteeringAngle owns the heading and the target position as locals; UpdateSteeringAngle

    // ====================================================================================
    // UpdateSteeringAngle @0x827708F0  -- the STEER ACTUATOR.
    //
    // Step the stored steering angle toward lfTargetAngle. The target is FLIPPED when the car is
    // reversing (speed < 0). The per-frame step rate is behaviour-dependent (non-player cars use
    // 1.0; player cars pick a rate by meBehaviour). Then StepTo() the angle and store it.
    // NOTE the AI rate is 1.0, so for a rival StepTo SNAPS: mfSteeringAngle == lfTargetAngle.
    // ====================================================================================
    void AIDriver::UpdateSteeringAngle(f32 lfSteeringAngle)
    {
        if (GetCar()->GetSpeed() < 0.0f)
            lfSteeringAngle = -lfSteeringAngle;

        if (GetCar()->IsPlayerCar())
        {
            if (GetCar()->meBehaviour == E_AI_BEHAVIOUR_ROLLING_START ||
                GetCar()->meBehaviour == E_AI_BEHAVIOUR_POST_RACE_WIN ||
                GetCar()->meBehaviour == E_AI_BEHAVIOUR_POST_RACE_LOSE)
            {
                mfSteeringAngle = StepTo(mfSteeringAngle, lfSteeringAngle, KF_PLAYER_ROLLING_START_STEERING_STEP);
            }
            else
            {
                if (GetCar()->meBehaviour == E_AI_BEHAVIOUR_DRIVE_THRU)
                    mfSteeringAngle = StepTo(mfSteeringAngle, lfSteeringAngle, KF_PLAYER_DRIVE_THRU_STEERING_STEP);
                else
                    mfSteeringAngle = StepTo(mfSteeringAngle, lfSteeringAngle, KF_PLAYER_STEERING_STEP);
            }
        }
        else
        {
            mfSteeringAngle = StepTo(mfSteeringAngle, lfSteeringAngle, KF_AI_STEERING_STEP);
        }
    }

    // NearbyVehicles::GetCount @0x82766748, DWARF BrnAIDriver.cpp:2910.
    s32 NearbyVehicles::GetCount() const
    {
        CGS_ASSERT_AT(miCount >= 0,
            "miCount >= 0",
                CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2912 /* ARTIST 0x8276677C */);
        CGS_ASSERT_AT(miCount <= KI_MAX_NEARBY_VEHICLES,
            "miCount <= KI_MAX_NEARBY_TRAFFIC",
                CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2913 /* ARTIST 0x827667A4 */);
        return miCount;
    }

    // ================================================================================
    // NearbyVehicles::Next @0x827667D8
    //
    // Claim the next free slot: both asserts, then the unconditional `++miCount`.
    // ================================================================================
    void NearbyVehicles::Next()
    {
        CGS_ASSERT_AT(miCount >= 0, "miCount >= 0", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2921);
        CGS_ASSERT_AT(miCount < KI_MAX_NEARBY_VEHICLES, "miCount < KI_MAX_NEARBY_TRAFFIC", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2922);
        ++miCount;                                                                // stw 0x700
    }

    // DWARF BrnAIDriver.cpp:2934; no ARTIST copy, inlined in AddNearbyTrafficToAvoidance (0x8277D568..0x8277D584, the
    // materialised bool) and AddNearbyAIToAvoidance (0x8277D800..0x8277D828).
    bool NearbyVehicles::IsFull() const
    {
        if (miCount >= KI_MAX_NEARBY_VEHICLES)
        {
            return true;
        }

        return false;
    }

    // ================================================================================
    // NearbyVehicles::GetVehiclePointer @0x82766870
    //
    // &mVehicle[liEntry] (stride 0x70 on both console and host -- NearbyVehicle is pointer-free).
    // ================================================================================
    NearbyVehicle* NearbyVehicles::GetVehiclePointer(s32 liEntry)
    {
        CGS_ASSERT_AT(liEntry >= 0,
            "liEntry >= 0", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2942 /* ARTIST 0x8276689C */);                                 // :2942
        CGS_ASSERT_AT(liEntry < KI_MAX_NEARBY_VEHICLES,
            "liEntry < KI_MAX_NEARBY_TRAFFIC", CGS_ARTIST_UNITY_BRNAIDRIVER_CPP_FILE, 2943 /* ARTIST 0x827668C0 */);  // :2943

        return &mVehicle[liEntry];                                                // mulli 0x70; add
    }

}

#undef CGS_ARTIST_FILE_BRNAICAR_H
