#include "GameSource/Math/BrnMathUtils.h"   // BrnMath::IntMax (0x82312E1C..0x82312E70)
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnStuntModeScoring.cpp"
#include "GameSource/GameState/BrnGameActions.h"      // GameStateModuleIO action types (parity with sibling bodies)
#include "GameShared/GameClasses/Numeric/CgsBitOperations.h"   // GetNumberOfSetBits
#include "GameSource/GameState/AchievementManager/X360/BrnGameStateAchievementManagerX360.h"   // OnStuntRunMultiplier
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [stunt] the running-total witness rung
#include <cstdlib>                                          // getenv (BRN_STUNT_DIAG)

// ============================================================================
// BrnStuntModeScoring_Combo.cpp
// ============================================================================
// Out-of-line method BODIES for the StuntModeScoring "Combo" group (home header
// BrnStuntModeScoring.h):
//   BeginCombo          (X360 0x82313428)  -- start a fresh combo
//   EndCombo            (X360 0x823215D8)  -- bank + tear the combo down
//   UpdateCombo         (X360 0x82320FF0)  -- per-frame combo-timer advance / auto-end
//   BankMultiplier      (X360 0x82312D68)  -- compute + stamp a recent stunt's multiplier
//   CalculateMultiplier (X360 0x82312DE8)  -- the multiplier formula (awesome popcount + spins/rolls)
//
// SHAPE = DecFIGS DWARF; BODY = X360 pseudocode/asm (work show <addr> --full --asm),
// reconstructed store-for-store and OVERRIDING the DWARF on any conflict. Members are
// reached BY NAME against the committed StuntModeScoring layout (BrnStuntModeScoring.h);
// no raw offset casts. The header documents the asm-proven byte offsets in its member
// comments -- the per-store offset annotations below cross-reference them.
//
// IsComboInProgress (X360 0x82313510) is bodied INLINE in the home header
// (BrnStuntModeScoring.h: `return mbComboInProgress;`); emitting an out-of-line body
// here would be an ODR redefinition, so it is intentionally NOT re-emitted.
//
// COMBO TIMERS (asm-proven member roles, see the header note at BrnStuntModeScoring.h):
//   mfTimeSinceLastStunt     (+0x58) -- "time since the last scoring stunt" timer. UpdateCombo
//                                       grows it once per combo-no-stunt frame; crossing
//                                       KF_TIME_WITHOUT_STUNT_TO_LOSE_COMBO ends the combo.
//                                       BeginCombo zeros it.
//   mfSpeedMPHBeforeCrashing (+0x5C) -- the per-frame combo-active timer UpdateCombo grows
//                                       unconditionally each combo frame; EndCombo snapshots it
//                                       into the recent-combo time (mfRecentComboTime, +0x88);
//                                       BeginCombo zeros it. (The DWARF source-level identifier
//                                       is "mfSpeedMPHBeforeCrashing"; the recovered asm proves
//                                       its runtime role is the combo timer -- a frame-delta
//                                       accumulator cannot be a "speed before crashing". We do
//                                       NOT rename/retype the committed member; we name it
//                                       verbatim and annotate the combo role here.)
//
// EndCombo issues a call on the member at this+0x22C0.
// The X360 Hex-Rays decodes it as
//   CgsSceneManager::CgsCollision::BaseCollisionGenerator::Destruct(*(this + 0x22C0))
// but that is an ICF-folded mis-symbol: the PS3 DecFIGS (EndCombo 0x1D217C, demangled DWARF)
// shows the SAME call is actually
//   AchievementManager::OnStuntRunMultiplier(mpAchievementManager, miComboMultiplier).
// There is therefore NO 0x22C0 collision: the member at this+0x22C0 IS mpAchievementManager
// (Construct 0x8232C080 stores its arg there via a1[2224]), and the call is its
// OnStuntRunMultiplier(s32) (AchievementManagerBase.h). On this build the call
// target is an empty function shared by several no-op slots. Every other EndCombo store maps to a committed, named member and IS emitted.
// ============================================================================

namespace BrnGameState
{
    // The StuntModeScoring tunables this split reads (defined once, in DWARF order, in
    // BrnStuntModeScoring_Queries.cpp: BrnStuntModeScoring.cpp:26..71).
    extern f32 KF_TIME_WITHOUT_STUNT_TO_LOSE_COMBO;
    extern f32 KF_TIME_DELAY_BEFORE_MODE_END;


// ----------------------------------------------------------------------------
// BeginCombo  --  X360 0x82313428
// ----------------------------------------------------------------------------
// Start a fresh combo: zero the combo score and both combo timers, latch the
// combo-in-progress flag, reset the multiplier to its neutral 1, and assert that no
// pending (guaranteed / non-guaranteed) score is still hanging around at combo start.
// Reconstructed store-for-store from the X360 asm (store order preserved).
void StuntModeScoring::BeginCombo()
{
    mfComboScore             = 0.0f;   // X360 stfs flt_82001CC0(=0), 0x20
    mfTimeSinceLastStunt     = 0.0f;   // X360 stfs 0, 0x58 (combo timer: time-since-last-stunt)
    mfSpeedMPHBeforeCrashing = 0.0f;   // X360 stfs 0, 0x5C (combo timer: combo-active)
    mbComboInProgress        = true;   // X360 stb 1, 0x2A
    miComboMultiplier        = 1;      // X360 stw 1, 0x24

    // X360 lfs 0x1C -> RwMathFPU::IsZero assert (BrnStuntModeScoring.cpp:1460).
    CGS_ASSERT_AT(rw::math::fpu::IsZero(mfPendingGuaranteedScore),
               "RwMathFPU::IsZero(mfPendingGuaranteedScore)", CGS_ARTIST_FILE, 1460);
    // X360 lfs 0x18 -> RwMathFPU::IsZero assert (BrnStuntModeScoring.cpp:1461).
    CGS_ASSERT_AT(rw::math::fpu::IsZero(mfPendingNonGuaranteedScore),
               "RwMathFPU::IsZero(mfPendingNonGuaranteedScore)", CGS_ARTIST_FILE, 1461);
}

// IsComboInProgress  --  X360 0x82313510 (`lbz r3, 0x2A(r3) ; blr`). DWARF declares it at
// BrnStuntModeScoring.h:180 and defines it out of line (BrnStuntModeScoring.cpp:1329). ARTIST calls
// it from HUDMessageLogic::GenerateOnlineStuntRunTimeMessages (0x82394C34, a different unity) and
// inlines it inside this unity (StuntAttackMode::ShouldFinish).
bool StuntModeScoring::IsComboInProgress() const
{
    return mbComboInProgress;
}

// ----------------------------------------------------------------------------
// EndCombo  --  X360 0x823215D8
// ----------------------------------------------------------------------------
// Bank the finished combo and tear it down:
//   * If the combo scored ((s32)mfComboScore > 0): record the recent-combo snapshot
//     (mbRecentCombo, miRecentComboScore = miComboMultiplier * (s32)mfComboScore,
//     mfRecentComboTime = the combo-active timer).
//   * If the combo ended with the time limit already expired (and the run is not endless),
//     park mfTimeDelayBeforeModeEnd at the mode-end delay tunable.
//   * (the achievement call on the member at +0x22C0 is a no-op on this build; see file header).
//   * Accumulate the banked combo into miCurrentScore (+= miComboMultiplier * (s32)mfComboScore).
//   * Clear the three recent containers, the per-category rating records, and reset the
//     combo/stunt scoring state to its post-combo baseline.
// Reconstructed store-for-store from the X360 asm (store order preserved).
void StuntModeScoring::EndCombo()
{
    if (GetComboScore() > 0)
    {
        mbRecentCombo      = true;
        miRecentComboScore = GetComboScore() * miComboMultiplier;
        mfRecentComboTime  = mfSpeedMPHBeforeCrashing;
    }

    if (mbComboInProgress && mbTimeLimitExpired && !mbEndlessStuntRun)
    {
        mfTimeDelayBeforeModeEnd = KF_TIME_DELAY_BEFORE_MODE_END;
    }

    mpAchievementManager->OnStuntRunMultiplier(miComboMultiplier);   // 0x82321660: a folded empty function on this console

    miCurrentScore += GetComboScore() * miComboMultiplier;

    mRecentJumpSet.Clear();
    mRecentPropSet.Clear();
    mRecentStuntElementSet.Clear();
    ClearStuntTypeInfo();

    mfPendingGuaranteedScore    = 0.0f;
    miComboMultiplier           = 1;
    mfPendingNonGuaranteedScore = 0.0f;
    mbComboInProgress           = false;
    mfComboScore                = 0.0f;
    mbStuntInProgress           = false;
    muStuntTypesInProgress      = 0;
}

// ----------------------------------------------------------------------------
// UpdateCombo  --  X360 0x82320FF0
// ----------------------------------------------------------------------------
// Per-frame combo timer advance + auto-end. While a combo is in progress:
//   * the combo-active timer (mfSpeedMPHBeforeCrashing) advances every frame;
//   * if a stunt is in progress OR any score is pending, the time-since-last-stunt timer is
//     held at zero (the combo is "alive");
//   * otherwise the time-since-last-stunt timer advances, and the combo auto-ends when it
//     crosses KF_TIME_WITHOUT_STUNT_TO_LOSE_COMBO, or when the time limit has expired and the
//     combo score has drained to zero with nothing pending.
// The lpRaceCar param is unread by this body (the X360 asm touches only lfDelta); it is part
// of the committed signature. EndCombo() is reached via a vtable +0x20 dispatch in the asm;
// for semantic parity the base body calls EndCombo() directly (cf. the Construct->ClearData
// vtable +0x10 dispatch handled the same way in BrnStuntModeScoring_Lifecycle.cpp).
// Reconstructed store-for-store from the X360 asm.
void StuntModeScoring::UpdateCombo(f32 lfDelta, const ActiveRaceCarOutputInterface* lpRaceCar)
{
    (void)lpRaceCar;  // X360: param present in the signature but unread in this body.

    if (mbComboInProgress)  // X360 lbz 0x2A
    {
        mfSpeedMPHBeforeCrashing += lfDelta;  // X360 lfs 0x5C; fadds; stfs 0x5C (combo-active timer)

        // X360: r11 = mbStuntInProgress (0x29); if (r11 || HasAnyPendingScore()) -> reset 0x58.
        if (mbStuntInProgress || HasAnyPendingScore())
        {
            mfTimeSinceLastStunt = 0.0f;  // X360 stfs flt_82001CC0(=0), 0x58
        }
        else
        {
            mfTimeSinceLastStunt += lfDelta;  // X360 lfs 0x58; fadds; stfs 0x58 (time-since-last-stunt)

            if (mfTimeSinceLastStunt > KF_TIME_WITHOUT_STUNT_TO_LOSE_COMBO)  // X360 fcmpu flt_82CDB790
            {
                EndCombo();  // X360 vtable +0x20 dispatch on `this`
            }

            if (mbTimeLimitExpired)  // X360 lbz 0x2E
            {
                // X360: f0 = mfComboScore (0x20); RwMathFPU::IsZero check.
                if (rw::math::fpu::IsZero(mfComboScore) && !HasAnyPendingScore())
                {
                    EndCombo();  // X360 vtable +0x20 dispatch on `this`
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// BankMultiplier  --  X360 0x82312D68
// ----------------------------------------------------------------------------
// Compute the multiplier for a just-completed stunt and stamp it into the stunt record.
// Asserts the stunt pointer, runs CalculateMultiplier into a stack MultiplierOutInfo
// (X360 vtable +0x28 dispatch -> the virtual CalculateMultiplier), writes the result into
// lpRecentStunt->miStuntMultiplier (StuntInfo +0x0C), and returns it.
// Reconstructed store-for-store from the X360 asm.
void StuntModeScoring::BankMultiplier(StuntInfo* lpRecentStunt)
{
    CGS_ASSERT_AT(lpRecentStunt, "lpRecentStunt", CGS_ARTIST_FILE, 503);  // X360 cmplwi r31,0 -> FireAssert ...:503

    MultiplierOutInfo loMultiplierOutInfo;       // X360 24-byte stack record [sp+...] BYREF
    // X360: result = (*(*this + 0x28))(this, lpRecentStunt, &loMultiplierOutInfo)  (virtual CalculateMultiplier).
    const s32 liMultiplier = CalculateMultiplier(lpRecentStunt, &loMultiplierOutInfo);

    lpRecentStunt->miStuntMultiplier = liMultiplier;  // X360 stw r3, 0xC(r31) -> StuntInfo +0x0C
}

// ----------------------------------------------------------------------------
// CalculateMultiplier  --  X360 0x82312DE8
// ----------------------------------------------------------------------------
// The multiplier formula. The base multiplier is:
//     popcount(muAwesomeStuntTypes)                              (X360 SWAR byte-sum popcount)
//   + (muBarrelRolls >= 1 ? muBarrelRolls - 1 : 0)               (X360 (((1-x)>>31) & (x-1)) idiom)
//   + (muFlatSpins   >= 1 ? muFlatSpins   - 1 : 0)
//   + muBarrelRolls
// It also fills the MultiplierOutInfo output record from the awesome-type bit-mask:
//     bit 0x04 -> mbAwesomeFlatSpin    (out +6)
//     bit 0x10 -> mbAwesomeBarrelRoll  (out +7)
//     bit 0x40 -> mbAwesomeStunt       (out +8)
//     bit 0x01 -> muFlatSpins   = lpStuntInfo->muFlatSpins         (out +0, u16)
//     bit 0x02 -> muBarrelRolls = ROL(lpStuntInfo->muBarrelRolls,1)(out +2, u16)
// Reconstructed store-for-store from the X360 asm. The popcount is the X360 SWAR idiom
// (x - ((x>>1)&0x55..); nibble-sum; *0x01010101 >> 24), CgsNumeric's GetNumberOfSetBits.
s32 StuntModeScoring::CalculateMultiplier(const StuntInfo* lpStuntInfo,
                                          MultiplierOutInfo* lpMultiplierOutInfo)
{
    // One per awesome stunt type, one per flat spin and barrel roll past the first, and the barrel rolls themselves.
    const s32 liMultiplier = CgsNumeric::BitOperations::GetNumberOfSetBits(lpStuntInfo->muAwesomeStuntTypes)
                           + BrnMath::IntMax(lpStuntInfo->muFlatSpins - 1, 0)
                           + BrnMath::IntMax(lpStuntInfo->muBarrelRolls - 1, 0)
                           + lpStuntInfo->muBarrelRolls;

    CGS_ASSERT_AT(lpMultiplierOutInfo, "lpMultiplierOutInfo", CGS_ARTIST_FILE, 537);

    if ((lpStuntInfo->muAwesomeStuntTypes & 0x04u) == 0x04u)
    {
        lpMultiplierOutInfo->mbAwesomeFlatSpin = true;
    }
    if ((lpStuntInfo->muAwesomeStuntTypes & 0x10u) == 0x10u)
    {
        lpMultiplierOutInfo->mbAwesomeBarrelRoll = true;
    }
    if ((lpStuntInfo->muAwesomeStuntTypes & 0x40u) == 0x40u)
    {
        lpMultiplierOutInfo->mbAwesomeStunt = true;
    }
    if ((lpStuntInfo->muAwesomeStuntTypes & 0x01u) == 0x01u)
    {
        lpMultiplierOutInfo->muFlatSpins = lpStuntInfo->muFlatSpins;
    }
    if ((lpStuntInfo->muAwesomeStuntTypes & 0x02u) == 0x02u)
    {
        lpMultiplierOutInfo->muBarrelRolls = static_cast<u16>(lpStuntInfo->muBarrelRolls * 2);   // 0x82312F24
    }

    return liMultiplier;
}

} // namespace BrnGameState

#undef CGS_ARTIST_FILE
