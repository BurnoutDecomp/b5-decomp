// ============================================================================
// b5-decomp/src/GameSource/GameState/RichPresenceManager/BrnGameStateRichPresenceManagerBase.cpp
// ============================================================================
// Bodies for RichPresenceManagerBase: Construct / Prepare / Update / SetGameTypeParameters /
// SetPositionParameter / SetRankedParameter / SetRoundParameter / ChangeDistrict /
// EGameModeTypeToERichPresenceState, and the KE_GAME_MODES_TO_RICH_PRESENCE_STATES table.
//
// X360 asm is the offset authority (see the per-function provenance comments). The
// per-field Set*Parameter helpers each cache the field's last-pushed value and, when it
// changes, push the new value to the platform presence layer through the virtual setters.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/RichPresenceManager/BrnGameStateRichPresenceManagerBase.cpp"
#include "GameSource/GameState/RichPresenceManager/BrnGameStateRichPresenceManagerBase.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"      // CgsDev::StrStream (the streamed asserts)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu::AddMonitor
#include "GameSource/GameState/BrnGameStateModule.h"                  // GameStateModule::GetPlayerActiveRaceCarIndex
#include "GameSource/GameState/ModeManager/BrnModeManager.h"          // ModeManager::GetScoringSystem
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h" // ScoringSystem::GetNumberOfActiveCars / GetCarRacePosition
#include "GameSource/GameState/NetworkRoundManager/BrnNetworkRoundManager.h" // NetworkRoundManager round counters
#include "GameSource/GameState/BrnGameStateModuleIO.h"                 // PreWorldInputBuffer (timer / controller / player-status interfaces)
#include "GameSource/GameState/RoadRules/BrnRoadRulesManager.h"       // RoadRulesManager::IsTimeRuleActive

namespace BrnGameState
{
namespace
{
    // Construct's two perfmon registrations: page 5, a 1.0 ms budget. The budget is a plain literal
    // (ARTIST holds the pooled 1.0f, 0x82001C98, in f31 across both AddMonitor calls: 0x8235A488), not a named
    // const the XDK would reload from its own .rdata symbol before each call.
    const CgsDev::PerfMonCpuPage KE_RICH_PRESENCE_PM_PAGE = CgsDev::E_PMP_5;

    // X360 sentinel stored into meSetLobbyType / meLobbyType to mark "no lobby type set yet". It sits
    // one past the last EGameModeType enumerator (E_MODE_COUNT == 17), i.e. an out-of-band invalid mode.
    const s32    KI_INVALID_LOBBY_TYPE          = 18;

    // BrnGameStateRichPresenceManagerBase.cpp: no active controller / signed-in user.
    const s32    KI_INVALID_USER_ID             = -1;
    // Update's upper bound on the user id.
    const s32    KI_MAX_USER_ID                 = 4;
}

// RichPresenceManagerBase::Release (DWARF BrnGameStateRichPresenceManagerBase.cpp:158; the dump lists no
// local and no call). ARTIST keeps no out-of-line copy: GameStateModule::Release inlines it at stage 5
// (0x823757DC..0x82375800, stores through &mRichPresenceManager): status 0 (+0x18), user id -1 (+0x40),
// both lobby types 18 (+0x20 / +0x1C), round and total -1 (+0x24 / +0x28), not in lobby (+0x3C),
// ranked and old ranked E_GAME_COUNT (+0x2C / +0x30); the collaborator pointers are not touched.
bool RichPresenceManagerBase::Release()
{
    meOldRichPresenceStatus = static_cast<ERichPresenceStates>(0);
    miUserID = -1;
    meLobbyType = static_cast<GameStateModuleIO::EGameModeType>(18);
    meSetLobbyType = static_cast<GameStateModuleIO::EGameModeType>(18);
    miCurrentRound = -1;
    miTotalRounds = -1;
    mbPlayerIsInLobby = false;
    meIsRanked = E_GAME_COUNT;
    meOldRankedStatus = E_GAME_COUNT;
    return true;
}

// ARTIST82375420 inlines this state reset during GameState teardown.
void RichPresenceManagerBase::Destruct()
{
    meLobbyType = static_cast<GameStateModuleIO::EGameModeType>(18);
    meSetLobbyType = static_cast<GameStateModuleIO::EGameModeType>(18);
    meOldRichPresenceStatus = static_cast<ERichPresenceStates>(0);
    miUserID = -1;
    miCurrentRound = -1;
    miTotalRounds = -1;
    mpGameStateModule = 0;
    mpNetworkRoundManager = 0;
    mpModeManager = 0;
    mpScoringSystem = 0;
    mbPlayerIsInLobby = false;
    meIsRanked = E_GAME_COUNT;
    meOldRankedStatus = E_GAME_COUNT;
}

// X360 0x8235A350. Construct the rich-presence manager: cache the three collaborators, derive the
// scoring system from the ModeManager's embedded one, seed every cached "old"-value sentinel, init the
// displayed position to 1, push it through SetCurrentPosition, then register the two CPU perfmon
// monitors. The four collaborator null-asserts mirror the X360 (the X360 bakes file/line; CGS_ASSERT
// injects this file's __FILE__/__LINE__).
void RichPresenceManagerBase::Construct(GameStateModule* lpGameStateModule,
                                        NetworkRoundManager* lpNetworkRoundManager,
                                        ModeManager* lpModeManager)
{
    mpGameStateModule    = lpGameStateModule;
    meLobbyType          = static_cast<GameStateModuleIO::EGameModeType>(KI_INVALID_LOBBY_TYPE);
    meSetLobbyType       = static_cast<GameStateModuleIO::EGameModeType>(KI_INVALID_LOBBY_TYPE);
    miUserID             = -1;
    meOldRichPresenceStatus = E_PRESENCE_STATE_IDLE;
    mpNetworkRoundManager = lpNetworkRoundManager;
    mpModeManager        = lpModeManager;
    // The ScoringSystem is embedded by value inside the ModeManager (X360 pModeManager + 0xDB0);
    // GetScoringSystem() is the named accessor for that embedded sub-object.
    mpScoringSystem      = lpModeManager->GetScoringSystem();   // no null test: ARTIST adds +0xDB0 unconditionally (0x8235A370)

    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE, 89);
    CGS_ASSERT_AT(mpNetworkRoundManager, "mpNetworkRoundManager", CGS_ARTIST_FILE, 90);
    CGS_ASSERT_AT(mpModeManager, "mpModeManager", CGS_ARTIST_FILE, 91);
    CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 92);

    miCurrentRound       = -1;
    miTotalRounds        = -1;
    mbPlayerIsInLobby    = false;
    meIsRanked           = E_GAME_RANKED_UNKNOWN;   // X360 li 2 -> meIsRanked(+0x2C)
    meOldRankedStatus    = E_GAME_RANKED_UNKNOWN;   // X360 li 2 -> meOldRankedStatus(+0x30)
    miOldPosition        = 1;
    SetCurrentPosition(1);

    miUpdatePM = CgsDev::PerfMonCpu::AddMonitor("Rich presence update",
                                                KE_RICH_PRESENCE_PM_PAGE, false,
                                                1.0f, true);
    miDistrictChangePM = CgsDev::PerfMonCpu::AddMonitor("District change",
                                                        KE_RICH_PRESENCE_PM_PAGE, false,
                                                        1.0f, true);
}

// X360 0x8235A4C8. Re-seed all the cached / sentinel fields for a fresh round, then assert the four
// collaborators are present (ARTIST 0x8235A548.. streams "Did you forget to construct..." (0x8202D444) into
// the assert buffer, lines 138..141). Always returns true.
bool RichPresenceManagerBase::Prepare()
{
    miUserID              = -1;
    miCurrentRound        = -1;
    miTotalRounds         = -1;
    meOldRichPresenceStatus = E_PRESENCE_STATE_IDLE;   // X360 stw 0, 0x18 (NOT a +0x14 miOldPosition store)
    meLobbyType           = static_cast<GameStateModuleIO::EGameModeType>(KI_INVALID_LOBBY_TYPE);
    meSetLobbyType        = static_cast<GameStateModuleIO::EGameModeType>(KI_INVALID_LOBBY_TYPE);
    mbPlayerIsInLobby     = false;
    meIsRanked            = E_GAME_RANKED_UNKNOWN;     // X360 li 2 -> meIsRanked(+0x2C)
    meOldRankedStatus     = E_GAME_RANKED_UNKNOWN;     // X360 li 2 -> meOldRankedStatus(+0x30)
    meOldDistrict         = static_cast<BrnWorld::EDistrict>(0);
    mePendingDistrict     = static_cast<BrnWorld::EDistrict>(0);

    CGS_ASSERT_STREAM_AT(mpGameStateModule, "Did you forget to construct the Rich Presence Manager.", CGS_ARTIST_FILE, 138);
    CGS_ASSERT_STREAM_AT(mpNetworkRoundManager, "Did you forget to construct the Rich Presence Manager.", CGS_ARTIST_FILE, 139);
    CGS_ASSERT_STREAM_AT(mpModeManager, "Did you forget to construct the Rich Presence Manager.", CGS_ARTIST_FILE, 140);
    CGS_ASSERT_STREAM_AT(mpScoringSystem, "Did you forget to construct the Rich Presence Manager.", CGS_ARTIST_FILE, 141);

    return true;
}

// X360 0x8237EFE8. Per-game-mode dispatch over meOldRichPresenceStatus (the cached presence state):
//   OFFLINE_RACE        -> position only
//   ONLINE_BURNING_HOME_RUN -> ranked, then round
//   ONLINE_RACE         -> ranked, then position, then round
// Returns true if any of the pushed parameters changed. The short-circuit structure (ranked-or-position
// first, then round) matches the X360 boolean fold.
bool RichPresenceManagerBase::SetGameTypeParameters()
{
    switch (meOldRichPresenceStatus)
    {
        case E_PRESENCE_STATE_OFFLINE_RACE:
            return SetPositionParameter();

        case E_PRESENCE_STATE_ONLINE_BURNING_HOME_RUN:
            return SetRankedParameter() || SetRoundParameter();

        case E_PRESENCE_STATE_ONLINE_RACE:
        {
            const bool lbChanged = SetRankedParameter() || SetPositionParameter();
            return lbChanged || SetRoundParameter();
        }

        default:
            return false;
    }
}

// X360 0x82372898. Push the player's current race position if it changed. Only does so while the
// scoring system has active cars; resolves the player's active-race-car slot through the game-state
// module and looks the position up in the scoring system. Returns true if the cached position changed.
bool RichPresenceManagerBase::SetPositionParameter()
{
    CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 265);
    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE, 266);

    if (mpScoringSystem->GetNumberOfActiveCars() > 0)
    {
        const EActiveRaceCarIndex leRaceCarIndex = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        const s32 liPosition = static_cast<s32>(mpScoringSystem->GetCarRacePosition(leRaceCarIndex));
        if (liPosition != miOldPosition)
        {
            miOldPosition = liPosition;
            SetCurrentPosition(liPosition);
            return true;
        }
    }
    return false;
}

// X360 0x8235A6C8. Push the current round and total round count if either changed. The X360 reads the
// network round manager's raw counters: liTotalRounds = NRM.miTotalRounds (NRM+300) and the 0-based
// current round = NRM.miTotalRounds - NRM.miRoundsRemaining - 1 (NRM+300 - NRM+296 - 1). Those are the
// NetworkRoundManager public accessors GetTotalRounds() and GetCurrentRound() (the 0-based current-round
// index -- the X360 stores it verbatim into miCurrentRound and displays it +1). Both fields are cached
// so each is pushed only on a change; returns true if either was pushed.
bool RichPresenceManagerBase::SetRoundParameter()
{
    CGS_ASSERT_AT(mpNetworkRoundManager, "mpNetworkRoundManager", CGS_ARTIST_FILE, 298);

    bool lbChanged = false;

    const s32 liTotalRounds  = mpNetworkRoundManager->GetTotalRounds();
    const s32 liCurrentRound = mpNetworkRoundManager->GetCurrentRound();

    if (liCurrentRound != miCurrentRound)
    {
        miCurrentRound = liCurrentRound;
        SetCurrentRound(liCurrentRound + 1);
        lbChanged = true;
    }

    if (liTotalRounds != miTotalRounds)
    {
        miTotalRounds = liTotalRounds;
        SetTotalRounds(liTotalRounds);
        return true;
    }

    return lbChanged;
}

// X360 0x8235A798. Push the ranked/unranked status if it changed since last frame. Returns true if
// the status was pushed.
bool RichPresenceManagerBase::SetRankedParameter()
{
    CGS_ASSERT_AT(mpNetworkRoundManager, "mpNetworkRoundManager", CGS_ARTIST_FILE, 336);

    bool lbChanged = false;
    if (meIsRanked != meOldRankedStatus)
    {
        meOldRankedStatus = meIsRanked;
        SetRankedStatus(meIsRanked);
        lbChanged = true;
    }

    return lbChanged;
}

// The per-frame presence update (GameStateModule::PreWorldUpdate). The user is the
// active controller's port; with no active controller nothing is pushed. Otherwise, timed under
// the update monitor: push the player count; map the current mode to a presence state, which a
// running time road rule overrides (online free burn -> online road rules, else offline road
// rules); in online free burn without a road rule, a free-burn lobby shows free burn (or the
// free-burn challenge while one is running) and any other lobby shows "event pending" plus the
// lobby type, and the ranked flag and lobby type are refreshed; push the state if it changed;
// then the per-mode parameters and a pending district change.
void RichPresenceManagerBase::Update(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                     GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 365);
    CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 366);
    // GetGameTimerStatus is the interface's first sub-status (the same address).
    CGS_ASSERT_AT(lpInput->GetTimerStatusInterface()->GetGameTimerStatus(), "lpInput->GetTimerStatusInterface()->GetGameTimerStatus()", CGS_ARTIST_FILE, 369);
    CGS_ASSERT_AT(lpInput->GetControllerToGameStateInterface(), "lpInput->GetControllerToGameStateInterface()", CGS_ARTIST_FILE, 370);

    miUserID = lpInput->GetControllerToGameStateInterface()->GetActiveControllerPort();
    if (miUserID == KI_INVALID_USER_ID)
    {
        return;
    }

    CgsDev::PerfMonCpu::StartMonitor(miUpdatePM);

    // The console streams the user id after the text.
    // ARTIST 0x8237F220..0x8237F274 / 0x8237F288..0x8237F2E0: StrStream over the assert buffer,
    // "UserID is: " (0x8202FD5C) << miUserID << "\n" (0x82001CC4); FireAssert lines 0x17E / 0x17F.
    CGS_ASSERT_STREAM_AT(miUserID >= 0, "UserID is: " << miUserID << "\n", CGS_ARTIST_FILE, 382);
    CGS_ASSERT_STREAM_AT(miUserID <= KI_MAX_USER_ID, "UserID is: " << miUserID << "\n", CGS_ARTIST_FILE, 383);

    SetNumberPlayers(lpInput->GetPlayerStatusInterface()->GetNumPlayers());

    ERichPresenceStates leState = EGameModeTypeToERichPresenceState(mpModeManager->GetCurrentGameModeType());
    if (mpGameStateModule->GetRoadRulesManager()->IsTimeRuleActive())
    {
        leState = (leState == E_PRESENCE_STATE_ONLINE_FREE_BURN) ? E_PRESENCE_STATE_ONLINE_ROAD_RULES
                                                                : E_PRESENCE_STATE_OFFLINE_ROAD_RULES;
    }
    else if (leState == E_PRESENCE_STATE_ONLINE_FREE_BURN)
    {
        // ARTIST 0x8237F364: `beq` on the free-burn lobby type jumps out of line to the challenge test.
        if (meLobbyType != GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY)
        {
            leState = E_PRESENCE_STATE_ONLINE_EVENT_PENDING;
            SetLobbyType(EGameModeTypeToERichPresenceState(meLobbyType));
        }
        else
        {
            leState = (mpModeManager->GetCurrentFreeburnChallengeID() != 0) ? E_PRESENCE_STATE_ONLINE_FREE_BURN_CHALLENGE
                                                                           : E_PRESENCE_STATE_ONLINE_FREE_BURN;
        }
        SetRankedParameter();
        meSetLobbyType = meLobbyType;
    }

    if (leState != meOldRichPresenceStatus)
    {
        meOldRichPresenceStatus = leState;
        SetRichPresenceState(leState);
    }

    SetGameTypeParameters();
    ChangeDistrict();

    CgsDev::PerfMonCpu::StopMonitor(miUpdatePM);
}

// Push the pending district once (it is pushed only when it differs from the
// last one pushed), timed under the district-change monitor.
bool RichPresenceManagerBase::ChangeDistrict()
{
    if (mePendingDistrict != meOldDistrict)
    {
        meOldDistrict = mePendingDistrict;
        CgsDev::PerfMonCpu::StartMonitor(miDistrictChangePM);
        SetDistrict(meOldDistrict);
        CgsDev::PerfMonCpu::StopMonitor(miDistrictChangePM);
        return true;
    }

    return false;
}

// The lobby's game parameters changed (GameStateModule::ProcessGameEvents, the lobby-parameters
// event, which the console inlines this into): the player is in a lobby of this mode, ranked or not.
void RichPresenceManagerBase::GameParametersChanged(GameStateModuleIO::EGameModeType leGameMode, bool lbIsRanked)
{
    mbPlayerIsInLobby = true;
    meLobbyType       = leGameMode;
    if (lbIsRanked)
    {
        meIsRanked = E_GAME_RANKED;
    }
    else
    {
        meIsRanked = E_GAME_UNRANKED;
    }
}

// The local player left the lobby (inlined into the same dispatcher's left-lobby arm).
void RichPresenceManagerBase::LocalPlayerLeftLobby()
{
    mbPlayerIsInLobby = false;
}

// The player entered another district (inlined into the dispatcher's world-region arm). Update
// pushes it through ChangeDistrict.
void RichPresenceManagerBase::OnDistrictChange(BrnWorld::EDistrict leDistrict)
{
    mePendingDistrict = leDistrict;
}

// ----------------------------------------------------------------------------
// X360 0x8235A820 (class:BrnGameState catch-all TU, ledger "BrnGameState::RichPresenceManagerBase:").
// EGameModeTypeToERichPresenceState -- map an EGameModeType to the rich-presence state the platform
// presence layer displays, via the file-scope KE_GAME_MODES_TO_RICH_PRESENCE_STATES[] lookup table
// (X360 dword_8202AF20). The asm bounds-asserts the mode against [E_MODE_NONE, the invalid-lobby
// sentinel] (BrnGameStateRichPresenceManagerBase.cpp:458/459), returns E_PRESENCE_STATE_OFFLINE_DEFAULT
// for the two endpoint sentinels (E_MODE_NONE == -1 and the +18 invalid-lobby sentinel -- both mean
// "no real mode -> default presence"), and otherwise indexes the table by the mode ordinal.
//
// The table, read from the image: one presence state per mode ordinal 0..17 (the console's mode
// count is one larger than this tree's E_MODE_COUNT, so the last ordinal below the invalid-lobby
// sentinel is live).
extern const RichPresenceManagerBase::ERichPresenceStates
    KE_GAME_MODES_TO_RICH_PRESENCE_STATES[GameStateModuleIO::E_MODE_COUNT + 1];
const RichPresenceManagerBase::ERichPresenceStates
    KE_GAME_MODES_TO_RICH_PRESENCE_STATES[GameStateModuleIO::E_MODE_COUNT + 1] =
{
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_RACE,               //  0
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_RACE,               //  1
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_SHOWTIME,           //  2
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_ROAD_RAGE,          //  3
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_RACE,               //  4
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_BURNING_ROUTE,      //  5
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_RACE,               //  6
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_STUNT_ATTACK,       //  7
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_MARKED_MAN,         //  8
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_RACE,               //  9
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_RACE,                // 10
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_FREE_BURN,           // 11
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_FREE_BURN,           // 12
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_BURNING_HOME_RUN,    // 13
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_FREE_BURN,           // 14
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_FREE_BURN,           // 15
    RichPresenceManagerBase::E_PRESENCE_STATE_OFFLINE_SHOWTIME,           // 16
    RichPresenceManagerBase::E_PRESENCE_STATE_ONLINE_FREE_BURN,           // 17
};

RichPresenceManagerBase::ERichPresenceStates
RichPresenceManagerBase::EGameModeTypeToERichPresenceState(GameStateModuleIO::EGameModeType leGameMode)
{
    ERichPresenceStates lePresenceStatus;   // DWARF cpp:457

    CGS_ASSERT_AT(leGameMode >= GameStateModuleIO::E_MODE_NONE,
               "leModeType >= GameStateModuleIO::E_MODE_NONE", CGS_ARTIST_FILE, 458);
    CGS_ASSERT_AT(static_cast<s32>(leGameMode) <= KI_INVALID_LOBBY_TYPE,
               "leModeType <= GameStateModuleIO::E_MODE_COUNT", CGS_ARTIST_FILE, 459);

    // PS3 cpp:464 / :468 test the two endpoints, :474 reads the table and :478 returns the local.
    if (leGameMode == GameStateModuleIO::E_MODE_NONE)
    {
        lePresenceStatus = E_PRESENCE_STATE_OFFLINE_DEFAULT;
    }
    else if (static_cast<s32>(leGameMode) == KI_INVALID_LOBBY_TYPE)
    {
        lePresenceStatus = E_PRESENCE_STATE_OFFLINE_DEFAULT;
    }
    else
    {
        lePresenceStatus = KE_GAME_MODES_TO_RICH_PRESENCE_STATES[static_cast<s32>(leGameMode)];
    }

    return lePresenceStatus;
}

}

#undef CGS_ARTIST_FILE
