#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineRaceModeScoring.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnOnlineRaceModeScoring.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnBaseOnlineModeScoring.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/GameState/BrnGameStateTypes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/System/Timer/CgsTime.h"

#include <stdlib.h> // qsort

namespace BrnGameState
{
// The lifecycle overrides below only forward to the base halves; the console's race vtable points
// Prepare / Release / ClearData / Update / WriteDataToOutput at the shared folded bodies, and
// Construct / Destruct at an empty function.
void OnlineRaceModeScoring::Construct()
{
}

void OnlineRaceModeScoring::Destruct()
{
}

bool OnlineRaceModeScoring::Prepare()
{
    return BaseOnlineModeScoring::Prepare();
}

bool OnlineRaceModeScoring::Release()
{
    return BaseOnlineModeScoring::Release();
}

// Forwards to the base team-tracking pass (the console body is a single tail branch to
// UpdatePlayerTeams).
void OnlineRaceModeScoring::Update(const ScoringSystem* lpScoringSystem, s32 liNumberOfCars)
{
    BaseOnlineModeScoring::Update(lpScoringSystem, liNumberOfCars);
}

// Awards back to INVALID and teams back to NONE, nothing of its own.
void OnlineRaceModeScoring::ClearData()
{
    BaseOnlineModeScoring::ClearData();
}

void OnlineRaceModeScoring::WriteDataToOutput(GameStateModuleIO::OnlineScoringOutputInterface* lpOutput)
{
    BaseOnlineModeScoring::WriteDataToOutput(lpOutput);
}

// X360 @ 0x82314B58. qsort comparator establishing finishing order between two race-car rows.
// Ranking precedence (highest first): valid slot > finished-and-connected (earliest time) >
// finished-but-disconnected > timed-out (nearest the finish) > still racing (nearest the finish),
// with NetworkPlayerID as the final deterministic tie-break. Empty slots (mNetworkPlayerID == -1)
// always sort last. Returns <0 if lpPlayer1 ranks ahead, >0 if behind, 0 if equal.
//
// The base Compare* helpers take an in/out accumulator and only write it while it is still 0
// (first decisive comparison wins), so the CompareFinishTime-then-CompareNetworkPlayerID pairs
// below mean "order by finish time, break ties by player id".
int OnlineRaceModeScoring::_PlayerFinishTimesCompare(const void* lpPlayer1, const void* lpPlayer2)
{
    s32 liResult = 0;

    CGS_ASSERT_AT(lpPlayer1, "lpPlayer1", CGS_ARTIST_FILE, 126);
    CGS_ASSERT_AT(lpPlayer2, "lpPlayer2", CGS_ARTIST_FILE, 127);

    const IndexToFinishTuple* lpP1 = static_cast<const IndexToFinishTuple*>(lpPlayer1);
    const IndexToFinishTuple* lpP2 = static_cast<const IndexToFinishTuple*>(lpPlayer2);

    // "Has a finish time" is derived from the time value (GetFloatVal != 0), NOT from mbFinished.
    bool lbP1HasFinishTime = (lpP1->mFinishTime.GetFloatVal() != 0.0f);
    bool lbP2HasFinishTime = (lpP2->mFinishTime.GetFloatVal() != 0.0f);

    bool lbP1StillRacing =
        !(lbP1HasFinishTime || lpP1->mbTimedOut || lpP1->mbDisconnected);
    bool lbP2StillRacing =
        !(lbP2HasFinishTime || lpP2->mbTimedOut || lpP2->mbDisconnected);

    bool lbP1FinishedButDisconnected = (lbP1HasFinishTime && lpP1->mbDisconnected);
    bool lbP2FinishedButDisconnected = (lbP2HasFinishTime && lpP2->mbDisconnected);

    // Empty slots sort last.
    if (lpP1->mNetworkPlayerID == -1)
    {
        return 1;
    }
    if (lpP2->mNetworkPlayerID == -1)
    {
        return -1;
    }

    if (lbP1FinishedButDisconnected || lbP2FinishedButDisconnected)
    {
        if (!lbP1HasFinishTime || !lbP2HasFinishTime)
        {
            // Exactly one has a finish time: the one that finished ranks ahead.
            return lbP1HasFinishTime ? -1 : 1;
        }
        // Both finished (at least one was a disconnect): order by finish time, then id.
        CompareFinishTime(&lpP1->mFinishTime, &lpP2->mFinishTime, &liResult);
        CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
        return liResult;
    }

    if (lbP1StillRacing && lbP2StillRacing)
    {
        // Both still racing: nearer the finish ranks ahead, then id.
        CompareDistanceToFinish(lpP1->mfDistanceToFinish, lpP2->mfDistanceToFinish, &liResult);
        CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
        return liResult;
    }
    if (lbP2StillRacing)
    {
        // P2 still racing, P1 settled -> P1 ranks ahead.
        return -1;
    }
    if (!lbP1StillRacing)
    {
        if (lpP1->mbDisconnected && lpP2->mbDisconnected)
        {
            // Both disconnected (neither finished): order by id.
            CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
            return liResult;
        }
        if (lpP2->mbDisconnected)
        {
            return -1;
        }
        if (!lpP1->mbDisconnected)
        {
            if (lpP1->mbTimedOut && lpP2->mbTimedOut)
            {
                // Both timed out: nearer the finish ranks ahead, then id.
                CompareDistanceToFinish(lpP1->mfDistanceToFinish, lpP2->mfDistanceToFinish, &liResult);
                CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
                return liResult;
            }
            if (lpP2->mbTimedOut)
            {
                return -1;
            }
            if (lpP1->mbTimedOut)
            {
                return 1;
            }
            // Neither timed out nor disconnected -> both finished cleanly:
            // order by finish time, then id.
            CompareFinishTime(&lpP1->mFinishTime, &lpP2->mFinishTime, &liResult);
            CompareNetworkPlayerID(lpP1->mNetworkPlayerID, lpP2->mNetworkPlayerID, &liResult);
            return liResult;
        }
    }

    // Fall-through (P1 settled / disconnected against an out-ranked P2).
    return 1;
}

// X360 @ 0x8232EB70. Builds one IndexToFinishTuple per active-race-car slot from the scoring
// system's per-car record, sorts them into finishing order with _PlayerFinishTimesCompare, then
// walks the sorted list assigning each car its finish position and its online points (places
// score liNumberOfCars, liNumberOfCars-1, ... ; a disconnected car scores 0).
//
// The per-car record is ScoringSystem::GetCarData(slot) -> CarData* (X360 sub_8231DCD0; const twin
// 0x8231DCD0, non-const 0x8231DC18 -- identical &maCarData[slot] computation). The X360 reads the
// finish time / distance / flags off the CarData's embedded CarScoreData (offset 0, via
// GetScoreData) and the network player id off the CarData itself (field @ +0x148). The race-car
// index for the row comes from the slot loop counter (X360 asm: stw leEnumIndex). When GetCarData
// returns NULL the slot is empty: score fields fall back to a cleared CarScoreData and the id to
// the -1 empty sentinel so the row sorts last.
void OnlineRaceModeScoring::UpdatePlayerPoints(ScoringSystem* lpScoringSystem, s32 liNumActiveRaceCars)
{
    // DWARF locals (BrnOnlineRaceModeScoring.cpp:241..:247): liIndex, liScore, leRaceCarIndex, laFinishTimes, lpCarData,
    // lEmptyCarData (a CarData: ARTIST 0x8232EBDC inlines the CarScoreData constructor, ClearData and CarData::Construct's
    // stores; an empty slot reads that record, its race-car index 8 and network id -1) and lpCarScoreData. The two
    // walks are the BurnoutConstants.h:39 one and a counted loop.
    IndexToFinishTuple laFinishTimes[E_ACTIVE_RACE_CAR_INDEX_COUNT];
    CarData            lEmptyCarData;

    CGS_ASSERT_AT(lpScoringSystem, "lpScoringSystem", CGS_ARTIST_FILE, 248);

    lEmptyCarData.Construct();

    // ---- gather phase: one row per active-race-car slot ------------------------------------
    for (EActiveRaceCarIndex leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
    {
        CarData* lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            lpCarData = &lEmptyCarData;
        }
        GameStateModuleIO::CarScoreData* lpCarScoreData = lpCarData->GetScoreData();

        laFinishTimes[leRaceCarIndex].mNetworkPlayerID   = lpCarData->GetNetworkPlayerID();
        laFinishTimes[leRaceCarIndex].meRaceCarIndex     = leRaceCarIndex;
        laFinishTimes[leRaceCarIndex].mFinishTime        = lpCarScoreData->GetFinishTime();
        laFinishTimes[leRaceCarIndex].mfDistanceToFinish = lpCarScoreData->GetDistanceToFinish();
        laFinishTimes[leRaceCarIndex].mbTimedOut         = lpCarScoreData->GetTimedOut();
        laFinishTimes[leRaceCarIndex].mbDisconnected     = lpCarScoreData->mbDisconnected;
        // mbFinished is left at its gather default; the sort derives "finished" from mFinishTime.
    }

    // ---- sort into finishing order ---------------------------------------------------------
    qsort(laFinishTimes, E_ACTIVE_RACE_CAR_INDEX_COUNT, sizeof(IndexToFinishTuple),
          OnlineRaceModeScoring::_PlayerFinishTimesCompare);

    // ---- assign positions + points ---------------------------------------------------------
    s32 liScore = liNumActiveRaceCars;
    for (s32 liIndex = 0; liIndex < liNumActiveRaceCars; ++liIndex)
    {
        const EActiveRaceCarIndex leRaceCarIndex = laFinishTimes[liIndex].meRaceCarIndex;
        if (leRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_COUNT)
        {
            continue; // empty slot sentinel (sorted to the tail)
        }

        CarData* lpCarData = lpScoringSystem->GetCarData(leRaceCarIndex);
        if (lpCarData != NULL)
        {
            GameStateModuleIO::CarScoreData* lpCarScoreData = lpCarData->GetScoreData();
            if (laFinishTimes[liIndex].mbDisconnected)
            {
                lpCarScoreData->miOnlineFinishPositionScore = 0;
            }
            else
            {
                lpCarScoreData->miOnlineFinishPositionScore = liScore;
                --liScore;
            }
            lpCarScoreData->miOnlineStandingsPosition = liIndex;
            SetPlayerPosition(leRaceCarIndex, liIndex);
        }
    }
}
}

#undef CGS_ARTIST_FILE
