// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring_UpdatePass.cpp
// ============================================================================
// Out-of-line method BODIES for the StuntModeScoring per-frame "update pass" group.
//
//   LANDED (compiling bodies -- reconstructed store-for-store from each method's X360 dossier):
//     Update              (X360 0x82340B40)
//     UpdateStunts        (X360 0x82338908)
//     UpdateScore         (X360 0x823212D8)   [now bodied: deps grew the +0x1B0 hit-counter
//                                              array maStuntTypeScoreCount[18] + mStuntTypeInfo[18]]
//     UpdateBufferedScore (X360 0x8232C118)   [now bodied: deps grew the +0x22BD flag
//                                              mbStuntInfoEventPending + homed TidyStuntScore +
//                                              MultiplierOutInfo; CalculateMultiplier called BY NAME]
//     UpdateScores        (X360 0x82338A98)   [now bodied: home decl RECONCILED to carry the output
//                                              interface (the player-active gate); call-site 0x82340B40
//                                              proved r4=interface, f1=delta]
//     PreWorldUpdate      (X360 0x823446F8)   [now bodied: home decl RECONCILED to a single
//                                              CgsModule::VariableEventQueue<13312,16>* arg (no
//                                              interface/delta); drains mbStuntInfoEventPending into
//                                              the queue via AddEvent(&payload, 21, 8)]
//
// SHAPE = DecFIGS DWARF; BODY = X360 pseudocode/asm (overrides DWARF on conflict). Members are
// accessed BY NAME against the committed StuntModeScoring layout (BrnStuntModeScoring.h) and the
// committed output interface (the active-race-car interface accessors) -- no raw offset casts.
//
// OFFSET -> NAMED-MEMBER MAP (the Construct/ClearData/UpdateBufferedScore asm pin the real byte
// offsets; the committed home's declared member ORDER is authoritative for naming):
//   this+0x10 miCurrentScore   this+0x14 miTargetScore
//   this+0x18 mfPendingNonGuaranteedScore   this+0x1C mfPendingGuaranteedScore
//   this+0x20 mfComboScore     this+0x24 miComboMultiplier
//   this+0x28 mbStuntModeActive  this+0x29 mbStuntInProgress  this+0x2A mbComboInProgress
//   this+0x2B mbValidStunt       this+0x2C mbWasInAirLastFrame this+0x2D mbInitialDriftOngoing
//   this+0x2E mbTimeLimitExpired this+0x2F mbTimeUpMessageSent this+0x30 mbPlayerCarCrashing
//   this+0x40 mStuntRollInProgress  this+0x50 muStuntTypesInProgress  this+0x54 muAwesomeStuntTypesInProgress
//   this+0x58 mfTimeSinceLastStunt  this+0x5C mfSpeedMPHBeforeCrashing  this+0x60 mfTimeDelayBeforeModeEnd
//   this+0x64 mbRecentStunt   this+0x68 mRecentStunt (StuntInfo: muStuntTypes@+0,
//             muAwesomeStuntTypes@+4, miStuntScore@+8, miStuntMultiplier@+0xC, muFlatSpins@+0x10,
//             muBarrelRolls@+0x12)  => +0x68/0x6C/0x70/0x74/0x78/0x7A
//   this+0x8C mfPendingScoreTimer
//   this+0x90 mStuntTypeInfo[0] (16-byte stride; mfTimeActive +0, mfTimeSinceLast +4, mfScore +8,
//             mbActive +0xC -> +0x9C for [0])
//   this+0x1B0 maStuntTypeScoreCount[0] (4-byte stride; per-stunt-type hit counter)
//   this+0x22BD mbStuntInfoEventPending
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnStuntModeScoring.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"
#include "GameSource/GameState/BrnGameActions.h"   // GameStateModuleIO action types (group include)
#define CGS_ARTIST_FILE_BRNRACECARENTITYMODULEOUTPUTINTERFACE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
// Completes the output-interface typedef (StuntModeScoring::ActiveRaceCarOutputInterface ==
// BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface): UpdateStunts dereferences
// it BY NAME (GetPlayerActiveRaceCarIndex / IsPlayerCarActive / IsPlayerCarCrashing /
// GetRaceCarState->mb...). This transitively pulls the complete RaceCarState (BrnVehicleEvents.h)
// so the per-car physics flags are named.
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

// rw::math::vpu Vector3 lane vocabulary (GetY/GetZ + the SetZero member): UpdateBufferedScore reads
// the spin (Y, VMX lane 1) and barrel-roll (Z, VMX lane 2) lanes of mStuntRollInProgress and zeroes
// the whole accumulator on bank. Matches the sibling Update* bodies (BrnStuntModeScoring_StuntTypes.cpp).
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/fpu/scalar_operation.h"                 // fpu::Max<float> (UpdateScore, DWARF call list)

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [stunt] the per-award witness rung
#include <cstdlib>                                          // getenv (BRN_STUNT_DIAG)

// PreWorldUpdate drains the pending stunt-info HUD event into the per-frame output-action queue
// (CgsModule::VariableEventQueue<13312,16>); it calls AddEvent BY NAME, so the full template
// definition is needed here (the keystone only forward-declares it for the decl).
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"

namespace BrnGameState
{
    // The StuntModeScoring tunables this split reads (defined once, in DWARF order, in
    // BrnStuntModeScoring_Queries.cpp: BrnStuntModeScoring.cpp:26..71).
    extern f32 KF_STUNT_ATTACK_SCORE_PER_DEGREE_SPUN;
    extern f32 KF_STUNT_ATTACK_SCORE_PER_DEGREE_ROLLED;
    extern f32 KF_STUNT_ATTACK_REVERSE_TAKEOFF_SCORE_MULTIPLIER;
    extern f32 KF_PENDING_SCORE_TIMER_NOT_STARTED;
    extern f32 KF_PENDING_SCORE_PENDING_TIME;
    extern f32 KF_STUNT_TYPE_REPETITION_SCORE_FALLOFF;
    extern f32 KF_STUNT_TYPE_BOOST_REPETITION_SCORE_FALLOFF;
    extern f32 KF_STUNT_TYPE_MINIMUM_LEVEL;

    // The literal-pool and shared constants UpdateBufferedScore / UpdateScore read (flt_82001CC0 and
    // flt_82001C98 are the plain literals 0.0f / 1.0f at their uses: file-local named copies (the former
    // KF_ZERO / KF_ONE, which DWARF does not list) kept the XDK from pooling them like ARTIST, which holds 0.0
    // in a float register across UpdateScore's asserts; flt_82001DA0, flt_8202616C, flt_82004920).
    namespace
    {
        // UpdateBufferedScore flat-spin / barrel-roll banking constants.
        // (the floor-rounding bias 0.5, flt_82001DA0, is a plain literal at its two uses: DWARF lists no such constant)
        // KF_FLAT_SPIN_DEGREES_PER_SPIN: the literal 0.0055555557f at its uses (no DWARF name)
        // flt_82004920 is 0x3B360B61 == 1/360, NOT 1/2. A prior draft asserted "== 1/2" and set
        // 0.5f, which would have counted six barrel rolls where the console counts one. The
        // divisor pair is asymmetric on purpose: the spin lane counts one flat spin per HALF
        // revolution (1/180) while the roll lane counts one barrel roll per FULL revolution
        // (1/360). Both loads are lane-pinned in the asm -- 0x8232C2EC feeds flt_8202616C to the
        // Y/spin lane (vspltw v0,v0,1) and 0x8232C41C feeds flt_82004920 to the Z/roll lane
        // (vspltw v0,v0,2) -- so the two are not interchangeable.
        // KF_BARREL_ROLL_DEGREES_PER_ROLL: the literal 0.0027777778f at its uses (no DWARF name)

    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::Update  (X360 0x82340B40)
    // ------------------------------------------------------------------------
    // The mode's per-frame entry point. Asserts the mode is active, clears every per-category
    // "scored this frame" flag (mStuntTypeInfo[i].mbActive) for the frame, runs the two sub-passes
    // (UpdateStunts re-rates the categories, UpdateScores banks/combos), then ticks the end-of-mode
    // delay timer -- force-zeroing it the instant the player car is crashing.
    //
    // X360 (0x82340B40): the flag-clear loop runs r11=18 iterations at stride 0x10 starting at
    // this+0x9C (== mStuntTypeInfo[0].mbActive), clearing mbActive for indices 0..17. The committed
    // home grew mStuntTypeInfo to [18] (per these asm bounds), so the literal 18 is faithful.
    //
    // NOTE on UpdateScores: the X360 call site is UpdateScores(this, a2=interface, a7=delta) -- it
    // passes the output interface. The home declaration has now been RECONCILED to carry it
    // (UpdateScores(f32, const ActiveRaceCarOutputInterface*)), so Update threads lpRaceCar through
    // and UpdateScores' player-active gate is faithful (its body is bodied below).
    void StuntModeScoring::Update(const ActiveRaceCarOutputInterface* lpRaceCar, f32 lfDelta)
    {
        CGS_ASSERT_AT(mbStuntModeActive, "mbStuntModeActive", CGS_ARTIST_FILE, 184);

        // Clear the per-category "scored this frame" flag for every stunt category (asm: 18 wide).
        for (s32 liType = 0; liType < 18; ++liType)
        {
            mStuntTypeInfo[liType].mbActive = false;
        }

        UpdateStunts(lpRaceCar, lfDelta);   // ARTIST 0x82340BBC: r4 = interface, f1 = delta
        UpdateScores(lpRaceCar, lfDelta);   // reconciled sig now carries the interface (player-active gate)

        // Tick down the end-of-mode delay; a crashing player car collapses it to zero immediately.
        if (mfTimeDelayBeforeModeEnd > 0.0f)
        {
            // The countdown is the fall-through arm (ARTIST 0x82340BEC bne -> the zero store).
            if (!mbPlayerCarCrashing)
            {
                mfTimeDelayBeforeModeEnd -= lfDelta;
            }
            else
            {
                mfTimeDelayBeforeModeEnd = 0.0f;
            }
        }

    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateStunts  (X360 0x82338908)
    // ------------------------------------------------------------------------
    // The stunt-detection sub-pass. Only runs while the player car is active. If the player car is
    // in a "disturbed" state this frame (mbPlayerCarCrashing was set last frame, or the car is
    // crashing / fatally crashing), it abandons the in-progress stunt (clears mbValidStunt)
    // and ends the combo; otherwise it runs the four category detectors
    // (air / drift / boost / driving) and folds their "valid" results into mbStuntInProgress.
    //
    // X360 (0x82338908):
    //   * v6 = *(a2+10328)  -> GetPlayerActiveRaceCarIndex()  (shared <8 count assert)
    //   * v8 = *(a2+10336)  -> IsPlayerCarActive()            (only read when index != -1)
    //   * v9  = *(1120*v6 + a2 + 0x77A) -> GetRaceCarState(v6)->mbCrashing         (element +0x44A;
    //     maRaceCarStates sits at interface +0x330, so 0x77A - 0x330 == +0x44A)
    //   * *(a2+10464)                  -> IsPlayerCarCrashing() (player-level bool ORed in)
    //   * v10 = *(1120*v6 + a2 + 0x77B) -> GetRaceCarState(v6)->mbIsFatalyCrashing (element +0x44B)
    //   * disturbed = mbPlayerCarCrashing(last frame, *(v5+48)) || (v9 || *(a2+10464) || v10).
    //   * disturbed branch: *(v5+43)=0 (mbValidStunt=false) then the vtable slot +0x20 call, which
    //     is EndCombo (slot 8 of the StuntModeScoring vtable, dumped from the image).
    //   * else branch: v7 = UpdateAirStunts | UpdateDriftStunts | UpdateBoostStunts | UpdateDrivingStunts.
    //   * tail: *(v5+48) = disturbed (mbPlayerCarCrashing); *(v5+41) = mbStuntInProgress & v7.
    //
    // FLAGs (LEDGER-ONLY method -- no DWARF signature; best-effort per the committed home):
    //   (1) *(a2+10464) modelled as IsPlayerCarCrashing() from the crash/disturbance semantics; the
    //       exact interface field at +10464 was not offset-walked. Re-confirm vs the asm.
    void StuntModeScoring::UpdateStunts(const ActiveRaceCarOutputInterface* lpRaceCar, f32 lfDelta)
    {
        // The PS3 Update holds this pass inline with the DWARF locals lbStunting (cpp:190) and
        // lbPlayerCarCrashing (cpp:194). The interface predicates are header-inline: ARTIST
        // 0x82338924..0x823389DC tests IsPlayerCarActive, then IsPlayerCarCrashing (+0x77A),
        // IsPlayerWrecked (+0x28E0) and IsPlayerCarFatalyCrashing (+0x77B) into one bool.
        if (lpRaceCar->IsPlayerCarActive())
        {
            bool lbStunting = false;
            bool lbPlayerCarCrashing = lpRaceCar->IsPlayerCarCrashing() ||
                                       lpRaceCar->IsPlayerWrecked() ||
                                       lpRaceCar->IsPlayerCarFatalyCrashing();

            if (mbPlayerCarCrashing || lbPlayerCarCrashing)
            {
                mbValidStunt = false;
                EndCombo();
            }
            else
            {
                // All four detectors run; their results are or-ed (ARTIST 0x82338A2C..0x82338A58).
                lbStunting |= UpdateAirStunts(lfDelta, lpRaceCar);
                lbStunting |= UpdateDriftStunts(lfDelta, lpRaceCar);
                lbStunting |= UpdateBoostStunts(lfDelta, lpRaceCar);
                lbStunting |= UpdateDrivingStunts(lfDelta, lpRaceCar);
            }

            mbStuntInProgress &= lbStunting;   // byte and (0x82338A84)
            mbPlayerCarCrashing = lbPlayerCarCrashing;
        }
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateScore  (X360 0x823212D8)
    // ------------------------------------------------------------------------
    // Banks an in-progress stunt score into one stunt category. Asserts the category index is in
    // range and that a stunt is in progress (or pending) and a combo is active. For the
    // "repetition-falloff" categories (mask 0x20308 == stunt types 3, 8, 9, 17) it first scales the
    // award down by a per-category falloff (1 - mfTimeActive*rate, floored), then folds the scaled
    // award into the category running score, bumps the per-category hit counter, sets the
    // in-progress-types bit, and adds the award into either the guaranteed or non-guaranteed pending
    // pot (clamped >= 0) depending on lbAwesome.
    //
    // X360 (0x823212D8): callee register map (the committed 3-param C++ sig drops the X360's unused
    // r4 middle arg -- the body never reads it, so this is faithful):
    //   r3=this   f1=lfScore (f29)   r5=leStuntType (r30, asserted >-1 && <0x12)   r6=lbAwesome (r26)
    //   * mStuntTypeInfo[type].mfScore  @ this+0x90+16*type+8   <- += scaled score
    //   * mStuntTypeInfo[type].mbActive @ this+0x90+16*type+0xC <- 1
    //   * maStuntTypeScoreCount[type]   @ this+0x1B0+4*type     <- ++ (deps-grown array)
    //   * muStuntTypesInProgress        @ this+0x50             |= (1<<type)
    //   * mfPendingGuaranteedScore (+0x1C) or mfPendingNonGuaranteedScore (+0x18) += score, fsel >= 0.
    void StuntModeScoring::UpdateScore(f32 lfScoreAward, EStuntType leStuntType, bool lbAwardInstantly)
    {
        // Range bound is the X360 literal 18 (cmpwi r30, 0x12). The committed EStuntType enum spells
        // E_STUNT_TYPE_COUNT == 15, but the original build's count (and mStuntTypeInfo[18] /
        // maStuntTypeScoreCount[18]) is 18 -- the asm indexes up to type 17. FLAG: the committed
        // E_STUNT_TYPE_COUNT (15) disagrees with the asm's 18-wide range; the literal 18 is faithful.
        CGS_ASSERT_AT(leStuntType > E_STUNT_TYPE_INVALID && static_cast<s32>(leStuntType) < 18,
                   "leStuntType > E_STUNT_TYPE_INVALID && leStuntType < E_STUNT_TYPE_COUNT", CGS_ARTIST_FILE, 1047);

        if (!mbStuntInProgress)
        {
            CGS_ASSERT_AT(HasAnyPendingScore() && mfPendingScoreTimer <= 0.0f,
                       "mbStuntInProgress || (HasAnyPendingScore() && mfPendingScoreTimer<=0.0f)", CGS_ARTIST_FILE, 1048);
        }
        CGS_ASSERT_AT(mbComboInProgress, "mbComboInProgress", CGS_ARTIST_FILE, 1049);

        const s32 liType = static_cast<s32>(leStuntType);

        // Repetition-falloff: stunt types in mask 0x20308 (bits 3, 8, 9, 17) scale the award down by
        // a per-category falloff of (1 - mfTimeActive*rate), floored at KF_STUNT_TYPE_MINIMUM_LEVEL.
        if (((1 << liType) & 0x20308) != 0)
        {
            // DWARF's block locals lfScorePenalty (:850) and lfScoreScale (:852), with fpu::Max<float> in its call list.
            // f0 = 1.0 - penalty (fnmsubs f13,f0,f12); fsel floors it at the falloff floor (Max(raw, min)).
            f32 lfScorePenalty = mStuntTypeInfo[liType].mfTimeActive * GetRepetitionScoreFalloff(leStuntType);
            f32 lfScoreScale = rw::math::fpu::Max(1.0f - lfScorePenalty, GetMinimumScoreAward(leStuntType));
            CGS_ASSERT_AT(lfScoreScale >= 0.0f && lfScoreScale <= 1.0f,
                       "lfScoreScale >= 0.0f && lfScoreScale <= 1.0f", CGS_ARTIST_FILE, 1058);
            lfScoreAward = lfScoreScale * lfScoreAward;
        }

        // Fold the (scaled) award into the category running score + mark the category active.
        mStuntTypeInfo[liType].mfScore  += lfScoreAward;
        mStuntTypeInfo[liType].mbActive  = true;

        // Bump the per-stunt-type hit counter (deps-grown maStuntTypeScoreCount[18] @ this+0x1B0).
        ++maStuntTypeScoreCount[liType];

        // Record the category in the in-progress-types bitmask.
        muStuntTypesInProgress |= (1u << liType);

        // Add the award into the guaranteed / non-guaranteed pending pot (fsel: clamp >= 0).
        if (lbAwardInstantly)
        {
            mfPendingGuaranteedScore = rw::math::fpu::Max(mfPendingGuaranteedScore + lfScoreAward, 0.0f);
        }
        else
        {
            mfPendingNonGuaranteedScore = rw::math::fpu::Max(mfPendingNonGuaranteedScore + lfScoreAward, 0.0f);
        }

    }

    // DWARF BrnStuntModeScoring.cpp:886 and :907. ARTIST has no copy of either: UpdateScore folds both in (0x823213CC..0x823213E0
    // picks the boost rate for type 8, 0x823213FC loads the one minimum).
    f32 StuntModeScoring::GetRepetitionScoreFalloff(EStuntType leStuntType) const
    {
        if (leStuntType == E_STUNT_TYPE_BOOST)
        {
            return KF_STUNT_TYPE_BOOST_REPETITION_SCORE_FALLOFF;
        }
        return KF_STUNT_TYPE_REPETITION_SCORE_FALLOFF;
    }

    f32 StuntModeScoring::GetMinimumScoreAward(EStuntType leStuntType) const
    {
        (void)leStuntType;
        return KF_STUNT_TYPE_MINIMUM_LEVEL;
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateBufferedScore  (X360 0x8232C118)
    // ------------------------------------------------------------------------
    // The score-banking heart of the per-frame pass. When there is pending score and the bank gate
    // (ShouldBankScore) opens, it counts down the pending-score timer; once the timer elapses it
    // commits the buffered combo into a "recent stunt" record (mRecentStunt), computes the combo
    // multiplier via the virtual CalculateMultiplier, banks the multiplied score into the current
    // score, arms the stunt-info HUD event (mbStuntInfoEventPending), and resets the buffer. When
    // there is no pending score and no stunt is in progress, it just zeroes the per-frame rating
    // state.
    //
    // X360 (0x8232C118): the SPIN / BARREL-ROLL committal uses VMX lane math over the Vector3
    // mStuntRollInProgress (this+0x40):
    //   * lane 1 (.y) -> flat-spin: score = lane1 * (reverseTakeoffMult or 1.0) * KF_STUNT_ATTACK_SCORE_PER_DEGREE_SPUN
    //                    when muStuntTypesInProgress bit 0 set; the awesome-flat-spin case
    //                    (muAwesomeStuntTypesInProgress bit 0) also counts flat spins:
    //                    muFlatSpins = floor(lane1 * KF_FLAT_SPIN_DEGREES_PER_SPIN + bias), asserted >= 1.
    //   * lane 2 (.z) -> barrel-roll, symmetric, stunt type 1, muBarrelRolls.
    // The reverse-takeoff multiplier is gated on muStuntTypesInProgress bit 14 ((v>>14)&1).
    //
    // The float MAGNITUDES (KF_FLAT_SPIN_*, KF_BARREL_ROLL_*, the spin/roll degree divisors and the
    // floor-rounding bias) are RECOVERED from the X360 rodata -- see the file-scope constant block
    // for the per-constant VAs. The VMX lane->degree mapping is pinned by the two divisor loads:
    // 0x8232C2EC (flt_8202616C, 1/180) follows `vspltw v0,v0,1` == the Y/spin lane, and 0x8232C41C
    // (flt_82004920, 1/360) follows `vspltw v0,v0,2` == the Z/roll lane. The CalculateMultiplier
    // call dispatches through the X360 vtable slot +0x24; here it is called BY NAME (it is declared
    // virtual in the committed home, so the C++ call binds polymorphically without the vtable ORDER
    // being reconstructed).
    void StuntModeScoring::UpdateBufferedScore(f32 lfDelta)
    {
        CGS_ASSERT_AT(!mbRecentStunt, "!mbRecentStunt", CGS_ARTIST_FILE, 373);

        if (HasAnyPendingScore())
        {
            if (ShouldBankScore())
            {
                // Count down the pending-score timer; arm it from the NOT_STARTED sentinel first.
                if (mfPendingScoreTimer >= KF_PENDING_SCORE_TIMER_NOT_STARTED)
                {
                    mfPendingScoreTimer = KF_PENDING_SCORE_PENDING_TIME;
                }
                const f32 lfTimerAfter = mfPendingScoreTimer - lfDelta;
                mfPendingScoreTimer = lfTimerAfter;

                if (lfTimerAfter <= 0.0f)
                {
                    // The pending window has elapsed: commit the buffered combo into mRecentStunt.
                    // ARTIST re-seeds the record word by word, including its opaque trailing
                    // halfwords at StuntInfo+0x14/+0x16 (scorer+0x7C/+0x7E); the score and
                    // multiplier words are NOT cleared here (each banking arm below writes its own).
                    mRecentStunt.muFlatSpins      = 0;
                    mRecentStunt.muBarrelRolls    = 0;
                    mRecentStunt.mu16X360Tail14   = 0;
                    mRecentStunt.mu16X360Tail16   = 0;
                    mRecentStunt.muStuntTypes        = muStuntTypesInProgress;
                    mRecentStunt.muAwesomeStuntTypes = muAwesomeStuntTypesInProgress;

                    CGS_ASSERT_AT(mRecentStunt.muStuntTypes != 0, "mRecentStunt.muStuntTypes != 0", CGS_ARTIST_FILE, 395);

                    // The reverse-takeoff bonus multiplier is applied to spin/roll banking when the
                    // REVERSE_TAKEOFF bit (bit 14) of muStuntTypesInProgress is set.
                    const bool lbReverseTakeoff = ((muStuntTypesInProgress >> 14) & 1u) != 0;
                    const f32  lfTakeoffMult =
                        lbReverseTakeoff ? KF_STUNT_ATTACK_REVERSE_TAKEOFF_SCORE_MULTIPLIER : 1.0f;

                    if (mbValidStunt)
                    {
                        // ---- Flat-spin (stunt type 0) ----
                        if ((mRecentStunt.muStuntTypes & 0x01u) != 0)
                        {
                            const f32 lfSpinDegrees = rw::math::vpu::GetY(mStuntRollInProgress);  // VMX lane 1
                            const f32 lfSpinScore   =
                                KF_STUNT_ATTACK_SCORE_PER_DEGREE_SPUN * (lfTakeoffMult * lfSpinDegrees);
                            UpdateScore(lfSpinScore, static_cast<EStuntType>(0), false);

                            if ((mRecentStunt.muAwesomeStuntTypes & 0x01u) != 0)
                            {
                                // muFlatSpins = floor(spinDegrees * (1/180) + bias) (vmaddfp+vrfim).
                                const f32 lfSpins =
                                    lfSpinDegrees * 0.0055555557f + 0.5f;   // 0x8202616C == 1/180
                                mRecentStunt.muFlatSpins =
                                    static_cast<u16>(static_cast<s32>(lfSpins));
                                CGS_ASSERT_AT(mRecentStunt.muFlatSpins >= 1, "mRecentStunt.muFlatSpins >= 1", CGS_ARTIST_FILE, 408);
                            }
                        }

                        // ---- Barrel-roll (stunt type 1) ----
                        if ((mRecentStunt.muStuntTypes & 0x02u) != 0)
                        {
                            const f32 lfRollDegrees = rw::math::vpu::GetZ(mStuntRollInProgress);  // VMX lane 2
                            const f32 lfRollScore   =
                                (lfTakeoffMult * lfRollDegrees) * KF_STUNT_ATTACK_SCORE_PER_DEGREE_ROLLED;
                            UpdateScore(lfRollScore, static_cast<EStuntType>(1), false);

                            if ((mRecentStunt.muAwesomeStuntTypes & 0x02u) != 0)
                            {
                                const f32 lfRolls =
                                    lfRollDegrees * 0.0027777778f + 0.5f;   // 0x82004920 == 1/360
                                mRecentStunt.muBarrelRolls =
                                    static_cast<u16>(static_cast<s32>(lfRolls));
                                CGS_ASSERT_AT(mRecentStunt.muBarrelRolls >= 1, "mRecentStunt.muBarrelRolls >= 1", CGS_ARTIST_FILE, 420);
                            }
                        }

                        // Bank the combo: round the non-guaranteed pot down to a multiple of 100,
                        // store it as the recent-stunt score, then call BankMultiplier (X360 vtable
                        // slot +0x24, one StuntInfo* arg) which fills mRecentStunt.miStuntMultiplier
                        // (internally via CalculateMultiplier) and returns the multiplier; arm the
                        // HUD event. (The asm dispatches BankMultiplier virtually; the committed home
                        // declares it non-virtual -- a vtable-ORDER detail, not a call-correctness one.)
                        const s32 liBankedScore = 100 * (static_cast<s32>(mfPendingNonGuaranteedScore) / 100);
                        mRecentStunt.miStuntScore = liBankedScore;
                        BankMultiplier(&mRecentStunt);

                        mbRecentStunt = (mRecentStunt.miStuntScore > 0);
                        // Arm the stunt-info HUD event when there are any awesome stunt types.
                        mbStuntInfoEventPending = (mRecentStunt.muAwesomeStuntTypes != 0);

                        CGS_ASSERT_AT(mbComboInProgress, "mbComboInProgress", CGS_ARTIST_FILE, 435);

                        if (mbRecentStunt)
                        {
                            // Accumulate the banked score + multiplier into the running combo.
                            miComboMultiplier += mRecentStunt.miStuntMultiplier;
                            mfComboScore      += static_cast<f32>(mRecentStunt.miStuntScore);
                        }
                    }
                    else if ((mRecentStunt.muStuntTypes & 0xC0000u) != 0)
                    {
                        // Non-air banking path (stunt types 18/19 bits): bank with no multiplier.
                        mRecentStunt.miStuntScore     = 0;
                        mRecentStunt.miStuntMultiplier = 0;
                        mbRecentStunt = true;
                    }

                    // Fold the guaranteed pending pot into the combo score, tidy it, and reset the
                    // buffer (clear the in-progress/awesome type masks + pending pots + timer +
                    // the Vector3 roll accumulator at this+0x40).
                    mfComboScore += mfPendingGuaranteedScore;
                    mfComboScore  = TidyStuntScore(mfComboScore);

                    muStuntTypesInProgress        = 0;
                    muAwesomeStuntTypesInProgress = 0;
                    mfPendingGuaranteedScore      = 0.0f;
                    mfPendingNonGuaranteedScore   = 0.0f;
                    mfPendingScoreTimer           = KF_PENDING_SCORE_TIMER_NOT_STARTED;
                    mStuntRollInProgress.SetZero();   // stvx128 v0(zero), this+0x40
                }
            }
        }
        else if (!mbStuntInProgress)
        {
            // No pending score and no stunt in progress: zero the per-frame rating state.
            mStuntRollInProgress.SetZero();   // stvx128 v0(zero), this+0x40
            muStuntTypesInProgress        = 0;
            muAwesomeStuntTypesInProgress = 0;
            for (s32 liType = 0; liType < 18; ++liType)
            {
                mStuntTypeInfo[liType].mfScore = 0.0f;   // asm: 18-wide stride-16 zero of .mfScore (+8)
            }
        }
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::UpdateScores  (X360 0x82338A98)
    // ------------------------------------------------------------------------
    // The score sub-pass of Update. Its ENTIRE body is gated behind a player-active test that
    // dereferences the output interface: it reads GetPlayerActiveRaceCarIndex() (asserted in range)
    // and, when that index is set, IsPlayerCarActive(); ONLY when the player car is active does it
    // run the three score-passes UpdateCombo / UpdateBufferedScore / UpdateStuntRepetition.
    // UpdateCombo ALSO takes the output interface (asm 0x82338B08 mr r5,r31 -> r5 = the interface);
    // UpdateBufferedScore / UpdateStuntRepetition take (this, delta) only.
    //
    // X360 (0x82338A98): r30=this (v5), r31=a2=the output interface, f31=a3=delta.
    //   * *(a2+10328) >= 8  -> CGS_ASSERT "mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT"
    //                          (BrnRaceCarEntityModuleOutputInterface.h:967) -> GetPlayerActiveRaceCarIndex().
    //   * v6 = 0; if (*(a2+10328) != -1) v6 = *(a2+10336)  -> IsPlayerCarActive() (only read when set).
    //   * if (v6) { UpdateCombo(this, delta, interface); UpdateBufferedScore(this, delta);
    //               UpdateStuntRepetition(this, delta); }   (asm 0x82338B08 mr r5,r31 -> interface)
    // The +10328 / +10336 interface offsets are the same the sibling UpdateStunts body maps to
    // IsPlayerCarActive() is the header-inline accessor whose h:967 assert and -1 short-circuit
    // ARTIST shows inlined (0x82338ABC..0x82338AFC). Interface first, delta second (r4 / f1).
    void StuntModeScoring::UpdateScores(const ActiveRaceCarOutputInterface* lpRaceCar, f32 lfDelta)
    {
        if (lpRaceCar->IsPlayerCarActive())
        {
            // X360: UpdateCombo also gets the output interface (asm 0x82338B08 mr r5,r31);
            // UpdateBufferedScore / UpdateStuntRepetition take delta only.
            UpdateCombo(lfDelta, lpRaceCar);
            UpdateBufferedScore(lfDelta);
            UpdateStuntRepetition(lfDelta);
        }
    }

    // ------------------------------------------------------------------------
    // StuntModeScoring::PreWorldUpdate  (X360 0x823446F8)
    // ------------------------------------------------------------------------
    // Pre-world drain of the pending stunt-info HUD event into the per-frame output-action queue.
    // When the deps-grown mbStuntInfoEventPending flag (+0x22BD) is armed (UpdateBufferedScore sets
    // it when a banked stunt had any awesome types), it packs an 8-byte payload describing the recent
    // stunt and posts it as event type 21 onto the output-action queue, then clears the flag.
    //
    // X360 (0x823446F8): r31=this (v2/result), r30=a2=the output-action queue (NO interface, NO float).
    //   * if (*(this+0x22BD)) {                        -> mbStuntInfoEventPending
    //       v4 = *(this+0x6C);  v5 = *(this+0x78);  v6 = *(this+0x7A);
    //          -> mRecentStunt.muAwesomeStuntTypes (+0x6C == StuntInfo+0x04 at mRecentStunt@+0x68),
    //             mRecentStunt.muFlatSpins (+0x78 == +0x10), mRecentStunt.muBarrelRolls (+0x7A == +0x12)
    //       CGS_ASSERT(a2, "lpOutputActionQueue") (BrnStuntModeScoring.cpp:163)
    //       AddEvent(a2, &payload, 21, 8);
    //       *(this+0x22BD) = 0;                         -> clear mbStuntInfoEventPending
    //     }
    // The payload is a stack record { u32; s16; s16 } (the IDA v4/v5/v6 byref block, 8 bytes); the
    // queue stores it by its byte image (AddEvent takes a const CgsModule::Event*). mRecentStunt's
    // muAwesomeStuntTypes/muFlatSpins/muBarrelRolls are accessed BY NAME against the committed
    // StuntInfo layout; the +0x6C/0x78/0x7A byte offsets the asm reads are mRecentStunt (@this+0x68)
    // plus the StuntInfo member offsets (+0x04/+0x10/+0x12), exactly as the UpdateBufferedScore map.
    void StuntModeScoring::PreWorldUpdate(CgsModule::VariableEventQueue<13312, 16>* lpOutputActionQueue)
    {
        if (mbStuntInfoEventPending)
        {
            // 8-byte payload: the recent stunt's awesome-type mask + flat-spin / barrel-roll counts.
            struct StuntInfoEvent
            {
                u32 muAwesomeStuntTypes;  // +0x00  (mRecentStunt.muAwesomeStuntTypes, this+0x6C)
                s16 miFlatSpins;          // +0x04  (mRecentStunt.muFlatSpins,        this+0x78)
                s16 miBarrelRolls;        // +0x06  (mRecentStunt.muBarrelRolls,      this+0x7A)
            };
            StuntInfoEvent lEvent;
            lEvent.muAwesomeStuntTypes = mRecentStunt.muAwesomeStuntTypes;
            lEvent.miFlatSpins         = static_cast<s16>(mRecentStunt.muFlatSpins);
            lEvent.miBarrelRolls       = static_cast<s16>(mRecentStunt.muBarrelRolls);

            CGS_ASSERT_AT(lpOutputActionQueue != 0,
                "lpOutputActionQueue",
                    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                    "../GameState/ModeManager/Scoring/BrnStuntModeScoring.cpp", 163 /* ARTIST 0x82344748 */);


            // X360: AddEvent(queue, &payload, /*type*/21, /*size*/8).
            lpOutputActionQueue->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lEvent), 21, 8);

            mbStuntInfoEventPending = false;
        }
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNRACECARENTITYMODULEOUTPUTINTERFACE
