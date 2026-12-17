#include "GameSource/GameState/ModeManager/GameModes/BrnPursuitMode.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnPursuitMode.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnGameState
{
const char* PursuitMode::GetName() const
{
    return "Pursuit";
}

// X360: slot 8 of PursuitMode's vtable 0x820D0650 = 0x827E24E8 (ICF-shared body): 1.0f.
f32 PursuitMode::GetIntroDurationSeconds() const
{
    return KF_PURSUIT_INTRO_TIME;
}

// X360: BrnGameState::PursuitMode::Start (0x823220A0, vtable slot 5).
//
// Sets up the mutable GameModeParams for the offline Pursuit mode from the immutable StartGameModeParams
// and its attached per-rank tuning record. DWARF's call list (BrnPursuitMode.cpp:49..) names, in order,
// GetProgressionRankData, GameModeParams::Construct, GetProgressionRankAsRatio, GetOvertakingDifficulty,
// SetFlag and the four AI setters; its one local is lpProgressionRankData (:51). The third parameter
// (ScoringSystem*) is unused by the body. The accessors GetProgressionRankData (BrnGameModeParams.h:945) and
// GetProgressionRankAsRatio (:960) carry their own asserts (ARTIST 0x823220D0 / 0x8232216C); the two
// BrnPursuitMode.cpp asserts are :53 / :54.
void PursuitMode::Start(const StartGameModeParams* lpStartGameModeParams,
                        GameModeParams*            lpGameModeParams,
                        ScoringSystem*             /*lpScoringSystem*/)
{
    const BrnProgression::ProgressionRankData* lpProgressionRankData =
        lpStartGameModeParams->GetProgressionRankData();

    CGS_ASSERT_AT(lpProgressionRankData != NULL, "lpProgressionRankData != NULL", CGS_ARTIST_FILE, 53);
    CGS_ASSERT_AT(lpGameModeParams != NULL, "lpGameModeParams != NULL", CGS_ARTIST_FILE, 54);

    lpGameModeParams->Construct(GameStateModuleIO::E_MODE_PURSUIT);

    // Exactly one rival (the pursued car) in pursuit mode: `li r28,1 ; stb r28,0(r31)` at 0x82322148.
    lpGameModeParams->SetNumRivals(1);

    // Traffic density = the start params' base density scaled by the rank's pursuit factor
    // (ProgressionRankData::mfTrafficDensityPursuit, +0x14; DWARF :282/:124).
    lpGameModeParams->SetTrafficDensityScale(
        lpStartGameModeParams->GetTrafficDensity() * lpProgressionRankData->GetTrafficDensityPursuit());

    lpGameModeParams->SetProgressionRankAsRatio(lpStartGameModeParams->GetProgressionRankAsRatio());

    // The rank's eight overtaking-difficulty floats (ARTIST 0x82322190..0x823221CC, inlined and unrolled).
    lpProgressionRankData->GetOvertakingDifficulty(lpGameModeParams->mfOvertakingDifficulty);

    // 0x82322188..0x823221DC: the AI quartet 3 / 3 / 3 / 1 in ARTIST's store order (+0x848 speed selection,
    // +0x840 default player route, +0x844 default AI route, +0x84C aggressive car count). The BrnAI enums have
    // no committed home, so the ordinals travel as the *_Stub storage types, as RoadRageMode::Start's quartet does.
    lpGameModeParams->SetAISpeedSelectionMethod(static_cast<EAISpeedSelMethod_Stub>(3));
    lpGameModeParams->SetDefaultPlayerRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(3));
    lpGameModeParams->SetDefaultAIRouteFindingStyle(static_cast<ERouteFindingStyle_Stub>(3));
    lpGameModeParams->SetAIAggresiveCarCount(1);

    // 0x823221E0..0x82322204: params +0x50 / +0x54 / +0x58 take the start params' +0x300 / +0x304 / +0x308
    // (the takedown target, the pursued car's global index and its id), as the PS3 line table's three
    // consecutive statements (BrnPursuitMode.cpp:72 / :75 / :78) show.
    lpGameModeParams->miPursuitRivalTotalDamage = lpStartGameModeParams->GetTakedownTarget();
    lpGameModeParams->mePursuedCarGlobalIndex   = lpStartGameModeParams->GetPursuedCarGlobalIndex();
    lpGameModeParams->mPursuedCarID             = lpStartGameModeParams->GetPursuedCarID();

    // 0x823221E4..0x82322200: the 64-bit flag word ORs in 0x00042002 (REMOVE_RIVALS_FROM_WORLD | HAS_ROUTE |
    // RAPID_CRASHES, BrnGameModeParams.h's KU_FLAG_* table). Last statement: ARTIST's `std r10, 0x860(r31)` (0x82322200)
    // follows the `ld r11, 0x308(r29)` read of the pursued car id, which it cannot cross.
    lpGameModeParams->SetFlag(GameModeParams::KU_FLAG_REMOVE_RIVALS_FROM_WORLD |
                              GameModeParams::KU_FLAG_HAS_ROUTE |
                              GameModeParams::KU_FLAG_RAPID_CRASHES);
}

// X360 vtable slot 13 (vtbl+52), folded leaf 0x827E2F38 == `li r3,0; blr` at slot 13 of
// PursuitMode's vtable 0x820D0650 (the offline base carries GameMode::ShouldExit 0x82315B80 there
// instead). The pursuit mode never ends itself on the shared idle-exit test.
bool PursuitMode::ShouldExit(const ScoringSystem* lpScoringSystem) const
{
    (void)lpScoringSystem;
    return false;
}
}

#undef CGS_ARTIST_FILE
