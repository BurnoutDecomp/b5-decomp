
#define CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/RacingLine/BrnAISteeringFan.cpp"
#include "GameSource/World/AI/RacingLine/BrnAISteeringFan.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "rw/math/fpu/scalar_operation.h"            // rw::math::fpu::Abs (GetSpeedRatio, DWARF)
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/fpu/trig.h"                        // rw::math::fpu::DegToRad (KF_STEER_AT_LOW_SPEED)
#include "SDKs/EATech/include/rw/math/vpu/trig.h"          // rw::math::vpu::Cos (Prepare, DWARF call list)
#include "GameShared/GameClasses/Core/CgsCoreConstants.h" // CgsCore::KF_MPH_TO_MPS (KF_GUESSED_MAX_SPEED)

#include <cfloat>   // FLT_MAX (0x7F7FFFFF)
#include <cmath>    // std::cos (XMVectorCos), std::fabs
#include <cstdlib>  // [DIAG] getenv (BRN_AI_FAN_DIAG)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG] BRN_AI_FAN_DIAG witness
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // StartMonitor/StopMonitor (UpdateWeightings)

// FOLDED FROM BrnAISteeringFan_Aggression.cpp
#include "GameSource/World/AI/RacingLine/BrnAISteeringFan.h"

#include "GameSource/World/AI/BrnAICar.h"                             // AICar getters
#include "SharedClasses/World/BrnCollisionTag.h"   // BrnWorld::KI_INVALID_SECTION_INDEX (DWARF h:45)
#include "GameSource/World/AI/BrnAIDriver.h"                          // NearbyVehicle / NearbyVehicles
#include "GameSource/World/AI/BrnAIUtils.h"                           // DistancePosVelToOrigin
#include "GameSource/World/AI/Route/BrnRacingLine.h"                  // RacingLine
#include "GameSource/Math/BrnMathUtils.h"                             // BrnMath::Flatten
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                    // CGS_ASSERT

#include <cfloat>   // FLT_MAX (flt_8204F664, FindNeabyAIInTraffic's lfBestProximity seed)
#include <cmath>    // std::sqrt / std::fabs (the vrsqrtefp and vandc sequences)

// FOLDED FROM BrnAISteeringFan_HNG.cpp
#include "GameSource/World/AI/RacingLine/BrnAISteeringFan.h"

#include "GameSource/World/AI/Route/BrnRacingLine.h"                  // RacingLine + SectionData
#include "GameSource/World/AI/RacingLine/BrnHardNoGoMap.h"            // HardNoGoMap
#include "GameSource/World/AI/RacingLine/BrnRacingLineGenerator.h"    // RacingLineGenerator + the gates

#include <cfloat>   // FLT_MAX (0x7F7FFFFF)
#include <cmath>    // std::sqrt (the vrsqrtefp + two-Newton-step length in FanIntersectsEdge), std::fmaf

#ifndef BRN_AI_STEERINGFAN_HNG_PRESENT
#define BRN_AI_STEERINGFAN_HNG_PRESENT BRN_AI_RACINGLINE_STACK_PRESENT
#endif

// FOLDED FROM BrnAISteeringFan_Target.cpp
#include "GameSource/World/AI/RacingLine/BrnAISteeringFan.h"

#include "GameSource/World/AI/BrnAICar.h"            // AICar::IsPlayerCar
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include <cfloat>   // FLT_MAX (the -3.4028235e38 / +3.4028235e38 seeds)

// FOLDED FROM BrnAISteeringFan_Traffic.cpp
#include "GameSource/World/AI/RacingLine/BrnAISteeringFan.h"

#include "GameSource/World/AI/BrnAICar.h"                             // AICar::GetSpeed/GetPosition/GetDirection
#include "GameSource/World/AI/BrnAIDriver.h"                          // NearbyVehicle / NearbyVehicles / ENearbyType
#include "GameSource/World/AI/BrnAIUtils.h"                           // BrnAI::DistancePosVelToOrigin
#include "GameSource/World/AI/Route/BrnRacingLine.h"                  // RacingLine
#include "GameSource/Math/BrnMathUtils.h"                             // BrnMath::Flatten (XZ ground plane)
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT

#include <cmath>    // std::sqrt (the vrsqrtefp + Newton chains), std::fabs, std::fmaf (the row lerps)

// FOLDED FROM BrnAISteeringFan_Weightings.cpp
#include <xtl.h>
#include "GameSource/World/AI/RacingLine/BrnAISteeringFan.h"

#include "GameSource/World/AI/BrnAICar.h"                             // AICar getters
#include "GameSource/World/AI/BrnAIDriver.h"                          // NearbyVehicle / NearbyVehicles
#include "GameSource/World/AI/BrnAIUtils.h"                           // FindSignedAngleBetween2DVectors
#include "GameSource/World/AI/Route/BrnRacingLine.h"                  // RacingLine
#include "GameSource/World/AI/RacingLine/BrnRacingLineGenerator.h"    // RacingLineGenerator + the two gates
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT

#include "SDKs/XboxMath/XMVectorSinCos.h"  // XboxMath::XMVectorSinCos (GenerateFanVectors' inlined SinCos)

#include <cmath>    // std::fmaf (the fmadds / vmaddfp sites), std::fabs, std::sqrt

// BrnAI::SteeringFan -- the four small members the AIDriver chain needs every frame / at Prepare.
// The 26 weighting/target members (UpdateWeightings, GetDrivingTarget, the Include* contributors,
// ...) are NOT here; AIDriver gates its calls to them behind BRN_AI_RACINGLINE_STACK_PRESENT.
//
//   Prepare       @0x82778E40
//   SetBiasMode   @0x827693E8
//   GetBestIndex  @0x82768D48
//   GetSpeedRatio @0x82779B90
//
// Constants read from the image: flt_82F30428 == 1.3962634 (mfFanAngle, 80 degrees in radians),
// flt_82F302BC == 0.5 (GetSpeedRatio knee).


namespace BrnAI
{
    // DWARF BrnAISteeringFan.cpp:24..:62, the file-scope set in declaration order (kfBias :68 is
    // defined with its table below). The `const`s with a literal value fold; KF_STEER_AT_LOW_SPEED
    // is rwmath's DegToRad folded into .data (0x82F30428 == 3FB2B8C2 == 80 * DEGREES_TO_RADIANS,
    // no CRT writer; read from memory by Prepare 0x82778E88 and CalculateFanAngle 0x82768CD8);
    // KF_GUESSED_MAX_SPEED reads the extern CgsCore::KF_MPH_TO_MPS, so it is a dynamic initialiser
    // (.bss 0x8300D78C, written at 0x82C692F0 as 100.0 * [0x82F31928]). The plain `float32_t`s
    // (no `extern` in the dump: internal) are the .data run 0x82F30298..0x82F302D4 in this order
    // (no CRT writer; ARTIST hoists their loads out of loops that store through `this`, e.g.
    // 0x8277A4C4, which only an internal object whose address is never taken allows), and
    // KF_TRAFFIC_IMPACT_TIME_SQUARED (:56) is their one dynamic member (.bss 0x8300DB00, written
    // at 0x82C69330 as [0x82F302C8] squared). :28 / :64 / :66 are not recovered yet.
    const f32 KF_STEER_AT_LOW_SPEED     = rw::math::fpu::DegToRad(80.0f);       // :24
    const f32 KF_STEER_AT_HIGH_SPEED    = 0.5f;                                 // :25
    const f32 KF_GUESSED_MAX_SPEED      = 100.0f * CgsCore::KF_MPH_TO_MPS;      // :26
    // :28, dynamic: .bss 0x8300D75C, written at 0x82C69310 as [0x82F31928] * 10.0 (10 mph). Read
    // by FindNeabyAIInTraffic 0x82787DE8 against the closing speed on a rival.
    const f32 KF_SLAM_FROM_BEHIND_RELATIVE_SPEED = 10.0f * CgsCore::KF_MPH_TO_MPS;
    const f32 KF_LOOK_AHEAD_RADIUS_SLOW = 10.0f;                                // :30
    const f32 KF_LOOK_AHEAD_RADIUS_FAST = 25.0f;                                // :31
    // PROVISIONAL NAME: ARTIST's block holds a 4.5 between KF_LOOK_AHEAD_RADIUS_FAST and KF_RISK_LERP (0x820C4878). Nothing reads it and
    // neither DWARF nor the PS3 build has it; an unread word stays in the block only when the constant is external.
    extern const f32 KF_UNREAD_820C4874 = 4.5f;

    static f32 KF_CENTRE_TRACKING_MAX             =   20.0f;   // :33  0x82F30298
    static f32 KF_HARD_NO_GO_BAD_MAX              = -300.0f;   // :34  0x82F3029C
    static f32 KF_HARD_NO_GO_GOOD_MAX             =   50.0f;   // :36  0x82F302A0
    static f32 KF_TRAFFIC_MAX                     = -100.0f;   // :37  0x82F302A4
    static f32 KF_ONCOMING_TRAFFIC_MAX            = -400.0f;   // :38  0x82F302A8
    static f32 KF_EDGE_INTERSECTION_MAX           = -200.0f;   // :39  0x82F302AC
    static f32 KF_PARALLEL_MAX                    = -200.0f;   // :40  0x82F302B0
    static f32 KF_SLAM_PLAYER_MAX                 =  300.0f;   // :43  0x82F302B4
    static f32 KF_MAX_DISTANCE_FOR_EDGE_INTERCEPT =   30.0f;   // :47  0x82F302B8 (IncludeRouteEdgeIntersection 0x8277A4C4)
    static f32 KF_START_TO_SLOW                   =    0.5f;   // :48  0x82F302BC (GetSpeedRatio 0x82779BE4)
    static f32 KF_HNG_AHEAD                       =   15.0f;   // :50  0x82F302C0 (CalculateFanAngle 0x82768CEC)
    static f32 KF_SLOW_PASSING_SPACE              =    4.0f;   // :53  0x82F302C4 (IncludeConstantBearing 0x82787410)
    static f32 KF_TRAFFIC_IMPACT_TIME             =    4.0f;   // :55  0x82F302C8
    static f32 KF_TRAFFIC_IMPACT_TIME_SQUARED     = KF_TRAFFIC_IMPACT_TIME * KF_TRAFFIC_IMPACT_TIME;   // :56
    static f32 KF_CLOSENESS_TO_BRAKE              =    0.95f;  // :59  0x82F302CC
    static f32 KF_STEP_AWAY_FROM_HNG              =    0.0625f; // :61 0x82F302D0 (IncludeHardNoGo 0x82779F00)
    static f32 KF_STEP_AWAY_FROM_HNG_WHEN_HUGGING =    0.125f;  // :62 0x82F302D4 (IncludeHardNoGo 0x82779E64)
    // :66, dynamic: .bss 0x8300D6F8, written at 0x82C69348 by the CRT cos of the double
    // 1.0471975430846214 (DegToRad(60) folded) then frsp -- the tweak-constant idiom
    // `fpu::Cos(DegToRad(n))` (BrnAIDriver.cpp's KF_TRIGGER_TURN). Read by FindNeabyAIInTraffic
    // 0x82787DF0 as the "dead ahead" cosine.
    const f32 KF_SLAM_AHEADNESS = rw::math::fpu::Cos(rw::math::fpu::DegToRad(60.0f));

    s32 SteeringFan::miSteeringFanPM[7] = { -1, -1, -1, -1, -1, -1, -1 };   // DWARF BrnAISteeringFan.h:338; .data 0x82F302D8..0x82F302F0

}

// BrnAI::SteeringFan -- the AGGRESSION contributors (aiwave 2026-09-05 lane F2b). Third partfile
// of the weighting half; BrnAISteeringFan_Weightings.cpp owns the racing-line contributors and
// BrnAISteeringFan_Target.cpp the target/accumulate half. Every body here was parked in
// _Weightings.cpp as a `(void)`-argument stub; those stubs are deleted at mount time.
//
//   BODIED
//     IncludeSmashIntoTarget        @0x82787968  (writes whichever row the caller names)
//     FindNeabyAIInTraffic          @0x82787BE8  (sic: DWARF spelling; NO IDA export -- image bytes)
//     IncludeSmashIntoPlayer        @0x82791230  (row eFan_SmashIntoPlayer)
//     IncludeSmashIntoNearbyAI      @0x82791338  (row eFan_SmashIntoRivals)
//     IncludeDriveCloseToPlayer     @0x82787E58  (row eFan_DriveCloseToPlayer)
//     IncludeDriftDirectionTracking @0x827881B0  (row eFan_DriftFinalDirection)
//     IncludeDriftLocationTracking  @0x82788738  (row eFan_DriftFinalLocation)
//
// SHARED REGISTER MAP. UpdateWeightings @0x82794600 calls these with r3 = this and a permutation
// of r26 = lpCar, r27 = lpRacingLine, r25 = lpNearbyVehicles, r24 = leAggressionVictim; each
// banner below names its own.
//
// .rdata constants this TU reads (image.bin, big-endian, file offset == VA - 0x82000000):
//   flt_82001C98 == 1.0     flt_82001CC0 == 0.0     flt_820C4168 == 0.5
//   flt_820037C8 == -1.0    flt_82004C78 == -0.5    flt_820C3B70 == 1.1920929e-07 (FLT_EPSILON)
//   flt_820047C8 == 0.05    flt_820C4880 == 3.5     flt_820C488C == 5.0
//   flt_820C4844 == 4.5     flt_820C4890 == 20.0    flt_820C8074 == -4.5
//   flt_820C3FAC == 100.0   flt_8204F664 == 3.4028235e38 (FLT_MAX)
//
// FAN GEOMETRY. mUnitDirection[i] (this+0x220, stride 0x10) is ray i's unit 2D direction and
// mfWeighting[row] (this+0x3B4, stride 0x44 == 17*4) is the row each contributor writes. No
// contributor here calls WriteWeightingValues (the console's debug overlay hook); the bodied
// contributors in _Weightings.cpp do not either.



// BrnAI::SteeringFan -- the HARD-NO-GO / ROUTE-EDGE contributors, partfile 3 of the weighting
// half. Three functions, all read off the X360 ARTIST image:
//
//   IncludeHardNoGo              @0x82779D98 (284 instr, IDA export)  rows eFan_AvoidHNG(1) /
//                                                                     eFan_ExitHNG(2) /
//                                                                     eFan_FavourHNGDanger(3)
//   FanIntersectsEdge            @0x8277A208 ( 92 instr, IDA export)  pure 2D geometry
//   IncludeRouteEdgeIntersection @0x8277A378 (136 instr, NO IDA EXPORT -- disassembled straight
//                                             out of the image, 0x8277A378..0x8277A590; the next
//                                             symbol is RouteRequestManager::GetFleeVector
//                                             @0x8277A598)            row eFan_AvoidEdges(6)
//
// The parked `(void)` stubs for these three in BrnAISteeringFan_Weightings.cpp are deleted at
// mount time; this file is their only body.
//
// REGISTER MAPS (from the asm, not the pseudocode -- Hex-Rays renders both entry points as
// `int __fastcall f(int, int, int, ..., double a9..a16)` and hides the VMX Vector2 arguments):
//   IncludeHardNoGo              0x82779DAC..DB8: r24 = this, r27/r4 = lpRacingLineGenerator,
//                                r29/r5 = lpRacingLine.
//   IncludeRouteEdgeIntersection 0x8277A38C..398: r24 = this, r25/r4 = lpRacingLineGenerator,
//                                r28/r5 = lpRacingLine.
//   FanIntersectsEdge            0x8277A208..228: r3 = this (NEVER READ), r4 = lpEdge,
//                                r5 = liIndex, v1 = lA, v2 = lB (both spilled to arg_30/arg_40).
// Both Include* take (RacingLineGenerator*, RacingLine*) with the GENERATOR first -- the console
// then calls the generator with r3 = generator, r4 = racingline, which is what pins the order.
//
// RECOVERED CONSTANTS (image bytes, big-endian, file offset = VA - 0x82000000):
//   flt_82F302B8 = 30.0f     the route-edge intersection range (IncludeRouteEdgeIntersection)
//   flt_82F302D0 =  0.0625f  the hard-no-go distance margin    (IncludeHardNoGo)
//   flt_82F302D4 =  0.125f   the hard-no-go danger threshold   (IncludeHardNoGo)
//   flt_8204F664 = +FLT_MAX (0x7F7FFFFF) / flt_82035570 = -FLT_MAX (0xFF7FFFFF)  min/max seeds
//   flt_820C4168 = 0.5f, flt_82001C98 = 1.0f, flt_82001CC0 = 0.0f, flt_820037C8 = -1.0f
//   flt_820C3B70 = +1.1920929e-07f, flt_82002514 = -1.1920929e-07f  (the parallel-edge epsilon)
// None of these lives in the zeroed 0x8300xxxx dynamic-initialiser bank; every one reads
// non-zero straight out of the static image.



// BrnAI::SteeringFan -- partfile 1 of 2 for the weighting/target half (aiwave R6 lane).
// This TU owns the TARGET SELECTION path plus the kfBias table every contributor is scaled by:
//
//   kfBias                @flt_82F30468 (data; see the table banner below)
//   AccumulateWeightings  @0x82779088
//   BestTargetInArea      @0x82768E50
//   AccumulateInArea      @0x82769000
//   GetMinMaxWeightings   @0x82768AC8
//   GetDrivingTarget      @0x82779C30   <- AIDriver::GetTargetPosition's console arm
//   WriteWeightingValues  @0x827691E0   (debug overlay -- parked, see below)
//   RenderEdge            @0x82779770   (debug render -- parked)
//   RenderContributor     @0x82779830   (debug render -- parked)
//   RenderFanVectors      @0x82779A20   (debug render -- parked)
//
// Fan-vector generation + the 13 contributor rows live in BrnAISteeringFan_Weightings.cpp.
//
// Constants read from the image (scratch/postfx_step9_final/envfix/work/image.bin, big-endian,
// file offset = VA - 0x82000000):
//   flt_82001C98 == 1.0   flt_82001CC0 == 0.0   flt_820C4168 == 0.5   flt_82035570 == -FLT_MAX


namespace BrnAI
{
// ========================================================================================
// kfBias -- DWARF BrnAISteeringFan.cpp:68 `float32_t[10][14] kfBias`, image flt_82F30468.
//
// EVIDENCE / HOW THIS TABLE WAS RECOVERED (read this before "correcting" any cell):
//   The static .data image at 0x82F30468 is only HALF the table. 61 of the 140 cells are written
//   at run time by this TU's dynamic initialiser at 0x82C69380..0x82C6946C -- a straight-line
//   lis/addi/lfs/stfs block that copies the file-scope `float32_t KF_*_MAX` constants (which the
//   C++ initialiser list names, so the compiler could not fold them) out of the pool at
//   0x82F30298..0x82F302B4 into kfBias. That initialiser has NO IDA export, which is exactly why
//   a plain image read of 0x82F30468 shows eBiasMode_Race as an all-zero row: it is NOT zero.
//   The pool, decoded store-by-store from 0x82C69380 and matched to the DWARF's file-scope
//   declaration order (BrnAISteeringFan.cpp:33..43):
//     0x82F30298 KF_CENTRE_TRACKING_MAX    =   20      -> column eFan_SteerToCentre
//     0x82F3029C KF_HARD_NO_GO_BAD_MAX     = -300      -> column eFan_ExitHNG
//     0x82F302A0 KF_HARD_NO_GO_GOOD_MAX    =   50      -> column eFan_AvoidHNG
//     0x82F302A4 KF_TRAFFIC_MAX            = -100      -> column eFan_AvoidTraffic
//     0x82F302A8 KF_ONCOMING_TRAFFIC_MAX   = -400      -> column eFan_AvoidOncomingTraffic
//     0x82F302AC KF_EDGE_INTERSECTION_MAX  = -200      -> column eFan_AvoidEdges
//     0x82F302B0 KF_PARALLEL_MAX           = -200      -> column eFan_DriveParallel
//     0x82F302B4 KF_SLAM_PLAYER_MAX        =  300      -> column eFan_SmashIntoPlayer
//   Every other non-zero cell (1 / 5 / 50 / 60 / 90 / 100 / 140 / 500 / 1000) IS present in the
//   static image and is read straight out of image.bin.
//   The table is NOT const on the console (the DWARF spells it `float32_t`, and the dynamic
//   initialiser writes it), so it is not const here either.
// ========================================================================================

f32 kfBias[E_BIAS_MODE_COUNT][E_FAN_CONTRIBUTORS_COUNT] =
{
    // column order == EFan_Contributors:
    //   0 SteerToCentre  1 AvoidHNG  2 ExitHNG  3 FavourHNGDanger  4 AvoidTraffic
    //   5 AvoidOncomingTraffic  6 AvoidEdges  7 DriveParallel  8 PreferCurrentDirection
    //   9 DriftFinalDirection  10 DriftFinalLocation  11 SmashIntoPlayer
    //  12 DriveCloseToPlayer  13 SmashIntoRivals
    // eBiasMode_Race
    { KF_CENTRE_TRACKING_MAX, KF_HARD_NO_GO_GOOD_MAX, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      KF_TRAFFIC_MAX, KF_ONCOMING_TRAFFIC_MAX, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    // eBiasMode_RaceDangerous
    { KF_CENTRE_TRACKING_MAX, 1.0f, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      5.0f, 100.0f, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 500.0f },
    // eBiasMode_Slam
    { 0.0f, KF_HARD_NO_GO_GOOD_MAX, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      0.0f, KF_ONCOMING_TRAFFIC_MAX, 0.0f, 0.0f,
      0.0f, 0.0f, 0.0f, KF_SLAM_PLAYER_MAX, 0.0f, 0.0f },
    // eBiasMode_RoadRage
    { 0.0f, 0.0f, 0.0f, 50.0f,
      KF_TRAFFIC_MAX, KF_ONCOMING_TRAFFIC_MAX, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    // eBiasMode_CloseToPlayer
    { 0.0f, KF_HARD_NO_GO_GOOD_MAX, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      KF_TRAFFIC_MAX, KF_ONCOMING_TRAFFIC_MAX, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 60.0f, 0.0f },
    // eBiasMode_SlamRivals
    { KF_CENTRE_TRACKING_MAX, KF_HARD_NO_GO_GOOD_MAX, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      KF_TRAFFIC_MAX, KF_ONCOMING_TRAFFIC_MAX, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1000.0f },
    // eBiasMode_HitOncoming
    { KF_CENTRE_TRACKING_MAX, KF_HARD_NO_GO_GOOD_MAX, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      140.0f, 140.0f, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 90.0f },
    // eBiasMode_SlamDangerous
    { 0.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 0.0f, KF_SLAM_PLAYER_MAX, 0.0f, 0.0f },
    // eBiasMode_DontCentreWithinHNG
    { KF_CENTRE_TRACKING_MAX, KF_HARD_NO_GO_GOOD_MAX, KF_HARD_NO_GO_BAD_MAX, 0.0f,
      KF_TRAFFIC_MAX, KF_ONCOMING_TRAFFIC_MAX, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    // eBiasMode_VeerAwayFromPlayer
    { 0.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 0.0f, KF_EDGE_INTERSECTION_MAX, KF_PARALLEL_MAX,
      0.0f, 0.0f, 0.0f, 0.0f, 50.0f, 0.0f },
};

}

// BrnAI::SteeringFan -- the traffic-avoidance contributor, split out of the weighting partfile.
//
//   IncludeConstantBearing @0x827873A0   rows eFan_AvoidTraffic(4) / eFan_AvoidOncomingTraffic(5)
//
// The parked stub for this function in BrnAISteeringFan_Weightings.cpp is superseded by the body
// below; it must be deleted when this TU is mounted (one body per symbol).
//
// "Constant bearing" is the sailor's collision test: for each of the 17 fan rays, pretend the car
// drives along that ray at its current speed, then ask, per nearby vehicle, whether the RELATIVE
// motion closes on the origin inside KF_TRAFFIC_IMPACT_TIME and passes closer than the allowed
// passing space. Rays that fail get a positive penalty in row 4 (same-direction traffic) or row 5
// (oncoming); AccumulateWeightings then multiplies those rows by kfBias, which is NEGATIVE for
// both (-100 / -400 in eBiasMode_Race), so a penalised ray loses.
//
// EVIDENCE. Every operand below was read from tools/re/vmx128.py --func 0x827873A0 (the raw VMX128
// register fields), not from IDA's listing: this body is full of vA operands IDA prints in the
// v86..v95 band. The Hex-Rays pseudocode is a hint only, and where it lies the lie is named.
//
// X360 REGISTER MAP (prologue 0x827873BC..0x827873D0)
//   r3/r19 = this          r4/r17 = lpRacingLine    r5/r27 = lpCar    r6/r24 = lpNearbyTraffic
//   f21 = lfPlayerSpeed    f31 = 1.0                f29 = 0.0         f28 = lfAllowedPassingSpace
//   f27 = lfReciprocalAllowedPassingSpace           f24 = lfClosestCollision
//   f26 = 80.0             f25 = 0.0125             f20 = 0.2         f23/f22 = the two old rows
//   r16 = &KF_CLOSENESS_TO_BRAKE (0x82F302CC; the three .data tunables are all reached off it)
//   r18 = lpRacingLine + 0xB1C = &mfImmediateDistanceToTrafficImpact
//   r30 = &mfWeighting[5][i]  (so r30 - 0x44 == &mfWeighting[4][i])
//   r27 (REUSED after GetSpeed) = &mUnitDirection[i]        r29 = &lpNearbyTraffic->mVehicle[j]
//   v121 = lPlayerPosition   v119 = lPlayerDirection   v122 = lPlayerMotion
//   v123 = lRelativeVelocity v1   = lRelativePosition  v120 = lImmmediateApproachSpeedOfTrafficAhead
//   v124 = lRelativePosition componentwise squared     v125 = 0
//
// LOCAL NAMES are the DecFIGS DWARF's (dwarfdump/.../BrnAISteeringFan.cpp:979, source lines
// :1505..:1660); the source-line numbers are quoted per declaration below.



// BrnAI::SteeringFan -- partfile 2 of 2 for the weighting half (aiwave R6 lane). This TU owns the
// per-round-robin weighting pass AIDriver::DoRoundRobinWork @0x82796340 drives:
//
//   BODIED
//     GenerateFanVectors            @0x827792C0
//     CachePointAhead               @0x827913C8
//     IncludeCentreLineTracking     @0x82786BC8   (row eFan_SteerToCentre)
//     IncludeRouteParallelTracking  @0x82786DB8   (row eFan_DriveParallel)
//     IncludePreferCurrentDirection @0x827694A8   (row eFan_PreferCurrentDirection)
//     FindPlayerInTraffic           @0x82769510
//     FindVictimInTraffic           @0x82769580
//     UpdateWeightings              @0x82794600
//     CalculateFanAngle             @0x82768CB0   (no IDA export -- decoded from image bytes, aiwave2)
//   BODIED ELSEWHERE (aiwave2 2026-09-05 partfiles, see the trailer note at the end of this file)
//     BrnAISteeringFan_HNG.cpp        IncludeHardNoGo / IncludeRouteEdgeIntersection / FanIntersectsEdge
//     BrnAISteeringFan_Traffic.cpp    IncludeConstantBearing
//     BrnAISteeringFan_Aggression.cpp IncludeSmashIntoTarget / IncludeSmashIntoPlayer / IncludeSmashIntoNearbyAI /
//                                     FindNeabyAIInTraffic / IncludeDriveCloseToPlayer / IncludeDrift*Tracking
//
// SHARED REGISTER MAP for UpdateWeightings @0x82794600 (the console's, read off 0x82794614..30):
//   r3/r31 = this, r4/r26 = lpCar, r5/r27 = lpRacingLine, r6/r28 = lpRacingLineGenerator,
//   r7/r25 = lpNearbyTraffic, r8/r24 = leAggressionVictim.
// Every Include* below is called with a permutation of those; the per-function banners name it.



// ========================================================================================
// The eleven contributors that used to be parked here (IncludeHardNoGo, IncludeConstantBearing,
// IncludeRouteEdgeIntersection, IncludeDriftDirectionTracking, IncludeDriftLocationTracking,
// IncludeDriveCloseToPlayer, FindNeabyAIInTraffic, IncludeSmashIntoTarget, IncludeSmashIntoPlayer,
// IncludeSmashIntoNearbyAI, FanIntersectsEdge) were bodied by aiwave2 (2026-09-05) in their own
// partfiles: BrnAISteeringFan_HNG.cpp (HNG / route-edge / FanIntersectsEdge),
// BrnAISteeringFan_Traffic.cpp (constant bearing + BrnAISteeringFan_TrafficConstants.h) and
// BrnAISteeringFan_Aggression.cpp (smash / drive-close / drift + BrnAISteeringFan_AggressionConstants.h).
// ========================================================================================


namespace BrnAI
{
    // ====================================================================================
    // Prepare @0x82778E40
    //
    // Seed the fan for a new race entry: reciprocal step 1/16, look-ahead radius 10, fan angle,
    // clear all 14x17 weightings + the 17 cumulative slots, reset the bias mode (bumping the
    // state counter if it changes), register the PerfMon monitors once, then build the travel-
    // direction bias table: for ray i, t = i/16, x = ((t - 0.5) * 2)^3 * fanAngle,
    // bias[i] = |cos(x)| (the vcmpgefp/vxor pair negates a negative cosine).
    // ====================================================================================
    void SteeringFan::Prepare()
    {
        // [DIAG] NOT IN THE X360 BINARY (BRN_AI_FAN_DIAG=1). Prepare is the ONLY code that
        // zeroes mfCumulativeWeighting, and the measurement shows AccumulateWeightings writing
        // ~93 into that array while GetSpeedRatio reads 0 off the SAME object -- so if this is
        // running per-frame rather than once per race entry, it is wiping the fan every frame
        // and pinning every AI car at quarter speed.

        mfReciprocalSteps = 0.0625f;                  // +2036 (1 / (KI_FAN_STEPS - 1))
        miStateCounter    = 0;                        // +2052
        mfLookAheadRadius = 10.0f;                    // +2040
        mfFanAngle        = KF_STEER_AT_LOW_SPEED;    // +2048 (flt_82F30428)

        ClearWeightings();                            // PS3 :297
        SetBiasMode(static_cast<EBiasMode>(0));       // PS3 :299

        // X360 0x82778EF4..0x82778FD0: `if (dword_82F302D8 == -1) { AddMonitor(...) x6 }` -- the
        // CgsDev::PerfMonCpu monitors of miSteeringFanPM[7] (DWARF :338): slots 0..3, 5 and 6 (slot 4,
        // 0x82F302E8, is never registered here), page 7, budget flt_820C41F4 == 2.0f, names at
        // 0x820C6758 / 6748 / 6738 / 6728 / 6708 / 66F8.
        if (miSteeringFanPM[0] == -1)
        {
            miSteeringFanPM[0] = CgsDev::PerfMonCpu::AddMonitor("Steering Fan 0", CgsDev::E_PMP_7, false, 2.0f, true);
            miSteeringFanPM[1] = CgsDev::PerfMonCpu::AddMonitor("Steering Fan 1", CgsDev::E_PMP_7, false, 2.0f, true);
            miSteeringFanPM[2] = CgsDev::PerfMonCpu::AddMonitor("Steering Fan 2", CgsDev::E_PMP_7, false, 2.0f, true);
            miSteeringFanPM[3] = CgsDev::PerfMonCpu::AddMonitor("Steering Fan 3", CgsDev::E_PMP_7, false, 2.0f, true);
            miSteeringFanPM[5] = CgsDev::PerfMonCpu::AddMonitor("SF, Include Constant Bearing", CgsDev::E_PMP_7, false, 2.0f, true);
            miSteeringFanPM[6] = CgsDev::PerfMonCpu::AddMonitor("Steering Fan 6", CgsDev::E_PMP_7, false, 2.0f, true);
        }

        mbPointAheadKnown = false;                    // +2056

        f32 lfAngleInterp = 0.0f;
        for (s32 liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
        {
            const f32 lfAngle = GetAngleFromInterp(lfAngleInterp);   // :325
            // DWARF call list: VecFloat ctor, vpu::Cos (XMVectorCos @0x821F06B0), fpu::Abs<VecFloat>
            // (vcmpgefp cos >= 0 ? cos : -cos @0x82779024..0x82779050).
            mTravelDirectionBias[liFanIndex] = rw::math::fpu::Abs<VecFloat>(rw::math::vpu::Cos(lfAngle)).GetFloat();
            lfAngleInterp += mfReciprocalSteps;
        }
    }

    // DWARF BrnAISteeringFan.cpp:364; no ARTIST copy, inlined in Prepare.
    void SteeringFan::ClearWeightings()
    {
        for (s32 liWeightIndex = 0; liWeightIndex < KI_FAN_STEPS; ++liWeightIndex)
        {
            mfCumulativeWeighting[liWeightIndex] = 0.0f;
            for (s32 liContributor = 0; liContributor < E_FAN_CONTRIBUTORS_COUNT; ++liContributor)
            {
                mfWeighting[liContributor][liWeightIndex] = 0.0f;
            }
        }
    }

    // DWARF BrnAISteeringFan.cpp:439; no ARTIST copy. The [0, 1] fan position as a signed cube.
    f32 SteeringFan::InterpToSigned(f32 lfInterp)
    {
        lfInterp = (lfInterp - 0.5f) * 2.0f;
        lfInterp = lfInterp * lfInterp * lfInterp;
        return lfInterp;
    }

    // DWARF BrnAISteeringFan.cpp:457; no ARTIST copy.
    f32 SteeringFan::GetAngleFromInterp(f32 lfInterp)
    {
        return mfFanAngle * InterpToSigned(lfInterp);
    }

// ========================================================================================
// AccumulateWeightings @0x82779088   (returns `this`; the X360 threads r3 straight back out)
//
// Fold the 14 contributor rows into one 17-slot column, scaled by the current bias mode's kfBias
// row, then LERP the persistent mfCumulativeWeighting[] halfway toward it.
//   r10 = *(this+0x3B0) == meBiasMode ; r5 = flt_82F30468 + meBiasMode*0x38 (14 floats per mode)
//   r8  = this+0x3B8 / r7 = this+0x3F4 -- mfWeighting[row] walked with the console's 8-wide + 1
//         unrolling (row stride 0x44 == 17 floats); re-rolled here.
//   The `if (bias != 0.0)` skip at 0x827790D0 is the console's own (flt_82001CC0 == 0.0).
//   r11 = this+0x770 == &mfCumulativeWeighting[1] and r10 = &lafAccumulated[1]: the store at
//         -4(r11) is slot 0. flt_820C4168 == 0.5 -> cum = cum + (accum - cum) * 0.5.
// ========================================================================================
// DWARF BrnAISteeringFan.cpp:388.
const f32 KF_RISK_LERP = 0.5f;   // 0x820C4878

void SteeringFan::AccumulateWeightings()
{
    s32 liWeightIndex;
    s32 liContributor;
    f32 lfNewWeights[KI_FAN_STEPS];

    for (liWeightIndex = 0; liWeightIndex < KI_FAN_STEPS; ++liWeightIndex)
    {
        lfNewWeights[liWeightIndex] = 0.0f;
    }

    for (liContributor = 0; liContributor < eFan_Count; ++liContributor)
    {
        const f32 lfMax = kfBias[meBiasMode][liContributor];

        if (lfMax != 0.0f)
        {
            for (liWeightIndex = 0; liWeightIndex < KI_FAN_STEPS; ++liWeightIndex)
            {
                lfNewWeights[liWeightIndex] += lfMax * mfWeighting[liContributor][liWeightIndex];
            }
        }
    }

    for (liWeightIndex = 0; liWeightIndex < KI_FAN_STEPS; ++liWeightIndex)
    {
        mfCumulativeWeighting[liWeightIndex] =
            Interpolate(mfCumulativeWeighting[liWeightIndex], lfNewWeights[liWeightIndex], KF_RISK_LERP);
    }
}


// DWARF BrnAISteeringFan.cpp:276; inlined everywhere in ARTIST (0x8277920C..0x82779218: fsubs, fmadds).
f32 SteeringFan::Interpolate(f32 lfFrom, f32 lfTo, f32 lfTime)
{
    return (lfTo - lfFrom) * lfTime + lfFrom;
}

// DWARF BrnAISteeringFan.cpp:346; inlined everywhere in ARTIST (0x82786BD4..0x82786BEC).
void SteeringFan::ClearWeighting(s32 leContributors)
{
    s32 liWeightIndex;

    for (liWeightIndex = 0; liWeightIndex < KI_FAN_STEPS; ++liWeightIndex)
    {
        mfWeighting[leContributors][liWeightIndex] = 0.0f;
    }
}

// ========================================================================================
// GenerateFanVectors @0x827792C0
//
// Rebuild the 17 fan rays around the car for this tick.
//   r29 = this, r31 = lpCar.
//   0x827792F0 GetPosition(lpCar)         -> v127 ; stvx128 v127, r29, 0x340 -> mFanOrigin
//   0x82779304 GetUsefulDirection(lpCar)  -> v13  (XZ is flattened via the vrlimi128 pair)
//   0x8277933C mFanOrigin2D.xy = carPos.xz (vrlimi128 into the loaded this+0x350)
//   0x827793B4 f28 = FindSignedAngleBetween2DVectors(normalize2D(useful.xz), (0,1))
//              -- var_110/var_10C are stored 0.0 (flt_82001CC0) / 1.0 (flt_82001C98) to build
//              the (0,1) reference vector the angle is measured from.
//   loop i = 0..16 with lfT += mfReciprocalSteps (this+0x7F4, == 1/16):
//     0x82779474..90  angle = ((lfT - 0.5) * 2)^3 * mfFanAngle(this+0x800) + f28
//                     (f30 = flt_820C4168 == 0.5, f29 = flt_820C41F4 == 2.0)
//     0x82779498      CGS_ASSERT(i < 17, "Fan index out of range at ")
//     ...             XMVectorSinCos polynomial + vperm/vsldoi -> mUnitDirection[i] (this+0x220)
//     0x827796F4      mTarget[i]    = mFanOrigin2D + mUnitDirection[i] * mfLookAheadRadius
//                     (vmaddfp vD,vA,vB,vC == vA*vC + vB: vA = unit dir, vB = origin, vC = radius)
//     0x82779724      mHNGTarget[i] = mFanOrigin2D + mUnitDirection[i] * mfLookAheadHNGRadius
//   0x8277973C      mCentreTarget (this+0x330) = mTarget[8] (lvx this+0x80)
//
// ARTIST 827796C0..C8: vperm with bytes at 82CDA3C0
// {00010203,00010203,00010203,14151617} selects {sin,sin,sin,cos}.
// vsldoi by 8 bytes then stores {sin,cos,0,0}; there is no sine negation.
// This agrees with FindSignedAngleBetween2DVectors(A,(0,1)): sign(cross) = sign(A.x).
// Ray 8 follows the useful heading; ray 0 is left and ray 16 is right.
// ========================================================================================
void SteeringFan::GenerateFanVectors(AICar* lpCar)
{
    Vector3 lStartPosition;
    Vector3 lForwardVector;
    f32 lfAngleInterp;
    f32 lfCarAngle;
    s32 liFanIndex;

    lStartPosition = lpCar->GetPosition();
    lForwardVector = lpCar->GetUsefulDirection();
    mFanOrigin = lStartPosition;
    Convert3DVectorTo2D(lStartPosition, mFanOrigin2D);

    Vector2 lDueNorth;
    Vector2 lForward2D;

    Convert3DVectorTo2D(lForwardVector, lForward2D);
    lDueNorth.Set(0.0f, 1.0f);
    lForward2D = rw::math::vpu::Normalize(lForward2D);

    lfCarAngle = FindSignedAngleBetween2DVectors(lForward2D, lDueNorth);
    lfAngleInterp = 0.0f;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex, lfAngleInterp += mfReciprocalSteps)   // PS3 line :497 holds the step
    {
        const f32 lfAngle = GetAngleFromInterp(lfAngleInterp) + lfCarAngle;

        CGS_ASSERT_STREAM_AT(liFanIndex < KI_FAN_STEPS, "Fan index out of range at " << liFanIndex << "\n",
                             CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 505);

        mUnitDirection[liFanIndex] = rw::math::vpu::SinCosFast(lfAngle).GetVector();
        mTarget[liFanIndex] = mFanOrigin2D + mUnitDirection[liFanIndex] * mfLookAheadRadius;
        mHNGTarget[liFanIndex] = mFanOrigin2D + mUnitDirection[liFanIndex] * mfLookAheadHNGRadius;

    }

    mCentreTarget = mTarget[KI_FAN_STEPS / 2];
}

// ========================================================================================
// GetMinMaxWeightings @0x82768AC8
//
// Walk lpWeightings[0..16] (the console unrolls 8-wide to 16 then a 1-wide tail), writing the
// max to lrBestWeighting (seeded -FLT_MAX) and the min to lrWorstWeighting (seeded +FLT_MAX).
// Returns the index of the max, or -1 when no slot ever beat the seed. Strict `>` / `<`, so
// ties keep the FIRST index.
// ========================================================================================
s32 SteeringFan::GetMinMaxWeightings(f32* lpWeightings, f32& lrBestWeighting, f32& lrWorstWeighting)
{
    s32 liBest = -1;
    lrBestWeighting  = -FLT_MAX;
    lrWorstWeighting =  FLT_MAX;

    for (s32 liStep = 0; liStep < KI_FAN_STEPS; ++liStep)
    {
        if (lpWeightings[liStep] > lrBestWeighting)
        {
            lrBestWeighting = lpWeightings[liStep];
            liBest = liStep;
        }
        if (lpWeightings[liStep] < lrWorstWeighting)
            lrWorstWeighting = lpWeightings[liStep];
    }
    return liBest;
}

void SteeringFan::RenderEdge(s32 liEdge, rw::RGBA lColour)
{
    Vector3 lA;
    Convert2DVectorTo3D(mTarget[liEdge], mFanOrigin.Y(), lA);

    CgsDev::DebugInterface lDebugInterface;

    lDebugInterface.GetRender().DrawLine(mFanOrigin, lA, lColour);
}

void SteeringFan::RenderContributor(f32* lfWeighting, rw::RGBA lColour, f32 lfScale)
{
    s32 liBestIndex;
    f32 lfBestWeighting;
    f32 lfWorstWeighting;

    liBestIndex = GetMinMaxWeightings(lfWeighting, lfBestWeighting, lfWorstWeighting);

    lfWorstWeighting *= lfScale;
    lfBestWeighting *= lfScale;

    Vector3 lPrev = mFanOrigin;
    Vector3 lA;
    s32 liFanIndex;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        f32 lfWeight;

        if (lfBestWeighting == lfWorstWeighting)
        {
            lfWeight = 0.5f;
        }
        else
        {
            // The load stands alone: ARTIST multiplies with lfScale first (fmsubs f0, f30, f0, f31 at 0x827798F8), the order a value
            // already in the local gives.
            lfWeight = lfWeighting[liFanIndex];
            lfWeight = (lfWeight * lfScale - lfWorstWeighting) / (lfBestWeighting - lfWorstWeighting);
        }

        lfWeight = lfWeight * 0.75f + 0.25f;   // 0x820C41FC, 0x82003F40

        Convert2DVectorTo3D(mTarget[liFanIndex], mFanOrigin.Y(), lA);

        const Vector3 lCurrent = rw::math::vpu::Lerp(mFanOrigin, lA, lfWeight);

        if (liFanIndex != 0)
        {
            CgsDev::DebugInterface lDebugInterface;

            lDebugInterface.GetRender().DrawLine(lCurrent, lPrev, lColour);
        }

        lPrev = lCurrent;
    }
}

// DWARF BrnAISteeringFan.cpp:653, one colour per contributor (ARTIST 0x82F3042C; the last three are zero).
rw::RGBA laFanColours[14] =
{
    rw::RGBA(255, 0, 0, 255),
    rw::RGBA(0, 255, 0, 255),
    rw::RGBA(0, 255, 128, 255),
    rw::RGBA(0, 0, 255, 255),
    rw::RGBA(128, 0, 255, 255),
    rw::RGBA(255, 255, 0, 255),
    rw::RGBA(255, 0, 255, 255),
    rw::RGBA(0, 255, 255, 255),
    rw::RGBA(128, 0, 255, 255),
    rw::RGBA(128, 0, 255, 255),
    rw::RGBA(255, 120, 120, 255),
};

void SteeringFan::RenderFanVectors(s32 liBestVector)
{
    Vector3 lA;
    Convert2DVectorTo3D(mTarget[liBestVector], mFanOrigin.Y(), lA);

    CgsDev::DebugInterface lDebugInterface;

    lDebugInterface.GetRender().DrawLine(mFanOrigin, lA, rw::RGBA(255, 255, 255, 255));

    s32 leContributors;

    for (leContributors = 0; leContributors < eFan_Count; ++leContributors)
    {
        const f32 lfMax = kfBias[meBiasMode][leContributors];

        if (lfMax != 0.0f)
        {
            RenderContributor(mfWeighting[leContributors], laFanColours[leContributors], lfMax);
        }
    }

    RenderContributor(mfCumulativeWeighting, rw::RGBA(255, 255, 255, 255), 1.0f);
}

// ========================================================================================
// CalculateFanAngle @0x82768CB0 -- NO IDA export; decoded from image bytes (tools/re/ppcdis.py,
// 38 instructions, 0x82768CB0..0x82768D44) by the conductor, aiwave2 2026-09-05.
//
//   bl AICar::GetSpeed                     -> f1
//   f0  = flt_82F30428  (1.3962634 = 80 deg)          KF_STEER_AT_LOW_SPEED   (DWARF :24)
//   f13 = flt_820C4168  (0.5)                          KF_STEER_AT_HIGH_SPEED  (DWARF :25)
//   f10 = f13 - f0
//   f11 = flt_820C4238  (15.0)                         look-ahead growth over the speed range
//   stfs flt_82F302C0 (15.0) -> +0x7FC                  mfLookAheadHNGRadius (every tick)
//   f13 = f1 / [0x8300D78C]                            KF_GUESSED_MAX_SPEED (DWARF :26; .bss,
//                                                       recovered by lane F2a = 100 mph)
//   fsel x2 -> saturate(f13) into [0, 1]
//   stfs (f10 * ratio + f0)        -> +0x800            mfFanAngle: 80 deg at rest -> 0.5 rad flat out
//   stfs (ratio * 15.0 + 10.0)     -> +0x7F8            mfLookAheadRadius: 10 m -> 25 m
// ========================================================================================

void SteeringFan::CalculateFanAngle(AICar* lpCar)
{
    const f32 lfSpeed = lpCar->GetSpeed();

    mfLookAheadHNGRadius = KF_HNG_AHEAD;                                            // stfs 0x7FC

    // The saturate is rwmath's fpu::Clamp(x, 0, 1): `fneg ; fsel` against 0.0 (0x82768D0C) then
    // `fsubs ; fsel` against 1.0 (0x82768D18), so a NaN ratio is 1.0 (FX-AINAN2). The two lerps are
    // fpu::Lerp(a, b, t) = a + (b - a) * t: HIGH - LOW is a runtime fsubs (0x82768CE4) because
    // KF_STEER_AT_LOW_SPEED is folded .data, FAST - SLOW folds to 15.0 (0x820C4238).
    const f32 lfRatio = rw::math::fpu::Clamp(lfSpeed / KF_GUESSED_MAX_SPEED, 0.0f, 1.0f);
    mfFanAngle        = rw::math::fpu::Lerp(KF_STEER_AT_LOW_SPEED, KF_STEER_AT_HIGH_SPEED, lfRatio);         // stfs 0x800
    mfLookAheadRadius = rw::math::fpu::Lerp(KF_LOOK_AHEAD_RADIUS_SLOW, KF_LOOK_AHEAD_RADIUS_FAST, lfRatio); // stfs 0x7F8
}

    // ====================================================================================
    // GetBestIndex @0x82768D48
    //
    // Index of the largest cumulative weighting (first wins on ties; starts from -FLT_MAX). The
    // X360 unrolls the 17-slot scan 8-wide + a 1-wide tail; re-rolled.
    // ====================================================================================
    s32 SteeringFan::GetBestIndex()
    {
        s32 liBest   = 0;
        f32 lfBest   = -FLT_MAX;
        for (s32 liStep = 0; liStep < KI_FAN_STEPS; ++liStep)
        {
            if (mfCumulativeWeighting[liStep] > lfBest)
            {
                lfBest = mfCumulativeWeighting[liStep];
                liBest = liStep;
            }
        }
        return liBest;
    }

    // ====================================================================================
    // GetSpeedRatio @0x82779B90
    //
    // How "straight" the chosen fan ray is, as a 0..1 speed multiplier for CalculateDesiredSpeed:
    // v = ((best * 1/16) - 0.5) * 2 ; c = |v^3| ; ratio = c >= knee ? 1 - (c - knee)/(1 - knee) : 1.
    // ====================================================================================
    f32 SteeringFan::GetSpeedRatio()
    {
        // DWARF :776 / :778: liBestIndex, lfInterp; fpu::Abs<float> and fpu::Lerp<float> inlined.
        const s32 liBestIndex = GetBestIndex();
        f32 lfInterp = rw::math::fpu::Abs(InterpToSigned(static_cast<f32>(liBestIndex) * 0.0625f));   // PS3 :780
        // ARTIST falls through into the `return 1.0` arm (0x82779BF4); bge (>= or unordered) lerps.
        if (lfInterp < KF_START_TO_SLOW)
        {
            return 1.0f;
        }
        return rw::math::fpu::Lerp(1.0f, 0.0f, (lfInterp - KF_START_TO_SLOW) / (1.0f - KF_START_TO_SLOW));
    }

// ========================================================================================
// BestTargetInArea @0x82768E50
//
// Index of the largest mfCumulativeWeighting in [liFrom, liTo] INCLUSIVE (the console's
// `4*(liFrom + 475) + this` is &mfCumulativeWeighting[liFrom]; 475*4 == 1900 == 0x76C).
// Seeds with -FLT_MAX (flt_82035570) and returns liFrom when nothing beats it, so an all-equal
// window resolves to its LOW end. Three range asserts, all "Off end of target fan\n"
// (BrnAISteeringFan.cpp:807/808/809).
// ========================================================================================
s32 SteeringFan::BestTargetInArea(s32 liStart, s32 liEnd)
{
    f32 lfBestWeighting = -FLT_MAX;
    s32 liBestIndex = liStart;
    s32 liIndex;

    CGS_ASSERT_STREAM_AT(liEnd < KI_FAN_STEPS, "Off end of target fan\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 807);
    CGS_ASSERT_STREAM_AT(liStart >= 0, "Off end of target fan\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 808);
    CGS_ASSERT_STREAM_AT(liStart <= liEnd, "Off end of target fan\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 809);

    for (liIndex = liStart; liIndex <= liEnd; ++liIndex)
    {
        if (mfCumulativeWeighting[liIndex] > lfBestWeighting)
        {
            lfBestWeighting = mfCumulativeWeighting[liIndex];
            liBestIndex = liIndex;
        }
    }

    return liBestIndex;
}

// ========================================================================================
// AccumulateInArea @0x82769000
//
// MEAN of mfCumulativeWeighting over [liFrom, liTo] inclusive: the console sums the slots into
// f31 while adding flt_82001C98 (1.0) into a float counter, then `fdivs f1, f31, count` -- but
// only when the counter is non-zero (flt_82001CC0 == 0.0); otherwise it returns the raw sum
// (0.0 on that path, because the loop never ran). Same three range asserts as BestTargetInArea
// (BrnAISteeringFan.cpp:837/838/839).
// ========================================================================================
f32 SteeringFan::AccumulateInArea(s32 liStart, s32 liEnd)
{
    f32 lfTotalWeighting = 0.0f;

    CGS_ASSERT_STREAM_AT(liEnd < KI_FAN_STEPS, "Off end of target fan\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 837);
    CGS_ASSERT_STREAM_AT(liStart >= 0, "Off end of target fan\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 838);
    CGS_ASSERT_STREAM_AT(liStart <= liEnd, "Off end of target fan\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 839);

    s32 liIndex;
    f32 lfCount = 0.0f;

    for (liIndex = liStart; liIndex <= liEnd; ++liIndex)
    {
        lfTotalWeighting += mfCumulativeWeighting[liIndex];
        lfCount += 1.0f;
    }

    if (lfCount != 0.0f)
    {
        return lfTotalWeighting / lfCount;
    }

    return lfTotalWeighting;
}

void SteeringFan::WriteWeightingValues(s32 liWeight)
{
    s32 leContributors;
    f32 lfYCoord = 100.0f;    // 0x820C3FAC
    f32 lfXCoord = 64.0f;     // 0x82020A7C
    f32 lfTextSize = 20.0f;   // 0x820C4890

    CgsDev::DebugInterface lDebugInterface;

    char laText[64];
    rw::RGBA lColour;

    if (meBiasMode == eBiasMode_Race)
    {
        CgsCore::SPrintf(laText, sizeof(laText), "Race");
        lColour = rw::RGBA(255, 255, 255, 255);
    }
    else
    {
        CgsCore::SPrintf(laText, sizeof(laText), "Drift");
        lColour = rw::RGBA(255, 128, 128, 255);
    }

    Vector2 lTextPos1(lfXCoord, lfYCoord);
    lDebugInterface.Get2dRender().Draw2DTextJustified(laText, lTextPos1, CgsDev::DebugRender::E_JUSTIFY_LEFT, lfTextSize, lColour);
    lfYCoord += lfTextSize;

    for (leContributors = 0; leContributors < eFan_Count; ++leContributors)
    {
        const f32 lfMax = kfBias[meBiasMode][leContributors];

        if (lfMax != 0.0f)
        {
            Vector2 lTextPos(lfXCoord, lfYCoord);
            CgsCore::SPrintf(laText, sizeof(laText), "%2.2f %s", mfWeighting[leContributors][liWeight] * lfMax,
                             lContributorNames[leContributors]);
            lDebugInterface.Get2dRender().Draw2DTextJustified(laText, lTextPos, CgsDev::DebugRender::E_JUSTIFY_LEFT, lfTextSize,
                                                              laFanColours[leContributors]);
            lfYCoord += lfTextSize;
        }
    }
}

    // ====================================================================================
    // SetBiasMode @0x827693E8
    //
    // Assert the mode is in range (< 10), store it, and bump the state counter when it changed
    // (the counter invalidates cached fan results).
    // ====================================================================================
    void SteeringFan::SetBiasMode(EBiasMode leBiasMode)
    {
        // Signed on both ends (0x827693FC cmpwi 10 / bge, 0x82769404 cmpwi 0 / bge), and streamed (0x82769420..0x82769468).
        CGS_ASSERT_STREAM_AT(leBiasMode < E_BIAS_MODE_COUNT && leBiasMode >= 0,
                             "Bad Bias mode set in Steering Fan", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 1001);

        if (meBiasMode != leBiasMode)                // PS3 :1003
        {
            ++miStateCounter;                        // :1006, this[513]
        }
        meBiasMode = leBiasMode;                     // :1009, this[236]
    }

// ========================================================================================
// UpdateWeightings @0x82794600 -- the whole round-robin weighting pass.
//
// Refresh the fan geometry, cache the racing-line samples, then run every contributor whose
// kfBias column is non-zero for the current bias mode. The kfBias tests ARE the console's own
// dispatch (`lwz r11,0x3B0(r31)` / `mulli r11,r11,0x38` / `lfsx` / `fcmpu` against
// flt_82001CC0 == 0.0 before each `bl`), not a host optimisation -- reproducing them is what keeps
// the parked contributors below unreachable in the modes whose column is zero.
//
// The six CgsDev::PerfMonCpu::StartMonitor/StopMonitor pairs around the blocks use the ids
// dword_82F302D8 .. 0x82F302F0 (miSteeringFanPM[0..3], [5], [6]) that Prepare registers.
// ========================================================================================
void SteeringFan::UpdateWeightings(AICar* lpCar, RacingLine* lpRacingLine,
                                   RacingLineGenerator* lpRacingLineGenerator,
                                   const NearbyVehicles* lpNearbyVehicles,
                                   EGlobalRaceCarIndex leVictim)
{
    CgsDev::PerfMonCpu::StartMonitor(miSteeringFanPM[0]);            // @0x82794634
    CalculateFanAngle(lpCar);                                        // @0x82794640
    GenerateFanVectors(lpCar);                                       // @0x8279464C
    CgsDev::PerfMonCpu::StopMonitor(miSteeringFanPM[0]);             // @0x82794654
    CachePointAhead(lpRacingLineGenerator, lpRacingLine);            // @0x82794664

    CgsDev::PerfMonCpu::StartMonitor(miSteeringFanPM[1]);            // @0x8279466C
    if (kfBias[meBiasMode][eFan_SteerToCentre] != 0.0f)
        IncludeCentreLineTracking(lpRacingLineGenerator, lpRacingLine);          // @0x827946A0
    CgsDev::PerfMonCpu::StopMonitor(miSteeringFanPM[1]);             // @0x827946A8

    CgsDev::PerfMonCpu::StartMonitor(miSteeringFanPM[2]);            // @0x827946B0
    if (kfBias[meBiasMode][eFan_DriveParallel] != 0.0f)
        IncludeRouteParallelTracking(lpRacingLineGenerator, lpRacingLine);       // @0x827946D8
    CgsDev::PerfMonCpu::StopMonitor(miSteeringFanPM[2]);             // @0x827946E0

    CgsDev::PerfMonCpu::StartMonitor(miSteeringFanPM[3]);            // @0x827946E8
    if (kfBias[meBiasMode][eFan_AvoidHNG] != 0.0f || kfBias[meBiasMode][eFan_ExitHNG] != 0.0f)
        IncludeHardNoGo(lpRacingLineGenerator, lpRacingLine);                    // @0x82794720
    CgsDev::PerfMonCpu::StopMonitor(miSteeringFanPM[3]);             // @0x82794728

    CgsDev::PerfMonCpu::StartMonitor(miSteeringFanPM[5]);            // @0x82794730
    if (kfBias[meBiasMode][eFan_AvoidTraffic] != 0.0f || kfBias[meBiasMode][eFan_AvoidOncomingTraffic] != 0.0f)
        IncludeConstantBearing(lpRacingLine, lpCar, lpNearbyVehicles);           // @0x8279476C
    CgsDev::PerfMonCpu::StopMonitor(miSteeringFanPM[5]);             // @0x82794774

    if (kfBias[meBiasMode][eFan_AvoidEdges] != 0.0f)
        IncludeRouteEdgeIntersection(lpRacingLineGenerator, lpRacingLine);       // @0x8279479C

    CgsDev::PerfMonCpu::StartMonitor(miSteeringFanPM[6]);            // @0x827947A4
    if (kfBias[meBiasMode][eFan_PreferCurrentDirection] != 0.0f)
        IncludePreferCurrentDirection();                                         // @0x827947C4

    if (kfBias[meBiasMode][eFan_DriftFinalDirection] != 0.0f)
        IncludeDriftDirectionTracking(lpRacingLineGenerator, lpRacingLine);      // @0x827947EC

    if (kfBias[meBiasMode][eFan_DriftFinalLocation] != 0.0f)
        IncludeDriftLocationTracking(lpRacingLineGenerator, lpRacingLine);       // @0x82794814

    if (kfBias[meBiasMode][eFan_SmashIntoPlayer] != 0.0f)
        IncludeSmashIntoPlayer(lpCar, lpNearbyVehicles, leVictim);               // @0x82794840

    if (kfBias[meBiasMode][eFan_SmashIntoRivals] != 0.0f)
        IncludeSmashIntoNearbyAI(lpCar, lpNearbyVehicles);                       // @0x82794868

    if (kfBias[meBiasMode][eFan_DriveCloseToPlayer] != 0.0f)
        IncludeDriveCloseToPlayer(lpRacingLine, lpCar, lpNearbyVehicles);        // @0x82794894
    CgsDev::PerfMonCpu::StopMonitor(miSteeringFanPM[6]);             // @0x8279489C
}

// ========================================================================================
// GetDrivingTarget @0x82779C30  (sret Vector2)
//
// THE steering target AIDriver::GetTargetPosition @0x8277CBF8 reads every frame.
// Register map (the sret is not shown in the pseudocode's arg list):
//   r3 = &out Vector2, r4 = this, r5 = lpCar, r6 = lpRacingLine, r7 = lpRacingLineGenerator,
//   r8 = lpNearbyTraffic, r9 = lbRenderThinking.
// r6/r7/r8 are NEVER READ by this body -- they exist for the DWARF signature only.
//
//   AccumulateWeightings();
//   liHigh = BestTargetInArea(8, 16);      liLow  = BestTargetInArea(0, 8);
//   lfLow  = AccumulateInArea(liLow, 8);   lfHigh = AccumulateInArea(8, liHigh);
//   pick liHigh when lfHigh > lfLow (fcmpu/ble at 0x82779CC4), else liLow;
//   return mTarget[picked]   (`slwi r11, idx, 4` + `lvx128 v0, r11, r31`: this + idx*16 is
//   mTarget[idx], the FIRST member of the class).
// i.e. the fan is split into the [0..8] half and the [8..16] half, the half with the better MEAN
// cumulative weighting wins, and within it its own best ray is the target. A FLAT fan therefore
// resolves to ray 0 -- see the [FLAG] block in BrnAIDriver.h about why that matters on this host.
// ========================================================================================
Vector2 SteeringFan::GetDrivingTarget(AICar* lpCar, RacingLine* lpRacingLine,
                                      RacingLineGenerator* lpRacingLineGenerator,
                                      const NearbyVehicles* lpNearbyTraffic, bool lbRenderThinking)
{
    AccumulateWeightings();

    Vector2 lResult;
    s32 liBestRight;
    s32 liBestLeft;

    liBestRight = BestTargetInArea(KI_FAN_STEPS / 2, KI_FAN_STEPS - 1);
    liBestLeft = BestTargetInArea(0, KI_FAN_STEPS / 2);

    f32 lfRightGoodness;
    f32 lfLeftGoodness;

    lfLeftGoodness = AccumulateInArea(liBestLeft, KI_FAN_STEPS / 2);
    lfRightGoodness = AccumulateInArea(KI_FAN_STEPS / 2, liBestRight);

    if (lbRenderThinking)
    {
        RenderEdge(KI_FAN_STEPS / 2, rw::RGBA(255, 255, 255, 255));
    }

    if (lfRightGoodness > lfLeftGoodness)
    {
        if (lbRenderThinking && lpCar->IsPlayerCar())
        {
            WriteWeightingValues(liBestRight);
            RenderFanVectors(liBestRight);
            RenderEdge(liBestRight, rw::RGBA(0, 160, 160, 255));
            RenderEdge(liBestLeft, rw::RGBA(160, 160, 255, 255));
        }

        lResult = mTarget[liBestRight];
    }
    else
    {
        if (lbRenderThinking && lpCar->IsPlayerCar())
        {
            WriteWeightingValues(liBestLeft);
            RenderFanVectors(liBestRight);
            RenderEdge(liBestRight, rw::RGBA(255, 160, 160, 255));
            RenderEdge(liBestLeft, rw::RGBA(0, 160, 160, 255));
        }

        lResult = mTarget[liBestLeft];
    }

    return lResult;
}

// ========================================================================================
// IncludeCentreLineTracking @0x82786BC8   (this r3, lpRacingLineGenerator r4 UNUSED, lpRacingLine r5)
// Row eFan_SteerToCentre (this+0x3B4 == mfWeighting[0]).
//
//   0x82786BC8  racing line not initialised (racingline+0xBD0) -> zero the row, return.
//   0x82786BF4  !mbCentreHereKnown (this+0x809)                -> zero the row, return.
//   0x82786C20  delta = mCentreHere (this+0x390) - Flatten(mFanOrigin) (this+0x340)
//   0x82786C64..CF0  if |delta.x| <= FLT_EPSILON && |delta.y| <= FLT_EPSILON -> return with the
//               row LEFT AS IT WAS (`bnelr`, not a zero-then-return -- unlike the two arms above).
//   0x82786D00  f13 = lpRacingLine->mfCentreLineAhead (racingline+0xC04)
//               f12 = lpRacingLine->mfCentreLineAheadRecip (racingline+0xC08)
//   loop i: dot = dot2D(mUnitDirection[i], normalize2D(delta));
//           row[i] = (dot > mfCentreLineAhead) ? -((dot - mfCentreLineAhead) * recip) : 0.0
//           (the `fneg` at 0x82786D8C is the console's -- the weight is NEGATIVE, so with
//            kfBias[eBiasMode_Race][eFan_SteerToCentre] == +20 the fan PENALISES rays that point
//            more directly at the centre line than the mfCentreLineAhead threshold.)
// ========================================================================================
void SteeringFan::IncludeCentreLineTracking(RacingLineGenerator* lpRacingLineGenerator, RacingLine* lpRacingLine)
{
    if (!lpRacingLine->mbIsInitialised)
    {
        ClearWeighting(eFan_SteerToCentre);
        return;
    }

    if (!mbCentreHereKnown)
    {
        ClearWeighting(eFan_SteerToCentre);
        return;
    }

    Vector2 lCentreHere = mCentreHere;
    Vector2 lVectorToCentre;
    Vector2 lCarPosition;

    Convert3DVectorTo2D(mFanOrigin, lCarPosition);

    lVectorToCentre = lCentreHere - lCarPosition;

    if (rw::math::vpu::IsZero(lVectorToCentre, rw::math::fpu::EPSILON))
    {
        return;
    }

    lVectorToCentre = rw::math::vpu::Normalize(lVectorToCentre);

    s32 liFanIndex;
    const f32 lfCentreLineAheadness = lpRacingLine->mfCentreLineAhead;
    const f32 lfCentreLineAheadnessRecip = lpRacingLine->mfCentreLineAheadRecip;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        const f32 lfAheadness = rw::math::vpu::Dot(mUnitDirection[liFanIndex], lVectorToCentre);

        if (lfAheadness > lfCentreLineAheadness)
        {
            mfWeighting[eFan_SteerToCentre][liFanIndex] = -((lfAheadness - lfCentreLineAheadness) * lfCentreLineAheadnessRecip);
        }
        else
        {
            mfWeighting[eFan_SteerToCentre][liFanIndex] = 0.0f;
        }
    }
}

// ========================================================================================
// IncludeRouteParallelTracking @0x82786DB8  (this r3, lpRacingLineGenerator r4 UNUSED, lpRacingLine r5)
// Row eFan_DriveParallel (this+0x590 == mfWeighting[7]). NO external calls at all.
//
//   0x82786DB8  racing line not initialised -> zero the row, return.
//   0x82786DE4  !mbCentreHereKnown          -> zero the row, return.
//   0x82786E10  delta = mCentreHere (this+0x390) - mCentreAhead (this+0x3A0)
//               (vsubfp v13, v12, v13 with v12 = +0x390 and v13 = +0x3A0), i.e. it points BACK
//               along the road.
//   0x82786E58..ED4  if |delta.x| <= FLT_EPSILON && |delta.y| <= FLT_EPSILON -> zero the row, return.
//   loop i:   d = dot2D(mUnitDirection[i], normalize2D(delta));
//             d = max(d, -1.0)  (flt_820037C8 == -1.0, fsubs+fsel at 0x82786F80/84)
//             d = min(d,  1.0)  (flt_82001C98 ==  1.0, fsubs+fsel at 0x82786F90/94)
//             row[i] = (d + 1.0) * 0.5      (flt_820C4168 == 0.5)
//   So the row is 1 for a ray pointing straight BACK down the road and 0 for one pointing along
//   it; with kfBias[eBiasMode_Race][eFan_DriveParallel] == -200 that is a large penalty for
//   turning round.
// ========================================================================================
void SteeringFan::IncludeRouteParallelTracking(RacingLineGenerator* lpRacingLineGenerator, RacingLine* lpRacingLine)
{
    if (!lpRacingLine->mbIsInitialised)
    {
        ClearWeighting(eFan_DriveParallel);
        return;
    }

    if (!mbCentreHereKnown)
    {
        ClearWeighting(eFan_DriveParallel);
        return;
    }

    Vector2 lCentreAhead = mCentreAhead;
    Vector2 lRouteDirection = mCentreHere - lCentreAhead;

    if (rw::math::vpu::IsZero(lRouteDirection, rw::math::fpu::EPSILON))
    {
        ClearWeighting(eFan_DriveParallel);
        return;
    }

    lRouteDirection = rw::math::vpu::Normalize(lRouteDirection);

    s32 liFanIndex;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        const f32 lfAheadness = rw::math::vpu::Dot(mUnitDirection[liFanIndex], lRouteDirection);

        mfWeighting[eFan_DriveParallel][liFanIndex] =
            (rw::math::fpu::Clamp(lfAheadness, -1.0f, 1.0f) + 1.0f) * 0.5f;
    }
}

// ============================================================================================
// IncludeHardNoGo @0x82779D98   (this r3/r24, lpRacingLineGenerator r4/r27, lpRacingLine r5/r29)
// Rows eFan_AvoidHNG (this+0x3F8), eFan_ExitHNG (this+0x43C), eFan_FavourHNGDanger (this+0x480);
// mfWeighting is at this+0x3B4 with a 0x44-byte row stride, so those are rows 1, 2 and 3.
//
//   0x82779DB8  !lpRacingLine->mbIsInitialised (racingline+0xBD0) -> return, rows UNTOUCHED.
//   0x82779DC4  liSection = lpRacingLine->miLastKnownSectionID (racingline+0xC00).
//   0x82779DCC  only when that is BrnWorld::KI_INVALID_SECTION_INDEX:
//   0x82779DE4     liSection = GetLocalSectionID(lpRacingLine, mFanOrigin2D (this+0x350, loaded
//                              by `lvx128 v1, r24, 0x350`), BrnWorld::KI_INVALID_SECTION_INDEX)
//   0x82779DF4     still invalid -> zero ALL THREE rows (three unrolled 17-word `stw 0` loops at
//                              +0x3F8 / +0x43C / +0x480) and return.
//   0x82779E58     otherwise write it back to miLastKnownSectionID.
//   0x82779E80  per fan step i (r26 = 17, r28 = mHNGTarget[i] = this+0x110+16i, r31 = &row3[i]):
//     0x82779E90  liSection = GetNearSectionID(lpRacingLine, mHNGTarget[i], liSection)
//     0x82779EA0  invalid -> row1[i] = 0, row2[i] = 1 (f30 == flt_82001C98), row3[i] = 0, and
//                 liSection is RE-SEEDED from miLastKnownSectionID for the next step.
//     0x82779EC0  else lpSection = GetSectionPointer(lpRacingLine, liSection)
//     0x82779EC4  !lpSection->mHardNoGoMap.mbReady (section+0x98 == map+0x48) -> same 0/1/0 row.
//     0x82779EEC  else lbInside = mHardNoGoMap (section+0x50)
//                                 .DistanceToHardNoGoEdge(mHNGTarget[i], lfDistance)
//     0x82779EFC    !lbInside: lfDistance -= 0.0625; if it went negative, clamp it to 0 AND flip
//                              lbInside to TRUE (`li r3, 1` @0x82779F18 -- the console really does
//                              reclassify the point as inside here).
//     0x82779F28    row3 (FavourHNGDanger) = lbInside ? 0 : ((lfDistance - 0.125 < 0) ? 0
//                                                          : 1.0 - (lfDistance - 0.125))
//                   -- NOT clamped on the far side: 1.125 - d goes negative for d > 1.125 and the
//                   console keeps it.
//     0x82779F5C    lbInside ? (row2 = lfDistance, row1 = 0) : (row1 = lfDistance, row2 = 0)
//                   i.e. row eFan_AvoidHNG carries the distance while OUTSIDE the map and row
//                   eFan_ExitHNG carries it while INSIDE.
//   0x82779F8C  min/max over the NON-ZERO entries of row eFan_ExitHNG ONLY (unrolled 8+8+1;
//               f0 seeded +FLT_MAX, f13 seeded -FLT_MAX, zeros skipped by `fcmpu ... beq`).
//   0x8277A0D0  min == max, or min still +FLT_MAX (nothing non-zero) -> leave the row alone.
//   0x8277A0E0  else rescale every non-zero entry of that row into [0.5, 1.0]:
//                    v = (v - min) * ((1.0 / (max - min)) * 0.5) + 0.5
//               (`fdivs f12, f30(1.0), f13` then `fmuls f12, f12, f13(0.5)` then
//                `fmadds f11, f11, f12, f13(0.5)`). Rows 1 and 3 are NOT rescaled.
// ============================================================================================
void SteeringFan::IncludeHardNoGo(RacingLineGenerator* lpRacingLineGenerator, RacingLine* lpRacingLine)
{
    if (!lpRacingLine->mbIsInitialised)
    {
        return;
    }

    s32 liBestGuessTargetSection = lpRacingLine->miLastKnownSectionID;

    if (liBestGuessTargetSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        liBestGuessTargetSection = lpRacingLineGenerator->GetLocalSectionID(lpRacingLine, mFanOrigin2D, BrnWorld::KI_INVALID_SECTION_INDEX);

        if (liBestGuessTargetSection == BrnWorld::KI_INVALID_SECTION_INDEX)
        {
            ClearWeighting(eFan_AvoidHNG);
            ClearWeighting(eFan_ExitHNG);
            ClearWeighting(eFan_FavourHNGDanger);
            return;
        }

        lpRacingLine->miLastKnownSectionID = liBestGuessTargetSection;
    }

    s32 liFanIndex;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        const Vector2 lVectorToFanTarget = mHNGTarget[liFanIndex];

        liBestGuessTargetSection = lpRacingLineGenerator->GetNearSectionID(lpRacingLine, lVectorToFanTarget, liBestGuessTargetSection);

        if (liBestGuessTargetSection == BrnWorld::KI_INVALID_SECTION_INDEX)
        {
            mfWeighting[eFan_AvoidHNG][liFanIndex] = 0.0f;
            mfWeighting[eFan_ExitHNG][liFanIndex] = 1.0f;
            mfWeighting[eFan_FavourHNGDanger][liFanIndex] = 0.0f;

            liBestGuessTargetSection = lpRacingLine->miLastKnownSectionID;
        }
        else
        {
            SectionData* lpSection = lpRacingLineGenerator->GetSectionPointer(lpRacingLine, liBestGuessTargetSection);

            if (!lpSection->mHardNoGoMap.IsReady())
            {
                mfWeighting[eFan_AvoidHNG][liFanIndex] = 0.0f;
                mfWeighting[eFan_ExitHNG][liFanIndex] = 1.0f;
                mfWeighting[eFan_FavourHNGDanger][liFanIndex] = 0.0f;
            }
            else
            {
                f32 lfDistanceToEdge;
                bool lbSolidHere = lpSection->mHardNoGoMap.DistanceToHardNoGoEdge(mHNGTarget[liFanIndex], lfDistanceToEdge);

                if (!lbSolidHere)
                {
                    lfDistanceToEdge -= KF_STEP_AWAY_FROM_HNG;

                    if (lfDistanceToEdge < 0.0f)
                    {
                        lbSolidHere = true;
                        lfDistanceToEdge = 0.0f;
                    }
                }

                if (lbSolidHere)
                {
                    mfWeighting[eFan_FavourHNGDanger][liFanIndex] = 0.0f;
                }
                else
                {
                    const f32 lfDistanceToHugEdge = lfDistanceToEdge - KF_STEP_AWAY_FROM_HNG_WHEN_HUGGING;

                    if (lfDistanceToHugEdge < 0.0f)
                    {
                        mfWeighting[eFan_FavourHNGDanger][liFanIndex] = 0.0f;
                    }
                    else
                    {
                        mfWeighting[eFan_FavourHNGDanger][liFanIndex] = 1.0f - lfDistanceToHugEdge;
                    }
                }

                if (lbSolidHere)
                {
                    mfWeighting[eFan_ExitHNG][liFanIndex] = lfDistanceToEdge;
                    mfWeighting[eFan_AvoidHNG][liFanIndex] = 0.0f;
                }
                else
                {
                    mfWeighting[eFan_AvoidHNG][liFanIndex] = lfDistanceToEdge;
                    mfWeighting[eFan_ExitHNG][liFanIndex] = 0.0f;
                }
            }
        }
    }

    // Spread the exit weights that are set over the upper half of the range.
    f32 lfMin = FLT_MAX;
    f32 lfMax = -FLT_MAX;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        if (mfWeighting[eFan_ExitHNG][liFanIndex] != 0.0f)
        {
            lfMin = rw::math::vpu::Min(mfWeighting[eFan_ExitHNG][liFanIndex], lfMin);
            lfMax = rw::math::vpu::Max(mfWeighting[eFan_ExitHNG][liFanIndex], lfMax);
        }
    }

    if (lfMin == lfMax || lfMin == FLT_MAX)
    {
        return;
    }

    f32 lfRatio = 1.0f / (lfMax - lfMin);
    lfRatio *= 0.5f;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        if (mfWeighting[eFan_ExitHNG][liFanIndex] != 0.0f)
        {
            mfWeighting[eFan_ExitHNG][liFanIndex] = (mfWeighting[eFan_ExitHNG][liFanIndex] - lfMin) * lfRatio + 0.5f;
        }
    }
}

// ================================================================================================
// IncludeConstantBearing @0x827873A0
//   (this r3, lpRacingLine r4, lpCar r5, lpNearbyTraffic r6 -- UpdateWeightings' call @0x8279476C)
//
// 0x827873D0  f21 = AICar::GetSpeed(lpCar)
// 0x827873E8  f0  = KF_GUESSED_MAX_SPEED (.bss flt_8300D78C, recovered -- see the constants header)
// 0x827873F0  f0  = f21 / f0, then the fsel pair clamps it into [0,1]        -> lfSpeedRatio
// 0x82787414  f28 = lfSpeedRatio * 0.0 + KF_SLOW_PASSING_SPACE               -> lfAllowedPassingSpace
//             (the multiplier is f29, the SHARED 0.0 literal flt_82001CC0 -- the same register the
//              clamp floor and the assert compare use -- i.e. a folded compile-time zero, NOT an
//              unrecovered .bss slot. Kept so the shape of the console expression survives.)
// 0x82787418  CGS_ASSERT(f28 != 0.0)  "Passing Space is zero"  (BrnAISteeringFan.cpp:1512)
// 0x82787498  f27 = 1.0 / f28
// 0x827874A0  GetPosition(lpCar); the vrlimi128 pair at 0x827874C0/CC packs (pos.x, pos.z) into
//             v121 -- lane 0 from mask 8 shift 0, lane 1 from mask 4 shift 1 (rotate-left-one
//             puts .z in .y). That is the same XZ flatten BrnMath::Flatten performs; lanes z/w of
//             v121 keep the raw position and are DEAD (every consumer of v1 splats lane 0 or 1).
// 0x827874D0  v119 = BrnMath::Flatten(GetDirection(lpCar))
// 0x8278751C  lpRacingLine->mfImmediateDistanceToTrafficImpact = 10000.0
// 0x8278753C  the fan loop. r26 counts 17 iterations while r27/r30 walk DOWNWARDS, so the console
//             visits liFanIndex 16..0. THAT ORDER IS LOAD-BEARING and is preserved below: the
//             "closest collision" test at 0x8278786C is a strict `<`, and |lRelativePosition|^2
//             does not depend on the fan index, so when one vehicle qualifies on several rays the
//             FIRST ray visited keeps the record -- and the recorded value
//             (lImmmediateApproachSpeedOfTrafficAhead = lRelativeVelocity) DOES depend on the ray.
//             Running the loop forwards would silently pick a different ray's relative velocity.
// 0x827878B0  mfImmmediateApproachSpeedOfTrafficAhead = |lImmmediateApproachSpeedOfTrafficAhead|
// 0x8278790C  mfImmediateDistanceToTrafficImpact = sqrt(itself)  -- UNCONDITIONAL, which is why
//             the 10000.0 seed above reports as 100.0 m when no traffic is found.
//             +0xB18 (mfImmediateTimeToTrafficImpact) is NOT written by this function.
//
// PSEUDOCODE LIES CORRECTED (all resolved from the asm / vmx128 fields):
//   * Hex-Rays renders the prototype as `int IncludeConstantBearing()` with no parameters at all;
//     the four arguments are the mr chain at 0x827873BC..0x827873D0.
//   * `v13 = ((_FP13 * 0.0) + flt_82F302C4)` hides that flt_82F302C4 is KF_SLOW_PASSING_SPACE and
//     that the 0.0 is a register, not an immediate.
//   * it prints `BrnAI::DistancePosVelToOrigin(v30)` -- an integer argument. The real arguments are
//     the two VECTOR registers live across the call: v1 = lRelativePosition, v2 = lRelativeVelocity
//     (v2 is set by the otherwise-dead `vmr128 v2, v123` at 0x827876EC, which is what identifies it).
//   * it shows the vcmpgtfp. CR6 extraction as an opaque bit shuffle; `extrwi r11, r11, 1, 24`
//     takes CR6 bit 0, the "all lanes true" bit, and the compared lanes are uniform splats, so the
//     tests are the plain scalar `< 0.0f` comparisons written below.
// ================================================================================================
void SteeringFan::IncludeConstantBearing(RacingLine* lpRacingLine, AICar* lpCar, const NearbyVehicles* lpNearbyTraffic)
{
    s32 liFanIndex;
    const f32 lfPlayerSpeed = lpCar->GetSpeed();
    Vector2 lPlayerPosition;

    const f32 lfSpeedRatio = rw::math::vpu::Clamp(lfPlayerSpeed / KF_GUESSED_MAX_SPEED, 0.0f, 1.0f);

    // Both ends are the slow passing space (ARTIST 0x82787414 multiplies the ratio by 0.0f and adds the one constant).
    const f32 lfAllowedPassingSpace = Interpolate(KF_SLOW_PASSING_SPACE, KF_SLOW_PASSING_SPACE, lfSpeedRatio);
    CGS_ASSERT_STREAM_AT(lfAllowedPassingSpace != 0.0f, "Passing Space is zero\n", CGS_ARTIST_UNITY_BRNAISTEERINGFAN_CPP_FILE, 1512);
    const f32 lfReciprocalAllowedPassingSpace = 1.0f / lfAllowedPassingSpace;

    Convert3DVectorTo2D(lpCar->GetPosition(), lPlayerPosition);

    f32 lfClosestCollision = FLT_MAX;

    Vector3 lImmmediateApproachSpeedOfTrafficAhead;
    const Vector2 lPlayerDirection = BrnMath::Flatten(lpCar->GetDirection());

    lImmmediateApproachSpeedOfTrafficAhead.SetZero();
    lpRacingLine->mfImmediateDistanceToTrafficImpact = 10000.0f;   // 0x82005D9C, a squared distance until the end

    liFanIndex = KI_FAN_STEPS;

    while (liFanIndex--)
    {
        const Vector2 lPlayerMotion = mUnitDirection[liFanIndex] * lfPlayerSpeed;

        s32 liTrafficIndex;
        const NearbyVehicle* lpTraffic = lpNearbyTraffic->mVehicle;

        f32* lfAvoidTraffic = &mfWeighting[eFan_AvoidTraffic][liFanIndex];
        f32* lfAvoidOncomingTraffic = &mfWeighting[eFan_AvoidOncomingTraffic][liFanIndex];
        const f32 lfOldTraffic = *lfAvoidTraffic;
        const f32 lfOldOncoming = *lfAvoidOncomingTraffic;

        *lfAvoidTraffic = 0.0f;
        *lfAvoidOncomingTraffic = 0.0f;

        for (liTrafficIndex = lpNearbyTraffic->GetCount(); liTrafficIndex--; ++lpTraffic)
        {
            const Vector2 lRelativeVelocity = lpTraffic->mVelocity - lPlayerMotion;
            const Vector2 lRelativePosition = lpTraffic->mCentre - lPlayerPosition;

            const f32 lfAheadness = rw::math::vpu::Dot(lRelativeVelocity, lRelativePosition);

            if (lfAheadness > 0.0f)
            {
                continue;
            }

            if (lpTraffic->mType == E_NEARBY_PLAYER)
            {
                if (meBiasMode == eBiasMode_Slam)
                {
                    continue;
                }

                if (rw::math::vpu::Dot(lPlayerDirection, lRelativePosition) < 0.0f)
                {
                    continue;
                }
            }

            const f32 lfDistanceSquared = rw::math::vpu::Dot(lRelativePosition, lRelativePosition);
            f32 lfTimeToCollision = lfDistanceSquared / rw::math::vpu::Dot(lRelativeVelocity, lRelativeVelocity);

            if (lfTimeToCollision > KF_TRAFFIC_IMPACT_TIME_SQUARED)
            {
                continue;
            }

            lfTimeToCollision = 1.0f - rw::math::vpu::SqrtFast(lfTimeToCollision).GetFloat() / KF_TRAFFIC_IMPACT_TIME;

            f32 lfPassingSpace = DistancePosVelToOrigin(lRelativePosition, lRelativeVelocity);

            {
                const f32 lfSeparation = rw::math::vpu::Magnitude(lRelativePosition);

                if (lfSeparation > 80.0f)   // 0x82004A18
                {
                    continue;
                }

                lfPassingSpace = rw::math::fpu::Abs(lfPassingSpace) + (lfSeparation / 80.0f) * lfAllowedPassingSpace;
            }

            if (lfPassingSpace > lfAllowedPassingSpace)
            {
                continue;
            }

            lfPassingSpace = 1.0f - rw::math::vpu::Clamp(lfPassingSpace * lfReciprocalAllowedPassingSpace, 0.0f, 1.0f);

            const f32 lfNewBias = lfPassingSpace * lfTimeToCollision;

            if (rw::math::vpu::Dot(lpTraffic->mVelocity, lPlayerMotion) < 0.0f)
            {
                *lfAvoidOncomingTraffic = rw::math::vpu::Max(*lfAvoidOncomingTraffic, lfNewBias);
            }
            else
            {
                *lfAvoidTraffic = rw::math::vpu::Max(*lfAvoidTraffic, lfNewBias);
            }

            if (lfPassingSpace > KF_CLOSENESS_TO_BRAKE)
            {
                const f32 lfDistance = rw::math::vpu::MagnitudeSquared(lRelativePosition);

                if (lfDistance < lfClosestCollision)
                {
                    lpRacingLine->mfImmediateDistanceToTrafficImpact = lfDistance;
                    lfClosestCollision = lfDistance;
                    lImmmediateApproachSpeedOfTrafficAhead.mV = lRelativeVelocity.mV;
                }
            }
        }

        *lfAvoidTraffic = Interpolate(lfOldTraffic, *lfAvoidTraffic, 0.2f);
        *lfAvoidOncomingTraffic = Interpolate(lfOldOncoming, *lfAvoidOncomingTraffic, 0.2f);
    }

    lpRacingLine->mfImmmediateApproachSpeedOfTrafficAhead = rw::math::vpu::Magnitude(lImmmediateApproachSpeedOfTrafficAhead);
    lpRacingLine->mfImmediateDistanceToTrafficImpact = rw::math::vpu::Sqrt(lpRacingLine->mfImmediateDistanceToTrafficImpact);
}

// ============================================================================================
// FanIntersectsEdge @0x8277A208   (this r3 -- NEVER READ, lpEdge r4, liIndex r5, lA v1, lB v2)
//
// The 2D segment/segment test the route-edge contributor runs per fan ray. lpEdge is a polyline
// of 16-byte Vector2s; the edge tested is lpEdge[liIndex] -> lpEdge[liIndex + 1] (`slwi r11,
// r5, 4` @0x8277A224 then the 0x00/0x04 and 0x10/0x14 loads). The ray is lA -> lB.
//
//   0x8277A230  D  = lB - lA            (f11 = D.x, f12 = D.y)
//   0x8277A244  E  = e1 - e0            (f6  = E.x, f5  = E.y)
//   0x8277A25C  denominator = D.y*E.x - D.x*E.y      (`fmuls f0, f11, f5` then
//                                                     `fmsubs f0, f12, f6, f0`)
//   0x8277A264  |denominator| <= FLT_EPSILON -> parallel -> return -1.0. The console spells this
//               as `bgt` on +eps then `bge` on -eps, so a NaN denominator ALSO returns -1.0; the
//               !(>) / !(<) form below reproduces that exactly.
//   0x8277A290  R  = e0 - lA            (f9 = R.x, f10 = R.y)
//   0x8277A2A8  lfEdgeParam = (R.y*D.x - R.x*D.y) / denominator   -- the position along the edge
//   0x8277A2B8  outside [0, 1] -> return -1.0
//   0x8277A2C8  lfRayParam  = (R.y*E.x - R.x*E.y) / denominator   -- the position along the ray
//   0x8277A2D4  < 1.0 -> return -1.0, i.e. the crossing must be AT OR BEYOND lB (the fan target),
//               never between the car and its target.
//   0x8277A2E4..0x8277A360  return lfRayParam * |D|. The console builds |D| with vrsqrtefp plus
//               two Newton-Raphson refinements and a `vcmpeqfp` / `vsel` that forces the length
//               to 0 when D.x*D.x + D.y*D.y is exactly 0; std::sqrt plus that same guard is the
//               semantic equal. The result is therefore a DISTANCE in metres from lA.
// ============================================================================================
f32 SteeringFan::FanIntersectsEdge(Vector2* laEdgeCache, s32 liEdgeIndex, Vector2 lFrom, Vector2 lTo)
{
    f32 lfR;
    f32 lfS;

    Vector2* lpEdge = &laEdgeCache[liEdgeIndex];

    const f32 lfAX = lFrom.X();
    const f32 lfAY = lFrom.Y();
    const f32 lfBX = lTo.X();
    const f32 lfBY = lTo.Y();
    const f32 lfCX = lpEdge[0].X();
    const f32 lfCY = lpEdge[0].Y();
    const f32 lfDX = lpEdge[1].X();
    const f32 lfDY = lpEdge[1].Y();

    const f32 lfDenominator = (lfBY - lfAY) * (lfDX - lfCX) - (lfBX - lfAX) * (lfDY - lfCY);

    if (rw::math::fpu::IsZero(lfDenominator))
    {
        return -1.0f;
    }

    // Where the edge is crossed: only between its two ends.
    lfR = ((lfCY - lfAY) * (lfBX - lfAX) - (lfCX - lfAX) * (lfBY - lfAY)) / lfDenominator;

    if (lfR < 0.0f || lfR > 1.0f)
    {
        return -1.0f;
    }

    lfS = ((lfCY - lfAY) * (lfDX - lfCX) - (lfCX - lfAX) * (lfDY - lfCY)) / lfDenominator;

    if (lfS < 1.0f)
    {
        return -1.0f;
    }

    return rw::math::vpu::Magnitude(lTo - lFrom) * lfS;
}

// ============================================================================================
// IncludeRouteEdgeIntersection @0x8277A378  (this r3/r24, lpRacingLineGenerator r4/r25,
//                                            lpRacingLine r5/r28).  Row eFan_AvoidEdges(6) at
//                                            this+0x54C. NO IDA EXPORT -- the listing this body
//                                            was written from was decoded out of the image with
//                                            tools/re/ppcdis.py + tools/re/vmx128.py; the
//                                            function occupies 0x8277A378..0x8277A590 with a
//                                            zero pad word at 0x8277A594.
//
//   0x8277A398  !lpRacingLine->mbIsInitialised -> return, row UNTOUCHED.
//   0x8277A3B8  lCarPosition2D: `lvx128 v1, r0, r1+0x50` (an UNINITIALISED stack slot -- only
//               x/y are ever read downstream) then `lvx128 v0, r28, 0xB30` (lpRacingLine->mCarPos)
//               then `vrlimi128 v1, v0, 8, 0` (mask 8 == x lane, rotate 0 -> .x = mCarPos.x) and
//               `vrlimi128 v1, v0, 4, 1` (mask 4 == y lane, rotate 1 -> .y = mCarPos.z). This is
//               the same XZ flatten GenerateFanVectors @0x82779330/0x82779350 uses.
//   0x8277A3C8  liSection = GetLocalSectionID(lpRacingLine, lCarPosition2D,
//                                             lpRacingLine->miLastKnownSectionID)
//               -- unlike IncludeHardNoGo this call is UNCONDITIONAL, and the last known id is
//               the hint rather than BrnWorld::KI_INVALID_SECTION_INDEX.
//   0x8277A3D8  invalid -> zero the 17 words at this+0x54C and return.
//   0x8277A408  lpRacingLine->miLastKnownSectionID = liSection.
//   0x8277A41C  GATHER, at most KI_ROUTE_EDGE_SECTIONS entries (`cmpwi cr6, r30, 0x30`):
//     0x8277A428    lpRacingLine->maSectionCache[liSection & 15].mCachedSectionIndex (the s16 at
//                   racingline + (id & 15)*0xB0 + 0xB8) != liSection -> stop. This inlined test is
//                   the DWARF's RacingLineGenerator::CacheUpToDate (BrnRacingLineGenerator.h:226)
//                   and it is exactly the condition GetSectionPointer @0x827655D0 would otherwise
//                   fire its StrStream assert on.
//     0x8277A444    lpSection = GetSectionPointer(lpRacingLine, liSection)
//     0x8277A448    !lpSection->mHardNoGoMap.mbReady -> stop (lpSection STAYS SET -- see below).
//     0x8277A454    `lvx128 v0, r3, 0x50` / `lvx128 v13, r3, 0x60` load the map's
//                   mCurrentAndPreviousLeft / mCurrentAndPreviousRight, and BOTH are then run
//                   through `vpermwi128 vX, vX, 0xBF`. 0xBF == (2,3,3,3), i.e. z/w -> x/y, which
//                   moves the PREVIOUS point into the Vector2 lanes: GetPreviousLeft() /
//                   GetPreviousRight() (DWARF BrnHardNoGoMap.h:139 / :142).
//                   (The permute immediate is split across the word: uimm = (b23<<7)|(b24<<6)|
//                   (b25<<5)|bits(b11..b15); calibrated against XMMatrixRotationX @0x8220352C and
//                   CreateLookAt @0x8220C72C, whose 0x63 is the yzxw cross-product swizzle.)
//   0x8277A488  AFTER the gather, if lpSection is non-null -- which it is whenever at least one
//               GetSectionPointer ran, INCLUDING the "map not ready" exit -- append that same
//               section's mCurrentAndPreviousLeft/Right with NO permute, i.e. GetCurrentLeft() /
//               GetCurrentRight(). That is what closes the polyline: entry(s0), entry(s1),
//               entry(s2), exit(s_last).
//   0x8277A4E4  per fan step i (r30 = 17, r7 = &row[i], r31 = &mTarget[i]):
//     0x8277A4E4    row[i] = 0.0 unconditionally, then walk the (liEdgeCount - 1) segments:
//     0x8277A504    lfLeft  = FanIntersectsEdge(laLeftEdgePoints,  liSegment, mFanOrigin2D,
//                                               mTarget[i])
//     0x8277A510    lfRight = FanIntersectsEdge(laRightEdgePoints, liSegment, mFanOrigin2D,
//                                               mTarget[i])  -- the second call reuses r3/r5/v1/v2
//                                               untouched, only r4 changes.
//     0x8277A514    both -1 -> next segment; otherwise take the nearer of the two hits and STOP
//                   scanning (the console falls straight through to the next fan step).
//     0x8277A548    lfRange = clamp(distance / 30.0, 0, 1)  (`fneg`+`fsel` low clamp,
//                   `fsubs`+`fsel` high clamp), then
//                   row[i] = (1 - lfRange)^2 * mTravelDirectionBias[i]   (this+0x54C + 0x264 ==
//                   this+0x7B0, mTravelDirectionBias).
//               Because FanIntersectsEdge only reports crossings at or beyond mTarget[i], the
//               distance is never below mfLookAheadRadius (10.0), so the row peaks at
//               (1 - 10/30)^2 == 0.444 and reaches 0 at 30 m. kfBias[eBiasMode_Race]
//               [eFan_AvoidEdges] == -200, so it is a strong penalty for rays that run into the
//               road edge close ahead.
// ============================================================================================
void SteeringFan::IncludeRouteEdgeIntersection(RacingLineGenerator* lpRacingLineGenerator, RacingLine* lpRacingLine)
{
    if (!lpRacingLine->mbIsInitialised)
    {
        return;
    }

    const s32 KF_MAX_EDGES_CACHED = 4;

    Vector2 laLeftEdgeCache[KF_MAX_EDGES_CACHED];
    Vector2 laRightEdgeCache[KF_MAX_EDGES_CACHED];

    Vector2 lCarPos2d;
    Convert3DVectorTo2D(lpRacingLine->mCarPos, lCarPos2d);

    s32 liSection = lpRacingLineGenerator->GetLocalSectionID(lpRacingLine, lCarPos2d, lpRacingLine->miLastKnownSectionID);

    if (liSection == BrnWorld::KI_INVALID_SECTION_INDEX)
    {
        ClearWeighting(eFan_AvoidEdges);
        return;
    }

    lpRacingLine->miLastKnownSectionID = liSection;

    s32 liEdgeCount = 0;
    SectionData* lpSection = NULL;

    // The far edges of the cached sections ahead, then the near edge of the last one.
    while (liEdgeCount < KF_MAX_EDGES_CACHED - 1)
    {
        if (lpRacingLine->maSectionCache[liSection & (RacingLine::KI_SECTION_CACHE_COUNT - 1)].mCachedSectionIndex != liSection)
        {
            break;
        }

        lpSection = lpRacingLineGenerator->GetSectionPointer(lpRacingLine, liSection);

        if (!lpSection->mHardNoGoMap.IsReady())
        {
            break;
        }

        laLeftEdgeCache[liEdgeCount] = lpSection->mHardNoGoMap.GetPreviousLeft();
        laRightEdgeCache[liEdgeCount] = lpSection->mHardNoGoMap.GetPreviousRight();
        ++liEdgeCount;
        ++liSection;
    }

    if (lpSection != NULL)
    {
        laLeftEdgeCache[liEdgeCount] = lpSection->mHardNoGoMap.GetCurrentLeft();
        laRightEdgeCache[liEdgeCount] = lpSection->mHardNoGoMap.GetCurrentRight();
        ++liEdgeCount;
    }

    s32 liIndex;

    for (liIndex = 0; liIndex < KI_FAN_STEPS; ++liIndex)
    {
        mfWeighting[eFan_AvoidEdges][liIndex] = 0.0f;

        Vector2 lEnd;   // :1852, never read: the PS3 line table loads mTarget[liIndex] in the two calls themselves (:1864, :1865)
        s32 liCacheIndex;

        for (liCacheIndex = 0; liCacheIndex < liEdgeCount - 1; ++liCacheIndex)
        {
            const f32 lfZDistanceLeft = FanIntersectsEdge(laLeftEdgeCache, liCacheIndex, mFanOrigin2D, mTarget[liIndex]);
            const f32 lfZDistanceRight = FanIntersectsEdge(laRightEdgeCache, liCacheIndex, mFanOrigin2D, mTarget[liIndex]);

            f32 lfBestZ;

            // -1 is "no intersection".
            if (lfZDistanceLeft == -1.0f)
            {
                if (lfZDistanceRight == -1.0f)
                {
                    continue;
                }

                lfBestZ = lfZDistanceRight;
            }
            else if (lfZDistanceRight == -1.0f || lfZDistanceLeft < lfZDistanceRight)
            {
                lfBestZ = lfZDistanceLeft;
            }
            else
            {
                lfBestZ = lfZDistanceRight;
            }

            f32 lfRatio = 1.0f - rw::math::vpu::Clamp(lfBestZ / KF_MAX_DISTANCE_FOR_EDGE_INTERCEPT, 0.0f, 1.0f);
            lfRatio *= lfRatio;

            mfWeighting[eFan_AvoidEdges][liIndex] = lfRatio * mTravelDirectionBias[liIndex];
            break;
        }
    }
}

// ========================================================================================
// IncludePreferCurrentDirection @0x827694A8   (this r3 only -- a leaf, no calls, no branches)
// Row eFan_PreferCurrentDirection (this+0x5D4 == mfWeighting[8]).
//
//   flt_82046E00 == 0.0625, flt_820C4168 == 0.5, flt_820C41F4 == 2.0, flt_82001C98 == 1.0.
//   row[i] = (1 - |((i * 0.0625) - 0.5) * 2|) ^ 2
// i.e. a squared tent peaking at 1 on the centre ray and falling to 0 at both fan edges. Note the
// console uses the literal 0.0625 here, NOT mfReciprocalSteps.
// (kfBias's eFan_PreferCurrentDirection column is 0.0 in all 10 bias modes in this build, so
// UpdateWeightings never actually calls it -- the body is here because the guard is the console's,
// not ours, and a later build/mode could re-enable the column.)
// ========================================================================================
void SteeringFan::IncludePreferCurrentDirection()
{
    for (s32 liStep = 0; liStep < KI_FAN_STEPS; ++liStep)
    {
        const f32 lfV      = std::fabs(((static_cast<f32>(liStep) * 0.0625f) - 0.5f) * 2.0f);
        const f32 lfWeight = 1.0f - lfV;
        mfWeighting[eFan_PreferCurrentDirection][liStep] = lfWeight * lfWeight;
    }
}

// ========================================================================================
// IncludeSmashIntoPlayer @0x82791230   (65 instructions)
//   r28 = this, r25 = lpCar, r26 = lpNearbyTraffic, r27 = leAggressionVictim.
// DWARF BrnAISteeringFan.cpp:1949.
//
//   0x8279124C  leAggressionVictim == -1 -> the console's CGS_ASSERT
//               ("Invalid global race car ID used in slam", BrnAISteeringFan.cpp:1952). It is a
//               StrStream-formatted assert the retail build DID emit, and it is NOT a guard:
//               control falls straight through into FindVictimInTraffic afterwards.
//   0x827912D8  lpPlayer = FindVictimInTraffic(lpNearbyTraffic, leAggressionVictim)
//   0x827912E8  no victim -> zero this+0x6A0 (== mfWeighting[11], eFan_SmashIntoPlayer), return
//   0x8279130C  f1 = flt_820C8074 == -4.5, f2 = flt_820C4890 == 20.0, r6 = 0xB
//               -> IncludeSmashIntoTarget(lpCar, lpPlayer, eFan_SmashIntoPlayer, -4.5, 20.0)
// The aheadness window is asymmetric because IncludeSmashIntoTarget's lfAheadness is in METRES:
// the victim may be up to 20 m ahead along our forward axis but only 4.5 m behind it.
// ========================================================================================
void SteeringFan::IncludeSmashIntoPlayer(AICar* lpCar, const NearbyVehicles* lpNearbyVehicles,
                                         EGlobalRaceCarIndex leAggressionVictim)
{
    CGS_ASSERT_STREAM_AT(leAggressionVictim != -1, "Invalid global race car ID used in slam\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/RacingLine/BrnAISteeringFan.cpp", 1952);

    const NearbyVehicle* lpPlayer = FindVictimInTraffic(lpNearbyVehicles, leAggressionVictim);
    if (lpPlayer == 0)
    {
        ClearWeighting(eFan_SmashIntoPlayer);              // @0x827912E8
        return;
    }

    IncludeSmashIntoTarget(lpCar, lpPlayer, eFan_SmashIntoPlayer,
                           -4.5f,          // f1 = flt_820C8074
                           20.0f);         // f2 = flt_820C4890
}

// ========================================================================================
// IncludeSmashIntoNearbyAI @0x82791338   (35 instructions)
//   r31 = this, r30 = lpCar, r5 = lpNearbyTraffic.
// DWARF BrnAISteeringFan.cpp:1976.
//
//   0x8279135C  lpNearbyAI = FindNeabyAIInTraffic(lpNearbyTraffic, lpCar)
//               (the console swaps its own arguments into r4 = r5, r5 = r30 first)
//   0x8279136C  none -> zero this+0x728 (== mfWeighting[13], eFan_SmashIntoRivals), return
//   0x8279138C  f1 = flt_820C8074 == -4.5, f2 = flt_820C4844 == 4.5, r6 = 0xD
//               -> IncludeSmashIntoTarget(lpCar, lpNearbyAI, eFan_SmashIntoRivals, -4.5, 4.5)
// The rival window is SYMMETRIC (+/-4.5 m) where the player window reaches 20 m ahead: a rival is
// only slammed when it is roughly alongside.
// ========================================================================================
void SteeringFan::IncludeSmashIntoNearbyAI(AICar* lpCar, const NearbyVehicles* lpNearbyVehicles)
{
    const NearbyVehicle* lpNearbyAI = FindNeabyAIInTraffic(lpNearbyVehicles, lpCar);
    if (lpNearbyAI == 0)
    {
        ClearWeighting(eFan_SmashIntoRivals);              // @0x8279136C
        return;
    }

    IncludeSmashIntoTarget(lpCar, lpNearbyAI, eFan_SmashIntoRivals,
                           -4.5f,          // f1 = flt_820C8074
                           4.5f);          // f2 = flt_820C4844
}

// ========================================================================================
// IncludeSmashIntoTarget @0x82787968   (159 instructions)
//   r31 = this, r30 = lpCar, r28 = lpTarget, r29 = leContributor,
//   f31 = lfMinAheadness (f1), f30 = lfMaxAheadness (f2).
// DWARF BrnAISteeringFan.cpp:2005; locals :2007..:2015.
//
//   0x827879A0  lCarPosition  = BrnMath::Flatten(lpCar->GetPosition())        -> v127
//   0x827879B8  lCarDirection = BrnMath::Flatten(lpCar->GetDirection())       -> v1
//   0x827879D0  lvx128 v0, r28, 0x10  == lpTarget->mCentre
//   0x827879D8  lRelativeVector = lpTarget->mCentre - lCarPosition            -> v12
//   0x827879C8..A4C  two refined vrsqrtefp chains: v10 = 1/|lCarDirection|, v9 = 1/|lRelativeVector|
//   0x82787A48  v8  = lCarDirection * v10                  == Normalize(lCarDirection)
//   0x82787A54  v10 = lRelativeVector * v9                 == lRelativeDirection
//   0x82787A5C..AA8  lfAheadness = Dot(Normalize(lCarDirection), lRelativeVector)  (a DISTANCE
//               along the car's forward axis, NOT a cosine -- the separation is NOT normalised
//               on this side of the dot, which is why the callers pass metres: -4.5 .. 20.0)
//   0x82787A70..AA0  lfSeparation = Magnitude(lRelativeVector), with the vcmpeqfp/vsel zero guard,
//               stored to var_70 and read back at 0x82787AAC BEFORE 0x82787ABC overwrites var_70
//               with lfAheadness. (Both scalars share the slot; the read order is load-bearing.)
//   0x82787AB0..AE0  lfProximity = 1.0 - Clamp(lfSeparation * flt_820047C8, 0, 1)
//               flt_820047C8 == 0.05 == 1/20 == 1/KF_MAX_SEPERATION_FOR_SLAM (DWARF :2015); the
//               console compiler folded the division into the reciprocal.
//   0x82787AE4  lfProximity == 0.0 -> zero the row
//   0x82787AF0  lfAheadness < lfMinAheadness -> zero the row
//   0x82787AF8  lfAheadness > lfMaxAheadness -> zero the row
//   0x82787B00  row base = this + leContributor*0x44 + 0x3B4 == mfWeighting[leContributor]
//   0x82787B20..BA0  per ray: ((Dot(lRelativeDirection, mUnitDirection[i]) + 1.0) * 0.5) * lfProximity
//               (the 1.0 and the 0.5 are built as one-lane Vector2 scalars on the stack --
//                flt_82001C98 into var_80 and flt_820C4168 into var_70 -- then vspltw'd; that is
//                the VecFloat idiom, not two more constants.)
// The row is written in [0,1] scaled by lfProximity: rays pointing AT the target score highest,
// rays pointing away score 0. kfBias supplies the sign/strength (AccumulateWeightings @0x82779088).
// ========================================================================================
void SteeringFan::IncludeSmashIntoTarget(AICar* lpCar, const NearbyVehicle* lpTarget, EFan_Contributors leContributor,
                                         f32 lfMinAheadness, f32 lfMaxAheadness)
{
    Vector2 lCarPosition = BrnMath::Flatten(lpCar->GetPosition());
    Vector2 lCarDirection = rw::math::vpu::Normalize(BrnMath::Flatten(lpCar->GetDirection()));
    Vector2 lRelativeVector = lpTarget->mCentre - lCarPosition;
    Vector2 lRelativeDirection = rw::math::vpu::Normalize(lRelativeVector);
    f32 lfSeparation = rw::math::vpu::Magnitude(lRelativeVector);
    const f32 lfAheadness = rw::math::vpu::Dot(lCarDirection, lRelativeVector);
    s32 liFanIndex;

    const f32 KF_MAX_SEPERATION_FOR_SLAM = 20.0f;   // the reciprocal at 0x820047C8

    lfSeparation = 1.0f - rw::math::vpu::Clamp(lfSeparation / KF_MAX_SEPERATION_FOR_SLAM, 0.0f, 1.0f);

    if (lfSeparation != 0.0f && lfAheadness >= lfMinAheadness && lfAheadness <= lfMaxAheadness)
    {
        for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
        {
            const f32 lfDirectionFactor = (rw::math::vpu::Dot(lRelativeDirection, mUnitDirection[liFanIndex]) + 1.0f) * 0.5f;

            mfWeighting[leContributor][liFanIndex] = lfDirectionFactor * lfSeparation;
        }
    }
    else
    {
        ClearWeighting(leContributor);
    }
}

// ========================================================================================
// FindNeabyAIInTraffic @0x82787BE8   (sic: the DWARF's spelling, BrnAISteeringFan.cpp:2048)
//   r31 = lpCar, r30 = the walking NearbyVehicle*, r29 = lpBestRival, f30 = lfOurSpeed,
//   f31 = lfBestProximity, v127 = lOurPosition, v126 = lOurMotion.
//
// NO IDA EXPORT EXISTS for 0x82787BE8 -- .ida-exports/BURNOUT_X360_ARTIST.XEX has no
// 0x82787BE8.json and scratch/aiwave2/names.tsv has no row for it, but IDA knows the name (it is
// in IncludeSmashIntoNearbyAI's xrefs_from). The whole body below was disassembled from the image
// bytes 0x82787BE8..0x82787E50 with tools/re/ppcdis.py; it is NOT inlined, IncludeSmashIntoNearbyAI
// really does `bl` it.
//
//   0x82787C20  f31 = flt_8204F664 == FLT_MAX                     (lfBestProximity seed)
//   0x82787C24  f30 = lpCar->GetSpeed()                           (lfOurSpeed)
//   0x82787C34  v127 = BrnMath::Flatten(lpCar->GetPosition())     (lOurPosition)
//   0x82787C4C  v126 = BrnMath::Flatten(lpCar->GetUsefulDirection()) (lOurMotion)
//   0x82787C60  GetCount() == 0 -> return NULL
//   constants hoisted out of the loop: f13 = flt_82001CC0 == 0.0, f10 = flt_820C4890 == 20.0,
//                                      f11 = 0x8300D6F8 (KF_SLAM_AHEADNESS),
//                                      f12 = 0x8300D75C (KF_SLAM_FROM_BEHIND_RELATIVE_SPEED)
//   loop, stride 0x70 from lpNearbyTraffic+0 (== mVehicle[i]):
//     0x82787C8C  mType (entry+0x20) != E_NEARBY_AI (1) -> next
//     0x82787CA8  lRelativePosition = mCentre - lOurPosition
//     0x82787CD0..D00  lfSeparation = Magnitude(lRelativePosition) (zero-guarded)
//     0x82787D04  lfSeparation > KF_AI_SMASH_SEPERATION (flt_820C4890 == 20.0) -> next
//     0x82787D0C  lfSeparation == 0.0 -> next
//     0x82787D50  lRelativePosition = Normalize(lRelativePosition)   <- REASSIGNED IN PLACE
//     0x82787D54..68  lfAheadness = Dot(lRelativePosition, lOurMotion)
//     0x82787D6C  lfAheadness < 0.0 -> next
//     0x82787D74..DCC  lfRelativeSpeed = lfOurSpeed - Magnitude(entry->mVelocity)
//     0x82787DE8  lfRelativeSpeed >  KF_SLAM_FROM_BEHIND_RELATIVE_SPEED -> keep the candidate
//     0x82787DF0  else lfAheadness > KF_SLAM_AHEADNESS -> next
//     0x82787DF8  lfProximity = MagnitudeSquared(lRelativePosition)
//     0x82787E14  lfProximity >= lfBestProximity -> next; else it is the new best
//
// CONSOLE QUIRK, REPRODUCED AS-IS. lfProximity is MagnitudeSquared of the ALREADY-NORMALISED
// lRelativePosition (`vmulfp128 v0, v10, v10` with v10 the unit vector written at 0x82787D50), so
// it is 1.0 for every candidate to within the rsqrt refinement error. With the FLT_MAX seed the
// FIRST qualifying rival therefore wins and no later one can displace it (1.0 >= 1.0 takes the
// `bge` skip). The DWARF confirms the shape -- MagnitudeSquared is called exactly once, and
// lRelativePosition is one variable that Normalize reassigns -- so this is the original source's
// own bug, not a transcription slip. Taking MagnitudeSquared before the Normalize would change
// rival selection; do NOT "fix" it.
// ========================================================================================
const NearbyVehicle* SteeringFan::FindNeabyAIInTraffic(const NearbyVehicles* lpNearbyTraffic,
                                                       AICar* lpCar)
{
    // DWARF BrnAISteeringFan.cpp:2076 -- declared inside the loop body. flt_820C4890 == 20.0.
    const f32 KF_AI_SMASH_SEPERATION = 20.0f;

    const NearbyVehicle* lpRival         = lpNearbyTraffic->mVehicle;       // DWARF :2050
    const NearbyVehicle* lpBestRival     = 0;                               // r29, :2051
    f32                  lfBestProximity = FLT_MAX;                         // flt_8204F664
    const f32            lfOurSpeed      = lpCar->GetSpeed();               // @0x82787C24
    const Vector2        lOurPosition    = BrnMath::Flatten(lpCar->GetPosition());
    const Vector2        lOurMotion      = BrnMath::Flatten(lpCar->GetUsefulDirection());

    for (s32 liTrafficIndex = lpNearbyTraffic->GetCount();                  // @0x82787C60
         liTrafficIndex != 0; ++lpRival)
    {
        --liTrafficIndex;
        if (lpRival->mType != E_NEARBY_AI)                                  // @0x82787C98
            continue;

        Vector2 lRelativePosition;
        lRelativePosition.mV = __vsubfp(lpRival->mCentre.mV, lOurPosition.mV);

        const f32 lfSeparation = rw::math::vpu::Magnitude(lRelativePosition);
        if (lfSeparation > KF_AI_SMASH_SEPERATION)                          // @0x82787D04
            continue;
        if (lfSeparation == 0.0f)                                           // @0x82787D0C
            continue;

        lRelativePosition = rw::math::vpu::Normalize(lRelativePosition);    // @0x82787D50

        const f32 lfAheadness = rw::math::vpu::Dot(lRelativePosition, lOurMotion);
        if (lfAheadness < 0.0f)                                             // @0x82787D6C
            continue;

        // `fcmpu relSpeed, K ; bgt -> keep` @0x82787DE8/0x82787DEC: only an ORDERED relSpeed > K
        // skips the aheadness test, so a NaN relative speed still gets it (FX-AINAN2; `<=` kept
        // the NaN candidate outright).
        const f32 lfRelativeSpeed = lfOurSpeed - rw::math::vpu::Magnitude(lpRival->mVelocity);
        if (!(lfRelativeSpeed > KF_SLAM_FROM_BEHIND_RELATIVE_SPEED)         // @0x82787DE8
            && lfAheadness > KF_SLAM_AHEADNESS)                             // @0x82787DF0
        {
            continue;
        }

        // See the CONSOLE QUIRK note above: lRelativePosition is the UNIT vector here.
        const f32 lfProximity = rw::math::vpu::MagnitudeSquared(lRelativePosition);
        if (lfProximity < lfBestProximity)                                  // @0x82787E14
        {
            lfBestProximity = lfProximity;
            lpBestRival     = lpRival;
        }
    }

    return lpBestRival;
}

// ========================================================================================
// FindPlayerInTraffic @0x82769510   (this r3 UNUSED, lpNearbyTraffic r4)
// First entry of the avoidance list whose mType (entry+0x20) is E_NEARBY_PLAYER (2); NULL when the
// list is empty or holds no player. The console walks the NearbyVehicles object itself with stride
// 0x70 from +0x00, which is mVehicle[i] -- named here, never offset-hacked.
// ========================================================================================
const NearbyVehicle* SteeringFan::FindPlayerInTraffic(const NearbyVehicles* lpNearbyTraffic)
{
    const NearbyVehicle* lpPlayer = lpNearbyTraffic->mVehicle;
    // ARTIST 0x82769534..0x8276954C advances a vehicle pointer and decrements the count.
    for (s32 liTrafficIndex = lpNearbyTraffic->GetCount(); liTrafficIndex != 0; ++lpPlayer)
    {
        --liTrafficIndex;
        if (lpPlayer->mType == E_NEARBY_PLAYER)
            return lpPlayer;
    }
    return 0;
}

// ========================================================================================
// FindVictimInTraffic @0x82769580   (this r3 UNUSED, lpNearbyTraffic r4, leAggressionVictim r5)
// First entry whose meGlobalRaceCarIndex (entry+0x24) equals the aggression victim; NULL if none.
// ========================================================================================
const NearbyVehicle* SteeringFan::FindVictimInTraffic(const NearbyVehicles* lpNearbyTraffic,
                                                      EGlobalRaceCarIndex leAggressionVictim)
{
    const NearbyVehicle* lpPlayer = lpNearbyTraffic->mVehicle;
    // ARTIST 0x827695AC..0x827695C4 uses the same pointer and remaining count.
    for (s32 liTrafficIndex = lpNearbyTraffic->GetCount(); liTrafficIndex != 0; ++lpPlayer)
    {
        --liTrafficIndex;
        if (lpPlayer->meGlobalRaceCarIndex == leAggressionVictim)
            return lpPlayer;
    }
    return 0;
}

// ========================================================================================
// IncludeDriveCloseToPlayer @0x82787E58   (214 instructions)
//   r30 = this, r31 = lpRacingLine, r28 = lpCar, r29 = lpNearbyTraffic then lpPlayer,
//   f26 = lfOurCarSpeed, v126 = lOurCarPosition, v127 = lPlayerUnitVelocity, f27 = lfCarSide.
// DWARF BrnAISteeringFan.cpp:2186; locals :2188..:2264.
//
//   0x82787E90  lfOurCarSpeed = lpCar->GetSpeed()
//   0x82787EA0  lpPlayer = FindPlayerInTraffic(lpNearbyTraffic)
//   0x82787EB0  no player -> zero this+0x6E4 (== mfWeighting[12]), return
//   0x82787ED8  lOurCarPosition: GetPosition(lpCar) then `vrlimi128 v10,v12,8,0` (lane 0 <- x)
//               and `vrlimi128 v126,v12,4,1` (lane 1 <- source lane 2 == z) -- the SAME XZ flatten
//               BrnMath::Flatten performs, written inline instead of called.
//   0x82787F10  lpRacingLine->mfImmmediateApproachSpeedOfTrafficAhead (+0xB20) = flt_82001CC0 == 0.0
//   0x82787F14  lpRacingLine->mfImmediateDistanceToTrafficImpact     (+0xB1C) = flt_820C3FAC == 100.0
//               (the proximity-speed inputs AIDriver::ProximitySpeed @0x82770800 reads; this
//                contributor resets them to "nothing ahead" before doing its own work.)
//   0x82787F1C..FDC  IsZero(lpPlayer->mVelocity) -> zero the row, return
//   0x82787FE0..8030  lPlayerUnitVelocity = Normalize(lpPlayer->mVelocity)
//   0x82788034  lPosA = BrnMath::Flatten(lpCar->GetPosition())   (a SECOND GetPosition call; the
//               DWARF lists AICar::GetPosition twice and BrnMath::Flatten once)
//   0x82788058..88  lPosB = lpPlayer->mCentre, lPosC = lPosB + lPlayerUnitVelocity,
//               lfCarSide = Cross(lPosC - lPosA, lPosB - lPosA)
//   0x827880A4  f27 = (lfCarSide >= 0) ? flt_82001C98 (1.0) : flt_820037C8 (-1.0)
//   loop i = 0..16 from 0x827880AC (r30 walks this+0x220, r25 walks this+0x6E4):
//     0x827880BC  lRelativePosition = lOurCarPosition - lpPlayer->mCentre
//     0x827880E8  lOurCarMotion     = mUnitDirection[i] * lfOurCarSpeed
//     0x827880F0  lRelativeVelocity = lOurCarMotion - lpPlayer->mVelocity            (-> v2)
//     0x827880EC..108  lfAheadness = Dot(lRelativePosition, mUnitDirection[i]) + KF_PROJECT_AHEAD
//                  (flt_820C488C == 5.0, DWARF :2260)
//     0x82788128  v1 = lRelativePosition - lPlayerUnitVelocity * that sum
//     0x82788130  BrnAI::DistancePosVelToOrigin(v1, v2)
//     0x82788138  lfPassingSpace = result * lfCarSide - KF_DESIRED_CLOSE_PASSING_SEPERATION (3.5)
//     0x82788140  lfPassingSpace >= 0 -> row[i] =  1.0 - Clamp(lfPassingSpace * 0.5, 0, 1)
//                 else                   row[i] = -Clamp(lfPassingSpace * -0.5, 0, 1)
//                 (0.5 == 1/KF_CLOSE_PASSING_RANGE; see the constants header.)
// The row is therefore +1 when the ray would put us exactly at the desired separation on the
// correct side and ramps to 0 as we drift KF_CLOSE_PASSING_RANGE beyond it; rays that would put
// us on the WRONG side (or inside the separation) score NEGATIVE.
// ========================================================================================
// DWARF BrnAISteeringFan.cpp:2180 / :2181 (sic). ARTIST multiplies by the reciprocal of the range (0.5, 0x82788144).
const f32 KF_CLOSE_PASSING_RANGE              = 2.0f;   // 0x820C487C
const f32 KF_DESIRED_CLOSE_PASSING_SEPERATION = 3.5f;   // 0x820C4880

void SteeringFan::IncludeDriveCloseToPlayer(RacingLine* lpRacingLine, AICar* lpCar, const NearbyVehicles* lpNearbyTraffic)
{
    s32 liFanIndex;
    const f32 lfOurCarSpeed = lpCar->GetSpeed();
    Vector2 lOurCarPosition;

    const NearbyVehicle* lpPlayer = FindPlayerInTraffic(lpNearbyTraffic);

    if (lpPlayer == NULL)
    {
        ClearWeighting(eFan_DriveCloseToPlayer);
        return;
    }

    Convert3DVectorTo2D(lpCar->GetPosition(), lOurCarPosition);

    lpRacingLine->mfImmmediateApproachSpeedOfTrafficAhead = 0.0f;
    lpRacingLine->mfImmediateDistanceToTrafficImpact = 100.0f;   // 0x820C3FAC

    Vector2 lPlayerUnitVelocity = lpPlayer->mVelocity;

    if (rw::math::vpu::IsZero(lPlayerUnitVelocity))
    {
        ClearWeighting(eFan_DriveCloseToPlayer);
        return;
    }

    lPlayerUnitVelocity = rw::math::vpu::Normalize(lPlayerUnitVelocity);

    Vector2 lRelativePosition;

    // Which side of the player's line of travel the car is on.
    const Vector2 lPosA = BrnMath::Flatten(lpCar->GetPosition());
    const Vector2 lPosB = lpPlayer->mCentre;
    const Vector2 lPosC = lPosB + lPlayerUnitVelocity;

    f32 lfCarSide = rw::math::vpu::Cross(lPosC - lPosA, lPosB - lPosA);
    lfCarSide = (lfCarSide >= 0.0f) ? 1.0f : -1.0f;

    for (liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        Vector2 lOurCarMotion;
        lOurCarMotion = mUnitDirection[liFanIndex] * lfOurCarSpeed;

        lRelativePosition = lOurCarPosition - lpPlayer->mCentre;

        const Vector2 lRelativeVelocity = lOurCarMotion - lpPlayer->mVelocity;

        const f32 lfAheadness = rw::math::vpu::Dot(lRelativePosition, mUnitDirection[liFanIndex]);

        static const f32 KF_PROJECT_AHEAD = 5.0f;   // 0x820C488C

        lRelativePosition -= lPlayerUnitVelocity * (lfAheadness + KF_PROJECT_AHEAD);

        const f32 lfPassingSpace = DistancePosVelToOrigin(lRelativePosition, lRelativeVelocity) * lfCarSide
                                 - KF_DESIRED_CLOSE_PASSING_SEPERATION;

        if (lfPassingSpace < 0.0f)
        {
            mfWeighting[eFan_DriveCloseToPlayer][liFanIndex] =
                -rw::math::vpu::Clamp(-lfPassingSpace / KF_CLOSE_PASSING_RANGE, 0.0f, 1.0f);
        }
        else
        {
            mfWeighting[eFan_DriveCloseToPlayer][liFanIndex] =
                1.0f - rw::math::vpu::Clamp(lfPassingSpace / KF_CLOSE_PASSING_RANGE, 0.0f, 1.0f);
        }
    }
}

// ========================================================================================
// CachePointAhead @0x827913C8   (this r3, lpRacingLineGenerator r4, lpRacingLine r5)
//
//   0x827913E0  if (!lpRacingLine->mbIsInitialised (racingline+0xBD0))
//                   { mbPointAheadKnown = false; mbCentreHereKnown = false; return; }
//   0x827913EC  if (kfBias[mode][eFan_DriftFinalLocation] != 0 ||
//                   kfBias[mode][eFan_DriftFinalDirection] != 0)
//                   mbPointAheadKnown = GetPointFarAhead(lpRacingLine, 40.0 (flt_82004D0C),
//                                                        mFanOrigin2D, mCentreFarAhead,
//                                                        mCentreAheadFarAhead);
//   0x8279144C  mbCentreHereKnown = GetCentreCentreLineHere(lpRacingLine, mCentreTarget,
//                                                           mCentreTarget, mCentreHere,
//                                                           mCentreAhead);
//               (the console loads v2 from this+0x330 and then `vmr v1, v2` -- BOTH vector
//                arguments are mCentreTarget; that is not a transcription slip.)
// ========================================================================================
// DWARF BrnAISteeringFan.cpp:2286: how far ahead CachePointAhead looks.
const f32 kfDriftLookAhead = 40.0f;   // 0x820C4884

void SteeringFan::CachePointAhead(RacingLineGenerator* lpRacingLineGenerator,
                                  RacingLine* lpRacingLine)
{
    if (lpRacingLine->mbIsInitialised)
    {
        if (kfBias[meBiasMode][eFan_DriftFinalLocation]  != 0.0f ||
            kfBias[meBiasMode][eFan_DriftFinalDirection] != 0.0f)
        {
#if BRN_AI_RACINGLINE_STACK_PRESENT
            mbPointAheadKnown = lpRacingLineGenerator->GetPointFarAhead(lpRacingLine,
                                                                        kfDriftLookAhead,
                                                                        mFanOrigin2D,
                                                                        mCentreFarAhead,
                                                                        mCentreAheadFarAhead);
#else
#endif
        }

#if BRN_AI_RACINGLINE_STACK_PRESENT
        mbCentreHereKnown = lpRacingLineGenerator->GetCentreCentreLineHere(lpRacingLine,
                                                                           mCentreTarget,
                                                                           mCentreTarget,
                                                                           mCentreHere,
                                                                           mCentreAhead);
#else
        mbCentreHereKnown = false;
#endif
    }
    else
    {
        mbPointAheadKnown = false;      // stb 0, 0x808
        mbCentreHereKnown = false;      // stb 0, 0x809
    }
}

// ========================================================================================
// IncludeDriftDirectionTracking @0x827881B0   (354 instructions -- a fully unrolled 17-step loop)
//   r3 = this, r4 = lpRacingLineGenerator (NEVER READ), r5 = lpRacingLine. Leaf: no prologue,
//   no calls, three `beqlr`/`blr` exits.
// DWARF BrnAISteeringFan.cpp:2327; locals :2339 lVectorToCentre, :2341 lLineVector, :2350 liFanIndex.
//
//   0x827881B0  !lpRacingLine->mbIsInitialised (+0xBD0)  -> return, row LEFT AS IT WAS
//   0x827881BC  !mbPointAheadKnown (this+0x808)          -> return, row LEFT AS IT WAS
//               (neither arm zeroes the row -- `beqlr`, unlike every other contributor here.)
//   0x827881E0  lVectorToCentre = mCentreAheadFarAhead (this+0x380) - mCentreFarAhead (this+0x370)
//   0x827881F8..828C  IsZero(lVectorToCentre): if it IS zero the normalise is SKIPPED
//               (`bne cr6, loc_827882DC`) and the raw zero vector is used for every dot -- the
//               console does not bail out here, so the row is written with 0.5 everywhere.
//   0x82788290..D8  lLineVector = Normalize(lVectorToCentre)
//   0x827882F0..8730  17 unrolled steps over this+0x220 .. +0x320 (mUnitDirection[0..16]) writing
//               this+0x618 .. +0x658 == mfWeighting[9] (eFan_DriftFinalDirection):
//                 lfAheadness = Dot(mUnitDirection[i], lLineVector)
//                 row[i] = (Clamp(lfAheadness, flt_820037C8 == -1.0, flt_82001C98 == 1.0) + 1.0)
//                          * flt_820C4168 (0.5)
//               i.e. the alignment remapped from [-1,1] to [0,1].
//
// PROVABLY UNREACHABLE IN THIS BUILD: kfBias[mode][eFan_DriftFinalDirection] is 0.0 in all ten
// bias modes, so UpdateWeightings @0x827947EC never calls this. Bodied for completeness; if a
// later build re-enables column 9 it is already correct.
// ========================================================================================
void SteeringFan::IncludeDriftDirectionTracking(RacingLineGenerator* lpRacingLineGenerator,
                                                RacingLine* lpRacingLine)
{
    (void)lpRacingLineGenerator;   // r4 -- never read by the console body

    if (!lpRacingLine->mbIsInitialised)                                     // @0x827881B0
        return;
    if (!mbPointAheadKnown)                                                 // @0x827881BC
        return;

    Vector2 lVectorToCentre = mCentreAheadFarAhead - mCentreFarAhead;        // @0x827881F0

    Vector2 lLineVector;                                                    // DWARF :2341
    if (!rw::math::vpu::IsZero(lVectorToCentre, rw::math::fpu::EPSILON))   // @0x8278828C
        lLineVector = rw::math::vpu::Normalize(lVectorToCentre);
    else
        lLineVector = lVectorToCentre;

    for (s32 liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        const Vector2 lVectorToFanTarget = mUnitDirection[liFanIndex];     // DWARF :2354
        const f32 lfAheadness = rw::math::vpu::Dot(lVectorToFanTarget, lLineVector);
        mfWeighting[eFan_DriftFinalDirection][liFanIndex] =
            (rw::math::fpu::Clamp(lfAheadness, -1.0f, 1.0f) + 1.0f) * 0.5f;
    }
}

// ========================================================================================
// IncludeDriftLocationTracking @0x82788738   (354 instructions -- the same unrolled shape)
//   r3 = this, r4 = lpRacingLineGenerator (NEVER READ), r5 = lpRacingLine. Leaf.
// DWARF BrnAISteeringFan.cpp:2372; locals :2380 lVectorToCentre, :2387 lLineVector,
// :2405 liFanIndex, :2409 lVectorToFanTarget, :2413 lfAheadness.
//
//   0x82788738  !lpRacingLine->mbIsInitialised (+0xBD0)  -> return, row LEFT AS IT WAS
//   0x82788744  !mbPointAheadKnown (this+0x808)          -> return, row LEFT AS IT WAS
//   0x82788768  lVectorToCentre = mCentreFarAhead (this+0x370) - mFanOrigin2D (this+0x350)
//   0x82788814  IsZero(lVectorToCentre) -> `bnelr`, RETURN (this is where the two drift
//               contributors differ: the direction one merely skips the normalise)
//   0x82788818..74  lLineVector = Normalize(lVectorToCentre)
//   0x82788834..8CB8  17 unrolled steps over mUnitDirection[0..16] writing this+0x65C .. +0x69C
//               == mfWeighting[10] (eFan_DriftFinalLocation), identical arithmetic to the
//               direction row: (Clamp(Dot(unit, lLineVector), -1, 1) + 1) * 0.5.
//
// PROVABLY UNREACHABLE IN THIS BUILD for the same reason as the direction row: the
// kfBias[mode][eFan_DriftFinalLocation] column is 0.0 in all ten modes.
// ========================================================================================
void SteeringFan::IncludeDriftLocationTracking(RacingLineGenerator* lpRacingLineGenerator,
                                               RacingLine* lpRacingLine)
{
    (void)lpRacingLineGenerator;   // r4 -- never read by the console body

    if (!lpRacingLine->mbIsInitialised)                                     // @0x82788738
        return;
    if (!mbPointAheadKnown)                                                 // @0x82788744
        return;

    Vector2 lVectorToCentre = mCentreFarAhead - mFanOrigin2D;               // @0x82788768

    if (rw::math::vpu::IsZero(lVectorToCentre, rw::math::fpu::EPSILON))    // @0x82788814
        return;

    Vector2 lLineVector = rw::math::vpu::Normalize(lVectorToCentre);

    for (s32 liFanIndex = 0; liFanIndex < KI_FAN_STEPS; ++liFanIndex)
    {
        const Vector2 lVectorToFanTarget = mUnitDirection[liFanIndex];     // DWARF :2409
        const f32 lfAheadness = rw::math::vpu::Dot(lVectorToFanTarget, lLineVector);
        mfWeighting[eFan_DriftFinalLocation][liFanIndex] =
            (rw::math::fpu::Clamp(lfAheadness, -1.0f, 1.0f) + 1.0f) * 0.5f;
    }
}

}
