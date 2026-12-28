#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy
#include "GameSource/Network/Managers/BrnNetworkStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkStateManager.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::StateManager::CurrentPlayerXUIDs::SetXUID  @ 0x82542540
//     (called by BrnNetwork::StateManager::StartGameMode)
//   BrnNetwork::StateManager::CurrentPlayerXUIDs::GetXUID  @ 0x825425C0
//     (called by BrnNetwork::StateManager::ProcessGuiEvents)
//
// An 8-slot, 16-byte-stride table mapping a network player id to that player's XUID.
// SetXUID inserts into the first free (miPlayerId == -1) slot; GetXUID looks a player up
// and copies out the stored 64-bit XUID. Both walk maSlots linearly and assert on
// overflow / not-found exactly as the X360 bodies do (the asm scans up to 8 slots before
// firing). Each store matches the asm width: the player id is a 32-bit `stw`, the XUID a
// single 64-bit `std` (the Hex-Rays high/low-half aliases are one std, not two stores).
#define CGS_ARTIST_BRNNETWORKSTATEMANAGER_H_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkStateManager.h"
#define CGS_ARTIST_FILE_BRNGAMEEVENTS_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameEvents.h"
namespace BrnNetwork
{

    // StateManager::TeamSelectionFinishedCallback
    //
    // Completion callback handed to the team-selection flow. Asserts that selection
    // succeeded and that the user data is the state manager, then moves the state machine
    // on to the car-select wait. The asserts are non-fatal, so the store runs on every path.
    void StateManager::TeamSelectionFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        CGS_ASSERT_STREAM_AT(lbSuccess, "Team selection has failed somehow\n", CGS_ARTIST_FILE, 5659);

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0, "lpStateManager", CGS_ARTIST_FILE, 5663);

        lpStateManager->meState = E_STATE_WAIT_CAR_SELECT;
    }
} // namespace BrnNetwork

// FOLDED FROM BrnNetworkStateManager_wN1_01.cpp
#include "GameSource/Network/Managers/BrnNetworkStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations

#include <cstring>                                                                         // strstr
#include "GameShared/GameClasses/Core/CgsAssert.h"                                         // CGS_ASSERT
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                       // AmIHost
#include "GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h"                // (Un)RegisterHostMigrationCallback
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // MemFree
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameSource/Network/BrnNetworkModule.h"                                           // GetNetworkManager / GetNetworkEventQueue / GetGameStateToNetworkInterface
#include "GameSource/Network/BrnNetworkManager.h"
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                 // NetworkOutInstantFreeburnEvent / ShowLoadingScreen / AccountUpdateComplete / LaunchEvent
#include "GameShared/GameClasses/Development/CgsStrStream.h"                               // CgsDev::StrStream (streamed asserts)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                 // the memory checks' log line
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"                                // CgsGui::GuiEventNetworkInGame
#include "GameShared/GameClasses/Network/StartTime/CgsStartTimeManager.h"                  // HasStartTimePassed / StopSyncingTime
#include "GameShared/GameClasses/Network/VoIP/DirtySock/CgsVoIPManagerDirtySock.h"         // SetGameSendingHeadsetStatus
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h" // GetAccountSettings
#include "GameSource/GameState/BrnGameEvents.h"                                            // FinishedSyncingPlayersEvent
#include "GameSource/GameState/BrnGameStateSharedIO.h"                                     // IsOnlineFreeBurnLobby
#include "GameSource/Network/BrnNetworkModuleIO.h"                                         // PostSimulationInputBuffer / NetworkEventQueue
#include "GameSource/Network/BrnServerInterface.h"                                          // GetGameComponent / GetPlayerInfoComponent / GetTelemetryComponent
#include "GameSource/Network/BrnNetworkGameParams.h"                                        // BrnNetwork::GameParams
#include "GameSource/Network/BrnNetworkPlayerMenuData.h"                                    // BrnNetwork::PlayerMenuData
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h"                      // BrnNetwork::PlayerParams
#include "GameSource/Network/Components/BrnServerInterfaceTelemetry.h"                      // EnableTemetry
#include "GameSource/Network/Managers/BrnNetworkConnectionManager.h"                         // UpdateNATData
#include "GameSource/Network/Managers/BrnNetworkMatchMakingManager.h"                       // Update / StartProcess
#include "GameSource/Network/Managers/BrnNetworkSuspensionManager.h"                        // Update / IsSuspending / Suspend
#include "GameSource/Network/Managers/BrnNetworkPostRoundManager.h"                         // Update
#include "GameSource/Network/Managers/BrnNetworkLaunchManager.h"                            // Start
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"              // GameStateToNetworkInterface::GetCurrentGameMode
#include "GameSource/Resource/BrnResourceAllocator.h"                                      // GetAvailableMemory, BRN_RESOURCE_MEMORY_CHECK

// ===================================================================================
// BrnNetwork::StateManager -- part 1: lifecycle and the small per-frame helpers.
//
//   Construct / Prepare / Release / Destruct   put every member back to its idle value;
//                                              Prepare / Release (un)hook the host-migration
//                                              callback, Release frees the downloaded TOS /
//                                              news, Prepare empties the XUID table
//   IsInLimbo                                  hosting a lobby game while the game state is
//                                              not in an online mode
//   StripWebOfferControlCodes                  cut a web-offer text down to the part between
//                                              its "%}" and "%{" control codes
//   OnGameIDChanged                            restart the freeburn lobby on a new game id
//   Disconnected                               drop every pending request and tell the game
//                                              the instant freeburn is off
//   UpdateSyncTime                             start the round once the synchronised start
//                                              time has passed
//   Update                                     the per-frame tick: NAT data, player texture,
//                                              local car colour, queued freeburn-lobby work,
//                                              the current state's work, joining a launch
//
// The four lifecycle functions share one reset of the cached lobby data: every cache is
// invalid, the marked man and the texture-output player are the invalid id, the district
// cache holds E_DISTRICT_CRISTAL_SUMMIT and the two leave reasons hold their COUNT values.
// ===================================================================================

namespace BrnNetwork
{
    typedef CgsNetwork::ServerInterfaceDirtySock NativeServerInterface;
    // ------------------------------------------------------------------------------------
    // Bind to the owning module and its network manager, then put every member except the
    // XUID table (Prepare fills that) into its idle state.
    // ------------------------------------------------------------------------------------
    void StateManager::Construct(BrnNetworkModule* lpNetworkModule)
    {
        CGS_ASSERT_AT(lpNetworkModule != 0,
            "lpNetworkModule",
            CGS_ARTIST_FILE, 75 /* ARTIST 0x82548F80 */);
        mpNetworkModule  = lpNetworkModule;
        mpNetworkManager = lpNetworkModule->GetNetworkManager();
        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 78 /* ARTIST 0x82548FB4 */);

        meState                  = E_STATE_COUNT;
        meOutputPlayerTexture    = 0;
        mNetworkPlayerIDToOutput = -1;
        mpTOS                    = 0;
        mpNews                   = 0;

        mbCreatedFromMenus                  = false;
        mbInstantFreeburn                   = false;
        mbDoInviteAfterCreate               = false;
        mbSuspendAfterSignIn                = false;
        mbReadyToJoinGameSession            = false;
        mbLoadingScreenVisible              = false;
        mbStartFreeburnLobbyThisFrame       = false;
        mbStartingAfterJoinThisFrame        = false;
        mbStartingAfterOnlineEventThisFrame = false;
        mbForceStartFreeburnLobbyThisFrame  = false;
        mbRefreshingFreeburnLobbyThisFrame  = false;

        mNewCarData.mCarModelId        = 0;
        mNewCarData.mWheelModelId      = 0;
        mNewCarData.mfDeformAmount     = 0.0f;
        mNewCarData.mbValid            = false;
        mFeverData.mbValid             = false;
        mFeverData.mbHasFever          = false;
        mMarkedManData.mbValid         = false;
        mMarkedManData.mPlayerID       = -1;
        mDistrictData.meDistrict       = BrnWorld::E_DISTRICT_CRISTAL_SUMMIT;
        mDistrictData.mfLastSentTime   = 0.0f;
        mDistrictData.mbValid          = false;
        mCarColourData.mfLastSentTime  = 0.0f;
        mCarColourData.mbValid         = false;
        mCarColourData.mu16CarColourIndex   = 0;
        mCarColourData.mu16PaintFinishIndex = 0;

        mbSetNotPlaying                     = false;
        mbForceStartFreeburnLobby           = false;
        mbAreWeAutosaving                   = false;
        meLeftReason = E_LEFT_GAME_REASON_COUNT;
        meKickReason = CgsNetwork::E_KICKREASON_COUNT;
        mbCloseLimboGameWhenIdle            = false;
    }

    // ------------------------------------------------------------------------------------
    // Back to the idle state (the per-frame freeburn-lobby requests are left alone), hook
    // the host-migration callback and empty the XUID table. Always done in one step.
    // ------------------------------------------------------------------------------------
    bool StateManager::Prepare()
    {
        meState                  = E_STATE_COUNT;
        meOutputPlayerTexture    = 0;
        mNetworkPlayerIDToOutput = -1;
        mpTOS                    = 0;
        mpNews                   = 0;

        mbCreatedFromMenus       = false;
        mbInstantFreeburn        = false;
        mbDoInviteAfterCreate    = false;
        mbSuspendAfterSignIn     = false;
        mbReadyToJoinGameSession = false;
        mbLoadingScreenVisible   = false;
        mNewCarData.mCarModelId        = 0;
        mNewCarData.mWheelModelId      = 0;
        mNewCarData.mfDeformAmount     = 0.0f;
        mNewCarData.mbValid            = false;
        mFeverData.mbHasFever          = false;
        mFeverData.mbValid             = false;
        mMarkedManData.mbValid         = false;
        mMarkedManData.mPlayerID       = -1;
        mDistrictData.meDistrict       = BrnWorld::E_DISTRICT_CRISTAL_SUMMIT;
        mDistrictData.mfLastSentTime   = 0.0f;
        mDistrictData.mbValid          = false;
        mCarColourData.mfLastSentTime  = 0.0f;
        mCarColourData.mbValid         = false;
        mCarColourData.mu16CarColourIndex   = 0;
        mCarColourData.mu16PaintFinishIndex = 0;

        mbSetNotPlaying          = false;

        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 180 /* ARTIST 0x8256907C */);
        CGS_ASSERT_AT(mpNetworkManager->GetHostMigrationManager() != 0,
            "mpNetworkManager->GetHostMigrationManager()",
            CGS_ARTIST_FILE, 181 /* ARTIST 0x825690A4 */);
        mpNetworkManager->GetHostMigrationManager()->RegisterHostMigrationCallback(&HostChangedCallback, this);

        mbForceStartFreeburnLobby = false;
        mbAreWeAutosaving         = false;
        mbCloseLimboGameWhenIdle  = false;
        meLeftReason = E_LEFT_GAME_REASON_COUNT;
        meKickReason = CgsNetwork::E_KICKREASON_COUNT;

        for (s32 liSlot = 0; liSlot < CurrentPlayerXUIDs::KI_NUM_SLOTS; ++liSlot)
        {
            mCurrentPlayerXUIDs.maSlots[liSlot].miPlayerId = CurrentPlayerXUIDs::KI_FREE_SLOT;
            memset(&mCurrentPlayerXUIDs.maSlots[liSlot].mu64XUID, 0, sizeof(mCurrentPlayerXUIDs.maSlots[liSlot].mu64XUID));
        }

        return true;
    }

    // ------------------------------------------------------------------------------------
    // Unhook the host-migration callback, go back to the idle state (the per-frame
    // freeburn-lobby requests are left alone) and free the downloaded TOS and news.
    // ------------------------------------------------------------------------------------
    bool StateManager::Release()
    {
        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 212 /* ARTIST 0x82569150 */);
        CGS_ASSERT_AT(mpNetworkManager->GetHostMigrationManager() != 0,
            "mpNetworkManager->GetHostMigrationManager()",
            CGS_ARTIST_FILE, 213 /* ARTIST 0x82569178 */);
        mpNetworkManager->GetHostMigrationManager()->UnregisterHostMigrationCallback(&HostChangedCallback);

        mNewCarData.mCarModelId        = 0;
        mNewCarData.mWheelModelId      = 0;
        mNewCarData.mfDeformAmount     = 0.0f;
        mNewCarData.mbValid            = false;
        mFeverData.mbValid             = false;
        mFeverData.mbHasFever          = false;
        mMarkedManData.mbValid         = false;
        mMarkedManData.mPlayerID       = -1;
        mDistrictData.meDistrict       = BrnWorld::E_DISTRICT_CRISTAL_SUMMIT;
        mDistrictData.mfLastSentTime   = 0.0f;
        mDistrictData.mbValid          = false;
        mCarColourData.mfLastSentTime  = 0.0f;
        mCarColourData.mbValid         = false;
        mCarColourData.mu16CarColourIndex   = 0;
        mCarColourData.mu16PaintFinishIndex = 0;

        mbSetNotPlaying          = false;
        mbCreatedFromMenus       = false;
        mbInstantFreeburn        = false;
        mbDoInviteAfterCreate    = false;
        mbSuspendAfterSignIn     = false;
        mbReadyToJoinGameSession = false;
        mbLoadingScreenVisible   = false;

        meState                  = E_STATE_COUNT;
        meOutputPlayerTexture    = 0;
        mNetworkPlayerIDToOutput = -1;

        mbForceStartFreeburnLobby = false;
        mbAreWeAutosaving         = false;
        meLeftReason = E_LEFT_GAME_REASON_COUNT;
        meKickReason = CgsNetwork::E_KICKREASON_COUNT;
        mbCloseLimboGameWhenIdle  = false;

        if (mpTOS != 0)
        {
            CgsNetwork::ServerInterfaceDirtySock::MemFree(mpTOS, 0, 0);
            mpTOS = 0;
        }
        if (mpNews != 0)
        {
            CgsNetwork::ServerInterfaceDirtySock::MemFree(mpNews, 0, 0);
            mpNews = 0;
        }

        return true;
    }

    // ------------------------------------------------------------------------------------
    // Drop the module and manager bindings and put every other member except the XUID
    // table back into its idle state.
    // ------------------------------------------------------------------------------------
    void StateManager::Destruct()
    {
        mNewCarData.mCarModelId        = 0;
        mNewCarData.mWheelModelId      = 0;
        mNewCarData.mfDeformAmount     = 0.0f;
        mNewCarData.mbValid            = false;
        mMarkedManData.mPlayerID       = -1;
        mMarkedManData.mbValid         = false;
        mFeverData.mbHasFever          = false;
        mFeverData.mbValid             = false;
        mDistrictData.meDistrict       = BrnWorld::E_DISTRICT_CRISTAL_SUMMIT;
        mDistrictData.mfLastSentTime   = 0.0f;
        mDistrictData.mbValid          = false;
        mCarColourData.mfLastSentTime  = 0.0f;
        mCarColourData.mbValid         = false;
        mCarColourData.mu16CarColourIndex   = 0;
        mCarColourData.mu16PaintFinishIndex = 0;

        mbSetNotPlaying          = false;
        meState                  = E_STATE_COUNT;
        meOutputPlayerTexture    = 0;
        mNetworkPlayerIDToOutput = -1;
        mpNetworkManager         = 0;
        mpNetworkModule          = 0;
        mpTOS                    = 0;
        mpNews                   = 0;

        mbStartFreeburnLobbyThisFrame       = false;
        mbStartingAfterJoinThisFrame        = false;
        mbStartingAfterOnlineEventThisFrame = false;
        mbForceStartFreeburnLobbyThisFrame  = false;
        mbRefreshingFreeburnLobbyThisFrame  = false;

        mbCreatedFromMenus        = false;
        mbInstantFreeburn         = false;
        mbDoInviteAfterCreate     = false;
        mbSuspendAfterSignIn      = false;
        mbReadyToJoinGameSession  = false;
        mbLoadingScreenVisible    = false;
        mbForceStartFreeburnLobby = false;
        mbAreWeAutosaving         = false;
        meLeftReason = E_LEFT_GAME_REASON_COUNT;
        meKickReason = CgsNetwork::E_KICKREASON_COUNT;
        mbCloseLimboGameWhenIdle  = false;
    }

    // ------------------------------------------------------------------------------------
    // "In limbo": we host a game we are in, but the game state is not running an online
    // mode (the host backed out to offline play with the session still open).
    // ------------------------------------------------------------------------------------
    bool StateManager::IsInLimbo()
    {
        return mpNetworkManager->GetPlayerManager()->AmIHost()
            && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
            && !mpNetworkModule->GetGameStateToNetworkInterface()->GetIsInOnlineGameMode();
    }

    // ------------------------------------------------------------------------------------
    // A downloaded web-offer text carries its payload between a "%}" and a "%{" control
    // code. Returns the payload (skipping a UTF-8 byte-order mark right after "%}") with the
    // closing code cut off in place, or null when there is no "%}".
    // ------------------------------------------------------------------------------------
    // DWARF BrnNetworkStateManager.cpp:5004 declares lpcEndTag first in the body; ARTIST (0x825495E8) returns
    // the strstr result straight away when there is no "%}" (its own epilogue copy).
    char* StateManager::StripWebOfferControlCodes(char* lpcBuffer)
    {
        char* lpcEndTag;

        lpcBuffer = strstr(lpcBuffer, "%}");
        if (lpcBuffer == 0)
        {
            return lpcBuffer;
        }

        lpcBuffer += 2;

        const u8* lpu8Text = reinterpret_cast<const u8*>(lpcBuffer);
        if (lpu8Text[0] == 0xEF && lpu8Text[1] == 0xBB && lpu8Text[2] == 0xBF)
        {
            lpcBuffer += 3;
        }

        lpcEndTag = strstr(lpcBuffer, "%{");
        if (lpcEndTag != 0)
        {
            *lpcEndTag = '\0';
        }
        return lpcBuffer;
    }

    // ------------------------------------------------------------------------------------
    // The server moved us to a new game id. With other players in the game the freeburn
    // lobby restarts (forced); while matchmaking is still busy the restart is only flagged.
    // ------------------------------------------------------------------------------------
    void StateManager::OnGameIDChanged()
    {
        if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
            && mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame() > 1)
        {
            if (meState == E_STATE_WAIT_MATCHMAKING)
            {
                mbForceStartFreeburnLobby = true;
            }
            else
            {
                StartFreeBurnLobbyGameMode(false, false, true, false);
            }
        }
    }

    // ------------------------------------------------------------------------------------
    // The connection to the server was lost: go idle, forget every cached lobby change and
    // pending request, drop the downloads and any invite, and tell the game the instant
    // freeburn is off.
    // ------------------------------------------------------------------------------------
    void StateManager::Disconnected()
    {
        mbCreatedFromMenus        = false;
        meState                   = E_STATE_COUNT;
        mbInstantFreeburn         = false;
        mMarkedManData.mbValid    = false;
        mNewCarData.mbValid       = false;
        mDistrictData.mbValid     = false;
        mCarColourData.mbValid    = false;
        mFeverData.mbValid        = false;
        mbForceStartFreeburnLobby = false;
        mbSetNotPlaying           = false;

        ReleaseNewsAndTOSDownload();
        mpNetworkManager->GetNetworkInviteManager()->LogInComplete(false);

        mbCloseLimboGameWhenIdle = false;

        BrnNetworkModuleIO::NetworkOutInstantFreeburnEvent lInstantFreeburnEvent;
        lInstantFreeburnEvent.mbIsDoingInstantFreeburn = false;
        mpNetworkModule->GetNetworkEventQueue()->AddEvent(lInstantFreeburnEvent);
    }

    const f32 StateManager::CachedDistrictData::KF_DISTRICT_UPDATE_INTERVAL     = 15.0f;
    const f32 StateManager::CachedCarColourData::KF_CAR_COLOUR_UPDATE_INTERVAL = 15.0f;

    // ------------------------------------------------------------------------------------
    // Waiting for the synchronised start. Once the start time has passed the round starts,
    // the game state hears that every player is synced, the game takes over the headset
    // status and we go racing (or idle, when the "game" is the freeburn lobby).
    // ------------------------------------------------------------------------------------
    void StateManager::UpdateSyncTime()
    {
        if (mpNetworkManager->GetStartTimeManager()->HasStartTimePassed())
        {
            mpNetworkManager->OnRoundStart();

            BrnGameState::GameStateModuleIO::FinishedSyncingPlayersEvent lEvent;
            mpNetworkModule->GetGameEventQueue()->AddEvent(
                lEvent, BrnGameState::GameStateModuleIO::E_EVENT_FINISHED_SYNCING_PLAYERS);

            // DWARF's block holds only lEvent; PS3 0x613D80 sets the headset status in each arm (:4856 / :4865).
            if (mpNetworkManager->IsDoingFreeBurnLobby())
            {
                mpNetworkManager->GetVoIPManager()->SetGameSendingHeadsetStatus(true);
                meState = E_STATE_COUNT;
            }
            else
            {
                mpNetworkManager->GetVoIPManager()->SetGameSendingHeadsetStatus(true);
                meState = E_STATE_RACING;
            }
        }
    }

    // ------------------------------------------------------------------------------------
    // The per-frame tick. Keeps the NAT data and the player-texture output going, pushes a
    // changed local car colour into the lobby parameters, services the queued freeburn-lobby
    // restart / refresh, runs the current state's work and finally joins a game the host
    // started under us. Every step is followed by the available-memory check against the
    // reading taken on entry.
    // ------------------------------------------------------------------------------------
    void StateManager::Update(const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput)
    {
        u32 luAvailableMemory = BrnResource::GetAvailableMemory();
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 410);

        mpNetworkManager->GetConnectionManager()->UpdateNATData();
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 413);

        OutputPlayerTexture();
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 416);

        {
            CgsNetwork::ServerInterfaceGames* lpGamesComponent;
            NetworkPlayerID lLocalNetworkPlayerID;
            PlayerParams lPlayerParams;
            EActiveRaceCarIndex lePlayerActiveRaceCarIndex;

            lpGamesComponent = mpNetworkManager->GetServerInterface()->GetGameComponent();

            CGS_ASSERT_AT(lpGamesComponent != 0, "lpGamesComponent", CGS_ARTIST_FILE, 425);
            CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_FILE, 427);
            CGS_ASSERT_AT(lpInput->GetActiveRaceCarInterface() != 0, "lpInput->GetActiveRaceCarInterface()", CGS_ARTIST_FILE, 428);

            if (lpInput->GetActiveRaceCarInterface()->IsPlayerCarActive())
            {
                lePlayerActiveRaceCarIndex = lpInput->GetActiveRaceCarInterface()->GetPlayerActiveRaceCarIndex();

                if (lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0
                    && lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)
                {
                    const u32 luColourIndex =
                        lpInput->GetActiveRaceCarInterface()->GetActiveRaceCarColourIndex(lePlayerActiveRaceCarIndex);
                    const u32 luPaintFinishIndex = static_cast<u32>(
                        lpInput->GetActiveRaceCarInterface()->GetActiveRaceCarPaintFinishIndex(lePlayerActiveRaceCarIndex));

                    if (luColourIndex != static_cast<u32>(-1) && luPaintFinishIndex != static_cast<u32>(-1)
                        && (luColourIndex != mpNetworkManager->GetCurrentCarColourIndex()
                            || luPaintFinishIndex != mpNetworkManager->GetCurrentPaintFinishIndex()))
                    {
                        const u16 lu16CarColourIndex   = static_cast<u16>(luColourIndex);
                        const u16 lu16PaintFinishIndex = static_cast<u16>(luPaintFinishIndex);

                        if (lpGamesComponent->IsLocalPlayerInGame() && !lpGamesComponent->IsGameStarted())
                        {
                            lPlayerParams.Prepare();

                            lLocalNetworkPlayerID = -1;
                            if (mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID))
                            {
                                lpGamesComponent->GetPlayerParametersByPlayerID(lLocalNetworkPlayerID, &lPlayerParams);

                                CGS_ASSERT_STREAM_AT(lu16PaintFinishIndex < 4,
                                    "Invalid Paint Finish: " << static_cast<s32>(lu16PaintFinishIndex) << "\n",
                                    CGS_ARTIST_FILE, 463);

                                mCarColourData.mbValid = lu16CarColourIndex != lPlayerParams.GetCarColourIndex()
                                                      || lu16PaintFinishIndex != lPlayerParams.GetPaintFinishIndex();
                                mCarColourData.mu16CarColourIndex   = lu16CarColourIndex;
                                mCarColourData.mu16PaintFinishIndex = lu16PaintFinishIndex;
                            }
                        }

                        mpNetworkManager->SetCurrentCarColourIndex(lu16CarColourIndex);
                        mpNetworkManager->SetCurrentPaintFinishIndex(lu16PaintFinishIndex);
                    }
                }
            }
        }
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 479);

        if (mbStartFreeburnLobbyThisFrame)
        {
            StartFreeBurnLobbyGameMode(mbStartingAfterJoinThisFrame, mbStartingAfterOnlineEventThisFrame,
                                       mbForceStartFreeburnLobbyThisFrame, false);
            mbStartFreeburnLobbyThisFrame       = false;
            mbStartingAfterJoinThisFrame        = false;
            mbStartingAfterOnlineEventThisFrame = false;
            mbForceStartFreeburnLobbyThisFrame  = false;
        }

        if (mbRefreshingFreeburnLobbyThisFrame)
        {
            RefreshFreeBurnLobbyGameMode();
            mbRefreshingFreeburnLobbyThisFrame = false;
        }

        switch (meState)
        {
        case E_STATE_LOGIN:
            UpdateLogin(lpInput);
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 507);
            break;

        case E_STATE_LAUNCHING:
            UpdateLaunching();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 514);
            break;

        case E_STATE_WAIT_GAME_MODE_START:
        case E_STATE_RACING:
        case E_STATE_WAIT_TEAM_SELECTION:
        case E_STATE_PREPARING_FOR_INVITE:
        case E_STATE_PREPARED_FOR_INVITE:
            break;

        case E_STATE_WAIT_CAR_SELECT:
            if (HaveAllSelectedACar())
            {
                BrnNetworkModuleIO::NetworkOutShowLoadingScreen lShowLoadingScreen;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lShowLoadingScreen);
                meState = E_STATE_WAIT_FOR_LOADING_SCREEN;

                NetworkPlayerID lPlayerID = -1;
                while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                           &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                {
                    PlayerMenuData* lpMenuData = static_cast<PlayerMenuData*>(
                        mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
                    CGS_ASSERT_AT(lpMenuData != 0, "lpMenuData", CGS_ARTIST_FILE, 539);
                    lpMenuData->mbFinalCarSelection = false;
                }
            }
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 543);
            break;

        case E_STATE_SYNC_TIME:
            UpdateSyncTime();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 550);
            break;

        case E_STATE_WAIT_MATCHMAKING:
            mpNetworkManager->GetMatchMakingManager()->Update();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 557);
            break;

        case E_STATE_WAIT_SUSPENSION_IDLE_TO_SUSPEND:
            mpNetworkManager->GetSuspensionManager()->Update();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 565);
            if (!mpNetworkManager->GetSuspensionManager()->IsSuspending())
            {
                if (!mpNetworkManager->GetServerInterface()->NativeServerInterface::IsSuspended())
                {
                    meState = E_STATE_WAIT_SUSPENSION;
                    // FLAG: Suspend is expanded inline here and both suspension types yield the
                    // same interface flags, so the type argument cannot be read back; OFFLINE is
                    // assumed.
                    mpNetworkManager->GetSuspensionManager()->Suspend(SuspensionManager::E_SUSPENSION_TYPE_OFFLINE,
                                                                     &SuspensionFinishedCallback, this);
                }
                else
                {
                    meState = E_STATE_COUNT;
                }
            }
            break;

        case E_STATE_WAIT_SUSPENSION_IDLE_LEAVING_GAME:
            mpNetworkManager->GetSuspensionManager()->Update();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 585);
            if (!mpNetworkManager->GetSuspensionManager()->IsSuspending())
            {
                if (!mpNetworkManager->GetServerInterface()->NativeServerInterface::IsSuspended())
                {
                    meState = E_STATE_WAIT_SUSPENSION_LEAVING_GAME;
                    // FLAG: suspension type not recoverable (see above); OFFLINE is assumed.
                    mpNetworkManager->GetSuspensionManager()->Suspend(SuspensionManager::E_SUSPENSION_TYPE_OFFLINE,
                                                                     &SuspensionFinishedCallback, this);
                }
                else
                {
                    meState = E_STATE_COUNT;
                }
            }
            break;

        case E_STATE_WAIT_SUSPENSION:
        case E_STATE_WAIT_SUSPENSION_LEAVING_GAME:
            mpNetworkManager->GetSuspensionManager()->Update();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 605);
            break;

        case E_STATE_WAIT_POST_ROUND:
            mpNetworkManager->GetPostRoundManager()->Update();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 612);
            break;

        case E_STATE_WAIT_MODIFY_GAME:
            if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                != CgsNetwork::ServerInterfaceDirtySock::E_STATUS_BUSY)
            {
                if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                    == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR)
                {
                    mpNetworkManager->GetServerInterface()->NativeServerInterface::ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
                }

                CgsGui::GuiEventNetworkInGame lInGameEvent;
                lInGameEvent.mbGameModified = true;
                mpNetworkModule->AddOutputGuiEvent(lInGameEvent);
                meState = E_STATE_COUNT;
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 634);
            }
            break;

        case E_STATE_WAIT_SERVER_INTERFACE_ACTION:
            if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                != CgsNetwork::ServerInterfaceDirtySock::E_STATUS_BUSY)
            {
                if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                    == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR)
                {
                    mpNetworkManager->GetServerInterface()->NativeServerInterface::ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
                }
                meState = E_STATE_COUNT;
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 651);
            }
            break;

        case E_STATE_WAIT_FOR_LOADING_SCREEN:
        {
            BrnNetworkModuleIO::NetworkOutShowLoadingScreen lShowLoadingScreen;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lShowLoadingScreen);
            break;
        }

        case E_STATE_WAIT_DOWNLOAD_NEWS_IDLE:
        case E_STATE_WAIT_DOWNLOAD_TOS_IDLE:
        case E_STATE_WAIT_DOWNLOAD_NEWS:
        case E_STATE_WAIT_DOWNLOAD_TOS:
            UpdateNewsAndTOSDownload();
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 676);
            break;

        case E_STATE_WAIT_UPDATE_ACCOUNT:
            switch (mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetStatus())
            {
            case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_BUSY:
                break;

            case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE:
            {
                BrnNetworkModuleIO::NetworkOutAccountUpdateComplete lNetworkUpdateAccountCompleteEvent;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkUpdateAccountCompleteEvent);

                bool lbAgreeToShareInfoEA;
                bool lbAgreeToShareInfoPartners;
                bool lbTelemetryEnable;
                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetAccountSettings(
                    &lbAgreeToShareInfoEA, &lbAgreeToShareInfoPartners, &lbTelemetryEnable);
                mpNetworkManager->GetServerInterface()->GetTelemetryComponent()->EnableTemetry(lbTelemetryEnable);
                meState = E_STATE_COUNT;
                break;
            }

            case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR:
            {
                BrnNetworkModuleIO::NetworkOutAccountUpdateComplete lNetworkUpdateAccountCompleteEvent;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkUpdateAccountCompleteEvent);
                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->ClearLastError();
                meState = E_STATE_COUNT;
                break;
            }

            default:
                CGS_FAIL_AT("Invalid component status\n", CGS_ARTIST_FILE, 729);
                break;
            }
            break;

        case E_STATE_COUNT:
            if (mbCloseLimboGameWhenIdle)
            {
                mbCloseLimboGameWhenIdle = false;
                if (IsInLimbo())
                {
                    mpNetworkManager->GetMatchMakingManager()->StartProcess(
                        MatchMakingManager::E_PROCESS_LEAVE_GAME, &LeaveGameForOfflineGameFinishedCallback, this);
                    meState = E_STATE_WAIT_MATCHMAKING;
                    break;
                }
            }

            if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                && mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                       == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE
                && !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted()
                && (mMarkedManData.mbValid
                    || mNewCarData.mbValid
                    || mFeverData.mbValid
                    || (mDistrictData.mbValid
                        && mDistrictData.mfLastSentTime + CachedDistrictData::KF_DISTRICT_UPDATE_INTERVAL
                               < mpNetworkManager->GetTime().GetFloatVal())
                    || (mCarColourData.mbValid
                        && mCarColourData.mfLastSentTime + CachedCarColourData::KF_CAR_COLOUR_UPDATE_INTERVAL
                               < mpNetworkManager->GetTime().GetFloatVal())
                    || mbSetNotPlaying))
            {
                    PlayerParams    lLocalPlayerParams;
                    NetworkPlayerID lLocalNetworkPlayerID = -1;
                    bool            lbParamsUpdated       = false;

                    if (mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID))
                    {
                        lLocalPlayerParams.Prepare();
                        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(
                            lLocalNetworkPlayerID, &lLocalPlayerParams);

                        if (mMarkedManData.mbValid)
                        {
                            if (lLocalPlayerParams.GetMarkedPlayerID() != mMarkedManData.mPlayerID)
                            {
                                lLocalPlayerParams.SetMarkedPlayerID(mMarkedManData.mPlayerID);
                                lbParamsUpdated = true;
                            }
                            mMarkedManData.mbValid = false;
                        }

                        if (mFeverData.mbValid)
                        {
                            if (lLocalPlayerParams.HasFever() != mFeverData.mbHasFever)
                            {
                                lLocalPlayerParams.SetHasFever(mFeverData.mbHasFever);
                                lbParamsUpdated = true;
                            }
                            mFeverData.mbValid = false;
                        }

                        if (mNewCarData.mbValid)
                        {
                            CgsID lFreeBurnCarID;
                            lLocalPlayerParams.GetFreeBurnCarID(&lFreeBurnCarID);
                            CGS_ASSERT_AT(mNewCarData.mCarModelId != 0, "mNewCarData.mCarModelId != kCGSID_NULL", CGS_ARTIST_FILE, 804);
                            if (lFreeBurnCarID != mNewCarData.mCarModelId)
                            {
                                lLocalPlayerParams.SetFreeBurnCarID(mNewCarData.mCarModelId);
                                lLocalPlayerParams.SetIsCarDeformed(mNewCarData.mfDeformAmount);
                                lbParamsUpdated = true;
                            }
                            mNewCarData.mbValid = false;
                        }

                        if (mCarColourData.mbValid)
                        {
                            if (lLocalPlayerParams.GetCarColourIndex() != mCarColourData.mu16CarColourIndex)
                            {
                                lLocalPlayerParams.SetCarColourIndex(mCarColourData.mu16CarColourIndex);
                                lbParamsUpdated = true;
                                CGS_ASSERT_STREAM_AT(lLocalPlayerParams.GetPaintFinishIndex() < 4,
                                    "Invalid Paint Finish: " << static_cast<s32>(lLocalPlayerParams.GetPaintFinishIndex()) << "\n",
                                    CGS_ARTIST_FILE, 820);
                            }
                            if (lLocalPlayerParams.GetPaintFinishIndex() != mCarColourData.mu16PaintFinishIndex)
                            {
                                lLocalPlayerParams.SetPaintFinishIndex(mCarColourData.mu16PaintFinishIndex);
                                lbParamsUpdated = true;
                                CGS_ASSERT_STREAM_AT(lLocalPlayerParams.GetPaintFinishIndex() < 4,
                                    "Invalid Paint Finish: " << static_cast<s32>(lLocalPlayerParams.GetPaintFinishIndex()) << "\n",
                                    CGS_ARTIST_FILE, 827);
                            }
                            mCarColourData.mbValid        = false;
                            mCarColourData.mfLastSentTime = mpNetworkManager->GetTime().GetFloatVal();
                        }

                        if (mbSetNotPlaying)
                        {
                            if (lLocalPlayerParams.IsPlaying())
                            {
                                lLocalPlayerParams.SetPlaying(false);
                                lbParamsUpdated = true;
                            }
                            mbSetNotPlaying = false;
                        }

                        if (lbParamsUpdated)
                        {
                            mpNetworkManager->GetServerInterface()->GetGameComponent()->UpdatePlayerParameters(
                                lLocalNetworkPlayerID, &lLocalPlayerParams);
                            meState = E_STATE_WAIT_SERVER_INTERFACE_ACTION;
                        }
                    }
            }
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 852);
            break;

        default:
            CGS_FAIL_STREAM_AT("Unknown state " << static_cast<s32>(meState) << "\n", CGS_ARTIST_FILE, 858);
            break;
        }
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 862);

        // A client whose host started the game while we idled in the lobby (or while syncing
        // for a freeburn-lobby / showtime round) joins the launch.
        if (mpNetworkModule != 0 && mpNetworkModule->GetGameStateToNetworkInterface() != 0)
        {
            if ((meState == E_STATE_COUNT
                || (meState == E_STATE_SYNC_TIME
                    && BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(
                           mpNetworkModule->GetGameStateToNetworkInterface()->GetCurrentGameMode())))
                && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                    && !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost()
                    && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
            {
                    GameParams lGameParams;

                    if (meState == E_STATE_SYNC_TIME)
                    {
                        mpNetworkManager->GetStartTimeManager()->StopSyncingTime();
                    }

                    lGameParams.Prepare();
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

                    BrnNetworkModuleIO::NetworkOutLaunchEvent lNetworkLaunchEvent;
                    lNetworkLaunchEvent.meGameModeType =
                        static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lGameParams.GameMode());
                    lNetworkLaunchEvent.mHostPlayerID = mpNetworkManager->GetPlayerManager()->GetHostPlayerID();
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkLaunchEvent);

                    mpNetworkManager->GetLaunchManager()->Start();
                    mpNetworkManager->OnGameLaunching();
                    mpNetworkManager->GetVoIPManager()->SetGameSendingHeadsetStatus(false);
                    meState = E_STATE_LAUNCHING;
                    // ARTIST 0x82577DA8..0x82577DC8: the network log channel.
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "Setting state to launching: starting launch\n";
            }
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 904);
        }
    }
} // namespace BrnNetwork

// FOLDED FROM BrnNetworkStateManager_wN1_02.cpp
#include <xtl.h>
// ===================================================================================
// BrnNetwork::StateManager -- part 2: log-in, launching, news/TOS download, the
// free-burn lobby helpers and the matchmaking / suspension completion callbacks.
//
// Every manager and component is reached through the owning BrnNetworkManager's
// accessors; every StateManager member by name.
//
// Network-out records come from BrnNetworkOutEventTypeDefs.h, game events from
// BrnGameEvents.h.
// ===================================================================================

#include "GameSource/Network/Managers/BrnNetworkStateManager.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                                // CgsContainers::BitArray (scalp slots)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                // the memory checks' log line
#include "GameShared/GameClasses/Development/CgsStrStream.h"                              // CgsDev::StrStream (streamed asserts)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // CgsDev::DebugInterface
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"                               // GuiEventNetworkConnected / InGame / InGameFailed / Launched
#include "GameShared/GameClasses/Gui/CgsGuiEventAddLocalisedTextPointer.h"                // CgsGui::GuiEventAddLocalisedTextPointer
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"                          // CgsNetwork::K_INVALID_PLAYER_ID
#include "GameShared/GameClasses/Network/CgsNetworkVersionDisplay.h"                      // CgsNetwork::VersionDisplay
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                      // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                      // CgsNetwork::NetworkPlayer
#include "GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h"               // CgsNetwork::HostMigrationManager
#include "GameShared/GameClasses/Network/StartTime/CgsStartTimeManager.h"                 // CgsNetwork::StartTimeManager
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"         // EComponents
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceServerInfo.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceHttp.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceTelemetry.h"
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterfaceErrors.h"   // CgsNetwork::EServerInterfaceError
#include "GameShared/GameClasses/Network/Buddies/DirtySock/CgsBuddyManagerDirtySock.h"   // CgsNetwork::BuddyManagerBase::CancelInvites
#include "GameSource/GameState/BrnGameEvents.h"                                           // ChangePlayerCarEvent
#include "GameSource/GameState/BrnGameStateSharedIO.h"                                    // EGameModeType / IsOnlineFreeBurnLobby
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                                     // GuiEventNetworkCustomMatchResults / NetworkConnect / ...
#include "GameSource/Gui/Events/BrnGuiEventNetworkCreateGame.h"                           // BrnGui::GuiEventNetworkCreateGame
#include "GameSource/Network/BrnNetworkModule.h"                                          // BrnNetworkModule
#include "GameSource/Network/BrnNetworkModuleIO.h"                                        // NetworkEventQueue
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                // NetworkOut* records
#include "GameSource/Network/BrnNetworkManager.h"                                         // accessors + the login / camera / buddy manager types
#include "GameSource/Network/BrnServerInterface.h"                                        // BrnServerInterface
#include "GameSource/Network/BrnNetworkGameParams.h"                                      // BrnNetwork::GameParams
#include "GameSource/Network/BrnNetworkPlayerMenuData.h"                                  // BrnNetwork::PlayerMenuData
#include "GameSource/Network/Components/BrnServerInterfaceDownloadableConfig.h"           // TOSBufferSize
#include "GameSource/Network/Managers/BrnNetworkSuspensionManager.h"
#include "GameSource/Network/Managers/BrnNetworkMatchMakingManager.h"
#include "GameSource/Network/Managers/BrnNetworkLaunchManager.h"
#include "GameSource/Network/Managers/BrnNetworkTeamSelectionManager.h"
#include "GameSource/Network/Managers/BrnNetworkInviteManager.h"
#include "GameSource/Network/Managers/BrnNetworkPlayerStatsManager.h"
#include "GameSource/Network/Managers/BrnNetworkImageManager.h"
#include "GameSource/Network/Parameters/BrnNetworkPlayerInfoData.h"                       // BrnNetwork::PlayerInfoData
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h"                    // BrnNetwork::PlayerParams
#include "GameSource/Resource/BrnResourceAllocator.h"                                     // GetAvailableMemory, BRN_RESOURCE_MEMORY_CHECK
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"          // GameStateToNetworkInterface
#include <cstring>   // std::memcpy / std::strlen / std::strncpy

// Platform sign-in state query (provided by the platform layer).

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkStateManager.cpp".

namespace BrnNetwork
{
    namespace
    {
        namespace GsmIO = BrnGameState::GameStateModuleIO;

        // The compressed camera picture is a 160 x 120 DXT1 image: 160 * 120 / 2 bytes.
        const s32 KI_COMPRESSED_CAMERA_PIC_SIZE = 9600;

        // ConnApiControl selector for the downloaded connection mangle setting.
        const s32 KI_CONNAPI_CONTROL_MANGLE = 'mngl';

        // ---- GUI event payload values ------------------------------------------------------
        // The committed GUI event types for these ids are opaque byte records; the values are the
        // enumerators of the payload word.

        // GuiEventNetworkLaunched::ELaunchedStatus.
        const s32 KI_LAUNCHED_STATUS_SUCCESS = 0;
        const s32 KI_LAUNCHED_STATUS_FAILED  = 6;

        // GuiEventNetworkInGameFailed::EInGameFailReason.
        const s32 KI_IN_GAME_FAIL_REASON_FULL                          = 0;
        const s32 KI_IN_GAME_FAIL_REASON_STARTED                       = 1;
        const s32 KI_IN_GAME_FAIL_REASON_UNKNOWN_GAME                  = 2;
        const s32 KI_IN_GAME_FAIL_REASON_CREATE_GAME_FOR_INVITE_FAILED = 3;
        const s32 KI_IN_GAME_FAIL_REASON_COUNT                         = 4;

        template <typename TRecord>
        const CgsModule::Event* AsEvent(const TRecord* lpRecord)
        {
            return reinterpret_cast<const CgsModule::Event*>(lpRecord);
        }

        template <typename TGuiEvent>
        void SetPayloadWord(TGuiEvent* lpEvent, s32 liValue)
        {
            CGS_STATIC_ASSERT((sizeof(lpEvent->maData) == sizeof(s32)), "4-byte GUI payload");
            std::memcpy(lpEvent->maData, &liValue, sizeof(s32));
        }
    }

    // -----------------------------------------------------------------------------------
    // SearchFinishedCallback
    // A failed custom-match search clears the games component's error and publishes an
    // empty result list.
    // -----------------------------------------------------------------------------------
    void StateManager::SearchFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);

        if (!lbSuccess)
        {
            lpStateManager->mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);

            BrnGui::GuiEventNetworkCustomMatchResults lResultsEvent;
            lResultsEvent.miNumGames = 0;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lResultsEvent);
        }
    }

    // -----------------------------------------------------------------------------------
    // ResumeFinishedCallback
    // -----------------------------------------------------------------------------------
    void StateManager::ResumeFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        CGS_ASSERT_AT(lbSuccess,
            "lbSuccess", CGS_ARTIST_FILE, 3612 /* ARTIST 0x825632D8 */);

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        lpStateManager->meState = E_STATE_COUNT;
        lpStateManager->OnFullConnection();
    }

    // -----------------------------------------------------------------------------------
    // SuspensionFinishedCallback
    // Tell the GUI the suspension is done; when it was a suspend to leave the game, also
    // publish why the player left.
    // -----------------------------------------------------------------------------------
    void StateManager::SuspensionFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        CGS_ASSERT_AT(lbSuccess,
            "lbSuccess",
            CGS_ARTIST_FILE, 3579 /* ARTIST 0x82569520 */);

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);

        CgsGui::GuiEvent<46> lSuspendedEvent;
        lpStateManager->mpNetworkModule->AddOutputGuiEvent(lSuspendedEvent);

        if (lpStateManager->meState == E_STATE_WAIT_SUSPENSION_LEAVING_GAME)
        {
            BrnNetworkModuleIO::NetworkOutPlayerLeftGame lLeftGameEvent;
            lLeftGameEvent.meLeftGameReason = lpStateManager->meLeftReason;
            lLeftGameEvent.meKickReason     = lpStateManager->meKickReason;
            lpStateManager->mpNetworkModule->GetNetworkEventQueue()->AddEvent(lLeftGameEvent);
        }

        lpStateManager->meState = E_STATE_COUNT;
    }

    // -----------------------------------------------------------------------------------
    // HostChangedCallback
    // Registered with the host-migration flow: publish whether the local player is the new
    // host and whether this is the first host of the session (no previous host).
    // -----------------------------------------------------------------------------------
    void StateManager::HostChangedCallback(const CgsSystem::TimerStatus* lpTimerStatus,
                                           NetworkPlayerID lOldHostID,
                                           NetworkPlayerID lNewHostID,
                                           void* lpUserData)
    {
        // Function-scope locals as DWARF BrnNetworkStateManager.cpp:5404-5406 declares them.
        StateManager*                                  lpStateManager;
        BrnNetworkModuleIO::NetworkOutHostChangedEvent lNewHostEvent;
        NetworkPlayerID                                lNetworkPlayerID;

        (void)lpTimerStatus;

        lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0,
            "lpStateManager",
            CGS_ARTIST_FILE, 5589 /* ARTIST 0x82563354 */);
        CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0,
            "lpStateManager->mpNetworkManager",
            CGS_ARTIST_FILE, 5590 /* ARTIST 0x8256337C */);
        CGS_ASSERT_AT(lpStateManager->mpNetworkManager->GetPlayerManager() != 0,
            "lpStateManager->mpNetworkManager->GetPlayerManager()",
            CGS_ARTIST_FILE, 5591 /* ARTIST 0x825633A4 */);

        // The inlined GetNextLocalPlayerID (ARTIST 0x825633B4..0x825633E8: id seeded -1, then the bool).
        lNetworkPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
        const bool lbHaveLocalPlayer =
            lpStateManager->mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lNetworkPlayerID);
        if (lbHaveLocalPlayer)
        {
            lNewHostEvent.mbIsLocalPlayerNowHost = (lNetworkPlayerID == lNewHostID);
        }
        else
        {
            lNewHostEvent.mbIsLocalPlayerNowHost = false;
        }
        lNewHostEvent.mbIsFirstHost          = (lOldHostID == CgsNetwork::K_INVALID_PLAYER_ID);

        CGS_ASSERT_AT(lpStateManager->mpNetworkModule != 0,
            "lpStateManager->mpNetworkModule",
            CGS_ARTIST_FILE, 5611 /* ARTIST 0x82563420 */);
        CGS_ASSERT_AT(lpStateManager->mpNetworkModule->GetNetworkEventQueue() != 0,
            "lpStateManager->mpNetworkModule->GetNetworkEventQueue()",
            CGS_ARTIST_FILE, 5612 /* ARTIST 0x8256344C */);
        lpStateManager->mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNewHostEvent);
    }

    // -----------------------------------------------------------------------------------
    // GetCompressedCameraPicCallback
    // The compressor finished the local camera picture: hand the DXT1 pixels on.
    // -----------------------------------------------------------------------------------
    void StateManager::GetCompressedCameraPicCallback(void* lpPixels, void* lpUserData)
    {
        CGS_ASSERT_AT(lpPixels != 0,
            "lpPixels",
            CGS_ARTIST_FILE, 5632 /* ARTIST 0x825634B0 */);
        CGS_ASSERT_AT(lpUserData != 0,
            "lpUserData",
            CGS_ARTIST_FILE, 5633 /* ARTIST 0x825634D4 */);

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0,
            "lpStateManager",
            CGS_ARTIST_FILE, 5635 /* ARTIST 0x825634F0 */);

        BrnNetworkModuleIO::NetworkOutCamPicCompressedEvent lCompressedEvent;
        lCompressedEvent.meCompressedFormat    = renderengine::PIXELFORMAT_DXT1;
        lCompressedEvent.miCompressedPixelSize = KI_COMPRESSED_CAMERA_PIC_SIZE;
        lCompressedEvent.mpcCompressedPixels   = static_cast<char*>(lpPixels);
        lpStateManager->mpNetworkModule->GetNetworkEventQueue()->AddEvent(lCompressedEvent);
    }

    // -----------------------------------------------------------------------------------
    // CreateInviteGame
    // Create a game for an outgoing invite: the default create-game parameters in the
    // online free-burn lobby mode (15), security 2, unranked.
    // -----------------------------------------------------------------------------------
    void StateManager::CreateInviteGame()
    {
        BrnGui::GuiEventNetworkCreateGame lCreateGameEvent;
        lCreateGameEvent.Construct();
        lCreateGameEvent.meGameMode = 15;
        lCreateGameEvent.meSecurity = 2;
        lCreateGameEvent.mbRanked   = false;

        CreateGame(&lCreateGameEvent, false);
    }

    // -----------------------------------------------------------------------------------
    // DoInstantFreeburn
    // Quick-join an unranked free-burn game (leaving the current one first if in one).
    // -----------------------------------------------------------------------------------
    void StateManager::DoInstantFreeburn()
    {
        mbForceStartFreeburnLobby = false;
        mpNetworkManager->GetMatchMakingManager()->QuickJoinGame(false, true, QuickJoinFinishedCallback, this);
        meState = E_STATE_WAIT_MATCHMAKING;
    }

    // -----------------------------------------------------------------------------------
    // RefreshFreeBurnLobbyGameMode
    // -----------------------------------------------------------------------------------
    void StateManager::RefreshFreeBurnLobbyGameMode()
    {
        CGS_ASSERT_AT(mbRefreshingFreeburnLobbyThisFrame,
            "mbRefreshingFreeburnLobbyThisFrame", CGS_ARTIST_FILE, 4647 /* ARTIST 0x8256A6E4 */);


        CgsNetwork::ServerInterfaceGames* lpGames = mpNetworkManager->GetServerInterface()->GetGameComponent();
        const bool lbInLobby = lpGames->IsLocalPlayerInGame() && !lpGames->IsGameStarted();
        if (lbInLobby && mpNetworkManager->GetPlayerManager()->GetNumberLocalPlayers() > 0)
        {
            StartFreeBurnLobbyGameMode(false, false, false, true);
        }
    }

    // -----------------------------------------------------------------------------------
    // StartTOSDownload
    // Download the terms of service from the server-configured URL (falling back to the
    // built-in one).
    // -----------------------------------------------------------------------------------
    void StateManager::StartTOSDownload()
    {
        const char* lpcUrlToUse =
            "http://sdevbesl01.online.ea.com/easo/editorial/common/2006/tos/tos.jsp?style=accept&lang=%25s&platform=xbl2";

        // `{ 0 }` (a byte store plus a 255-byte memset) and a fresh read of the network manager's
        // server interface at each use: ARTIST 0x82549740..0x82549790 holds no local for it.
        char lacTosURL[256] = { 0 };

        mpNetworkManager->GetServerInterface()->GetServerInfoComponent()->GetTosUrl(lacTosURL, sizeof(lacTosURL));
        if (lacTosURL[0] != '\0')
        {
            lpcUrlToUse = lacTosURL;
        }

        mpNetworkManager->GetServerInterface()->GetHttpComponent()->StartHttpsDownload(
            lpcUrlToUse,
            mpNetworkManager->GetServerInterface()->GetDownloadableConfigComponent()->TOSBufferSize(),
            CgsNetwork::ServerInterfaceHttp::KI_SERVER_INTERFACE_HTTP_DOWNLOAD_TIMEOUT);

        meState = E_STATE_WAIT_DOWNLOAD_TOS;
    }

    // -----------------------------------------------------------------------------------
    // ReleaseNewsAndTOSDownload
    // Abort any download in flight and re-publish whichever texts are still held.
    // -----------------------------------------------------------------------------------
    void StateManager::ReleaseNewsAndTOSDownload()
    {
        if (meState == E_STATE_WAIT_DOWNLOAD_NEWS || meState == E_STATE_WAIT_DOWNLOAD_TOS)
        {
            mpNetworkManager->GetServerInterface()->GetHttpComponent()->StopHttpDownload();
            mpNetworkManager->GetServerInterface()->GetHttpComponent()->DestroyHttpsDownload();
            meState = E_STATE_COUNT;
        }

        CgsGui::GuiEventAddLocalisedTextPointer lTextEvent;

        if (mpTOS != 0)
        {
            lTextEvent.miMarker = 1;
            std::strncpy(lTextEvent.macId, "TOS_TEXT", CgsGui::GuiEventAddLocalisedTextPointer::KI_MAX_ADD_ID_STRING_LENGTH);
            lTextEvent.mpText = mpTOS;
            mpNetworkModule->AddOutputGuiEvent(lTextEvent);
        }

        if (mpNews != 0)
        {
            lTextEvent.miMarker = 1;
            std::strncpy(lTextEvent.macId, "NEWS_TEXT", CgsGui::GuiEventAddLocalisedTextPointer::KI_MAX_ADD_ID_STRING_LENGTH);
            lTextEvent.mpText = mpNews;
            mpNetworkModule->AddOutputGuiEvent(lTextEvent);
        }
    }

    // -----------------------------------------------------------------------------------
    // HaveAllSelectedACar
    // True once every player has either made a final car selection or is paused.
    // -----------------------------------------------------------------------------------
    bool StateManager::HaveAllSelectedACar()
    {
        // DWARF locals cpp:4076-4079 (no player-manager local: ARTIST re-reads
        // mpNetworkManager->GetPlayerManager() at each call, 0x82569DD8 / 0x82569E0C).
        CgsNetwork::NetworkPlayer* lpPlayer;
        PlayerMenuData*            lpMenuData;
        NetworkPlayerID            lPlayerID;
        GameParams                 lGameParams;
        lGameParams.Prepare();
        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

        lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            lpMenuData = static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
            CGS_ASSERT_AT(lpMenuData != 0,
                "lpMenuData",
                CGS_ARTIST_FILE, 4242 /* ARTIST 0x82569E04 */);

            lpPlayer = mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID);
            if (!lpMenuData->mbFinalCarSelection
                && (lpPlayer == 0 || !lpPlayer->HasConnectionFailed()))
            {
                return false;
            }
        }

        return true;
    }

    // -----------------------------------------------------------------------------------
    // StartLogIn
    // Kick the login manager off with the requested sign-in flavour.
    // -----------------------------------------------------------------------------------
    void StateManager::StartLogIn(LoginManagerBase::ESignInType leSignInType)
    {
        CGS_ASSERT_AT(!mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn()
                       || mpNetworkManager->GetLoginManager()->IsSigningIn()
                       || mpNetworkManager->GetServerInterface()->IsSuspended(),
                   "!mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn() || mpNetworkManager->GetLoginManager()->IsSigningIn() || mpNetworkManager->GetServerInterface()->IsSuspended()", CGS_ARTIST_FILE, 4673);

        CGS_ASSERT_STREAM_AT(meState == E_STATE_COUNT || meState == E_STATE_LOGIN,
            "meState=" << static_cast<s32>(meState), CGS_ARTIST_FILE, 4677);

        CGS_ASSERT_AT(( !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() )
                       || ( !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted() ),
                   "( !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() ) || ( !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted() )", CGS_ARTIST_FILE, 4680);

        {
            CgsDev::DebugInterface lDebugInterface;
            lDebugInterface.GetDebugManager().ActivateComponent(mpNetworkManager->GetVersionDisplay());

            mpNetworkManager->GetLoginManager()->Start(leSignInType);
            meState = E_STATE_LOGIN;
        }
    }

    // -----------------------------------------------------------------------------------
    // HandleConnectEvent
    // The GUI asked to go online. Already logged in (and not mid sign-in or suspended):
    // report the connection straight back and carry on with any pending invite or
    // instant free-burn. Otherwise start the log-in.
    // -----------------------------------------------------------------------------------
    void StateManager::HandleConnectEvent(const BrnGui::GuiEventNetworkConnect* lpConnectEvent)
    {
        // DWARF (BrnNetworkStateManager.cpp:742 dump) lists no local here: every use re-reads the
        // server interface through the network manager (ARTIST 0x82575ED4..0x82575F18).
        if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn()
            && !mpNetworkManager->GetLoginManager()->IsSigningIn()
            && !mpNetworkManager->GetServerInterface()->IsSuspended())
        {
            // ARTIST 0x82575F4C..0x82575F90: the progress line (strings 0x82085050 / 0x8208503C).
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "HandleConnectEvent() - Already connected. SignInType=" << lpConnectEvent->meSignInType
                << " Still Signing In=" << mpNetworkManager->GetLoginManager()->IsSigningIn() << "\n";

            CgsGui::GuiEventNetworkConnected lConnectedEvent;
            lConnectedEvent.maData[0] = mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsFirstLogin();
            lConnectedEvent.maData[1] = mpNetworkManager->GetServerInterface()->GetServerInfoComponent()->IsNewsUpdated();
            mpNetworkModule->AddOutputGuiEvent(lConnectedEvent);

            mpNetworkManager->GetNetworkInviteManager()->LogInComplete(true);
            mpNetworkManager->OnLogIn();

            if (mbDoInviteAfterCreate)
            {
                CreateInviteGame();
            }
            else if (mbInstantFreeburn)
            {
                DoInstantFreeburn();
            }
            return;
        }

        CGS_ASSERT_AT(lpConnectEvent != 0,
            "lpConnectEvent",
            CGS_ARTIST_FILE, 5785 /* ARTIST 0x82576034 */);

        // ARTIST 0x8257605C..0x825760F4 (string 0x82084FF8); the bool is streamed inline here.
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "HandleConnectEvent() - NOT connected. SignInType=" << lpConnectEvent->meSignInType
            << " Still Signing In=" << mpNetworkManager->GetLoginManager()->IsSigningIn() << "\n";

        StartLogIn(lpConnectEvent->meSignInType);
    }

    // -----------------------------------------------------------------------------------
    // CreateGameFinishedCallback
    // -----------------------------------------------------------------------------------
    void StateManager::CreateGameFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        GameParams lGameParams;

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0, "lpStateManager", CGS_ARTIST_FILE, 3172);

        lpStateManager->meState = E_STATE_COUNT;

        CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0, "lpStateManager->mpNetworkManager", CGS_ARTIST_FILE, 3177);
        CGS_ASSERT_AT(lpStateManager->mpNetworkManager->GetServerInterface() != 0,
                   "lpStateManager->mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 3178);

        // DWARF locals lpGames / lbInGame (BrnNetworkStateManager.cpp:3014 / :3015), non-const as in
        // QuickJoinFinishedCallback.
        CgsNetwork::ServerInterfaceGames* lpGames =
            lpStateManager->mpNetworkManager->GetServerInterface()->GetGameComponent();
        bool lbInGame = lbSuccess && lpGames->IsLocalPlayerInGame();

        if (lbInGame)
        {
            lpStateManager->mpNetworkManager->OnEnterGame();

            CgsGui::GuiEventNetworkInGame lInGameEvent;
            lInGameEvent.mbGameModified = false;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lInGameEvent);

            lGameParams.Prepare();
            lpStateManager->mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

            if (!GsmIO::IsOnlineFreeBurnLobby(static_cast<GsmIO::EGameModeType>(lGameParams.GameMode()))
                || lpStateManager->mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame() > 1
                || lpStateManager->mbCreatedFromMenus)
            {
                lpStateManager->StartFreeBurnLobbyGameMode(false, false, false, false);
            }

            lpStateManager->mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_GAME_CREATED, static_cast<const char*>(0));

            BrnNetworkManager* lpNetworkManager = lpStateManager->mpNetworkManager;
            lpNetworkManager->GetVersionDisplay()->SetGameServerGame(
                lpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameServerGame());
        }
        else
        {
            const s32 liErrorCode =
                lpStateManager->mpNetworkManager->GetServerInterface()->GetAndClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
            CgsGui::GuiEventNetworkInGameFailed lInGameFailedEvent;
            switch (liErrorCode)
            {
            case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_GAME_FULL:
                SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_FULL);
                break;
            case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED:
            case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_GAME_LOCKED:
                SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_STARTED);
                break;
            default:
                SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_COUNT);
                break;
            }

            if (lpStateManager->mbDoInviteAfterCreate)
            {
                lpStateManager->mbDoInviteAfterCreate = false;

                CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0, "lpStateManager->mpNetworkManager", CGS_ARTIST_FILE, 3252);
                CGS_ASSERT_AT(lpStateManager->mpNetworkManager->GetBuddyManager() != 0,
                              "lpStateManager->mpNetworkManager->GetBuddyManager()", CGS_ARTIST_FILE, 3253);
                lpStateManager->mpNetworkManager->GetBuddyManager()->CancelInvites();

                CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0, "lpStateManager->mpNetworkManager", CGS_ARTIST_FILE, 3257);
                CGS_ASSERT_AT(lpStateManager->mpNetworkManager->GetSuspensionManager() != 0,
                              "lpStateManager->mpNetworkManager->GetSuspensionManager()", CGS_ARTIST_FILE, 3258);
                if (lpStateManager->mpNetworkManager->GetSuspensionManager()->IsSuspending())
                {
                    lpStateManager->meState = E_STATE_WAIT_SUSPENSION_IDLE_TO_SUSPEND;
                }
                else
                {
                    lpStateManager->meState = E_STATE_WAIT_SUSPENSION;
                    // FLAG: the suspension type is folded away on the console (both types
                    // request the same server-interface suspend flags).
                    lpStateManager->mpNetworkManager->GetSuspensionManager()->Suspend(
                        SuspensionManager::E_SUSPENSION_TYPE_OFFLINE, SuspensionFinishedCallback, lpStateManager);
                }

                SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_CREATE_GAME_FOR_INVITE_FAILED);
            }

            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lInGameFailedEvent);

            lpStateManager->mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
            lpStateManager->mpNetworkManager->GetBuddyManager()->CancelInvites();

            // ARTIST 0x8256E518..0x8256E534: the network log channel (0x82F335C8), a virtual operator<<(const char*).
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "Invite sending might have failed as we failed to create a game\n";
        }

        lpStateManager->mbDoInviteAfterCreate = false;
    }

    // -----------------------------------------------------------------------------------
    // JoinGameFinishedCallback
    // -----------------------------------------------------------------------------------
    void StateManager::JoinGameFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0,
            "lpStateManager",
            CGS_ARTIST_FILE, 3305 /* ARTIST 0x8256E5A0 */);

        lpStateManager->meState = E_STATE_COUNT;

        CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0,
            "lpStateManager->mpNetworkManager",
            CGS_ARTIST_FILE, 3310 /* ARTIST 0x8256E5D0 */);
        CGS_ASSERT_AT(lpStateManager->mpNetworkManager->GetServerInterface() != 0,
            "lpStateManager->mpNetworkManager->GetServerInterface()",
            CGS_ARTIST_FILE, 3311 /* ARTIST 0x8256E5F8 */);

        // DWARF locals lpGames / lbInGame (BrnNetworkStateManager.cpp:3148 / :3149), as in QuickJoinFinishedCallback.
        CgsNetwork::ServerInterfaceGames* lpGames = lpStateManager->mpNetworkManager->GetServerInterface()->GetGameComponent();
        bool lbInGame = lbSuccess && lpGames->IsLocalPlayerInGame();

        lpStateManager->mpNetworkManager->GetNetworkInviteManager()->JoinGameComplete(lbInGame);

        if (lbInGame)
        {
            lpStateManager->mpNetworkManager->OnEnterGame();

            CgsGui::GuiEventNetworkInGame lInGameEvent;
            lInGameEvent.mbGameModified = false;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lInGameEvent);

            lpStateManager->StartFreeBurnLobbyGameMode(false, false, lpStateManager->mbForceStartFreeburnLobby, false);
            lpStateManager->mbForceStartFreeburnLobby = false;

            lpStateManager->mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_GAME_JOINED, static_cast<const char*>(0));

            BrnNetworkManager* lpNetworkManager = lpStateManager->mpNetworkManager;
            lpNetworkManager->GetVersionDisplay()->SetGameServerGame(
                lpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameServerGame());
            return;
        }

        const s32 liErrorCode =
            lpStateManager->mpNetworkManager->GetServerInterface()->GetAndClearLastError(CgsNetwork::E_COMPONENTS_GAMES);

        CgsGui::GuiEventNetworkInGameFailed lInGameFailedEvent;
        switch (liErrorCode)
        {
        case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_GAME_FULL:
            SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_FULL);
            break;
        case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED:
        case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_GAME_LOCKED:
            SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_STARTED);
            break;
        case CgsNetwork::E_SERVER_INTERFACE_GAMES_ERROR_UNKOWN_GAME:
            SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_UNKNOWN_GAME);
            break;
        default:
            SetPayloadWord(&lInGameFailedEvent, KI_IN_GAME_FAIL_REASON_COUNT);
            break;
        }
        lpStateManager->mpNetworkModule->AddOutputGuiEvent(lInGameFailedEvent);
    }

    // -----------------------------------------------------------------------------------
    // LeaveGameForOfflineGameFinishedCallback
    // Left the online game to go offline: clear the player images, drop the requested
    // camera feed, put the free-burn car back when leaving an online event, and suspend
    // the server interface. On failure tell the GUI and go idle.
    // -----------------------------------------------------------------------------------
    void StateManager::LeaveGameForOfflineGameFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0,
            "lpStateManager",
            CGS_ARTIST_FILE, 3401 /* ARTIST 0x8256E7A0 */);
        CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0,
            "lpStateManager->mpNetworkManager",
            CGS_ARTIST_FILE, 3402 /* ARTIST 0x8256E7C8 */);

        if (lbSuccess)
        {
            lpStateManager->mpNetworkManager->OnLeaveGame();

            BrnGui::GuiEventNetworkPlayerImage lNetworkPlayerImageEvent;
            lNetworkPlayerImageEvent.mpTexture      = 0;
            lNetworkPlayerImageEvent.miTextureIndex = -1;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lNetworkPlayerImageEvent);

            lpStateManager->mpNetworkManager->GetCamera()->RequestFeed(CgsNetwork::K_INVALID_PLAYER_ID);

            CGS_ASSERT_AT(lpStateManager->mpNetworkModule != 0,
                "lpStateManager->mpNetworkModule",
                CGS_ARTIST_FILE, 3418 /* ARTIST 0x8256E834 */);
            CGS_ASSERT_AT(lpStateManager->mpNetworkModule->GetGameStateToNetworkInterface() != 0,
                "lpStateManager->mpNetworkModule->GetGameStateToNetworkInterface()",
                CGS_ARTIST_FILE, 3419 /* ARTIST 0x8256E860 */);

            if (!GsmIO::IsOnlineFreeBurnLobby(lpStateManager->mpNetworkModule->GetGameStateToNetworkInterface()->GetCurrentGameMode()))
            {
                const GsmIO::EGameModeType leGameMode =
                    lpStateManager->mpNetworkModule->GetGameStateToNetworkInterface()->GetCurrentGameMode();
                if (GsmIO::IsOnlineEvent(leGameMode))
                {
                    GsmIO::ChangePlayerCarEvent lChangeCarEvent;
                    lChangeCarEvent.mCarModelId         = lpStateManager->mpNetworkManager->GetFreeBurnCarID();
                    lChangeCarEvent.mWheelModelId       = lpStateManager->mpNetworkManager->GetFreeBurnWheelID();
                    lChangeCarEvent.mbResetPlayerCamera = false;
                    lChangeCarEvent.mbKeepResetSection  = true;
                    lpStateManager->mpNetworkModule->GetGameEventQueue()->AddGameEvent(lChangeCarEvent);
                }
            }

            lpStateManager->mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_GAME_LEFT, static_cast<const char*>(0));
            lpStateManager->mpNetworkManager->GetVersionDisplay()->SetGameServerGame(false);
            lpStateManager->mpNetworkManager->GetStartTimeManager()->PrepareStartTime();

            lpStateManager->SuspendToLeaveGame(E_LEFT_GAME_REASON_LEFT, CgsNetwork::E_KICKREASON_COUNT);
        }
        else
        {
            lpStateManager->mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);

            BrnGui::GuiEventNetworkLeavingGameFailed lLeavingFailedEvent;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lLeavingFailedEvent);

            lpStateManager->meState = E_STATE_COUNT;
        }
    }

    // -----------------------------------------------------------------------------------
    // QuickJoinFinishedCallback
    // -----------------------------------------------------------------------------------
    void StateManager::QuickJoinFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        CGS_ASSERT_AT(lpStateManager != 0, "lpStateManager", CGS_ARTIST_FILE, 3475);

        lpStateManager->meState = E_STATE_COUNT;

        CGS_ASSERT_AT(lpStateManager->mpNetworkManager != 0, "lpStateManager->mpNetworkManager", CGS_ARTIST_FILE, 3480);
        CGS_ASSERT_AT(lpStateManager->mpNetworkManager->GetServerInterface() != 0,
                   "lpStateManager->mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 3481);

        // DWARF locals lpGames / lbInGame (BrnNetworkStateManager.cpp:3318 / :3319): the games component is
        // fetched before the success test (ARTIST 0x8256EA08..0x8256EA18 loads it ahead of the branch).
        CgsNetwork::ServerInterfaceGames* lpGames = lpStateManager->mpNetworkManager->GetServerInterface()->GetGameComponent();
        bool lbInGame = lbSuccess && lpGames->IsLocalPlayerInGame();

        if (lbInGame)
        {
            lpStateManager->mpNetworkManager->OnEnterGame();

            CgsGui::GuiEventNetworkInGame lInGameEvent;
            lInGameEvent.mbGameModified = false;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lInGameEvent);

            BrnNetworkManager* lpNetworkManager = lpStateManager->mpNetworkManager;
            CGS_ASSERT_AT(lpNetworkManager != 0, "lpNetworkManager", CGS_ARTIST_FILE, 3495);

            lpStateManager->StartFreeBurnLobbyGameMode(false, false, lpStateManager->mbForceStartFreeburnLobby, false);
            lpStateManager->mbForceStartFreeburnLobby = false;

            lpStateManager->mpNetworkManager->GetVersionDisplay()->SetGameServerGame(
                lpStateManager->mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameServerGame());
        }
        else
        {
            lpStateManager->mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);

            BrnGui::GuiEventNetworkCustomMatchResults lResultsEvent;
            lResultsEvent.miNumGames = 0;
            lpStateManager->mpNetworkModule->AddOutputGuiEvent(lResultsEvent);
        }

        if (lpStateManager->mbInstantFreeburn)
        {
            lpStateManager->mbInstantFreeburn = false;

            BrnNetworkModuleIO::NetworkOutInstantFreeburnComplete lCompleteEvent;
            lCompleteEvent.mbSuccess = lbInGame;
            lpStateManager->mpNetworkModule->GetNetworkEventQueue()->AddEvent(lCompleteEvent);

            if (!lbInGame)
            {
                lpStateManager->meState = E_STATE_WAIT_SUSPENSION;
                // FLAG: the suspension type is folded away on the console (both types
                // request the same server-interface suspend flags).
                lpStateManager->mpNetworkManager->GetSuspensionManager()->Suspend(
                    SuspensionManager::E_SUSPENSION_TYPE_OFFLINE, SuspensionFinishedCallback, lpStateManager);
            }
        }

        BrnNetworkModuleIO::NetworkOutInstantFreeburnEvent lInstantFreeburnEvent;
        lInstantFreeburnEvent.mbIsDoingInstantFreeburn = false;
        lpStateManager->mpNetworkModule->GetNetworkEventQueue()->AddEvent(lInstantFreeburnEvent);
    }

    // -----------------------------------------------------------------------------------
    // UpdateLaunching
    // Tick the launch manager. Once launched: stop the time sync, start the game, arm host
    // migration, start team selection, tell the GUI / game state / network side, cache the
    // player ids, drop the per-lobby cached data and fix each player's car choice. A failed
    // launch goes idle and reports the failure.
    // -----------------------------------------------------------------------------------
    void StateManager::UpdateLaunching()
    {
        switch (mpNetworkManager->GetLaunchManager()->Update())
        {
        case LaunchManager::E_STATUS_IDLE:
        case LaunchManager::E_STATUS_BUSY:
        case LaunchManager::E_STATUS_WAITING_FOR_LAUNCH:
        case LaunchManager::E_STATUS_LAUNCHING:
            break;

        case LaunchManager::E_STATUS_LAUNCHED:
        {
            GameParams              lGameParams;
            BrnNetworkModuleIO::NetworkOutLaunchedEvent lNetworkLaunchedEvent;
            GsmIO::OnlineCarSelectEvent lCarSelectEvent;
            NetworkPlayerID         lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;

            CGS_ASSERT_AT(mpNetworkManager != 0,
                "mpNetworkManager",
                CGS_ARTIST_FILE, 4887 /* ARTIST 0x8256A83C */);

            lGameParams.Prepare();
            mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

            mpNetworkManager->GetStartTimeManager()->StopSyncingTime();
            mpNetworkManager->OnGameStart();
            mpNetworkManager->GetStartTimeManager()->PrepareStartTime();

            mpNetworkManager->GetHostMigrationManager()->Enable(
                mpNetworkManager->GetPlayerManager()->GetHostPlayerID(),
                mpNetworkManager->GetTimerStatus(),
                mpNetworkManager->GetTimeManager()->GetU16FrameCount());

            CGS_ASSERT_AT(mpNetworkManager->GetTeamSelectionManager() != 0,
                "mpNetworkManager->GetTeamSelectionManager()",
                CGS_ARTIST_FILE, 4903 /* ARTIST 0x8256A8F4 */);
            meState = E_STATE_WAIT_TEAM_SELECTION;
            mpNetworkManager->GetTeamSelectionManager()->StartTeamSelection(
                lGameParams.GameMode(), TeamSelectionFinishedCallback, this);

            CgsGui::GuiEventNetworkLaunched lLaunchedEvent;
            SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_SUCCESS);
            mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);

            mpNetworkModule->GetGameEventQueue()->AddGameEvent(lCarSelectEvent);

            lNetworkLaunchedEvent.mbSuccessfulLaunch  = true;
            lNetworkLaunchedEvent.miVehicleClassLimit = lGameParams.VehicleLevelLimit();
            lNetworkLaunchedEvent.mbHostChoiceCarAndNotHost =
                lGameParams.VehicleChoice() == 1
                && !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost();
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkLaunchedEvent);

            mpNetworkManager->GetLaunchManager()->Stop();
            mpNetworkModule->CacheNetworkPlayerIDsAtGameStart();

            mMarkedManData.mbValid  = false;
            mNewCarData.mbValid     = false;
            mDistrictData.mbValid   = false;
            mCarColourData.mbValid  = false;
            mFeverData.mbValid      = false;
            mbSetNotPlaying         = false;

            while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
            {
                PlayerMenuData* lpMenuData =
                    static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
                CGS_ASSERT_AT((lpMenuData->mFreeBurnCarId != 0),
                    "(lpMenuData->mFreeBurnCarId != 0)",
                    CGS_ARTIST_FILE, 4934 /* ARTIST 0x8256AA40 */);

                if (lpMenuData->mCarId == 0)
                {
                    lpMenuData->mCarId   = lpMenuData->mFreeBurnCarId;
                    lpMenuData->mWheelId = lpMenuData->mFreeBurnWheelId;
                }
            }
            break;
        }

        case LaunchManager::E_STATUS_ERROR:
        {
            BrnNetworkModuleIO::NetworkOutLaunchedEvent lNetworkLaunchedEvent;

            meState = E_STATE_COUNT;

            CgsGui::GuiEventNetworkLaunched lLaunchedEvent;
            SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_FAILED);
            mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);

            // mbHostChoiceCarAndNotHost is not written on this path.
            lNetworkLaunchedEvent.mbSuccessfulLaunch  = false;
            lNetworkLaunchedEvent.miVehicleClassLimit = 9;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkLaunchedEvent);

            mpNetworkManager->GetLaunchManager()->Stop();
            mpNetworkModule->ClearCachedNetworkPlayerIDsAtGameEnd();
            mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
            break;
        }

        default:
            CGS_FAIL_AT(
                "Invalid launch state",
                CGS_ARTIST_FILE, 4981 /* ARTIST 0x8256AB38 */);
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // StartNewsDownload
    // Download the news from the server-configured URL. The built-in fallback is the same
    // literal the terms-of-service download uses.
    // -----------------------------------------------------------------------------------
    void StateManager::StartNewsDownload()
    {
        const char* lpcUrlToUse =
            "http://sdevbesl01.online.ea.com/easo/editorial/common/2006/tos/tos.jsp?style=accept&lang=%25s&platform=xbl2";

        // Same shape as StartTOSDownload (ARTIST 0x825496A8..0x825496F8).
        char lacNewsURL[256] = { 0 };

        mpNetworkManager->GetServerInterface()->GetServerInfoComponent()->GetNewsUrl(lacNewsURL, sizeof(lacNewsURL));
        if (lacNewsURL[0] != '\0')
        {
            lpcUrlToUse = lacNewsURL;
        }

        mpNetworkManager->GetServerInterface()->GetHttpComponent()->StartHttpsDownload(
            lpcUrlToUse,
            mpNetworkManager->GetServerInterface()->GetDownloadableConfigComponent()->NewsBufferSize(),
            CgsNetwork::ServerInterfaceHttp::KI_SERVER_INTERFACE_HTTP_DOWNLOAD_TIMEOUT);

        meState = E_STATE_WAIT_DOWNLOAD_NEWS;
    }

    // -----------------------------------------------------------------------------------
    // UpdateNewsAndTOSDownload
    // Start whichever download is queued once the HTTP component is idle, or collect the
    // one in flight: a finished download is copied into mpNews / mpTOS and handed to the
    // GUI as localised text; a failure is reported as the matching FAILED event.
    // -----------------------------------------------------------------------------------
    // DWARF (BrnNetworkStateManager.cpp:5050..:5053) declares lpacDownloadBuffer, lpcDatabaseID, lppBuffer and leEventType
    // at function scope, lAddTextPointer / lNewsAndTOSEvent in their blocks, and lists no failure flag: ARTIST
    // 0x8256AEA8 sets leEventType itself on both failure paths (0x8256B134, one shared block) and tests it against
    // COUNT only after a retrieval (0x8256B0DC). The failure type is an if/else of two constants at both sites, so the
    // strip failure and the error arm share one block (0x8256B134) that skips the COUNT test.
    void StateManager::UpdateNewsAndTOSDownload()
    {

        if (meState == E_STATE_WAIT_DOWNLOAD_NEWS_IDLE)
        {
            if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_HTTP) == BrnServerInterface::E_STATUS_IDLE)
            {
                StartNewsDownload();
            }
            return;
        }

        if (meState == E_STATE_WAIT_DOWNLOAD_TOS_IDLE)
        {
            if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_HTTP) == BrnServerInterface::E_STATUS_IDLE)
            {
                StartTOSDownload();
            }
            return;
        }

        typedef BrnGui::GuiEventNetworkNewsAndTOS NewsAndTOSEvent;
        char*                       lpacDownloadBuffer;
        const char*                 lpcDatabaseID;
        CgsUnicode::CgsUtf8**       lppBuffer;
        NewsAndTOSEvent::EEventType leEventType = NewsAndTOSEvent::E_EVENT_TYPE_COUNT;

        if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_HTTP) == BrnServerInterface::E_STATUS_IDLE)
        {
            lpacDownloadBuffer = reinterpret_cast<char*>(mpNetworkManager->GetServerInterface()->GetHttpComponent()->GetHttpsDownloadBuffer());
            if (meState == E_STATE_WAIT_DOWNLOAD_NEWS)
            {
                lpacDownloadBuffer = StripWebOfferControlCodes(lpacDownloadBuffer);
                if (lpacDownloadBuffer == 0)
                {
                    if (meState == E_STATE_WAIT_DOWNLOAD_NEWS)
                    {
                        leEventType = NewsAndTOSEvent::E_EVENT_TYPE_FAILED_NEWS;
                    }
                    else
                    {
                        leEventType = NewsAndTOSEvent::E_EVENT_TYPE_FAILED_TOS;
                    }
                }
            }

            if (leEventType == NewsAndTOSEvent::E_EVENT_TYPE_COUNT)
            {
                while (*lpacDownloadBuffer == '\n')
                {
                    ++lpacDownloadBuffer;
                }

                if (meState == E_STATE_WAIT_DOWNLOAD_NEWS)
                {
                    lppBuffer     = &mpNews;
                    lpcDatabaseID = "NEWS_TEXT";
                    leEventType   = NewsAndTOSEvent::E_EVENT_TYPE_RETRIEVED_NEWS;
                }
                else
                {
                    lppBuffer     = &mpTOS;
                    lpcDatabaseID = "TOS_TEXT";
                    leEventType   = NewsAndTOSEvent::E_EVENT_TYPE_RETRIEVED_TOS;
                }

                if (*lppBuffer != 0)
                {
                    CgsNetwork::ServerInterfaceDirtySock::MemFree(*lppBuffer, 0, 0);
                    *lppBuffer = 0;
                }
                *lppBuffer = static_cast<CgsUnicode::CgsUtf8*>(CgsNetwork::ServerInterfaceDirtySock::MemAlloc(
                    mpNetworkManager->GetServerInterface()->GetHttpComponent()->GetHttpDownloadSize(), 0, 0));
                CgsUnicode::Copy(*lppBuffer, reinterpret_cast<const CgsUnicode::CgsUtf8*>(lpacDownloadBuffer));

                CgsGui::GuiEventAddLocalisedTextPointer lAddTextPointer;
                lAddTextPointer.miMarker = 0;
                // CgsCore::StrnCpy (CgsStringUtils.h:55; ARTIST 0x8256B0B0 asserts at that line).
                CgsCore::StrnCpy(lAddTextPointer.macId, lpcDatabaseID, CgsGui::GuiEventAddLocalisedTextPointer::KI_MAX_ADD_ID_STRING_LENGTH);
                lAddTextPointer.mpText = *lppBuffer;
                mpNetworkModule->AddOutputGuiEvent(lAddTextPointer);
            }
        }
        else if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_HTTP) == BrnServerInterface::E_STATUS_ERROR)
        {
            mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_HTTP);
            if (meState == E_STATE_WAIT_DOWNLOAD_NEWS)
            {
                leEventType = NewsAndTOSEvent::E_EVENT_TYPE_FAILED_NEWS;
            }
            else
            {
                leEventType = NewsAndTOSEvent::E_EVENT_TYPE_FAILED_TOS;
            }
        }

        if (leEventType != NewsAndTOSEvent::E_EVENT_TYPE_COUNT)
        {
            mpNetworkManager->GetServerInterface()->GetHttpComponent()->DestroyHttpsDownload();

            NewsAndTOSEvent lNewsAndTOSEvent;
            lNewsAndTOSEvent.meEventType = leEventType;
            mpNetworkModule->AddOutputGuiEvent(lNewsAndTOSEvent);

            meState = E_STATE_COUNT;
        }
    }

    // -----------------------------------------------------------------------------------
    // OnFullConnection
    // Fully online: request the local player's stats, pass the downloaded mangle setting to
    // the connection API and drop any requested camera feed.
    // -----------------------------------------------------------------------------------
    void StateManager::OnFullConnection()
    {
        // The console's PlayerInfoData constructor runs Prepare itself; the tree's does not yet.
        PlayerInfoData lPlayerInfo;
        lPlayerInfo.Prepare();
        mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);
        CGS_ASSERT_AT(lPlayerInfo.GetID() > 0,
            "lPlayerInfo.GetID() > 0",
            CGS_ARTIST_FILE, 5045 /* ARTIST 0x82560E1C */);

        mpNetworkManager->GetStatsManager()->RequestPlayerStats(lPlayerInfo.GetName());

        // Two calls, one per value: ARTIST 0x82560E50..64 selects the mangle flag in r5 with
        // `li 0 / cmpwi / beq / li 1` ahead of one shared call (the tail-merged if/else), where
        // a `? 1 : 0` argument compiles branchless.
        if (mpNetworkManager->GetServerInterface()->GetDownloadableConfigComponent()->NumDemanglePlayers() == 0)
        {
            ConnApiControl(mpNetworkManager->GetServerInterface()->GetConnAPIRef(), KI_CONNAPI_CONTROL_MANGLE, 0, 0, 0);
        }
        else
        {
            ConnApiControl(mpNetworkManager->GetServerInterface()->GetConnAPIRef(), KI_CONNAPI_CONTROL_MANGLE, 1, 0, 0);
        }

        mpNetworkManager->GetCamera()->RequestFeed(CgsNetwork::K_INVALID_PLAYER_ID);
    }

    // -----------------------------------------------------------------------------------
    // StartFreeBurnLobbyGameMode
    // Post the start-network-game event for the free-burn lobby (every player's free-burn
    // car, colours, team, host slot and fever flag), then the round start unless this is a
    // refresh. A host that starts the lobby because a player joined, while not already in
    // the lobby, also tells the network side.
    // FLAG: when the local player id is invalid the console dumps the game component and
    // player manager state to the unhomed network debug stream just before the assert; the
    // dump is not reproduced.
    // -----------------------------------------------------------------------------------
    void StateManager::StartFreeBurnLobbyGameMode(bool lbStartingAfterJoin, bool lbStartingAfterOnlineEvent,
                                                  bool lbForceStartFreeburnLobby, bool lbRefreshOnly)
    {
        CGS_ASSERT_AT(!lbRefreshOnly || (lbStartingAfterJoin && lbStartingAfterOnlineEvent && lbForceStartFreeburnLobby)==false,
                   "!lbRefreshOnly || (lbStartingAfterJoin && lbStartingAfterOnlineEvent && lbForceStartFreeburnLobby)==false", CGS_ARTIST_FILE, 4523);

        // DWARF :4373..:4377 (lPlayerParams, lGameParams, lpMenuData, lEvent, liGridPosition), :4392 / :4393.
        PlayerParams                 lPlayerParams;
        GameParams                   lGameParams;
        PlayerMenuData*              lpMenuData;
        GsmIO::StartNetworkGameEvent lEvent;
        s32                          liGridPosition;

        lGameParams.Prepare();
        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

        lEvent.Clear();
        lEvent.muRandomSeedForGame        = 0;
        lEvent.meGameMode                 = GsmIO::E_MODE_ONLINE_FREE_BURN_LOBBY;
        lEvent.miNumRaceCars              = mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(
                                                CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS);
        lEvent.mbRefreshOnly              = lbRefreshOnly;
        lEvent.mbForceStartFreeburnLobby  = lbForceStartFreeburnLobby;
        lEvent.miNumRounds                = 1;
        lEvent.SetGameData(false, true, false, true, 0, 3, 0.0f);

        // ARTIST stores lPlayerID's -1 here (0x8256A0D0).
        NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        NetworkPlayerID lPlayerID      = CgsNetwork::K_INVALID_PLAYER_ID;
        mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID);
        if (lLocalPlayerID == CgsNetwork::K_INVALID_PLAYER_ID)
        {
            // ARTIST 0x8256A104..0x8256A3CC (DWARF :4400..:4421, lDEBUGPlayerID): without a local player
            // id the game component and player manager state go to the network log channel.
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "Trying to start a freeburn lobby when I don't have a player ID!\n";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "Game component Data.\nLocal player in game: "
                << mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                << "\nNum players in game: "
                << mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame() << "\n";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "Player Manager Data.\nTotal number of players: "
                << mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS)
                << "\n";
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Players in PlayerManager\n";

            NetworkPlayerID lDEBUGPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
            while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(&lDEBUGPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
            {
                lpMenuData = static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lDEBUGPlayerID));
                if (lpMenuData)
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "Player: \"" << lpMenuData->macName << "\" ID: " << lDEBUGPlayerID << "\n";
                }
                else
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "No menu data for ID: " << lDEBUGPlayerID << "\n";
                }
            }
        }
        lEvent.SetLocalNetworkPlayerID(lLocalPlayerID);

        liGridPosition = 0;
        while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
        {
            lPlayerParams.Prepare();
            mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(lPlayerID, &lPlayerParams);

            lpMenuData = static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
            CGS_ASSERT_AT((lpMenuData->mFreeBurnCarId != 0), "(lpMenuData->mFreeBurnCarId != 0)", CGS_ARTIST_FILE, 4593);

            lEvent.SetPlayerData(liGridPosition, lPlayerID,
                                 lpMenuData->mFreeBurnCarId, lpMenuData->mFreeBurnWheelId,
                                 lpMenuData->mu16FreeburnCarColourIndex, lpMenuData->mu16FreeburnPaintFinishIndex,
                                 lpMenuData->mfUnknown4C,
                                 lPlayerParams.GetPlayerTeam(),
                                 mpNetworkManager->GetPlayerManager()->GetHostPlayerID() == lPlayerID,
                                 lPlayerParams.HasFever());
            ++liGridPosition;
        }

        lEvent.mbIsStartingGameAfterPlayerJoin =
            mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
            && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost() && lbStartingAfterJoin;
        lEvent.mbIsStartingFreeburnLobbyAfterOnlineEvent = lbStartingAfterOnlineEvent;
        mpNetworkModule->GetGameEventQueue()->AddGameEvent(lEvent);

        if (!lbRefreshOnly)
        {
            GsmIO::StartNetworkRoundEvent lRoundEvent;
            lRoundEvent.miNumLandmarksInRound = 0;
            mpNetworkModule->GetGameEventQueue()->AddGameEvent(lRoundEvent);
        }

        CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 4623);
        CGS_ASSERT_AT(mpNetworkModule->GetGameStateToNetworkInterface() != 0,
                   "mpNetworkModule->GetGameStateToNetworkInterface()", CGS_ARTIST_FILE, 4624);

        if (lEvent.mbIsStartingGameAfterPlayerJoin
            && !GsmIO::IsOnlineFreeBurnLobby(mpNetworkModule->GetGameStateToNetworkInterface()->GetCurrentGameMode()))
        {
            BrnNetworkModuleIO::NetworkOutStartingGameDueToPlayerJoin lStartingGameDueToPlayerJoin;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lStartingGameDueToPlayerJoin);
        }
    }

    // -----------------------------------------------------------------------------------
    // OutputPlayerTexture
    // Push the pictures the GUI asked for (meOutputPlayerTexture) through the network
    // manager's texture slots: the requested camera picture or gamer picture, the round
    // winner's photo finish, the per-car takedown scalps, or a gamer picture for the
    // photo booth / licence. Every mode except the player image turns the game camera off
    // afterwards.
    // -----------------------------------------------------------------------------------
    void StateManager::OutputPlayerTexture()
    {
        typedef BrnGui::GuiEventNetworkOutputPlayerTexture OutputPlayerTextureEvent;

        if (meOutputPlayerTexture == OutputPlayerTextureEvent::E_OUTPUT_PLAYER_IMAGE)
        {
            // DWARF :3808..:3811.
            s32                               liPlayerIndex;
            PlayerParams                      lPlayerParams;
            CgsNetwork::ServerInterfaceGames* lpGamesComponent;
            const CgsNetwork::NetworkTexture* lpTextureToDisplay;

            // The console tests IsLocalPlayerInGame here (ARTIST 0x825695B8..0x825695C0) and enables the
            // camera either way.
            lpGamesComponent = mpNetworkManager->GetServerInterface()->GetGameComponent();
            if (lpGamesComponent->IsLocalPlayerInGame())
            {
                mpNetworkManager->GetCamera()->SetGameEnabled(true);
                lpTextureToDisplay = mpNetworkManager->GetCamera()->GetRequestedCameraPicture();
                if (lpTextureToDisplay == 0)
                {
                    lpTextureToDisplay = mpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(
                        mpNetworkManager->GetCamera()->GetRequestedPlayerID());
                }
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, 0);
            }
            else
            {
                mpNetworkManager->GetCamera()->SetGameEnabled(true);
                lpTextureToDisplay = mpNetworkManager->GetCamera()->GetRequestedCameraPicture();
                if (lpTextureToDisplay == 0)
                {
                    lpTextureToDisplay = mpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(
                        mpNetworkManager->GetCamera()->GetRequestedPlayerID());
                }
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, 0);
            }
            for (liPlayerIndex = 1; liPlayerIndex < 3; ++liPlayerIndex)
            {
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(0, liPlayerIndex);
            }
        }
        else if (meOutputPlayerTexture == OutputPlayerTextureEvent::E_OUTPUT_WINNER_IMAGE)
        {
            // DWARF :3853 / :3854.
            s32                               liDisplayedImageIndex;
            CgsNetwork::ServerInterfaceGames* lpGamesComponent;

            CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 4011);
            CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 4012);
            lpGamesComponent = mpNetworkManager->GetServerInterface()->GetGameComponent();
            CGS_ASSERT_AT(lpGamesComponent != 0, "lpGamesComponent", CGS_ARTIST_FILE, 4014);

            liDisplayedImageIndex = 0;
            if (lpGamesComponent->IsLocalPlayerInGame())
            {
                bool                              lbAlreadyShowingPhotoFinish = false;
                const CgsNetwork::NetworkTexture* lpTextureToDisplay          = 0;
                if (mNetworkPlayerIDToOutput != CgsNetwork::K_INVALID_PLAYER_ID)
                {
                    if (mpNetworkManager->GetPlayerManager()->GetPlayerByID(mNetworkPlayerIDToOutput) != 0
                        || mpNetworkManager->GetPlayerManager()->IsLocalPlayer(mNetworkPlayerIDToOutput))
                    {
                        lpTextureToDisplay = mpNetworkManager->GetNetworkImageManager()->GetPhotoFinishImageByRoundWinner(
                            mNetworkPlayerIDToOutput, &lbAlreadyShowingPhotoFinish);
                    }
                    if (lpTextureToDisplay == 0)
                    {
                        lpTextureToDisplay = mpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(mNetworkPlayerIDToOutput);
                    }
                }
                if (!lbAlreadyShowingPhotoFinish)
                {
                    mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, 0);
                }
                liDisplayedImageIndex = 1;
            }
            else
            {
                const CgsNetwork::NetworkTexture* lpTextureToDisplay =
                    mpNetworkManager->GetGamerPictureManager()->GetLocalPlayerGamerPictureTexture();
                if (lpTextureToDisplay != 0)
                {
                    mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, 0);
                    liDisplayedImageIndex = 1;
                }
            }

            for (; liDisplayedImageIndex < 3; ++liDisplayedImageIndex)
            {
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(0, liDisplayedImageIndex);
            }
        }
        else if (meOutputPlayerTexture == OutputPlayerTextureEvent::E_OUTPUT_SCALP_IMAGE)
        {
            // DWARF :3919..:3925.
            CgsContainers::BitArray<8u>       lRaceCarsWithScalps;
            NetworkPlayerID                   lVictimID;
            NetworkPlayerID                   lPlayerID;
            s32                               liPlayerIndex;
            EActiveRaceCarIndex               leActiveRaceCarIndex;
            CgsNetwork::ServerInterfaceGames* lpGamesComponent;
            const CgsNetwork::NetworkTexture* lpTextureToDisplay;

            // The console stores the zero three times (ARTIST 0x82569800..0x82569810); the PS3 build calls
            // Construct and Prepare and inlines UnSetAll (lines 3927..3929).
            lRaceCarsWithScalps.Construct();
            lRaceCarsWithScalps.Prepare();
            lRaceCarsWithScalps.UnSetAll();

            lpGamesComponent = mpNetworkManager->GetServerInterface()->GetGameComponent();
            CGS_ASSERT_AT(lpGamesComponent != 0, "lpGamesComponent", CGS_ARTIST_FILE, 4086);

            if (lpGamesComponent->IsLocalPlayerInGame())
            {
                lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
                {
                    if (lpGamesComponent->IsPlayerInGame(lPlayerID))
                    {
                        lpTextureToDisplay = 0;
                        lVictimID = mpNetworkManager->GetNetworkImageManager()->GetMugshotVictimID(lPlayerID);
                        if (lVictimID != CgsNetwork::K_INVALID_PLAYER_ID)
                        {
                            lpTextureToDisplay = mpNetworkManager->GetNetworkImageManager()->GetMugshotImageByAggressor(lPlayerID);
                            if (lpTextureToDisplay == 0)
                            {
                                lpTextureToDisplay = mpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(lVictimID);
                            }
                        }

                        leActiveRaceCarIndex = mpNetworkModule->GetActiveRaceCarIndex(lPlayerID);
                        if (leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                        {
                            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 4121);
                            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 4122);
                            lRaceCarsWithScalps.SetBit(static_cast<u32>(leActiveRaceCarIndex));
                            mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, leActiveRaceCarIndex);
                        }
                    }
                }
            }

            for (liPlayerIndex = 0; liPlayerIndex < 8; ++liPlayerIndex)
            {
                if (!lRaceCarsWithScalps.IsBitSet(static_cast<u32>(liPlayerIndex)))
                {
                    mpNetworkManager->PackTextureAndSendDisplayEventToGui(0, liPlayerIndex);
                }
            }
        }
        else if (meOutputPlayerTexture == OutputPlayerTextureEvent::E_OUTPUT_GAMERPIC)
        {
            // DWARF :3994 / :3995.
            s32                               liPlayerIndex;
            const CgsNetwork::NetworkTexture* lpTextureToDisplay;

            lpTextureToDisplay = mpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(
                mpNetworkManager->GetCamera()->GetRequestedPlayerID());
            if (lpTextureToDisplay != 0)
            {
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, 0);
            }
            else
            {
                CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 4163);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue() != 0, "mpNetworkModule->GetNetworkEventQueue()", CGS_ARTIST_FILE, 4164);
                BrnNetworkModuleIO::NetworkOutNoPhotoBoothGamerPic lNoPhotoBoothGamerPicEvent;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNoPhotoBoothGamerPicEvent);
            }
            for (liPlayerIndex = 1; liPlayerIndex < 3; ++liPlayerIndex)
            {
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(0, liPlayerIndex);
            }
        }
        else if (meOutputPlayerTexture == OutputPlayerTextureEvent::E_OUTPUT_GAMERPIC_LICENCE)
        {
            // DWARF :4030 / :4031.
            s32                               liPlayerIndex;
            const CgsNetwork::NetworkTexture* lpTextureToDisplay;

            for (liPlayerIndex = 0; liPlayerIndex < 3; ++liPlayerIndex)
            {
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(0, liPlayerIndex);
            }

            lpTextureToDisplay = mpNetworkManager->GetGamerPictureManager()->GetGamerPictureTexture(
                mpNetworkManager->GetCamera()->GetRequestedPlayerID());
            if (lpTextureToDisplay != 0)
            {
                mpNetworkManager->PackTextureAndSendDisplayEventToGui(lpTextureToDisplay, 1);
            }
            else
            {
                CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 4206);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue() != 0, "mpNetworkModule->GetNetworkEventQueue()", CGS_ARTIST_FILE, 4207);
                BrnNetworkModuleIO::NetworkOutNoPhotoBoothGamerPic lNoPhotoBoothGamerPicEvent;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNoPhotoBoothGamerPicEvent);
            }
        }

        if (meOutputPlayerTexture != OutputPlayerTextureEvent::E_OUTPUT_PLAYER_IMAGE)
        {
            mpNetworkManager->GetCamera()->SetGameEnabled(false);
        }
    }

    // -----------------------------------------------------------------------------------
    // UpdateLogin
    // Tick the login manager. When it finishes, go idle and tell the invite manager.
    // Signed in: prepare VoIP (the game sends the headset status), tell the GUI and the
    // network side, apply the account's telemetry choice, register the local gamer picture,
    // check the downloaded fever list, then carry on with the stats request, the pending
    // invite game or the instant free-burn, and suspend again when the sign-in asked for it.
    // Not signed in: report the disconnection (a silent sign-in stays quiet), cancel the
    // pending invites and tell the network side instant free-burn is off. Memory checks
    // bracket every step.
    // -----------------------------------------------------------------------------------
    void StateManager::UpdateLogin(const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput)
    {
        u32 luAvailableMemory = BrnResource::GetAvailableMemory();
        bool lbAgreeToShareInfoEA;
        bool lbAgreeToShareInfoPartners;
        bool lbTelemetryEnable;
        bool lbLoggedIn;
        LoginManagerBase::ESignInType leSignInType;
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4705);

        if (mpNetworkManager->GetLoginManager()->Update(lpInput))
        {
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4716);

            lbLoggedIn = mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn();
            leSignInType = mpNetworkManager->GetLoginManager()->GetCompletedSignInType();

            meState = E_STATE_COUNT;
            mpNetworkManager->GetNetworkInviteManager()->LogInComplete(lbLoggedIn);

            if (lbLoggedIn)
            {
                // ARTIST 0x82575538..0x82575558: the sign-in type goes to the network log channel first.
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "Finished Signing In. SignInType=" << static_cast<s32>(leSignInType) << "\n";
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4729);

                CGS_ASSERT_AT(mpNetworkManager->GetVoIPManager()->Prepare(mpNetworkManager->GetPlayerManager(), mpNetworkManager->GetTimeManager(), mpNetworkManager->GetServerInterface(), mpNetworkManager->GetBuddyManager(), true ),
                           "mpNetworkManager->GetVoIPManager()->Prepare(mpNetworkManager->GetPlayerManager(), mpNetworkManager->GetTimeManager(), mpNetworkManager->GetServerInterface(), mpNetworkManager->GetBuddyManager(), true )", CGS_ARTIST_FILE, 4732);
                mpNetworkManager->GetVoIPManager()->SetGameSendingHeadsetStatus(true);
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4734);

                CgsGui::GuiEventNetworkConnected lConnectedEvent;
                lConnectedEvent.maData[0] = mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsFirstLogin();
                lConnectedEvent.maData[1] = mpNetworkManager->GetServerInterface()->GetServerInfoComponent()->IsNewsUpdated();
                mpNetworkModule->AddOutputGuiEvent(lConnectedEvent);
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4740);

                // The console's PlayerInfoData constructor runs Prepare itself; the tree's does not yet.
                PlayerInfoData lPlayerInfo;
                lPlayerInfo.Prepare();
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4747);

                CGS_ASSERT_AT(lPlayerInfo.Prepare(), "lPlayerInfo.Prepare()", CGS_ARTIST_FILE, 4749);
                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4751);

                BrnNetworkModuleIO::NetworkOutLocalPlayerConnected lLocalPlayerConnectedEvent;
                lLocalPlayerConnectedEvent.mPlayerID = lPlayerInfo.GetID();
                CGS_ASSERT_AT(lPlayerInfo.GetID() != CgsNetwork::K_INVALID_PLAYER_ID,
                           "lPlayerInfo.GetID() != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 4754);
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lLocalPlayerConnectedEvent);
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4756);

                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetAccountSettings(
                    &lbAgreeToShareInfoEA, &lbAgreeToShareInfoPartners, &lbTelemetryEnable);
                mpNetworkManager->GetServerInterface()->GetTelemetryComponent()->EnableTemetry(lbTelemetryEnable);

                lPlayerInfo.Prepare();
                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);
                CGS_ASSERT_AT(lPlayerInfo.GetID() > 0, "lPlayerInfo.GetID() > 0", CGS_ARTIST_FILE, 4767);
                mpNetworkManager->GetGamerPictureManager()->AddPlayer(lPlayerInfo.GetID());

                if (mpNetworkManager->GetServerInterface()->GetDownloadableConfigComponent()->IsGamertagInFeverList(lPlayerInfo.GetName()))
                {
                    BrnNetworkModuleIO::NetworkOutCaughtFever lCaughtFeverEvent;
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lCaughtFeverEvent);
                    mpNetworkManager->SetIsDeveloper(true);
                }

                mpNetworkManager->OnLogIn();

                switch (leSignInType)
                {
                case LoginManagerBase::E_SIGN_IN_TYPE_FREE_BURN_LOBBY:
                    if (mbDoInviteAfterCreate)
                    {
                        CreateInviteGame();
                        OnFullConnection();
                        break;
                    }
                    // fall through

                default:
                    if (mbInstantFreeburn)
                    {
                        DoInstantFreeburn();
                    }
                    OnFullConnection();
                    break;

                case LoginManagerBase::E_SIGN_IN_TYPE_SILENT:
                    mpNetworkManager->GetStatsManager()->RequestPlayerStats(lPlayerInfo.GetName());
                    break;
                }
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4804);

                if (mbSuspendAfterSignIn)
                {
                    // FLAG: the suspension type is folded away on the console (both types
                    // request the same server-interface suspend flags).
                    mpNetworkManager->GetSuspensionManager()->Suspend(SuspensionManager::E_SUSPENSION_TYPE_OFFLINE,
                                                                      SuspensionFinishedCallback, this);
                    mbSuspendAfterSignIn = false;
                    meState              = E_STATE_WAIT_SUSPENSION;
                }
            }
            else if (leSignInType != LoginManagerBase::E_SIGN_IN_TYPE_SILENT)
            {
                CgsGui::GuiEventNetworkDisconnected lDisconnectedEvent;
                lDisconnectedEvent.macReason[0] = '\0';
                lDisconnectedEvent.meLastError  = mpNetworkManager->GetServerInterface()->GetLastError(CgsNetwork::E_COMPONENTS_CONNECTION);
                if (lDisconnectedEvent.meLastError == CgsNetwork::E_SERVER_INTERFACE_ERROR_NONE
                    && XUserGetSigninState(static_cast<u32>(mpNetworkManager->GetActiveControllerPort())) != eXUserSigninState_SignedInToLive)   // XDK enum: signed compare
                {
                    lDisconnectedEvent.meLastError = CgsNetwork::E_SERVER_INTERFACE_CONNECTION_NOT_SIGNED_IN;
                }
                mpNetworkModule->AddOutputGuiEvent(lDisconnectedEvent);

                mpNetworkManager->GetBuddyManager()->CancelInvites();
                BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4843);
            }

            mbSuspendAfterSignIn = false;
            BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4847);

            if (!lbLoggedIn)
            {
                BrnNetworkModuleIO::NetworkOutInstantFreeburnEvent lInstantFreeburnEvent;
                lInstantFreeburnEvent.mbIsDoingInstantFreeburn = false;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lInstantFreeburnEvent);
            }
        }

        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 4859);
    }
} // namespace BrnNetwork

// FOLDED FROM BrnNetworkStateManager_wN1_03.cpp
// ===================================================================================
// BrnNetwork::StateManager -- part 3: the network-event and game-action processors.
//   b5-decomp/src/GameSource/Network/Managers/BrnNetworkStateManager_wN1_03.cpp
//
// Both are called by UpdateEvents once per frame:
//   ProcessNetworkEvents     drains the network-IN event queue (the requests the game and
//                            the GUI post to the network module: invites, account settings,
//                            showtime / skillz / freeburn-challenge broadcasts, camera and
//                            gamer-card requests, ...) and routes each one to the manager
//                            that owns it.
//   ProcessGameStateActions  drains the game-action queue the game state hands the network
//                            (mode start / stop, results, car choices, invites) and moves the
//                            session state machine accordingly.
// Every event type the switch does not name is ignored by ProcessNetworkEvents; an action
// type ProcessGameStateActions does not name fires the "Unknown GameAction" assert.
// ===================================================================================

#include "GameSource/Network/Managers/BrnNetworkStateManager.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                          // CGS_ASSERT, BeginAssert / FireAssert / EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"                                // CgsDev::StrStream (streamed assert messages)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                            // GetFirstEvent / GetNextEvent / AddEvent
#include "GameShared/GameClasses/System/Timer/CgsTime.h"                                    // CgsSystem::Time(f32)
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                        // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/StartTime/CgsStartTimeManager.h"                   // CgsNetwork::StartTimeManager
#include "GameShared/GameClasses/Network/VoIP/DirtySock/CgsVoIPManagerDirtySock.h"          // CgsNetwork::VoIPManager
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"             // EComponents / EStatus
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"      // ServerInterfaceGames
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // ServerInterfaceConnection
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h" // ServerInterfacePlayerInfo
#include "GameSource/GameState/BrnGameActions.h"                                            // the game-action records
#include "GameSource/GameState/BrnGameStateSharedIO.h"                                      // EGameModeType, EPlayerTeam
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"                   // GameModeParams::GetGameModeType
#include "GameSource/Network/BrnNetworkModule.h"                                            // BrnNetworkModule, BrnNetworkManager
#include "GameSource/Network/BrnNetworkModuleIO.h"                                          // NetworkEventQueue
#include "GameSource/Network/BrnNetworkInEventTypeDefs.h"                                   // network IN records
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                  // network OUT records
#include "GameSource/Network/BrnNetworkPlayer.h"                                            // BrnNetworkPlayer
#include "GameSource/Network/BrnNetworkPlayerMenuData.h"                                    // BrnNetwork::PlayerMenuData
#include "GameSource/Network/BrnNetworkGameParams.h"                                        // GameParams
#include "GameSource/Network/BrnServerInterface.h"                                          // BrnServerInterface
#include "GameSource/Network/BrnServerInterfaceBase.h"                                      // GetDownloadableConfigComponent
#include "GameSource/Network/Components/BrnServerInterfaceDownloadableConfig.h"             // the sync-time settings
#include "GameSource/Network/Parameters/BrnNetworkPlayerParams.h"                           // PlayerParamsBase
#include "GameSource/Network/Messages/BrnCollectableMessage.h"                              // CollectableMessage::ECollectableType
#include "GameSource/Network/Managers/BrnNetworkLoginManagerBase.h"                         // LoginManagerBase::CancelLogin
#include "GameSource/Network/Managers/BrnNetworkMatchMakingManager.h"                       // MatchMakingManager
#include "GameSource/Network/Managers/BrnNetworkPostRoundManager.h"                         // PostRoundManager
#include "GameSource/Network/Managers/BrnNetworkStandingsManager.h"                         // StandingsManager
#include "GameSource/Network/Managers/BrnNetworkTrafficManager.h"                           // TrafficManager
#include "GameSource/Network/Managers/BrnNetworkPlayerStatsManager.h"                       // NetworkPlayerStatsManager
#include "GameSource/Network/Managers/BrnNetworkScoreboardManager.h"                        // ScoreboardManager
#include "GameSource/Network/Managers/BrnNetworkLiveRevengeManager.h"                       // LiveRevengeManager
#include "GameSource/Network/Managers/BrnNetworkImageManager.h"                             // NetworkImageManager
#include "GameSource/Network/Managers/BrnNetworkInviteManager.h"                            // NetworkInviteManager

namespace BrnNetwork
{
    typedef CgsNetwork::ServerInterfaceDirtySock NativeServerInterface;
    namespace GsmIO = BrnGameState::GameStateModuleIO;

    // ---------------------------------------------------------------------------------
    // ProcessNetworkEvents
    //
    // Walk the frame's network-IN queue. Every handled event type has its own case (the
    // console jump table gives each one a distinct target); the rest are ignored.
    // ---------------------------------------------------------------------------------
    void StateManager::ProcessNetworkEvents(const BrnNetworkModuleIO::NetworkEventQueue* lpNetworkEventQueue)
    {
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpNetworkEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != 0)
        {
            switch (liEventType)
            {
            case BrnNetworkModuleIO::NetworkInCancelLogin::KI_EVENT_TYPE:
                CGS_ASSERT_AT(meState == E_STATE_LOGIN, "meState == E_STATE_LOGIN", CGS_ARTIST_FILE, 2193);
                mpNetworkManager->GetLoginManager()->CancelLogin();
                break;

            case BrnNetworkModuleIO::NetworkInChangeDistrictEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInChangeDistrictEvent* lpChangeDistrictEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInChangeDistrictEvent*>(lpEvent);
                CGS_ASSERT_AT(lpChangeDistrictEvent != 0, "lpChangeDistrictEvent", CGS_ARTIST_FILE, 2235);

                mpNetworkManager->SetCurrentDistrict(lpChangeDistrictEvent->mNewWorldRegion.GetDistrict());

                // Waiting in a lobby: push the new district with the next player parameters.
                if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() &&
                    !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
                {
                    mDistrictData.mbValid    = true;
                    mDistrictData.meDistrict = lpChangeDistrictEvent->mNewWorldRegion.GetDistrict();
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInSendInvite::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInSendInvite* lpBuddyEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInSendInvite*>(lpEvent);

                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2252);
                CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 2253);
                CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetGameComponent() != 0,
                           "mpNetworkManager->GetServerInterface()->GetGameComponent()", CGS_ARTIST_FILE, 2254);

                if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame())
                {
                    // Already in a game: invite straight away, never into a ranked game.
                    GameParams lGameParams;
                    lGameParams.Prepare();
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);
                    CGS_ASSERT_AT(!lGameParams.IsRankedGame(), "!lGameParams.IsRankedGame()", CGS_ARTIST_FILE, 2265);
                    if (!lGameParams.IsRankedGame())
                    {
                        mpNetworkManager->GetBuddyManager()->SendInvite(&lpBuddyEvent->mBuddyToSendTo);
                    }
                }
                else
                {
                    // Not online yet: sign in first, then create a game and invite from it.
                    BrnNetworkModuleIO::NetworkOutShowSignInGui lShowSignInGui;
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lShowSignInGui);

                    if (lpBuddyEvent->mBuddyToSendTo.macName[0] != 0)
                    {
                        mpNetworkManager->GetBuddyManager()->SendInvite(&lpBuddyEvent->mBuddyToSendTo);
                        mbDoInviteAfterCreate = true;
                        mbInstantFreeburn     = false;
                        mbSuspendAfterSignIn  = false;
                    }
                    else
                    {
                        mbSuspendAfterSignIn  = true;
                        mbInstantFreeburn     = false;
                        mbDoInviteAfterCreate = false;
                    }
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInRevokeInvite::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInRevokeInvite* lpRevokeInviteEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInRevokeInvite*>(lpEvent);
                CGS_ASSERT_AT(lpRevokeInviteEvent != 0, "lpRevokeInviteEvent", CGS_ARTIST_FILE, 2302);

                if (!lpRevokeInviteEvent->mbHasOnlineGameBeenStarted)
                {
                    CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2308);
                    CGS_ASSERT_AT(mpNetworkManager->GetBuddyManager() != 0, "mpNetworkManager->GetBuddyManager()", CGS_ARTIST_FILE, 2309);

                    // The last open invite went away before the game started: leave the
                    // unlocked game we created for it.
                    if (!mpNetworkManager->GetBuddyManager()->AreAnyInvitesOpen())
                    {
                        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 2312);
                        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetGameComponent() != 0,
                                   "mpNetworkManager->GetServerInterface()->GetGameComponent()", CGS_ARTIST_FILE, 2313);

                        if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                                CgsNetwork::E_COMPONENTS_GAMES) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE &&
                            mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() &&
                            !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameLocked())
                        {
                            mpNetworkManager->GetMatchMakingManager()->StartProcess(
                                MatchMakingManager::E_PROCESS_LEAVE_GAME, LeaveGameForOfflineGameFinishedCallback, this);
                            meState = E_STATE_WAIT_MATCHMAKING;
                        }
                    }
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInInstantFreeburn::KI_EVENT_TYPE:
            {
                // Instant freeburn from the menus: sign in, then go straight to a freeburn.
                CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 2332);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue() != 0, "mpNetworkModule->GetNetworkEventQueue()", CGS_ARTIST_FILE, 2333);

                BrnNetworkModuleIO::NetworkOutShowSignInGui lShowSignInGui;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lShowSignInGui);

                BrnNetworkModuleIO::NetworkOutInstantFreeburnEvent lInstantFreeburnEvent;
                lInstantFreeburnEvent.mbIsDoingInstantFreeburn = true;
                mbInstantFreeburn     = true;
                mbSuspendAfterSignIn  = false;
                mbDoInviteAfterCreate = false;
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lInstantFreeburnEvent);
                break;
            }

            case BrnNetworkModuleIO::NetworkInSettingsUpdateEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInSettingsUpdateEvent* lpSettingsUpdateEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInSettingsUpdateEvent*>(lpEvent);
                mpNetworkManager->GetCamera()->SetUserSetting(lpSettingsUpdateEvent->meCameraFeedSetting);
                break;
            }

            case BrnNetworkModuleIO::NetworkInPaybackIntialised::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInPaybackIntialised* lpPaybackEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInPaybackIntialised*>(lpEvent);
                CGS_ASSERT_AT(lpPaybackEvent != 0, "lpPaybackEvent", CGS_ARTIST_FILE, 2360);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2362);
                CGS_ASSERT_AT(mpNetworkManager->GetLiveRevengeManager() != 0, "mpNetworkManager->GetLiveRevengeManager()", CGS_ARTIST_FILE, 2363);
                mpNetworkManager->GetLiveRevengeManager()->HandlePaybackInitialisedEvent(lpPaybackEvent);
                break;
            }

            case BrnNetworkModuleIO::NetworkInPaybackSucceeded::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInPaybackSucceeded* lpPaybackEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInPaybackSucceeded*>(lpEvent);
                CGS_ASSERT_AT(lpPaybackEvent != 0, "lpPaybackEvent", CGS_ARTIST_FILE, 2372);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2374);
                CGS_ASSERT_AT(mpNetworkManager->GetLiveRevengeManager() != 0, "mpNetworkManager->GetLiveRevengeManager()", CGS_ARTIST_FILE, 2375);
                mpNetworkManager->GetLiveRevengeManager()->HandlePaybackSucceededEvent(lpPaybackEvent);
                break;
            }

            case BrnNetworkModuleIO::NetworkInLiveRevengeProfileLoaded::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInLiveRevengeProfileLoaded* lpLoadedEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInLiveRevengeProfileLoaded*>(lpEvent);
                CGS_ASSERT_AT(lpLoadedEvent != 0, "lpLoadedEvent", CGS_ARTIST_FILE, 2384);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2386);
                CGS_ASSERT_AT(mpNetworkManager->GetLiveRevengeManager() != 0, "mpNetworkManager->GetLiveRevengeManager()", CGS_ARTIST_FILE, 2387);
                mpNetworkManager->GetLiveRevengeManager()->HandleLiveRevengeProfileLoadedEvent(lpLoadedEvent->mpLiveRevengeProfile);
                break;
            }

            case BrnNetworkModuleIO::NetworkInLoadingScreenShown::KI_EVENT_TYPE:
                // The loading screen is up: the mode can start now.
                if (meState == E_STATE_WAIT_FOR_LOADING_SCREEN)
                {
                    StartGameMode();
                    meState = E_STATE_WAIT_GAME_MODE_START;
                }
                break;

            case BrnNetworkModuleIO::NetworkInSwitchBurningHomeRunRunner::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInSwitchBurningHomeRunRunner* lpSwitchRunnerEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInSwitchBurningHomeRunRunner*>(lpEvent);
                CGS_ASSERT_AT(lpSwitchRunnerEvent != 0, "lpSwitchRunnerEvent", CGS_ARTIST_FILE, 2407);
                CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 2409);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager() != 0, "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 2410);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetPlayerManager() != 0,
                           "mpNetworkModule->GetNetworkManager()->GetPlayerManager()", CGS_ARTIST_FILE, 2411);

                // Only the host picks the runner: tell every player, then the local game.
                if (mpNetworkModule->GetNetworkManager()->GetPlayerManager()->AmIHost())
                {
                    NetworkPlayerID lPlayerID = -1;
                    while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                               &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                    {
                        BrnNetworkPlayer* lpNetPlayer =
                            static_cast<BrnNetworkPlayer*>(mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID));
                        if (lpNetPlayer != 0)
                        {
                            lpNetPlayer->SendSwitchBurningHomeRunRunnerMessage(lpSwitchRunnerEvent->mNewRunnerID);
                        }
                    }

                    BrnNetworkModuleIO::NetworkOutSwitchBurningHomeRunRunner lSwitchRunnerEvent;
                    lSwitchRunnerEvent.mNewRunnerID = lpSwitchRunnerEvent->mNewRunnerID;
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lSwitchRunnerEvent);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInBurnoutSkillzEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInBurnoutSkillzEvent* lpBurnoutSkillzEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInBurnoutSkillzEvent*>(lpEvent);
                CGS_ASSERT_AT(lpBurnoutSkillzEvent != 0, "lpBurnoutSkillzEvent", CGS_ARTIST_FILE, 2442);
                CGS_ASSERT_AT(lpBurnoutSkillzEvent->mPlayerID != -1,
                           "lpBurnoutSkillzEvent->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 2445);

                switch (lpBurnoutSkillzEvent->meEventType)
                {
                case BrnNetworkModuleIO::NetworkInBurnoutSkillzEvent::E_EVENT_TYPE_SEND_TO_ALL_PLAYERS:
                {
                    // The local player's skillz changed: send them to every remote player.
                    NetworkPlayerID lNetworkPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                    if (mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lNetworkPlayerID)
                        && lpBurnoutSkillzEvent->mPlayerID == lNetworkPlayerID)
                    {
                        lNetworkPlayerID = -1;
                        while (mpNetworkManager->GetPlayerManager()->GetNextRemotePlayerID(&lNetworkPlayerID))
                        {
                            BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                                mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                            CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2471);
                            lpNetworkPlayer->SendNewBurnoutSkillzData(&lpBurnoutSkillzEvent->mNewSkillzData, false);
                        }
                    }
                    break;
                }

                case BrnNetworkModuleIO::NetworkInBurnoutSkillzEvent::E_EVENT_TYPE_SEND_TO_A_SPECIFIC_PLAYER:
                {
                    BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lpBurnoutSkillzEvent->mPlayerID));
                    if (lpNetworkPlayer != 0)
                    {
                        lpNetworkPlayer->SendNewBurnoutSkillzData(&lpBurnoutSkillzEvent->mNewSkillzData, true);
                    }
                    break;
                }

                default:
                {
                    CGS_FAIL_STREAM_AT("Unhandled burnout skillz network event type: "
                                       << static_cast<s32>(lpBurnoutSkillzEvent->meEventType),
                                       CGS_ARTIST_FILE, 2498);
                    break;
                }
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInShowtimeUpdateEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInShowtimeUpdateEvent* lpShowtimeUpdateEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInShowtimeUpdateEvent*>(lpEvent);
                CGS_ASSERT_AT(lpShowtimeUpdateEvent != 0, "lpShowtimeUpdateEvent", CGS_ARTIST_FILE, 2511);

                if (lpShowtimeUpdateEvent->mPlayerID != -1)
                {
                    // The local score goes out round-robin, one remote player per turn.
                    NetworkPlayerID lNetworkPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                    if (mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lNetworkPlayerID)
                        && lpShowtimeUpdateEvent->mPlayerID == lNetworkPlayerID)
                    {
                        lNetworkPlayerID = -1;
                        while (mpNetworkManager->GetPlayerManager()->GetNextRemotePlayerID(&lNetworkPlayerID))
                        {
                            if (mpNetworkManager->GetPlayerManager()->IsPlayerTurnToSendRoundRobinMessage(
                                    lNetworkPlayerID, true, 0))
                            {
                                BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                                    mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                                CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2531);
                                lpNetworkPlayer->SendShowtimeUpdateData(lpShowtimeUpdateEvent->miShowtimeScore);
                            }
                        }
                    }
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInShowtimeSwitchEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInShowtimeSwitchEvent* lpShowtimeModeSwitchEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInShowtimeSwitchEvent*>(lpEvent);
                CGS_ASSERT_AT(lpShowtimeModeSwitchEvent != 0, "lpShowtimeModeSwitchEvent", CGS_ARTIST_FILE, 2550);

                if (lpShowtimeModeSwitchEvent->mPlayerID != -1)
                {
                    NetworkPlayerID lNetworkPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                    if (mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lNetworkPlayerID)
                        && lpShowtimeModeSwitchEvent->mPlayerID == lNetworkPlayerID)
                    {
                        lNetworkPlayerID = -1;
                        while (mpNetworkManager->GetPlayerManager()->GetNextRemotePlayerID(&lNetworkPlayerID))
                        {
                            BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                                mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                            CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2570);
                            lpNetworkPlayer->SendShowtimeModeSwitchMessage(lpShowtimeModeSwitchEvent->miFinalShowtimeScore,
                                                                           lpShowtimeModeSwitchEvent->mbEnteringShowtime);
                        }
                    }

                    // Leaving showtime in an online game: the host restarts the network traffic.
                    if (!lpShowtimeModeSwitchEvent->mbEnteringShowtime &&
                        mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() &&
                        mpNetworkModule->GetNetworkManager()->GetPlayerManager()->AmIHost())
                    {
                        mpNetworkModule->GetNetworkManager()->GetTrafficManager()->RestartNetworkTrafficForHost();
                    }
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInFreeburnChallengeEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInFreeburnChallengeEvent* lpFreeburnChallengeEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInFreeburnChallengeEvent*>(lpEvent);
                NetworkPlayerID lNetworkPlayerID = -1;
                CGS_ASSERT_AT(lpFreeburnChallengeEvent != 0, "lpFreeburnChallengeEvent", CGS_ARTIST_FILE, 2596);

                // The host relays the challenge to every player.
                if (mpNetworkModule->GetNetworkManager()->GetPlayerManager()->AmIHost())
                {
                    while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                               &lNetworkPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                    {
                        BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                            mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                        if (lpNetworkPlayer != 0)
                        {
                            lpNetworkPlayer->SendFreeburnChallengeMessage(lpFreeburnChallengeEvent->mChallengeID,
                                                                          lpFreeburnChallengeEvent->meEventType,
                                                                          lpFreeburnChallengeEvent->meChallengeStatus,
                                                                          lpFreeburnChallengeEvent->miActionIndex);
                        }
                    }
                }

                // PS3 lines 2524 / 2526; ARTIST tests the status before it loads the manager (0x825724C8).
                if (lpFreeburnChallengeEvent->meChallengeStatus == BrnGameState::E_CHALLENGE_STATUS_SUCCESS)
                {
                    mpNetworkManager->GetStatsManager()->HandleFreeburnChallengeEvent(lpFreeburnChallengeEvent);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInFburnChallengeStatusEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInFburnChallengeStatusEvent* lpFreeburnChallengeStatusEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInFburnChallengeStatusEvent*>(lpEvent);
                CGS_ASSERT_AT(lpFreeburnChallengeStatusEvent != 0, "lpFreeburnChallengeStatusEvent", CGS_ARTIST_FILE, 2630);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2632);
                CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 2633);

                BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                    mpNetworkManager->GetPlayerManager()->GetPlayerByID(lpFreeburnChallengeStatusEvent->mPlayerID));
                CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2637);
                if (lpNetworkPlayer != 0)
                {
                    lpNetworkPlayer->SendFburnChallengeStatusMessage(&lpFreeburnChallengeStatusEvent->mCompletedChallenges);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInActiveFburnChallengeEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInActiveFburnChallengeEvent* lpActiveFreeburnChallengeEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInActiveFburnChallengeEvent*>(lpEvent);
                CGS_ASSERT_AT(lpActiveFreeburnChallengeEvent != 0, "lpActiveFreeburnChallengeEvent", CGS_ARTIST_FILE, 2653);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2655);
                CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 2656);

                BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                    mpNetworkManager->GetPlayerManager()->GetPlayerByID(lpActiveFreeburnChallengeEvent->mPlayerToSendToID));
                CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2660);
                if (lpNetworkPlayer != 0)
                {
                    // Translate the challengers' race-car slots into network player ids.
                    NetworkPlayerID laPlayerInChallengeIDs[7];
                    for (s32 liIndex = 0; liIndex < lpActiveFreeburnChallengeEvent->miNumPlayersInChallenge; ++liIndex)
                    {
                        laPlayerInChallengeIDs[liIndex] = mpNetworkModule->GetNetworkPlayerID(
                            lpActiveFreeburnChallengeEvent->maePlayersInChallengeARCI[liIndex]);
                    }
                    lpNetworkPlayer->SendActiveFburnChallengeMessage(lpActiveFreeburnChallengeEvent, laPlayerInChallengeIDs);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInReqCamPicEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInReqCamPicEvent* lpReqCompPicEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInReqCamPicEvent*>(lpEvent);
                CGS_ASSERT_AT(renderengine::PIXELFORMAT_DXT1 == lpReqCompPicEvent->meCompressedFormat,
                           "rw::graphics::core::PIXELFORMAT_LIN_DXT1 == lpReqCompPicEvent->meCompressedFormat", CGS_ARTIST_FILE, 2688);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2691);
                CGS_ASSERT_AT(mpNetworkManager->GetCamera() != 0, "mpNetworkManager->GetCamera()", CGS_ARTIST_FILE, 2692);
                mpNetworkManager->GetCamera()->GetCompressedLocalCameraPicture(
                    lpReqCompPicEvent->mpTextureToCompressedInto, lpReqCompPicEvent->miQualitySetting,
                    GetCompressedCameraPicCallback, this);
                break;
            }

            case BrnNetworkModuleIO::NetworkInDxtDecodeImageEvent::KI_EVENT_TYPE:
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2704);
                mpNetworkManager->ProcessNetworkTextureDecodeEvent(
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInDxtDecodeImageEvent*>(lpEvent));
                break;

            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInSelectScoreboardEvent* lpScoreboardEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInSelectScoreboardEvent*>(lpEvent);
                CGS_ASSERT_AT(lpScoreboardEvent != 0, "lpScoreboardEvent", CGS_ARTIST_FILE, 2714);
                mpNetworkManager->GetScoreboardManager()->HandleScoreboardEvent(lpScoreboardEvent);
                break;
            }

            case BrnNetworkModuleIO::NetworkInScoreTargetEvent::KI_EVENT_TYPE:
            {
                const EvScoreTargetEvent* lpScoreTargetEvent = reinterpret_cast<const EvScoreTargetEvent*>(lpEvent);
                CGS_ASSERT_AT(lpScoreTargetEvent != 0, "lpScoreTargetEvent", CGS_ARTIST_FILE, 2725);
                mpNetworkManager->GetScoreboardManager()->HandleEvScoreTargetEvent(lpScoreTargetEvent);
                break;
            }

            case BrnNetworkModuleIO::NetworkInAccountUpdate::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInAccountUpdate* lpAccountUpdateEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInAccountUpdate*>(lpEvent);

                if (mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetStatus() !=
                    CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
                {
                    // The player-info component is busy: report the update as done (unchanged).
                    BrnNetworkModuleIO::NetworkOutAccountUpdateComplete lNetworkUpdateAccountCompleteEvent;
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkUpdateAccountCompleteEvent);
                }
                else
                {
                    CGS_ASSERT_AT(lpAccountUpdateEvent != 0, "lpAccountUpdateEvent", CGS_ARTIST_FILE, 2744);
                    mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->EditAccount(
                        lpAccountUpdateEvent->mbAgreeToShareInfoEA,
                        lpAccountUpdateEvent->mbAgreeToShareInfoPartners,
                        lpAccountUpdateEvent->mbTelemetryEnable);
                    meState = E_STATE_WAIT_UPDATE_ACCOUNT;
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInRequestAccountSettings::KI_EVENT_TYPE:
            {
                BrnNetworkModuleIO::NetworkOutAccountSettings lNetworkAccountSettings;
                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetAccountSettings(
                    &lNetworkAccountSettings.mbAgreeToShareInfoEA,
                    &lNetworkAccountSettings.mbAgreeToShareInfoPartners,
                    &lNetworkAccountSettings.mbTelemetryEnable);
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkAccountSettings);
                break;
            }

            case BrnNetworkModuleIO::NetworkInLocalPlayerReachesCheckpoint::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInLocalPlayerReachesCheckpoint* lpLandmarkEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInLocalPlayerReachesCheckpoint*>(lpEvent);
                CGS_ASSERT_AT(lpLandmarkEvent != 0, "lpEvent", CGS_ARTIST_FILE, 2776);
                NetworkPlayerID lNetworkPlayerID = -1;
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2780);
                CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 2781);

                while (mpNetworkManager->GetPlayerManager()->GetNextRemotePlayerID(&lNetworkPlayerID))
                {
                    BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                    CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2788);
                    lpNetworkPlayer->SendLandmarkTriggeredMessage(lpLandmarkEvent->miCheckpointIndex);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInStuntScoreUpdatedEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInStuntScoreUpdatedEvent* lpStuntScoreUpdatedEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInStuntScoreUpdatedEvent*>(lpEvent);
                CGS_ASSERT_AT(lpStuntScoreUpdatedEvent != 0, "lpStuntScoreUpdatedEvent", CGS_ARTIST_FILE, 2801);
                NetworkPlayerID lNetworkPlayerID = -1;
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2805);
                CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 2806);

                while (mpNetworkManager->GetPlayerManager()->GetNextRemotePlayerID(&lNetworkPlayerID))
                {
                    BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                    CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2813);
                    lpNetworkPlayer->SendStuntScoreUpdatedMessage(lpStuntScoreUpdatedEvent->miStuntScore);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInStuntMultiplierEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInStuntMultiplierEvent* lpStuntMultiplierEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInStuntMultiplierEvent*>(lpEvent);
                CGS_ASSERT_AT(lpStuntMultiplierEvent != 0, "lpStuntMultiplierEvent", CGS_ARTIST_FILE, 2826);
                NetworkPlayerID lNetworkPlayerID = -1;
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2830);
                CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 2831);

                while (mpNetworkManager->GetPlayerManager()->GetNextRemotePlayerID(&lNetworkPlayerID))
                {
                    BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                    CGS_ASSERT_AT(lpNetworkPlayer != 0, "lpNetworkPlayer", CGS_ARTIST_FILE, 2838);
                    lpNetworkPlayer->SendStuntMultiplierMessage(*lpStuntMultiplierEvent);
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInLocalPlayerCrashesEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInLocalPlayerCrashesEvent* lpPlayerCrashesEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInLocalPlayerCrashesEvent*>(lpEvent);
                CGS_ASSERT_AT(lpPlayerCrashesEvent != 0, "lpPlayerCrashesEvent", CGS_ARTIST_FILE, 2853);

                // Stamp who the local player crashed into on every player.
                NetworkPlayerID lNetworkPlayerID = -1;
                while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                           &lNetworkPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                {
                    BrnNetworkPlayer* lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                    if (lpNetworkPlayer != 0)
                    {
                        NetworkPlayerID lCrasherEntityNetworkID;
                        if (lpPlayerCrashesEvent->meCrasherRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 &&
                            lpPlayerCrashesEvent->meCrasherRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)
                        {
                            CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 2868);
                            lCrasherEntityNetworkID = mpNetworkModule->GetNetworkPlayerID(lpPlayerCrashesEvent->meCrasherRaceCarIndex);
                        }
                        else
                        {
                            lCrasherEntityNetworkID = -1;
                        }
                        lpNetworkPlayer->SetLocalPlayerCrasherID(lCrasherEntityNetworkID);
                    }
                }
                break;
            }

            case BrnNetworkModuleIO::NetworkInShowGamerCard::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInShowGamerCard* lpShowGamerCard =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInShowGamerCard*>(lpEvent);
                CGS_ASSERT_AT(lpShowGamerCard != 0, "lpShowGamerCard", CGS_ARTIST_FILE, 2888);
                mpNetworkManager->GetGamerCardManager()->ShowGamerCard(mpNetworkManager->GetLocalUserControllerPort(),
                                                                       &lpShowGamerCard->mPlayerName);
                break;
            }

            case BrnNetworkModuleIO::NetworkInShowGamerCardForXuidEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInShowGamerCardForXuidEvent* lpShowGamerCard =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInShowGamerCardForXuidEvent*>(lpEvent);
                CGS_ASSERT_AT(lpShowGamerCard != 0, "lpShowGamerCard", CGS_ARTIST_FILE, 2903);
                mpNetworkManager->GetGamerCardManager()->ShowGamerCardForXuid(mpNetworkManager->GetLocalUserControllerPort(),
                                                                              lpShowGamerCard->mu64Xuid);
                break;
            }

            case BrnNetworkModuleIO::NetworkInLeftPostEvent::KI_EVENT_TYPE:
                if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame())
                {
                    mbSetNotPlaying = true;
                }
                else
                {
                    BrnNetworkModuleIO::NetworkOutPlayerLeftGame lLeftGameEvent;
                    lLeftGameEvent.meLeftGameReason = E_LEFT_GAME_REASON_GAME_DELETED;
                    lLeftGameEvent.meKickReason     = CgsNetwork::E_KICKREASON_COUNT;
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lLeftGameEvent);
                }
                break;

            case BrnNetworkModuleIO::NetworkInVoipEvent::KI_EVENT_TYPE:
            {
                const BrnNetworkModuleIO::NetworkInVoipEvent* lpVoipEvent =
                    reinterpret_cast<const BrnNetworkModuleIO::NetworkInVoipEvent*>(lpEvent);
                // The option screen's 0..10 volume step as a percentage.
                mpNetworkManager->GetVoIPManager()->SetVoipVolume(lpVoipEvent->miVoipVolume * 10);
                break;
            }

            case BrnNetworkModuleIO::NetworkInFriendsUtilShut::KI_EVENT_TYPE:
                // The Guide's friends UI closed: re-read the buddy list.
                mpNetworkManager->GetBuddyManager()->RefreshBuddyList();
                break;

            case BrnNetworkModuleIO::NetworkInLeavingJunkyard::KI_EVENT_TYPE:
                mpNetworkManager->OnFinishedBoot();
                break;

            default:
                break;
            }

            liEventType = lpNetworkEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // DWARF declares both (cpp:3633 / cpp:3650; PS3 lines 3636 / 3653); ARTIST inlines them in
    // ProcessGameStateActions (0x82574B08..0x82574B44).
    void StateManager::StartEndOfRound()
    {
        meState = E_STATE_WAIT_POST_ROUND;
        mpNetworkManager->GetPostRoundManager()->StartProcess(PostRoundManager::E_PROCESS_END_ROUND,
                                                              PostRoundFinishedCallback, this);
    }

    void StateManager::StartEndOfGame(bool lbAborted, bool lbLeaveGame)
    {
        meState = E_STATE_WAIT_POST_ROUND;
        mpNetworkManager->GetPostRoundManager()->StartEndOfGame(lbAborted, lbLeaveGame, PostGameFinishedCallback, this);
    }

    // ---------------------------------------------------------------------------------
    // ProcessGameStateActions
    //
    // Walk the frame's game-action queue. The game-state bridge forwards only the actions
    // the network acts on, so any other type is reported as unknown.
    // ---------------------------------------------------------------------------------
    void StateManager::ProcessGameStateActions(const CgsModule::VariableEventQueue<13312, 16>* lpGameActionQueue)
    {
        // DWARF :1646..:1648 declares the three without initialisers; GetFirstEvent writes both outputs
        // on every path and ARTIST 0x82573E94..0x82573EA4 stores nothing before the call.
        const CgsModule::Event* lpAction;
        s32 liActionSize;
        s32 liActionType = lpGameActionQueue->GetFirstEvent(&lpAction, &liActionSize);

        while (lpAction != 0)
        {
            switch (liActionType)
            {
            case GsmIO::E_ACTION_RESET_PLAYER_CAR:
            {
                const GsmIO::ResetPlayerCarAction* lpResetPlayerCarAction =
                    reinterpret_cast<const GsmIO::ResetPlayerCarAction*>(lpAction);

                if (lpResetPlayerCarAction->HasToChangeCar())
                {
                    if (!mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() ||
                        !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
                    {
                        mpNetworkManager->SetFreeBurnCar(lpResetPlayerCarAction->mCarModelId,
                                                         lpResetPlayerCarAction->mWheelModelId,
                                                         lpResetPlayerCarAction->mfDeformationAmount);
                    }

                    // In a lobby that has not started: push the car with the next player parameters.
                    if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() &&
                        !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
                    {
                        CGS_ASSERT_AT(lpResetPlayerCarAction->mCarModelId != 0,
                                   "lpResetPlayerCarAction->GetCarModelId() != kCGSID_NULL", CGS_ARTIST_FILE, 1684);
                        mNewCarData.mCarModelId     = lpResetPlayerCarAction->mCarModelId;
                        mNewCarData.mWheelModelId   = lpResetPlayerCarAction->mWheelModelId;
                        mNewCarData.mfDeformAmount  = lpResetPlayerCarAction->mfDeformationAmount;
                        mNewCarData.mbValid         = true;
                    }
                }
                break;
            }

            case GsmIO::E_ACTION_ON_STUNT_ELEMENT_COMPLETE:
            {
                CollectableMessage::ECollectableType leCollectableType;
                const GsmIO::OnStuntElementCompleteAction* lpStuntElementAction =
                    reinterpret_cast<const GsmIO::OnStuntElementCompleteAction*>(lpAction);
                CGS_ASSERT_AT(lpStuntElementAction != 0, "lpStuntElementAction", CGS_ARTIST_FILE, 1699);
                BrnNetworkPlayer* lpNetworkPlayer;
                NetworkPlayerID lNetworkPlayerID = -1;

                switch (lpStuntElementAction->meStuntElementType)
                {
                case BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP:
                    leCollectableType = CollectableMessage::E_COLLECTABLE_TYPE_JUMP;
                    break;
                case BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH:
                    leCollectableType = CollectableMessage::E_COLLECTABLE_TYPE_SMASH;
                    break;
                case BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD:
                    leCollectableType = CollectableMessage::E_COLLECTABLE_TYPE_BILLBOARD;
                    break;
                default:
                    CGS_FAIL_AT("Unknown stunt element type\n", CGS_ARTIST_FILE, 1728);
                    leCollectableType = CollectableMessage::E_COLLECTABLE_TYPE_JUMP;
                    break;
                }

                while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                           &lNetworkPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                {
                    lpNetworkPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lNetworkPlayerID));
                    if (lpNetworkPlayer != 0)
                    {
                        lpNetworkPlayer->SendCollectableDone(lpStuntElementAction->mID, leCollectableType);
                    }
                }
                break;
            }

            case GsmIO::E_ACTION_PREPARE_FOR_MODE:
            {
                const GsmIO::PrepareForModeAction* lpPrepareForModeAction =
                    reinterpret_cast<const GsmIO::PrepareForModeAction*>(lpAction);
                BrnNetworkPlayer* lpNetPlayer;
                NetworkPlayerID lPlayerID;
                CGS_ASSERT_AT(lpPrepareForModeAction != 0, "lpPrepareForModeAction", CGS_ARTIST_FILE, 1754);

                // First prepare of an online mode: load the sync-time settings from the
                // downloaded config, unless the players are just moving between the two
                // lobby modes.
                if (lpPrepareForModeAction->IsFirstPrepareForMode() &&
                    lpPrepareForModeAction->GetGameModeParams()->GetGameModeType() >= GsmIO::E_MODE_ONLINE_MODE_START)
                {
                    if (!lpPrepareForModeAction->IsMovingBetweenOnlineLobbyModes())
                    {
                        mpNetworkManager->GetStartTimeManager()->PrepareStartTime();

                        BrnServerInterfaceDownloadableConfig* lpDownloadableConfig =
                            mpNetworkManager->GetServerInterface()->GetDownloadableConfigComponent();

                        mpNetworkManager->GetStartTimeManager()->SetSyncTimeTimeouts(
                            CgsSystem::Time(lpDownloadableConfig->MinSyncTime()),
                            CgsSystem::Time(lpDownloadableConfig->MaxSyncTime()));
                        mpNetworkManager->GetStartTimeManager()->SetWaitForClientReadyTimeouts(
                            CgsSystem::Time(lpDownloadableConfig->TimeToWaitForSilentClientReady()),
                            CgsSystem::Time(lpDownloadableConfig->TimeToWaitForCommunicatingClientReady()));
                        mpNetworkManager->GetStartTimeManager()->SetWaitForStartTimeTimeout(
                            CgsSystem::Time(lpDownloadableConfig->WaitForStartTime()));

                        // The lobby modes start at once; every other mode leaves the configured gap.
                        if (GsmIO::IsOnlineFreeBurnLobby(lpPrepareForModeAction->GetGameModeParams()->GetGameModeType()))
                        {
                            mpNetworkManager->GetStartTimeManager()->SetGapTillStartTime(CgsSystem::Time(0.0f));
                        }
                        else
                        {
                            mpNetworkManager->GetStartTimeManager()->SetGapTillStartTime(
                                CgsSystem::Time(lpDownloadableConfig->TimeGapBeforeStartTime()));
                        }
                    }
                }

                // An online race starts every player on the start line.
                if (lpPrepareForModeAction->GetGameModeParams()->GetGameModeType() == GsmIO::E_MODE_ONLINE_RACE)
                {
                    lPlayerID = -1;
                    while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                               &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                    {
                        lpNetPlayer = static_cast<BrnNetworkPlayer*>(
                            mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID));
                        if (lpNetPlayer != 0)
                        {
                            lpNetPlayer->SetOnStartLine(true);
                        }
                    }
                }

                // Online showtime holds the traffic restart; every other mode releases it.
                if (GsmIO::IsShowtimeGameMode(lpPrepareForModeAction->GetGameModeParams()->GetGameModeType()) &&
                    GsmIO::IsOnlineEvent(lpPrepareForModeAction->GetGameModeParams()->GetGameModeType()))
                {
                    mpNetworkManager->GetTrafficManager()->SuppressTrafficRestart(true);
                }
                else
                {
                    mpNetworkManager->GetTrafficManager()->SuppressTrafficRestart(false);
                }
                break;
            }

            case GsmIO::E_ACTION_START_PLAYING_MODE:
            {
                // The mode is running: nobody is on the start line any more.
                BrnNetworkPlayer* lpNetPlayer;
                NetworkPlayerID lPlayerID = -1;
                while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                           &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                {
                    lpNetPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID));
                    if (lpNetPlayer != 0)
                    {
                        lpNetPlayer->SetOnStartLine(false);
                    }
                }
                break;
            }

            case GsmIO::E_ACTION_FINISHED_MODE:
            {
                NetworkPlayerID lLocalNetworkPlayerID;
                const GsmIO::FinishedModeAction* lpFinishedModeAction =
                    reinterpret_cast<const GsmIO::FinishedModeAction*>(lpAction);
                CGS_ASSERT_AT(lpFinishedModeAction != 0, "lpModeResultsAction", CGS_ARTIST_FILE, 1835);

                if (lpFinishedModeAction->mbIsOnlineGameMode &&
                    !GsmIO::IsOnlineFreeBurnLobby(lpFinishedModeAction->meFinishedGameModeType))
                {
                    // ARTIST 0x82574924..0x82574948: the two progress lines go to the network log channel.
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "***** NetworkManager received a E_ACTION_FINISHED_MODE action: Online *****\n";
                    lLocalNetworkPlayerID = -1;
                    mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID);
                    if (lLocalNetworkPlayerID != -1)
                    {
                        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                            << "***** NetworkManager received a E_ACTION_FINISHED_MODE action: Found local player *****\n";
                        mpNetworkManager->GetStandingsManager()->HandlePlayerFinishedMode(lLocalNetworkPlayerID,
                                                                                         lpFinishedModeAction);
                    }
                }
                break;
            }

            case GsmIO::E_ACTION_SHOW_MODE_RESULTS:
            {
                const GsmIO::ShowModeResultsAction* lpShowModeResultsAction =
                    reinterpret_cast<const GsmIO::ShowModeResultsAction*>(lpAction);
                CGS_ASSERT_AT(lpShowModeResultsAction != 0, "lpShowModeResultsAction", CGS_ARTIST_FILE, 1856);

                if (lpShowModeResultsAction->mbIsOnlinePostEvent &&
                    !GsmIO::IsOnlineFreeBurnLobby(lpShowModeResultsAction->meGameModeType))
                {
                    StartEndOfRound();
                }

                mpNetworkManager->GetTrafficManager()->SuppressTrafficRestart(false);

                // Stunt run over: everybody may talk to everybody again.
                if (lpShowModeResultsAction->meGameModeType == GsmIO::E_MODE_ONLINE_FUGITIVE)
                {
                    CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 1872);
                    CGS_ASSERT_AT(mpNetworkManager->GetVoIPManager() != 0, "mpNetworkManager->GetVoIPManager()", CGS_ARTIST_FILE, 1873);
                    mpNetworkManager->GetVoIPManager()->EnableAllComms();
                }
                break;
            }

            case GsmIO::E_ACTION_STOP_MODE:
            {
                const GsmIO::StopModeAction* lpStopModeAction = reinterpret_cast<const GsmIO::StopModeAction*>(lpAction);
                CGS_ASSERT_AT(lpStopModeAction != 0, "lpStopModeAction", CGS_ARTIST_FILE, 1883);

                if (lpStopModeAction->mu8Field10 &&
                    !GsmIO::IsOnlineFreeBurnLobby(lpStopModeAction->meGameModeType))
                {
                    if (lpStopModeAction->mu8Field12 || lpStopModeAction->mu8Field11 || lpStopModeAction->mu8Field13)
                    {
                        // Last round played (or the game is being left): end the game.
                        StartEndOfGame(lpStopModeAction->mu8Field11,
                                       lpStopModeAction->mu8Field11 || lpStopModeAction->mu8Field13);
                        mpNetworkModule->GetNetworkManager()->SetRound(-1);
                    }
                    else
                    {
                        // More rounds to play: start the next one.
                        SendStartNextRoundMessage(lpStopModeAction->miField08 + 1);
                        mpNetworkModule->GetNetworkManager()->SetRound(lpStopModeAction->miField08 + 1);
                        mpNetworkModule->GetNetworkManager()->GetStandingsManager()->ClearStandingsData();
                    }

                    mpNetworkManager->GetNetworkImageManager()->HandlePlayerStoppedMode();
                    mpNetworkManager->GetStartTimeManager()->StopSyncingTime();
                }

                mpNetworkManager->GetTrafficManager()->SuppressTrafficRestart(false);
                break;
            }

            case GsmIO::E_ACTION_UPDATE_PREPARE_FOR_INVITE:
                PrepareForInvite();
                break;

            case GsmIO::E_ACTION_PERFORM_INVITE:
            {
                const GsmIO::PerformInviteAction* lpPerformInviteAction =
                    reinterpret_cast<const GsmIO::PerformInviteAction*>(lpAction);
                CGS_ASSERT_AT(lpPerformInviteAction != 0, "lpPerformInviteAction", CGS_ARTIST_FILE, 1925);

                // A different local user is taking the invite: drop the current sign-in first.
                if (lpPerformInviteAction->mInviteParams.mbIsLocalUserChangeNeeded &&
                    mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
                {
                    mpNetworkManager->GetServerInterface()->GetConnectionComponent()->DisconnectFromServer();
                }

                mpNetworkManager->GetNetworkInviteManager()->StartInviteOrJoin(lpPerformInviteAction->mInviteParams);
                meState = E_STATE_COUNT;
                break;
            }

            case GsmIO::E_ACTION_START_MODE_INTRO:
            {
                const GsmIO::StartModeIntroAction* lpStartModeIntro =
                    reinterpret_cast<const GsmIO::StartModeIntroAction*>(lpAction);
                CGS_ASSERT_AT(lpStartModeIntro != 0, "lpStartModeIntro", CGS_ARTIST_FILE, 1946);

                // Online stunt run: players only talk to their own team.
                if (lpStartModeIntro->meGameMode == GsmIO::E_MODE_ONLINE_FUGITIVE)
                {
                    CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 1954);
                    CGS_ASSERT_AT(mpNetworkManager->GetVoIPManager() != 0, "mpNetworkManager->GetVoIPManager()", CGS_ARTIST_FILE, 1955);
                    CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 1956);

                    const NetworkPlayerID lLocalPlayerID = mpNetworkManager->GetPlayerManager()->GetLocalPlayerID();
                    if (lLocalPlayerID != -1)
                    {
                        PlayerParams lPlayerParams;   // ARTIST 0x82574D08 stores its vtable, 0x82083550
                        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 1969);
                        CgsNetwork::ServerInterfaceGames* lpGames = mpNetworkManager->GetServerInterface()->GetGameComponent();
                        CGS_ASSERT_AT(lpGames != 0, "lpGames", CGS_ARTIST_FILE, 1971);

                        lPlayerParams.PreparePattern();
                        lpGames->GetPlayerParametersByPlayerID(lLocalPlayerID, &lPlayerParams);
                        const GsmIO::EPlayerTeam leLocalTeam = lPlayerParams.GetPlayerTeam();
                        CGS_ASSERT_STREAM_AT(leLocalTeam != GsmIO::E_PLAYER_TEAM_NONE,
                            "Starting online stunt run but the local player is not on a team\n",
                            CGS_ARTIST_FILE, 1978);

                        NetworkPlayerID lPlayerID = -1;
                        while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                                   &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
                        {
                            if (lpGames->IsPlayerInGame(lPlayerID) && lPlayerID != lLocalPlayerID)
                            {
                                lPlayerParams.PreparePattern();
                                lpGames->GetPlayerParametersByPlayerID(lPlayerID, &lPlayerParams);
                                if (lPlayerParams.GetPlayerTeam() != leLocalTeam)
                                {
                                    mpNetworkManager->GetVoIPManager()->DisableCommsWithPlayer(lPlayerID);
                                }
                            }
                        }
                    }
                }
                break;
            }

            case GsmIO::E_ACTION_STOP_MODE_INTRO:
            {
                const GsmIO::StopModeIntroAction* lpStopIntroAction =
                    reinterpret_cast<const GsmIO::StopModeIntroAction*>(lpAction);
                // ARTIST 0x82574E5C..0x82574E6C: `mode >= 10 && mode < 18` (cmpwi 0xa / cmpwi 0x12), not the
                // IsOnlineEvent `(mode - 10) <= 7` form.
                if (lpStopIntroAction->meGameMode >= GsmIO::E_MODE_ONLINE_MODE_START &&
                    lpStopIntroAction->meGameMode < GsmIO::E_MODE_ONLINE_MODE_END + 1)
                {
                    IntroStopped(lpStopIntroAction);
                }
                break;
            }

            case GsmIO::E_ACTION_CAR_SELECT_ONLINE_SELECT_CAR:
            {
                const GsmIO::CarSelectOnlineSelectCarAction* lpSelectCarAction =
                    reinterpret_cast<const GsmIO::CarSelectOnlineSelectCarAction*>(lpAction);
                // DWARF :1940..:1946 declares these five together and lists PlayerManager::GetNextLocalPlayerID
                // in the call list; ARTIST 0x82574E84..0x82574EC8 asserts on its result (inlined: id seeded -1).
                PlayerMenuData* lpMenuData;
                BrnNetworkPlayer* lpNetPlayer;
                NetworkPlayerID lLocalPlayerID = -1;
                NetworkPlayerID lPlayerID = -1;
                CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID),
                           "mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID( &lLocalPlayerID )", CGS_ARTIST_FILE, 2033);

                lpMenuData =
                    static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lLocalPlayerID));
                CGS_ASSERT_AT(lpMenuData != 0, "lpMenuData", CGS_ARTIST_FILE, 2035);

                // Record the choice on the local menu data, then tell every player.
                lpMenuData->mCarId               = lpSelectCarAction->mCarID;
                lpMenuData->mWheelId             = 0;
                lpMenuData->mu16CarColourIndex   = lpSelectCarAction->mu16ColourIndex;
                lpMenuData->mu16PaintFinishIndex = lpSelectCarAction->mu16PaintFinishIndex;
                lpMenuData->mfUnknown48          = lpSelectCarAction->mfDeformationAmount;
                lpMenuData->mbFinalCarSelection  = lpSelectCarAction->mbFinalSelection;

                while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                           &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
                {
                    lpNetPlayer = static_cast<BrnNetworkPlayer*>(
                        mpNetworkManager->GetPlayerManager()->GetPlayerByID(lPlayerID));
                    if (lpNetPlayer != 0)
                    {
                        lpNetPlayer->SendSelectedCar(lpMenuData->mCarId, lpMenuData->mWheelId,
                                                     lpMenuData->mu16CarColourIndex, lpMenuData->mu16PaintFinishIndex,
                                                     lpMenuData->mfUnknown48, lpSelectCarAction->mbFinalSelection);
                    }
                }
                break;
            }

            case GsmIO::E_ACTION_MARKED_MAN_LOADED:
            {
                const GsmIO::MarkedManLoadedAction* lpMarkedManLoadedAction =
                    reinterpret_cast<const GsmIO::MarkedManLoadedAction*>(lpAction);
                // ARTIST 0x82574FA4..0x82574FB4: the same two compares (10 and 18).
                if (lpMarkedManLoadedAction->meGameMode >= GsmIO::E_MODE_ONLINE_MODE_START &&
                    lpMarkedManLoadedAction->meGameMode < GsmIO::E_MODE_ONLINE_MODE_END + 1)
                {
                    MarkedManLoaded(lpMarkedManLoadedAction);
                }
                break;
            }

            case GsmIO::E_ACTION_PLAYER_ELIMINATED:
            {
                const GsmIO::PlayerEliminatedAction* lpPlayerEliminatedAction =
                    reinterpret_cast<const GsmIO::PlayerEliminatedAction*>(lpAction);
                const NetworkPlayerID lEliminatedPlayerID =
                    mpNetworkModule->GetNetworkPlayerID(lpPlayerEliminatedAction->meActiveRaceCarIndex);
                BrnNetworkPlayer* lpPlayer =
                    static_cast<BrnNetworkPlayer*>(mpNetworkManager->GetPlayerManager()->GetPlayerByID(lEliminatedPlayerID));
                if (lpPlayer != 0)
                {
                    lpPlayer->SetEliminated(true);
                }
                break;
            }

            case GsmIO::E_ACTION_ONLINE_GAME_RESULT:
            {
                const GsmIO::OnlineGameResults* lpResults = reinterpret_cast<const GsmIO::OnlineGameResults*>(lpAction);
                CGS_ASSERT_AT(lpResults != 0, "lpResults", CGS_ARTIST_FILE, 2099);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2100);
                CGS_ASSERT_AT(mpNetworkManager->GetStatsManager() != 0, "mpNetworkManager->GetStatsManager()", CGS_ARTIST_FILE, 2101);

                if (GsmIO::IsOnlineFreeBurnLobby(static_cast<GsmIO::EGameModeType>(lpResults->miEventType)))
                {
                    mpNetworkManager->GetStatsManager()->UploadFreeBurnLobbyStats(lpResults);
                }
                else
                {
                    CGS_ASSERT_AT(mpNetworkManager->GetPostRoundManager() != 0, "mpNetworkManager->GetPostRoundManager()", CGS_ARTIST_FILE, 2110);
                    CGS_ASSERT_AT(mpNetworkManager->GetLiveRevengeManager() != 0, "mpNetworkManager->GetLiveRevengeManager()", CGS_ARTIST_FILE, 2111);
                    mpNetworkManager->GetPostRoundManager()->ProcessRaceResults(lpResults);
                    mpNetworkManager->GetStatsManager()->HandleGameResults(lpResults);
                }
                break;
            }

            case GsmIO::E_ACTION_ONLINE_ROUND_RESULT:
            {
                const GsmIO::OnlineRoundResults* lpRoundResults = reinterpret_cast<const GsmIO::OnlineRoundResults*>(lpAction);
                CGS_ASSERT_AT(lpRoundResults != 0, "lpRoundResults", CGS_ARTIST_FILE, 2124);
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2126);
                CGS_ASSERT_AT(mpNetworkManager->GetLiveRevengeManager() != 0, "mpNetworkManager->GetLiveRevengeManager()", CGS_ARTIST_FILE, 2127);
                mpNetworkManager->GetLiveRevengeManager()->HandleRoundResults(lpRoundResults);
                mpNetworkManager->GetNetworkImageManager()->HandleRoundResults(lpRoundResults);
                break;
            }

            case GsmIO::E_ACTION_NETWORK_CAUGHT_FEVER:
                CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 2135);
                mpNetworkManager->SetHasFever(true);
                mFeverData.mbValid    = true;
                mFeverData.mbHasFever = true;
                break;

            case GsmIO::E_ACTION_ACHIEVEMENTS_EARNED:
            {
                const GsmIO::AchievementsEarnedAction* lpAchievementAction =
                    reinterpret_cast<const GsmIO::AchievementsEarnedAction*>(lpAction);
                CGS_ASSERT_AT(lpAchievementAction != 0, "lpAchievementAction", CGS_ARTIST_FILE, 2150);
                mpNetworkManager->GetStatsManager()->HandleNewNumberOfAchievements(lpAchievementAction->miAchivementCount);
                break;
            }

            default:
            {
                CGS_FAIL_STREAM_AT("Unknown GameAction coming into NetworkManager: " << liActionType << "\n",
                                   CGS_ARTIST_FILE, 2158);
                break;
            }
            }

            liActionType = lpGameActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
        }
    }
} // namespace BrnNetwork

// FOLDED FROM BrnNetworkStateManager_wN1_04.cpp
#include <xtl.h>
#include "GameSource/Network/Managers/BrnNetworkStateManager.h"

#include <cstring>                                                                         // memset / memcpy / strlen / strncpy
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                         // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                 // the memory checks' log line
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                           // GetFirstEvent / GetNextEvent / AddEvent
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                                        // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"                                // login questions, loading screen, launched
#include "GameShared/GameClasses/Gui/CgsGuiEventLocalisedTextPointerRemoved.h"             // CgsGui::GuiEventLocalisedTextPointerRemoved
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"                   // CgsGui::GuiEventNetworkSuspension
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"                            // CgsNetwork::K_INVALID_PLAYER_ID
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                       // CgsNetwork::KI_INVALID_PLAYER_ID
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                       // GetNextPlayerID / GetMenuDataByID
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"            // AreAllConnectionsSuccessful
#include "GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h"                // HostMigrationManager::Disable
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"             // EComponents / EStatus / MemFree
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // IsLoggedIn
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h" // GetLocalPlayerInfo
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceUsersets.h"   // ServerInterfaceUsersets
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/X360/CgsServerInterfaceGamesX360.h"        // SetSessionFlags / GetPlayerXUIDByID
#include "GameSource/GameState/BrnGameEvents.h"                                            // the game-event records
#include "GameSource/GameState/BrnGameStateSharedIO.h"                                     // EGameModeType / EPlayerTeam
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                                      // the network GUI payload types
#include "GameSource/Gui/Events/BrnGuiEventNetworkCreateGame.h"                            // BrnGui::GuiEventNetworkCreateGame
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"                            // BrnGui::GuiEventNetworkGameParams
#include "GameSource/Gui/Events/BrnGuiEventNetworkPlayerStats.h"                           // BrnGui::GuiEventNetworkPlayerStats
#include "GameSource/Network/BrnNetworkGameParams.h"                                       // BrnNetwork::GameParams
#include "GameSource/Network/BrnNetworkManager.h"
#include "GameSource/Network/BrnNetworkModule.h"
#include "GameSource/Network/BrnNetworkModuleIO.h"                                         // PostSimulationInputBuffer
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                 // NetworkOut* records
#include "GameSource/Network/BrnNetworkPlayerMenuData.h"
#include "GameSource/Network/BrnServerInterface.h"                                         // BrnServerInterface
#include "GameSource/Network/Managers/BrnNetworkImageManager.h"                            // EnableMugshotOutput
#include "GameSource/Network/Managers/BrnNetworkLaunchManager.h"                           // LaunchManager::Start
#include "GameSource/Network/Managers/BrnNetworkMarkedManManager.h"                        // SendMarkedManDataToAll
#include "GameSource/Network/Managers/BrnNetworkMatchMakingManager.h"                      // create / join / search processes
#include "GameSource/Network/Managers/BrnNetworkPlayerStatsManager.h"                      // GetLocalPlayerStats
#include "GameSource/Network/Managers/BrnNetworkPostRoundManager.h"                        // StartEndOfGame
#include "GameSource/Network/Managers/BrnNetworkSelectedRoutesManager.h"                   // route data
#include "GameSource/Network/Managers/BrnNetworkSuspensionManager.h"                       // Suspend / Resume
#include "GameSource/Network/Parameters/BrnNetworkGameSearchParams.h"                      // BrnNetwork::GameSearchParams
#include "GameSource/Network/Parameters/BrnNetworkPlayerInfoData.h"                        // BrnNetwork::PlayerInfoData
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h"                     // BrnNetwork::PlayerParams
#include "GameSource/Network/Managers/BrnNetworkPlayerStats.h"                             // BrnNetwork::NetworkPlayerStats
#include "GameSource/Resource/BrnResourceAllocator.h"                                      // GetAvailableMemory, BRN_RESOURCE_MEMORY_CHECK
#include "GameSource/GameState/BrnGameActions.h"

// ===================================================================================
// BrnNetwork::StateManager -- part 4: GUI-driven session changes, game-mode team
// checks and the round / game completion hand-offs.
//
//   PlayerAdded / PlayerRemoved        raise the per-frame freeburn-lobby refresh flags
//   UpdateMarkedMan                    cache the marked man until the game starts
//   GameModeHasTeams                   is the current game mode a team mode?
//   GameModeHasEnoughTeams             do the players in the game cover enough teams?
//   SuspendToLeaveGame                 record why we leave, then suspend the interface
//   PostRoundFinishedCallback /
//   PostGameFinishedCallback           post-round manager completion hand-offs
//   IntroStopped / MarkedManLoaded     start (or, offline, force) the network start time
//   PostRoundProcessingFinished        reset the marked men, stop host migration
//   SendStartNextRoundMessage          hand the next round's route to the game state
//   PostGameProcessingFinished         back to the lobby, or out of the game
//   PrepareForInvite                   settle the session before an invite is taken
//   JoinGameSession / CreateGame /
//   ModifyGame                         join an invited session, create or change a game
//   UpdateEvents                       drain the GUI, game-action and network queues
//   StartGameMode                      build and send the start-game event
//   ProcessGuiEvents                   act on the frame's network GUI events
// ===================================================================================

// Xbox Guide entry points, keyed by the signed-in user index, for a 64-bit XUID (0 == success).
// Declared as extern "C" free functions, as the other network TUs that open the Guide do.


// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkStateManager.cpp".

namespace BrnNetwork
{
    typedef CgsNetwork::ServerInterfaceDirtySock NativeServerInterface;
    namespace GsmIO = BrnGameState::GameStateModuleIO;

    namespace
    {
        // PreparedForInviteEvent names the module that is ready for the invite; the network
        // module is 1. FLAG: EModulePreparedForInvite has no home yet.
        const s32 KI_MODULE_PREPARED_FOR_INVITE_NETWORK = 1;

        // CreateGame: an eight-player game that needs two to launch.
        const s32 KI_CREATE_GAME_MAX_PLAYERS = 8;
        const s32 KI_CREATE_GAME_MIN_PLAYERS = 2;

        // ModifyGame: the session flags follow the game's security (EBrnGameSecurity 0 public,
        // 1 private, 2 closed; no home yet). FLAG: flag names not recovered.
        const s32 KI_GAME_SECURITY_CLOSED      = 2;
        const s32 KI_SESSION_FLAGS_OPEN_GAME   = 0x400;
        const s32 KI_SESSION_FLAGS_CLOSED_GAME = 0x600;

        // StartGameMode: the packed time limit counts in steps of ten (DWARF's file-scope
        // KI_TIME_INCREMENTS, KF_TIME_MAX, KF_TIME_MIN in that order, BrnNetworkStateManager.cpp:4 / :7 / :10).
        const s32 KI_TIME_INCREMENTS = 10;
        const f32 KF_TIME_MAX        = 30.0f;
        const f32 KF_TIME_MIN        = 10.0f;

        // ProcessGuiEvents: a launch needs at least two players (a literal 2: the DWARF lists only
        // KI_TIME_INCREMENTS, KF_TIME_MAX and KF_TIME_MIN here); the values GuiEventNetworkLaunched
        // carries (CgsGui::GuiEventNetworkLaunched::ELaunchedStatus, reference values; the
        // committed event is a bare 4-byte payload).
        const s32 KI_LAUNCHED_STATUS_NOT_ENOUGH_PLAYERS  = 1;
        const s32 KI_LAUNCHED_STATUS_STILL_CONNECTING    = 2;
        const s32 KI_LAUNCHED_STATUS_WAITING_FOR_ROUTES  = 3;
        const s32 KI_LAUNCHED_STATUS_NOT_ENOUGH_TEAMS    = 4;
        const s32 KI_LAUNCHED_STATUS_STILL_PLAYING       = 5;

        // ProcessGuiEvents: the custom-match search asks for one free slot; the last Prepare
        // argument is 2. FLAG: that argument's name is not recovered.
        const u32 KU_SEARCH_REQUIRED_SLOTS = 1;
        const u32 KU_SEARCH_FIELD_29C      = 2;

        // The GUI event ids ProcessGuiEvents acts on. Where the payload type has a home its
        // GetEventType() returns the same id. FLAG: the names of 52, 54, 56, 67, 68, 253, 259,
        // 260, 261 and 265 are ours (their GUI types have no home).
        const s32 KI_GUI_EVENT_LOCALISED_TEXT_POINTER_REMOVED  = 13;
        const s32 KI_GUI_EVENT_LOADING_SCREEN_STATE            = 33;
        const s32 KI_GUI_EVENT_NETWORK_SUSPENSION              = 45;
        const s32 KI_GUI_EVENT_ANSWER_LOGIN_QUESTION           = 48;
        const s32 KI_GUI_EVENT_NETWORK_LEAVE_GAME              = 52;
        const s32 KI_GUI_EVENT_NETWORK_LEAVING_GAME            = 53;
        const s32 KI_GUI_EVENT_NETWORK_LAUNCH                  = 54;
        const s32 KI_GUI_EVENT_NETWORK_FORCE_LAUNCH            = 56;
        const s32 KI_GUI_EVENT_AUTOSAVE_STARTED                = 67;
        const s32 KI_GUI_EVENT_AUTOSAVE_FINISHED               = 68;
        const s32 KI_GUI_EVENT_NETWORK_SELECTED_PLAYER_OPTION  = 246;
        const s32 KI_GUI_EVENT_NETWORK_HIGHLIGHTED_PLAYER      = 247;
        const s32 KI_GUI_EVENT_NETWORK_QUIT_PLAYING            = 250;
        const s32 KI_GUI_EVENT_NETWORK_QUICK_MATCH             = 251;
        const s32 KI_GUI_EVENT_NETWORK_CUSTOM_MATCH_SEARCH     = 252;
        const s32 KI_GUI_EVENT_NETWORK_CANCEL_SEARCH           = 253;
        const s32 KI_GUI_EVENT_NETWORK_CUSTOM_MATCH_JOIN       = 255;
        const s32 KI_GUI_EVENT_NETWORK_CREATE_GAME             = 256;
        const s32 KI_GUI_EVENT_NETWORK_GAME_PARAMS             = 257;
        const s32 KI_GUI_EVENT_NETWORK_REQUEST_LOCAL_STATS     = 259;
        const s32 KI_GUI_EVENT_NETWORK_REQUEST_GAME_PARAMS     = 260;
        const s32 KI_GUI_EVENT_NETWORK_READY_TO_JOIN_SESSION   = 261;
        const s32 KI_GUI_EVENT_NETWORK_OUTPUT_PLAYER_TEXTURE   = 264;
        const s32 KI_GUI_EVENT_NETWORK_SWITCH_TEAM             = 265;
        const s32 KI_GUI_EVENT_NETWORK_NEWS_AND_TOS            = 266;
        const s32 KI_GUI_EVENT_NETWORK_SPLASH                  = 269;
        const s32 KI_GUI_EVENT_NETWORK_CONNECT                 = 272;

        // The bare 4-byte GUI payloads carry one word.


        template <typename TGuiEvent>
        s32 GetPayloadWord(const TGuiEvent* lpEvent)
        {
            CGS_STATIC_ASSERT((sizeof(lpEvent->maData) == sizeof(s32)), "4-byte GUI payload");
            s32 liValue;
            std::memcpy(&liValue, lpEvent->maData, sizeof(s32));
            return liValue;
        }
    }

    // ------------------------------------------------------------------------------------
    // A player joined the session. The host of a live multi-player game that is not in
    // the middle of an invite restarts the freeburn lobby this frame (as a join); every
    // add refreshes the lobby.
    // ------------------------------------------------------------------------------------
    void StateManager::PlayerAdded()
    {
        if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
            && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost()
            && mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame() > 1
            && !mpNetworkManager->GetNetworkInviteManager()->IsInInvite())
        {
            mbStartFreeburnLobbyThisFrame       = true;
            mbStartingAfterJoinThisFrame        = true;
            mbStartingAfterOnlineEventThisFrame = false;
            mbForceStartFreeburnLobbyThisFrame  = false;
        }

        mbRefreshingFreeburnLobbyThisFrame = true;
    }

    // ------------------------------------------------------------------------------------
    // A player left the session: refresh the freeburn lobby this frame.
    // ------------------------------------------------------------------------------------
    void StateManager::PlayerRemoved()
    {
        mbRefreshingFreeburnLobbyThisFrame = true;
    }

    // ------------------------------------------------------------------------------------
    // Remember the marked man chosen in the lobby. Once the game has started the choice
    // is owned by the marked-man manager, so the cache is left alone.
    // ------------------------------------------------------------------------------------
    void StateManager::UpdateMarkedMan(NetworkPlayerID lMarkedManID)
    {
        if (!mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
        {
            mMarkedManData.mPlayerID = lMarkedManID;
            mMarkedManData.mbValid   = true;
        }
    }

    // ------------------------------------------------------------------------------------
    // True when the game mode of the current game is played in teams.
    // ------------------------------------------------------------------------------------
    bool StateManager::GameModeHasTeams()
    {
        GameParams lGameParams;

        lGameParams.Prepare();
        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

        return lGameParams.GameMode() == GsmIO::E_MODE_ONLINE_ROAD_RAGE
            || lGameParams.GameMode() == GsmIO::E_MODE_ONLINE_BURNING_HOME_RUN
            || lGameParams.GameMode() == GsmIO::E_MODE_ONLINE_FUGITIVE;
    }

    // ------------------------------------------------------------------------------------
    // Count the distinct teams among the players in the game and test the count against
    // what the team mode needs. Modes without teams always have enough.
    // ------------------------------------------------------------------------------------
    bool StateManager::GameModeHasEnoughTeams()
    {
        s32 liNumTeamsFound = 0;

        if (!GameModeHasTeams())
        {
            return true;
        }

        {
            // One flag per team (the console's GsmIO::E_PLAYER_TEAM_COUNT is 9).
            s32          liPlayerIndex;
            bool         labFoundTeams[GsmIO::E_PLAYER_TEAM_COUNT];
            PlayerParams lPlayerParams;

            CgsCore::MemSet(labFoundTeams, 0, sizeof(labFoundTeams));

            // ARTIST 0x8256AD00..0x8256AD60 tests at the top and jumps back, which the compiler only does when
            // the comparison is itself compared.
            for (liPlayerIndex = 0;
                 (liPlayerIndex < mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame()) == true;
                 ++liPlayerIndex)
            {
                lPlayerParams.Prepare();
                mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByIndex(liPlayerIndex,
                                                                                                        &lPlayerParams);

                if (!labFoundTeams[lPlayerParams.GetPlayerTeam()])
                {
                    ++liNumTeamsFound;
                }
                labFoundTeams[lPlayerParams.GetPlayerTeam()] = true;
            }
        }

        {
            GameParams lGameParams;

            lGameParams.Prepare();
            mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

            switch (lGameParams.GameMode())
            {
            case GsmIO::E_MODE_ONLINE_ROAD_RAGE:
                return liNumTeamsFound == 2;

            case GsmIO::E_MODE_ONLINE_FUGITIVE:
                return liNumTeamsFound >= 2;

            case GsmIO::E_MODE_ONLINE_BURNING_HOME_RUN:
                return true;

            default:
                CGS_FAIL_AT("Selected game mode shouldn't have teams!\n", CGS_ARTIST_FILE, 5158);
                return false;
            }
        }
    }

    // ------------------------------------------------------------------------------------
    // Leave the game by suspending the server interface. Ignored while already leaving or
    // in post-round processing. A suspension manager that is still busy defers the
    // suspend until it goes idle; an interface that is already suspended needs nothing.
    // ------------------------------------------------------------------------------------
    void StateManager::SuspendToLeaveGame(ELeftGameReason leLeftReason, CgsNetwork::EKickReason leKickReason)
    {
        if (meState == E_STATE_WAIT_SUSPENSION_LEAVING_GAME || meState == E_STATE_WAIT_POST_ROUND)
        {
            return;
        }

        meLeftReason = leLeftReason;
        meKickReason = leKickReason;

        if (mpNetworkManager->GetSuspensionManager()->IsSuspending())
        {
            meState = E_STATE_WAIT_SUSPENSION_IDLE_LEAVING_GAME;
        }
        else if (!mpNetworkManager->GetServerInterface()->IsSuspended())
        {
            meState = E_STATE_WAIT_SUSPENSION_LEAVING_GAME;
            // FLAG: Suspend is expanded inline here and both suspension types yield the same
            // interface flags, so the type argument cannot be read back; OFFLINE is assumed.
            mpNetworkManager->GetSuspensionManager()->Suspend(SuspensionManager::E_SUSPENSION_TYPE_OFFLINE,
                                                              SuspensionFinishedCallback, this);
        }
    }

    // ------------------------------------------------------------------------------------
    // Post-round manager completion: the round's results are through.
    // ------------------------------------------------------------------------------------
    void StateManager::PostRoundFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        CGS_ASSERT_AT(lbSuccess,
            "lbSuccess", CGS_ARTIST_FILE, 3636 /* ARTIST 0x82553DB0 */);

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        lpStateManager->PostRoundProcessingFinished();
    }

    // ------------------------------------------------------------------------------------
    // Post-round manager completion at the end of the game.
    // ------------------------------------------------------------------------------------
    void StateManager::PostGameFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        CGS_ASSERT_AT(lbSuccess,
            "lbSuccess", CGS_ARTIST_FILE, 3694 /* ARTIST 0x825730C8 */);

        StateManager* lpStateManager = static_cast<StateManager*>(lpUserData);
        lpStateManager->PostGameProcessingFinished();
    }
    // ------------------------------------------------------------------------------------
    // The intro of a game mode finished. Logged in, a freeburn-lobby (or showtime) intro
    // that is not a move between lobby modes starts the network time sync. Offline, the
    // online modes other than those two force the start time from the game timer.
    // ------------------------------------------------------------------------------------
    void StateManager::IntroStopped(const BrnGameState::GameStateModuleIO::StopModeIntroAction* lpStopIntroAction)
    {
        CGS_ASSERT_AT(mpNetworkManager,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 3873 /* ARTIST 0x825492EC */);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface(),
            "mpNetworkManager->GetServerInterface()",
            CGS_ARTIST_FILE, 3874 /* ARTIST 0x82549314 */);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetConnectionComponent(),
            "mpNetworkManager->GetServerInterface()->GetConnectionComponent()",
            CGS_ARTIST_FILE, 3875 /* ARTIST 0x82549340 */);

        if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
        {
            if (!lpStopIntroAction->mbMovingBetweenLobbyModes
                && GsmIO::IsOnlineFreeBurnLobby(lpStopIntroAction->meGameMode)
                && mpNetworkManager->IsDoingFreeBurnLobby())
            {
                CGS_ASSERT_AT(!GsmIO::IsShowtimeGameMode(lpStopIntroAction->meGameMode),
                    "!GsmIO::IsShowtimeGameMode(lpStopIntroAction->meGameMode)",
                    CGS_ARTIST_FILE, 3888 /* ARTIST 0x825493E4 */);

                mpNetworkManager->GetStartTimeManager()->StartSyncingTime(
                    lpStopIntroAction->meGameMode == GsmIO::E_MODE_ONLINE_FREE_BURN_LOBBY);
                meState = E_STATE_SYNC_TIME;
            }
        }
        else if (!lpStopIntroAction->mbMovingBetweenLobbyModes
                 && !GsmIO::IsOnlineFreeBurnLobby(lpStopIntroAction->meGameMode)
                 && GsmIO::IsOnlineEvent(lpStopIntroAction->meGameMode))
        {
            mpNetworkManager->GetStartTimeManager()->ForceStartTime(mpNetworkManager->GetTimerStatus());
            meState = E_STATE_SYNC_TIME;
        }
    }

    // ------------------------------------------------------------------------------------
    // The marked man's assets are loaded. Logged in, a load that is not a move between
    // lobby modes starts the network time sync; offline, the start time is forced from
    // the game timer.
    // ------------------------------------------------------------------------------------
    void StateManager::MarkedManLoaded(const BrnGameState::GameStateModuleIO::MarkedManLoadedAction* lpMarkedManLoadedAction)
    {
        CGS_ASSERT_AT(mpNetworkManager,
            "mpNetworkManager", CGS_ARTIST_FILE, 3925 /* ARTIST 0x825494C0 */);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface(),
            "mpNetworkManager->GetServerInterface()",
                CGS_ARTIST_FILE, 3926 /* ARTIST 0x825494E8 */);

        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetConnectionComponent(),
            "mpNetworkManager->GetServerInterface()->GetConnectionComponent()",
                CGS_ARTIST_FILE, 3927 /* ARTIST 0x82549514 */);


        if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
        {
            if (!lpMarkedManLoadedAction->mbMovingBetweenLobbyModes)
            {
                CGS_ASSERT_AT(!GsmIO::IsShowtimeGameMode(lpMarkedManLoadedAction->meGameMode),
                    "!GsmIO::IsShowtimeGameMode(lpMarkedManLoadedAction->meGameMode)",
                        CGS_ARTIST_FILE, 3935 /* ARTIST 0x8254957C */);


                mpNetworkManager->GetStartTimeManager()->StartSyncingTime(
                    lpMarkedManLoadedAction->meGameMode == GsmIO::E_MODE_ONLINE_FREE_BURN_LOBBY);
                meState = E_STATE_SYNC_TIME;
            }
        }
        else
        {
            mpNetworkManager->GetStartTimeManager()->ForceStartTime(mpNetworkManager->GetTimerStatus());
            meState = E_STATE_SYNC_TIME;
        }
    }

    // ------------------------------------------------------------------------------------
    // The round's post-processing is done: tell the manager the round is over, wait for
    // the next game-mode start, forget every player's marked man and stop host migration
    // for the rest of the game.
    // ------------------------------------------------------------------------------------
    void StateManager::PostRoundProcessingFinished()
    {
        mpNetworkManager->OnRoundFinish();
        meState = E_STATE_WAIT_GAME_MODE_START;

        NetworkPlayerID lPlayerID = CgsNetwork::KI_INVALID_PLAYER_ID;
        while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                   &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            PlayerMenuData* lpMenuData =
                static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
            CGS_ASSERT_AT(lpMenuData,
                "lpMenuData", CGS_ARTIST_FILE, 3663 /* ARTIST 0x82549208 */);

            lpMenuData->mMarkedManID = CgsNetwork::KI_INVALID_PLAYER_ID;
        }

        if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame())
        {
            mpNetworkManager->GetHostMigrationManager()->Disable(
                mpNetworkManager->GetServerInterface()->GetGameComponent()->GetHostPlayerID(),
                mpNetworkManager->GetTimerStatus(),
                static_cast<u16>(mpNetworkManager->GetCurrentFrame() % 0xFFFFu));
        }
    }

    // ------------------------------------------------------------------------------------
    // The game's post-processing is done. Still in the game: stop host migration, clear
    // every player's car choice and camera state and fall back into the freeburn lobby.
    // Out of the game: leave (suspending if logged in) and, outside the lobby modes, put
    // the local player back in the freeburn car. Either way tell the game side and drop
    // the cached network player ids.
    // ------------------------------------------------------------------------------------
    void StateManager::PostGameProcessingFinished()
    {
        BrnNetworkModuleIO::NetworkOutPostGameProcessingFinished lPostGameProcessingFinished;

        mpNetworkManager->OnGameFinish();
        meState = E_STATE_COUNT;

        if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame())
        {
            mpNetworkManager->GetHostMigrationManager()->Disable(
                mpNetworkManager->GetServerInterface()->GetGameComponent()->GetHostPlayerID(),
                mpNetworkManager->GetTimerStatus(),
                static_cast<u16>(mpNetworkManager->GetCurrentFrame() % 0xFFFFu));

            NetworkPlayerID lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
            while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                       &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
            {
                PlayerMenuData* lpMenuData =
                    static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
                CGS_ASSERT_AT(lpMenuData,
                    "lpMenuData",
                    CGS_ARTIST_FILE, 3730 /* ARTIST 0x8256ECC8 */);

                lpMenuData->mCarId               = 0;
                lpMenuData->mWheelId             = 0;
                lpMenuData->mu16CarColourIndex   = PlayerMenuData::KU_INVALID_COLOUR_INDEX;
                lpMenuData->mu16PaintFinishIndex = PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX;
                lpMenuData->meCameraStatus       = E_CAMERA_STATUS_NONE;
            }

            StartFreeBurnLobbyGameMode(false, true, false, false);
            lPostGameProcessingFinished.mbIsStillInGame = true;
        }
        else
        {
            if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
            {
                SuspendToLeaveGame(E_LEFT_GAME_REASON_LEFT, CgsNetwork::E_KICKREASON_COUNT);
            }

            CGS_ASSERT_AT(mpNetworkModule,
                "mpNetworkModule",
                CGS_ARTIST_FILE, 3755 /* ARTIST 0x8256ED74 */);
            CGS_ASSERT_AT(mpNetworkModule->GetGameStateToNetworkInterface(),
                "mpNetworkModule->GetGameStateToNetworkInterface()",
                CGS_ARTIST_FILE, 3756 /* ARTIST 0x8256EDA0 */);

            const GsmIO::EGameModeType leGameMode =
                mpNetworkModule->GetGameStateToNetworkInterface()->GetCurrentGameMode();
            // ARTIST 0x8256EDB8-0x8256EDD8 preserves the car in the lobby and online showtime.
            const bool lbInOnlineLobby = GsmIO::IsOnlineFreeBurnLobby(leGameMode);
            if (!lbInOnlineLobby)
            {
                GsmIO::ChangePlayerCarEvent lChangeCarEvent;
                lChangeCarEvent.mCarModelId         = mpNetworkManager->GetFreeBurnCarID();
                lChangeCarEvent.mWheelModelId       = mpNetworkManager->GetFreeBurnWheelID();
                lChangeCarEvent.mbResetPlayerCamera = false;
                lChangeCarEvent.mbKeepResetSection  = true;
                GsmIO::GameEventQueue* lpGameEventQueue = mpNetworkModule->GetGameEventQueue();
                lpGameEventQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lChangeCarEvent),
                                           GsmIO::E_EVENT_CHANGE_PLAYER_CAR,
                                           static_cast<s32>(sizeof(lChangeCarEvent)));
            }

            lPostGameProcessingFinished.mbIsStillInGame = false;
        }

        BrnNetworkModuleIO::NetworkEventQueue* lpNetworkEventQueue = mpNetworkModule->GetNetworkEventQueue();
        lpNetworkEventQueue->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lPostGameProcessingFinished),
            lPostGameProcessingFinished.GetEventType(), static_cast<s32>(sizeof(lPostGameProcessingFinished)));
        mpNetworkModule->ClearCachedNetworkPlayerIDsAtGameEnd();
    }

    // ------------------------------------------------------------------------------------
    // An invite arrived. In car or team selection the game is ended (and left) first. Idle,
    // any running game search is cancelled once the games component is free, then the
    // manager waits for the component to settle; once it has, the game state is told the
    // network side is ready for the invite.
    // ------------------------------------------------------------------------------------
    void StateManager::PrepareForInvite()
    {
        if (meState == E_STATE_WAIT_CAR_SELECT || meState == E_STATE_WAIT_TEAM_SELECTION)
        {
            StartEndOfGame(true, true);
            mpNetworkModule->GetNetworkManager()->SetRound(-1);
        }
        else if (meState == E_STATE_COUNT)
        {
            if (!mpNetworkManager->GetServerInterface()->NativeServerInterface::IsSuspended()
                && mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
            {
                if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                        CgsNetwork::E_COMPONENTS_GAMES) != CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
                {
                    return;
                }
                mpNetworkManager->GetServerInterface()->GetGameComponent()->CancelSearchForGames();
            }
            meState = E_STATE_PREPARING_FOR_INVITE;
        }
        else if (meState == E_STATE_PREPARING_FOR_INVITE)
        {
            if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                    CgsNetwork::E_COMPONENTS_GAMES) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
            {
                GsmIO::PreparedForInviteEvent lPreparedForInviteEvent;
                lPreparedForInviteEvent.meModulePreparedForInvite = KI_MODULE_PREPARED_FOR_INVITE_NETWORK;
                mpNetworkModule->GetGameEventQueue()->AddGameEvent(lPreparedForInviteEvent);
                meState = E_STATE_PREPARED_FOR_INVITE;
            }
        }
    }

    // ------------------------------------------------------------------------------------
    // Join the game session lpcSessionID (an accepted invite): start the join through the
    // matchmaking manager and tell the GUI a join is under way.
    // ------------------------------------------------------------------------------------
    void StateManager::JoinGameSession(char* lpcSessionID)
    {
        BrnNetworkModuleIO::NetworkOutJoiningGameEvent lJoiningGameEvent;
        GameParams                                     lGameParams;

        mbForceStartFreeburnLobby = false;

        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn(),
            "mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn()",
            CGS_ARTIST_FILE, 3109 /* ARTIST 0x82573004 */);

        lGameParams.Prepare();
        lGameParams.SetSession(lpcSessionID);
        mpNetworkManager->GetMatchMakingManager()->JoinGame(&lGameParams, true, JoinGameFinishedCallback, this);

        mpNetworkModule->GetNetworkEventQueue()->AddEvent(lJoiningGameEvent);
        meState = E_STATE_WAIT_MATCHMAKING;
    }

    // ------------------------------------------------------------------------------------
    // Create a game from the GUI's options: an 8-player fixed game named after the local
    // player, at the local player's rank and locality, then hand it to matchmaking (which
    // leaves the current game first when there is one) and publish the chosen routes.
    // ------------------------------------------------------------------------------------
    void StateManager::CreateGame(const BrnGui::GuiEventNetworkCreateGame* lpGameParamsEvent, bool lbCreatedFromMenus)
    {
        GameParams     lGameParams;
        PlayerInfoData lPlayerInfo;

        mbForceStartFreeburnLobby = false;

        lGameParams.Prepare();
        lPlayerInfo.Prepare();
        mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);

        lGameParams.SetName(lPlayerInfo.GetName());
        // ARTIST 0x82572DD8..0x82572DF0: the minimum is stored (0x224) before the maximum (0x228).
        lGameParams.SetMinPlayers(KI_CREATE_GAME_MIN_PLAYERS);
        lGameParams.SetMaxPlayers(KI_CREATE_GAME_MAX_PLAYERS);
        lGameParams.SetTimeLimit(lpGameParamsEvent->miTimeLimit);
        lGameParams.SetRagerVehicleLevelLimit(0);
        lGameParams.SetFixedGame(true);
        lGameParams.SetSkillLevel(static_cast<u32>(lPlayerInfo.GetRank()));
        lGameParams.SetInfiniteBoost(lpGameParamsEvent->mbInfiniteBoost);
        lGameParams.SetNumberRounds(lpGameParamsEvent->miNumRounds);
        lGameParams.SetVehicleLevelLimit(lpGameParamsEvent->miVehicleClass);
        lGameParams.SetRankedGame(lpGameParamsEvent->mbRanked);
        lGameParams.SetSecurity(lpGameParamsEvent->meSecurity);
        lGameParams.SetGameMode(lpGameParamsEvent->meGameMode);
        lGameParams.SetTrafficOn(lpGameParamsEvent->mbTrafficOn);
        lGameParams.SetTrafficCheckingOn(lpGameParamsEvent->mbTrafficCheckingOn);
        lGameParams.SetBoostType(lpGameParamsEvent->meBoostType);
        lGameParams.SetNumRunnerCrashes(lpGameParamsEvent->miNumRunnerCrashes);
        lGameParams.SetVehicleChoice(lpGameParamsEvent->meVehicleChoice);
        lGameParams.SetLocality(lPlayerInfo.GetLocality());

        mpNetworkManager->GetMatchMakingManager()->CreateGame(&lGameParams, CreateGameFinishedCallback, this);

        mpNetworkManager->GetSelectedRoutesManager()->SetRouteData(
            lpGameParamsEvent->miNumRounds, lpGameParamsEvent->maEvents,
            static_cast<GsmIO::EGameModeType>(lpGameParamsEvent->meGameMode));

        mbCreatedFromMenus = lbCreatedFromMenus;
        meState            = E_STATE_WAIT_MATCHMAKING;
    }

    // ------------------------------------------------------------------------------------
    // The host changed the game's options: re-apply them over the current game parameters
    // (with the local player's rank and locality), set the session flags a closed game
    // needs, push the parameters to the server and publish the chosen routes.
    // ------------------------------------------------------------------------------------
    void StateManager::ModifyGame(const BrnGui::GuiEventNetworkGameParams* lpGameParamsEvent)
    {
        GameParams     lGameParams;
        PlayerInfoData lPlayerInfo;

        lGameParams.Prepare();
        lPlayerInfo.Prepare();
        mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);
        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

        lGameParams.SetSkillLevel(static_cast<u32>(lPlayerInfo.GetRank()));
        lGameParams.SetInfiniteBoost(lpGameParamsEvent->mbInfiniteBoost);
        lGameParams.SetNumberRounds(lpGameParamsEvent->miNumRounds);
        lGameParams.SetVehicleLevelLimit(lpGameParamsEvent->miVehicleClass);
        lGameParams.SetSecurity(lpGameParamsEvent->meSecurity);
        lGameParams.SetGameMode(lpGameParamsEvent->meGameMode);
        lGameParams.SetTrafficOn(lpGameParamsEvent->mbTrafficOn);
        lGameParams.SetTrafficCheckingOn(lpGameParamsEvent->mbTrafficCheckingOn);
        lGameParams.SetBoostType(lpGameParamsEvent->meBoostType);
        lGameParams.SetNumRunnerCrashes(lpGameParamsEvent->miNumRunnerCrashes);
        lGameParams.SetVehicleChoice(lpGameParamsEvent->meVehicleChoice);
        lGameParams.SetTimeLimit(lpGameParamsEvent->miTimeLimit);
        lGameParams.SetLocality(lPlayerInfo.GetLocality());

        // One call per arm (X360-only code, absent from the PS3 DWARF): ARTIST 0x825693F4 loads the
        // games component above the branch, the two arms' identical prefix hoisted.
        if (lGameParams.Security() == KI_GAME_SECURITY_CLOSED)
        {
            static_cast<CgsNetwork::ServerInterfaceGamesX360*>(mpNetworkManager->GetServerInterface()->GetGameComponent())
                ->SetSessionFlags(KI_SESSION_FLAGS_CLOSED_GAME);
        }
        else
        {
            static_cast<CgsNetwork::ServerInterfaceGamesX360*>(mpNetworkManager->GetServerInterface()->GetGameComponent())
                ->SetSessionFlags(KI_SESSION_FLAGS_OPEN_GAME);
        }
        mpNetworkManager->GetServerInterface()->GetGameComponent()->UpdateGameParameters(&lGameParams);

        mpNetworkManager->GetSelectedRoutesManager()->SetRouteData(
            lpGameParamsEvent->miNumRounds, lpGameParamsEvent->maEvents,
            static_cast<GsmIO::EGameModeType>(lpGameParamsEvent->meGameMode));

        meState = E_STATE_WAIT_MODIFY_GAME;
    }

    // ------------------------------------------------------------------------------------
    // The launch went through: build the start-game event from the game parameters and
    // every finalised player's menu choices (a player with no car, wheel, colour or paint
    // takes the first player's), remember each player's XUID, send it with the first
    // round's route, set the round counter and let the host record the game in telemetry.
    // ------------------------------------------------------------------------------------
    void StateManager::StartGameMode()
    {
        PlayerParams                 lPlayerParams;
        GameParams                   lGameParams;
        PlayerMenuData*              lpMenuData;
        PlayerMenuData*              lpHostMenuData;
        CgsID                        lFirstCarID                  = 0;
        CgsID                        lFirstWheelID                = 0;
        GsmIO::StartNetworkGameEvent lEvent;
        s32                          liGridPosition;
        f32                          lfTimeLimit;
        u16                          lu16FirstCarColourIndex      = PlayerMenuData::KU_INVALID_COLOUR_INDEX;
        u16                          lu16FirstCarPaintFinishIndex = PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX;
        u64                          lu64XUID;

        // Console only: DWARF (PS3) has no XUID table, so no name for this index. A while loop leaves
        // StartNetworkGameEvent::Clear a call, as ARTIST has it at 0x8256EEFC.
        s32 liSlot = 0;
        while (liSlot < CurrentPlayerXUIDs::KI_NUM_SLOTS)
        {
            mCurrentPlayerXUIDs.maSlots[liSlot].miPlayerId = CurrentPlayerXUIDs::KI_FREE_SLOT;
            memset(&mCurrentPlayerXUIDs.maSlots[liSlot].mu64XUID, 0, sizeof(mCurrentPlayerXUIDs.maSlots[liSlot].mu64XUID));
            ++liSlot;
        }

        lGameParams.Prepare();
        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);

        lEvent.Clear();
        lEvent.meGameMode          = static_cast<GsmIO::EGameModeType>(lGameParams.GameMode());
        lEvent.muRandomSeedForGame = lGameParams.GetRandomSeed();
        lEvent.miNumRaceCars       = mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(
            CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED);
        lEvent.miNumRounds         = lGameParams.NumberRounds();

        lfTimeLimit = static_cast<f32>((lGameParams.TimeLimit() + 1) * KI_TIME_INCREMENTS);
        CGS_ASSERT_AT(lfTimeLimit >= KF_TIME_MIN, "lfTimeLimit >= KF_TIME_MIN", CGS_ARTIST_FILE, 4298);
        CGS_ASSERT_AT(lfTimeLimit <= KF_TIME_MAX, "lfTimeLimit <= KF_TIME_MAX", CGS_ARTIST_FILE, 4299);

        // PS3 line 4148: the minutes become seconds in lfTimeLimit itself (fmuls into its own register);
        // the factor is the pooled literal 60.0f (ARTIST 0x82004C6C, lfs at 0x8256F020).
        lfTimeLimit *= 60.0f;
        lEvent.SetGameData(lGameParams.IsRankedGame(), lGameParams.IsTrafficOn(), lGameParams.InfiniteBoost(),
                           lGameParams.IsTrafficCheckingOn(), lGameParams.BoostType(), lGameParams.NumRunnerCrashes(),
                           lfTimeLimit);

        // DWARF declares these two here (BrnNetworkStateManager.cpp:4159 / :4160), after SetGameData.
        NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        NetworkPlayerID lPlayerID      = CgsNetwork::K_INVALID_PLAYER_ID;
        mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID);
        lEvent.SetLocalNetworkPlayerID(lLocalPlayerID);

        lPlayerID      = mpNetworkManager->GetPlayerManager()->GetHostPlayerID();
        lpHostMenuData = static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));
        CGS_ASSERT_AT(lpHostMenuData, "lpHostMenuData", CGS_ARTIST_FILE, 4321);

        // Pick the first choice made for each of car, wheel, colour and paint, and note every
        // player's XUID on the way.
        lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                   &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            lPlayerParams.Prepare();
            mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(lPlayerID,
                                                                                                    &lPlayerParams);
            lpMenuData = static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));

            static_cast<CgsNetwork::ServerInterfaceGamesX360*>(mpNetworkManager->GetServerInterface()->GetGameComponent())
                ->GetPlayerXUIDByID(lPlayerID, &lu64XUID);
            mCurrentPlayerXUIDs.SetXUID(lPlayerID, lu64XUID);

            if (lFirstCarID == 0 && lpMenuData->mCarId != 0)
            {
                lFirstCarID = lpMenuData->mCarId;
            }
            if (lFirstWheelID == 0 && lpMenuData->mWheelId != 0)
            {
                lFirstWheelID = lpMenuData->mWheelId;
            }
            if (lu16FirstCarColourIndex == PlayerMenuData::KU_INVALID_COLOUR_INDEX
                && lpMenuData->mu16CarColourIndex != PlayerMenuData::KU_INVALID_COLOUR_INDEX)
            {
                lu16FirstCarColourIndex = lpMenuData->mu16CarColourIndex;
            }
            if (lu16FirstCarPaintFinishIndex == PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX
                && lpMenuData->mu16PaintFinishIndex != PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX)
            {
                lu16FirstCarPaintFinishIndex = lpMenuData->mu16PaintFinishIndex;
            }

            // The console stops once car, wheel and paint are known (the colour is not tested).
            if (lFirstCarID != 0 && lFirstWheelID != 0
                && lu16FirstCarPaintFinishIndex != PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX)
            {
                break;
            }
        }

        CGS_ASSERT_AT((lFirstCarID != 0), "(lFirstCarID != 0)", CGS_ARTIST_FILE, 4368);

        // Fill the gaps from the first choices and put every player on the grid in turn.
        lPlayerID      = CgsNetwork::K_INVALID_PLAYER_ID;
        liGridPosition = 0;
        while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(
                   &lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            lPlayerParams.Prepare();
            mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(lPlayerID,
                                                                                                    &lPlayerParams);
            lpMenuData = static_cast<PlayerMenuData*>(mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lPlayerID));

            if (lpMenuData->mCarId == 0)
            {
                lpMenuData->mCarId = lFirstCarID;
            }
            if (lpMenuData->mWheelId == 0)
            {
                lpMenuData->mWheelId = lFirstWheelID;
            }
            if (lpMenuData->mu16CarColourIndex == PlayerMenuData::KU_INVALID_COLOUR_INDEX)
            {
                lpMenuData->mu16CarColourIndex = lu16FirstCarColourIndex;
            }
            if (lpMenuData->mu16PaintFinishIndex == PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX)
            {
                lpMenuData->mu16PaintFinishIndex = lu16FirstCarPaintFinishIndex;
            }

            CGS_ASSERT_STREAM_AT(lpMenuData->mu16CarColourIndex != PlayerMenuData::KU_INVALID_COLOUR_INDEX,
                "Invalid car colour index\n", CGS_ARTIST_FILE, 4399);
            CGS_ASSERT_STREAM_AT(lpMenuData->mu16PaintFinishIndex != PlayerMenuData::KU_INVALID_PAINT_FINISH_INDEX,
                "Invalid paint palette index\n", CGS_ARTIST_FILE, 4400);

            lEvent.SetPlayerData(liGridPosition, lPlayerID, lpMenuData->mCarId, lpMenuData->mWheelId,
                                 lpMenuData->mu16CarColourIndex, lpMenuData->mu16PaintFinishIndex,
                                 lpMenuData->mfUnknown48, lPlayerParams.GetPlayerTeam(),
                                 mpNetworkManager->GetPlayerManager()->GetHostPlayerID() == lPlayerID,
                                 lPlayerParams.HasFever());
            ++liGridPosition;
        }

        mpNetworkModule->GetGameEventQueue()->AddGameEvent(lEvent);

        SendStartNextRoundMessage(0);

        if (GsmIO::IsOnlineFreeBurnLobby(lEvent.meGameMode))
        {
            mpNetworkModule->GetNetworkManager()->SetRound(-1);
        }
        else
        {
            mpNetworkModule->GetNetworkManager()->SetRound(0);
        }

        lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lPlayerID);
        CGS_ASSERT_AT(lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 4431);

        if (mpNetworkManager->GetPlayerManager()->GetHostPlayerID() == lPlayerID)
        {
            mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_HOST_PLAYERS_IN_GAME, lEvent.miNumRaceCars);
            mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_HOST_NUMBER_OF_ROUNDS, lEvent.miNumRounds);
            if (lEvent.mbIsRanked)
            {
                mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_HOST_IS_RANKED, "true");
            }
            else
            {
                mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_HOST_IS_RANKED, "false");
            }
        }
    }

    // ------------------------------------------------------------------------------------
    // Tell the game state to start round liRoundIndex: copy that round's route (landmarks
    // and traffic-light trigger) into a start-round event. The host also records the
    // round's event id in telemetry.
    // ------------------------------------------------------------------------------------
    void StateManager::SendStartNextRoundMessage(s32 liRoundIndex)
    {
        GsmIO::StartNetworkRoundEvent lEvent;
        GsmIO::SpecificGameModeEventInterface::Event laEvents[GsmIO::KU_MAX_ONLINE_ROUNDS_IN_MODE];
        NetworkPlayerID lPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;

        mpNetworkManager->GetSelectedRoutesManager()->GetRouteData(laEvents);

        lEvent.miNumLandmarksInRound = laEvents[liRoundIndex].GetNumLandmarks();
        lEvent.mLightTriggerID       = laEvents[liRoundIndex].GetTrafficLightTriggerId();
        for (s32 liLandmarkIndex = 0; liLandmarkIndex < lEvent.miNumLandmarksInRound; ++liLandmarkIndex)
        {
            lEvent.maLandmarks[liLandmarkIndex] = laEvents[liRoundIndex].GetLandmark(liLandmarkIndex);
        }

        mpNetworkModule->GetGameEventQueue()->AddGameEvent(lEvent);

        mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lPlayerID);
        CGS_ASSERT_AT(lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 4481 /* ARTIST 0x82569F88 */);

        if (mpNetworkManager->GetPlayerManager()->GetHostPlayerID() == lPlayerID)
        {
            mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_HOST_TRACKID,
                                                    laEvents[liRoundIndex].GetEventID());
        }
    }

    // ------------------------------------------------------------------------------------
    // Drain the frame's event queues: GUI events, then game-state actions, then network
    // events, checking between each that no memory was allocated.
    // ------------------------------------------------------------------------------------
    void StateManager::UpdateEvents(const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput)
    {
        u32 luMemory = BrnResource::GetAvailableMemory();
        BRN_RESOURCE_MEMORY_CHECK_AT(luMemory, CGS_ARTIST_FILE, 387);

        ProcessGuiEvents(lpInput->GetGuiEventQueue());
        BRN_RESOURCE_MEMORY_CHECK_AT(luMemory, CGS_ARTIST_FILE, 391);

        ProcessGameStateActions(lpInput->GetGameActionQueue());
        BRN_RESOURCE_MEMORY_CHECK_AT(luMemory, CGS_ARTIST_FILE, 393);

        ProcessNetworkEvents(lpInput->GetNetworkEventQueue());
        BRN_RESOURCE_MEMORY_CHECK_AT(luMemory, CGS_ARTIST_FILE, 395);
    }

    // ------------------------------------------------------------------------------------
    // ProcessGuiEvents
    //
    // Walk the frame's GUI out-events and act on the network ones: suspension, the login
    // questions, leaving / launching / joining / creating / modifying games, the game-room
    // player options, stats and picture requests, news and terms-of-service, the splash
    // screen and the connect request.
    //
    void StateManager::ProcessGuiEvents(const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue)
    {
        const CgsModule::Event* lpEvent;
        s32                     liEventSize;
        s32                     liEventId;

        for (liEventId = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize); lpEvent != 0;
             liEventId = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            // ARTIST 0x82577F5C..0x82578150: the switch is on the queue's event id itself (cmpwi r3,0xfc /
            // 0xd.. jump tables) and every arm reads its record straight from lpEvent (r25); there is no
            // channel-40 header unwrapping (the PC GUI module's wrapped records are absent from the image).
            switch (liEventId)
            {
            case KI_GUI_EVENT_NETWORK_CONNECT:
                HandleConnectEvent(static_cast<const BrnGui::GuiEventNetworkConnect*>(lpEvent));
                break;

            case KI_GUI_EVENT_NETWORK_SUSPENSION:
            {
                // DWARF BrnNetworkStateManager.cpp:917. ARTIST 0x82578510: r25 (lpEvent) points at the
                // four-byte payload and lwz reads the suspension type at +0.
                const CgsGui::GuiEventNetworkSuspension* lpSuspensionEvent =
                    reinterpret_cast<const CgsGui::GuiEventNetworkSuspension*>(lpEvent);

                switch (lpSuspensionEvent->meSuspensionType)
                {
                case CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND:
                    if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn()
                        && !mpNetworkManager->GetLoginManager()->IsSigningIn()
                        && !mpNetworkManager->GetSuspensionManager()->IsSuspending()
                        && !mpNetworkManager->GetServerInterface()->NativeServerInterface::IsSuspended()
                        && !mpNetworkManager->IsDoingFreeBurnLobby())
                    {
                        meState = E_STATE_WAIT_SUSPENSION;
                        // FLAG: Suspend is expanded inline here and both suspension types yield the
                        // same interface flags, so the type argument cannot be read back; OFFLINE is
                        // assumed (as in SuspendToLeaveGame).
                        mpNetworkManager->GetSuspensionManager()->Suspend(SuspensionManager::E_SUSPENSION_TYPE_OFFLINE,
                                                                          SuspensionFinishedCallback, this);
                    }
                    else if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn()
                             && !mpNetworkManager->GetLoginManager()->IsSigningIn()
                             && !mpNetworkManager->GetServerInterface()->NativeServerInterface::IsSuspended()
                             && !mpNetworkManager->IsDoingFreeBurnLobby())
                    {
                        // The suspension manager is busy: suspend once it goes idle.
                        meState = E_STATE_WAIT_SUSPENSION_IDLE_TO_SUSPEND;
                    }
                    else
                    {
                        // ARTIST 0x82578718..0x82578720: the network log channel.
                        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                            << "SUSPENDING: faied as either logging in, signing in or already suspended\n";
                    }
                    break;

                case CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_RESUME:
                    if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn()
                        && !mpNetworkManager->GetSuspensionManager()->IsSuspending()
                        && mpNetworkManager->GetServerInterface()->NativeServerInterface::IsSuspended())
                    {
                        meState = E_STATE_WAIT_SUSPENSION;
                        mpNetworkManager->GetSuspensionManager()->Resume(ResumeFinishedCallback, this);
                    }
                    break;

                default:
                    CGS_FAIL_AT("Invalid suspension type", CGS_ARTIST_FILE, 995);
                    break;
                }
                break;
            }

            case KI_GUI_EVENT_ANSWER_LOGIN_QUESTION:
            {
                const CgsGui::GuiEventAnswerLoginQuestion* lpAnswerQuestionEvent =
                    reinterpret_cast<const CgsGui::GuiEventAnswerLoginQuestion*>(lpEvent);

                // ARTIST 0x82578728..0x82578830: every arm loads mpNetworkManager (0x84(r31)) again and
                // passes &mLoginManager (+0x4db4) itself; arms sit in this order (0x82578768 create account,
                // 0x825787A0 share, 0x825787C8 open US account, 0x825787DC TOS, 0x825787F0 no agreement,
                // 0x82578804 sign in, 0x82578818 chat restriction).
                switch (lpAnswerQuestionEvent->meLoginQuestion)
                {
                case CgsGui::E_LOGIN_QUESTION_CREATE_ACCOUNT:
                    mpNetworkManager->GetLoginManager()->AnswerCreateAccount(lpAnswerQuestionEvent->mbAccept);
                    break;
                case CgsGui::E_LOGIN_QUESTION_SHARE:
                    mpNetworkManager->GetLoginManager()->AnswerShareInfo(lpAnswerQuestionEvent->mbAccept, lpAnswerQuestionEvent->mbAccept2);
                    break;
                case CgsGui::E_LOGIN_QUESTION_OPEN_US_ACCOUNT:
                    mpNetworkManager->GetLoginManager()->AnswerOpenUsAccount(lpAnswerQuestionEvent->mbAccept);
                    break;
                case CgsGui::E_LOGIN_QUESTION_TOS:
                    mpNetworkManager->GetLoginManager()->AnswerAgreeTOS(lpAnswerQuestionEvent->mbAccept);
                    break;
                case CgsGui::E_LOGIN_QUESTION_NO_AGREEMENT:
                    mpNetworkManager->GetLoginManager()->AnswerNoAgreement(lpAnswerQuestionEvent->mbAccept);
                    break;
                case CgsGui::E_LOGIN_QUESTION_SHOW_SIGN_IN:
                    mpNetworkManager->GetLoginManager()->AnswerSignIn(lpAnswerQuestionEvent->mbAccept);
                    break;
                case CgsGui::E_LOGIN_QUESTION_CHAT_RESTRICTION:
                    mpNetworkManager->GetLoginManager()->AnswerChatRestricted(lpAnswerQuestionEvent->mbAccept);
                    break;
                default:
                    CGS_FAIL_AT("Invalid login question", CGS_ARTIST_FILE, 1052);
                    break;
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_LEAVE_GAME:
            {
                // Leave the online game for an offline one, unless the game is locked or the
                // games component is busy.
                if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                        CgsNetwork::E_COMPONENTS_GAMES) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE
                    && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                    && !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameLocked())
                {
                    CgsGui::GuiEvent<KI_GUI_EVENT_NETWORK_LEAVING_GAME> lLeavingGameEvent;

                    mpNetworkManager->GetMatchMakingManager()->StartProcess(
                        MatchMakingManager::E_PROCESS_LEAVE_GAME, LeaveGameForOfflineGameFinishedCallback, this);
                    meState = E_STATE_WAIT_MATCHMAKING;
                    mpNetworkModule->AddOutputGuiEvent(lLeavingGameEvent);
                }
                else
                {
                    BrnGui::GuiEventNetworkLeavingGameFailed lLeavingGameFailedEvent;
                    mpNetworkModule->AddOutputGuiEvent(lLeavingGameFailedEvent);
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_LAUNCH:
            {
                if (meState != E_STATE_COUNT)
                {
                    break;
                }

                if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost())
                {
                    // The host launches once there are enough players, all connected, all with
                    // the routes, in enough teams and none still playing. Each refusal leaves the
                    // case by itself (ARTIST has one exit copy per test, 0x82578930..0x82578AFC).
                    GameParams                                lGameParams;
                    BrnNetworkModuleIO::NetworkOutLaunchEvent lNetworkLaunchEvent;
                    CgsGui::GuiEventNetworkLaunched           lLaunchedEvent;
                    s32                                       liPlayerIndex;
                    bool                                      lbPlayerStillPlaying = false;
                    PlayerParams                              lPlayerParams;

                    if (mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame() < 2)
                    {
                        SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_NOT_ENOUGH_PLAYERS);
                        mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);
                        break;
                    }
                    if (!mpNetworkManager->GetPlayersConnectionManager()->AreAllConnectionsSuccessful())
                    {
                        SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_STILL_CONNECTING);
                        mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);
                        break;
                    }
                    if (!mpNetworkManager->GetSelectedRoutesManager()->HaveAllPlayersReceivedRoutes())
                    {
                        SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_WAITING_FOR_ROUTES);
                        mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);
                        break;
                    }
                    if (!GameModeHasEnoughTeams())
                    {
                        SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_NOT_ENOUGH_TEAMS);
                        mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);
                        break;
                    }

                    // ARTIST 0x82578A70..0x82578AB4: tested at the top, as in GameModeHasEnoughTeams.
                    for (liPlayerIndex = 0;
                         (liPlayerIndex < mpNetworkManager->GetServerInterface()->GetGameComponent()->GetNumberPlayersInGame()) == true;
                         ++liPlayerIndex)
                    {
                        lPlayerParams.Prepare();
                        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByIndex(
                            liPlayerIndex, &lPlayerParams);
                        if (lPlayerParams.IsPlaying())
                        {
                            lbPlayerStillPlaying = true;
                            break;
                        }
                    }

                    if (lbPlayerStillPlaying)
                    {
                        SetPayloadWord(&lLaunchedEvent, KI_LAUNCHED_STATUS_STILL_PLAYING);
                        mpNetworkModule->AddOutputGuiEvent(lLaunchedEvent);
                        break;
                    }

                    lGameParams.Prepare();
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);
                    lNetworkLaunchEvent.meGameModeType = static_cast<GsmIO::EGameModeType>(lGameParams.GameMode());
                    lNetworkLaunchEvent.mHostPlayerID  = mpNetworkManager->GetPlayerManager()->GetHostPlayerID();
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkLaunchEvent);

                    mpNetworkManager->GetLaunchManager()->Start();
                    mpNetworkManager->OnGameLaunching();
                    meState = E_STATE_LAUNCHING;
                    mpNetworkManager->CaptureTelemetryEvent(E_TELEMETRY_NETWORK_GAME_STARTED, static_cast<const char*>(0));
                }
                else if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                             CgsNetwork::E_COMPONENTS_GAMES) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
                {
                    // A client toggles its ready flag.
                    PlayerParams    lPlayerParams;
                    NetworkPlayerID lLocalNetworkPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;

                    CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID),
                                  "mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID( &lLocalNetworkPlayerID )", CGS_ARTIST_FILE, 1162);
                    lPlayerParams.Prepare();
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(
                        lLocalNetworkPlayerID, &lPlayerParams);
                    lPlayerParams.SetReady(!lPlayerParams.IsReady());
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->UpdatePlayerParameters(
                        lLocalNetworkPlayerID, &lPlayerParams);
                    meState = E_STATE_WAIT_SERVER_INTERFACE_ACTION;
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_FORCE_LAUNCH:
            {
                GameParams                                lGameParams;
                BrnNetworkModuleIO::NetworkOutLaunchEvent lNetworkLaunchEvent;

                lGameParams.Prepare();
                mpNetworkManager->GetServerInterface()->GetGameComponent()->GetGameParameters(&lGameParams);
                lNetworkLaunchEvent.meGameModeType = static_cast<GsmIO::EGameModeType>(lGameParams.GameMode());
                lNetworkLaunchEvent.mHostPlayerID  = mpNetworkManager->GetPlayerManager()->GetHostPlayerID();
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(lNetworkLaunchEvent);

                mpNetworkManager->GetLaunchManager()->Start();
                mpNetworkManager->OnGameLaunching();
                meState = E_STATE_LAUNCHING;
                break;
            }

            case KI_GUI_EVENT_NETWORK_SELECTED_PLAYER_OPTION:
            {
                const BrnGui::GuiEventNetworkSelectedPlayerOption* lpSelectedPlayerOptionEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkSelectedPlayerOption*>(lpEvent);

                if (!(meState == E_STATE_COUNT || meState == E_STATE_SYNC_TIME || meState == E_STATE_RACING
                      || meState == E_STATE_WAIT_GAME_MODE_START))
                {
                    break;
                }
                // Once the round is syncing or racing nobody can be kicked.
                if ((meState == E_STATE_SYNC_TIME || meState == E_STATE_RACING)
                    && lpSelectedPlayerOptionEvent->meOptionSelected
                           == BrnGui::GuiEventNetworkSelectedPlayerOption::E_OPTION_SELECTED_KICK_PLAYER)
                {
                    break;
                }

                switch (lpSelectedPlayerOptionEvent->meOptionSelected)
                {
                case BrnGui::GuiEventNetworkSelectedPlayerOption::E_OPTION_SELECTED_KICK_PLAYER:
                {
                    // A player in our userset is kicked from the userset, anyone else from the game.
                    CgsNetwork::ServerInterfaceGames* lpGames = static_cast<CgsNetwork::ServerInterfaceGames*>(
                        mpNetworkManager->GetServerInterface()->NativeServerInterface::GetGameComponent());
                    CgsNetwork::ServerInterfaceUsersets* lpUsersets = static_cast<CgsNetwork::ServerInterfaceUsersets*>(
                        mpNetworkManager->GetServerInterface()->GetUsersetsComponent());

                    CGS_ASSERT_AT(lpGames, "lpGames", CGS_ARTIST_FILE, 1220);
                    CGS_ASSERT_AT(lpUsersets, "lpUsersets", CGS_ARTIST_FILE, 1221);

                    if (lpUsersets->IsPlayerInOurUserset(lpSelectedPlayerOptionEvent->mSelectedPlayerID))
                    {
                        if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                                CgsNetwork::E_COMPONENTS_USERSETS) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
                        {
                            lpUsersets->KickPlayerByID(lpSelectedPlayerOptionEvent->mSelectedPlayerID,
                                                       CgsNetwork::E_KICKREASON_HOSTKICK);
                        }
                    }
                    else if (mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                                 CgsNetwork::E_COMPONENTS_GAMES) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
                    {
                        lpGames->KickPlayerByID(lpSelectedPlayerOptionEvent->mSelectedPlayerID,
                                                CgsNetwork::E_KICKREASON_HOSTKICK, false);
                    }
                    break;
                }

                case BrnGui::GuiEventNetworkSelectedPlayerOption::E_OPTION_SELECTED_MARK_PLAYER:
                    if (!mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
                    {
                        // In the lobby the mark lives in the player parameters: marking the
                        // player already marked clears it.
                        PlayerParams    lLocalPlayerParams;
                        PlayerParams    lPlayerParams;
                        NetworkPlayerID lLocalNetworkPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;

                        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID),
                                      "mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID( &lLocalNetworkPlayerID )", CGS_ARTIST_FILE, 1250);
                        lLocalPlayerParams.Prepare();
                        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(
                            lLocalNetworkPlayerID, &lLocalPlayerParams);
                        lPlayerParams.Prepare();
                        mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(
                            lpSelectedPlayerOptionEvent->mSelectedPlayerID, &lPlayerParams);

                        if (lLocalPlayerParams.GetMarkedPlayerID() == lPlayerParams.GetID())
                        {
                            UpdateMarkedMan(CgsNetwork::K_INVALID_PLAYER_ID);
                        }
                        else
                        {
                            UpdateMarkedMan(lPlayerParams.GetID());
                        }
                    }
                    else if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
                    {
                        // In a game the mark lives in the local menu data and goes to everyone.
                        NetworkPlayerID lLocalNetworkPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                        PlayerMenuData* lpMenuData;

                        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID),
                                      "mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID( &lLocalNetworkPlayerID )", CGS_ARTIST_FILE, 1274);
                        lpMenuData = static_cast<PlayerMenuData*>(
                            mpNetworkManager->GetPlayerManager()->GetMenuDataByID(lLocalNetworkPlayerID));
                        CGS_ASSERT_AT(lpMenuData, "lpMenuData", CGS_ARTIST_FILE, 1276);

                        if (lpMenuData->mMarkedManID == lpSelectedPlayerOptionEvent->mSelectedPlayerID)
                        {
                            lpMenuData->mMarkedManID = CgsNetwork::K_INVALID_PLAYER_ID;
                        }
                        else
                        {
                            lpMenuData->mMarkedManID = lpSelectedPlayerOptionEvent->mSelectedPlayerID;
                        }
                        mpNetworkManager->GetMarkedManManager()->SendMarkedManDataToAll(false);
                    }
                    break;

                case BrnGui::GuiEventNetworkSelectedPlayerOption::E_OPTION_SELECTED_SUBMIT_REVIEW:
                {
                    u64 lu64XUID;
                    if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                        && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsPlayerInGame(
                               lpSelectedPlayerOptionEvent->mSelectedPlayerID))
                    {
                        static_cast<CgsNetwork::ServerInterfaceGamesX360*>(
                            mpNetworkManager->GetServerInterface()->GetGameComponent())
                            ->GetPlayerXUIDByID(lpSelectedPlayerOptionEvent->mSelectedPlayerID, &lu64XUID);
                    }
                    else
                    {
                        mCurrentPlayerXUIDs.GetXUID(lpSelectedPlayerOptionEvent->mSelectedPlayerID, &lu64XUID);
                    }
                    XShowPlayerReviewUI(static_cast<u32>(mpNetworkManager->GetActiveControllerPort()), lu64XUID);
                    break;
                }

                case BrnGui::GuiEventNetworkSelectedPlayerOption::E_OPTION_SELECTED_VIEW_GAMERCARD:
                {
                    u64 lu64XUID;
                    if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                        && mpNetworkManager->GetServerInterface()->GetGameComponent()->IsPlayerInGame(
                               lpSelectedPlayerOptionEvent->mSelectedPlayerID))
                    {
                        static_cast<CgsNetwork::ServerInterfaceGamesX360*>(
                            mpNetworkManager->GetServerInterface()->GetGameComponent())
                            ->GetPlayerXUIDByID(lpSelectedPlayerOptionEvent->mSelectedPlayerID, &lu64XUID);
                    }
                    else
                    {
                        mCurrentPlayerXUIDs.GetXUID(lpSelectedPlayerOptionEvent->mSelectedPlayerID, &lu64XUID);
                    }
                    XShowGamerCardUI(static_cast<u32>(mpNetworkManager->GetActiveControllerPort()), lu64XUID);
                    break;
                }

                default:
                    CGS_FAIL_AT("Invalid player option", CGS_ARTIST_FILE, 1333);
                    break;
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_HIGHLIGHTED_PLAYER:
            {
                // Watch the highlighted player's camera and show their stats.
                const BrnGui::GuiEventNetworkHighlightedPlayer* lpHighlightedPlayerEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkHighlightedPlayer*>(lpEvent);

                mpNetworkManager->GetCamera()->RequestFeed(lpHighlightedPlayerEvent->mPlayerID);
                mpNetworkManager->OutputPlayerStatsToGui(lpHighlightedPlayerEvent->mPlayerID);
                break;
            }

            case KI_GUI_EVENT_NETWORK_REQUEST_LOCAL_STATS:
            {
                if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
                {
                    PlayerInfoData lPlayerInfo;

                    lPlayerInfo.Prepare();
                    mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);
                    mpNetworkManager->OutputPlayerStatsToGui(lPlayerInfo.GetID());
                }
                else
                {
                    // Offline: show the stats cached for the local player, if they are current.
                    const NetworkPlayerStats* lpPlayerStats = mpNetworkManager->GetStatsManager()->GetLocalPlayerStats();
                    if (lpPlayerStats != 0 && lpPlayerStats->GetStatus() == NetworkPlayerStats::E_STATS_AGE_CURRENT)
                    {
                        BrnGui::GuiEventNetworkPlayerStats lPlayerStatsEvent;
                        const char* lpcPlayerName = lpPlayerStats->GetName();

                        CgsCore::StrnCpy(lPlayerStatsEvent.macPlayerName, lpcPlayerName,
                                         sizeof(lPlayerStatsEvent.macPlayerName));
                        lPlayerStatsEvent.mPlayerID = 0;
                        static_cast<NetworkPlayerStats&>(lPlayerStatsEvent) = *lpPlayerStats;
                        lPlayerStatsEvent.miWorldRank = 0;
                        mpNetworkModule->AddOutputGuiEvent(lPlayerStatsEvent);
                    }
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_QUIT_PLAYING:
            {
                // ARTIST 0x82579100..0x82579108: the network log channel, before the event is queued.
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "***** NetworkManager got a E_GUI_NETWORK_QUIT_PLAYING_EVENT - SO SEND PlayerExitedModeEvent\n";
                GsmIO::PlayerExitedModeEvent lPlayerExitedModeEvent;
                mpNetworkModule->GetGameEventQueue()->AddGameEvent(lPlayerExitedModeEvent);
                break;
            }

            case KI_GUI_EVENT_NETWORK_QUICK_MATCH:
            {
                const BrnGui::GuiEventNetworkQuickMatch* lpQuickMatchEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkQuickMatch*>(lpEvent);

                mbForceStartFreeburnLobby = false;
                mpNetworkManager->GetMatchMakingManager()->QuickJoinGame(
                    lpQuickMatchEvent->mbRanked, lpQuickMatchEvent->mbFreeburn, QuickJoinFinishedCallback, this);
                meState = E_STATE_WAIT_MATCHMAKING;
                break;
            }

            case KI_GUI_EVENT_NETWORK_CUSTOM_MATCH_SEARCH:
            {
                // Search for games matching the GUI's filters at the local player's rank.
                const BrnGui::GuiEventNetworkCustomMatchSearch* lpCustomMatchSearchEvent =
                    static_cast<const BrnGui::GuiEventNetworkCustomMatchSearch*>(lpEvent);
                GameSearchParams lSearchParams;
                PlayerParams     lPlayerParams;
                PlayerInfoData   lPlayerInfo;

                lPlayerParams.Prepare();
                lPlayerInfo.Prepare();
                mpNetworkManager->GetServerInterface()->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lPlayerInfo);

                lSearchParams.Prepare(lpCustomMatchSearchEvent->meGameMode, E_GAMESTATE_WAITING_FOR_PLAYERS,
                                      static_cast<u32>(lPlayerInfo.GetRank()),
                                      lpCustomMatchSearchEvent->meSearchOpponentTypes,
                                      lpCustomMatchSearchEvent->mbRanked, lpCustomMatchSearchEvent->mbFreeburn,
                                      KU_SEARCH_REQUIRED_SLOTS, lPlayerParams.GetFirewallSettings(),
                                      mpNetworkManager, KU_SEARCH_FIELD_29C);
                lSearchParams.SetReturnPlayers(true);

                mpNetworkManager->GetMatchMakingManager()->SearchForGames(&lSearchParams, SearchFinishedCallback, this);
                meState = E_STATE_WAIT_MATCHMAKING;
                break;
            }

            case KI_GUI_EVENT_NETWORK_CANCEL_SEARCH:
                if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
                {
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->CancelSearchForGames();
                }
                break;

            case KI_GUI_EVENT_NETWORK_CUSTOM_MATCH_JOIN:
            {
                // Join one of the games the last search found.
                const BrnGui::GuiEventNetworkCustomMatchJoin* lpCustomMatchJoinEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkCustomMatchJoin*>(lpEvent);
                GameParams lGameParams;

                lGameParams.Prepare();
                mpNetworkManager->GetServerInterface()->GetGameComponent()->GetFoundGame(
                    lpCustomMatchJoinEvent->miGameIndex, &lGameParams);
                mpNetworkManager->GetServerInterface()->GetGameComponent()->CancelSearchForGames();

                mbForceStartFreeburnLobby = false;
                mpNetworkManager->GetMatchMakingManager()->JoinGame(&lGameParams, false, JoinGameFinishedCallback, this);
                meState = E_STATE_WAIT_MATCHMAKING;
                break;
            }

            case KI_GUI_EVENT_NETWORK_CREATE_GAME:
            {
                const BrnGui::GuiEventNetworkCreateGame* lpGameParamsEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkCreateGame*>(lpEvent);
                CreateGame(lpGameParamsEvent, true);
                break;
            }

            case KI_GUI_EVENT_NETWORK_GAME_PARAMS:
            {
                const BrnGui::GuiEventNetworkGameParams* lpGameParamsEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkGameParams*>(lpEvent);
                CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame(),
                           "mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()", CGS_ARTIST_FILE, 1471);
                ModifyGame(lpGameParamsEvent);
                break;
            }

            case KI_GUI_EVENT_NETWORK_REQUEST_GAME_PARAMS:
                if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame())
                {
                    mpNetworkManager->OutputGameParameters();
                }
                break;

            case KI_GUI_EVENT_NETWORK_READY_TO_JOIN_SESSION:
                mbReadyToJoinGameSession = true;
                break;

            case KI_GUI_EVENT_LOADING_SCREEN_STATE:
            {
                const CgsGui::GuiEventLoadingScreenState* lpLoadingScreenStateEvent =
                    reinterpret_cast<const CgsGui::GuiEventLoadingScreenState*>(lpEvent);
                CGS_ASSERT_AT(lpLoadingScreenStateEvent, "lpLoadingScreenStateEvent", CGS_ARTIST_FILE, 1498);

                mbLoadingScreenVisible = lpLoadingScreenStateEvent->mbIsVisible;
                break;
            }

            case KI_GUI_EVENT_NETWORK_OUTPUT_PLAYER_TEXTURE:
            {
                // Which picture to output (and for whom). The game camera and the mugshots
                // take turns: outputting a picture turns the mugshots off.
                const BrnGui::GuiEventNetworkOutputPlayerTexture* lpOutputPlayerTextureEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkOutputPlayerTexture*>(lpEvent);

                meOutputPlayerTexture    = static_cast<s32>(lpOutputPlayerTextureEvent->meOutput);
                mNetworkPlayerIDToOutput = lpOutputPlayerTextureEvent->mPlayerIDToOutput;

                mpNetworkManager->GetCamera()->SetGameEnabled(
                    meOutputPlayerTexture != BrnGui::GuiEventNetworkOutputPlayerTexture::E_OUTPUT_OFF);
                mpNetworkManager->GetNetworkImageManager()->EnableMugshotOutput(
                    meOutputPlayerTexture == BrnGui::GuiEventNetworkOutputPlayerTexture::E_OUTPUT_OFF);

                if (meOutputPlayerTexture == BrnGui::GuiEventNetworkOutputPlayerTexture::E_OUTPUT_OFF)
                {
                    mpNetworkManager->PackTextureAndSendDisplayEventToGui(0, -1);
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_SWITCH_TEAM:
            {
                // In the lobby of a team mode, move the local player to the other team.
                if (meState == E_STATE_COUNT
                    && GameModeHasTeams()
                    && mpNetworkManager->GetServerInterface()->NativeServerInterface::GetStatus(
                           CgsNetwork::E_COMPONENTS_GAMES) == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE
                    && !mpNetworkManager->GetServerInterface()->GetGameComponent()->IsGameStarted())
                {
                    NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
                    PlayerParams    lPlayerParams;

                    lPlayerParams.Prepare();
                    CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID),
                                  "mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID( &lLocalPlayerID )", CGS_ARTIST_FILE, 1539);
                    mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(
                        lLocalPlayerID, &lPlayerParams);

                    if (lPlayerParams.GetPlayerTeam() == GsmIO::E_PLAYER_TEAM_RED_TEAM)
                    {
                        lPlayerParams.SetPlayerTeam(GsmIO::E_PLAYER_TEAM_BLUE_TEAM);
                    }
                    else if (lPlayerParams.GetPlayerTeam() == GsmIO::E_PLAYER_TEAM_BLUE_TEAM)
                    {
                        lPlayerParams.SetPlayerTeam(GsmIO::E_PLAYER_TEAM_RED_TEAM);
                    }

                    mpNetworkManager->GetServerInterface()->GetGameComponent()->UpdatePlayerParameters(lLocalPlayerID,
                                                                                                      &lPlayerParams);
                    meState = E_STATE_WAIT_SERVER_INTERFACE_ACTION;
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_NEWS_AND_TOS:
            {
                const BrnGui::GuiEventNetworkNewsAndTOS* lpNewsAndTOSEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkNewsAndTOS*>(lpEvent);
                CGS_ASSERT_AT(lpNewsAndTOSEvent, "lpNewsAndTOSEvent", CGS_ARTIST_FILE, 1560);

                if (lpNewsAndTOSEvent->meEventType == BrnGui::GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_REQUEST_NEWS)
                {
                    meState = E_STATE_WAIT_DOWNLOAD_NEWS_IDLE;
                }
                else if (lpNewsAndTOSEvent->meEventType == BrnGui::GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_REQUEST_TOS)
                {
                    meState = E_STATE_WAIT_DOWNLOAD_TOS_IDLE;
                }
                else if (lpNewsAndTOSEvent->meEventType == BrnGui::GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_RELEASE)
                {
                    ReleaseNewsAndTOSDownload();
                }
                break;
            }

            case KI_GUI_EVENT_LOCALISED_TEXT_POINTER_REMOVED:
            {
                // The GUI dropped a downloaded text: free our copy of it.
                const CgsGui::GuiEventLocalisedTextPointerRemoved* lpTextRemovedEvent =
                    reinterpret_cast<const CgsGui::GuiEventLocalisedTextPointerRemoved*>(lpEvent);
                CGS_ASSERT_AT(lpTextRemovedEvent, "lpTextRemovedEvent", CGS_ARTIST_FILE, 1582);

                if (lpTextRemovedEvent->IsThisTheRemovedString("TOS_TEXT"))
                {
                    CgsNetwork::ServerInterfaceDirtySock::MemFree(mpTOS, 0, 0);
                    mpTOS = 0;
                }
                else if (lpTextRemovedEvent->IsThisTheRemovedString("NEWS_TEXT"))
                {
                    CgsNetwork::ServerInterfaceDirtySock::MemFree(mpNews, 0, 0);
                    mpNews = 0;
                }
                break;
            }

            case KI_GUI_EVENT_NETWORK_SPLASH:
            {
                // The splash screen has finished: in a game the local player's marking is final.
                const BrnGui::GuiEventNetworkSplashEvent* lpSplashEvent =
                    reinterpret_cast<const BrnGui::GuiEventNetworkSplashEvent*>(lpEvent);
                CGS_ASSERT_AT(lpSplashEvent, "lpSplashEvent", CGS_ARTIST_FILE, 1602);

                if (lpSplashEvent->meSplashState == BrnGui::GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED)
                {
                    NetworkPlayerID lLocalPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;

                    CGS_ASSERT_AT(mpNetworkManager, "mpNetworkManager", CGS_ARTIST_FILE, 1608);
                    CGS_ASSERT_AT(mpNetworkManager->GetServerInterface(), "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 1609);
                    CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetGameComponent(),
                               "mpNetworkManager->GetServerInterface()->GetGameComponent()", CGS_ARTIST_FILE, 1610);
                    CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager(), "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 1611);

                    if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame()
                        && mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalPlayerID))
                    {
                        mpNetworkManager->GetMarkedManManager()->MarkingFinished();
                    }
                }
                break;
            }

            case KI_GUI_EVENT_AUTOSAVE_STARTED:
                mbAreWeAutosaving = true;
                break;

            case KI_GUI_EVENT_AUTOSAVE_FINISHED:
                mbAreWeAutosaving = false;
                break;

            default:
                break;
            }
        }
    }

} // namespace BrnNetwork

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNGAMEEVENTS_H
