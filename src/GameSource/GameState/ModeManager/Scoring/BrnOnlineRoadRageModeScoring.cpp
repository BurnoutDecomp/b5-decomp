#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineRoadRageModeScoring.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnOnlineRoadRageModeScoring.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnBaseOnlineModeScoring.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/GameState/BrnGameStateTypes.h"
#include "GameSource/BurnoutConstants.h"
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/System/Timer/CgsTime.h"
#define CGS_ARTIST_FILE_BURNOUTCONSTANTS "..\\..\\..\\GameSource\\BurnoutConstants.h"
#include <stdlib.h> // qsort
#include <cstring>  // std::memset (ClearData fills the blue-team finish-type array)

namespace BrnGameState
{
// X360 @ 0x82314E48. Zero the per-slot red-team elimination tally. The base members + the other
// derived members are reset by ClearData; Construct only touches maiEliminationCount[8].
void OnlineRoadRageModeScoring::Construct()
{
    std::memset(maiEliminationCount, 0, sizeof(maiEliminationCount));
}

// The same eight-slot zeroing as Construct (the console points both vtable slots at one body).
void OnlineRoadRageModeScoring::Destruct()
{
    std::memset(maiEliminationCount, 0, sizeof(maiEliminationCount));
}

// Nothing of its own: the base half resets the team table and the finishing positions.
bool OnlineRoadRageModeScoring::Prepare()
{
    return BaseOnlineModeScoring::Prepare();
}

bool OnlineRoadRageModeScoring::Release()
{
    return BaseOnlineModeScoring::Release();
}

// Forwards to the base team-tracking pass (the console slot is the shared tail branch to
// UpdatePlayerTeams).
void OnlineRoadRageModeScoring::Update(const ScoringSystem* lpScoringSystem, s32 liNumberOfCars)
{
    BaseOnlineModeScoring::Update(lpScoringSystem, liNumberOfCars);
}

// The base half (awards to INVALID, teams to NONE), then this scorer's own arrays:
//   mbRedTeamWon                            <- false
//   maiEliminationCount[8]                  <- 0
//   maeBlueTeamFinishTypes[8]               <- 0x03030303 per slot (byte-fill with
//                                              E_BLUE_TEAM_FINISH_TYPE_COUNT == 3; X360 stw 0x03030303)
void OnlineRoadRageModeScoring::ClearData()
{
    BaseOnlineModeScoring::ClearData();

    mbRedTeamWon = false;

    for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
    {
        maiEliminationCount[li] = 0;
    }

    // X360 fills each s32 slot with 0x03030303 via a byte-wide fill of the COUNT sentinel.
    std::memset(maeBlueTeamFinishTypes, GameStateModuleIO::E_BLUE_TEAM_FINISH_TYPE_COUNT,
                sizeof(maeBlueTeamFinishTypes));
}

// The base half (award / award-variable / team tables), then this scorer's own
// arrays. Unlike the other online scorers, Road Rage also writes maiNumEliminations[] (from
// maiEliminationCount[]), mbRedTeamWon and maeBlueTeamFinishTypes[].
//
//   dst maiNumEliminations[8]   (+0x00) <- maiEliminationCount[8]   (this+0x88)
//   dst maeBlueTeamFinishTypes  (+0x80) <- maeBlueTeamFinishTypes   (this+0xA8)
//   dst mbRedTeamWon            (+0xA0) <- mbRedTeamWon             (this+0x84)
void OnlineRoadRageModeScoring::WriteDataToOutput(GameStateModuleIO::OnlineScoringOutputInterface* lpOnlineScoringOutput)
{
    BaseOnlineModeScoring::WriteDataToOutput(lpOnlineScoringOutput);

    lpOnlineScoringOutput->mbRedTeamWon = mbRedTeamWon;
    std::memcpy(lpOnlineScoringOutput->maiNumEliminations, maiEliminationCount, sizeof(maiEliminationCount));
    std::memcpy(lpOnlineScoringOutput->maeBlueTeamFinishTypes, maeBlueTeamFinishTypes, sizeof(maeBlueTeamFinishTypes));
}

// X360 @ 0x823151A8. Seed both sort arrays with the empty/invalid sentinel rows so that, after the
// gather pass overwrites the rows for real cars, any untouched (empty) slots still sort to the back.
//   Red[i]:  mNetworkPlayerID = -1, miEliminations = 0
//   Blue[i]: mNetworkPlayerID = -1, mFinishTime = Time(0.0f), mfDistanceToFinish = 0.0f,
//            mbTimedOut = false
void OnlineRoadRageModeScoring::InitialisePlayerArrayData(RedTeamSortData* lpaRedRows,
                                                          BlueTeamSortData* lpaBlueRows)
{
    for (EActiveRaceCarIndex leEnumIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leEnumIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leEnumIndex++)
    {
        BlueTeamSortData& lBlue = lpaBlueRows[leEnumIndex];
        lBlue.mfDistanceToFinish = 0.0f;
        lBlue.mNetworkPlayerID   = -1;
        lBlue.mFinishTime        = CgsSystem::Time(0.0f);
        lBlue.mbTimedOut         = false;

        RedTeamSortData& lRed = lpaRedRows[leEnumIndex];
        lRed.mNetworkPlayerID  = -1;
        lRed.miEliminations    = 0;

    }
}

// X360 @ 0x82321C38. For every car, read who eliminated it (CarScoreData::meEliminatorRaceCarIndex)
// and, when that is a valid race-car index (!= -1), increment maiEliminationCount[eliminator].
void OnlineRoadRageModeScoring::CalculateRedTeamEliminations(const ScoringSystem* lpScoringSystem)
{
    for (s32 li = 0; li < KI_MAX_ACTIVE_RACE_CARS; ++li)
    {
        maiEliminationCount[li] = 0;
    }

    // DWARF (BrnGameStateScoringAndModesUnity CU): locals leRaceCarIndex (EActiveRaceCarIndex, :686) and lpCarData
    // (:687), calls GetCarData and operator++. The loop is the EActiveRaceCarIndex walk with the BurnoutConstants.h:39
    // tripwire (ARTIST 0x82321CF8); the eliminator is read from the record twice (ARTIST 0x82321CA4 / 0x82321CD4, the
    // assert text names `lpCarData->GetScoreData()->meEliminatorRaceCarIndex`), its assert is the cpp's line 701.
    for (EActiveRaceCarIndex leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
    {
        const CarData* lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
        if (lpCarData != NULL)
        {
            if (lpCarData->GetScoreData()->GetEliminatorRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                CGS_ASSERT_AT((lpCarData->GetScoreData()->GetEliminatorRaceCarIndex() > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                                  (lpCarData->GetScoreData()->GetEliminatorRaceCarIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                              "( lpCarData->GetScoreData()->meEliminatorRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )"
                              " && ( lpCarData->GetScoreData()->meEliminatorRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )",
                              CGS_ARTIST_FILE, 701);
                ++maiEliminationCount[lpCarData->GetScoreData()->GetEliminatorRaceCarIndex()];
            }
        }
    }
}

// X360 @ 0x82321B60. Classify the finish of each blue-team (runner) car listed in the sort rows
// into maeBlueTeamFinishTypes[raceCarIndex]:
// An assigned eliminator selects ELIMINATED at 0x82321BF4.
// The branch at 0x82321BE8 skips that store for the invalid index.
// In that case the timeout flag at CarScoreData+0x68 selects SURVIVED,
// and the remaining cars are marked ESCAPED.
void OnlineRoadRageModeScoring::CalculateBlueTeamFinishTypes(const ScoringSystem* lpScoringSystem,
                                                             BlueTeamSortData* lpaBlueRows,
                                                             s32 liNumBlue)
{
    for (s32 li = 0; li < liNumBlue; ++li)
    {
        const EActiveRaceCarIndex leRaceCarIndex = lpaBlueRows[li].meRaceCarIndex;

        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "( leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )"
                       " && ( leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_FILE, 626);

        const CarData* lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
        if (lpCarData != NULL)
        {
            const GameStateModuleIO::CarScoreData* lpScore = lpCarData->GetScoreData();
            if (lpScore->GetEliminatorRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                maeBlueTeamFinishTypes[leRaceCarIndex] = GameStateModuleIO::E_BLUE_TEAM_FINISH_TYPE_ELIMINATED;
            }
            else if (lpScore->GetTimedOut())
            {
                maeBlueTeamFinishTypes[leRaceCarIndex] = GameStateModuleIO::E_BLUE_TEAM_FINISH_TYPE_SURVIVED;
            }
            else
            {
                maeBlueTeamFinishTypes[leRaceCarIndex] = GameStateModuleIO::E_BLUE_TEAM_FINISH_TYPE_ESCAPED;
            }
        }
    }
}

// X360 @ 0x82321AA0. The red (chaser) team wins if EITHER the blue team is fully eliminated OR
// every blue-team (runner) car has timed out. The X360 walks all cars: GetTeam() == 2 (blue) and
// !GetTimedOut() (CarScoreData +0x68) means a runner is still in the game, which clears the
// "all blue timed out" flag.
bool OnlineRoadRageModeScoring::CheckForRedTeamWin(const ScoringSystem* lpScoringSystem, s32 liNumberOfCars)
{
    (void)liNumberOfCars;

    bool lbAllBlueTimedOut = true;

    for (s32 leEnumIndex = 0; leEnumIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leEnumIndex)
    {
        const EActiveRaceCarIndex leSlot = static_cast<EActiveRaceCarIndex>(leEnumIndex);

        const CarData* lpCarData = lpScoringSystem->GetCarData(leSlot);
        if (lpCarData != NULL)
        {
            if (lpCarData->GetTeam() == GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM &&
                !lpCarData->GetScoreData()->GetTimedOut())
            {
                lbAllBlueTimedOut = false;
                break;
            }
        }

        CGS_ASSERT_AT(leEnumIndex + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE_BURNOUTCONSTANTS, 39 /* ARTIST 0x82321B04 */);

    }

    return lpScoringSystem->IsBlueTeamEliminated() || lbAllBlueTimedOut;
}

// X360 @ 0x82314FA0. qsort comparator that ranks two results-table rows. Empty slots (id == -1)
// sort last. Otherwise the precedence (mirroring the X360 control flow) ranks a SETTLED car
// (finished / timed-out / disconnected) ahead of a still-active one; within the settled tier it
// orders by the assigned standings position (+0x58 / miOnlineFinishPositionScore) then timed-out flag,
// with the row pointer ordering as the final deterministic tie-break.
int OnlineRoadRageModeScoring::_CompareForTablePosition(const void* lpData1, const void* lpData2)
{
    // DWARF BrnOnlineRoadRageModeScoring.cpp:162..:165.
    const TablePositionData* lpPlayer1 = static_cast<const TablePositionData*>(lpData1);
    const TablePositionData* lpPlayer2 = static_cast<const TablePositionData*>(lpData2);
    bool lbPlayer1Racing;
    bool lbPlayer2Racing;

    CGS_ASSERT_AT(lpPlayer1, "lpPlayer1", CGS_ARTIST_FILE, 167);
    CGS_ASSERT_AT(lpPlayer2, "lpPlayer2", CGS_ARTIST_FILE, 168);

    // Still racing: no finish time, not timed out, not disconnected.
    lbPlayer1Racing = (lpPlayer1->mpScoreData->GetFinishTime().GetFloatVal() == 0.0f) &&
                      !lpPlayer1->mpScoreData->GetTimedOut() && !lpPlayer1->mpScoreData->GetDisconnected();
    lbPlayer2Racing = (lpPlayer2->mpScoreData->GetFinishTime().GetFloatVal() == 0.0f) &&
                      !lpPlayer2->mpScoreData->GetTimedOut() && !lpPlayer2->mpScoreData->GetDisconnected();

    // Empty rows sort last.
    if (lpPlayer1->mNetworkPlayerID == -1)
    {
        return 1;
    }
    if (lpPlayer2->mNetworkPlayerID == -1)
    {
        return -1;
    }

    if (lbPlayer1Racing && lbPlayer2Racing)
    {
        // Both racing: by row address.
        if (lpPlayer1 > lpPlayer2)
        {
            return 1;
        }
        else if (lpPlayer1 < lpPlayer2)
        {
            return -1;
        }
        return 0;
    }
    else if (lbPlayer1Racing)
    {
        return 1;
    }
    else if (lbPlayer2Racing)
    {
        return -1;
    }

    // Disconnected rows behind connected ones, then the online position score (+0x58), then timed-out rows behind.
    if (lpPlayer1->mpScoreData->GetDisconnected() && lpPlayer2->mpScoreData->GetDisconnected())
    {
    }
    else if (lpPlayer2->mpScoreData->GetDisconnected())
    {
        return -1;
    }
    else if (lpPlayer1->mpScoreData->GetDisconnected())
    {
        return 1;
    }
    else if (lpPlayer1->mpScoreData->GetOnlineFinishPositionScore() > lpPlayer2->mpScoreData->GetOnlineFinishPositionScore())
    {
        return -1;
    }
    else if (lpPlayer1->mpScoreData->GetOnlineFinishPositionScore() < lpPlayer2->mpScoreData->GetOnlineFinishPositionScore())
    {
        return 1;
    }
    else if (lpPlayer1->mpScoreData->GetTimedOut() && lpPlayer2->mpScoreData->GetTimedOut())
    {
    }
    else if (lpPlayer2->mpScoreData->GetTimedOut())
    {
        return -1;
    }
    else if (lpPlayer1->mpScoreData->GetTimedOut())
    {
        return 1;
    }

    if (lpPlayer1 < lpPlayer2)
    {
        return -1;
    }
    else if (lpPlayer1 > lpPlayer2)
    {
        return 1;
    }
    return 0;
}

// X360 @ 0x82315258. qsort comparator for the RED-team rows. A disconnected car sorts behind a
// connected one; otherwise the car with MORE eliminations ranks first, ties broken by network id.
int OnlineRoadRageModeScoring::_RedTeamPlayerCompare(const void* lpPlayer1, const void* lpPlayer2)
{
    s32 liResult = 0;

    CGS_ASSERT_AT(lpPlayer1,
        "lpPlayer1", CGS_ARTIST_FILE, 723 /* ARTIST 0x8231528C */);
    CGS_ASSERT_AT(lpPlayer2,
        "lpPlayer2", CGS_ARTIST_FILE, 724 /* ARTIST 0x823152B0 */);

    const RedTeamSortData* lpP1 = static_cast<const RedTeamSortData*>(lpPlayer1);
    const RedTeamSortData* lpP2 = static_cast<const RedTeamSortData*>(lpPlayer2);

    if (lpP1->mbDisconnected && lpP2->mbDisconnected)
    {
        // both disconnected: tie-break by id
        CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
        return liResult;
    }
    if (lpP2->mbDisconnected)
    {
        return -1;                       // P1 connected outranks a disconnected P2
    }
    if (lpP1->mbDisconnected)
    {
        return 1;                        // P1 disconnected ranks behind P2
    }

    // Both connected: more eliminations ranks first.
    if (lpP1->miEliminations > lpP2->miEliminations)
    {
        return -1;
    }
    if (lpP1->miEliminations < lpP2->miEliminations)
    {
        return 1;
    }

    // Equal eliminations: tie-break by id.
    CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
    return liResult;
}

// X360 @ 0x82315338. qsort comparator for the BLUE-team (runner) rows. Tiers (per the asm):
// still-running (finishTime==0 && !timedOut && !disconnected) ranks BEHIND any settled car
// (settled-vs-running -> -1/+1, both-running -> distance+id); then among settled cars,
// disconnected pairs tie-break by distance+id (disconnected outranked by connected);
// then among connected-settled cars, "finished" (finishTime>0 && !timedOut) ranks ahead
// (both finished -> finish-time+id); then NEITHER-finished orders by takedowns (more first),
// then eliminated tier (distance+id), then timed-out tier (distance+id), then finish-time+id.
int OnlineRoadRageModeScoring::_BlueTeamPlayerCompare(const void* lpData1, const void* lpData2)
{
    // DWARF BrnOnlineRoadRageModeScoring.cpp:769..775: the two row pointers, the four bools, liResult.
    const BlueTeamSortData* lpPlayer1 = static_cast<const BlueTeamSortData*>(lpData1);
    const BlueTeamSortData* lpPlayer2 = static_cast<const BlueTeamSortData*>(lpData2);
    bool lbPlayer1Playing;
    bool lbPlayer2Playing;
    bool lbPlayer1CrossedFinishLine;
    bool lbPlayer2CrossedFinishLine;
    s32 liResult = 0;

    CGS_ASSERT_AT(lpPlayer1, "lpPlayer1", CGS_ARTIST_FILE, 777);
    CGS_ASSERT_AT(lpPlayer2, "lpPlayer2", CGS_ARTIST_FILE, 778);

    // Top-level "still running": finish time exactly zero AND not timed-out AND not disconnected.
    lbPlayer1Playing =
        (lpPlayer1->mFinishTime.GetFloatVal() == 0.0f) && !lpPlayer1->mbTimedOut && !lpPlayer1->mbDisconnected;
    lbPlayer2Playing =
        (lpPlayer2->mFinishTime.GetFloatVal() == 0.0f) && !lpPlayer2->mbTimedOut && !lpPlayer2->mbDisconnected;

    // Every pair test is spelled `a && b`, `a`, `b`: ARTIST tests the first flag again after the second fails (0x82315478,
    // 0x823154C8, 0x82315568, 0x823155B4, 0x823155E0). The network-player-id comparison closes every tied tier
    // (PS3 :877 / :878, side by side).
    if (lbPlayer1Playing && lbPlayer2Playing)
    {
        CompareDistanceToFinish(lpPlayer1->mfDistanceToFinish, lpPlayer2->mfDistanceToFinish, &liResult);
        CompareNetworkPlayerID(lpPlayer1->mNetworkPlayerID, lpPlayer2->mNetworkPlayerID, &liResult);
    }
    else if (lbPlayer1Playing)
    {
        return 1;
    }
    else if (lbPlayer2Playing)
    {
        return -1;
    }
    else if (lpPlayer1->mbDisconnected && lpPlayer2->mbDisconnected)
    {
        CompareDistanceToFinish(lpPlayer1->mfDistanceToFinish, lpPlayer2->mfDistanceToFinish, &liResult);
        CompareNetworkPlayerID(lpPlayer1->mNetworkPlayerID, lpPlayer2->mNetworkPlayerID, &liResult);
    }
    else if (lpPlayer2->mbDisconnected)
    {
        return -1;
    }
    else if (lpPlayer1->mbDisconnected)
    {
        return 1;
    }
    else
    {
        // Crossed the line: a finish time above zero and not timed out.
        lbPlayer1CrossedFinishLine = (lpPlayer1->mFinishTime.GetFloatVal() > 0.0f) && !lpPlayer1->mbTimedOut;
        lbPlayer2CrossedFinishLine = (lpPlayer2->mFinishTime.GetFloatVal() > 0.0f) && !lpPlayer2->mbTimedOut;

        if (lbPlayer1CrossedFinishLine && lbPlayer2CrossedFinishLine)
        {
            CompareFinishTime(&lpPlayer1->mFinishTime, &lpPlayer2->mFinishTime, &liResult);
            CompareNetworkPlayerID(lpPlayer1->mNetworkPlayerID, lpPlayer2->mNetworkPlayerID, &liResult);
        }
        else if (lbPlayer1CrossedFinishLine)
        {
            return -1;
        }
        else if (lbPlayer2CrossedFinishLine)
        {
            return 1;
        }
        else if (lpPlayer1->miTakedowns > lpPlayer2->miTakedowns)
        {
            return -1;
        }
        else if (lpPlayer1->miTakedowns < lpPlayer2->miTakedowns)
        {
            return 1;
        }
        else if (lpPlayer1->mbEliminated && lpPlayer2->mbEliminated)
        {
            CompareDistanceToFinish(lpPlayer1->mfDistanceToFinish, lpPlayer2->mfDistanceToFinish, &liResult);
            CompareNetworkPlayerID(lpPlayer1->mNetworkPlayerID, lpPlayer2->mNetworkPlayerID, &liResult);
        }
        else if (lpPlayer2->mbEliminated)
        {
            return -1;
        }
        else if (lpPlayer1->mbEliminated)
        {
            return 1;
        }
        else if (lpPlayer1->mbTimedOut && lpPlayer2->mbTimedOut)
        {
            CompareDistanceToFinish(lpPlayer1->mfDistanceToFinish, lpPlayer2->mfDistanceToFinish, &liResult);
            CompareNetworkPlayerID(lpPlayer1->mNetworkPlayerID, lpPlayer2->mNetworkPlayerID, &liResult);
        }
        else if (lpPlayer2->mbTimedOut)
        {
            return -1;
        }
        else if (lpPlayer1->mbTimedOut)
        {
            return 1;
        }
        else
        {
            CompareFinishTime(&lpPlayer1->mFinishTime, &lpPlayer2->mFinishTime, &liResult);
            CompareNetworkPlayerID(lpPlayer1->mNetworkPlayerID, lpPlayer2->mNetworkPlayerID, &liResult);
        }
    }
    return liResult;
}

// X360 @ 0x8232ED70. Build one results-table row per car (falling back to a cleared CarScoreData
// for empty slots), sort the rows with _CompareForTablePosition, then walk the sorted list writing
// each car's final standings position into its CarScoreData (+0x5C) and into the base player-position
// table.
void OnlineRoadRageModeScoring::CalculatePositionsInResultsTable(ScoringSystem* lpScoringSystem,
                                                                 s32 liNumberOfCars)
{
    // DWARF (BrnGameStateScoringAndModesUnity CU, BrnOnlineRoadRageModeScoring.cpp:324..:328): locals
    // laTablePositionData, leIndex, lpCarData, lEmptyCarData (a CarData, ARTIST 0x8232ED8C: the CarScoreData
    // constructor, ClearData and CarData::Construct's stores inline) and liIndex; calls CarData(), CarData::Construct,
    // operator++ and SetPlayerPosition. An empty slot reads the empty record's own race-car index (8) and network id
    // (-1); the row's team is ScoringSystem::GetPlayerTeam, inlined from the unity (its assert is
    // BrnScoringSystem.cpp:1549, ARTIST 0x8232EE40).
    TablePositionData laTablePositionData[E_ACTIVE_RACE_CAR_INDEX_COUNT];
    CarData lEmptyCarData;
    lEmptyCarData.Construct();

    for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leIndex++)
    {
        CarData* lpCarData = lpScoringSystem->GetCarData(leIndex);
        if (lpCarData == NULL)
        {
            lpCarData = &lEmptyCarData;
        }

        laTablePositionData[leIndex].meRaceCarIndex   = lpCarData->GetActiveRaceCarIndex();
        laTablePositionData[leIndex].mNetworkPlayerID = lpCarData->GetNetworkPlayerID();
        laTablePositionData[leIndex].mbRedTeamWon     = mbRedTeamWon;
        laTablePositionData[leIndex].mePlayerTeam     = lpScoringSystem->GetPlayerTeam(leIndex);
        laTablePositionData[leIndex].mpScoreData      = lpCarData->GetScoreData();
    }

    qsort(laTablePositionData, E_ACTIVE_RACE_CAR_INDEX_COUNT, sizeof(TablePositionData),
          OnlineRoadRageModeScoring::_CompareForTablePosition);

    for (s32 liIndex = 0; liIndex < liNumberOfCars; ++liIndex)
    {
        // ARTIST 0x8232EED4..0x8232EEE0 stores the position into the record and reads it straight back for
        // SetPlayerPosition.
        laTablePositionData[liIndex].mpScoreData->SetOnlineFinishPosition(liIndex);
        SetPlayerPosition(laTablePositionData[liIndex].meRaceCarIndex,
                          laTablePositionData[liIndex].mpScoreData->GetOnlineStandingsPosition());
    }
}

// X360 @ 0x8232EF00. Drives the full Road-Rage end-of-update scoring pass: refresh the base team
// table, decide whether the red team won, seed + gather the per-team sort rows, count eliminations,
// classify blue-team finishes, sort each team, assign per-team standings, then resolve the combined
// results table.
void OnlineRoadRageModeScoring::UpdatePlayerPoints(ScoringSystem* lpScoringSystem, s32 liNumberOfCars)
{
    // DWARF BrnOnlineRoadRageModeScoring.cpp:375..:387.
    RedTeamSortData                          laRedTeamResults[E_ACTIVE_RACE_CAR_INDEX_COUNT];
    BlueTeamSortData                         laBlueTeamResults[E_ACTIVE_RACE_CAR_INDEX_COUNT];
    s32                                      liIndex;
    EActiveRaceCarIndex                      leRaceCarIndex;
    s32                                      liNumRedTeam  = 0;
    s32                                      liNumBlueTeam = 0;
    s32                                      liMaxRedPoints;
    s32                                      liMaxBluePoints;
    CarData*                                 lpCarData;
    const CarData*                           lpPreviousPlayerCarData;
    GameStateModuleIO::CarScoreData*         lpCarScoreData;
    const GameStateModuleIO::CarScoreData*   lpPreviousPlayerCarScoreData;
    GameStateModuleIO::EPlayerTeam           lePlayerTeam;

    CGS_ASSERT_AT(lpScoringSystem, "lpScoringSystem", CGS_ARTIST_FILE, 389);

    UpdatePlayerTeams(lpScoringSystem, liNumberOfCars);
    mbRedTeamWon = CheckForRedTeamWin(lpScoringSystem, liNumberOfCars);
    InitialisePlayerArrayData(laRedTeamResults, laBlueTeamResults);
    CalculateRedTeamEliminations(lpScoringSystem);

    // Gather one row per car into its team's table.
    for (leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
    {
        lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
        if (lpCarData)
        {
            lpCarScoreData = lpCarData->GetScoreData();
            lePlayerTeam   = lpCarData->GetTeam();

            CGS_ASSERT_AT(lePlayerTeam == GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM || lePlayerTeam == GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM,
                          "Online Road Rage player with no team\n", CGS_ARTIST_FILE, 412);

            if (lePlayerTeam == GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM)
            {
                laRedTeamResults[liNumRedTeam].meRaceCarIndex   = lpCarData->GetActiveRaceCarIndex();
                laRedTeamResults[liNumRedTeam].mNetworkPlayerID = lpCarData->GetNetworkPlayerID();
                laRedTeamResults[liNumRedTeam].mbTimedOut       = false;
                laRedTeamResults[liNumRedTeam].mbDisconnected   = lpCarScoreData->GetDisconnected();
                laRedTeamResults[liNumRedTeam].miEliminations   = maiEliminationCount[leRaceCarIndex];
                ++liNumRedTeam;
            }
            else if (lePlayerTeam == GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
            {
                laBlueTeamResults[liNumBlueTeam].meRaceCarIndex     = lpCarData->GetActiveRaceCarIndex();
                laBlueTeamResults[liNumBlueTeam].mNetworkPlayerID   = lpCarData->GetNetworkPlayerID();
                laBlueTeamResults[liNumBlueTeam].mbTimedOut         = lpCarScoreData->GetTimedOut();
                laBlueTeamResults[liNumBlueTeam].mbEliminated       = (lpCarScoreData->GetEliminatorRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID);
                laBlueTeamResults[liNumBlueTeam].mbDisconnected     = lpCarScoreData->GetDisconnected();
                laBlueTeamResults[liNumBlueTeam].mfDistanceToFinish = lpCarScoreData->GetDistanceToFinishLive();
                laBlueTeamResults[liNumBlueTeam].mFinishTime        = lpCarScoreData->GetFinishTime();
                laBlueTeamResults[liNumBlueTeam].miTakedowns        = lpCarScoreData->GetTakedowns();
                ++liNumBlueTeam;
            }
        }
    }

    if (liNumBlueTeam != 0 && liNumRedTeam != 0)
    {
        CalculateBlueTeamFinishTypes(lpScoringSystem, laBlueTeamResults, liNumBlueTeam);

        CGS_ASSERT_STREAM_AT(liNumBlueTeam > 0, "Blue team has " << liNumBlueTeam << " members.", CGS_ARTIST_FILE, 447);
        CGS_ASSERT_STREAM_AT(liNumBlueTeam <= 7, "Blue team has " << liNumBlueTeam << " members.", CGS_ARTIST_FILE, 448);
        CGS_ASSERT_STREAM_AT(liNumRedTeam > 0, "Red team has " << liNumRedTeam << " members.", CGS_ARTIST_FILE, 449);
        CGS_ASSERT_STREAM_AT(liNumRedTeam <= 7, "Red team has " << liNumRedTeam << " members.", CGS_ARTIST_FILE, 450);

        qsort(laBlueTeamResults, liNumBlueTeam, sizeof(BlueTeamSortData), OnlineRoadRageModeScoring::_BlueTeamPlayerCompare);
        qsort(laRedTeamResults, liNumRedTeam, sizeof(RedTeamSortData), OnlineRoadRageModeScoring::_RedTeamPlayerCompare);

        // The winning team takes the top points.
        if (mbRedTeamWon)
        {
            liMaxRedPoints  = liNumberOfCars;
            liMaxBluePoints = liNumberOfCars - liNumRedTeam;
        }
        else
        {
            liMaxRedPoints  = liNumberOfCars - liNumBlueTeam;
            liMaxBluePoints = liNumberOfCars;
        }

        for (liIndex = 0; liIndex < liNumRedTeam; ++liIndex)
        {
            leRaceCarIndex = laRedTeamResults[liIndex].meRaceCarIndex;

            CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 473);
            CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 474);

            lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
            CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 477);

            lpCarScoreData = lpCarData->GetScoreData();
            lpCarScoreData->SetOnlineRacePoints(liMaxRedPoints - liIndex);

            // As many eliminations as the car in front: the same points.
            if (liIndex > 0 && maiEliminationCount[leRaceCarIndex] == maiEliminationCount[laRedTeamResults[liIndex - 1].meRaceCarIndex])
            {
                lpPreviousPlayerCarData = lpScoringSystem->GetCarData(laRedTeamResults[liIndex - 1].meRaceCarIndex);
                CGS_ASSERT_AT(lpPreviousPlayerCarData, "lpPreviousPlayerCarData", CGS_ARTIST_FILE, 491);

                lpPreviousPlayerCarScoreData = lpPreviousPlayerCarData->GetScoreData();
                lpCarScoreData->SetOnlineRacePoints(lpPreviousPlayerCarScoreData->GetOnlineFinishPositionScore());
            }

            if (lpCarScoreData->GetDisconnected())
            {
                lpCarScoreData->SetOnlineRacePoints(0);
            }
        }

        for (liIndex = 0; liIndex < liNumBlueTeam; ++liIndex)
        {
            leRaceCarIndex = laBlueTeamResults[liIndex].meRaceCarIndex;

            CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 511);
            CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 512);

            lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
            CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 515);

            lpCarScoreData = lpCarData->GetScoreData();
            lpCarScoreData->SetOnlineRacePoints(liMaxBluePoints - liIndex);

            // Both timed out the same distance from the finish: the same points.
            if (liIndex > 0 && laBlueTeamResults[liIndex].mbTimedOut && laBlueTeamResults[liIndex - 1].mbTimedOut &&
                laBlueTeamResults[liIndex].mfDistanceToFinish == laBlueTeamResults[liIndex - 1].mfDistanceToFinish)
            {
                lpPreviousPlayerCarData = lpScoringSystem->GetCarData(laBlueTeamResults[liIndex - 1].meRaceCarIndex);
                CGS_ASSERT_AT(lpPreviousPlayerCarData, "lpPreviousPlayerCarData", CGS_ARTIST_FILE, 531);

                lpPreviousPlayerCarScoreData = lpPreviousPlayerCarData->GetScoreData();
                lpCarScoreData->SetOnlineRacePoints(lpPreviousPlayerCarScoreData->GetOnlineFinishPositionScore());
            }

            if (lpCarScoreData->GetDisconnected())
            {
                lpCarScoreData->SetOnlineRacePoints(0);
            }
        }

        CalculatePositionsInResultsTable(lpScoringSystem, liNumberOfCars);

        for (leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
        {
            lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
            if (lpCarData)
            {
                CGS_ASSERT_AT(GetCurrentPlayerTeam(leRaceCarIndex) != GameStateModuleIO::E_PLAYER_TEAM_NONE,
                              "GetCurrentPlayerTeam(leRaceCarIndex) != GsmIO::E_PLAYER_TEAM_NONE", CGS_ARTIST_FILE, 556);
                CGS_ASSERT_AT((GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM == GetCurrentPlayerTeam(leRaceCarIndex)) ||
                              (GameStateModuleIO::E_BLUE_TEAM_FINISH_TYPE_COUNT != maeBlueTeamFinishTypes[leRaceCarIndex]),
                              "(GsmIO::E_PLAYER_TEAM_RED_TEAM == GetCurrentPlayerTeam(leRaceCarIndex)) || "
                              "(GsmIO::E_BLUE_TEAM_FINISH_TYPE_COUNT != maeBlueTeamFinishTypes[leRaceCarIndex])", CGS_ARTIST_FILE, 559);
            }
        }
    }
}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BURNOUTCONSTANTS
