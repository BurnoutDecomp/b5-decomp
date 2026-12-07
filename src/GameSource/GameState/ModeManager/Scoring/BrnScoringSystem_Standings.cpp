// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnScoringSystem_Standings.cpp
// ============================================================================
// Out-of-line bodies for the BrnGameState::ScoringSystem "Standings" group:
//   points leader / standings position / player team query / player-disconnect
//   tracking + the non-disconnected-player count.
//
// SHAPE from BrnScoringSystem.h (keystone); BODY reconstructed from the X360 pseudocode
// (addresses noted per method). Members accessed BY NAME -- no offset casts. The per-car
// records are reached through the keystone's GetCarData() accessors (declare-only there;
// their bodies land with the keystone's own TU) and the embedded maCarData[] array, which
// is a private ScoringSystem member visible to these member functions.
//
// The eliminator/team/time-spent group below is now unblocked: the CarScoreData layout was
// grown by its own TU, so eliminator(+0x60), eliminations(+0x64), eliminated-flag(+0xD9),
// time-in-current-team(+0x6C) and the time-spent Time fields (+0xE0/+0xE8/+0xF0) all carry
// named members + Get/Set accessors now, reached through CarData::GetScoreData().
//
// StoreCarIds is now UNBLOCKED: the keystone's ActiveRaceCarOutputInterface typedef resolves to
// the fully-declared BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface, so its
// per-car accessors (maCarsInTheRace / GetCarModelId) are reachable. Its body is appended below.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
// KI_MAX_PLAYER_TEAMS (== 9): the stunt-run free-for-all team-index bound shared with
// OnlineStuntRunModeScoring. This leaf header forward-declares ScoringSystem only (no cycle).
#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineStuntRunModeScoring.h"
#define CGS_ARTIST_FILE_BURNOUTCONSTANTS "..\\..\\..\\GameSource\\BurnoutConstants.h"
namespace BrnGameState
{
    // ------------------------------------------------------------------------
    // GetPointsLeader -- X360 0x82312648
    // Walk every car slot; the leader is the slot with the strictly-highest
    // cumulative points (ties keep the first/earliest slot, mirroring the strict
    // `>` test). Returns that car's network player id, or the K_INVALID_PLAYER_ID
    // (-1) seed when no slot has scored.
    // ------------------------------------------------------------------------
    BrnNetwork::NetworkPlayerID ScoringSystem::GetPointsLeader() const
    {
        s32 liHighestPoints = 0;
        BrnNetwork::NetworkPlayerID lPlayerIDWithMostPoints = -1;
#define CGS_ARTIST_FILE_BRNSCORINGSYSTEM "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnScoringSystem.cpp"
        // DWARF's leScoreIndex (BrnScoringSystem.cpp:1471) walks the eight scoring slots through the
        // range-asserting EPlayerScoringIndex operator++ (ARTIST 0x82312698: li r5,0x9b).
        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            const s32 liPoints = maCarData[leScoreIndex].GetCumulativePoints();
            if (liPoints > liHighestPoints)
            {
                lPlayerIDWithMostPoints = maCarData[leScoreIndex].GetNetworkPlayerID();
                liHighestPoints         = liPoints;
            }
        }

        return lPlayerIDWithMostPoints;
    }

    // ------------------------------------------------------------------------
    // GetRaceCarStandingsPosition -- X360 0x82320190
    // 1-based standings position for a car: 1 + (number of cars with strictly
    // more cumulative points). Returns E_ACTIVE_RACE_CAR_INDEX_COUNT (8) as the
    // "not found" sentinel when the car has no record.
    // ------------------------------------------------------------------------
    s32 ScoringSystem::GetRaceCarStandingsPosition(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2321);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (!lpCarData)
        {
            return E_ACTIVE_RACE_CAR_INDEX_COUNT;
        }

        const s32 liRaceCarPoints = lpCarData->GetCumulativePoints();
        s32 liRaceCarPosition = 1;
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData && lpCarData->GetCumulativePoints() > liRaceCarPoints)
            {
                ++liRaceCarPosition;
            }
        }

        return liRaceCarPosition;
    }

    // ------------------------------------------------------------------------
    // GetPlayerTeam -- X360 0x8231FDB8
    // The car's current team, or E_PLAYER_TEAM_NONE (0) when it has no record.
    // ------------------------------------------------------------------------
    GameStateModuleIO::EPlayerTeam ScoringSystem::GetPlayerTeam(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 1549);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);   // DWARF cpp:1541
        if (lpCarData == 0)
        {
            return GameStateModuleIO::E_PLAYER_TEAM_NONE;
        }
        return lpCarData->GetTeam();
    }

    // ------------------------------------------------------------------------
    // SetPlayerDisconnected -- X360 0x8231D950
    // Find the car holding this network player id and mark its per-car score
    // record disconnected. A miss leaves all records untouched (the X360 search
    // simply falls out of the loop).
    // ------------------------------------------------------------------------
    void ScoringSystem::SetPlayerDisconnected(BrnNetwork::NetworkPlayerID lID)
    {
        CGS_ASSERT_AT(lID != -1, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1872);

        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            if (maCarData[leScoreIndex].GetNetworkPlayerID() == lID)
            {
                maCarData[leScoreIndex].GetScoreData()->SetDisconnected(true);
                break;
            }
        }
    }

    // ------------------------------------------------------------------------
    // GetPlayerDisconnected -- X360 0x8231DA00
    // Look the car up by network player id and report its disconnected flag.
    // (The X360 body fires an assert and returns true when the id is not found;
    // the lookup-failure path is reproduced as that same `true` fallback.)
    // ------------------------------------------------------------------------
    bool ScoringSystem::GetPlayerDisconnected(BrnNetwork::NetworkPlayerID lID) const
    {
        CGS_ASSERT_AT(lID != -1, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 1927);

        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            if (maCarData[leScoreIndex].GetNetworkPlayerID() == lID)
            {
                return maCarData[leScoreIndex].GetScoreData()->GetDisconnected();
            }
        }

        CGS_FAIL_STREAM_AT("In " << __FUNCTION__ << " could not find network id " << lID, CGS_ARTIST_FILE, 1936);
        return true;
    }

    // ------------------------------------------------------------------------
    // GetPlayerDisconnected(EActiveRaceCarIndex) -- the SECOND overload. The X360 compiler
    // folded this header-inline into the standalone leaf sub_82326878 (it is not a named
    // export; the keystone header already cites it at :907 as "folded @0x82326878"). Dumped
    // and reproduced instruction-for-instruction this session:
    //
    //     0x82326894  cmpwi  cr6, r31, -1        ; assert if index <= E_..._INVALID
    //     0x8232689C  cmpwi  cr6, r31, 8         ; ...or >= E_ACTIVE_RACE_CAR_INDEX_COUNT
    //     0x823268B0  li     r5, 0x76C           ; BrnScoringSystem.h line 1900
    //     0x823268B8  ...    "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
    //                        "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)"
    //     0x823268CC  bl     ScoringSystem::GetCarData
    //     0x823268D4  beq    loc_823268E8        ; NULL car -> return r3 (== 0 == false)
    //     0x823268E0  bl     ScoringSystem::GetCarData   ; console calls it TWICE
    //     0x823268E4  lbz    r3, 0x69(r3)
    //
    // +0x69 is CarScoreData::mbDisconnected, which is pinned by a static_assert in its home
    // (BrnGameStateSharedIO.h:932, offsetof == 0x69) and reached here by NAME; CarData embeds
    // CarScoreData at offset 0 (BrnScoringSystem.h:268), which is why the console's byte load
    // comes straight off the CarData*. The same byte is what the sibling
    // GetPlayerDisconnected(NetworkPlayerID) above reads through GetScoreData().
    //
    // The console's double GetCarData call is a not-CSE'd re-evaluation of the same pure
    // lookup; kept as one call (identical result, no side effects -- GetCarData's own asserts
    // are index asserts on an index that already passed the check above).
    //
    // NOTE the asymmetry with the NetworkPlayerID overload, and keep it: THIS one returns
    // FALSE for an unknown slot (the console's `beq` falls through with r3 still zero, and
    // fires no assert), where the by-id overload asserts and returns TRUE. Two different
    // failure conventions in the retail build; neither is a typo to "fix".
    // ------------------------------------------------------------------------
    bool ScoringSystem::GetPlayerDisconnected(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                   "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 1900);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return false;
        }
        return lpCarData->GetScoreData()->GetDisconnected();
    }

    // ------------------------------------------------------------------------
    // ClearDisconnectedPlayers -- X360 0x8231DBB0
    // Reset every car's disconnected flag.
    // ------------------------------------------------------------------------
    void ScoringSystem::ClearDisconnectedPlayers()
    {
        // The eight scoring slots advance through the range-asserting EPlayerScoringIndex operator++
        // (ARTIST 0x8231DBEC: li r5,0x9b).
        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            maCarData[leScoreIndex].GetScoreData()->SetDisconnected(false);
        }
    }

    // ------------------------------------------------------------------------
    // GetNumberOfNonDisconnectedPlayers -- X360 0x8231FF80
    // Count the car slots that have a record and are still connected.
    // ------------------------------------------------------------------------
    s32 ScoringSystem::GetNumberOfNonDisconnectedPlayers()
    {
        s32 liNumPlayers = 0;
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData && !lpCarData->GetScoreData()->GetDisconnected())
            {
                ++liNumPlayers;
            }
        }
        return liNumPlayers;
    }

    // ------------------------------------------------------------------------
    // SetPlayerEliminated -- X360 0x823267A0
    // Record that car leRaceCarIndex was eliminated by car leEliminator. On the
    // eliminated car's score record: stamp the eliminator's race-car index (+0x60),
    // raise the eliminated flag (+0xD9), and capture the live distance-to-finish
    // (+0x18) into the frozen distance-to-finish (+0x48). On the eliminator's record,
    // bump its elimination tally (+0x64). A missing slot is left untouched (the X360
    // null-checks each GetCarData result independently).
    // ------------------------------------------------------------------------
    void ScoringSystem::SetPlayerEliminated(EActiveRaceCarIndex leRaceCarIndex, EActiveRaceCarIndex leEliminator)
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 1838);
        CGS_ASSERT_AT((leEliminator > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leEliminator < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leEliminatorIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leEliminatorIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 1839);

        CarData* lpEliminatedCar = GetCarData(leRaceCarIndex);
        if (lpEliminatedCar)
        {
            GameStateModuleIO::CarScoreData* lpScore = lpEliminatedCar->GetScoreData();
            lpScore->SetEliminatorRaceCarIndex(leEliminator);
            lpScore->SetEliminated(true);
            // ARTIST 0x82326844 reads the live distance through a second GetCarData call.
            lpScore->SetDistanceToFinish(GetCarData(leRaceCarIndex)->GetScoreData()->GetDistanceToFinishLive());
        }

        CarData* lpEliminatorCar = GetCarData(leEliminator);
        if (lpEliminatorCar)
        {
            GameStateModuleIO::CarScoreData* lpEliminatorScore = lpEliminatorCar->GetScoreData();
            lpEliminatorScore->SetNumEliminations(lpEliminatorScore->GetNumEliminations() + 1);
        }
    }

    // ------------------------------------------------------------------------
    // IsBlueTeamEliminated -- X360 0x8231FEE8
    // True once every blue-team car is eliminated: the search returns false the moment
    // it finds a blue car (team == E_PLAYER_TEAM_BLUE_TEAM) whose score record is not
    // flagged eliminated; if no such live blue car exists it returns true.
    // ------------------------------------------------------------------------
    bool ScoringSystem::IsBlueTeamEliminated() const
    {
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            const CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData &&
                lpCarData->GetTeam() == GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM &&
                !lpCarData->GetScoreData()->GetEliminated())
            {
                return false;
            }
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // SetPlayerTeam -- X360 0x8231FE38
    // Move a car to a new team. Only acts on an actual change: when the new team
    // differs from the car's current team, the team is written and the per-car
    // "time in current team" timer (CarScoreData +0x6C) is reset to zero.
    // ------------------------------------------------------------------------
    void ScoringSystem::SetPlayerTeam(EActiveRaceCarIndex leRaceCarIndex, GameStateModuleIO::EPlayerTeam leTeam)
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 1573);

        CarData* lpCar = GetCarData(leRaceCarIndex);
        CGS_ASSERT_AT(lpCar != 0, "lpCarData", CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 1576);
        if (lpCar)
        {
            if (lpCar->GetTeam() != leTeam)
            {
                lpCar->SetTeam(leTeam);
                // DWARF/ARTIST: Time::SetFloatVal on the member in place (0x8231FEDC, r3 = score + 0x6C).
                lpCar->GetScoreData()->GetTimeInCurrentTeam().SetFloatVal(0.0f);
            }
        }
    }

    // ------------------------------------------------------------------------
    // GetTimeSpentInFirstPlace -- X360 0x82326F28
    // The car's accumulated time-in-first-place (CarScoreData +0xE0), or a zeroed
    // Time when the car has no record.
    // ------------------------------------------------------------------------
    CgsSystem::Time ScoringSystem::GetTimeSpentInFirstPlace(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 2606);

        const CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar == NULL)   // the missing record first (ARTIST `bne` past it)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCar->GetScoreData()->GetTimeInFirstPlace();
    }

    // ------------------------------------------------------------------------
    // GetTimeSpentInLastPlace -- X360 0x82326FC0
    // The car's accumulated time-in-last-place (CarScoreData +0xE8), or a zeroed
    // Time when the car has no record.
    // ------------------------------------------------------------------------
    CgsSystem::Time ScoringSystem::GetTimeSpentInLastPlace(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 2628);

        const CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar == NULL)   // the missing record first (ARTIST `bne` past it)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCar->GetScoreData()->GetTimeInLastPlace();
    }

    // ------------------------------------------------------------------------
    // GetTimeSpentBoosting -- X360 0x82327058
    // The car's accumulated time-boosting (CarScoreData +0xF0), or a zeroed Time
    // when the car has no record.
    // ------------------------------------------------------------------------
    CgsSystem::Time ScoringSystem::GetTimeSpentBoosting(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 2662);

        const CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar == NULL)   // the missing record first (ARTIST `bne` past it)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCar->GetScoreData()->GetTimeBoosting();
    }

    // ------------------------------------------------------------------------
    // StoreCarIds -- X360 0x8232B7C0
    // Refresh each per-car record's car-model id from the live active-race-car
    // output interface. Two passes, mirroring the X360 body:
    //   1) Clear every slot's car id to 0 (CarData +0x128 == CarData::mCarId,
    //      written as a full 64-bit zero by the `std r29`/r29==0 store).
    //   2) For each car currently in the race (maCarsInTheRace[0 .. GetLength()-1]),
    //      take that entry's active-race-car index, look up its CarData, and -- when
    //      the slot exists -- stamp lpOutput->GetCarModelId(activeIndex) into mCarId.
    // The X360 "Array used before Construct/Clear" guard is the one inside Array::GetLength
    // (CgsArray.h line 336), inlined at the head of pass 2.
    // ------------------------------------------------------------------------
    void ScoringSystem::StoreCarIds(const ActiveRaceCarOutputInterface* lpOutput)
    {
        // DWARF's locals (BrnScoringSystem.cpp:1976-1991): the slot walk clears every record's car id
        // through the range-asserting operator++, then luNumCars (a uint8_t) bounds the pass that
        // stamps the model id of each car in the race.
        CarData* lpCarData;
        EActiveRaceCarIndex leActiveRaceCarIndex;

        for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData)
            {
                lpCarData->SetCarID(0);
            }
        }

        const u8 luNumCars = static_cast<u8>(lpOutput->maCarsInTheRace.GetLength());
        for (u8 luCarIndex = 0; luCarIndex < luNumCars; ++luCarIndex)
        {
            leActiveRaceCarIndex = lpOutput->maCarsInTheRace[luCarIndex].meActiveRaceCarIndex;
            lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData)
            {
                lpCarData->SetCarID(lpOutput->GetCarModelId(leActiveRaceCarIndex));
            }
        }
    }

    // ------------------------------------------------------------------------
    // GetTeamStuntScore -- X360 0x82320650
    // Sum the per-car online stunt score (CarScoreData +0xD4) over every car slot
    // whose CarData team matches liTeam. liTeam is a raw team INDEX (free-for-all
    // stunt-run, so it ranges over the per-player team slots, not the 3-value
    // EPlayerTeam enum); cars on other teams simply contribute nothing. Walks all
    // E_ACTIVE_RACE_CAR_INDEX_COUNT (8) slots, null-checking each lookup.
    // ------------------------------------------------------------------------
    s32 ScoringSystem::GetTeamStuntScore(s32 liTeam) const
    {
        s32 liTeamScore = 0;

        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar && static_cast<s32>(lpCar->GetTeam()) == liTeam)
            {
                liTeamScore += lpCar->GetScoreData()->GetOnlineStuntScore();
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_FILE_BURNOUTCONSTANTS, 39 /* ARTIST 0x823206B4 */);

        }

        return liTeamScore;
    }

    // ------------------------------------------------------------------------
    // GetLeadingStuntTeam -- X360 0x823206E0
    // Scan the per-team stunt scores and return the team with the strictly-highest
    // total (ties keep the earliest team, mirroring the `>` test), skipping the
    // caller-excluded team liTeamToExclude. The seed leader is team 2
    // (E_PLAYER_TEAM_BLUE_TEAM), returned when no team out-scores it. The team
    // index ranges over [0, KI_MAX_PLAYER_TEAMS) just like GetWinnerTeam.
    // ------------------------------------------------------------------------
    s32 ScoringSystem::GetLeadingStuntTeam(s32 liTeamToExclude) const
    {
        s32 liBestScore   = 0;
        s32 liLeadingTeam = GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM;

        for (GameStateModuleIO::EPlayerTeam leEnumIndex = GameStateModuleIO::E_PLAYER_TEAM_NONE;
             leEnumIndex < GameStateModuleIO::E_PLAYER_TEAM_COUNT; leEnumIndex++)
        {
            if (leEnumIndex != liTeamToExclude)
            {
                const s32 liTeamScore = GetTeamStuntScore(leEnumIndex);
                if (liTeamScore > liBestScore)
                {
                    liBestScore   = liTeamScore;
                    liLeadingTeam = leEnumIndex;
                }
            }
        }

        return liLeadingTeam;
    }

    // ------------------------------------------------------------------------
    // GetTeamPlayerCount -- X360 0x823203D8
    // Count the car slots whose CarData team matches liTeam. liTeam is a raw team
    // INDEX (free-for-all stunt-run; matches the GetTeamStuntScore convention), so
    // the per-car GetTeam() is compared as a plain s32. Walks all
    // E_ACTIVE_RACE_CAR_INDEX_COUNT (8) slots, null-checking each lookup.
    // ------------------------------------------------------------------------
    s32 ScoringSystem::GetTeamPlayerCount(s32 liTeam) const
    {
        s32 liCount = 0;

        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar && static_cast<s32>(lpCar->GetTeam()) == liTeam)
            {
                ++liCount;
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_FILE_BURNOUTCONSTANTS, 39 /* ARTIST 0x82320438 */);

        }

        return liCount;
    }

    // ------------------------------------------------------------------------
    // GetFirstTeamPlayer -- X360 0x82320460
    // Return the network player id (CarData +0x148) of the first car slot whose
    // team matches liTeam. liTeam is a raw team INDEX (see GetTeamPlayerCount).
    // Fires the "No players in team" assert and returns K_INVALID_PLAYER_ID (-1)
    // when no slot is on the team.
    // ------------------------------------------------------------------------
    BrnNetwork::NetworkPlayerID ScoringSystem::GetFirstTeamPlayer(s32 liTeam) const
    {
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            const CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
            if (lpCarData && lpCarData->GetTeam() == liTeam)
            {
                return lpCarData->GetNetworkPlayerID();
            }
        }

        CGS_FAIL_STREAM_AT("No players in team: " << liTeam, CGS_ARTIST_FILE_BRNSCORINGSYSTEM, 2660);
        return -1;
    }

    // ------------------------------------------------------------------------
    // IsTeamEliminated -- X360 0x823205B8
    // A team is "eliminated" when NO car slot on it is still playing: i.e. there is
    // no slot whose team matches liTeam and whose per-car eliminated flag
    // (CarScoreData +0xD9) is clear. Returns true when every team member has been
    // eliminated (or the team has no members). liTeam is a raw team INDEX.
    // ------------------------------------------------------------------------
    bool ScoringSystem::IsTeamEliminated(s32 liTeam) const
    {
        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar &&
                static_cast<s32>(lpCar->GetTeam()) == liTeam &&
                !lpCar->GetScoreData()->GetEliminated())
            {
                return false;
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_FILE_BURNOUTCONSTANTS, 39 /* ARTIST 0x8232061C */);

        }

        return true;
    }

    // ------------------------------------------------------------------------
    // AreAllOtherTeamsEliminated -- X360 0x82320770
    // True when every car NOT on liTeam has been eliminated: there is no slot whose
    // team differs from liTeam and whose per-car eliminated flag (CarScoreData
    // +0xD9) is clear. liTeam is a raw team INDEX.
    // ------------------------------------------------------------------------
    bool ScoringSystem::AreAllOtherTeamsEliminated(s32 liTeam) const
    {
        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar &&
                static_cast<s32>(lpCar->GetTeam()) != liTeam &&
                !lpCar->GetScoreData()->GetEliminated())
            {
                return false;
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_FILE_BURNOUTCONSTANTS, 39 /* ARTIST 0x823207D4 */);

        }

        return true;
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BURNOUTCONSTANTS
#undef CGS_ARTIST_FILE_BRNSCORINGSYSTEM
