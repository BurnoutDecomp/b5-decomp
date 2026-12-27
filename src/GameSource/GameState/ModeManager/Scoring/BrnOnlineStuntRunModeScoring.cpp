#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineStuntRunModeScoring.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnOnlineStuntRunModeScoring.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnBaseOnlineModeScoring.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h" // CgsCore::MemSet (ARTIST calls XMemSet)

#include <stdlib.h> // qsort

namespace BrnGameState
{
// X360 @ 0x823159C8. qsort comparator establishing the per-car stunt ranking between two rows.
// Precedence (best first): a connected car ranks ahead of a disconnected one; among cars of equal
// connection status the higher stunt score ranks ahead. The X360 body tests p2's disconnected flag
// first (p1 then ranks ahead), then p1's, then compares the scores (p1.score <= p2.score sorts p1
// behind). Returns -1 if lpPlayer1 ranks ahead, +1 otherwise.
int OnlineStuntRunModeScoring::Compare(const void* lpPlayer1, const void* lpPlayer2)
{
    const PlayerSortData* lpP1 = static_cast<const PlayerSortData*>(lpPlayer1);
    const PlayerSortData* lpP2 = static_cast<const PlayerSortData*>(lpPlayer2);

    if (lpP2->mbDisconnected)
    {
        return -1; // a disconnected p2 always ranks behind p1
    }
    if (lpP1->mbDisconnected)
    {
        return 1; // a disconnected p1 always ranks behind p2
    }
    // Both connected: higher score ranks ahead (descending sort; li r3,-1 ; bgtlr 0x823159F8).
    if (lpP1->miScore > lpP2->miScore)
    {
        return -1;
    }
    return 1;
}

// X360 @ 0x82315A08. qsort comparator establishing the team ranking between two team rows: the
// higher team stunt-score ranks ahead (descending sort). Returns -1 if lpTeam1 ranks ahead, +1 otherwise.
int OnlineStuntRunModeScoring::CompareTeams(const void* lpTeam1, const void* lpTeam2)
{
    const TeamSortData* lpT1 = static_cast<const TeamSortData*>(lpTeam1);
    const TeamSortData* lpT2 = static_cast<const TeamSortData*>(lpTeam2);

    if (lpT1->miTeamScore > lpT2->miTeamScore)   // li r3,-1 ; bgtlr (0x82315A18)
    {
        return -1;
    }
    return 1;
}

// X360 @ 0x82321DB0. Counts the active race cars currently assigned to liTeam. Walks every
// active-race-car slot through ScoringSystem::GetCarData and tallies those whose team matches; empty
// slots (GetCarData == NULL) are skipped. UpdatePlayerPoints uses this to decide which teams are
// contesting (count > 0).
s32 OnlineStuntRunModeScoring::GetNumPlayersOnTeam(s32 liTeam, const ScoringSystem* lpScoringSystem) const
{
    s32 liNumPlayers = 0;

    for (EActiveRaceCarIndex leEnumIndex = E_ACTIVE_RACE_CAR_INDEX_0; leEnumIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leEnumIndex++)
    {
        const CarData* lpCarData = lpScoringSystem->GetCarData(leEnumIndex);
        if (lpCarData != NULL && static_cast<s32>(lpCarData->GetTeam()) == liTeam)
        {
            ++liNumPlayers;
        }
    }

    return liNumPlayers;
}

// X360 @ 0x8232F950 (Hex-Rays truncated the name to "GetWinnerTea"). Scans the team stunt-scores and
// returns the leading team -- the first team that reaches the running maximum score. With no scoring
// team the default leader is team 0. Called by UpdatePlayerPoints (to flag the winning team on each
// car row) and by the mode's finish logic (ShouldFinish / ModeManager::FinishCurrentMode).
s32 OnlineStuntRunModeScoring::GetWinnerTeam(const ScoringSystem* lpScoringSystem, s32 liNumberOfCars) const
{
    s32 liWinningTeam = 0;
    s32 liBestScore   = 0;

    for (GameStateModuleIO::EPlayerTeam leEnumIndex = GameStateModuleIO::E_PLAYER_TEAM_NONE;
         leEnumIndex < GameStateModuleIO::E_PLAYER_TEAM_COUNT; leEnumIndex++)
    {
        const s32 liTeamScore = GetTeamScore(leEnumIndex, lpScoringSystem);
        if (liTeamScore > liBestScore)
        {
            liWinningTeam = leEnumIndex;
            liBestScore   = liTeamScore;
        }
    }

    return liWinningTeam;
}

// X360 @ 0x82321D20. Sums the per-car online stunt scores of every active race car assigned to
// liTeam. Walks every active-race-car slot through ScoringSystem::GetCarData and, for the cars whose
// team matches, accumulates the embedded CarScoreData's online stunt score (X360 `*(CarData + 212)`
// == CarScoreData +0xD4, GetOnlineStuntScore). Empty slots (GetCarData == NULL) are skipped. The
// ScoringSystem keystone's WriteDataToOutput, GetWinnerTeam and UpdatePlayerPoints call this.
s32 OnlineStuntRunModeScoring::GetTeamScore(s32 liTeam, const ScoringSystem* lpScoringSystem) const
{
    s32 liTeamScore = 0;

    for (EActiveRaceCarIndex leEnumIndex = E_ACTIVE_RACE_CAR_INDEX_0; leEnumIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leEnumIndex++)
    {
        const CarData* lpCarData = lpScoringSystem->GetCarData(leEnumIndex);
        if (lpCarData != NULL && static_cast<s32>(lpCarData->GetTeam()) == liTeam)
        {
            liTeamScore += lpCarData->GetScoreData()->miOnlineStuntScore;
        }
    }

    return liTeamScore;
}

// X360 @ 0x82338B90. End-of-event scoring for online stunt-run. Three passes:
//   (1) GATHER -- build one PlayerSortData row per active race car: its slot index, its online stunt
//       score (CarScoreData +0xD4), whether its team is the winning team (GetWinnerTeam == GetTeam),
//       and its disconnected flag (CarScoreData +0x69).
//   (2) TEAM TALLY -- for every contesting team (GetNumPlayersOnTeam > 0) build a TeamSortData row of
//       {team stunt-score, team index}; sort the car rows by Compare (best first) and the team rows by
//       CompareTeams (highest score first); then derive a per-team standings rank: the highest-scoring
//       team gets rank == liNumberOfContestingTeams, counting down.
//   (3) WRITEBACK -- walk the sorted car rows; each car gets its team's standings rank as online points
//       (0 if disconnected) at CarScoreData +0x58, its finishing position (sorted order) at +0x5C, and
//       its finishing position recorded into the base player-position table.
// The two team-range bounds asserts (E_PLAYER_TEAM_COUNT == 9) and the active-race-car bounds asserts
// (E_ACTIVE_RACE_CAR_INDEX_COUNT == 8) fire as the X360 build had them (never early-return).
void OnlineStuntRunModeScoring::UpdatePlayerPoints(ScoringSystem* lpScoringSystem, s32 liNumberOfCars)
{
    const s32 liWinningTeam = GetWinnerTeam(lpScoringSystem, liNumberOfCars);

    // ---- (1) gather one sortable row per active race car ----
    PlayerSortData laPlayerData[E_ACTIVE_RACE_CAR_INDEX_COUNT];

    for (EActiveRaceCarIndex leEnumIndex = E_ACTIVE_RACE_CAR_INDEX_0; static_cast<s32>(leEnumIndex) < liNumberOfCars; leEnumIndex++)
    {
        CarData* lpCarData = lpScoringSystem->GetCarData(leEnumIndex);
        const GameStateModuleIO::CarScoreData* lpScore = lpCarData->GetScoreData();

        laPlayerData[leEnumIndex].miRaceCarIndex  = leEnumIndex;
        laPlayerData[leEnumIndex].mbOnWinningTeam = (static_cast<s32>(lpCarData->GetTeam()) == liWinningTeam);
        laPlayerData[leEnumIndex].miScore         = lpScore->miOnlineStuntScore;
        laPlayerData[leEnumIndex].mbDisconnected  = lpScore->mbDisconnected;
    }

    // ---- (2) team tally: one row per contesting team ----
    TeamSortData laTeamData[KI_MAX_PLAYER_TEAMS];
    s32 liNumContestingTeams = 0;

    for (GameStateModuleIO::EPlayerTeam leTeam = GameStateModuleIO::E_PLAYER_TEAM_NONE;
         leTeam < GameStateModuleIO::E_PLAYER_TEAM_COUNT; leTeam++)
    {
        if (GetNumPlayersOnTeam(leTeam, lpScoringSystem) > 0)
        {
            laTeamData[liNumContestingTeams].miTeamScore = GetTeamScore(leTeam, lpScoringSystem);
            laTeamData[liNumContestingTeams].miTeam      = leTeam;
            ++liNumContestingTeams;
        }
    }

    qsort(laPlayerData, liNumberOfCars, sizeof(PlayerSortData), Compare);
    qsort(laTeamData, liNumContestingTeams, sizeof(TeamSortData), CompareTeams);

    // ---- derive a standings rank per team (highest-scoring team ranks highest) ----
    s32 laTeamStandings[KI_MAX_PLAYER_TEAMS];
    CgsCore::MemSet(laTeamStandings, 0, sizeof(laTeamStandings));

    for (s32 liTeamRank = 0; liTeamRank < liNumContestingTeams; ++liTeamRank)
    {
        const s32 liTeam = laTeamData[liTeamRank].miTeam;
        CGS_ASSERT_AT(liTeam >= 0, "lePlayerTeam >= GsmIO::E_PLAYER_TEAM_START", CGS_ARTIST_FILE, 189);
        CGS_ASSERT_AT(liTeam < KI_MAX_PLAYER_TEAMS, "lePlayerTeam < GsmIO::E_PLAYER_TEAM_COUNT", CGS_ARTIST_FILE, 190);
        laTeamStandings[liTeam] = liNumContestingTeams - liTeamRank;
    }

    // ---- (3) writeback: online points (team standings rank) + finishing position ----
    for (EActiveRaceCarIndex leEnumIndex = E_ACTIVE_RACE_CAR_INDEX_0; static_cast<s32>(leEnumIndex) < liNumberOfCars; leEnumIndex++)
    {
        const PlayerSortData& lRow = laPlayerData[leEnumIndex];
        CarData* lpCarData = lpScoringSystem->GetCarData(static_cast<EActiveRaceCarIndex>(lRow.miRaceCarIndex));
        CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 202);
        GameStateModuleIO::CarScoreData* lpScore = lpCarData->GetScoreData();
        CGS_ASSERT_AT(lpScore, "lpCarScoreData", CGS_ARTIST_FILE, 203);

        if (!lRow.mbDisconnected)
        {
            CGS_ASSERT_AT(lpCarData->GetTeam() >= 0, "lpCarData->GetTeam() >= GsmIO::E_PLAYER_TEAM_START", CGS_ARTIST_FILE, 208);
            CGS_ASSERT_AT(lpCarData->GetTeam() < KI_MAX_PLAYER_TEAMS, "lpCarData->GetTeam() < GsmIO::E_PLAYER_TEAM_COUNT", CGS_ARTIST_FILE, 209);
            lpScore->miOnlineFinishPositionScore = laTeamStandings[lpCarData->GetTeam()];
        }
        else
        {
            lpScore->miOnlineFinishPositionScore = 0;
        }

        SetPlayerPosition(lRow.miRaceCarIndex, leEnumIndex);
        lpScore->miOnlineStandingsPosition = leEnumIndex;
    }
}

// ---- lifecycle ----------------------------------------------------------------------------------
// The console's stunt-run vtable points Construct / Destruct / ClearData at an empty function and
// Prepare / Release at a bare `return true`. Unlike its siblings, Prepare does NOT run the base half
// (the team and position tables are not reset here) and ClearData leaves the award and team tables
// alone. Update and WriteDataToOutput share the base halves.
void OnlineStuntRunModeScoring::Construct()
{
}

void OnlineStuntRunModeScoring::Destruct()
{
}

bool OnlineStuntRunModeScoring::Prepare()
{
    return true;
}

bool OnlineStuntRunModeScoring::Release()
{
    return BaseOnlineModeScoring::Release();
}

void OnlineStuntRunModeScoring::ClearData()
{
}

void OnlineStuntRunModeScoring::Update(const ScoringSystem* lpScoringSystem, s32 liNumberOfCars)
{
    BaseOnlineModeScoring::Update(lpScoringSystem, liNumberOfCars);
}

void OnlineStuntRunModeScoring::WriteDataToOutput(GameStateModuleIO::OnlineScoringOutputInterface* lpOutput)
{
    BaseOnlineModeScoring::WriteDataToOutput(lpOutput);
}
}

#undef CGS_ARTIST_FILE
