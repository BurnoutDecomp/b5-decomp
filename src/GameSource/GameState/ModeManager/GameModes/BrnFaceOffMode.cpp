#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnFaceOffMode.cpp"
#include "GameSource/GameState/ModeManager/GameModes/BrnFaceOffMode.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnGameState
{
const f32 FaceOffMode::KF_OUTRO_TIME_SECONDS = 0.0f;

// X360: BrnGameState::FaceOffMode::GetName.
const char* FaceOffMode::GetName() const
{
    return "FaceOff";
}

// X360: BrnGameState::FaceOffMode::GetOutroTimeout. Returns the fixed constant (0.0). The DWARF
// declaration (virtual / trailing const / f32) is authoritative over the Hex-Rays double.
f32 FaceOffMode::GetOutroTimeout() const
{
    return KF_OUTRO_TIME_SECONDS;
}

// X360: slot 8 of FaceOffMode's vtable 0x820D0500 = 0x827EAB30 (ICF-shared body). Its only load is
// flt_82001CC0, which x360rd reads as 0x00000000 == 0.0f: no intro (see the header).
f32 FaceOffMode::GetIntroDurationSeconds() const
{
    return 0.0f;
}

// DWARF BrnFaceOffMode.cpp:174: the override forwards to its base (0x82330670 is a bare tail call to
// GameMode::PreWorldUpdate 0x8232FB20).
void FaceOffMode::PreWorldUpdate(GameStateModuleIO::OutputBuffer* lpOutput,
                                 const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                 const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCars,
                                 const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
                                 bool lbPaused,
                                 const ScoringSystem* lpScoringSystem)
{
    OfflineGameMode::PreWorldUpdate(lpOutput, lpInput, lpGlobalRaceCars, lpActiveRaceCars, lbPaused, lpScoringSystem);
}

// DWARF BrnFaceOffMode.cpp:195 (0x82315CC0): both arguments are asserted and nothing else is filled in.
void FaceOffMode::FillInGameModeSpecificResults(const ScoringSystem* lpScoringSystem,
                                                GameStateModuleIO::FinishedModeAction* lpModeResultsAction)
{
    CGS_ASSERT_AT(lpScoringSystem != NULL, "lpScoringSystem != NULL", CGS_ARTIST_FILE, 197);
    CGS_ASSERT_AT(lpModeResultsAction != NULL, "lpModeResultsAction != NULL", CGS_ARTIST_FILE, 198);
}
}
