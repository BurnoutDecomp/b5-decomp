#include "GameSource/World/AI/BrnAIAggression.h"
#include "GameSource/World/AI/BrnAICar.h"
#include "GameSource/World/AI/BrnAIUtils.h"                 // BrnAI::StepTo (step-toward helper)
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\""../World/AI/BrnAIAggression.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Numeric/CgsRandom.h"       // CgsNumeric::Random (mRandom.RandomFloat)
#include "rw/math/vpu/vector3_operation.h"                  // rw::math::vpu vector ops
#include "rw/math/fpu/scalar_operation.h"                   // rw::math::fpu::Clamp (SetSlowOvertakingSpeed)

#include <cfloat>                                         // FLT_MAX (0x7F7FFFFF)

#include <cmath>   // std::fabs, std::sqrt where the de-SIMD'd math needs scalar helpers; std::fmaf (rule 3)
#include <cstdlib>  // [DIAG] getenv -- BRN_MM_DIAG only
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG] CgsDev::Log::gpDebugPrint -- BRN_MM_DIAG only

// BrnAI::AIAggression -- the rival-AI aggression / slam-lineup state machine (Burnout's
// "shunting" AI brain). This TU bodies the 35 state-machine functions against the AICar
// minimal-slice foundation (BrnAICar.h); the AIAggression layout + method interface live in
// BrnAIAggression.h, and GetTargetPos is bodied separately in BrnAIAggression.cpp. Bodies were
// reconstructed from the X360 pseudocode/asm and adversarially verified per function group.
//
// File-local tuning constants below: the 0x820Cxxxx values are the rodata literal pool, read
// straight out of image.bin. The 0x8300Dxxx family is .bss and now lives in
// the DWARF file-scope set below, recovered from the CRT start-up initialisers that write it
// (0x82C685B8..0x82C69488). No 0.0f placeholder tunables remain in this TU.

namespace BrnAI
{
    namespace vpu = rw::math::vpu;


// =================================================================================================
// [DIAG] NOT IN THE X360 BINARY -- the MARKED-MAN aggression witness (issue #24), opt-in via
// BRN_MM_DIAG=1.  It measures, once per second PER AI CAR, exactly the quantities the report is
// about: how close each rival is to the player, what route-finding style it was given, whether
// the module judged it suitable for aggression, what aggression level it was seeded with, and
// which aggression state its machine is sitting in -- plus a running tally of DecideToAttack's
// FOUR exits, so "the AI is not aggressive" can be attributed to a specific reject. While a slam
// lineup point is valid it adds an `[mm-ai] lineup` line: the point's and the car's lateral
// offsets in the target's frame (crash parity 2026-09-22, tests/AIAggressionLive.ps1).
//
// The per-car clock is the car's OWN accumulated lfTimeStep, not a global frame counter: a car
// whose Update stops being called simply stops printing, which is itself the answer to "is the
// aggression machine running at all?".
//
// ⛔ It must NOT call Aggressiveness::GetAggressionLevel(): that accessor CGS_ASSERTs
// mbAggressionLevelSet, and an assert PAUSES the sim -- a witness that can stall the run it is
// measuring is worse than no witness.  DiagAggressionLevel() is the same load without the assert.
// DELETE-WHEN issue #24 is closed.
// =================================================================================================
namespace
{

    // DecideToAttack exit tally.  Every call lands in exactly one bucket.
    s32 gsiAttackCalls        = 0;   // total calls
    s32 gsiAttackProxReject   = 0;   // miProximityIndex < 0
    s32 gsiAttackMarkedManYes = 0;   // MARKED_MAN + player slower than KF_MARKED_MAN_ALWAYS_ATTACK_SPEED
    s32 gsiAttackRaceReject   = 0;   // RACE + within 1000 of the checkpoint
    s32 gsiAttackRollYes      = 0;   // die roll beat the aggression level
    s32 gsiAttackRollNo       = 0;   // die roll lost

}

    // ===== BrnAIAggression.cpp's DWARF file-scope tunables, in declaration order =====
// The static ones are ARTIST's .rdata 0x820C426C..0x820C42F8, one word each in this order (the XDK
// lays a referenced const float out in definition order; the values are the image's). The DWARF
// names with no word there have no X360 reader and are left out: :36 KF_SLAM_DROP_BACK_TIME, :38
// KF_SLAM_STEER_OUT_TIME, :39 KF_TIME_TO_TARGET_POS (the one 1.5 slot is :40's: StopAttacking's
// veer), :42 KF_GROUP_TARGET_ACTIVE_TIME, :46 KF_CLOSE_SO_ALMOST_MATCH_SPEED, :67
// KF_BEHIND_OTHER_CAR. :365..:367, :802, :976 and :1120 follow, at file scope before their
// readers, at 0x820C42FC..0x820C4310.
// UNRESOLVED: :95/:96 (UpdateAggressionStateOvertakeFast's 5 / 20 cap), :111/:112
// (CalcSpeedMatchSpeed's 5 + rate * 15 / 20) and :365..:367 (CheckForCarVeeringAwayFromPlayer's
// 0.25 / 1.0 / 0.2) are not referenced yet, so their words are missing from our block. ARTIST
// reads those values from __real@ literals (0x820C488C, 0x820C4890, 0x82003F40, 0x82001C98), as
// only happens once an earlier function of the unity has loaded each value as a literal; ours
// loads 5 and 20 from named slots first (IsPlayerProtected's KF_PRE_AGGRESSION_DELAY, the debug
// component's text scale), and with the names these three readers lose their exact standalone
// copies.
//
// The mph tunables are dynamically initialised as `mph * CgsCore::KF_MPH_TO_MPS` by the CRT init
// bank in this same order (0x82C68B28..0x82C68EA8, each stored to .bss), so their readers load them
// from storage; names at their PS3 readers: :44/:45/:48/:49 SetSlowFallbackSpeed 0x9C91B4 and
// GetSpeedMatchSpeed 0xA04290, :54..:57 GetMinFallBackSpeed (0x82770A78..0x82770AB0), :60
// ClipOffBehind, :61 Prepare 0x9B53D4, :69..:79 GetMaxOvertakeSpeed / SetSlowOvertakingSpeed, :84
// RelativeSpeedDifferenceIsTooBig 0x9C9658, :87 CarIsTooSlow 0x9C9584, :91/:92/:104/:105/:107
// GetSpeedMatchSpeed 0xA04290, :134 DecideToAttack 0x9C9424. :74/:75 are not const: the AI debug
// component registers them.
const f32 KF_MIN_POST_ATTACK_WAIT_TIME = 1.0f;                                    // :30 rdata 0x820C426C
const f32 KF_MAX_POST_ATTACK_WAIT_TIME = 1.0f;                                    // :31 rdata 0x820C4270

const f32 KF_QUICK_PRE_SLAM_STATE_TIME      = 1.0f;                               // :34 rdata 0x820C4274
const f32 KF_SLAM_MAX_MOVE_TO_POSITION_TIME = 12.0f;                              // :35 rdata 0x820C4278
const f32 KF_SLAM_TIME                      = 2.5f;                               // :37 rdata 0x820C427C
const f32 KF_POST_ATTACK_VEER_TIME          = 1.5f;                               // :40 rdata 0x820C4280
const f32 KF_PASSIVELY_PASS_PLAYER_TIME     = 12.0f;                              // :41 rdata 0x820C4284

const f32 KF_DROP_BACK_SPEED                        =  60.0f * CgsCore::KF_MPH_TO_MPS;   // :44 -> 0x8300D6F4
const f32 KF_DROP_BACK_RAPIDLY                      =  40.0f * CgsCore::KF_MPH_TO_MPS;   // :45 -> 0x8300D784

const f32 KF_EASY_RELATIVE_PASSING_SPEED            =  20.0f * CgsCore::KF_MPH_TO_MPS;   // :48 -> 0x8300D728
const f32 KF_HARD_RELATIVE_PASSING_SPEED            =   2.0f * CgsCore::KF_MPH_TO_MPS;   // :49 -> 0x8300D7D8

const f32 KF_FODDER_IN_RACE_TIME_SHORT = 0.0f;                                    // :51 rdata 0x820C4288
const f32 KF_FODDER_IN_RACE_TIME_LONG  = 2.0f;                                    // :52 rdata 0x820C428C

const f32 KF_MINIMUM_SLOW_FALL_BACK_SPEED_RACE       = 100.0f * CgsCore::KF_MPH_TO_MPS;  // :54 -> 0x8300D7DC
const f32 KF_MINIMUM_SLOW_FALL_BACK_SPEED_ROAD_RAGE  =  60.0f * CgsCore::KF_MPH_TO_MPS;  // :55 -> 0x8300D744
const f32 KF_MINIMUM_SLOW_FALL_BACK_SPEED_MARKED_MAN =   0.0f * CgsCore::KF_MPH_TO_MPS;  // :56 -> 0x8300DB2C
const f32 KF_MINIMUM_SLOW_FALL_BACK_SPEED_PURSUIT    =  90.0f * CgsCore::KF_MPH_TO_MPS;  // :57 -> 0x8300D988
const f32 KF_SLOW_CLIP_SPEED                        =  20.0f * CgsCore::KF_MPH_TO_MPS;   // :58 -> 0x8300D754
const f32 KF_RELATIVE_CLIP_AWAY_SPEED               =  10.0f * CgsCore::KF_MPH_TO_MPS;   // :59 -> 0x8300D7F0
const f32 KF_MINIMUM_SLOW_CLIP                      =  80.0f * CgsCore::KF_MPH_TO_MPS;   // :60 -> 0x8300D720
const f32 KF_DEFAULT_NON_SPEED_MATCH_SPEED          =  80.0f * CgsCore::KF_MPH_TO_MPS;   // :61 -> 0x8300DC64

const f32 KF_POST_SLAM_AHEAD_POSITION = 2.0f;                                     // :63 rdata 0x820C4290

const f32 KF_SLOW_OVERTAKE_DURATION = 8.0f;                                       // :65 rdata 0x820C4294

const f32 KF_RELATIVE_FAST_OVERTAKING_SPEED         =  20.0f * CgsCore::KF_MPH_TO_MPS;   // :69 -> 0x8300DBE0
const f32 KF_RELATIVE_SLOW_OVERTAKING_SPEED         =   5.0f * CgsCore::KF_MPH_TO_MPS;   // :70 -> 0x8300D758
const f32 KF_MAX_MAX_OVERTAKE_SPEED                 = 190.0f * CgsCore::KF_MPH_TO_MPS;   // :71 -> 0x8300D7A0
const f32 KF_MAX_MIN_OVERTAKE_SPEED                 = 160.0f * CgsCore::KF_MPH_TO_MPS;   // :72 -> 0x8300D970

f32       KF_MAX_MAX_MARKED_MAN_OVERTAKE_SPEED      = 200.0f * CgsCore::KF_MPH_TO_MPS;   // :74 -> 0x8300D714
f32       KF_MAX_MIN_MARKED_MAN_OVERTAKE_SPEED      = 160.0f * CgsCore::KF_MPH_TO_MPS;   // :75 -> 0x8300D6F0

const f32 KF_MIN_OVERTAKE_SPEED                     = 120.0f * CgsCore::KF_MPH_TO_MPS;   // :77 -> 0x8300D71C

const f32 KF_EXCESS_SPEED_ALLOWED_FOR_SLOW_OVERTAKE =  20.0f * CgsCore::KF_MPH_TO_MPS;   // :79 -> 0x8300D778

const f32 KF_MAX_LATERAL_SLAM_DIST = 30.0f;                                       // :82 rdata 0x820C4298

const f32 KF_SLAM_MAX_SPEED_DIFF                    =  40.0f * CgsCore::KF_MPH_TO_MPS;   // :84 -> 0x8300D70C

const f32 KF_AGGRESSION_MIN_TARGET_SPEED            =  40.0f * CgsCore::KF_MPH_TO_MPS;   // :87 -> 0x8300D9A0

const f32 KF_MAX_ATTACK_SPEEDMATCH_RANGE            =  50.0f * CgsCore::KF_MPH_TO_MPS;   // :90 -> 0x8300D930
const f32 KF_MIN_AGGRESSIVE_SPEED                   =  50.0f * CgsCore::KF_MPH_TO_MPS;   // :91 -> 0x8300D7D0
const f32 KF_MIN_AGGRESSIVE_SPEED_IN_MARKED_MAN     =   0.0f * CgsCore::KF_MPH_TO_MPS;   // :92 -> 0x8300D6E8

const f32 KF_OVERTAKE_M_AHEAD                   = 20.0f;                          // :95 rdata 0x820C429C
const f32 KF_OVERTAKE_AHEAD_IN_ROAD_RAGE        = 5.0f;                           // :96 rdata 0x820C42A0
const f32 KF_SLOW_OVERTAKE_M_AHEAD              = 12.0f;                          // :97 rdata 0x820C42A4
const f32 KF_FALLEN_BEHIND_DURING_SLOW_OVERTAKE = -5.0f;                          // :98 rdata 0x820C42A8

const f32 K_SPEED_MATCH_MIN_RELATIVE = 1.0f;                                      // :102 rdata 0x820C42AC

const f32 K_SPEED_MATCH_MAX_SLOW_DOWN_EASY          =  50.0f * CgsCore::KF_MPH_TO_MPS;   // :104 -> 0x8300D72C
const f32 K_SPEED_MATCH_MAX_SLOW_DOWN_HARD          =  10.0f * CgsCore::KF_MPH_TO_MPS;   // :105 -> 0x8300DB08

const f32 K_SPEED_MATCH_MAX_SPEED_UP                =  30.0f * CgsCore::KF_MPH_TO_MPS;   // :107 -> 0x8300D830
const f32 KF_OVERTAKE_TO_SLAM_DISTANCE        = 4.0f;                             // :108 rdata 0x820C42B0
const f32 KF_SLAM_POST_SLAM_ACROSS_SEPARATION = 6.0f;                             // :109 rdata 0x820C42B4

const f32 KF_SLOW_SPEED_MATCH_ACCELERATION = 5.0f;                                // :111 rdata 0x820C42B8
const f32 KF_FAST_SPEED_MATCH_ACCELERATION = 20.0f;                               // :112 rdata 0x820C42BC

const f32 KF_FAST_MOVE_TOWARDS_MATCHING    = 90.0f;                               // :114 rdata 0x820C42C0
const f32 KF_SLOW_MOVE_TOWARDS_MATCHING    = 10.0f;                               // :115 rdata 0x820C42C4
const f32 KF_SHIFT_TO_SLAM_BACK_OF_CAR     = -3.0f;                               // :116 rdata 0x820C42C8
const f32 KF_SPEEDMATCH_ACROSS_FROM_PLAYER = 20.0f;                               // :117 rdata 0x820C42CC
const f32 KF_SLAM_THROUGH_DISTANCE         = 8.0f;                                // :118 rdata 0x820C42D0
const f32 KF_PRE_SLAM_ACROSS_DISTANCE      = 7.5f;                                // :119 rdata 0x820C42D4

const f32 KF_ATTACKING_AI_FALLEN_BEHIND = -3.0f;                                  // :121 rdata 0x820C42D8

const f32 KF_SLAM_LONGITUDINAL_OVERLAP_BEHIND = -3.0f;                            // :123 rdata 0x820C42DC
const f32 KF_SLAM_LONGITUDINAL_OVERLAP_AHEAD  = 2.0f;                             // :124 rdata 0x820C42E0

// GetSpeedMatchStartDistanceBehind = Lerp(DIFFICULT, EASY), Ahead = Lerp(NEAR, FAR) (PS3
// 0x9BA8A0 / 0x9BA844). OutOfSpeedMatchRange's separation test lerps 0x820C42F0 / 0x820C42EC
// (0x8278B6D8): Ahead, as PS3 0xA04DB0 has it, so FAR/NEAR are the last pair, in DWARF order.
const f32 KF_SPEEDMATCH_BEHIND_PLAYER_EASY      = 40.0f;                          // :126 rdata 0x820C42E4
const f32 KF_SPEEDMATCH_BEHIND_PLAYER_DIFFICULT =  0.0f;                          // :127 rdata 0x820C42E8
const f32 KF_SPEEDMATCH_AHEAD_OF_PLAYER_FAR     = 60.0f;                          // :128 rdata 0x820C42EC
const f32 KF_SPEEDMATCH_AHEAD_OF_PLAYER_NEAR    =  0.0f;                          // :129 rdata 0x820C42F0

const f32 KF_FODDER_POSITION = 2.0f;                                              // :131 rdata 0x820C42F4

const f32 KF_DROP_BACK_TO_SLAM_TIME = 16.0f;                                      // :133 rdata 0x820C42F8
const f32 KF_MARKED_MAN_ALWAYS_ATTACK_SPEED         =  90.0f * CgsCore::KF_MPH_TO_MPS;   // :134 -> 0x8300D974

// SpurtForward's passing speed is 130 mph: CgsCore::KF_MPH_TO_MPS (.data 0x82F31928, the engine's
// extern, 0.44704) * 130.0, multiplied at run time.

    // ================================================================================
    // The ONE definition of the static member declared in BrnAIAggression.h (DWARF :370).
    //
    // X360: the object lives in .bss at 0x8300D540 and its layout is CgsNumeric::Random
    // store-for-store -- flt_8300D540..+0x1C is the 8-slot [1,2) float ring,
    // qword_8300D560 (== +0x20) is muSeed and dword_8300D568 (== +0x28) is
    // muOldestBufferIndex. It has NO C++ static initialiser and no CRT init entry: the image
    // is zero-filled across that whole region, and AIAggression::Construct @0x8278B390 is
    // what primes it -- it inlines Random::Construct over the static (seed 0x8FE06DC2, built
    // by li r8, 0x6DC2 @0x8278B39C + oris r8, r8, 0x8FE0 @0x8278B3A4; index zeroed
    // @0x8278B3DC; then the eight-iteration ring refill @0x8278B3E4..0x8278B438).
    // ================================================================================
    CgsNumeric::Random AIAggression::mRandom;

    // BrnAI::AIAggression::GetTargetPos @0x827656D0. Returns the cached world-space target
    // position by value; asserts mbTargetPosValid, then copies mTargetPos into the (ABI-hidden)
    // return slot (the X360 build does a single 16-byte lvx128/stvx128 move from this+0x30).
    // Called by AIDriver::GenerateRacingLine. (Belongs to the class:BrnAI::AIAggression TU; kept
    // here so the whole AIAggression body set lives in one file.)
    Vector3 AIAggression::GetTargetPos()
    {
        CGS_ASSERT_AT(mbTargetPosValid,
            "mbTargetPosValid",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIAggression.h", 442 /* ARTIST 0x82765700 */);

        return mTargetPos;
    }

// CurveToKeepLarge @0x827669C0.
//
// Shapes a signed [-1,1] distance scale through a quadratic ease that keeps magnitudes
// large near the centre: negative inputs map via (x+1)^2-1, positive inputs via the
// odd-symmetric -((1-x)^2-1). Endpoints map to +/-1, zero maps to zero.
//
// NaN polarity (FX-AINAN2): the two range asserts are `fcmpu x,-1.0 ; bge` @0x827669EC/0x827669F0
// and `fcmpu x,1.0 ; ble` @0x82766A18/0x82766A1C, both TAKEN on an unordered compare, so a NaN
// input skips both asserts on the console; spelt as the negated strict compares. The arm test
// uses ble @0x82766A48 to send a nonpositive or unordered input to the second arm.
f32 CurveToKeepLarge(f32 lfInput)
{
    static const char KAC_ARTIST_FILE[] = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIAggression.cpp";
    CGS_ASSERT_AT(!(lfInput < -1.0f), "lfDistScale >= -1.0f", KAC_ARTIST_FILE, 2182);
    CGS_ASSERT_AT(!(lfInput > 1.0f), "lfDistScale <= 1.0f", KAC_ARTIST_FILE, 2183);

    if ( lfInput > 0.0f )
        return -(((1.0f - lfInput) * (1.0f - lfInput)) - 1.0f);
    else
        return ((lfInput + 1.0f) * (lfInput + 1.0f)) - 1.0f;
}

// BrnAI::AIAggression::AcrossSeparationTooBig @0x8277DE38.
//
// True when the target is laterally too far to line up a slam: either the straight-line
// separation already exceeds 20 units, or (when close enough) the across-track component
// of that separation exceeds 20 units.
//
// NaN polarity (FX-AINAN2): `fcmpu sep, flt_820C4890 (20.0) ; ble` @0x8277DE5C/0x8277DE60 is
// TAKEN on an unordered compare, so a NaN separation goes on to the across test (and a NaN across
// then fails `bgt` @0x8277DE8C -> false); `sep <= 20` sent it to `return true`.
bool AIAggression::AcrossSeparationTooBig(const AICar* lpThisCar, const AICar* lpOtherCar)
{
    // ARTIST loads mpCar (lwz r4, 8(r31), 0x8277DE4C) for both calls and never reads the first parameter;
    // the true arm comes first (ble over `li r3, 1`, 0x8277DE60..0x8277DE6C).
    if ( GetSeparation(mpCar, lpOtherCar) > 20.0f )
        return true;

    if ( GetAcrossSeparation(mpCar, lpOtherCar) > KF_SPEEDMATCH_ACROSS_FROM_PLAYER )
        return true;   // li r3, 1 / bgt / li r3, 0 straight into the result register (0x8277DE88..0x8277DE90)

    return false;
}

// BrnAI::AIAggression::CalcSeparationAcrossToTarget @0x82771248.
//
// UNSIGNED lateral separation between mpCar and mpTargetCar: the ground-plane offset from the
// target to our car, projected onto our car's FLATTENED, normalised right axis, magnitude only.
// When the flattened right axis is (near) zero -- the car on its side -- it returns FLT_MAX,
// which the only caller, CanSlam (`>= 30`), refuses.
//
// X360 ASM: v127 = GetPosition(mpTargetCar), v126 = GetPosition(mpCar). GetRight(mpCar) goes to
// the stack quad and its Y lane is overwritten with flt_82001CC0 (0.0) by the stfs @0x82771324,
// BEFORE the lvx128 v12 reload @0x8277132C, so the right axis is flattened ahead of both the
// degenerate test and the normalisation; vsubfp128 v0,v126,v127 @0x82771318 (pos(mpCar) -
// pos(mpTargetCar)) gets the same Y store @0x8277134C. The degenerate test is the SDK IsZero:
// vandc against the 0x80000000 mask (|right|) @0x82771350, vrlimi128 @0x82771358 copies |x| into
// the w lane, vcmpgtfp. against splat(flt_820C3B70) @0x8277135C, and the CR6 "all false" bit
// (extrwi 26 @0x82771364) branches to lfs f1, flt_8204F664 @0x82771374. "No lane above the
// tolerance" also holds for NaN lanes, so the test is spelt that way round. Otherwise vrsqrtefp
// + two Newton steps normalise the flat right, vmsum3fp128 @0x827713CC dots the flat offset with
// it and vandc v0,v0,v13 @0x827713D0 clears the sign bit (fabs). PS3 0xA05E3C matches (insrdi
// 0.0 into right.y, the FLT_MAX literal, a closing vandc); the DWARF lists two Vector3::SetY and
// Abs<VecFloat>. Until 2026-09-22 this returned the SIGNED dot of an unflattened right (and
// lvAcross.x when degenerate), so a target 30+ m on the car's right passed CanSlam
// (crash-parity audit G00-D2).
f32 AIAggression::CalcSeparationAcrossToTarget()
{
    CGS_ASSERT_AT(mpTargetCar != NULL, "mpTargetCar != NULL", CGS_ARTIST_FILE, 2078);
    CGS_ASSERT_AT(mpCar != NULL, "mpCar != NULL", CGS_ARTIST_FILE, 2079);

    Vector3 lvDiff = mpCar->GetPosition() - mpTargetCar->GetPosition();
    Vector3 lvRight = mpCar->GetRight();
    lvRight.mV.y = 0.0f;
    lvDiff.mV.y = 0.0f;

    if (!(std::fabs(lvRight.mV.x) > FLT_EPSILON || std::fabs(lvRight.mV.z) > FLT_EPSILON))
    {
        return FLT_MAX;
    }

    return std::fabs(rw::math::vpu::Dot(lvDiff, rw::math::vpu::Normalize(lvRight)));
}

// ===== CalcSpeedMatchSpeed =====
// BrnAI::AIAggression::CalcSpeedMatchSpeed @0x8278B7A8.
//
// Drives the AI car's speed one frame toward its desired speed-match speed. Caches the
// raw (non-speed-matched) target speed in mfNonSpeedMatchedSpeed, asks GetSpeedMatchSpeed
// for the desired speed this frame, then StepTo()s the car's current speed toward it,
// capping the per-frame change by an acceleration rate. E_ROUTE_FINDING_ROAD_RAGE / E_ROUTE_FINDING_MARKED_MAN use a flat
// 20.0 cap; every other style scales the car's tuned acceleration-rate knob (15*rate + 5).
//
// Register/param binding (authoritative DWARF signature is (lfTimeStep, lfTargetSpeed)):
// the X360 build stores a2 (== first param == lfTimeStep) into mfNonSpeedMatchedSpeed, and
// uses a3 (== second param == lfTargetSpeed) both as the GetSpeedMatchSpeed argument and as
// the accel-time multiplier. Bodied faithfully to that binding (do NOT swap to read nicer).
f32 AIAggression::CalcSpeedMatchSpeed(f32 lfTimeStep, f32 lfTargetSpeed)
{
    mfNonSpeedMatchedSpeed = lfTimeStep;

    const f32 lfDesiredSpeed = GetSpeedMatchSpeed(lfTargetSpeed);

    f32 lfMaxAccel;
    const ERouteFindingStyle leStyle = mpCar->meRouteFindingStyle;
    const bool lbAggressiveStyle = leStyle == E_ROUTE_FINDING_ROAD_RAGE ||
                                   leStyle == E_ROUTE_FINDING_MARKED_MAN;
    if (lbAggressiveStyle)
    {
        lfMaxAccel = 20.0f;
    }
    else
    {
        // ROUNDING_RULE rule 3 (L6 AIDRIVE, owner list 2026-09-27): `fmadds f0, f12 (car+0x1420, the
        // knob), f0 (flt_820C4238 15.0), f13 (flt_820C488C 5.0)` @0x8278B824 -- ONE rounding of
        // rate * 15 + 5. The PC spelling rounded the product first.
        lfMaxAccel = mpCar->GetAggressiveness()->GetAcclerationRateForSpeedMatch() * 15.0f + 5.0f;
    }

    const f32 lfMaxStep = lfMaxAccel * lfTargetSpeed;
    return StepTo(mpCar->GetSpeed(), lfDesiredSpeed, lfMaxStep);
}

// BrnAI::AIAggression::CanSlam @0x8277DFC8.
//
// Decides whether the AI is well enough lined up on its target to attempt a slam. Requires:
//   - the target leads us by a small along-track band (-3 < leadingSep < 2),
//   - our car has a valid proximity index (> 0),
//   - the across-track separation is under 30 units.
//
// X360: leadingSep = GetLeadingSeparation(mpCar, mpTargetCar) (computed first, its result held
// in fp1 across the early-outs); the proximity gate reads mpCar->miProximityIndex.
// The three float tests are the console's own polarity, so an unordered (NaN) separation
// refuses the slam: `ble` @0x8277E00C against flt_820C42DC (-3.0) and `bge` @0x8277E018 against
// flt_820C41F4 (2.0) exit, and only `blt` @0x8277E030 against flt_820C3FA8 (30.0) accepts.
bool AIAggression::CanSlam()
{
    // DWARF local lfLongitudinalSeparation (:2058) is the only one; ARTIST's single result path
    // (li 1 / li 0, clrlwi 0x8277E02C..0x8277E038) is the one && expression.
    f32 lfLongitudinalSeparation = GetLeadingSeparation(mpCar, mpTargetCar);

    return mpCar->miProximityIndex > 0
        && lfLongitudinalSeparation > KF_SLAM_LONGITUDINAL_OVERLAP_BEHIND
        && lfLongitudinalSeparation < KF_SLAM_LONGITUDINAL_OVERLAP_AHEAD
        && CalcSeparationAcrossToTarget() < KF_MAX_LATERAL_SLAM_DIST;
}

// BrnAI::AIAggression::CarIsTooSlow @0x82766948.
//
// True when the candidate car's speed is below the minimum required to be worth targeting.
bool AIAggression::CarIsTooSlow(const AICar* lpCar)
{
    CGS_ASSERT_AT(lpCar != 0,
        "lpCar",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/AI/BrnAIAggression.cpp", 1179 /* ARTIST 0x8276696C */);

    return lpCar->GetSpeed() < KF_AGGRESSION_MIN_TARGET_SPEED;
}

const f32 KF_ALLOWABLE_TIME_BETWEEN_CONTACTS = 0.25f;   // :365 rdata 0x820C42FC
const f32 KF_VEER_CONTACT_TIME               = 0.2f;    // :366 rdata 0x820C4300
const f32 KF_VEER_EXTREME_CONTACT_TIME       = 1.0f;    // :367 rdata 0x820C4304

// BrnAI::AIAggression::CheckForCarVeeringAwayFromPlayer @0x827709C0.
//
// Tracks how long this car has been continuously touching the player and, on contact,
// kicks it into a veer: a short touch (0.2s..1.0s) triggers a normal VEER, a long touch
// (>1.0s) an extreme veer. Each frame the recent-hit timer ages down; while it is
// positive the continuous-contact timer accumulates, and resets to zero once it lapses.
void AIAggression::CheckForCarVeeringAwayFromPlayer(f32 lfTimeStep)
{
    if ( mpCar->mbIsTouchingPlayer )
        mfRecentHitTimer = 0.25f;

    if ( mfRecentHitTimer > 0.0f )
    {
        const f32 lfRemaining = mfRecentHitTimer - lfTimeStep;
        mfRecentHitTimer = lfRemaining;
        if ( !(lfRemaining > 0.0f) )
            mfContinuousContactTimer = 0.0f;
        else
            mfContinuousContactTimer += lfTimeStep;
    }

    if ( mpCar->mbIsTouchingPlayer )
    {
        // `fcmpu contact, flt_82001C98 (1.0) ; ble` @0x82770A2C/0x82770A30 is TAKEN on an
        // unordered compare: a NaN contact time takes the short-touch arm, whose `blelr` @0x82770A50
        // then returns -- no veer at all, where `contact <= 1` sent it to VEER_EXTREME (FX-AINAN2).
        const f32 lfContact = mfContinuousContactTimer;
        if ( lfContact > 1.0f )
        {
            mfStateTime = 1.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_VEER_EXTREME;
        }
        else if ( lfContact > 0.2f )
        {
            mfStateTime = 1.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_VEER;
        }
    }
}

// BrnAI::AIAggression::DecideToAttack @0x82770C50.
//
// NOT in names.tsv and NOT in the per-function export set (0x82770C50..0x82770D84 sits between
// the exported UpdateAggressionStateClipOffBehind @0x82770B88 and
// UpdateAggressionStateHangAboutAhead @0x82770D88). The address comes from
// UpdateAggressionStateOutOfRange @0x827965E8's xrefs_from, which names it; the body below is
// decoded from the raw image bytes over that range.
//
// The attack die-roll: two hard rejects and one hard accept, then a random draw against this
// car's aggression level.
//   0x82770C68  lwz r10, 0x152C(mpCar) / cmpwi cr6, r10, 0 / bge -> miProximityIndex < 0
//               rejects. cmpwi is a SIGNED compare, so this is the signed index test.
//   0x82770C80  style == 6 (MARKED_MAN) and mpPlayerCar != NULL: bl AICar::GetSpeed
//               @0x82764D68 and accept when the player's speed is below flt_8300D974.
//   0x82770CB4  style == 1 (RACE) and mfDistanceToCheckpoint (0x14F0) < flt_820C417C (1000.0)
//               rejects.
//   0x82770CEC  the inlined mRandom ring draw at 0x8300D540 -- consume the current [1,2) slot
//               into f31, refill that slot from the OLD seed's high word, mulld the 64-bit LCG
//               by 0x5851F42D4C957F2D, advance the cursor and 7 -- then bl 0x82766A80
//               (Aggressiveness::GetAggressionLevel, this == mpCar+0x140C) and finally
//               fsubs f0, f31, flt_82001C98 (1.0) / fcmpu cr6, f1, f0 / bgt.
//               f31 - 1.0f is exactly what Random::RandomFloat() returns, so the draw is
//               spelt by name here instead of being re-inlined.
// The console runs the RNG draw BEFORE the GetAggressionLevel() call; kept in that order
// because the draw mutates the shared static mRandom.
bool AIAggression::DecideToAttack()
{
    ++gsiAttackCalls;   // [DIAG] NOT IN THE X360 BINARY -- BRN_MM_DIAG tally only

    if (mpCar->miProximityIndex < 0)
    {
        ++gsiAttackProxReject;   // [DIAG]
        return false;
    }

    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN && mpPlayerCar != NULL)
    {
        if (mpPlayerCar->GetSpeed() < KF_MARKED_MAN_ALWAYS_ATTACK_SPEED)
        {
            ++gsiAttackMarkedManYes;   // [DIAG]
            return true;
        }
    }

    if (mpCar->IsNearRaceFinish())                                   // inlined 0x82770CB4..0x82770CE8
    {
        ++gsiAttackRaceReject;   // [DIAG]
        return false;
    }

    const f32 lfRoll = mRandom.RandomFloat();
    const bool lbAttack = mpCar->GetAggressiveness()->GetAggressionLevel() > lfRoll;
    if (lbAttack) { ++gsiAttackRollYes; } else { ++gsiAttackRollNo; }   // [DIAG]
    return lbAttack;
}

// BrnAI::AIAggression::DetermineAttackSide @0x82771408.
//
// Which side of lpTargetCar the attacking car lpCar is on (DWARF DetermineAttackSide(mpCar,
// mpTargetCar)): +1.0 when dot(pos(lpTargetCar) - pos(lpCar), right(lpTargetCar)) > 0 -- lpCar
// sits on the target's -right side -- and -1.0 otherwise.
//
// X360 ASM: GetPosition(r4 = lpCar) -> v127 @0x82771430, GetPosition(r5 = lpTargetCar) -> v126
// @0x82771444, GetRight(lpTargetCar) -> v12 @0x8277147C; vsubfp128 v13,v126,v127 @0x82771480
// (vmx128 fields vD=13 vA=126 vB=127) is pos(lpTargetCar) - pos(lpCar), vmsum3fp128 @0x82771494
// the 3D dot, vcmpgtfp. against splat(flt_82001CC0 = 0.0) @0x82771498, then lfs flt_82001C98
// (+1.0) @0x827714B0 or flt_820037C8 (-1.0) @0x827714BC. A NaN dot compares false and returns
// -1.0, as the vcmpgtfp does.
f32 AIAggression::DetermineAttackSide(const AICar* lpCar, const AICar* lpTargetCar)
{
    const Vector3 lvSeparation = lpTargetCar->GetPosition() - lpCar->GetPosition();
    if (rw::math::vpu::Dot(lvSeparation, lpTargetCar->GetRight()) > 0.0f)
    {
        return 1.0f;
    }
    return -1.0f;
}

// ===== FindTarget =====
// BrnAI::AIAggression::FindTarget @0x82793C60.
//
// Validates a candidate target car and, if accepted, records it as mpTargetCar and caches the
// along-track separation. Rejects: null candidate; the candidate being our own car; a
// human-player car that is not actually driven by the player; anything out of speed-match
// range; and (unless we are in E_ROUTE_FINDING_ROAD_RAGE / E_ROUTE_FINDING_MARKED_MAN route-finding) a candidate that is too
// slow. Returns true when a target was set.
//
// X360: the speed-match gate is OutOfSpeedMatchRange(mpCar, lpCandidateTarget) -- the asm
// shows OutOfSpeedMatchRange(a1) with args dropped, but the callee tests its second car arg
// (a3) and sibling call sites pass (mpCar, carToTest); a NULL candidate would early-out as
// out-of-range, so the candidate MUST be threaded through.
bool AIAggression::FindTarget(const AICar* lpCandidateTarget)
{
    mpTargetCar = NULL;

    // Separate rejections: ARTIST emits the first `return false` inline (0x82793C8C) and every
    // later rejection branches back to it.
    if (lpCandidateTarget == NULL)
    {
        return false;
    }
    if (lpCandidateTarget == mpCar)
    {
        return false;
    }
    if (lpCandidateTarget->mbIsPlayer && !lpCandidateTarget->mbIsDrivenByPlayer)
    {
        return false;
    }
    if (OutOfSpeedMatchRange(mpCar, lpCandidateTarget))
    {
        return false;
    }

    const ERouteFindingStyle leStyle = mpCar->meRouteFindingStyle;
    const bool lbAggressiveStyle = (leStyle == E_ROUTE_FINDING_ROAD_RAGE ||
                                    leStyle == E_ROUTE_FINDING_MARKED_MAN);

    if (!lbAggressiveStyle && CarIsTooSlow(lpCandidateTarget))
    {
        return false;
    }

    mpTargetCar = lpCandidateTarget;
    mfTargetSeparationAlong = GetLeadingSeparation(mpCar, lpCandidateTarget);
    return true;
}

// BrnAI::AIAggression::GetAcrossSeparation @0x82771118.
//
// UNSIGNED lateral separation between two cars: the ground-plane (XZ) offset from lpThisCar to
// lpOtherCar, projected onto lpThisCar's normalised right axis, magnitude only.
//
// X360 ASM: asserts lpThisCar (BrnAIAggression.cpp:1742) and lpOtherCar (:1743) non-null and
// carries on regardless. v127 = GetPosition(lpThisCar), v0 = GetPosition(lpOtherCar);
// vsubfp128 v0, v0, v127 is other - this, stored to the stack quad whose Y lane is then
// explicitly written 0.0 (flatten to XZ). right = GetRight(lpThisCar), normalised in place by
// the standard vrsqrtefp + two Newton-Raphson steps (vmsum3fp128(right,right) = |right|^2,
// with vcfsx v11,v0,0 = 1.0f and vcfsx v10,v0,1 = 0.5f as the Newton constants), then
// vmsum3fp128 dots the flattened offset with the unit right axis.
// The tail is the part that matters: vspltisw v12, -1 followed by vslw v12, v12, v12 builds
// 0x80000000 in every lane and vandc v0, v0, v12 clears the sign bit -- i.e. fabs(). So this
// returns a MAGNITUDE, which is why AcrossSeparationTooBig's `> 20.0f` is a one-sided test.
// CalcSeparationAcrossToTarget @0x82771248 is the member sibling (mpCar -> mpTargetCar): also a
// magnitude, but it flattens the right axis first and returns FLT_MAX for a degenerate one; this
// function normalises the right axis unflattened (GetRight -> v13 -> vmsum3fp128 v13,v13 @0x827711E8).
f32 AIAggression::GetAcrossSeparation(const AICar* lpThisCar, const AICar* lpOtherCar)
{
    CGS_ASSERT_AT(lpThisCar != NULL, "lpThisCar != NULL", CGS_ARTIST_FILE, 1742);
    CGS_ASSERT_AT(lpOtherCar != NULL, "lpOtherCar != NULL", CGS_ARTIST_FILE, 1743);

    Vector3 lvAcross = lpOtherCar->GetPosition() - lpThisCar->GetPosition();
    lvAcross.mV.y = 0.0f;

    // DWARF: rw::math::vpu::Abs<VecFloat> on the Dot, then VecFloat::operator float.
    return rw::math::vpu::Abs(rw::math::vpu::Dot(lvAcross, rw::math::vpu::Normalize(lpThisCar->GetRight())));
}

// BrnAI::AIAggression::GetAheadness @0x82771020.
//
// Signed along-track "aheadness" of an arbitrary world position relative to lpPlayerCar: the
// ground-plane (XZ) offset from that car's position to lPosition, projected onto the car's
// normalised direction. Positive => lPosition is in front of the car.
//
// X360 ASM / CALLING CONVENTION: the Vector3 argument arrives in the VMX128 vector-argument
// register v1 (moved to v127 at entry) -- Hex-Rays' `(int a1, int a2)` drops it entirely, so
// only the asm gives the real arity. a2 (r4) is the AICar*, asserted non-null
// (BrnAIAggression.cpp:1715) with the console carrying on regardless.
// vsubfp128 v0, v127, v0 is lPosition - GetPosition(lpPlayerCar), stored to the stack quad
// whose Y lane is then written 0.0. dir = GetDirection(lpPlayerCar), normalised by the same
// vrsqrtefp + two Newton steps, and vmsum3fp128 dots the flattened offset against it.
// NOTE the asymmetry with GetLeadingSeparation @0x8277DEA0, which flattens BOTH vectors: here
// only the offset is flattened, the direction is normalised un-flattened.
f32 AIAggression::GetAheadness(const AICar* lpPlayerCar, Vector3 lPosition)
{
    CGS_ASSERT_AT(lpPlayerCar != NULL,
        "lpPlayerCar != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/AI/BrnAIAggression.cpp", 1715 /* ARTIST 0x82771050 */);


    Vector3 lvOffset = lPosition - lpPlayerCar->GetPosition();
    lvOffset.mV.y = 0.0f;

    return rw::math::vpu::Dot(lvOffset, rw::math::vpu::Normalize(lpPlayerCar->GetDirection()));
}

// BrnAI::AIAggression::GetLeadingSeparation @0x8277DEA0 (const).
//
// Signed along-track separation: how far lpOtherCar is AHEAD of lpThisCar, measured by
// projecting the ground-plane (XZ) separation onto lpThisCar's normalised ground-plane
// forward direction. Positive => other car is in front.
//
// X360 ASM: diff = pos(lpOtherCar) - pos(lpThisCar), passed through BrnMath::Flatten (drop Y,
// keep XZ); dir = Flatten(lpThisCar->GetUsefulDirection()); the vrsqrtefp + two Newton steps
// normalise the flattened dir; the trailing vmulfp/vspltw/vaddfp chain is a 2-lane dot of the
// flattened diff with the normalised flattened dir. De-SIMD'd to a clean XZ dot of the
// separation against the unit forward vector.
f32 AIAggression::GetLeadingSeparation(const AICar* lpThisCar, const AICar* lpOtherCar) const
{
    CGS_ASSERT_AT(lpThisCar != NULL, "lpThisCar != NULL", CGS_ARTIST_FILE, 1689);
    CGS_ASSERT_AT(lpOtherCar != NULL, "lpOtherCar != NULL", CGS_ARTIST_FILE, 1690);

    // Ground-plane (XZ) separation between the two cars.
    Vector3 lvSeparation = lpOtherCar->GetPosition() - lpThisCar->GetPosition();
    lvSeparation.mV.y = 0.0f;

    // Ground-plane forward direction of the reference car, normalised.
    Vector3 lvForward = lpThisCar->GetUsefulDirection();
    lvForward.mV.y = 0.0f;
    lvForward = rw::math::vpu::Normalize(lvForward);

    return rw::math::vpu::Dot(lvSeparation, lvForward);
}

// BrnAI::AIAggression::GetMaxOvertakeSpeed @0x82771618.
//
// The aggression-level-scaled maximum overtake speed: rw::math::vpu::Lerp between the
// min/max overtake tunables, one pair for a marked-man car, another for everything else
// (DWARF: three VecFloat(const float&) + Lerp per arm, then VecFloat::operator float; PS3
// 0x9C02B8 tests AICar::IsInMarkedMan first and calls GetAggressionLevel in each arm, as
// ARTIST does at 0x82771638/0x82771650).
f32 AIAggression::GetMaxOvertakeSpeed() const
{
    if (mpCar->IsInMarkedMan())
    {
        return vpu::Lerp(KF_MAX_MIN_MARKED_MAN_OVERTAKE_SPEED,
                         KF_MAX_MAX_MARKED_MAN_OVERTAKE_SPEED,
                         mpCar->GetAggressiveness()->GetAggressionLevel());
    }
    else
    {
        return vpu::Lerp(KF_MAX_MIN_OVERTAKE_SPEED,
                         KF_MAX_MAX_OVERTAKE_SPEED,
                         mpCar->GetAggressiveness()->GetAggressionLevel());
    }
}

// BrnAI::AIAggression::GetMinFallBackSpeed @0x82770A68.
//
// Returns the per-route-finding-style minimum speed the AI car is allowed to fall back
// to while speed-matching. The X360 build switches on mpCar->meRouteFindingStyle and
// returns one of four rodata-tuned floats (E_ROUTE_FINDING_PURSUIT / E_ROUTE_FINDING_ROAD_RAGE / E_ROUTE_FINDING_MARKED_MAN, else a
// default). The rodata values are not recoverable from the dossier -> KF_ constants.
f32 AIAggression::GetMinFallBackSpeed()
{
    // ARTIST tests PURSUIT, ROAD_RAGE, MARKED_MAN in turn, each returning on a match (0x82770A70..).
    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_PURSUIT)
    {
        return KF_MINIMUM_SLOW_FALL_BACK_SPEED_PURSUIT;
    }
    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_ROAD_RAGE)
    {
        return KF_MINIMUM_SLOW_FALL_BACK_SPEED_ROAD_RAGE;
    }
    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
    {
        return KF_MINIMUM_SLOW_FALL_BACK_SPEED_MARKED_MAN;
    }
    return KF_MINIMUM_SLOW_FALL_BACK_SPEED_RACE;
}

// ===== GetPositionNextToTarget =====
// BrnAI::AIAggression::GetPositionNextToTarget @0x827714E8.
//
// The world-space lineup point beside lpTargetCar: lpTargetCar's position moved lfAlignment
// metres along lpTargetCar's right axis, with the sign set by the side lpCar is on.
// DetermineAttackSide(lpCar, lpTargetCar) > 0 (lpCar on the target's -right side) negates the
// offset, so a positive alignment -- VEER +6, OVERTAKE_TO_SLAM +4, DROP_BACK_TO_SLAM +7.5 -- lines
// up on lpCar's own side of the target, and ATTACK_SLAM's -8 aims past the target on its far
// side, i.e. through it.
//
// X360 ASM: r3 = the sret slot, r4 = this, r5 = lpTargetCar, r6 = lpCar, f1 = lfAlignment
// (every caller loads r5 = lwz 0xC mpTargetCar, r6 = lwz 8 mpCar: 0x8277DDFC, 0x827939A8,
// 0x82793BBC, 0x82796974). `mr r3,r4 ; mr r4,r6` @0x82771508/0x8277150C leave r5 alone, so the
// call @0x82771514 is DetermineAttackSide(lpCar, lpTargetCar) -- the DWARF spells it
// DetermineAttackSide(mpCar, mpTargetCar). Hex-Rays prints DetermineAttackSide(a2, a4) with the
// r5 argument dropped; reading that as (lpTargetCar, lpCar) put every lineup point on the wrong
// side of the player (crash-parity audit 2026-09-22, G00-D1). ble @0x82771524 skips the
// fneg f31 @0x82771528. GetRight and GetPosition then read r30 = lpTargetCar (@0x82771534,
// @0x82771560) and vmaddcfp128 v127,v0,v127,v13 @0x82771578 forms pos + right * offset. The
// per-lane vcmpeqfp self-equality cascade is the inlined RwMath::IsValid NaN guard (folded into
// one assert here).
Vector3 AIAggression::GetPositionNextToTarget(const AICar* lpTargetCar, const AICar* lpCar, f32 lfAlignment)
{
    f32 lfSignedOffset = lfAlignment;
    if (DetermineAttackSide(lpCar, lpTargetCar) > 0.0f)
    {
        lfSignedOffset = -lfSignedOffset;
    }

    const Vector3 lvTargetPosition = lpTargetCar->GetPosition() + (lpTargetCar->GetRight() * lfSignedOffset);

    CGS_ASSERT_AT(rw::math::vpu::IsValid(lvTargetPosition), "RwMath::IsValid( lTargetPosition )", CGS_ARTIST_FILE, 2162);
    return lvTargetPosition;
}

// BrnAI::AIAggression::GetSeparation @0x82770F28.
//
// Returns the straight-line 3D distance between two cars: |pos(lpOtherCar) - pos(lpThisCar)|.
// X360 ASM: vsubfp128 of the two GetPosition() results, vmsum3fp128(diff,diff) = mag^2,
// then vrsqrtefp + two Newton-Raphson refinement steps build 1/mag and vmulfp recovers the
// magnitude (mag^2 * 1/mag); the vcmpeqfp/vsel pair selects 0 when mag^2 is exactly 0 to
// avoid the rsqrt(0) NaN. De-SIMD'd here to a single vpu::Magnitude (exact std::sqrt), which
// is the same value with the zero case handled implicitly.
f32 AIAggression::GetSeparation(const AICar* lpThisCar, const AICar* lpOtherCar)
{
    CGS_ASSERT_AT(lpThisCar != NULL,
        "lpThisCar != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/AI/BrnAIAggression.cpp", 1660 /* ARTIST 0x82770F5C */);

    CGS_ASSERT_AT(lpOtherCar != NULL,
        "lpOtherCar != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/AI/BrnAIAggression.cpp", 1661 /* ARTIST 0x82770F80 */);


    const Vector3 lvDelta = lpOtherCar->GetPosition() - lpThisCar->GetPosition();
    return rw::math::vpu::Magnitude(lvDelta);
}

// ===== GetSpeedMatchSpeed =====
// BrnAI::AIAggression::GetSpeedMatchSpeed @0x8277E058.
//
// Computes the AI car's desired speed for the current speed-match mode (meSpeedMatchType).
// Each mode produces a target speed, several StepTo()-toward a player/target-derived speed.
// The default (aggressive fall-back) branch shapes the along/ahead error through
// CurveToKeepLarge, scales it, then derives a fall-back speed clamped to
// [GetMinFallBackSpeed, (E_ROUTE_FINDING_MARKED_MAN only) GetMaxOvertakeSpeed]. lfTimeStep scales the
// StepTo step in the per-frame stepping modes. All VMX lerps de-SIMD'd to lo + (hi-lo)*t.
//
// NOTE: the ahead (error >= 0) span lerps the LEAD rodata pair (unk_820C42E4/E8); the
// behind (error < 0) span lerps the SEP pair (unk_820C42EC/F0) -- they are different quads.
//
// UNORDERED (NaN) POLARITY, re-read instruction by instruction (crash parity FX-NANPOL,
// 2026-09-24). After `fcmpu`, `bge` is bc 4,lt and `ble` is bc 4,gt: both are TAKEN on an
// unordered compare. `fsel d,a,b,c` is a >= 0 ? b : c, so `fsel d, K - r, r, K` is
// (r <= K) ? r : K and hands back K for a NaN r. Every float decision below is spelt so it
// answers a NaN exactly as the console does:
//   arm 2   bge 0x8277E1B0                 NaN lead         -> mFixedPassingSpeed
//   arm 4   fsel 0x8277E0EC (cap)          NaN speed        -> GetMaxOvertakeSpeed()
//   default bge 0x8277E264                 NaN error        -> the AHEAD span
//           fsel 0x8277E308 (cap)          NaN ratio        -> 1.0 ahead / -0.2 behind
//           bge 0x8277E314                 NaN curve        -> K_SPEED_MATCH_MAX_SPEED_UP
// The floors (fsel 0x8277E0E4 / 0x8277E2AC / 0x8277E2FC / 0x8277E3D0) keep a NaN, as `x < K ? K : x`
// does; bge 0x8277E380 / 0x8277E3DC and ble 0x8277E404 skip their assignments on NaN, as the
// strict compares below do; ble 0x8277E388 (offset <= 0 -> -1.0) is only reached with an ordered
// |offset| < 1. It is reachable: both PROX0 spans are a rodata 0.0, so a car
// whose speed-match proximity is 0 divides 0 by 0 when its error is 0 -- the console answers the
// full-ahead fall-back there, where the old spelling returned a NaN target speed.
f32 AIAggression::GetSpeedMatchSpeed(f32 lfTimeStep)
{
    switch (meSpeedMatchType)
    {
        case ESpeedMatch_OvertakeSlowly:    // 5
            return mFixedPassingSpeed;

        case ESpeedMatch_OvertakeFast:      // 4
            if (mpPlayerCar != NULL && mpCar->meCarState == E_AI_CAR_STATE_IN_RANGE)
            {
                const f32 lfMaxOvertake = GetMaxOvertakeSpeed();
                const f32 lfRaw = mpPlayerCar->GetSpeed() + KF_RELATIVE_FAST_OVERTAKING_SPEED;
                // fsel f0,f13(MIN - raw),f30(MIN),f0 @0x8277E0E4 floors (a NaN passes through);
                // fsel f1,f13(max - s),f0,f31(max) @0x8277E0EC caps (a NaN caps to the max).
                const f32 lfSpeed = (lfRaw < KF_MIN_OVERTAKE_SPEED) ? KF_MIN_OVERTAKE_SPEED : lfRaw;
                return (lfSpeed <= lfMaxOvertake) ? lfSpeed : lfMaxOvertake;
            }
            return KF_DROP_BACK_SPEED;

        case ESpeedMatch_SlowToClip:        // 3
            // Our lead in the PLAYER's frame: lwz r4,0x10 (mpPlayerCar, NULL -> flt_8300D754)
            // @0x8277E108, lwz r5,8 (mpCar) @0x8277E124, bl GetLeadingSeparation @0x8277E128,
            // blt against flt_82013FB4 (-15.0) @0x8277E138 -> the fallback. mpTargetCar is never
            // read here. (Crash-parity audit G00-D3: we measured the target's lead in OUR frame,
            // so we gave up 15 m AHEAD of the player instead of 15 m behind, and dereferenced a
            // NULL mpTargetCar when VEER_EXTREME set this mode with no target.)
            if (mpPlayerCar == NULL || GetLeadingSeparation(mpPlayerCar, mpCar) < -15.0f)
                return KF_SLOW_CLIP_SPEED;

            return StepTo(mpCar->GetSpeed(), mpPlayerCar->GetSpeed() - KF_RELATIVE_CLIP_AWAY_SPEED,
                          lfTimeStep * KF_SLOW_MOVE_TOWARDS_MATCHING);

        case ESpeedMatch_Slower:            // 2
        {
            if (mpPlayerCar == NULL || mpCar->meCarState != E_AI_CAR_STATE_IN_RANGE)
                return KF_DROP_BACK_SPEED;

            // Our lead in the PLAYER's frame again: lwz r4,0x10 @0x8277E180, lwz r5,8 @0x8277E18C,
            // bl GetLeadingSeparation @0x8277E1A0, bge against 0.0 @0x8277E1B0 -> lfs 0x48
            // (mFixedPassingSpeed), else flt_8300D784. Still ahead of the player we ease to the
            // passing speed; only once behind do we drop to 40 mph (crash-parity audit G00-D4:
            // the (mpCar, mpTargetCar) reading chose the opposite branch for the whole FALL_PAST).
            // bge is bc 4,lt -- taken on >= AND on unordered -- so a NaN lead keeps the passing
            // speed: only an ORDERED lead < 0 drops to 40 mph (FX-NANPOL 2026-09-24; `lead >= 0`
            // sent a NaN lead to 40 mph).
            f32 lfTarget;
            if (!(GetLeadingSeparation(mpPlayerCar, mpCar) < 0.0f))
                lfTarget = mFixedPassingSpeed;
            else
                lfTarget = KF_DROP_BACK_RAPIDLY;

            return StepTo(mpCar->GetSpeed(), lfTarget, lfTimeStep * KF_FAST_MOVE_TOWARDS_MATCHING);
        }

        default:
            // ESpeedMatch_Disabled (0) / Enabled (1) / Count (6): the aggressive fall-back path.
            if (meSpeedMatchType != ESpeedMatch_Disabled && mpTargetCar != NULL)
            {
                CGS_ASSERT_AT(mpCar != NULL, "mpCar != NULL", CGS_ARTIST_FILE, 2342);

                const f32 lfProximity = mpCar->GetAggressiveness()->GetProximityToSpeedMatch();
                const f32 lfError = mfRelativePositionAhead + mfTargetSeparationAlong;

                // Clamp the normalised error into [0.2, 1.0] (ahead) or [-1.0, -0.2] (behind),
                // normalising by a proximity-lerped span, then shape it through CurveToKeepLarge.
                // Ahead uses the LEAD quad; behind uses the SEP quad (distinct rodata pairs).
                // fcmpu f0,f29(0.0) ; bge @0x8277E264 -> the ahead span, which an unordered error
                // takes too. Each span floors with one fsel that keeps a NaN (0x8277E2FC ahead,
                // 0x8277E2AC behind) and both share the capping fsel @0x8277E308 --
                // `fsel f1, f12(K - r), f0(r), f13(K)` with K = flt_82001C98 (1.0) ahead and
                // flt_82020A84 (-0.2) behind -- which turns a NaN ratio into K.
                f32 lfClamped;
                if (!(lfError < 0.0f))
                {
                    f32 lfRatio = lfError / GetSpeedMatchStartDistanceBehind();
                    if (lfRatio < 0.2f) lfRatio = 0.2f;
                    lfClamped = (lfRatio <= 1.0f) ? lfRatio : 1.0f;
                }
                else
                {
                    f32 lfRatio = lfError / GetSpeedMatchStartDistanceAhead();
                    if (lfRatio < -1.0f) lfRatio = -1.0f;
                    lfClamped = (lfRatio <= -0.2f) ? lfRatio : -0.2f;
                }

                const f32 lfCurve = CurveToKeepLarge(lfClamped);

                // fcmpu f1,f29(0.0) ; bge @0x8277E314 -> flt_8300D830: an unordered curve takes the
                // positive magnitude.
                f32 lfMagnitude;
                if (!(lfCurve < 0.0f))
                {
                    lfMagnitude = K_SPEED_MATCH_MAX_SPEED_UP;
                }
                else
                {
                    const f32 lfRelSpeed = mpCar->GetAggressiveness()->GetRelativeSpeedForMatch();
                    lfMagnitude = K_SPEED_MATCH_MAX_SLOW_DOWN_EASY +
                                  (K_SPEED_MATCH_MAX_SLOW_DOWN_HARD - K_SPEED_MATCH_MAX_SLOW_DOWN_EASY) * lfRelSpeed;
                }

                f32 lfOffset = lfMagnitude * lfCurve;
                if ((lfOffset < 0.0f ? -lfOffset : lfOffset) < K_SPEED_MATCH_MIN_RELATIVE)
                    lfOffset = (lfOffset <= 0.0f) ? -K_SPEED_MATCH_MIN_RELATIVE : K_SPEED_MATCH_MIN_RELATIVE;

                const f32 lfBase = (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
                                       ? KF_MIN_AGGRESSIVE_SPEED_IN_MARKED_MAN
                                       : KF_MIN_AGGRESSIVE_SPEED;

                const f32 lfRaw = mpTargetCar->GetSpeed() + lfOffset;
                f32 lfFallBackSpeed = (lfRaw < lfBase) ? lfBase : lfRaw;

                const f32 lfMinFallBack = GetMinFallBackSpeed();
                if (lfFallBackSpeed < lfMinFallBack)
                    lfFallBackSpeed = lfMinFallBack;

                if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
                {
                    const f32 lfMaxOvertake = GetMaxOvertakeSpeed();
                    if (lfFallBackSpeed > lfMaxOvertake)
                        return lfMaxOvertake;
                }
                return lfFallBackSpeed;
            }
            return mfNonSpeedMatchedSpeed;
    }
}

// BrnAI::AIAggression::NotSuitableForAggression @0x827668E8.
//
// True when this car must not behave aggressively: it is in a non-default car-state, it
// is the (human) player, or it is sitting on the start line.
bool AIAggression::NotSuitableForAggression()
{
    if (mpCar->GetState() != E_AI_CAR_STATE_IN_RANGE)
        return true;
    if (mpCar->IsPlayerCar())
        return true;

    return mpCar->IsOnStartLine() != 0;  // ARTIST normalizes the return at 0x82766928..0x82766934.
}

// BrnAI::AIAggression::GetSpeedMatchStartDistanceAhead / Behind (DWARF BrnAIAggression.cpp:1536 /
// :1553, local lfSpeedMatchInterp :1538/:1555). ARTIST inlines both everywhere (no copy); the
// PS3 bodies 0x9BA844/0x9BA8A0 are rw::math::vpu::Lerp over the proximity-to-speed-match knob.
f32 AIAggression::GetSpeedMatchStartDistanceAhead()
{
    f32 lfSpeedMatchInterp = mpCar->GetAggressiveness()->GetProximityToSpeedMatch();
    return vpu::Lerp(KF_SPEEDMATCH_AHEAD_OF_PLAYER_NEAR, KF_SPEEDMATCH_AHEAD_OF_PLAYER_FAR, lfSpeedMatchInterp);
}

f32 AIAggression::GetSpeedMatchStartDistanceBehind()
{
    f32 lfSpeedMatchInterp = mpCar->GetAggressiveness()->GetProximityToSpeedMatch();
    return vpu::Lerp(KF_SPEEDMATCH_BEHIND_PLAYER_DIFFICULT, KF_SPEEDMATCH_BEHIND_PLAYER_EASY, lfSpeedMatchInterp);
}

// BrnAI::AIAggression::OutOfSpeedMatchRange @0x8278B680.
//
// True when the target is too far from the AI car to be worth speed-matching: its separation
// beyond the behind distance, or its leading separation outside [-behind, ahead]. DWARF locals
// lfSeparation (:1582, a plain float), lfSeparationAhead (:1592), lfSeparationBehind (:1593).
// ARTIST measures from mpCar (lwz r4, 8(this) before both separation calls); lpCar is unused.
bool AIAggression::OutOfSpeedMatchRange(const AICar* lpCar, const AICar* lpTargetCar)
{
    (void)lpCar;

    if (lpTargetCar == NULL)
    {
        return true;
    }

    float lfSeparation = GetSeparation(mpCar, lpTargetCar);
    if (lfSeparation > GetSpeedMatchStartDistanceAhead())
    {
        return true;
    }

    lfSeparation = GetLeadingSeparation(mpCar, lpTargetCar);
    f32 lfSeparationAhead  = GetSpeedMatchStartDistanceAhead();
    f32 lfSeparationBehind = GetSpeedMatchStartDistanceBehind();
    if (lfSeparation < -lfSeparationAhead || lfSeparation > lfSeparationBehind)
    {
        return true;
    }
    return false;
}

// BrnAI::AIAggression::SetSlowFallbackSpeed @0x82770AB8.
//
// Sets mFixedPassingSpeed for a slow fall-back behind the player: the player's speed minus
// the DWARF local lfPassingSpeed (:650), rw::math::vpu::Lerp(easy, hard, relative speed for
// match) through the implicit VecFloat(const float&) conversions, floored at
// GetMinFallBackSpeed() (called twice, 0x82770B40/0x82770B4C). Otherwise the drop-back speed
// (ARTIST lays that arm out last, 0x82770B68).
void AIAggression::SetSlowFallbackSpeed()
{
    if (mpPlayerCar != NULL && mpCar->meCarState == E_AI_CAR_STATE_IN_RANGE)
    {
        const f32 lfPassingSpeed = vpu::Lerp(KF_EASY_RELATIVE_PASSING_SPEED,
                                             KF_HARD_RELATIVE_PASSING_SPEED,
                                             mpCar->GetAggressiveness()->GetRelativeSpeedForMatch());
        mFixedPassingSpeed = mpPlayerCar->GetSpeed() - lfPassingSpeed;
        if (mFixedPassingSpeed < GetMinFallBackSpeed())
        {
            mFixedPassingSpeed = GetMinFallBackSpeed();
        }
    }
    else
    {
        mFixedPassingSpeed = KF_DROP_BACK_SPEED;
    }
}

// BrnAI::AIAggression::SetSlowOvertakingSpeed @0x8277DB38.
//
// Sets mFixedPassingSpeed for a slow overtake: the player's speed plus a small bias,
// floored at a minimum overtake speed and ceilinged at GetMaxOvertakeSpeed(), then further
// capped so it never exceeds the cached non-speed-matched speed (plus a bias). Falls back
// to the no-passing speed when there is no player car or the AI car is out of range. The
// two fsel ops are the floor/ceiling clamps. Bias/floor constants are rodata -> KF_.
void AIAggression::SetSlowOvertakingSpeed()
{
    // ARTIST 0x8277DB38: the in-range test leads to the clamp, the other arm stores the drop-back
    // speed (0x8277DBC8). The clamp is rwmath fpu::Clamp(value, min, max) = Min(max, Max(min,
    // value)): `fsel f0, min - v, min, v` then `fsel f0, max - s, s, max` (0x8277DBA4..B0), with its
    // arguments evaluated right to left (GetMaxOvertakeSpeed first, then the min load, then the
    // player's speed). The cap compare reuses the stored value (ble over the cap store).
    if (mpPlayerCar != NULL && mpCar->meCarState == E_AI_CAR_STATE_IN_RANGE)
    {
        mFixedPassingSpeed = rw::math::fpu::Clamp(mpPlayerCar->GetSpeed() + KF_RELATIVE_SLOW_OVERTAKING_SPEED,
                                                  KF_MIN_OVERTAKE_SPEED, GetMaxOvertakeSpeed());
        if (mFixedPassingSpeed > mfNonSpeedMatchedSpeed + KF_EXCESS_SPEED_ALLOWED_FOR_SLOW_OVERTAKE)
        {
            mFixedPassingSpeed = mfNonSpeedMatchedSpeed + KF_EXCESS_SPEED_ALLOWED_FOR_SLOW_OVERTAKE;
        }
    }
    else
    {
        mFixedPassingSpeed = KF_DROP_BACK_SPEED;
    }
}

// ===== StopAttacking =====
// BrnAI::AIAggression::StopAttacking @0x82793D48.
//
// Disengages from an attack. With STEERAWAY it simply veers off; otherwise it computes a
// post-attack wait time (min..max lerped by this car's aggression level), and -- for
// ATTACKAGAIN with a very short wait and a non-crashing target -- re-arms an immediate
// overtake-to-slam instead. Either way it clears the slam bookkeeping and re-seeds the
// leading separation while a target is held.
void AIAggression::StopAttacking(EStopAttack leStopAttack)
{
    if ( leStopAttack != E_AGGRESSION_STEERAWAY )
    {
        const f32 lfAggressionLevel = mpCar->GetAggressiveness()->GetAggressionLevel();
        const f32 lfWaitTime = KF_MIN_POST_ATTACK_WAIT_TIME
            + lfAggressionLevel * (KF_MAX_POST_ATTACK_WAIT_TIME - KF_MIN_POST_ATTACK_WAIT_TIME);

        // `fcmpu wait, 0.0 ; bge` @0x82793DEC/0x82793DF0 skips the assert on an unordered compare.
        CGS_ASSERT_AT(!(lfWaitTime < 0.0f), "lfWaitTime >= 0.0f", CGS_ARTIST_FILE, 1971);

        if ( leStopAttack == E_AGGRESSION_ATTACKAGAIN && lfWaitTime < 0.1f )
        {
            if ( mpTargetCar != 0 && !mpTargetCar->mbIsCrashing )
            {
                SetSlowOvertakingSpeed();
                mfStateTime = KF_QUICK_PRE_SLAM_STATE_TIME;
                meAggressionState = E_AI_AGGRESSION_STATE_OVERTAKE_TO_SLAM;
                return;
            }
        }

        meAggressionState = E_AI_AGGRESSION_STATE_WAIT;
        mfStateTime = (lfWaitTime < 0.0f) ? -1.0f : lfWaitTime;
        mbTargetPosValid = false;
        mpTargetCar = 0;
    }
    else
    {
        mfStateTime = KF_POST_ATTACK_VEER_TIME;
        meAggressionState = E_AI_AGGRESSION_STATE_VEER;
    }

    mfLastSpeed = -1.0f;
    mfLastSpeedTarget = -1.0f;
    mpPrevSpeedMatchTarget = 0;
    meSpeedMatchType = ESpeedMatch_Disabled;
    if ( mpTargetCar != 0 )
        mfTargetSeparationAlong = GetLeadingSeparation(mpCar, mpTargetCar);
}

// ===== Update =====
// BrnAI::AIAggression::Update @0x82799A98.
//
// Per-frame driver for the rival-aggression state machine. Skips entirely if our own
// car is the (human) player. Otherwise: lets the veer-away check run, latches the player
// car, bails if not suitable for aggression, ages the state timer, then -- if our car is
// crashing -- snaps into the VEER state; else, when racing within 1000 units of the
// checkpoint it resets to OUT_OF_RANGE, and finally dispatches to the current state's
// per-state update handler.
void AIAggression::Update(f32 lfTimeStep, const AICar* lpPlayerCar)
{
    if ( mpCar->mbIsPlayer )
        return;

    // ---- [DIAG] NOT IN THE X360 BINARY -- BRN_MM_DIAG, one line per AI car per second -------
    // ---- end [DIAG] -------------------------------------------------------------------------

    CheckForCarVeeringAwayFromPlayer(lfTimeStep);
    mpPlayerCar = lpPlayerCar;

    if ( NotSuitableForAggression() )
        return;

    if ( mfStateTime >= 0.0f )
        mfStateTime -= lfTimeStep;

    const bool lbHaveTarget = (mpTargetCar != 0);

    if ( mpCar->mbIsCrashing )
    {
        // Our car is crashing -- veer out of the way and forget any slam plan.
        mfStateTime = 1.5f;
        mpPrevSpeedMatchTarget = 0;
        meAggressionState = E_AI_AGGRESSION_STATE_VEER;
        meSpeedMatchType = ESpeedMatch_Disabled;
        mfLastSpeed = -1.0f;
        mfLastSpeedTarget = -1.0f;
        if ( lbHaveTarget )
            mfTargetSeparationAlong = GetLeadingSeparation(mpCar, mpTargetCar);
        return;
    }

    if ( lbHaveTarget )
        mfTargetSeparationAlong = GetLeadingSeparation(mpCar, mpTargetCar);

    // While racing and close to a checkpoint, drop straight back to OUT_OF_RANGE.
    EAIAggressionState leState = meAggressionState;
    if ( mpCar->IsNearRaceFinish() )                                 // inlined 0x82799B74..0x82799BA4
    {
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
        mfStateTime = -1.0f;
        leState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
    }

    switch ( leState )
    {
        case E_AI_AGGRESSION_STATE_OUT_OF_RANGE:
            UpdateAggressionStateOutOfRange(mpPlayerCar);
            break;
        case E_AI_AGGRESSION_STATE_OVERTAKE_TO_SLAM:
            UpdateAggressionStateOvertakeToSlam(mpPlayerCar, lfTimeStep);
            break;
        case E_AI_AGGRESSION_STATE_DROP_BACK_TO_SLAM:
            UpdateAggressionStateDropBackToSlam(mpPlayerCar, lfTimeStep);
            break;
        case E_AI_AGGRESSION_STATE_ATTACK_SLAM:
            UpdateAggressionStateAttackSlam();
            break;
        case E_AI_AGGRESSION_STATE_WAIT:
            UpdateAggressionStateWait();
            break;
        case E_AI_AGGRESSION_STATE_VEER:
            UpdateAggressionStateVeer();
            break;
        case E_AI_AGGRESSION_STATE_PASSIVE:
            UpdateAggressionPassive(mpPlayerCar);
            break;
        case E_AI_AGGRESSION_STATE_FALL_PAST:
            UpdateAggressionStateFallPast(mpPlayerCar);
            break;
        case E_AI_AGGRESSION_STATE_BE_FODDER:
            UpdateAggressionStateBeFodder();
            break;
        case E_AI_AGGRESSION_STATE_CLIP_OFF_BEHIND:
            UpdateAggressionStateClipOffBehind();
            break;
        case E_AI_AGGRESSION_STATE_OVERTAKE_FAST:
            UpdateAggressionStateOvertakeFast();
            break;
        case E_AI_AGGRESSION_STATE_OVERTAKE_SLOWLY:
            UpdateAggressionStateComeSlowFromBehind();
            break;
        case E_AI_AGGRESSION_STATE_SPURT_FORWARD:
            UpdateAggressionStateSpurtForward();
            break;
        case E_AI_AGGRESSION_STATE_VEER_EXTREME:
            UpdateAggressionStateVeerExtreme();
            break;
        case E_AI_AGGRESSION_STATE_HANG_AROUND_AHEAD:
            UpdateAggressionStateHangAboutAhead(mpPlayerCar);
            break;
        default:
            CGS_FAIL_AT("Unknown aggression state", CGS_ARTIST_FILE, 556);
            break;
    }
}

// ===== StateHasTimedOut =====
// DWARF BrnAIAggression.h:195 `bool StateHasTimedOut()`, home BrnAIAggression.cpp (decfigs_func_files;
// PS3 out-of-line body 0x9B52C8: false when mfStateTime == -1.0f, else `<= 0.0f`). ARTIST has no
// copy: every handler inlines it, and the inlined shape is the early `return false` (VeerExtreme
// 0x82770ED8: `bne` over `li r11,0 ; b`) followed by the bool of `<= 0.0f` (`li 1 ; ble ; li 0 ;
// clrlwi`) and the caller's own clrlwi/cmplwi. `ble` is taken on an unordered compare, so on the
// console a NaN state time has timed out (FX-AINAN2): Passive, BeFodder, ClipOffBehind,
// ComeSlowFromBehind, DropBackToSlam, FallPast, OvertakeFast, OvertakeToSlam, SpurtForward, Veer,
// VeerExtreme, Wait and AttackSlam (negated) all call it.
bool BrnAI::AIAggression::StateHasTimedOut()
{
    if (mfStateTime == -1.0f)
    {
        return false;
    }
    return mfStateTime <= 0.0f;
}

// ===== SetSpeedMatch =====
// DWARF BrnAIAggression.h:187, home BrnAIAggression.cpp; PS3 out-of-line body 0x9B531C (assert
// "leType < ESpeedMatch_Count" at the unity .cpp's line 1447, then the store to +0x58). ARTIST
// inlines it everywhere with a constant type, so the assert folds away.
void BrnAI::AIAggression::SetSpeedMatch(ESpeedMatch leType)
{
    CGS_ASSERT_AT(leType < ESpeedMatch_Count, "leType < ESpeedMatch_Count", CGS_ARTIST_FILE, 1447);
    meSpeedMatchType = leType;
}

// ===== UpdateAggressionPassive =====
// BrnAI::AIAggression::UpdateAggressionPassive @0x82793830.
//
// PASSIVE state handler. Clears speed-matching and target-pos validity. If the dispatched car
// (DWARF lpTargetCar; Update passes its lpPlayerCar, `mr r4,r30` @0x82799C8C) is usable -- not
// our own car, and not a player car the player is not driving -- then once this state has
// timed out or that car has left the speed-match window, it resets the machine back to
// OUT_OF_RANGE.
//
// X360: `mr r5,r4` @0x82793850 parks the ARGUMENT in r5, lwz r4,8 @0x82793864 loads mpCar, and
// nothing writes r5 again before bl OutOfSpeedMatchRange @0x827938D0 -- so the range test is
// OutOfSpeedMatchRange(mpCar, lpTargetCar), never the member mpTargetCar. PS3 0xA04F2C agrees.
// Road Rage enters PASSIVE for 6 s from OUT_OF_RANGE's miProximityIndex < 0 arm without running
// FindTarget, so mpTargetCar is often NULL here; reading it made OutOfSpeedMatchRange(.., NULL)
// return true and the rival flipped PASSIVE -> OUT_OF_RANGE every other frame (crash-parity
// audit G00-C5).
void BrnAI::AIAggression::UpdateAggressionPassive(const AICar* lpTargetCar)
{
    meSpeedMatchType = ESpeedMatch_Disabled;   // stw r30(0),0x58 @0x82793858
    mbTargetPosValid = false;                   // stb r30,0x44 @0x8279385C

    if (lpTargetCar != 0 &&
        lpTargetCar != mpCar &&
        (!lpTargetCar->mbIsPlayer || lpTargetCar->mbIsDrivenByPlayer))
    {
        if (StateHasTimedOut() || OutOfSpeedMatchRange(mpCar, lpTargetCar))
        {
            mfStateTime       = -1.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
        }
    }
}

// BrnAI::AIAggression::UpdateAggressionStateAttackSlam @0x82793AE8.
//
// ATTACK_SLAM state handler. With a valid target it drives the slam: keeps speed-matching
// enabled with a -3 lead bias; on timeout reverts to OUT_OF_RANGE. While still in time, if
// the player is leading by enough (leading separation >= -3) it steers to a point past the
// target (mTargetPos via GetPositionNextToTarget, -8 offset). If speed-matching has dropped
// out of range it bails to OUT_OF_RANGE; if the across-separation is still too big it slows
// to overtaking speed and reverts to OVERTAKE_TO_SLAM.
void BrnAI::AIAggression::UpdateAggressionStateAttackSlam()
{
    if (mpTargetCar == 0)
    {
        mfStateTime       = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
        return;
    }

    mfRelativePositionAhead = KF_SHIFT_TO_SLAM_BACK_OF_CAR;
    meSpeedMatchType        = ESpeedMatch_Enabled;

    if (!StateHasTimedOut())
    {
        // `fcmpu lead, flt_820C42DC (-3.0) ; blt -> 0x82793C38` @0x82793BB0/0x82793BB4: a NaN lead
        // falls through to the lineup arm (FX-AINAN2; `lead >= -3` sent it to OVERTAKE_TO_SLAM).
        if (!(GetLeadingSeparation(mpPlayerCar, mpCar) < KF_ATTACKING_AI_FALLEN_BEHIND))
        {
            mTargetPos       = GetPositionNextToTarget(mpTargetCar, mpCar, -KF_SLAM_THROUGH_DISTANCE);
            mbTargetPosValid = true;

            if (OutOfSpeedMatchRange(mpCar, mpTargetCar))
            {
                mfStateTime       = -1.0f;
                meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
                return;
            }

            if (!AcrossSeparationTooBig(mpCar, mpTargetCar))
                return;
        }

        SetSlowOvertakingSpeed();
        meAggressionState = E_AI_AGGRESSION_STATE_OVERTAKE_TO_SLAM;
        mfStateTime       = KF_QUICK_PRE_SLAM_STATE_TIME;
    }
    else
    {
        mfStateTime       = 1.5f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
    }
}

// BrnAI::AIAggression::UpdateAggressionStateBeFodder @0x8277DBF0.
//
// BE_FODDER handler: the AI offers itself as a takedown target. On state-timeout it
// either (E_ROUTE_FINDING_PURSUIT target) sets the slow-overtaking speed and transitions to
// OVERTAKE_SLOWLY (state 11, 8s), or otherwise drops to CLIP_OFF_BEHIND (state 9, 3s).
// Each frame it forces speed-match Enabled, a +2.0 relative-position-ahead bias, and drops
// the slam lineup point (mbTargetPosValid) -- console store order +0x5C, +0x58, +0x44.
const f32 KF_TIME_TO_STAY_CLIPPING_OFF = 3.0f;   // :802 rdata 0x820C4308

void BrnAI::AIAggression::UpdateAggressionStateBeFodder()
{
    if (StateHasTimedOut())
    {
        if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_PURSUIT)   // ==3
        {
            SetSlowOvertakingSpeed();
            mfStateTime = KF_SLOW_OVERTAKE_DURATION;
            meAggressionState = E_AI_AGGRESSION_STATE_OVERTAKE_SLOWLY;   // 11
        }
        else
        {
            mfStateTime = KF_TIME_TO_STAY_CLIPPING_OFF;
            meAggressionState = E_AI_AGGRESSION_STATE_CLIP_OFF_BEHIND;   // 9
        }
    }

    mfRelativePositionAhead = KF_FODDER_POSITION;   // +0x5C (stfs @0x8277DC90)
    meSpeedMatchType = ESpeedMatch_Enabled;  // +0x58 = 1 (stw @0x8277DC94)
    mbTargetPosValid = false;                // +0x44 (li r11,0 @0x8277DC98; stb r11,0x44 @0x8277DC9C)
}

// BrnAI::AIAggression::UpdateAggressionStateClipOffBehind @0x82770B88.
//
// CLIP_OFF_BEHIND handler: shadow-clip the target from behind. With no valid target,
// or once the state times out, or if the target slows below KF_MINIMUM_SLOW_CLIP, it
// resets to OUT_OF_RANGE. With a target it holds speed-match mode SlowToClip and drops the
// slam lineup point (mbTargetPosValid); the no-target arm stores neither.
void BrnAI::AIAggression::UpdateAggressionStateClipOffBehind()
{
    if (StateHasTimedOut())
    {
        mfStateTime = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
    }

    // The no-target arm comes first (ARTIST `bne` over it at 0x82770BFC).
    if (mpTargetCar == NULL)
    {
        mfStateTime = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
    }
    else
    {
        if (mpTargetCar->GetSpeed() < KF_MINIMUM_SLOW_CLIP)
        {
            mfStateTime = -1.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
        }
        mbTargetPosValid = false;                    // +0x44 (li r30,0 @0x82770BA8; stb r30,0x44 @0x82770C2C)
        meSpeedMatchType = ESpeedMatch_SlowToClip;   // +0x58 = 3 (stw @0x82770C30)
    }
}

// BrnAI::AIAggression::UpdateAggressionStateComeSlowFromBehind @0x8278B550.
//
// NOT in names.tsv and NOT in the per-function export set (0x8278B550..0x8278B678 sits between
// the exported UpdateAggressionStateOvertakeFast @0x8278B440 and OutOfSpeedMatchRange
// @0x8278B680); the address comes from Update @0x82799A98's xrefs_from (jump-table case 11)
// and the body is decoded from the raw image bytes over that range.
//
// OVERTAKE_SLOWLY handler (state 11): sit behind the player at the slow passing speed. Every
// frame it forces speed-match OvertakeSlowly (stw 5, 0x58) and drops target-pos validity
// (stb 0, 0x44). With no player car it resets to OUT_OF_RANGE. Then it measures the leading
// separation of OUR car relative to the PLAYER -- lwz r4, 0x10 (mpPlayerCar) and lwz r5, 8
// (mpCar) before bl 0x8277DEA0, i.e. GetLeadingSeparation(mpPlayerCar, mpCar), so positive
// means we are ahead of the player. In PURSUIT (style 3), once we have dropped more than 5 m
// behind (< flt_820C42A8 == -5.0) the slow pass is abandoned for OVERTAKE_FAST. Finally, if we
// are more than 12 m ahead (> flt_82013FB0 == 12.0) or the state has timed out, it resets to
// OUT_OF_RANGE. The timeout test re-READS mfStateTime (lfs f0, 0x14(r31) @0x8278B618) after
// the PURSUIT branch may have stored -1.0 into it, so it is deliberately not cached at the top
// of the body the way UpdateAggressionStateOvertakeFast's is.
void BrnAI::AIAggression::UpdateAggressionStateComeSlowFromBehind()
{
    const AICar* const lpPlayerCar = mpPlayerCar;

    meSpeedMatchType = ESpeedMatch_OvertakeSlowly;   // +0x58 = 5
    mbTargetPosValid = false;                        // +0x44

    if (lpPlayerCar == NULL)
    {
        mfStateTime       = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
        return;
    }

    const f32 lfLeadingSeparation = GetLeadingSeparation(lpPlayerCar, mpCar);

    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_PURSUIT && lfLeadingSeparation < KF_FALLEN_BEHIND_DURING_SLOW_OVERTAKE)
    {
        mfStateTime       = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OVERTAKE_FAST;   // 10

    }

    if (lfLeadingSeparation > KF_SLOW_OVERTAKE_M_AHEAD || StateHasTimedOut())
    {
        mfStateTime       = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
    }
}

// ===== UpdateAggressionStateDropBackToSlam =====
// BrnAI::AIAggression::UpdateAggressionStateDropBackToSlam @0x82796880.
//
// DROP_BACK_TO_SLAM state handler. With a valid target it: bails to WAIT if speed-matching
// dropped out of range; on state-timeout disengages (StopAttacking ATTACKAGAIN); if the
// target itself is now too slow it waits; otherwise it lines up just behind the target
// (mTargetPos via GetPositionNextToTarget, +7.5 offset) and, if a slam is on, escalates to
// ATTACK_SLAM. In E_ROUTE_FINDING_MARKED_MAN, if the target has out-run this car's decent speed it spurts
// forward to catch up.
void BrnAI::AIAggression::UpdateAggressionStateDropBackToSlam(const AICar* /*lpPlayerCar*/, f32 /*lfTimeStep*/)
{
    if (mpTargetCar == 0)
    {
        mfStateTime       = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
        return;
    }

    meSpeedMatchType        = ESpeedMatch_Enabled;
    mfRelativePositionAhead = KF_SHIFT_TO_SLAM_BACK_OF_CAR;

    if (OutOfSpeedMatchRange(mpCar, mpTargetCar))
    {
        mfStateTime       = 1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_WAIT;
        return;
    }

    if (StateHasTimedOut())
    {
        StopAttacking(E_AGGRESSION_ATTACKAGAIN);
        return;
    }

    if (CarIsTooSlow(mpTargetCar))
    {
        mfStateTime       = 1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_WAIT;
        return;
    }

    mTargetPos       = GetPositionNextToTarget(mpTargetCar, mpCar, KF_PRE_SLAM_ACROSS_DISTANCE);
    mbTargetPosValid = true;

    if (CanSlam())
    {
        mfStateTime       = KF_SLAM_TIME;
        meAggressionState = E_AI_AGGRESSION_STATE_ATTACK_SLAM;
    }

    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
    {
        const f32 lfTargetSpeed = mpTargetCar->GetSpeed();
        const f32 lfDecentSpeed = mpCar->GetDecentSpeed();
        if (lfTargetSpeed < lfDecentSpeed)
        {
            mfStateTime       = 10.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_SPURT_FORWARD;
        }
    }
}

// BrnAI::AIAggression::UpdateAggressionStateFallPast @0x82793568.
//
// FALL_PAST handler: the AI deliberately drops behind the player. Forces speed-match
// mode 2 (Slower), drops the slam lineup point (mbTargetPosValid), and -- for a
// E_ROUTE_FINDING_MARKED_MAN target going slower
// than its decent speed -- diverts to SPURT_FORWARD (state 12). Bails to OUT_OF_RANGE
// when the speed-match window is exceeded. On state-timeout it either re-rolls a short
// SPURT_FORWARD time (E_ROUTE_FINDING_ROAD_RAGE/E_ROUTE_FINDING_MARKED_MAN) via the shared mRandom draw, or resets to
// OUT_OF_RANGE. Within 10 m of a usable player car (not our own, and not a player car the
// player is not driving) it flips to BE_FODDER (state 8) and, for a road-rage/marked car with
// no proximity slot that is ahead and separating, to HANG_AROUND_AHEAD (state 14).
void BrnAI::AIAggression::UpdateAggressionStateFallPast(const AICar* lpPlayerCar)
{
    AICar* const lpThisCar = mpCar;

    meSpeedMatchType = ESpeedMatch_Slower;   // +0x58 = 2 (stw @0x82793598)
    mbTargetPosValid = false;                // +0x44 (li r26,0 @0x82793588; stb r26,0x44 @0x8279359C)

    // E_ROUTE_FINDING_MARKED_MAN target that has dropped below its decent cruising speed -> spurt past.
    if (lpThisCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)   // ==6
    {
        const f32 lfTargetSpeed = mpTargetCar->GetSpeed();
        const f32 lfDecentSpeed = lpThisCar->GetDecentSpeed();
        if (lfTargetSpeed < lfDecentSpeed)
        {
            mfStateTime = 10.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_SPURT_FORWARD;   // 12
        }
    }

    if (OutOfSpeedMatchRange(lpThisCar, mpTargetCar))
    {
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
        mfStateTime = -1.0f;
        return;
    }

    // State timed out?
    if (StateHasTimedOut())
    {
        const ERouteFindingStyle leStyle = mpCar->meRouteFindingStyle;
        const bool lbAggressiveStyle = (leStyle == E_ROUTE_FINDING_ROAD_RAGE) ||   // 2
                                       (leStyle == E_ROUTE_FINDING_MARKED_MAN);    // 6
        if (lbAggressiveStyle)
        {
            // Re-roll a short spurt-forward duration from the shared random generator.
            // X360 inlines mRandom's [1,2) ring draw; the (((r-1)+1)*0.5) folds to r*0.5,
            // the fsel clamps to a minimum floor.
            meAggressionState = E_AI_AGGRESSION_STATE_SPURT_FORWARD;   // 12
            const f32 lfRoll = (1.0f + mRandom.RandomFloat()) * 0.5f;
            mfStateTime = (lfRoll >= 0.0f) ? lfRoll : -1.0f;
            return;
        }
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
        mfStateTime = -1.0f;
        return;
    }

    if (lpPlayerCar == NULL)
        return;

    AICar* const lpCar = mpCar;
    if (lpPlayerCar == lpCar)
        return;
    if (lpPlayerCar->mbIsPlayer && !lpPlayerCar->mbIsDrivenByPlayer)
        return;

    if (mpPlayerCar == NULL)
        return;

    // The member, as the console passes it: lwz r5,0x10 (mpPlayerCar) @0x82793754, null-tested
    // @0x82793758, then bl GetSeparation @0x82793764 with r4 = mpCar.
    const f32 lfSeparation = GetSeparation(lpCar, mpPlayerCar);
    if (lfSeparation > 0.0f && lfSeparation < 10.0f)
    {
        // The BE_FODDER time: lerp(flt_820C4288, flt_820C428C, t) with t = OUR car's speed-match
        // time knob (lfs 0x1418(mpCar) @0x827937A0 == mAggressiveness.mfTimeForSpeedMatch),
        // vmaddfp @0x827937B8, then `fsel f0,f0,f0,f31` @0x827937C4: a negative or NaN time
        // falls back to f31 == flt_820037C8 (-1.0), loaded @0x82793620 -- the same floor as the
        // spurt time above (crash-parity audit G00-D6b; we selected 0.0).
        const f32 lfTimeFactor = mpCar->GetAggressiveness()->GetTimeForSpeedMatch();
        meAggressionState = E_AI_AGGRESSION_STATE_BE_FODDER;   // 8 (stw @0x827937A8)
        const f32 lfFodderTime = KF_FODDER_IN_RACE_TIME_SHORT +
                                 (KF_FODDER_IN_RACE_TIME_LONG - KF_FODDER_IN_RACE_TIME_SHORT) * lfTimeFactor;
        mfStateTime = (lfFodderTime >= 0.0f) ? lfFodderTime : -1.0f;
    }

    const AICar* const lpStyleCar = mpCar;
    const ERouteFindingStyle leStyle2 = lpStyleCar->meRouteFindingStyle;
    const bool lbAggressive2 = (leStyle2 == E_ROUTE_FINDING_ROAD_RAGE) ||
                               (leStyle2 == E_ROUTE_FINDING_MARKED_MAN);
    if (lbAggressive2 &&
        lpStyleCar->miProximityIndex < 0 &&
        lpStyleCar->meRelativeLocation == E_RELATIVE_INFRONT_SEPARATING)   // ==3
    {
        meAggressionState = E_AI_AGGRESSION_STATE_HANG_AROUND_AHEAD;   // 14
        mfStateTime = -1.0f;
    }
}

// BrnAI::AIAggression::UpdateAggressionStateHangAboutAhead @0x82770D88.
//
// HANG_AROUND_AHEAD handler: loiter just ahead of the player so they can be re-engaged.
// While the car is ahead-and-separating (meRelativeLocation == INFRONT_SEPARATING) with
// a negative proximity index, it holds a large +30.0 relative-position-ahead bias and
// speed-match Enabled; otherwise it resets to OUT_OF_RANGE. The dispatched player-car
// argument is unused by this state (the X360 body reads only mpCar).
const f32 KF_FIGHT_AHEAD_OF_PLAYER = 30.0f;   // :976 rdata 0x820C430C

void BrnAI::AIAggression::UpdateAggressionStateHangAboutAhead(const AICar* lpPlayerCar)
{
    (void)lpPlayerCar;
    const AICar* const lpThisCar = mpCar;

    if (lpThisCar->miProximityIndex < 0 &&
        lpThisCar->meRelativeLocation == E_RELATIVE_INFRONT_SEPARATING)   // ==3
    {
        mfRelativePositionAhead = KF_FIGHT_AHEAD_OF_PLAYER;   // +0x5C
        meSpeedMatchType = ESpeedMatch_Enabled;  // +0x58 = 1
    }
    else
    {
        mfStateTime = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
    }
}

// BrnAI::AIAggression::UpdateAggressionStateOutOfRange @0x827965E8.
//
// OUT_OF_RANGE state handler. While no target is engaged it: clears the speed-match
// mode and target-pos validity; in E_ROUTE_FINDING_MARKED_MAN mode, if the player is crashing, spurts
// forward; in E_ROUTE_FINDING_ROAD_RAGE mode with a negative proximity index it either hangs around
// ahead (if already past & separating) or drops to passive; otherwise it tries to
// acquire a target via FindTarget and, on success, decides whether to attack (-> set up
// an overtake/slam) or fall back / overtake-fast based on the leading separation and the
// route-finding style.
void BrnAI::AIAggression::UpdateAggressionStateOutOfRange(const AICar* lpPlayerCar)
{
    AICar* const lpThisCar = mpCar;

    mbTargetPosValid  = false;
    meSpeedMatchType  = ESpeedMatch_Disabled;

    if (lpThisCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
    {
        if (mpPlayerCar != 0 && mpPlayerCar->mbIsCrashing)
        {
            mfStateTime       = 10.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_SPURT_FORWARD;
        }
    }

    if (lpThisCar->meRouteFindingStyle == E_ROUTE_FINDING_ROAD_RAGE && lpThisCar->miProximityIndex < 0)
    {
        // (In the X360 this re-tests style == E_ROUTE_FINDING_ROAD_RAGE || E_ROUTE_FINDING_MARKED_MAN; inside this branch
        // it is always E_ROUTE_FINDING_ROAD_RAGE, so the guard is always taken.)
        if (lpThisCar->meRouteFindingStyle == E_ROUTE_FINDING_ROAD_RAGE ||
            lpThisCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
        {
            // `fcmpu aheadness, flt_820C4890 (20.0) ; bge -> 0x827966CC` @0x827966AC/0x827966B0:
            // a NaN aheadness takes the far-ahead arm (FX-AINAN2; `>= 20` sent it to PASSIVE).
            if (!(GetAheadness(mpPlayerCar, mpCar->GetPosition()) < 20.0f))
            {
                if (mpCar->meRelativeLocation == E_RELATIVE_INFRONT_SEPARATING)
                {
                    mfStateTime       = -1.0f;
                    meAggressionState = E_AI_AGGRESSION_STATE_HANG_AROUND_AHEAD;
                }
            }
            else
            {
                mfStateTime       = 6.0f;
                meAggressionState = E_AI_AGGRESSION_STATE_PASSIVE;
            }
        }
    }
    else if (FindTarget(lpPlayerCar))
    {
        if (DecideToAttack())
        {
            SetSlowOvertakingSpeed();

            // `fcmpu lead, flt_820C41C0 (4.0) ; ble -> 0x82796764` @0x82796740/0x82796744: a NaN
            // lead goes OVERTAKE_TO_SLAM (FX-AINAN2; `<= 4` sent it to DROP_BACK_TO_SLAM).
            if (!(GetLeadingSeparation(mpPlayerCar, mpCar) > 4.0f))
            {
                mfStateTime       = KF_SLAM_MAX_MOVE_TO_POSITION_TIME;
                meAggressionState = E_AI_AGGRESSION_STATE_OVERTAKE_TO_SLAM;
            }
            else
            {
                mfStateTime       = KF_DROP_BACK_TO_SLAM_TIME;
                meAggressionState = E_AI_AGGRESSION_STATE_DROP_BACK_TO_SLAM;
            }
        }
        else
        {
            const f32 lfLeadingSeparation = GetLeadingSeparation(lpPlayerCar, mpCar);
            AICar* const lpCar = mpCar;

            // `fcmpu lead, 0.0 ; bge -> 0x827967D8` @0x82796798/0x8279679C and, for a racer,
            // `fcmpu mfScheduleOffset1, 0.0 ; bge -> 0x82796840` (PASSIVE) @0x827967E8/0x827967EC:
            // both TAKEN on an unordered compare, so a NaN lead is "ahead" and a NaN schedule
            // offset goes PASSIVE (FX-AINAN2; the `>= 0` spellings sent both the other way). The
            // checkpoint test is `blt` @0x8279680C, which a NaN distance falls through, as `<` does.
            if (!(lfLeadingSeparation < 0.0f))
            {
                if (lpCar->meRouteFindingStyle == E_ROUTE_FINDING_RACE)
                {
                    if (!(lpCar->mfScheduleOffset1 < 0.0f) || lpCar->IsNearRaceFinish())   // inlined 0x827967F0..0x82796818
                    {
                        mfStateTime       = KF_PASSIVELY_PASS_PLAYER_TIME;
                        meAggressionState = E_AI_AGGRESSION_STATE_PASSIVE;
                    }
                    else
                    {
                        SetSlowFallbackSpeed();
                        mfStateTime       = 8.0f;
                        meAggressionState = E_AI_AGGRESSION_STATE_FALL_PAST;
                    }
                }
                else
                {
                    SetSlowFallbackSpeed();
                    mfStateTime       = 6.0f;
                    meAggressionState = E_AI_AGGRESSION_STATE_FALL_PAST;
                }
            }
            else
            {
                mfStateTime = 12.0f;
                if (lpCar->meRouteFindingStyle == E_ROUTE_FINDING_RACE)
                    meAggressionState = E_AI_AGGRESSION_STATE_PASSIVE;
                else
                    meAggressionState = E_AI_AGGRESSION_STATE_OVERTAKE_FAST;
            }
        }
    }
}

// BrnAI::AIAggression::UpdateAggressionStateOvertakeFast @0x8278B440.
//
// OVERTAKE_FAST handler: blast past on the outside. With no player car it resets to
// OUT_OF_RANGE. Otherwise it measures the leading separation to the player; if that
// exceeds the style-dependent cap (5.0 for E_ROUTE_FINDING_ROAD_RAGE/E_ROUTE_FINDING_MARKED_MAN, else 20.0) it diverts
// to FALL_PAST (state 7, 12s). On state-timeout it resets to OUT_OF_RANGE. Each frame it
// forces speed-match OvertakeFast and drops the slam lineup point (mbTargetPosValid), both
// before the player-car test.
void BrnAI::AIAggression::UpdateAggressionStateOvertakeFast()
{
    const AICar* const lpPlayerCar = mpPlayerCar;

    meSpeedMatchType = ESpeedMatch_OvertakeFast;   // +0x58 = 4 (stw @0x8278B464)
    mbTargetPosValid = false;                      // +0x44 (li r30,0 @0x8278B45C; stb r30,0x44 @0x8278B468)

    if (lpPlayerCar == NULL)
    {
        mfStateTime = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
        return;
    }

    const f32 lfLeadingSeparation = GetLeadingSeparation(lpPlayerCar, mpCar);

    const ERouteFindingStyle leStyle = mpCar->meRouteFindingStyle;
    const bool lbAggressive = (leStyle == E_ROUTE_FINDING_ROAD_RAGE) ||   // 2
                              (leStyle == E_ROUTE_FINDING_MARKED_MAN);    // 6
    const f32 lfSeparationCap = lbAggressive ? 5.0f : 20.0f;

    if (lfLeadingSeparation > lfSeparationCap)
    {
        mfStateTime = 12.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_FALL_PAST;   // 7
    }

    if (StateHasTimedOut())
    {
        mfStateTime = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
    }
}

// BrnAI::AIAggression::UpdateAggressionStateOvertakeToSlam @0x82793908.
//
// OVERTAKE_TO_SLAM state handler. With a valid target it: bails to WAIT if speed-matching
// has dropped out of range; if it has fallen too far back (leading separation > 4) it
// reverts to DROP_BACK_TO_SLAM; otherwise it slots in beside the target (mTargetPos via
// GetPositionNextToTarget, +4 offset) at overtake-fast speed, and -- once the state has
// timed out, in E_ROUTE_FINDING_ROAD_RAGE/E_ROUTE_FINDING_MARKED_MAN -- spurts forward for a short random burst.
const f32 KF_PASS_CLOSE_SEPARATION = 4.0f;   // :1120 rdata 0x820C4310

void BrnAI::AIAggression::UpdateAggressionStateOvertakeToSlam(const AICar* /*lpPlayerCar*/, f32 /*lfTimeStep*/)
{
    if (mpTargetCar == 0)
    {
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
        mfStateTime       = -1.0f;
        return;
    }

    if (OutOfSpeedMatchRange(mpCar, mpTargetCar))
    {
        meAggressionState = E_AI_AGGRESSION_STATE_WAIT;
        mfStateTime       = 1.0f;
        return;
    }

    if (GetLeadingSeparation(mpPlayerCar, mpCar) > KF_PASS_CLOSE_SEPARATION)
    {
        meAggressionState = E_AI_AGGRESSION_STATE_DROP_BACK_TO_SLAM;
        mfStateTime       = KF_DROP_BACK_TO_SLAM_TIME;
        return;
    }

    meSpeedMatchType = ESpeedMatch_OvertakeFast;
    mTargetPos       = GetPositionNextToTarget(mpTargetCar, mpCar, KF_OVERTAKE_TO_SLAM_DISTANCE);
    mbTargetPosValid = true;

    if (mpCar->meRouteFindingStyle == E_ROUTE_FINDING_ROAD_RAGE ||
        mpCar->meRouteFindingStyle == E_ROUTE_FINDING_MARKED_MAN)
    {
        if (StateHasTimedOut())
        {
            meAggressionState = E_AI_AGGRESSION_STATE_SPURT_FORWARD;
            mfStateTime       = (1.0f + mRandom.RandomFloat()) * 0.5f;
        }
    }
}

// BrnAI::AIAggression::UpdateAggressionStateSpurtForward @0x82770DD8.
//
// SPURT_FORWARD handler: a timed burst to pull ahead. Forces speed-match mode
// OvertakeSlowly, drops the slam lineup point (mbTargetPosValid) so the racing line stops
// steering at it, and sets the fixed passing speed to CgsCore::KF_MPH_TO_MPS * 130.0.
// On state-timeout it resets to OUT_OF_RANGE.
void BrnAI::AIAggression::UpdateAggressionStateSpurtForward()
{

    // Statement order and SetSpeedMatch from the PS3 body (0x9B54E8: SetSpeedMatch(5), then the
    // stb 0x44, then the stfs 0x48).
    SetSpeedMatch(ESpeedMatch_OvertakeSlowly);       // +0x58 = 5 (stw @0x82770DE4)
    mFixedPassingSpeed = CgsCore::KF_MPH_TO_MPS * 130.0f;   // +0x48 (flt_82F31928 * flt_820C436C, stfs @0x82770E04)
    mbTargetPosValid = false;                        // +0x44 (li r10,0 @0x82770DE0; stb r10,0x44 @0x82770DF4)

    if (StateHasTimedOut())
    {
        mfStateTime = -1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;   // 0
    }
}

// BrnAI::AIAggression::UpdateAggressionStateVeer @0x8277DCB8.
//
// VEER state handler. Keeps a +2 lead bias with speed-matching enabled. On timeout: if this
// car is no longer touching the player it drops to WAIT, otherwise it spurts forward for a
// short random burst. While still veering, it steers to a point beside its target
// (defaulting to the player car if no explicit target), placing mTargetPos via
// GetPositionNextToTarget at a +6 offset. With no target at all it likewise spurts forward.
void BrnAI::AIAggression::UpdateAggressionStateVeer()
{
    mbTargetPosValid        = false;
    mfRelativePositionAhead = KF_POST_SLAM_AHEAD_POSITION;
    meSpeedMatchType        = ESpeedMatch_Enabled;

    bool lbSpurtForward = false;

    if (StateHasTimedOut())
    {
        if (!mpCar->mbIsTouchingPlayer)
        {
            mfStateTime       = 1.0f;
            meAggressionState = E_AI_AGGRESSION_STATE_WAIT;
            return;
        }
        lbSpurtForward = true;
    }
    else if (mpTargetCar == 0)
    {
        if (mpPlayerCar == 0)
            lbSpurtForward = true;
        else
            mpTargetCar = mpPlayerCar;
    }

    if (lbSpurtForward)
    {
        meAggressionState = E_AI_AGGRESSION_STATE_SPURT_FORWARD;
        mfStateTime       = 1.0f + mRandom.RandomFloat();
        return;
    }

    mTargetPos       = GetPositionNextToTarget(mpTargetCar, mpCar, KF_SLAM_POST_SLAM_ACROSS_SEPARATION);
    mbTargetPosValid = true;
}

// BrnAI::AIAggression::UpdateAggressionStateVeerExtreme @0x82770EB8.
//
// VEER_EXTREME handler: a hard swerve. Forces speed-match SlowToClip and drops the slam
// lineup point (mbTargetPosValid) every frame, so a rival that has been grinding the player
// for over a second peels away instead of steering at the stale VEER point. On state-timeout
// it transitions to WAIT (state 4, 1s).
void BrnAI::AIAggression::UpdateAggressionStateVeerExtreme()
{

    meSpeedMatchType = ESpeedMatch_SlowToClip;   // +0x58 = 3 (stw @0x82770EC0)
    mbTargetPosValid = false;                    // +0x44 (li r11,0 @0x82770EC4; stb r11,0x44 @0x82770EC8)

    if (StateHasTimedOut())
    {
        mfStateTime = 1.0f;
        meAggressionState = E_AI_AGGRESSION_STATE_WAIT;   // 4
    }
}

// BrnAI::AIAggression::UpdateAggressionStateWait @0x82770E50.
//
// WAIT state handler. Disables speed-matching; once the wait time has elapsed it fully
// resets the aggression machine back to OUT_OF_RANGE -- clearing the state time, relative
// position bias, the cached target car and target-position validity.
void BrnAI::AIAggression::UpdateAggressionStateWait()
{
    meSpeedMatchType = ESpeedMatch_Disabled;

    if (StateHasTimedOut())
    {
        mfStateTime             = -1.0f;
        meAggressionState       = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;
        mfRelativePositionAhead = 0.0f;
        mpTargetCar             = 0;
        mbTargetPosValid        = false;
        meSpeedMatchType        = ESpeedMatch_Disabled;
    }
}

// ====================================================================================
// BrnAI::AIAggression::Construct @0x8278B390  (called by AIDriver::Construct @0x82792C60)
//
// Bind the owning driver and zero the machine: mpDriver, mfStateTime=-1, mpCar=NULL,
// mbIsSuitableForAggression=false, meAggressionState=OUT_OF_RANGE, mpTargetCar=NULL,
// mfRelativePositionAhead=0, mbTargetPosValid=false, meSpeedMatchType=Disabled -- then the
// inlined CgsNumeric::Random::Construct of the STATIC mRandom (seed 0x8FE06DC2 -- li r8,
// 0x6DC2 @0x8278B39C then oris r8, r8, 0x8FE0 @0x8278B3A4 -- and the eight-float buffer
// refilled by the LCG advance @0x8278B3E4..0x8278B438; qword_8300D560 / dword_8300D568 /
// flt_8300D540 are its seed / oldest-index / float buffer). The mRandom definition itself
// lives at the top of this file.
// ====================================================================================
void AIAggression::Construct(AIDriver* lpDriver)
{
    mpDriver                  = lpDriver;                            // +0x04
    mfStateTime               = -1.0f;                               // +0x14
    mpCar                     = 0;                                   // +0x08
    mbIsSuitableForAggression = false;                               // +0x60
    meAggressionState         = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;  // +0x00
    mpTargetCar               = 0;                                   // +0x0C
    mfRelativePositionAhead   = 0.0f;                                // +0x5C
    mbTargetPosValid          = false;                               // +0x44
    meSpeedMatchType          = ESpeedMatch_Disabled;                // +0x58

    // The inlined Random::Construct @0x8278B390..0x8278B438 IS the default Construct(): seed
    // 0x8FE06DC2 is the DWARF default seed 2413850050 (CgsRandom.h:34), and the 8-pass loop
    // (write 0x3F800000 | hi32(seed) >> 9 at the cursor, seed = seed * 0x5851F42D4C957F2D + 1,
    // cursor = (cursor + 1) & 7) leaves ring[0] = 1.0f (hi32 of that seed is 0), ring[1..7] from
    // the next seven seeds, the seed eight steps on and the cursor back at 0. Construct() below
    // starts from the first step pre-folded (KU_RANDOM_DEFAULT_SEED == 2413850050 * K + 1) and
    // ends in the same state (crash parity G00-D7 re-verified 2026-09-24: REFUTED -- the old
    // "different sequence" FLAG here was wrong; tests/run_fxgs2_random.py pins
    // Construct() == SetSeed(2413850050)).
    mRandom.Construct();
}

// ====================================================================================
// BrnAI::AIAggression::Prepare(AICar*)  (DWARF BrnAIAggression.h:90; INLINED on the X360 into
// AIDriver::SetAICar @0x82796480..0x827964B0 -- there is no separate export, this is that
// twelve-store block hoisted back into its declared home.)
//
// Seed the machine for a freshly bound car: mpCar, mfStateTime=-1, state=OUT_OF_RANGE,
// mfRelativePositionAhead=0, mpTargetCar=NULL, mfHangingAroundTimer=0, mbTargetPosValid=false,
// meSpeedMatchType=Disabled, mfNonSpeedMatchedSpeed=flt_8300DC64 (35.7632 m/s), mpPlayerCar=NULL,
// mfContinuousContactTimer=0, mfRecentHitTimer=0.
// ====================================================================================
void AIAggression::Prepare(AICar* lpCar)
{
    mpCar                    = lpCar;                             // driver+7176 == +0x08
    mfStateTime              = -1.0f;                             // +7188 == +0x14
    meAggressionState        = E_AI_AGGRESSION_STATE_OUT_OF_RANGE;// +7168 == +0x00
    mfRelativePositionAhead  = 0.0f;                              // +7260 == +0x5C
    mpTargetCar              = 0;                                 // +7180 == +0x0C
    mfHangingAroundTimer     = 0.0f;                              // +7272 == +0x68
    mbTargetPosValid         = false;                             // +7236 == +0x44
    meSpeedMatchType         = ESpeedMatch_Disabled;              // +7256 == +0x58
    // flt_8300DC64 == 80 mph * 0.44704 (initialiser 0x82C68CA0); see BrnAICar_Constants.h.
    mfNonSpeedMatchedSpeed   = KF_DEFAULT_NON_SPEED_MATCH_SPEED;// +7268 == +0x64
    mpPlayerCar              = 0;                                 // +7184 == +0x10
    mfContinuousContactTimer = 0.0f;                              // +7248 == +0x50
    mfRecentHitTimer         = 0.0f;                              // +7244 == +0x4C
}
}

#undef CGS_ARTIST_FILE
