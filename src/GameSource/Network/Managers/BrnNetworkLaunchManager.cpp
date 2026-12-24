#include "GameSource/Network/Managers/BrnNetworkLaunchManager.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkLaunchManager.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Network/BrnNetworkManager.h"
#include "GameSource/Network/Managers/BrnNetworkStateManager.h"
#include "GameSource/Network/Managers/BrnNetworkSuspensionManager.h"
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h"
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"
#include "GameShared/GameClasses/Network/Players/CgsPlayersConnectionManager.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"  // E_COMPONENTS_GAMES
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"

// ===========================================================================
// BrnNetwork::LaunchManager  (GameSource/Network/Managers/BrnNetworkLaunchManager.cpp)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct                  @ 0x82571080
//   Update                     @ 0x82543EA8
//   Start                      @ 0x82544208
//   ServerInterfaceIdle        @ 0x82544370
//   SuspensionFinishedCallback @ 0x82544450
//   Disconnected               @ 0x825444F8
//   OnLeaveGame                @ 0x82544508
//   Prepare                    @ 0x8254FFB0   Release @ 0x8254FFD8
//   UpdateRunning              @ 0x82543F20
//   UpdateLocking              @ 0x8256CE30
//   UpdateSetPlayersToPlaying  @ 0x82566528
//   UpdateUnlockFromError      @ 0x82566708
//   UpdateDownloadingStats     @ 0x82550000
//   UpdateLaunching            @ 0x82550070
//   UpdateSuspending           @ 0x82558B68
//   UpdateWaiting              @ 0x82544098
//   UpdateError                @ 0x82571xxx (the maUpdateFunctions[9] slot)
//   UpdateNone  @ 0x825DCAB0   Stop @ 0x825F8DE4   Reset @ 0x825F8EB8   Destruct @ 0x825F8EC0
//
// The launch sequence: once Start() arms it, Update() dispatches the current
// ESubState's handler each frame. The host walks RUNNING -> LOCKING -> set every
// player "playing" -> download stats -> LAUNCHING -> SUSPENDING -> WAITING -> idle;
// any failure routes through UNLOCK_FROM_ERROR / ERROR and unlocks the game so the
// lobby can recover. The handler return value is the EStatus reported up to the
// StateManager.
// ===========================================================================

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkLaunchManager.cpp".

namespace BrnNetwork
{
    namespace
    {
        // X360 KF_LAUNCH_WAIT_TIME (DWARF BrnNetworkLaunchManager.cpp:28; the Time(3.0)
        // literal loaded from flt_8207C620 in UpdateSuspending). The post-suspend settle
        // window, in seconds, before UpdateWaiting reports the launch complete.
        const f32 KF_LAUNCH_WAIT_TIME = 3.0f;

        // A launch needs at least two finalised players: the asm compares the count against a
        // literal 2 (`cmpwi 2; blt`), and the DWARF lists no constant for it (this file's only
        // file-scope constant is KF_LAUNCH_WAIT_TIME).

    }

    // The launch-manager progress lines go to the shared network log channel
    // (ServerInterfaceDirtySock::mNetStreamLogChannelOutput, 0x82F335C8) as three stream calls:
    // the tag, the message and a newline (ARTIST Stop 0x825442FC..0x82544354, strings
    // 0x8207D66C / 0x8207D6E4 / 0x82001CC4).
    #define BRN_LAUNCH_LOG(lpcText) \
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "[LAUNCH MGR]: " << lpcText << "\n"

    // -- lifecycle --------------------------------------------------------------

    void LaunchManager::Construct(BrnNetworkManager* lpNetworkManager)
    {
        // Zero the dispatch table first (X360: the 10-slot clear loop), then wire each
        // ESubState to its handler.
        for (s32 liIndex = 0; liIndex < E_SUBSTATE_COUNT; ++liIndex)
            maUpdateFunctions[liIndex] = 0;

        maUpdateFunctions[E_SUBSTATE_NONE]                   = &LaunchManager::UpdateNone;
        maUpdateFunctions[E_SUBSTATE_RUNNING]                = &LaunchManager::UpdateRunning;
        maUpdateFunctions[E_SUBSTATE_LOCKING]                = &LaunchManager::UpdateLocking;
        maUpdateFunctions[E_SUBSTATE_SET_PLAYERS_TO_PLAYING] = &LaunchManager::UpdateSetPlayersToPlaying;
        maUpdateFunctions[E_SUBSTATE_UNLOCK_FROM_ERROR]      = &LaunchManager::UpdateUnlockFromError;
        maUpdateFunctions[E_SUBSTATE_DOWNLOADING_STATS]      = &LaunchManager::UpdateDownloadingStats;
        maUpdateFunctions[E_SUBSTATE_LAUNCHING]              = &LaunchManager::UpdateLaunching;
        maUpdateFunctions[E_SUBSTATE_SUSPENDING]             = &LaunchManager::UpdateSuspending;
        maUpdateFunctions[E_SUBSTATE_WAITING]                = &LaunchManager::UpdateWaiting;
        maUpdateFunctions[E_SUBSTATE_ERROR]                  = &LaunchManager::UpdateError;

        // Every sub-state must have a handler (X360 fires this assert once per slot).
        for (s32 liIndex = 0; liIndex < E_SUBSTATE_COUNT; ++liIndex)
            CGS_ASSERT_AT(maUpdateFunctions[liIndex] != 0,
                "No update function supplied for this substate",
                CGS_ARTIST_FILE, 72 /* ARTIST 0x8257115C */);

        mpNetworkManager       = lpNetworkManager;
        meSubState             = E_SUBSTATE_NONE;
        mTimeToStopWaiting     = 0.0f;

        // X360 inlines Stop()'s log here.
        BRN_LAUNCH_LOG("Stopping launch\n");
    }

    bool LaunchManager::Prepare()
    {
        Stop();
        return true;
    }

    bool LaunchManager::Release()
    {
        Stop();
        return true;
    }

    void LaunchManager::Destruct()
    {
        // FLAGGED: the X360 Destruct (@ 0x825F8EC0) is an 8-byte leaf with no operations
        // recovered into the decompiler export (DecFIGS hints are empty; the manager is
        // embedded by value, so there is no owned storage to release). Modelled as the
        // trivial body the recovery shows; no member writes are fabricated.
    }

    // -- start / stop / reset ---------------------------------------------------

    void LaunchManager::Start()
    {
        CGS_ASSERT_AT(meSubState == E_SUBSTATE_NONE,
            "Already managing pre-launch!",
            CGS_ARTIST_FILE, 580 /* ARTIST 0x82544244 */);

        meSubState             = E_SUBSTATE_RUNNING;
        miNumPlayersSetPlaying = 0;

        BRN_LAUNCH_LOG("Starting launch\n");
    }

    void LaunchManager::Stop()
    {
        meSubState         = E_SUBSTATE_NONE;
        mTimeToStopWaiting = 0.0f;

        BRN_LAUNCH_LOG("Stopping launch\n");
    }

    void LaunchManager::Reset()
    {
        // FLAGGED: the X360 Reset (@ 0x825F8EB8) is an 8-byte leaf with no operations
        // recovered into the decompiler export (DecFIGS hints are empty, no calls). Modelled
        // as the trivial body the recovery shows; no member writes are fabricated.
    }

    void LaunchManager::Disconnected()
    {
        // X360: *(this+40) = 0 -- drop straight back to the idle sub-state.
        meSubState = E_SUBSTATE_NONE;
    }

    void LaunchManager::OnLeaveGame()
    {
        Stop();
    }

    // -- dispatch ---------------------------------------------------------------

    LaunchManager::EStatus LaunchManager::Update()
    {
        CGS_ASSERT_AT(maUpdateFunctions[meSubState] != 0,
            "No update function supplied for the current substate",
                CGS_ARTIST_FILE, 144 /* ARTIST 0x82543ED8 */);


        return (this->*maUpdateFunctions[meSubState])();
    }

    // -- shared idle/error gate -------------------------------------------------

    bool LaunchManager::ServerInterfaceIdle()
    {
        const BrnServerInterface::EStatus leStatus =
            mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_GAMES);

        // A switch (ARTIST 0x82544390: cmplwi 1 / blt / beq / cmplwi 3 / blt, the default arm asserts).
        switch (leStatus)
        {
        case BrnServerInterface::E_STATUS_BUSY:
            return false;

        case BrnServerInterface::E_STATUS_ERROR:
            // A "kick" error (33) just means a player left; clear it and treat as idle.
            if (mpNetworkManager->GetServerInterface()->GetLastError(CgsNetwork::E_COMPONENTS_GAMES) == 33)
            {
                mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
                return true;
            }

            meSubState = E_SUBSTATE_ERROR;
            BRN_LAUNCH_LOG("Error detected\n");
            return false;

        case BrnServerInterface::E_STATUS_IDLE:
            return true;

        default:
            CGS_FAIL_AT(
                "Invalid state returned by mpNetworkManager->GetServerInterface()->GetStatus() in LaunchManager::ServerInterfaceIdle",
                CGS_ARTIST_FILE, 662 /* ARTIST 0x825443BC */);
            return false;
        }
    }

    // -- per-substate handlers --------------------------------------------------

    LaunchManager::EStatus LaunchManager::UpdateNone()
    {
        // X360: folded with BrnWorld::PVSDebugComponent::IsSimple (both compile to `return 0`).
        return E_STATUS_IDLE;
    }

    LaunchManager::EStatus LaunchManager::UpdateRunning()
    {
        // One result variable that starts at "waiting for launch" and becomes "launching" on the
        // success path (ARTIST 0x82543F30: li r29, 2 / mr r30, r29 ... li r30, 3 / mr r3, r30);
        // the error returns leave directly.
        EStatus leStatus = E_STATUS_WAITING_FOR_LAUNCH;

        if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_GAMES)
                == BrnServerInterface::E_STATUS_IDLE)
        {
            CgsNetwork::ServerInterfaceGames* lpGames =
                mpNetworkManager->GetServerInterface()->GetGameComponent();

            if (!lpGames->IsLocalPlayerInGame())
            {
                BRN_LAUNCH_LOG("LAUNCH ERROR Local player not in the game\n");
                return E_STATUS_ERROR;
            }

            if (mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(
                    CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED)
                < 2)
            {
                BRN_LAUNCH_LOG("LAUNCH ERROR Not enough players\n");
                return E_STATUS_ERROR;
            }

            if (!mpNetworkManager->GetPlayersConnectionManager()->AreAllConnectionsSuccessful())
            {
                BRN_LAUNCH_LOG("LAUNCH ERROR A connection has failed\n");
                return E_STATUS_ERROR;
            }

            if (lpGames->IsLocalPlayerHost())
            {
                lpGames->LockGame();
                meSubState             = E_SUBSTATE_LOCKING;
                miNumPlayersSetPlaying = 0;
                leStatus               = E_STATUS_LAUNCHING;
            }
            else
            {
                meSubState             = E_SUBSTATE_LOCKING;
                miNumPlayersSetPlaying = 0;
                leStatus               = E_STATUS_LAUNCHING;
            }
        }

        return leStatus;
    }

    LaunchManager::EStatus LaunchManager::UpdateLocking()
    {
        const bool lbNATFinalised =
            mpNetworkManager->GetPlayersConnectionManager()->AreAllConnectionsSuccessful();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        if (!ServerInterfaceIdle())
            return E_STATUS_BUSY;

        // Host-only: if we are host with fewer than the minimum players the game is no longer
        // viable -- bail back to the error-unlock path.
        if (lpGames->IsLocalPlayerHost()
            && mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(
                   CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED)
                   < 2)
        {
            lpGames->UnlockGame();
            BRN_LAUNCH_LOG("Update locking failed as players left\n");
            meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
            return E_STATUS_BUSY;
        }

        if (!lbNATFinalised && lpGames->IsLocalPlayerHost())
        {
            mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
            lpGames->UnlockGame();
            BRN_LAUNCH_LOG("Update locking failed as not everyone is finalised\n");
            meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
            return E_STATUS_BUSY;
        }

        if (!mpNetworkManager->GetStateManager()->GameModeHasEnoughTeams())
        {
            lpGames->UnlockGame();
            BRN_LAUNCH_LOG("Update locking failed as not enough teams\n");
            meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
            return E_STATUS_BUSY;
        }

        meSubState             = E_SUBSTATE_SET_PLAYERS_TO_PLAYING;
        miNumPlayersSetPlaying = 0;
        return E_STATUS_BUSY;
    }

    LaunchManager::EStatus LaunchManager::UpdateSetPlayersToPlaying()
    {
        const bool lbNATFinalised =
            mpNetworkManager->GetPlayersConnectionManager()->AreAllConnectionsSuccessful();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        if (!ServerInterfaceIdle())
            return E_STATUS_BUSY;

        if (lpGames->IsLocalPlayerHost()
            && mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(
                   CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED)
                   < 2)
        {
            lpGames->UnlockGame();
            BRN_LAUNCH_LOG("Update set players to playing failed as not enough players\n");
            meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
            return E_STATUS_BUSY;
        }

        if (!lbNATFinalised && lpGames->IsLocalPlayerHost())
        {
            mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
            lpGames->UnlockGame();
            BRN_LAUNCH_LOG("Update set players to playing failed as not everyone has finalised\n");
            meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
            return E_STATUS_BUSY;
        }

        // Push each player's "playing" flag one player per tick (host only).
        if (lpGames->IsLocalPlayerHost()
            && miNumPlayersSetPlaying
                   < mpNetworkManager->GetPlayerManager()->GetTotalNumberPlayers(
                         CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            PlayerParams lPlayerParams;
            lPlayerParams.Prepare();
            // ARTIST 0x825666A4 / 0x825666C0 re-read the games component for each call here
            // (no lpGames reuse inside this block).
            mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByIndex(
                miNumPlayersSetPlaying, &lPlayerParams);
            lPlayerParams.SetPlaying(true);
            mpNetworkManager->GetServerInterface()->GetGameComponent()->UpdatePlayerParameters(
                lPlayerParams.GetID(), &lPlayerParams);
            ++miNumPlayersSetPlaying;
            return E_STATUS_BUSY;
        }

        meSubState = E_SUBSTATE_DOWNLOADING_STATS;
        return E_STATUS_BUSY;
    }

    LaunchManager::EStatus LaunchManager::UpdateUnlockFromError()
    {
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();
        CGS_ASSERT_AT(lpGames != 0,
            "lpGames",
            CGS_ARTIST_FILE, 364 /* ARTIST 0x82566740 */);

        BRN_LAUNCH_LOG("Updating unlock from error\n");

        if (!ServerInterfaceIdle())
            return E_STATUS_BUSY;

        // Walk the players back DOWN, clearing each one's "playing" flag, until we run out.
        if (!lpGames->IsLocalPlayerHost() || miNumPlayersSetPlaying < 0)
        {
            meSubState = E_SUBSTATE_ERROR;
            return E_STATUS_BUSY;
        }

        if (miNumPlayersSetPlaying < lpGames->GetNumberPlayersInGame())
        {
            PlayerParams lPlayerParams;
            lPlayerParams.Prepare();
            lpGames->GetPlayerParametersByIndex(miNumPlayersSetPlaying, &lPlayerParams);
            lPlayerParams.SetPlaying(false);
            lpGames->UpdatePlayerParameters(lPlayerParams.GetID(), &lPlayerParams);
        }

        --miNumPlayersSetPlaying;
        return E_STATUS_BUSY;
    }

    LaunchManager::EStatus LaunchManager::UpdateDownloadingStats()
    {
        if (ServerInterfaceIdle())
        {
            CgsNetwork::ServerInterfaceGames* lpGames =
                mpNetworkManager->GetServerInterface()->GetGameComponent();

            if (lpGames->IsLocalPlayerHost())
                lpGames->StartGame();

            meSubState = E_SUBSTATE_LAUNCHING;
        }
        return E_STATUS_BUSY;
    }

    LaunchManager::EStatus LaunchManager::UpdateLaunching()
    {
        const bool lbNATFinalised =
            mpNetworkManager->GetPlayersConnectionManager()->AreAllConnectionsSuccessful();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        if (ServerInterfaceIdle() && lbNATFinalised && lpGames->IsGameStarted())
        {
            // Suspend the server interface for the in-game switch; SuspensionFinishedCallback
            // advances us to WAITING (success) or UNLOCK_FROM_ERROR (failure).
            meSubState = E_SUBSTATE_SUSPENDING;
            mpNetworkManager->GetSuspensionManager()->Suspend(
                SuspensionManager::E_SUSPENSION_TYPE_IN_GAME,
                &LaunchManager::SuspensionFinishedCallback,
                this);
            return E_STATUS_LAUNCHING;
        }

        // Lost finalisation while host -> roll back to the error-unlock path.
        if (!lbNATFinalised && lpGames->IsLocalPlayerHost())
        {
            BRN_LAUNCH_LOG("Update launching failed to launch as players are not finalised\n");
            mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
            lpGames->UnlockGame();
            meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
        }

        return E_STATUS_LAUNCHING;
    }

    LaunchManager::EStatus LaunchManager::UpdateSuspending()
    {
        // The result starts as "launching" and is returned by the host-unlock and the fall-through
        // paths (ARTIST 0x82558B78: li r28, 3 ... mr r3, r28).
        EStatus leStatus = E_STATUS_LAUNCHING;

        mpNetworkManager->GetSuspensionManager()->Update();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        BRN_LAUNCH_LOG("Update suspending\n");

        // SuspensionFinishedCallback sets meSubState to WAITING (success) or
        // UNLOCK_FROM_ERROR (failure); until then it stays SUSPENDING (the asm `if (v6)` test
        // -- a non-zero/non-NONE sub-state means we are still mid-suspend).
        if (meSubState == E_SUBSTATE_NONE)
        {
            leStatus = E_STATUS_LAUNCHED;
        }
        else if (meSubState == E_SUBSTATE_UNLOCK_FROM_ERROR)
        {
            if (lpGames->IsLocalPlayerHost())
            {
                mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
                lpGames->UnlockGame();
            }
            else
            {
                CGS_ASSERT_AT(mpNetworkManager != 0,
                    "mpNetworkManager",
                    CGS_ARTIST_FILE, 537 /* ARTIST 0x82558C68 */);
                CGS_ASSERT_AT(mpNetworkManager->GetTimerStatus() != 0,
                    "mpNetworkManager->GetTimerStatus()",
                    CGS_ARTIST_FILE, 538 /* ARTIST 0x82558C9C */);

                // Start the post-suspend settle window.
                const CgsSystem::Time lWaitDuration(KF_LAUNCH_WAIT_TIME);
                mTimeToStopWaiting =
                    mpNetworkManager->GetTimerStatus()->GetTime()
                    + lWaitDuration;
                meSubState = E_SUBSTATE_WAITING;
            }
        }

        return leStatus;

    }

    LaunchManager::EStatus LaunchManager::UpdateWaiting()
    {
        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager", CGS_ARTIST_FILE, 484 /* ARTIST 0x825440C4 */);
        CGS_ASSERT_AT(mpNetworkManager->GetTimerStatus() != 0,
            "mpNetworkManager->GetTimerStatus()",
                CGS_ARTIST_FILE, 485 /* ARTIST 0x825440F8 */);


        const CgsSystem::Time lNow =
            mpNetworkManager->GetTimerStatus()->GetTime();

        if (lNow >= mTimeToStopWaiting)
        {
            meSubState = E_SUBSTATE_NONE;
            return E_STATUS_LAUNCHED;
        }

        return E_STATUS_LAUNCHING;
    }

    LaunchManager::EStatus LaunchManager::UpdateError()
    {
        // ARTIST 0x82544180 (132 B): the "Update error" progress line, then E_STATUS_ERROR (5).
        BRN_LAUNCH_LOG("Update error\n");
        return E_STATUS_ERROR;
    }

    // -- suspension callback ----------------------------------------------------

    void LaunchManager::SuspensionFinishedCallback(bool lbSuccess, void* lpUserData)
    {
        LaunchManager* lpLaunchManager = static_cast<LaunchManager*>(lpUserData);

        if (lbSuccess)
        {
            lpLaunchManager->meSubState = E_SUBSTATE_WAITING;
        }
        else
        {
            BRN_LAUNCH_LOG("Error suspending server interface for launch\n");
            lpLaunchManager->meSubState = E_SUBSTATE_UNLOCK_FROM_ERROR;
        }
    }
}
