#include <float.h>
#include <string.h> // memcpy
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // CgsDev::Log::gpDebugPrint / Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\Scoring/BrnScoringSystem.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE_BRNSCORINGSYSTEM "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnScoringSystem.cpp"
// ============================================================================
// BrnScoringSystem_Lookup.cpp
// ============================================================================
// Bodies for the "Lookup" group of BrnGameState::ScoringSystem (keystone header
// BrnScoringSystem.h lines 477-541): the network-round-data save, the per-car record
// lookups (GetCarData / GetCarDataFromPlayerScoringIndex / GetPlayerScoringIndex /
// IsPlayerInScoringSystem), the network-player roster counts, team iteration, the
// burnout-skillz tally, and the online finish-position query.
//
// Each body is reconstructed from its X360 pseudocode (addresses in the per-method
// comments) and accesses ScoringSystem members BY NAME. The X360 search loops walk the
// per-car records (maCarData[8]) comparing each record's stored race-car index or network
// player id; the optimizer's pointer-stride form (++ptr by 86 dwords == 344 bytes ==
// sizeof(CarData) on X360) is reconstructed back to a clean indexed loop.
//
namespace BrnGameState
{
// ----------------------------------------------------------------------------
// per-car record lookup -- the keystone surface the cluster-1 scorers call.
// ----------------------------------------------------------------------------

// X360 0x8231DCD0 (mutable). Linear search over maCarData[] for the slot whose stored
// active-race-car index matches leActiveRaceCarIndex; NULL if none. The X360 bound assert
// is the combined "(>= 0) && (< COUNT)" form on the unsigned argument.
CarData* ScoringSystem::GetCarData(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                  "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                  CGS_ARTIST_FILE, 2813);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetActiveRaceCarIndex() == leActiveRaceCarIndex)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x8231DC18 (const).
const CarData* ScoringSystem::GetCarData(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                  "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                  CGS_ARTIST_FILE, 2793);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetActiveRaceCarIndex() == leActiveRaceCarIndex)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x8231DD88 (non-const, by network id). Linear search for the slot whose stored network
// player id matches lID; NULL if none.
CarData* ScoringSystem::GetCarData(BrnNetwork::NetworkPlayerID lID)
{
    CGS_ASSERT_AT(lID != CgsNetwork::K_INVALID_PLAYER_ID,
                  "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 2832);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetNetworkPlayerID() == lID)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x8231DD88 (const twin, by network id).
const CarData* ScoringSystem::GetCarData(BrnNetwork::NetworkPlayerID lID) const
{
    CGS_ASSERT_AT(lID != CgsNetwork::K_INVALID_PLAYER_ID,
                  "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 2832);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetNetworkPlayerID() == lID)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x82310E30 (non-const). Direct index by player scoring slot -- no match search.
CarData* ScoringSystem::GetCarDataFromPlayerScoringIndex(GameStateModuleIO::EPlayerScoringIndex leIndex)
{
    // ARTIST 0x82310E44: the range test fails into a streamed message ("lePlayerScoringIndex=" then the index,
    // BrnScoringSystem.h line 2869), not the condition text.
    CGS_ASSERT_STREAM_AT((leIndex >= GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT),
                         "lePlayerScoringIndex=" << leIndex, CGS_ARTIST_FILE, 2869);
    return &maCarData[leIndex];
}

// X360 0x82310EF0 (const twin; ARTIST export is unnamed). Same body as the non-const copy with its own streamed
// assert line (BrnScoringSystem.h line 2878, li r5,0xb3e at 0x82310F84).
const CarData* ScoringSystem::GetCarDataFromPlayerScoringIndex(GameStateModuleIO::EPlayerScoringIndex leIndex) const
{
    CGS_ASSERT_STREAM_AT((leIndex >= GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT),
                         "lePlayerScoringIndex=" << leIndex, CGS_ARTIST_FILE, 2878);
    return &maCarData[leIndex];
}

// GetPlayerScoringIndex(EActiveRaceCarIndex) is header-inline (BrnScoringSystem.h, DWARF :1081).

// X360 0x8231DE38 (network-id form). Player scoring slot whose stored network player id matches
// lID; fires the "not found in scoring system" assert and returns slot 0 if absent.
GameStateModuleIO::EPlayerScoringIndex ScoringSystem::GetPlayerScoringIndex(BrnNetwork::NetworkPlayerID lNetworkPlayerID) const
{
    CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 2906);

    for (GameStateModuleIO::EPlayerScoringIndex leIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leIndex++)
    {
        if (maCarData[leIndex].GetNetworkPlayerID() == lNetworkPlayerID)
        {
            return leIndex;
        }
    }

    CGS_FAIL_STREAM_AT("NetworkPlayerID " << lNetworkPlayerID << " not found in scoring system", CGS_ARTIST_FILE, 2916);
    return GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
}

// X360 0x8231DFC8. A scoring slot is "in the system" when its stored race-car index is not the
// COUNT sentinel.
bool ScoringSystem::IsPlayerInScoringSystem(GameStateModuleIO::EPlayerScoringIndex leIndex) const
{
    CGS_ASSERT_AT(leIndex >= GameStateModuleIO::E_PLAYER_SCORING_INDEX_0,
        "lePlayerScoringIndex >= GsmIO::E_PLAYER_SCORING_INDEX_0", CGS_ARTIST_FILE, 2924 /* ARTIST 0x8231DFF4 */);

    CGS_ASSERT_AT(leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT,
        "lePlayerScoringIndex < GsmIO::E_PLAYER_SCORING_INDEX_COUNT", CGS_ARTIST_FILE, 2925 /* ARTIST 0x8231E018 */);


    return maCarData[leIndex].GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_COUNT;
}

// X360 0x8231E050. True if any scoring slot's stored network player id matches lID.
bool ScoringSystem::IsNetworkPlayerInScoringSystem(BrnNetwork::NetworkPlayerID lID) const
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maCarData[leScoreIndex].GetNetworkPlayerID() == lID)
        {
            return true;
        }
    }
    return false;
}

// ----------------------------------------------------------------------------
// network-player roster counts.
// ----------------------------------------------------------------------------

// X360 0x82311020. Count of scoring slots whose race-car index is not the COUNT sentinel.
s32 ScoringSystem::GetNumberOfNetworkPlayers() const
{
    s32 liCount = 0;
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maCarData[leScoreIndex].GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_COUNT)
        {
            ++liCount;
        }
    }
    return liCount;
}

// X360 0x823560B8. Count of assigned slots that have not disconnected.
s32 ScoringSystem::GetNumberOfNetworkPlayersStillConnected() const
{
    s32 liCount = 0;
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        const CarData& lCar = maCarData[leScoreIndex];
        if (lCar.GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_COUNT && !lCar.GetScoreData()->GetDisconnected())
        {
            ++liCount;
        }
    }
    return liCount;
}

// X360 0x82311098. All race cars are setup once no scoring slot still holds the INVALID (-1)
// race-car index; returns false on the first unassigned slot.
bool ScoringSystem::AreAllRaceCarsSetup() const
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maCarData[leScoreIndex].GetActiveRaceCarIndex() == E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            return false;
        }
    }
    return true;
}

// ----------------------------------------------------------------------------
// team iteration.
// ----------------------------------------------------------------------------

// X360 0x82320270. Next active-race-car (after leRaceCarIndex, or from slot 0 when INVALID) that
// belongs to team leTeam; E_ACTIVE_RACE_CAR_INDEX_INVALID if none.
EActiveRaceCarIndex ScoringSystem::GetNextTeamMember(EActiveRaceCarIndex leRaceCarIndex,
                                                     GameStateModuleIO::EPlayerTeam leTeam) const
{
    CGS_ASSERT_AT((leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) || (leRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID),
               "( leLastActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 ) || ( leLastActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID )", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2454);
    CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leLastActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2455);
    CGS_ASSERT_AT(leTeam >= GameStateModuleIO::E_PLAYER_TEAM_NONE, "leTeam >= GsmIO::E_PLAYER_TEAM_START", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2457);
    CGS_ASSERT_AT(leTeam < GameStateModuleIO::E_PLAYER_TEAM_COUNT, "leTeam < GsmIO::E_PLAYER_TEAM_COUNT", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2458);

    // DWARF's leActiveRaceCarIndex (BrnScoringSystem.cpp:2345): the walk starts at slot 0, or one past the
    // last member through the range-asserting operator++ (ARTIST 0x82320354), then runs on through it.
    EActiveRaceCarIndex leActiveRaceCarIndex;
    if (leRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
    {
        leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
    }
    else
    {
        leActiveRaceCarIndex = leRaceCarIndex;
        leActiveRaceCarIndex++;
    }

    for (; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        const CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
        if (lpCarData != NULL && lpCarData->GetTeam() == leTeam)
        {
            return leActiveRaceCarIndex;
        }
    }
    return E_ACTIVE_RACE_CAR_INDEX_INVALID;
}

// ----------------------------------------------------------------------------
// burnout-skillz tally.
// ----------------------------------------------------------------------------

// The by-index entry point, and it is TWO-STAGE -- it does NOT index the skillz arrays itself.
// Stage 1 walks the per-car scoring records (maCarData[], the console's +0x5044 field / +0x158
// stride walk over each record's stored active-race-car index) for the slot matching
// leRaceCarIndex and reads that record's network player id (the next word, +0x5048). Stage 2 is
// the by-key twin below, which matches that id against the parallel id array and returns the
// matching skillz record. No car record for the index => NULL, without ever touching the twin.
BurnoutSkillzData* ScoringSystem::GetBurnoutSkillzData(EActiveRaceCarIndex leRaceCarIndex)
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maCarData[leScoreIndex].GetActiveRaceCarIndex() == leRaceCarIndex)
        {
            return GetBurnoutSkillzData(maCarData[leScoreIndex].GetNetworkPlayerID());
        }
    }
    return NULL;
}

// Stage 2 / the by-network-id overload: slot of maBurnoutSkillzData[] whose parallel player id
// matches lID; NULL when no slot matches.
BurnoutSkillzData* ScoringSystem::GetBurnoutSkillzData(BrnNetwork::NetworkPlayerID lID)
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maBurnoutSkillzPlayerIDs[leScoreIndex] == lID)
        {
            return &maBurnoutSkillzData[leScoreIndex];
        }
    }
    return NULL;
}

// X360 0x823561D0. Register lID in the skillz tally: if already present, just clear its data;
// otherwise claim the first free (-1) parallel slot, record the id, and clear the data.
void ScoringSystem::AddPlayerBurnoutSkillz(BrnNetwork::NetworkPlayerID lID, BrnNetwork::NetworkPlayerID lOtherID)
{
    BurnoutSkillzData* lpData = GetBurnoutSkillzData(lID);
    if (lpData == NULL)
    {
        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            if (maBurnoutSkillzPlayerIDs[leScoreIndex] == CgsNetwork::K_INVALID_PLAYER_ID)
            {
                maBurnoutSkillzPlayerIDs[leScoreIndex] = lID;
                maBurnoutSkillzData[leScoreIndex].Clear();

                // The message-filter-gated log line the console prints once the slot is claimed (0x82356304).
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "TOBY: Player added to burnout skillz. Player id:" << lID;
                }
                return;
            }
        }

        CGS_FAIL_STREAM_AT("Could not find room in burnout skillz for player id:" << lID, CGS_ARTIST_FILE, 3511);
    }
    else
    {
        // ARTIST 0x82356384: both failures stream their id (BrnScoringSystem.h lines 3516 / 3511).
        CGS_ASSERT_STREAM_AT(lID == lOtherID, "WARNING: Player already in burnout skillz for player id:" << lID, CGS_ARTIST_FILE, 3516);
        lpData->Clear();
    }
}

// X360 0x82311198. Clear every skillz record and free every parallel id slot (-1).
void ScoringSystem::ClearAllBurnoutSkillzData()
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        maBurnoutSkillzData[leScoreIndex].Clear();
        maBurnoutSkillzPlayerIDs[leScoreIndex] = CgsNetwork::K_INVALID_PLAYER_ID;
    }
}

// X360 0x82311210. Clear and release the skillz slot matching lID (no-op if not present).
void ScoringSystem::ClearPlayersBurnoutSkillzData(BrnNetwork::NetworkPlayerID lID)
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maBurnoutSkillzPlayerIDs[leScoreIndex] == lID)
        {
            maBurnoutSkillzData[leScoreIndex].Clear();
            maBurnoutSkillzPlayerIDs[leScoreIndex] = CgsNetwork::K_INVALID_PLAYER_ID;
            return;
        }
    }
}

// X360 0x82356138. Copy lpData into the skillz slot matching lID (no-op if not present). The
// X360 build does a raw 56-byte memcpy; the clean form is a value copy of the record.
void ScoringSystem::SetBurnoutSkillzData(BrnNetwork::NetworkPlayerID lID, const BurnoutSkillzData* lpData)
{
    for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
    {
        if (maBurnoutSkillzPlayerIDs[leScoreIndex] == lID)
        {
            std::memcpy(&maBurnoutSkillzData[leScoreIndex], lpData, sizeof(BurnoutSkillzData));
            return;
        }
    }
}

// ----------------------------------------------------------------------------
// online finish position.
// ----------------------------------------------------------------------------

// X360 0x823112A8. Forward to the current online-mode scorer's per-car finishing position.
s32 ScoringSystem::GetOnlineFinishPosition(EActiveRaceCarIndex leRaceCarIndex)
{
    CGS_ASSERT_AT(mpCurrentOnlineModeScoring != NULL,
        "mpCurrentOnlineModeScoring", CGS_ARTIST_FILE, 3526 /* ARTIST 0x823112D8 */);

    CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 3527 /* ARTIST 0x823112FC */);

    CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 3528 /* ARTIST 0x82311320 */);


    return mpCurrentOnlineModeScoring->GetPlayerPosition(leRaceCarIndex);
}

// ----------------------------------------------------------------------------
// network round data -- the per-round save into the online-results aggregate.
// ----------------------------------------------------------------------------

// X360 0x8232BC78. End-of-round bookkeeping into mOnlineGameResults. Looks up the round's car
// (by network player id, or by race-car index when lID is the invalid -1), then:
//   * stamps mCarUsed with the car id,
//   * accumulates the per-car cumulative stats (meters driven + the five takedown counters),
//   * advances mSecondsInEvent by the round's elapsed time (the car's recorded finish time when it
//     has one, else the time since the mode timer started), and
//   * dispatches by online game mode into SetRaceResults (online race) or SetStuntResults
//     (online fugitive / free-burn / mode-end) keyed by the post-incremented round-write cursor.
//
// ARTIST receives the caller's game-mode discriminant as its fourth argument (r7),
// independently of the recorded results header, and switches on that live argument.
// The older DecFIGS signature lacks this target argument. The target writes the online
// results aggregate rather than the older PS3 NetworkRoundData::SetPosition path.
//
// The round-time pointer handed to SetRaceResults follows that method's committed convention: a
// two-float {seconds-as-f32, fraction} pair (SetRaceResults re-narrows word[0] back to s32 seconds).
void ScoringSystem::SaveNetworkRoundData(BrnNetwork::NetworkPlayerID lID, CgsSystem::Time lTime,
                                         EActiveRaceCarIndex leRaceCarIndex,
                                         GameStateModuleIO::EGameModeType leGameMode)
{
    CarData* lpCarData = (lID != CgsNetwork::K_INVALID_PLAYER_ID) ? GetCarData(lID) : GetCarData(leRaceCarIndex);
    CGS_ASSERT_AT(lpCarData != NULL, "lpCarData", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2226);   // ARTIST 0x8232BCC8 (li r5,0x8B2)

    if (lpCarData != NULL)
    {
        const GameStateModuleIO::CarScoreData* lpScoreData = lpCarData->GetScoreData();

        // ---- cumulative-stat header, in the order ARTIST stores it (0x4DE0, 0x4DF4, 0x4DE4, 0x4DE8, 0x4DEC, 0x4DF0,
        //      then the car id at 0x4DD0) ----
        mOnlineGameResults.mfMetersDriven += lpScoreData->GetDistanceAccumulator();
        mOnlineGameResults.miMarkedManTakedownsFor += lpScoreData->GetMarkedManTakedownsFor();
        mOnlineGameResults.miTakedownsFor += lpScoreData->GetTakedowns();
        mOnlineGameResults.miTakedownsAgainst += lpScoreData->GetTakedownsAgainst();
        mOnlineGameResults.miTraitorousTakedownsFor += lpScoreData->GetTraitorousTakedownsFor();
        mOnlineGameResults.miTraitorousTakedownsAgainst += lpScoreData->GetTraitorousTakedownsAgainst();
        mOnlineGameResults.mCarUsed = lpCarData->GetCarID();

        // ---- accumulate this round's time: the car's recorded finish time if it has one,
        //      else the time elapsed since the mode timer started (ARTIST 0x8232BD74: one Time::operator+= call
        //      after either operand). ----
        if (lpScoreData->GetFinishTime().GetFloatVal() != 0.0f)
        {
            mOnlineGameResults.mSecondsInEvent += lpScoreData->GetFinishTime();
        }
        else
        {
            // The PS3 line table of this function (BrnScoringSystem.cpp:2174) expands Time::operator- (CgsTime.h:167)
            // and no GetElapsedTime line (h:468): the original subtracts in place. ARTIST 0x8232BD90 passes
            // operator-'s returned pointer to operator+= (mr r4,r3).
            mOnlineGameResults.mSecondsInEvent += lTime - mStartTime;
        }

        // ARTIST 0x8232BC98 preserves the caller's mode in r26, then switches on it.
        switch (leGameMode)
        {
            case GameStateModuleIO::E_MODE_ONLINE_RACE:
            {
                if (lpScoreData->GetTimedOut())
                {
                    // Timed out: zero finish time, real distance-to-finish.
                    mOnlineGameResults.SetRaceResults(mOnlineGameResults.miNumberOfRoundsPlayed, CgsSystem::Time(0.0f),
                                                      GetRaceCarDistanceToFinish(leRaceCarIndex));
                }
                else
                {
                    // Finished: real finish time, zero distance.
                    mOnlineGameResults.SetRaceResults(mOnlineGameResults.miNumberOfRoundsPlayed,
                                                      GetFinishTime(leRaceCarIndex), 0.0f);
                }
                break;
            }

            case GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
            case GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
            case GameStateModuleIO::E_MODE_ONLINE_MODE_END:
            {
                const s32 liTeamStuntScore = GetTeamStuntScore(lpCarData->GetTeam());
                mOnlineGameResults.SetStuntResults(mOnlineGameResults.miNumberOfRoundsPlayed,
                                                   lpScoreData->GetOnlineStuntScore(), liTeamStuntScore);
                break;
            }

            case GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
                // No round results recorded for the free-burn lobby.
                break;

            default:
                // ARTIST 0x8232BE6C: a streamed assert (one operator<<(const char*)), BrnScoringSystem.cpp line 2287.
                CGS_FAIL_STREAM_AT("No results for this game mode", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2287);
                break;
        }
    }

    ++mOnlineGameResults.miNumberOfRoundsPlayed;
}

// ----------------------------------------------------------------------------
// full scoring-state reset.
// ----------------------------------------------------------------------------

namespace
{
    // X360 ClearData (0x8232A4A8) seeds the race distance-to-finish scalars (mfTotalRaceDistance
    // @ss+0x5CE4 and mfPlayerDistanceToFinishLastFrame @ss+0x5CE8) with the rodata float
    // flt_82CDB7D0 -- a "no valid distance yet" sentinel (the same constant another scoring body
    // compares against as `v != flt_82CDB7D0` for distances already > 200000.0). The exact magnitude
    // is recovered from the PS3 DecFIGS ScoringSystem::ClearData (0x1E364C, same source): both
    // scalars (and the per-car positioning scratch) are seeded with 3.4028235e38 == FLT_MAX. The
    // X360 0x8232A4A8 confirms the same flt_82CDB7D0 store path; the PS3 supplies the literal value.
    // RaceCarPositioningData's own distances are seeded with the same sentinel via its Construct()
    // (kept named, not hard-coded here).
    // KF_INVALID_RACE_DISTANCE: BrnWorld::KF_INVALID_DISTANCE (BrnWorldSharedConstants.h:39) at its uses
}

// X360 0x8232A4A8. Full scoring-state reset. NAMED-MEMBER semantic-parity reconstruction (NOT a
// byte-exact raw-offset rewrite): the X360 build inlines each embedded sub-object's ClearData/
// Construct and the per-field setters into one flat store block; here those operations are restored
// to their named-member form, cross-checked store-for-store against the ASM. The bool argument
// (X360 a2, DWARF lbResetCarData) gates the per-car CarData reset; the per-car positioning data is
// reset on every slot regardless. Members the semantic slice omits are simply not part of the reset.
void ScoringSystem::ClearData(bool lbResetCarData)
{
    // ---- mode timer / time limit back to the inactive (negative-seconds) state ----
    ClearModeTimer();   // mStartTime.SetSeconds(-1)  (ASM stw r27,0(r31))
    ClearTimeLimit();   // mEndTime.SetSeconds(-1)    (ASM stw r27,8(r31))

    // ---- bring every embedded sub-scorer down (ASM: the three online scorers via vtable+0x10
    //      ClearData @ss+0x4B74/0x4BF8/0x4CC0; the road-rage / crash / stunt scorers below) ----
    mOnlineRaceModeScoring.ClearData();
    mOnlineRoadRageScoring.ClearData();
    mOnlineBurningHomeRunScoring.ClearData();

    // mRoadRageModeScoring @ss+0x4B40: the ASM inlines its ClearData (zeroes the takedown counters /
    // extension state, miTargetNumTakedowns := -1, clears the four damage/active bools).
    mRoadRageModeScoring.ClearData();

    mCrashModeScoring.ClearData();                          // ASM bl CrashModeScoring::ClearData (ss+0x20)
    mStuntModeScoring.ClearData();                          // ASM vtable+0x10 @ss+0x350 (offline stunt)
    mOnlineStuntModeScoring.ClearData();                   // ASM vtable+0x10 @ss+0x2620 (online stunt)

    muTotalLaps         = 0;                                // ASM stw r30,0x4ED8 (ahead of the Time call)
    mTotalTime = 0.0f;                                     // ASM CgsSystem::Time::operator=(f32) (ss+0x10, 0.0)
    muNumCarsFinishedRace = 0;                             // ASM stw r30,0x4EDC
    mbACarHasFinishedTheRace = false;                      // ASM stb r30,0x4EFA

    // ---- per-slot reset: CarData (gated on lbResetCarData) + RaceCarPositioningData (always) ----
    for (s32 liSlot = 0; liSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; ++liSlot)
    {
        if (lbResetCarData)
        {
            CarData& lCar = maCarData[liSlot];
            // DWARF's call order (BrnScoringSystem.cpp:224): the score record, then drift, network id, car id,
            // checkpoint, team, round-start team and race-car index. The X360 build has no per-car status.
            lCar.GetScoreData()->ClearData();                          // ASM bl CarScoreData::ClearData(&maCarData[i])
            lCar.SetCarID(0);                                          // ASM std r30,-0x2C(r29)  mCarId := 0
            lCar.SetCurrentCheckPoint(0);                              // ASM stb r30 (=0)
            lCar.SetTeam(GameStateModuleIO::E_PLAYER_TEAM_NONE);       // ASM stw r30 (=0)
            lCar.SetRoundStartTeam(GameStateModuleIO::E_PLAYER_TEAM_NONE);
            lCar.SetActiveRaceCarIndex(E_ACTIVE_RACE_CAR_INDEX_COUNT); // ASM stw r25 (=8)  the COUNT free-slot sentinel
            lCar.SetNetworkPlayerID(CgsNetwork::K_INVALID_PLAYER_ID);              // ASM stw r27 (=-1)
            lCar.SetDriftDistance(0.0f);                               // ASM stfs f31,-0x1C(r29) mfCurrentDriftDistance := 0
        }

        // RaceCarPositioningData::Construct() inlined per slot (ASM r28 block @ss+0x59C0+i*0x18):
        // meActiveRaceCarIndex := -1, distances := large sentinel, miCurrentCheckpoint := -1,
        // miFinishPosition := 8, mbDisconnected := false. Kept as the named Construct() so the
        // sentinel-distance init stays owned by RaceCarPositioningData's own TU.
        maRaceCarPositioningData[liSlot].Construct();
    }

    // ---- checkpoint distance tables both cleared (ASM 0x5C60 loop: 16 floats at +0x00 and +0x40) ----
    for (s32 liCheckpoint = 0; liCheckpoint < 16; ++liCheckpoint)
    {
        mafCheckpointDistancesToFinish[liCheckpoint] = 0.0f;   // ASM stfs f31,0x40(r11)
        mafCheckpointSeparations[liCheckpoint]       = 0.0f;   // ASM stfs f31,0(r11)
    }
    SetCheckPointDistancesToFinishReady(false);                // ASM stb r30,0x5CE0

    // ---- race / player distance + timing scalars ----
    mfTotalRaceDistance                = BrnWorld::KF_INVALID_DISTANCE;  // ASM stfs f0(flt_82CDB7D0==FLT_MAX),0x5CE4
    mfPlayerDistanceToFinishLastFrame  = BrnWorld::KF_INVALID_DISTANCE;  // ASM stfs f0,0x5CE8
    mfPlayerTimeHeadingTheWrongWay     = 0.0f;                      // ASM stfs f31,0x5CEC
    mfPlayerTimeStationary             = 0.0f;                      // ASM stfs f31,0x5CF0
    mfPlayerTimeWithoutInput           = 0.0f;                      // ASM stfs f31,0x5CF4

    // ---- car-count + lead/last bookkeeping ----
    muCarsInCurrentMode               = 0;                          // ASM stw r30,0x4EE8
    muActualNumberOfCarsInCurrentMode = 0;                          // ASM stw r30,0x4EEC
    meLeadRaceCarIndex                = E_ACTIVE_RACE_CAR_INDEX_INVALID;  // ASM stw r27,0x4EF0
    meLastRaceCarIndex                = E_ACTIVE_RACE_CAR_INDEX_INVALID;  // ASM stw r27,0x4EF4
    mbNewLeader                       = false;                      // ASM stb r30,0x4EF8
    mbNewLastPlace                    = false;                      // ASM stb r30,0x4EF9

    mbPlayerElimated = false; // ARTIST clears +0x5D21; name follows DecFIGS.

    // ASM stw r30,0x5D40 -- the eliminated-race-car index list reset (DWARF SHAPE:
    // CgsContainers::Array<EActiveRaceCarIndex,7u>::Construct), i.e. drive its live count to 0.
    maEliminatedActiveRaceCarIndexs.Construct();

    miCurrentPlayerCrashedNumber = 0;                       // ASM stw r30,0x4B5C (the last store)
}

// ============================================================================================
// ScoringSystem::HasBeatenRoadRageTarget -- DWARF BrnScoringSystem.h:1180
// ============================================================================================
// Called from BrnModeManager_Finish.cpp (GetPlayersFinishPosition's road-rage arm) and from the
// road-rage / marked-man end-condition arms in BrnModeManager_UpdateMode.cpp.
//
// [!] NOT the same symbol as RoadRageModeScoring::HasBeatenRoadRageTarget (declared in
// BrnRoadRageModeScoring.h, bodied in BrnRoadRageModeScoring.cpp). That one is on the
// SUB-SCORER; this one is on ScoringSystem and forwards to it.
//
// X360: INLINED at every call site, so there is no standalone export to transcribe -- but the
// inlining is unambiguous. ModeManager::FinishCurrentMode @0x8234B978, jumptable case 3
// (E_MODE_ROAD_RAGE):
//
//   0x8234BBB4  lwz  r11, 0x58F0(r31)     ; r31 == the ModeManager
//   0x8234BBB8  lwz  r10, 0x58FC(r31)
//   0x8234BBBC  cmpw cr6, r11, r10
//   0x8234BBC4  bge  cr6, loc_8234BBCC    ; TRUE  <=>  takedowns >= target   (SIGNED, >=)
//
// mScoringSystem sits at ModeManager+0xDB0 -- independently attested by
// SendModeStopMessages @0x8234C6B0's `addi r3, r28, 0xDB0` (== &mScoringSystem, quoted in
// BrnScoringSystem.h's ClearData banner) -- so 0x58F0 == ss+0x4B40 and 0x58FC == ss+0x4B4C.
//
// OFFSET -> NAME, both ends, so no raw offset survives into the body:
//   * mRoadRageModeScoring is the embedded sub-scorer at ss+0x4B40. Pinned by its NEIGHBOURS in
//     BrnScoringSystem.h:727-729: miMaximumPlayerCrashedNumber is X360 ss+0x4B58 and
//     miCurrentPlayerCrashedNumber ss+0x4B5C, and the struct that ends just before them starts
//     at 0x4B40.
//   * Inside it, BrnRoadRageModeScoring.h's DWARF-authoritative member run puts
//     miNumTakedownsAchieved at +0x00 and miTargetNumTakedowns at +0x0C
//     (miNumTakedownsAchievedForNextExtention +0x04, muRoadRageTriggerExtension +0x08,
//     muRoadRageExtensionTime +0x0A). 0x4B40 + 0x00 == 0x4B40 and 0x4B40 + 0x0C == 0x4B4C --
//     the two words the asm reads, exactly.
// So the console's inlined pair IS RoadRageModeScoring::HasBeatenRoadRageTarget()'s own body
// (`miNumTakedownsAchieved >= miTargetNumTakedowns`), reached through the sub-scorer. Written as
// the named forward rather than re-deriving the compare here, so the two symbols cannot drift.
//
// Non-const because the DWARF declares it non-const (:1180); GetRoadRageScoring() has both
// overloads, so the non-const one binds.
// ============================================================================================
// (HasBeatenRoadRageTarget is header-inline.)

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNSCORINGSYSTEM
