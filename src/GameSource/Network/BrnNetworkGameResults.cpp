#include "GameSource/Network/BrnNetworkGameResults.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (GameModeToEvent diagnostic)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/Parameters/BrnNetworkGameResults.cpp"
#include "lobbytagfield.h"   // TagFieldSetStructure

#include "GameSource/GameState/BrnGameActions.h"            // BrnGameState::GameStateModuleIO::OnlineGameResults (+ EGameModeType)
#include "GameShared/GameClasses/Core/CgsID.h"              // CgsID / CgsIDConvertToString (SetGameStats car-name stamp)
#include "GameShared/GameClasses/System/Timer/CgsTime.h"    // CgsSystem::Time (SetGameStats round-time buffer)

#include <cstring>   // std::memset (stands in for the X360 XMemSet in ClearGameData)
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemSet / MemCpy (ARTIST calls XMemSet / XMemCpy)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::GameResults::SerialiseToString              @ 0x82584600
//   BrnNetwork::GameResults::`scalar deleting destructor'   @ 0x827DFB60
//
// SerialiseToString writes three tagged blocks into the lobby message record:
//   * "GEN"  -- 3 longs at +0x04 (first long is the entry count that bounds the loop);
//   * per-entry custom-results (RACE/STUNT) records selected by the wire game-mode type;
//   * "STAT" -- the 8-long + 13-char statistics block at +0x10.
// Every field is reached by its console byte offset from GetPayloadBase(), so no per-field
// member names are asserted.

namespace BrnNetwork
{
    void GameResults::SerialiseToString(char* lpcRecord, s32 liRecLen) const
    {
        // The GEN header block: 3 longs at +0x04 (the first long is the round count that
        // bounds the per-mode loop below, re-read from the record each iteration).
        TagFieldSetStructure(lpcRecord, liRecLen, "GEN", &mGameData.miNumberOfRounds, -1, "lll");

        for (s32 liIndex = 0; liIndex < mGameData.miNumberOfRounds; ++liIndex)
        {
            // The event type (re-read each iteration in the asm) selects which custom
            // per-round record is serialised.
            switch (mGameData.miEventType)
            {
                case 2:
                case 4:
                case 7:
                {
                    // The tag buffer is 9 bytes: ARTIST passes li r4,9 as the SPrintf size (0x825846E4, 0x82584718).
                    char lacTag[9];
                    CgsCore::SPrintf(lacTag, sizeof(lacTag), "STUNT%d", liIndex);
                    TagFieldSetStructure(lpcRecord, liRecLen, lacTag, &mGameData.maStuntResults[liIndex], -1, "ll");
                    break;
                }
                case 0:
                {
                    char lacTag[9];
                    CgsCore::SPrintf(lacTag, sizeof(lacTag), "RACE%d", liIndex);
                    TagFieldSetStructure(lpcRecord, liRecLen, lacTag, &mGameData.maRaceResults[liIndex], -1, "ll");
                    break;
                }
                default:
                    CGS_FAIL_STREAM_AT("No custom results for this game mode type.\n", CGS_ARTIST_FILE, 296);
                    break;
            }
        }

        TagFieldSetStructure(lpcRecord, liRecLen, "STAT", &mGameData.miSecondsSpentInEvent, -1, "llllllll13s");
    }

    // X360 @ 0x827DFB60 (`scalar deleting destructor'). The Xenon deleting thunk
    // stores the shared ServerInterfaceStructureInterface base vptr (off_8207C88C)
    // at this+0 and conditionally calls operator delete. Reconstructed as the
    // out-of-line virtual destructor itself (the thunk is compiler-generated);
    // no own members are released (the payload is plain bytes). Mirrors the
    // committed sibling BrnNetwork::GameSearchParams::~GameSearchParams.
    // Zero the whole game-result payload: the GEN block (+0x04, 12
    // bytes), the STAT block (+0x10, 48 bytes), then per index the RACE record
    // (+0x40 + 8i) and the STUNT record (+0x90 + 8i), 8 bytes each, for ten indices.
    // Called by Prepare and SetGameStats.
    void GameResults::ClearGameData()
    {
        CgsCore::MemSet(&mGameData.miNumberOfRounds, 0, 12);
        CgsCore::MemSet(&mGameData.miSecondsSpentInEvent, 0, 48);

        for (s32 liIndex = 0; liIndex < 10; ++liIndex)
        {
            CgsCore::MemSet(&mGameData.maRaceResults[liIndex], 0, 8);
            CgsCore::MemSet(&mGameData.maStuntResults[liIndex], 0, 8);
        }
    }

    // X360 @ 0x825847D8. Map a wire game-mode type (valid range [10,18)) to the
    // event-type index by subtracting the base mode value. Two independent range guards
    // each build a streamed diagnostic assert carrying the offending mode value; the asm
    // has NO early-out -- both fall through to the same return. The value is cast, not
    // clamped, to EEventType. Mirrors the committed sibling EventScoreData streamed-assert.
    GameResults::EEventType GameResults::GameModeToEvent(s32 liGameMode)
    {
        CGS_ASSERT_STREAM_AT(liGameMode >= 10, "Trying to serialise mode type: " << liGameMode << "\n", CGS_ARTIST_FILE, 333);
        CGS_ASSERT_STREAM_AT(liGameMode < 18, "Trying to serialise mode type: " << liGameMode << "\n", CGS_ARTIST_FILE, 334);
        return static_cast<EEventType>(liGameMode - 10);
    }

    // X360 @ 0x8258A9F8. Stamp the end-of-game result record from one round's
    // OnlineGameResults plus the online-rival count. Clears the record, converts the wire
    // game-mode to the event index, copies the player and round counts, then -- per round --
    // writes either a RACE record (time in centiseconds / distance * 100) or a STUNT record
    // (score / multiplier), selected by the raw wire mode; finally stamps the STAT block
    // (car-name string, meters driven truncated to int, takedown tallies, rival count). The
    // loop bound is the record's own round count, re-read each iteration (ARTIST 0x8258ABF4).
    void GameResults::SetGameStats(const BrnGameState::GameStateModuleIO::OnlineGameResults* lpResults,
                                   s32 liNumberOfRivals)
    {
        ClearGameData();

        mGameData.miEventType = GameModeToEvent(lpResults->miEventType);
        mGameData.miNumberOfPlayers = lpResults->miNumberOfPlayers;
        mGameData.miNumberOfRounds = lpResults->miNumberOfRoundsPlayed;

        for (s32 liIndex = 0; liIndex < mGameData.miNumberOfRounds; ++liIndex)
        {
            switch (lpResults->miEventType)
            {
                case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:   // 10
                {
                    CgsSystem::Time lRoundTime;
                    lRoundTime.SetFloatVal(0.0f);
                    f32 lfRoundDistance = 0.0f;
                    lpResults->GetRaceResults(liIndex, &lRoundTime, &lfRoundDistance);

                    const s32 liSeconds  = lRoundTime.GetSeconds();
                    const f32 lfFraction = lRoundTime.GetFraction();
                    if (static_cast<f32>(liSeconds) + lfFraction > 0.0f)
                    {
                        mGameData.maRaceResults[liIndex].miRoundDistance = 0;
                        mGameData.maRaceResults[liIndex].miRoundTime = liSeconds * 100 - static_cast<s32>(lfFraction * -100.0f);
                    }
                    else
                    {
                        mGameData.maRaceResults[liIndex].miRoundTime = 0;
                        mGameData.maRaceResults[liIndex].miRoundDistance = static_cast<s32>(lfRoundDistance * 100.0f);
                    }
                    break;
                }
                case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:   // 12
                case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:  // 14
                case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:   // 17
                {
                    s32 liMultiplier = 0;
                    s32 liScore      = 0;
                    lpResults->GetStuntResults(liIndex, &liScore, &liMultiplier);
                    mGameData.maStuntResults[liIndex].miScore = liScore;
                    mGameData.maStuntResults[liIndex].miMultiplier = liMultiplier;
                    break;
                }
                default:
                    CGS_FAIL_STREAM_AT("No specific results for this game mode type.\n", CGS_ARTIST_FILE, 231);
                    break;
            }
        }

        CgsIDConvertToString(lpResults->mCarUsed, mGameData.macCarUsed);
        mGameData.miMarkedManTakedownsFor = lpResults->miMarkedManTakedownsFor;
        mGameData.miMetersDriven = static_cast<s32>(lpResults->mfMetersDriven);
        mGameData.miNumberOfRivals = liNumberOfRivals;
        mGameData.miSecondsSpentInEvent = lpResults->mSecondsInEvent.GetSeconds();
        mGameData.miTakedownsFor = lpResults->miTakedownsFor;
        mGameData.miTakedownsAgainst = lpResults->miTakedownsAgainst;
        mGameData.miTraitorousTakedownsFor = lpResults->miTraitorousTakedownsFor;
        mGameData.miTraitorousTakedownsAgainst = lpResults->miTraitorousTakedownsAgainst;
    }

    // X360 0x825842F0. Reset the game-data block ahead of a fresh fill, then report ready.
    bool GameResults::Prepare()
    {
        ClearGameData();
        return true;
    }

    // X360 0x82584318. Dead override -- these results serialise via SerialiseToString, not
    // the generic pattern path, so this unconditionally asserts then returns a filler
    // pattern ("lll") that is never consumed.
    const char* GameResults::GetPattern() const
    {
        CGS_FAIL_STREAM_AT("These results are serialised differently.  You should be using SeraliseToString!!!", CGS_ARTIST_FILE, 96);
        return "lll";
    }

    // X360 0x825843B0. Companion of GetPattern -- also a dead override; unconditionally
    // asserts then returns 4 (li r3,4 -- not derived from the 3-char "lll").
    s32 GameResults::GetPatternLength() const
    {
        CGS_FAIL_STREAM_AT("These results are serialised differently.  You should be using SeraliseToString!!!", CGS_ARTIST_FILE, 112);
        return 4;
    }

    // X360 @ 0x82584440. Const GetDataSize override. Returns the nominal 12-byte size (0xC)
    // after firing the redirect assert -- these results must be serialised via
    // SerialiseToString, never through the generic sized-blob path.
    u32 GameResults::GetDataSize() const
    {
        CGS_FAIL_STREAM_AT("These results are serialised differently.  You should be using SeraliseToString!!!", CGS_ARTIST_FILE, 127);
        return 12u;
    }

    // X360 @ 0x825844D0. Non-const GetData override. These results are never accessed
    // through the generic byte-blob path -- the override exists only to fire the redirect
    // assert -- but it still returns the address of the result payload (console +0x04).
    void* GameResults::GetData()
    {
        CGS_FAIL_STREAM_AT("These results are serialised differently.  You should be using SeraliseToString!!!", CGS_ARTIST_FILE, 142);
        return &mGameData;
    }

    // Const twin of GetData: the same redirect assert, then the payload address (+0x04).
    // ARTIST 0x82584568 (vtable slot 4 at 0x820CFA7C; the non-const copy 0x825844D0 is slot 5):
    // FireAssert r5 = 0x9D (157), DWARF BrnNetworkGameResults.cpp:166 / :180 order the two overloads.
    const void* GameResults::GetData() const
    {
        CGS_FAIL_STREAM_AT("These results are serialised differently.  You should be using SeraliseToString!!!", CGS_ARTIST_FILE, 157);
        return &mGameData;
    }
}

#undef CGS_ARTIST_FILE
