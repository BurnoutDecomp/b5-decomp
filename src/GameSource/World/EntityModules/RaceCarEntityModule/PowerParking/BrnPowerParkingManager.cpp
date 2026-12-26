#define CGS_ARTIST_UNITY_BRNPOWERPARKINGMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.cpp"
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/Math/BrnMathUtils.h"            // BrnMath::GetPointToInfiniteLineDistance (declared there)
#include "rw/math/vpu/vector3_operation.h"           // rw::math::vpu::Dot / Magnitude / MagnitudeSquared
#include "rw/math/fpu/scalar_operation.h"            // rw::math::fpu::Min / Max / Clamp (the console's fsel forms)
#include "GameSource/GameState/BrnGameEvents.h"      // PowerParkResultEvent / E_EVENT_POWER_PARK_RESULT (54)
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"                  // ActiveRaceCar
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h" // PlayerVehicleControls
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleIOQueues.h" // RaceCarEntityModuleIO::GameEventQueue

#include <cmath>                                     // std::sqrt
#include <cfloat>                                    // FLT_MAX

// ============================================================================
// GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.cpp
//
// PowerParkingManager members (reconstructed from BURNOUT_X360_ARTIST.XEX).
//
// The free candidacy test BrnWorld::CheckVehicleForPowerPark (X360 @0x822B1FA0) is a header
// inline (DWARF BrnPowerParkingManager.h:182) and lives there, transcribed from the ARTIST dump
// (crash parity FX-RCEM4 2026-09-24). Its one callee without a body, BrnMath::
// GetPointToInfiniteLineDistance (@0x82540448), is bodied at the foot of this file -- see the
// MOVE-WHEN note there.
// ============================================================================
namespace BrnWorld
{

    // ---- the tuning globals (DWARF BrnPowerParkingManager.cpp:25..:53) -----------------------------
    // File-local (no `extern` in DWARF): the XDK then reaches neighbouring ones from one base register
    // (ARTIST 0x82C4C128: one base for 0x82CDB4FC/500, one for 0x82FAD2E4..2F0).
    // Plain (tweakable, non-const) float32_t file-scope globals. The image keeps the non-zero ones in
    // .data at 0x82CDB4C4..0x82CDB504 in DWARF line order (x360rd reads each below). The four zero
    // weights are .bss (0x82FAD2E4..0x82FAD2F0): nothing in the image writes them -- their only
    // readers are UpdateScoring and KF_TOTAL_SCORE_WEIGHTS' initializer -- so they are 0.0f and those
    // four scores never count. KF_TOTAL_SCORE_WEIGHTS is itself dynamically initialised
    // (0x82C4C128..0x82C4C174: the six weights summed in the order below, times 0.98f,
    // flt_82020A90 == 0x3F7AE148, stored to flt_82FAD3FC).
    static f32 KF_MIN_LINEAR_VELOCITY_TO_START_POWER_PARK  = 15.0f;    // :25 flt_82CDB4C4 (Update 0x822F8728)
    static f32 KF_MIN_HANDBRAKE_TO_START_POWER_PARK        = 0.2f;     // :26 flt_82CDB4C8 (0x822F860C)
    static f32 KF_MAX_LINEAR_VELOCITY_TO_END_POWER_PARK    = 1.0f;     // :28 flt_82CDB4CC (0x822F8808)
    static f32 KF_MAX_ANGULAR_VELOCITY_TO_END_POWER_PARK   = 0.2f;     // :29 flt_82CDB4D0 (0x822F8814)
    // Max perpendicular distance (from the player to the target vehicle's heading line) that still
    // counts as "aligned". DetermineOutcome loads it at 0x822A74D0, UpdateScoring at 0x822A72A0.
    static f32 KF_MAX_PERPENDICULAR_DISTANCE_FOR_ALIGNMENT = 3.0f;     // :30 flt_82CDB4D4
    static f32 KF_MAX_PERPENDICULAR_DISTANCE_FOR_PERFECT   = 0.4f;     // :31 flt_82CDB4D8 (UpdateScoring 0x822A72F4)
    static f32 KF_PROMIXITY_IDEAL_1ST_CAR_DISTANCE         = 6.0f;     // :32 flt_82CDB4DC (0x822A7194) [sic, DWARF spelling]
    static f32 KF_PROMIXITY_IDEAL_2ND_CAR_DISTANCE         = 11.0f;    // :33 flt_82CDB4E0 (0x822A720C)
    static f32 KF_DISTANCE_SCORE_SCALE                     = 30.0f;    // :35 flt_82CDB4E4
    static f32 KF_PROXIMITY_SCORE_SCALE                    = 100.0f;   // :36 flt_82CDB4E8
    static f32 KF_SPEED_SCORE_SCALE                        = 5.0f;     // :37 flt_82CDB4EC
    static f32 KF_ROTATION_SCORE_SCALE                     = 800.0f;   // :38 flt_82CDB4F0
    static f32 KF_POSITION_ALIGNMENT_SCORE_SCALE           = 100.0f;   // :39 flt_82CDB4F4
    static f32 KF_ANGLE_ALIGNMENT_SCORE_SCALE              = 100.0f;   // :40 flt_82CDB4F8
    static f32 KF_DISTANCE_SCORE_WEIGHT                    = 0.0f;     // :43 .bss flt_82FAD2E4
    static f32 KF_PROXIMITY_SCORE_WEIGHT                   = 0.0f;     // :44 .bss flt_82FAD2E8
    static f32 KF_SPEED_SCORE_WEIGHT                       = 0.0f;     // :45 .bss flt_82FAD2EC
    static f32 KF_ROTATION_SCORE_WEIGHT                    = 0.0f;     // :46 .bss flt_82FAD2F0
    static f32 KF_ANGLE_ALIGNMENT_SCORE_WEIGHT             = 0.5f;     // :47 flt_82CDB4FC
    static f32 KF_POSITION_ALIGNMENT_SCORE_WEIGHT          = 0.5f;     // :48 flt_82CDB500
    // The XDK evaluates the right-most addend first: ARTIST loads the six weights angle, position, rotation, speed,
    // proximity, distance (0x82C4C130..0x82C4C15C), so the source lists them in the opposite order.
    static f32 KF_TOTAL_SCORE_WEIGHTS = ( KF_DISTANCE_SCORE_WEIGHT + KF_PROXIMITY_SCORE_WEIGHT
                                 + KF_SPEED_SCORE_WEIGHT + KF_ROTATION_SCORE_WEIGHT
                                 + KF_POSITION_ALIGNMENT_SCORE_WEIGHT + KF_ANGLE_ALIGNMENT_SCORE_WEIGHT ) * 0.98f;   // :49 .bss flt_82FAD3FC
    static f32 KF_WAIT_FOR_OUTCOME_TIME                    = 1.5f;     // :53 flt_82CDB504 (Update 0x822F888C)

    // DWARF :75. No X360 symbol: RaceCarEntityModule::Construct inlines it on r10 = module + 0x18250
    // (0x822FDADC `addi r10, r10, -0x7DB0` off `addis r10, r30, 2`) as two stores --
    //     0x822FDB14  stb r31(=0), 0x94(r10)    mbDebugForcePowerPark = false
    //     0x822FDB1C  stw r10, 0x90(r10)        mPowerParkingDebugComponent.Construct(this)
    // (scheduler order). PS3 0x126C3C keeps it out of line and gives the source order: the debug
    // component first, then the byte. Nothing else is seeded here; Prepare clears the scores.
    void PowerParkingManager::Construct()
    {
        mPowerParkingDebugComponent.Construct(this);
        mbDebugForcePowerPark = false;
    }

    // X360 0x822C24B8 -- reset the per-attempt scoring state, then register the scorer's debug
    // component with the debug menu. Returns true (the RaceCarEntityModule::Prepare convention).
    // Grounded store-for-store on the asm: only the fields the asm writes are cleared here (it
    // leaves miOverallRating, the traffic/parked counts, last-frame pose and the closest-*
    // measurements untouched).
    bool PowerParkingManager::Prepare()
    {
        ClearData();   // inlined (PS3 DecFIGS 0x126CCC calls it)

        mPowerParkingDebugComponent.Register();
        return true;
    }

    // DWARF :78. No X360 symbol: inlined into RaceCarEntityModule::Destruct @0x822F3DC0 as the
    // debug component's Destruct on module + 0x182E0 (== +0x18250 + 0x90). PS3 0x126DA8.
    void PowerParkingManager::Destruct()
    {
        mPowerParkingDebugComponent.Destruct();
    }

    // X360 0x822F8400 (DWARF :122; locals lvPos :124, lvFacing :125, lfCurrentLinearVelocity :126,
    // lfCurrentAngularVelocity :127, lfPositionChange :128, lfAngleChange :129, lPowerParkResult
    // :167). Its one caller is RaceCarEntityModule::UpdatePowerParking (0x822FF610).
    void PowerParkingManager::Update(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType,
                                     f32 lfSimTimerStep,
                                     ActiveRaceCar* lpPlayerActiveRaceCar,
                                     PlayerVehicleControls* lpPlayerControls,
                                     RaceCarEntityModuleIO::GameEventQueue* lpEventQueue)
    {
        Vector3 lvPos;
        Vector3 lvFacing;
        f32     lfCurrentLinearVelocity;
        f32     lfCurrentAngularVelocity;
        f32     lfPositionChange;
        f32     lfAngleChange;

        mPowerParkingDebugComponent.Update();                                   // 0x822F8434 vtable slot 0

        // 0x822F8448: the debug menu's "FORCE PARKING" toggle (+0x94) starts a park every update.
        if (mbDebugForcePowerPark)
        {
            ClearData();
            mbPowerParkInProgress = true;                                        // stb r10(=1), 0(r31)
            return;
        }

        // 0x822F84B4..0x822F84C8: a park only exists outside a game mode (-1), in Stunt Run (7) and in
        // the online free-burn lobby (15); anywhere else one in progress is dropped.
        if (leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_NONE
            && leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK
            && leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY)
        {
            if (mbPowerParkInProgress)
            {
                ClearData();
            }
            CGS_ASSERT_AT(!mbPowerParkInProgress, "!mbPowerParkInProgress", CGS_ARTIST_UNITY_BRNPOWERPARKINGMANAGER_CPP_FILE, 150);         // :150 (li r5, 0x96)
            return;
        }

        // 0x822F8560..0x822F85C8: the result goes out once the countdown DetermineOutcome armed runs
        // out (ble: a NaN countdown is not running). Accelerating away first (+0x20 > 0.2,
        // flt_82014A98) drops it unsent.
        if (mfTimeUntilDisplayOutcome > 0.0f)
        {
            mfTimeUntilDisplayOutcome -= lfSimTimerStep;

            if (lpPlayerControls->mfAcceleration > 0.2f)
            {
                mfTimeUntilDisplayOutcome = 0.0f;
            }
            else if (!(mfTimeUntilDisplayOutcome > 0.0f))                         // bgt skips; NaN posts
            {
                BrnGameState::GameStateModuleIO::PowerParkResultEvent lPowerParkResult;
                lPowerParkResult.meOutcome              = mePowerParkOutcome;
                lPowerParkResult.miOverallRating        = miOverallRating;
                lPowerParkResult.miOtherPlayersInvolved = muNearbyParkedPlayerCount;
                lpEventQueue->AddGameEvent(lPowerParkResult);
                mfTimeUntilDisplayOutcome = 0.0f;
            }
        }

        // 0x822F85CC..0x822F85F0
        if (!lpPlayerActiveRaceCar->IsActive() || lpPlayerActiveRaceCar->IsCrashing())
        {
            return;
        }

        // 0x822F85F4..0x822F8614: a park starts on the handbrake (+0x28 > 0.2, flt_82CDB4C8; ble returns,
        // so a NaN handbrake does not start one).
        if (!mbPowerParkInProgress
            && !(lpPlayerControls->mfHandBrake > KF_MIN_HANDBRAKE_TO_START_POWER_PARK))
        {
            return;
        }

        // 0x822F8618..0x822F8720. The facing is the transform's Z row (lvx128 v123, r11, 0x20); both
        // speeds are Magnitude (vmsum3fp + rsqrte + two Newton steps; std::sqrt here).
        lvPos    = lpPlayerActiveRaceCar->GetPosition();
        lvFacing = lpPlayerActiveRaceCar->GetTransform().zAxis;
        lfCurrentLinearVelocity  = rw::math::vpu::Magnitude(lpPlayerActiveRaceCar->GetVelocity());
        lfCurrentAngularVelocity =
            rw::math::vpu::Magnitude(lpPlayerActiveRaceCar->GetPhysicsState()->mAngularVelocity);   // +0x340

        // 0x822F8724..0x822F8730: ...and above 15 (flt_82CDB4C4).
        if (!mbPowerParkInProgress
            && !(lfCurrentLinearVelocity > KF_MIN_LINEAR_VELOCITY_TO_START_POWER_PARK))
        {
            return;
        }

        if (!mbPowerParkInProgress)
        {
            // 0x822F8748..0x822F8798: start the park; nothing has moved yet.
            ClearData();
            mbPowerParkInProgress = true;
            lfPositionChange = 0.0f;
            lfAngleChange    = 0.0f;
        }
        else
        {
            // 0x822F879C..0x822F87C8: squared (vmsum3fp128, no root) frame-to-frame deltas.
            lfPositionChange = rw::math::vpu::MagnitudeSquared(lvPos - mvPositionLastFrame);
            lfAngleChange    = rw::math::vpu::MagnitudeSquared(lvFacing - mvFacingLastFrame);
        }

        mvPositionLastFrame = lvPos;                                            // stvx128 +0x40
        mvFacingLastFrame   = lvFacing;                                         // stvx128 +0x50

        // 0x822F87DC..0x822F87E8: fsel(v - lowest, lowest, v).
        mfLowestSpeedThisPark = rw::math::vpu::Min(lfCurrentLinearVelocity, mfLowestSpeedThisPark);

        UpdateScoring(lfAngleChange, lfPositionChange, lfCurrentLinearVelocity);   // 0x822F87EC

        // 0x822F87F0..0x822F8868: how the park ends.
        if (miContactTrafficCount > 0)
        {
            // Touched a vehicle since the tally was last cleared: a failed park.
            mbPowerParkInProgress = false;
            mePowerParkOutcome    = E_PPO_FAILURE;
        }
        else if ((lfCurrentLinearVelocity <= KF_MAX_LINEAR_VELOCITY_TO_END_POWER_PARK
                  && lfCurrentAngularVelocity <= KF_MAX_ANGULAR_VELOCITY_TO_END_POWER_PARK)
                 || (lpPlayerControls->mfAcceleration > 0.0f
                     && !lpPlayerActiveRaceCar->IsDrifting()
                     && lfCurrentLinearVelocity > mfLowestSpeedThisPark * 1.3f /* 0x8201ECC8 */))
        {
            // Came to rest, or drove off again.
            mbPowerParkInProgress = false;
        }

        // 0x822F886C..0x822F8890
        if (!mbPowerParkInProgress)
        {
            DetermineOutcome();
            if (mePowerParkOutcome != E_PPO_TO_BE_DETERMINED)
            {
                mfTimeUntilDisplayOutcome = KF_WAIT_FOR_OUTCOME_TIME;            // 1.5, flt_82CDB504
            }
        }

        // 0x822F8894 / 0x822F8898 -- only on this full pass; every early return above keeps the tallies.
        miContactTrafficCount = 0;
        miNearTrafficCount    = 0;
    }

    // X360 0x822A7140 (DWARF :266; locals lfScaledDistanceScore .. lfScaledPositionAlignmentScore
    // :268-:273, lfClosestDistance :279, lfClosestAngleDiff :302, lfPerpendicularDist :305). Its one
    // caller is Update (0x822F87EC).
    void PowerParkingManager::UpdateScoring(f32 lfAngleChange, f32 lfPositionChange, f32 lfCurrentLinearVelocity)
    {
        f32 lfScaledDistanceScore;
        f32 lfScaledProximityScore;
        f32 lfScaledSpeedScore;
        f32 lfScaledRotationScore;
        f32 lfScaledAngleAlignmentScore;
        f32 lfScaledPositionAlignmentScore;

        // How snugly the car sits between the nearest two parked cars.
        mfProximityScore = 0.0f;
        if (muNearbyParkedCarCount > 0)
        {
            f32 lfClosestDistance = rw::math::vpu::Sqrt(mfClosestDistanceSq);
            mfProximityScore = 0.5f / rw::math::vpu::Max(lfClosestDistance - KF_PROMIXITY_IDEAL_1ST_CAR_DISTANCE, 1.0f);

            if (muNearbyParkedCarCount > 1)
            {
                lfClosestDistance = rw::math::vpu::Sqrt(mfSecondClosestDistanceSq);
                mfProximityScore += 0.5f / rw::math::vpu::Max(lfClosestDistance / KF_PROMIXITY_IDEAL_2ND_CAR_DISTANCE, 1.0f);
            }
        }

        mfRotationScore += lfAngleChange;
        mfDistanceScore += lfPositionChange;
        mfSpeedScore     = rw::math::vpu::Max(lfCurrentLinearVelocity, mfSpeedScore);

        // Alignment counts only beside a parked car and inside the alignment band.
        if (muNearbyParkedCarCount > 0 && mfClosestPerpendicularDist < KF_MAX_PERPENDICULAR_DISTANCE_FOR_ALIGNMENT)
        {
            CGS_ASSERT_AT(mfClosestAngleDiff >= 0 && mfClosestAngleDiff <= rw::math::fpu::HALF_PI,
                       "mfClosestAngleDiff >= 0 && mfClosestAngleDiff <= RwMathFPU::HALF_PI", CGS_ARTIST_UNITY_BRNPOWERPARKINGMANAGER_CPP_FILE, 300);

            f32 lfClosestAngleDiff  = mfClosestAngleDiff;
            f32 lfPerpendicularDist = rw::math::fpu::Max(
                mfClosestPerpendicularDist * mfClosestPerpendicularDist * mfClosestPerpendicularDist
                    - KF_MAX_PERPENDICULAR_DISTANCE_FOR_PERFECT, 0.0f);

            mfAngleAlignmentScore    = rw::math::vpu::Clamp(1.0f - lfClosestAngleDiff * lfClosestAngleDiff, 0.0f, 1.0f);
            mfPositionAlignmentScore = rw::math::vpu::Clamp(1.0f - lfPerpendicularDist / KF_MAX_PERPENDICULAR_DISTANCE_FOR_ALIGNMENT, 0.0f, 1.0f);
        }
        else
        {
            mfAngleAlignmentScore    = 0.0f;
            mfPositionAlignmentScore = 0.0f;
        }

        // Each score is scaled to a percentage and takes its share of the total weight.
        lfScaledDistanceScore            = rw::math::vpu::Clamp(mfDistanceScore * KF_DISTANCE_SCORE_SCALE, 0.0f, 100.0f);
        miWeightedDistanceScore          = static_cast<s32>(lfScaledDistanceScore / KF_TOTAL_SCORE_WEIGHTS * KF_DISTANCE_SCORE_WEIGHT);

        lfScaledProximityScore           = rw::math::vpu::Clamp(mfProximityScore * KF_PROXIMITY_SCORE_SCALE, 0.0f, 100.0f);
        miWeightedProximityScore         = static_cast<s32>(lfScaledProximityScore / KF_TOTAL_SCORE_WEIGHTS * KF_PROXIMITY_SCORE_WEIGHT);

        lfScaledSpeedScore               = rw::math::vpu::Clamp(mfSpeedScore * KF_SPEED_SCORE_SCALE, 0.0f, 100.0f);
        miWeightedSpeedScore             = static_cast<s32>(lfScaledSpeedScore / KF_TOTAL_SCORE_WEIGHTS * KF_SPEED_SCORE_WEIGHT);

        lfScaledRotationScore            = rw::math::vpu::Clamp(mfRotationScore * KF_ROTATION_SCORE_SCALE, 0.0f, 100.0f);
        miWeightedRotationScore          = static_cast<s32>(lfScaledRotationScore / KF_TOTAL_SCORE_WEIGHTS * KF_ROTATION_SCORE_WEIGHT);

        lfScaledAngleAlignmentScore      = rw::math::vpu::Clamp(mfAngleAlignmentScore * KF_ANGLE_ALIGNMENT_SCORE_SCALE, 0.0f, 100.0f);
        miWeightedAngleAlignmentScore    = static_cast<s32>(lfScaledAngleAlignmentScore / KF_TOTAL_SCORE_WEIGHTS * KF_ANGLE_ALIGNMENT_SCORE_WEIGHT);

        lfScaledPositionAlignmentScore   = rw::math::vpu::Clamp(mfPositionAlignmentScore * KF_POSITION_ALIGNMENT_SCORE_SCALE, 0.0f, 100.0f);
        miWeightedPositionAlignmentScore = static_cast<s32>(lfScaledPositionAlignmentScore / KF_TOTAL_SCORE_WEIGHTS * KF_POSITION_ALIGNMENT_SCORE_WEIGHT);
    }

    // DWARF :346. No out-of-line symbol: Update inlines it three times as the same run of stores
    // (0x822F8454..0x822F84AC, 0x822F84D8..0x822F852C, 0x822F8748..0x822F878C) -- the six scores 0.0
    // (flt_82001CC0), the six weighted scores 0, mfLowestSpeedThisPark FLT_MAX (flt_8201442C), the
    // outcome TO_BE_DETERMINED, the display countdown 0.0 and mbPowerParkInProgress false. The
    // traffic counts, the parked-car measurements and the last-frame pose are left alone.
    void PowerParkingManager::ClearData()
    {
        // The six scores and the six weighted scores in the PS3 body's order (DecFIGS 0x126C7C: 0x10,
        // 0x14, 0x18, 0x1C, 0x24, 0x20 / 0x2C, 0x34, 0x28, 0x30, 0x3C, 0x38); ARTIST's stores
        // (0x822C24DC..0x822C251C) put FLT_MAX, the outcome, the countdown and the flag last.
        mfProximityScore                 = 0.0f;
        mfRotationScore                  = 0.0f;
        mfDistanceScore                  = 0.0f;
        mfSpeedScore                     = 0.0f;
        mfAngleAlignmentScore            = 0.0f;
        mfPositionAlignmentScore         = 0.0f;
        miWeightedProximityScore         = 0;
        miWeightedRotationScore          = 0;
        miWeightedDistanceScore          = 0;
        miWeightedSpeedScore             = 0;
        miWeightedAngleAlignmentScore    = 0;
        miWeightedPositionAlignmentScore = 0;
        mfLowestSpeedThisPark            = rw::math::fpu::MAX_FLOAT;   // flt_8201442C
        mePowerParkOutcome               = E_PPO_TO_BE_DETERMINED;
        mfTimeUntilDisplayOutcome        = 0.0f;
        mbPowerParkInProgress            = false;
    }

    // X360 0x822A74A0 -- resolve the final power-park outcome once the attempt has settled.
    void PowerParkingManager::DetermineOutcome()
    {
        // Need at least two nearby parked cars, and the player must be well aligned to the kerb
        // (perpendicular distance below the alignment threshold); otherwise the outcome is left
        // undetermined and nothing is scored.
        // 0x822A74B8 `cmplwi 2 ; bge` and 0x822A74D4 `fcmpu f13(+0x80), f0(3.0) ; bge` -> outcome 0.
        // That bge is bc 4,lt: TAKEN on NaN, so a NaN distance is "not aligned" -- the negated
        // compare keeps that (the old `>=` spelling went on to score a NaN park as a SUCCESS).
        // if/else, not an early return: ARTIST keeps the TO_BE_DETERMINED arm right after the two
        // tests (li r11,0 at 0x822A74C0) and shares the outcome store (0x822A7554) with SUCCESS.
        // Two chained tests with the same arm: the XDK lays out ARTIST's bytes (the first test falls
        // through into the zero arm and the second branches back to it) only from this shape; the
        // PS3 build (0x126E10) compiles one `||` condition, and the single-condition spellings here
        // (`||`, `&&` with the arm last, `!(a && b)`) all put the zero arm after the success path.
        if (muNearbyParkedCarCount < 2u)
        {
            mePowerParkOutcome = E_PPO_TO_BE_DETERMINED;
        }
        else if (!(mfClosestPerpendicularDist < KF_MAX_PERPENDICULAR_DISTANCE_FOR_ALIGNMENT))
        {
            mePowerParkOutcome = E_PPO_TO_BE_DETERMINED;
        }
        else
        {
            miOverallRating = miWeightedDistanceScore
                            + miWeightedProximityScore
                            + miWeightedSpeedScore
                            + miWeightedRotationScore
                            + miWeightedPositionAlignmentScore
                            + miWeightedAngleAlignmentScore;

            CGS_ASSERT_AT(miOverallRating >= 0, "miOverallRating >= 0", CGS_ARTIST_UNITY_BRNPOWERPARKINGMANAGER_CPP_FILE, 399);

            if (miOverallRating >= 100)
                miOverallRating = 100;

            // Only promote a still-undetermined attempt to a success (a FAILURE stays a FAILURE).
            if (mePowerParkOutcome == E_PPO_TO_BE_DETERMINED)
                mePowerParkOutcome = E_PPO_SUCCESS;
        }
    }

    // DWARF :420 / :433. No out-of-line symbol: RaceCarEntityModule inlines each as a bare
    // increment of the manager's tally (UpdateTrafficAndRaceCarNearMisses bumps +0x68 per drained
    // near-traffic record, UpdateRaceCarContacts +0x64 per player contact). The entity id is not
    // stored. (PS3 keeps both out of line -- 0x123AE0 / 0x123AF0 -- and its two callers pass the
    // same id the neighbouring NearMissManager call gets.)
    void PowerParkingManager::AddNearTraffic(u32 luEntityId)
    {
        (void)luEntityId;
        ++miNearTrafficCount;
    }

    void PowerParkingManager::AddContactTraffic(u32 luEntityId)
    {
        (void)luEntityId;
        ++miContactTrafficCount;
    }

    // DWARF :451. No out-of-line symbol: ProcessPowerParking inlines it (0x822CE118..0x822CE13C,
    // six stores at +0x6C..+0x80) behind its IsPowerParking test.
    void PowerParkingManager::SetNearbyParkedTrafficData(u32 luNearbyParkedCarCount,
                                                         u32 luNearbyParkedPlayerCount,
                                                         f32 lfClosestDistanceSq,
                                                         f32 lfSecondClosestDistanceSq,
                                                         f32 lfClosestAngleDiff,
                                                         f32 lfClosestPerpendicularDist)
    {
        // PS3 :453 tests the flag here, not in the caller (which calls unconditionally, PS3 :1460).
        if( mbPowerParkInProgress )
        {
            muNearbyParkedCarCount     = luNearbyParkedCarCount;
            muNearbyParkedPlayerCount  = luNearbyParkedPlayerCount;
            mfClosestDistanceSq        = lfClosestDistanceSq;
            mfSecondClosestDistanceSq  = lfSecondClosestDistanceSq;
            mfClosestAngleDiff         = lfClosestAngleDiff;
            mfClosestPerpendicularDist = lfClosestPerpendicularDist;
        }
    }
}

// ============================================================================
// BrnMath::GetPointToInfiniteLineDistance -- X360 0x82540448 (DWARF home Math/BrnMathUtils.cpp,
// locals lLineDir :116, lLineToPoint :120, lfDelta :122, lProjectedPointOnLine :124,
// lPointToProjectedPoint :126, lfDistance :128; its assert names BrnMathUtils.cpp:118,
// li r5, 0x76). Its only caller is CheckVehicleForPowerPark (0x822B2294).
//
// MOVE-WHEN: BrnMathUtils.cpp (declared in BrnMathUtils.h:75) belongs to no lane of the crash
// parity campaign, so the body is homed beside its only caller; move it into BrnMathUtils.cpp
// verbatim when that file is next opened, and delete it here in the same commit.
//
// The projection is NOT divided by |lLineDir|^2: the console takes lfDelta = Dot(lLineDir,
// lLineToPoint) (vmsum3fp128 at 0x82540504) and multiplies straight back (vmaddfp128 at
// 0x82540530). That is the perpendicular distance for a unit direction -- the traffic transform's
// Z row and ActiveRaceCar::GetDirection -- and the console's answer, not a distance, otherwise.
// ============================================================================
// ARTIST's assert names the function's DWARF home (string 0x8207BFF8, li r5, 0x76 at 0x825404CC).
#define CGS_ARTIST_UNITY_BRNMATHUTILS_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Math/BrnMathUtils.cpp"
namespace BrnMath
{
    f32 GetPointToInfiniteLineDistance(Vector3 lPoint, Vector3 lPointOnLine1, Vector3 lPointOnLine2)
    {
        const Vector3 lLineDir = lPointOnLine2 - lPointOnLine1;                     // 0x82540484 vsubfp128

        // 0x825404A8 vmsum3fp128 ; 0x825404B0 vcmpgtfp. against 0.0 (flt_82001CC0) ; bne all-true
        // skips. So a zero-length or NaN direction fires.
        CGS_ASSERT_AT(rw::math::vpu::MagnitudeSquared(lLineDir) > 0.0f, "RwMath::MagnitudeSquared( lLineDir ) > 0.0f",
                      CGS_ARTIST_UNITY_BRNMATHUTILS_CPP_FILE, 118);

        const Vector3 lLineToPoint = lPoint - lPointOnLine1;                         // 0x825404E4 vsubfp128
        const f32 lfDelta = rw::math::vpu::Dot(lLineDir, lLineToPoint);              // 0x82540504 vmsum3fp128
        const Vector3 lProjectedPointOnLine = lLineDir * lfDelta + lPointOnLine1;    // 0x82540530 vmaddfp128
        const Vector3 lPointToProjectedPoint = lProjectedPointOnLine - lPoint;       // 0x82540534 vsubfp128

        // 0x82540538..0x82540568: vmsum3fp128, vrsqrtefp + two Newton steps, x * rsqrt(x), vsel 0 at 0.
        // FLAG (PC-platform, numeric): the rsqrt estimate is de-optimised to std::sqrt (Magnitude).
        const f32 lfDistance = rw::math::vpu::Magnitude(lPointToProjectedPoint);
        return lfDistance;
    }
}
