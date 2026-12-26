// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring_StuntTypes.cpp
// ============================================================================
// Out-of-line method BODIES for the StuntModeScoring per-category "Update*Stunts"
// sub-passes that StuntModeScoring::UpdateStunts fans out to each frame:
//   UpdateAirStunts     (X360 0x8232C640)  -- spin / barrel-roll / air / reverse-takeoff
//   UpdateDriftStunts   (X360 0x8232CAE0)  -- drift
//   UpdateBoostStunts   (X360 0x8232CC18)  -- burnout (boost chain) / boost time
//   UpdateDrivingStunts (X360 0x8232CD70)  -- reverse-driving / handbrake-turn
//
// SHAPE = DecFIGS DWARF
//   (references/DecFIGS/dwarfdump/.../Scoring/BrnStuntModeScoring.cpp:395/476/488/498);
// BODY = X360 pseudocode (work show <addr> --full), reconstructed store-for-store and
// OVERRIDING the DWARF on any conflict. Members + sub-scorer helpers are reached BY NAME
// against the committed StuntModeScoring layout (BrnStuntModeScoring.h) and the committed
// RCEntityActiveRaceCarOutputInterface (BrnRaceCarEntityModuleOutputInterface.h). NO raw
// offset casts: the X360 `this`-relative byte offsets are X360-physical and do NOT line up
// with the logical (minimal-slice) member offsets, so every member is named via its
// semantic role (anchored by the X360 assert strings + the DWARF source-level locals).
//
// SELF-GATE: cl /c (compile only, no link). The four bodies declare-call several sibling
// StuntModeScoring helpers (RegisterStunt / UpdateScore / UpdateStuntRating) that are
// declare-only in the keystone header -- their out-of-line bodies land with this type's
// full TU (BrnStuntModeScoring.cpp). That is fine for the compile gate (no link).
//
// ----------------------------------------------------------------------------
// X360 sub_ -> named-accessor mapping (all on the active-race-car output interface, the
// `lpActiveRaceCarInterface` param; resolved from the DWARF accessor list per method):
//   sub_82310240(itf) -> itf->GetPlayerRaceCarState()      (RaceCarState*, DWARF :406/:467/:482/:493/:501)
//   sub_82310440(out,itf) -> itf->GetPlayerLinearVelocity() (DWARF :443; SIMD return-by-out)
//   sub_82310398(out,itf) -> itf->GetPlayerDirection()      (DWARF :469)
//   sub_823102F0(out,itf) -> itf->GetPlayerPosition()       (DWARF :452)
//   sub_823104E8(out,itf,idx) -> itf->GetCurrentInAirRotations(idx)  (DWARF :408)
//   RCEntit(itf, idx) -> itf->GetBoostOutputInfoN(idx)       (DWARF :490/:491/:492/:494)
//
// K-constants (the X360 flt_82CDB7xx rodata, the BrnStuntModeScoring.cpp anonymous-namespace
// tuning block, BrnStuntModeScoring.cpp:40-71). They have NO committed home yet (the full TU
// owns the canonical anonymous-namespace block), so they are defined file-local below.
// The names are recovered VERBATIM from the PS3 DecFIGS DWARF (BrnGameState:: globals;
// 0x1E15F0/0x1E1F60/0x1E2140/0x1E24E4) -- e.g. KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_AIR,
// _DRIFTING, _OF_BOOST, _PER_BURNOUT_CHAINED, _OF_REVERSING, _PER_HANDBRAKE_TURN.
//
// The MAGNITUDES are now RECOVERED. Each is a direct big-endian f32 read of its flt_ address
// out of the decrypted X360 ARTIST basefile (image VA - 0x82000000 == file offset), and each
// constant's flt_ address was independently cross-checked against the referencing method's own
// asm export (0x8232C640 / 0x8232CAE0 / 0x8232CC18 / 0x8232CD70 each reference the
// flt_ set attributed to it below). The per-constant comments carry the VA each value came
// from. When the full BrnStuntModeScoring.cpp is reconstructed it owns the canonical block --
// delete these and let the shared anonymous-namespace constants resolve.
// ----------------------------------------------------------------------------

#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// The four bodies dereference the WorldStuntAction / PowerParkResultAction-adjacent
// GameStateModuleIO action family + the EStuntType / EActiveRaceCarIndex tags through the
// shared game-action home. (UpdateAirStunts/Drift/Boost/Driving themselves do not consume a
// GameAction, but the TU header is included for parity with the sibling Update* bodies and to
// keep the action types complete when this partial is folded into the full TU.)
#include "GameSource/GameState/BrnGameActions.h"

// Completes ActiveRaceCarOutputInterface (the keystone typedef ->
// BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface): the four bodies
// read the player car BY NAME through its accessors (GetPlayerRaceCarState / IsPlayerInAir /
// GetPlayerActiveRaceCarIndex / GetCurrentInAirRotations / GetPlayerLinearVelocity /
// GetPlayerPosition / GetPlayerDirection / GetBoostOutputInfoN / IsPlayerInReverseGear) and
// dereference the returned RaceCarState (BrnVehicleEvents.h, pulled in transitively) +
// BoostOutputInfo BY NAME.
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

// rw::math::vpu Vector3 vocabulary (operator- / Magnitude / MagnitudeSquared / Dot / Max /
// Abs / Normalize / GetX/Y/Z / IsZero), found by ADL on Vector3. UpdateAirStunts turns the
// player's linear velocity / position / direction / in-air rotations into the scalar gates
// the spin/roll/air ratings need.
#include "rw/math/vpu/vector3_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"      // GetVecFloat_One (KVF_REVERSE_TAKEOFF_MIN_VELOCITY)
#include "rw/math/fpu/scalar_operation.h"   // fpu::IsZero (UpdateDriftStunts, DWARF call list)

#include <cmath>    // std::fabs (abs-spin / abs-roll magnitudes)

namespace BrnGameState
{
    // The StuntModeScoring tunables this split reads (defined once, in DWARF order, in
    // BrnStuntModeScoring_Queries.cpp: BrnStuntModeScoring.cpp:26..71).
    extern f32 KF_STUNT_ATTACK_SCORE_PER_BURNOUT_CHAINED;
    extern f32 KF_STUNT_ATTACK_SCORE_PER_HANDBRAKE_TURN;
    extern f32 KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_AIR;
    extern f32 KF_STUNT_ATTACK_SCORE_PER_SECOND_DRIFTING;
    extern f32 KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_BOOST;
    extern f32 KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_REVERSING;
    extern f32 KF_STUNT_ATTACK_GOOD_SECONDS_OF_AIR;
    extern f32 KF_STUNT_ATTACK_GOOD_DEGREES_SPUN;
    extern f32 KF_STUNT_ATTACK_GOOD_DEGREES_ROLLED;
    extern f32 KF_STUNT_ATTACK_AWESOME_SECONDS_OF_AIR;
    extern f32 KF_STUNT_ATTACK_AWESOME_DEGREES_SPUN;
    extern f32 KF_STUNT_ATTACK_AWESOME_DEGREES_ROLLED;
    extern f32 KF_STUNT_ATTACK_MIN_SPIN_DEGREES;
    extern f32 KF_STUNT_ATTACK_MIN_ROLL_DEGREES;
    extern f32 KF_STUNT_ATTACK_MIN_AIR_TIME;
    extern f32 KF_STUNT_ATTACK_MIN_DRIFT_TIME;
    extern f32 KF_STUNT_ATTACK_MIN_BOOST_TIME;
    extern f32 KF_STUNT_ATTACK_JUMP_REPETITION_RADIUS;
    extern f32 KF_STUNT_ATTACK_REVERSE_TAKEOFF_SCORE_MULTIPLIER;
    extern f32 KF_TIME_WITHOUT_STUNT_TO_LOSE_COMBO;
    extern f32 KF_MIN_SPEED_FOR_REVERSING_STUNT;
    extern f32 KF_HANDBRAKE_TURN_MIN_ANGLE;

    namespace
    {
        // --- StuntModeScoring tuning constants (BrnStuntModeScoring.cpp:40-71 anon ns) -------
        // Names are DWARF-attested; magnitudes are RECOVERED from the X360 rodata (see the file
        // header for the read method). Each trailing comment names the VA the value was read at.

        // Air / spin / barrel-roll rating thresholds (UpdateAirStunts).
        // NB: names recovered VERBATIM from the PS3 DecFIGS DWARF (BrnGameState:: globals;
        // 0x1E15F0 UpdateAirStunts) -- they replace the round-1 role-guessed spellings.
        // NB (not a transcription slip): the roll GATE (180) is above the roll "good" target
        // (160), so any roll that clears the gate is already at least "good" -- barrel rolls are
        // rated GOOD at one half-revolution past the gate and AWESOME at 320 degrees. Both values
        // re-read from the image; the spin triple (45/80/160) is ordered the way you would expect.

        // Drift (UpdateDriftStunts).

        // Boost / burnout (UpdateBoostStunts).

        // Driving / reverse / handbrake (UpdateDrivingStunts).
        // The reverse-gear cap is NEGATIVE (-25): the gate is `mfSpeedMPH < -25.0f`, i.e. the
        // car must be travelling backwards faster than 25 mph, which is why the signed speed is
        // compared with `<` rather than a magnitude with `>`.

        // Reverse-takeoff direction test (UpdateAirStunts; the X360 VMX block normalises the
        // player velocity, then dots it with the car forward direction and compares vs a cos
        // threshold). The DWARF spells these as the VecFloat KVF_REVERSE_TAKEOFF_* constants.
        // Both are splatted by static initialisers: the |v| gate from the integer splat 1
        // converted to float, the cos gate from the rodata float -0.3. So a takeoff only counts
        // as reversed when the car moves at >= 1 m/s and its velocity is more than ~107 degrees
        // away from the way it faces.
        // DWARF BrnStuntModeScoring.cpp:70/:71, `VecFloat` each (not const). ARTIST's dynamic initialisers: 0x82C4CC48 builds the
        // splat 1.0f from the integer 1 (`vspltisw 1 ; vcfsx 0`, GetVecFloat_One, dest 0x82FADAF0); 0x82C4CC60 splats
        // flt_82020A80 (-0.3, dest 0x82FADC30). UpdateAirStunts is their only reader (lvx 0x8232C740 / 0x8232C7D0).
        rw::math::vpu::VecFloat KVF_REVERSE_TAKEOFF_MIN_VELOCITY = rw::math::vpu::GetVecFloat_One();   // min |v| (m/s)
        rw::math::vpu::VecFloat KVF_REVERSE_TAKEOFF_COS_MAX_ANGLE( -0.3f );                           // cos gate

        // Landing-pass "still rotating" gate (X360 flt_82020B30 splat fed to vcmpgtfp on the
        // X lane of GetCurrentInAirRotations). NOT a KF tuning constant -- it is FLT_EPSILON
        // (1.1920929e-07), the same near-zero dead-band the sibling RwMathFPU::IsZero checks use.
        // KF_STILL_ROTATING_RATE_THRESHOLD: the literal 1.1920929e-07f at its uses (no DWARF name)
    }

    typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface
        ActiveRaceCarOutputInterface;
    typedef BrnPhysics::Vehicle::RaceCarState RaceCarState;

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateAirStunts  (X360 0x8232C640)
    // ------------------------------------------------------------------------
    // Rates the in-air portion of a stunt: while the player is airborne with throttle/air
    // time over the gate, awards AIR score and tracks the spin/roll the player has racked
    // up; on the takeoff edge it runs the reverse-takeoff bonus test and the jump-repetition
    // (already-jumped-here) check; on landing it commits the spin/roll ratings.
    //
    // X360 control flow (asm at 0x8232C640):
    //   if ( IsPlayerInAir() && GetPlayerRaceCarState()->mfTimeInAir > KF_STUNT_ATTACK_MIN_AIR_TIME
    //        && RegisterStunt() )
    //   {
    //       if ( !mbWasInAirLastFrame )            // takeoff edge -- once per jump
    //       {
    //           mbWasInAirLastFrame = true;
    //           // reverse-takeoff test: normalise the player velocity, compare |v| vs the
    //           // KVF_REVERSE_TAKEOFF_MIN_VELOCITY gate, then dot(unitVel, playerDir) vs
    //           // KVF_REVERSE_TAKEOFF_COS_MAX_ANGLE -- if a reverse takeoff, set the
    //           // REVERSE_TAKEOFF bit in muStuntTypesInProgress.
    //           UpdateScore(AIR, takeoffMult*KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_AIR*KF_STUNT_ATTACK_MIN_AIR_TIME)
    //           // jump-repetition: for each Vector3 in mRecentJumpSet, if the player is within
    //           // KF_STUNT_ATTACK_JUMP_REPETITION_RADIUS of it, this jump is a repeat -> clear
    //           // the per-jump valid flag and set the repetition-error bit; else Push() it.
    //       }
    //       UpdateScore(AIR, takeoffMult*KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_AIR*airTime)   // per-frame air score
    //       UpdateStuntRating(AIR, airTime, GOOD_SECONDS_OF_AIR, AWESOME_SECONDS_OF_AIR)
    //       lbReturn = true;
    //   }
    //   else mbWasInAirLastFrame = false;
    //   // landing pass: read the accumulated in-air rotations, fold in any leftover, and if
    //   // the abs spin / abs roll cleared their gates, rate + score SPIN / BARREL_ROLL.
    //
    // The "takeoffMult" is KF_STUNT_ATTACK_REVERSE_TAKEOFF_SCORE_MULTIPLIER when the
    // REVERSE_TAKEOFF bit is set in muStuntTypesInProgress, else 1.0 (X360 ternary on bit 14).
    bool StuntModeScoring::UpdateAirStunts(f32 lfSimTimeStep,
                                           const ActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
    {
        bool lbStunting = false;

        if (lpActiveRaceCarInterface->IsPlayerInAir()
            && lpActiveRaceCarInterface->GetPlayerRaceCarState()->mfTimeInAir > KF_STUNT_ATTACK_MIN_AIR_TIME
            && RegisterStunt())
        {
            if (!mbWasInAirLastFrame)
            {
                mbWasInAirLastFrame = true;

                // A take-off away from the way the car faces is a reverse take-off.
                Vector3 lUnitVelocity = lpActiveRaceCarInterface->GetPlayerLinearVelocity();
                VecFloat lvfVelocity = rw::math::vpu::Magnitude(lUnitVelocity);
                if (lvfVelocity >= KVF_REVERSE_TAKEOFF_MIN_VELOCITY)
                {
                    lUnitVelocity /= lvfVelocity;
                    if (rw::math::vpu::Dot(lpActiveRaceCarInterface->GetPlayerDirection(), lUnitVelocity)
                        <= KVF_REVERSE_TAKEOFF_COS_MAX_ANGLE)
                    {
                        muStuntTypesInProgress |= (1u << E_STUNT_TYPE_REVERSE_TAKEOFF);
                    }
                }

                UpdateScore(GetTakeOffMultiplier() * KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_AIR * KF_STUNT_ATTACK_MIN_AIR_TIME,
                            E_STUNT_TYPE_AIR, false);

                // A jump from a place already jumped from is not valid.
                Vector3 lPlayerPosition = lpActiveRaceCarInterface->GetPlayerPosition();
                for (s32 liJumpSetIndex = 0; liJumpSetIndex < mRecentJumpSet.GetLength(); ++liJumpSetIndex)
                {
                    f32 lfDistSq = rw::math::vpu::MagnitudeSquared(mRecentJumpSet[liJumpSetIndex] - lPlayerPosition);
                    if (lfDistSq <= KF_STUNT_ATTACK_JUMP_REPETITION_RADIUS * KF_STUNT_ATTACK_JUMP_REPETITION_RADIUS)
                    {
                        mbValidStunt = false;
                        muStuntTypesInProgress |= 0x40000u;
                    }
                }

                if (mbValidStunt)
                {
                    mRecentJumpSet.Push(&lPlayerPosition);
                }
            }

            f32 lfAirTime = lpActiveRaceCarInterface->GetPlayerRaceCarState()->mfTimeInAir;
            UpdateScore(GetTakeOffMultiplier() * KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_AIR * lfSimTimeStep, E_STUNT_TYPE_AIR, false);
            UpdateStuntRating(E_STUNT_TYPE_AIR, lfAirTime, KF_STUNT_ATTACK_GOOD_SECONDS_OF_AIR, KF_STUNT_ATTACK_AWESOME_SECONDS_OF_AIR);
            lbStunting = true;
        }
        else
        {
            mbWasInAirLastFrame = false;
        }

        // Spins (y) and barrel rolls (z): the largest turn of the jump so far.
        Vector3 lCurrentRotation =
            lpActiveRaceCarInterface->GetCurrentInAirRotations(lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex());
        if (!rw::math::vpu::IsZero(lCurrentRotation))
        {
            Vector3 lAbsCurrentRotation = rw::math::vpu::Max(rw::math::vpu::Abs(lCurrentRotation), mStuntRollInProgress);
            mStuntRollInProgress = lAbsCurrentRotation;

            f32 lfAbsSpin = rw::math::fpu::Abs(lAbsCurrentRotation.Y().GetFloat());
            f32 lfAbsRoll = rw::math::fpu::Abs(lAbsCurrentRotation.Z().GetFloat());

            if (lfAbsSpin > KF_STUNT_ATTACK_MIN_SPIN_DEGREES && RegisterStunt())
            {
                UpdateStuntRating(E_STUNT_TYPE_SPIN, lfAbsSpin, KF_STUNT_ATTACK_GOOD_DEGREES_SPUN, KF_STUNT_ATTACK_AWESOME_DEGREES_SPUN);
                UpdateScore(0.0f, E_STUNT_TYPE_SPIN, false);
            }

            if (lfAbsRoll > KF_STUNT_ATTACK_MIN_ROLL_DEGREES && RegisterStunt())
            {
                UpdateStuntRating(E_STUNT_TYPE_BARREL_ROLL, lfAbsRoll, KF_STUNT_ATTACK_GOOD_DEGREES_ROLLED, KF_STUNT_ATTACK_AWESOME_DEGREES_ROLLED);
                UpdateScore(0.0f, E_STUNT_TYPE_BARREL_ROLL, false);
            }

            lbStunting |= ((muStuntTypesInProgress & (1u << E_STUNT_TYPE_SPIN)) ? true : false) ||
                          ((muStuntTypesInProgress & (1u << E_STUNT_TYPE_BARREL_ROLL)) ? true : false);
        }

        return lbStunting;
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateDriftStunts  (X360 0x8232CAE0)
    // ------------------------------------------------------------------------
    // Rates the player drift. While a drift is ongoing the latch holds; when the drift value
    // returns to ~0 the latch clears. If the in-progress drift time cleared the gate, awards
    // DRIFT score (with a one-shot threshold award the first frame the DRIFT bit is unset).
    //
    // X360 control flow (asm at 0x8232CAE0):
    //   lpPlayerRC = GetPlayerRaceCarState();  CGS_ASSERT(lpPlayerRC, "lpPlayerRC")
    //   if ( mbInitialDriftOngoing && !IsZero(lpPlayerRC->mfTimeDrifting) ) return false;
    //   mbInitialDriftOngoing = false;
    //   if ( lpPlayerRC->mfTimeDrifting <= KF_STUNT_ATTACK_MIN_DRIFT_TIME
    //        || !RegisterStunt() ) return false;
    //   if ( (muStuntTypesInProgress & (1<<E_STUNT_TYPE_DRIFT)) == 0 )       // first drift frame
    //       UpdateScore(DRIFT, KF_STUNT_ATTACK_SCORE_PER_SECOND_DRIFTING * KF_STUNT_ATTACK_MIN_DRIFT_TIME)
    //   UpdateScore(DRIFT, KF_STUNT_ATTACK_SCORE_PER_SECOND_DRIFTING * lfSimTimeStep)
    //   return true;
    bool StuntModeScoring::UpdateDriftStunts(f32 lfSimTimeStep,
                                             const ActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
    {
        const RaceCarState* lpPlayerRC = lpActiveRaceCarInterface->GetPlayerRaceCarState();
        CGS_ASSERT_AT(lpPlayerRC != NULL, "lpPlayerRC", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnStuntModeScoring.cpp", 896);

        // The drift clock is RaceCarState::mfTimeDrifting (+0x400 of the state the getter returns),
        // the physics' own drifting timer -- NOT mfInProgressDriftTime (+0x428), the
        // stunt-offence copy the event record carries.
        // DWARF's call list names rw::math::fpu::IsZero (the scalar form, EPSILON tolerance: ARTIST
        // 0x8232CB48 / 0x8232CB58 compare against +-1.1920929e-07 at 0x82020B30 / 0x82002514).
        if (mbInitialDriftOngoing)
        {
            // While a drift is still running (drift value not yet back to ~0), hold off.
            if (!rw::math::fpu::IsZero(lpPlayerRC->mfTimeDrifting))
            {
                return false;
            }
        }
        mbInitialDriftOngoing = false;

        // `ble` skips on less-equal OR unordered, so only a clock strictly past the gate scores.
        if (!(lpPlayerRC->mfTimeDrifting > KF_STUNT_ATTACK_MIN_DRIFT_TIME) || !RegisterStunt())
        {
            return false;
        }

        if ((muStuntTypesInProgress & (1u << E_STUNT_TYPE_DRIFT)) == 0u)
        {
            // First frame this drift scores -- the threshold catch-up award.
            UpdateScore(KF_STUNT_ATTACK_SCORE_PER_SECOND_DRIFTING * KF_STUNT_ATTACK_MIN_DRIFT_TIME,
                        E_STUNT_TYPE_DRIFT, true);
        }
        UpdateScore(KF_STUNT_ATTACK_SCORE_PER_SECOND_DRIFTING * lfSimTimeStep, E_STUNT_TYPE_DRIFT, true);
        return true;
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateBoostStunts  (X360 0x8232CC18)
    // ------------------------------------------------------------------------
    // Rates the boost output: a freshly-completed boost chain awards BURNOUT score scaled by
    // the chain length; otherwise an in-air boost over the min-boost-time gate awards BOOST
    // score (with a one-shot threshold award the first frame the BOOST bit is unset).
    //
    // X360 control flow (asm at 0x8232CC18):
    //   const BoostOutputInfo* lpBoost = GetBoostOutputInfoN(GetPlayerActiveRaceCarIndex());
    //   if ( lpBoost->mbWasChainJustCompleted && RegisterStunt() )
    //   {
    //       UpdateScore(BURNOUT, lpBoost->muNumChained * KF_STUNT_ATTACK_SCORE_PER_BURNOUT_CHAINED)
    //       return true;
    //   }
    //   else if ( lpBoost->mbIsBoosting
    //             && GetPlayerRaceCarState()->mfTimeBoosting > KF_STUNT_ATTACK_MIN_BOOST_TIME
    //             && RegisterStunt() )
    //   {
    //       if ( (muStuntTypesInProgress & (1<<E_STUNT_TYPE_BOOST)) == 0 )
    //           UpdateScore(BOOST, KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_BOOST * KF_STUNT_ATTACK_MIN_BOOST_TIME)
    //       UpdateScore(BOOST, KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_BOOST * lfSimTimeStep)
    //       return true;
    //   }
    //   return false;
    //
    // NOTE: the dossier's `*(... + 6)` / `*(... >> 32)` / `HIDWORD(v7)+12` are the X360
    // 64-bit-register artifacts of the SAME BoostOutputInfo* load: byte +6 == the 7th bool
    // (mbWasChainJustCompleted) and +12 == muNumChained (first non-bool after the 12 bools).
    // Reached BY NAME here.
    //
    // ⛔ THE SECOND-ARM GATE IS mbIsBoosting (byte +0), NOT mbIsInAir (byte +1) -- this is
    // THE "boost does not keep the combo alive" defect, and the round-1 draft read the wrong
    // byte off IDA's `*(... >> 32)` 64-bit-register artifact rather than off the asm.
    // The asm is unambiguous: 0x8232CCBC `bl RCEntit` then 0x8232CCC0 `lbz r11, 0(r3)` --
    // byte OFFSET ZERO of the returned BoostOutputInfo, which the committed layout
    // (BrnRaceCarEntityModuleOutputInterface.h:74) names mbIsBoosting. (The first arm's
    // `lbz r11, 6(r3)` at 0x8232CC48 is the +6 bool, mbWasChainJustCompleted -- the two
    // loads are a byte apart in the same struct and pin each other.) The sibling consumer
    // BrnChallengeManager_wB_05.cpp:90 reads the same field off the same accessor and
    // annotates it "X360 lbz +0 (mbIsBoosting)".
    //
    // ⚠ WHY THE WRONG BYTE MADE THE WHOLE ARM DEAD, not merely narrow. The paired term
    // `GetPlayerRaceCarState()->mfTimeBoosting > 0.01` is fed from the physics boost lane
    // (RaceCarState.mfTimeBoosting @1048 <- VehiclePhysics
    // mvSideForceMag_TimeBoosting_TimeSinceLastBoostKick_CurrentBoostKickTime.y, published by
    // BrnVehicleOutputInterface_UpdateRaceCarState.cpp:297), and VehiclePhysics::UpdateBoost
    // only ACCUMULATES that lane on the `lbApply` path, which requires BOTH rear wheels on
    // the ground -- every other path executes `lrBoost.y = 0.0f`
    // (VehiclePhysics.cpp:2344). So "in the air" and "mfTimeBoosting > 0" are MUTUALLY
    // EXCLUSIVE by construction: `mbIsInAir && mfTimeBoosting > 0.01f` can never be true, the
    // BOOST arm never fired once, and RegisterStunt() was never reached from boosting.
    //
    // ⓘ WHY THAT IS THE COMBO BUG. RegisterStunt (0x82313370) is what sets
    // mbStuntInProgress, and UpdateCombo (0x82320FF0) holds the combo-loss countdown at zero
    // for exactly that reason: `if (mbStuntInProgress || HasAnyPendingScore())
    // mfTimeSinceLastStunt = 0.0f;` else it accumulates toward
    // KF_TIME_WITHOUT_STUNT_TO_LOSE_COMBO (5 s) and calls EndCombo. UpdateCombo takes no
    // boost input of its own (its X360 signature is (this, delta) -- verified: the asm at
    // 0x82320FF0 touches only f1 and `this`), so THIS gate is the console's entire
    // "USE BOOST TO LINK STUNTS" mechanism: boosting re-registers a BOOST stunt every frame,
    // which pins mfTimeSinceLastStunt at 0 and holds the chain open.
    bool StuntModeScoring::UpdateBoostStunts(f32 lfSimTimeStep,
                                             const ActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
    {
        if (lpActiveRaceCarInterface->GetBoostOutputInfo().mbWasChainJustCompleted && RegisterStunt())
        {
            UpdateScore(static_cast<f32>(lpActiveRaceCarInterface->GetBoostOutputInfo().muNumChained)
                            * KF_STUNT_ATTACK_SCORE_PER_BURNOUT_CHAINED,
                        E_STUNT_TYPE_BURNOUT, true);
            return true;
        }
        else if (lpActiveRaceCarInterface->GetBoostOutputInfo().mbIsBoosting
                 && lpActiveRaceCarInterface->GetPlayerRaceCarState()->mfTimeBoosting
                        > KF_STUNT_ATTACK_MIN_BOOST_TIME
                 && RegisterStunt())
        {
            if ((muStuntTypesInProgress & (1u << E_STUNT_TYPE_BOOST)) == 0u)
            {
                UpdateScore(KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_BOOST * KF_STUNT_ATTACK_MIN_BOOST_TIME,
                            E_STUNT_TYPE_BOOST, true);
            }
            UpdateScore(KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_BOOST * lfSimTimeStep, E_STUNT_TYPE_BOOST, true);
            return true;
        }
        else
        {
            return false;
        }
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateDrivingStunts  (X360 0x8232CD70)
    // ------------------------------------------------------------------------
    // Rates two ground-driving stunts: driving in reverse gear under the speed cap awards
    // REVERSE_DRIVING score; a handbrake turn past the min angle awards HANDBRAKE_TURN score
    // (a one-shot flat award the first frame the HANDBRAKE_TURN bit is unset).
    //
    // X360 control flow (asm at 0x8232CD70):
    //   lbReverse = GetPlayerActiveRaceCarIndex() != -1 && !<reverse-takeoff-block-flag>
    //   if ( lbReverse && GetPlayerRaceCarState()->mfSpeedMPH < KF_MIN_SPEED_FOR_REVERSING_STUNT
    //        && RegisterStunt() )
    //   {
    //       UpdateScore(REVERSE_DRIVING, KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_REVERSING * lfSimTimeStep)
    //       return true;
    //   }
    //   else if ( GetPlayerRaceCarState()->mfInProgressHandbreakTurnAngle >= KF_HANDBRAKE_TURN_MIN_ANGLE
    //             && RegisterStunt() )
    //   {
    //       if ( (muStuntTypesInProgress & (1<<E_STUNT_TYPE_HANDBRAKE_TURN)) != 0 )
    //           UpdateScore(HANDBRAKE_TURN, 0.0f)                 // already counted -- no double award
    //       else
    //           UpdateScore(HANDBRAKE_TURN, KF_STUNT_ATTACK_SCORE_PER_HANDBRAKE_TURN)
    //       return true;
    //   }
    //   return false;
    //
    // X360 detail: the reverse predicate gates on the active player index being set AND a
    // per-car interface flag at the (player-indexed) RaceCarState block being clear -- reached
    // here via IsPlayerInReverseGear() (the named accessor that owns that test). The reverse
    // speed cap reads the player RaceCarState's signed mfSpeedMPH (+972), not mfMaxSpeedMPH (+976):
    // a maximum never goes below -25, so the reverse-driving stunt could never score.
    bool StuntModeScoring::UpdateDrivingStunts(f32 lfSimTimeStep,
                                               const ActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
    {
        bool lbResult;

        // The player's RaceCarState is fetched inside each gate, as the console does.
        if (lpActiveRaceCarInterface->IsPlayerInReverseGear()
            && lpActiveRaceCarInterface->GetPlayerRaceCarState()->mfSpeedMPH < KF_MIN_SPEED_FOR_REVERSING_STUNT
            && RegisterStunt())
        {
            UpdateScore(KF_STUNT_ATTACK_SCORE_PER_SECOND_OF_REVERSING * lfSimTimeStep,
                        E_STUNT_TYPE_REVERSE_DRIVING, true);
            lbResult = true;
        }
        // `fcmpu` + `blt` skips the arm, so an unordered angle still qualifies: `!(a < min)`.
        else if (!(lpActiveRaceCarInterface->GetPlayerRaceCarState()->mfInProgressHandbreakTurnAngle
                       < KF_HANDBRAKE_TURN_MIN_ANGLE)
                 && RegisterStunt())
        {
            if ((muStuntTypesInProgress & (1u << E_STUNT_TYPE_HANDBRAKE_TURN)) == 0u)
            {
                UpdateScore(KF_STUNT_ATTACK_SCORE_PER_HANDBRAKE_TURN, E_STUNT_TYPE_HANDBRAKE_TURN, true);
            }
            else
            {
                UpdateScore(0.0f, E_STUNT_TYPE_HANDBRAKE_TURN, true);
            }
            lbResult = true;
        }
        else
        {
            lbResult = false;
        }

        return lbResult;
    }
}
