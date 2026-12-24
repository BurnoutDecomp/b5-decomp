// ===========================================================================
// BrnNetwork::PostRoundManager  -- the online post-round / post-game state machine.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Per-function X360 addresses are noted
// at each definition. The pervasive CgsDev::StrStream debug logging in the binary
// ("Starting action <name>", "ProcessComplete <ok/fail>") has no observable effect
// on the state machine and references the un-reconstructed global debug stream, so --
// as in the other committed BrnNetwork manager TUs -- it is not reproduced.
//
// The X360 build dispatches the per-substate handlers and the per-action handlers
// through two function-pointer tables filled at Construct time. They are modelled as
// tables of member-function pointers, so each handler is still reached through the
// table (matching the binary) while staying type-safe.
// ===========================================================================
#include "GameSource/Network/Managers/BrnNetworkPostRoundManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkPostRoundManager.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Network/BrnNetworkManager.h"            // BrnNetworkManager, SuspensionManager, LiveRevengeManager
#include "GameSource/Network/Managers/BrnNetworkSuspensionManager.h"  // SuspensionManager::Update
#include "GameSource/Network/BrnNetworkGameParams.h"         // BrnNetwork::GameParams
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h" // BrnNetwork::PlayerParams
#include "GameSource/GameState/BrnGameActions.h"             // GameStateModuleIO::OnlineGameResults
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"     // ServerInterfaceGames
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // ServerInterfaceConnection::IsLoggedIn
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceEndGameData.h" // ServerInterfaceEndGameData
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"  // PlayerManager
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"       // NetworkPlayerID / KU_INVALID_NETWORK_PLAYER_ID
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (action log)

namespace BrnNetwork
{
    // -----------------------------------------------------------------------
    // InitialiseUpdateArray  (X360 @ 0x82573DC0)
    //   Fill the per-substate update dispatch table; assert no slot was left null.
    //   E_SUBSTATE_NONE / E_SUBSTATE_WAIT_CALLBACK map to empty handlers (the X360
    //   build folds them onto a shared empty function), so they are present but do
    //   nothing.
    // -----------------------------------------------------------------------
    void PostRoundManager::InitialiseUpdateArray()
    {
        // ARTIST 0x82573DCC..0x82573E08 clears the five slots before filling them (the
        // sibling InitialiseActionArray clears its table the same way).
        for (s32 liIndex = 0; liIndex < E_SUBSTATE_COUNT; ++liIndex)
        {
            maUpdateFunctions[liIndex] = 0;
        }

        maUpdateFunctions[E_SUBSTATE_NONE]              = &PostRoundManager::UpdateNone;
        maUpdateFunctions[E_SUBSTATE_WAIT_IDLE]         = &PostRoundManager::UpdateWaitIdle;
        maUpdateFunctions[E_SUBSTATE_WAIT_CALLBACK]     = &PostRoundManager::UpdateWaitCallback;
        maUpdateFunctions[E_SUBSTATE_WAIT_GAME_UNSTART] = &PostRoundManager::UpdateWaitGameUnstart;
        maUpdateFunctions[E_SUBSTATE_WAIT_RESUME]       = &PostRoundManager::UpdateWaitResume;

        for (s32 liIndex = 0; liIndex < E_SUBSTATE_COUNT; ++liIndex)
        {
            CGS_ASSERT_AT(maUpdateFunctions[liIndex] != 0,
                "No update function supplied for this sub state",
                CGS_ARTIST_FILE, 89 /* ARTIST 0x82573E58 */);
        }
    }

    // -----------------------------------------------------------------------
    // InitialiseActionArray  (X360 @ 0x82571420)
    //   Fill the per-action handler table and the per-process ordered action lists,
    //   then assert (a) every action handler is set and (b) every process EXCEPT
    //   E_PROCESS_END_ROUND has at least one action. END_ROUND legitimately has none
    //   (it just waits for the server interface to go idle, then completes); the X360
    //   assert skips process index 0 for exactly this reason.
    // -----------------------------------------------------------------------
    void PostRoundManager::InitialiseActionArray()
    {
        // DWARF BrnNetworkPostRoundManager.cpp:103 / :104: both loop counters are function-scope locals.
        s32 liProcessIndex;
        s32 liActionIndex;

        for (liActionIndex = 0; liActionIndex < E_ACTION_COUNT; ++liActionIndex)
        {
            maActionFunctions[liActionIndex] = 0;
        }

        maActionFunctions[E_ACTION_SEND_RESULTS]        = &PostRoundManager::ActionSendResults;
        maActionFunctions[E_ACTION_RESUME]              = &PostRoundManager::ActionResume;
        maActionFunctions[E_ACTION_LEAVE_GAME]          = &PostRoundManager::ActionLeaveGame;
        maActionFunctions[E_ACTION_WAIT_UNSTART_GAME]   = &PostRoundManager::ActionUnstartGame;
        maActionFunctions[E_ACTION_END_GAME]            = &PostRoundManager::ActionEndGame;
        maActionFunctions[E_ACTION_CHANGE_PLAYER_PARMS] = &PostRoundManager::ActionChangePlayerParams;
        maActionFunctions[E_ACTION_CHANGE_GAME_PARMS]   = &PostRoundManager::ActionChangeGameParams;

        for (liActionIndex = 0; liActionIndex < E_ACTION_COUNT; ++liActionIndex)
        {
            CGS_ASSERT_AT(maActionFunctions[liActionIndex] != 0,
                "No update function supplied for this substate",
                CGS_ARTIST_FILE, 123 /* ARTIST 0x825714DC */);
        }

        // Every process action slot defaults to "no action" (E_ACTION_COUNT).
        for (liProcessIndex = 0; liProcessIndex < E_PROCESS_COUNT; ++liProcessIndex)
        {
            for (liActionIndex = 0; liActionIndex < ProcessActions::KI_MAX_ACTIONS; ++liActionIndex)
            {
                maProcessActions[liProcessIndex].maeAction[liActionIndex] = E_ACTION_COUNT;
            }
        }

        // E_PROCESS_END_ROUND        : no actions (waits for idle, then completes).

        // E_PROCESS_END_GAME_HOST    : send results, end game, resume, wait unstart,
        //                              change game params, change player params.
        liActionIndex = 0;
        maProcessActions[E_PROCESS_END_GAME_HOST].maeAction[liActionIndex++] = E_ACTION_SEND_RESULTS;
        maProcessActions[E_PROCESS_END_GAME_HOST].maeAction[liActionIndex++] = E_ACTION_END_GAME;
        maProcessActions[E_PROCESS_END_GAME_HOST].maeAction[liActionIndex++] = E_ACTION_RESUME;
        maProcessActions[E_PROCESS_END_GAME_HOST].maeAction[liActionIndex++] = E_ACTION_WAIT_UNSTART_GAME;
        maProcessActions[E_PROCESS_END_GAME_HOST].maeAction[liActionIndex++] = E_ACTION_CHANGE_GAME_PARMS;
        maProcessActions[E_PROCESS_END_GAME_HOST].maeAction[liActionIndex++] = E_ACTION_CHANGE_PLAYER_PARMS;

        // E_PROCESS_END_GAME_CLIENT  : send results, end game, resume, wait unstart,
        //                              change player params.
        liActionIndex = 0;
        maProcessActions[E_PROCESS_END_GAME_CLIENT].maeAction[liActionIndex++] = E_ACTION_SEND_RESULTS;
        maProcessActions[E_PROCESS_END_GAME_CLIENT].maeAction[liActionIndex++] = E_ACTION_END_GAME;
        maProcessActions[E_PROCESS_END_GAME_CLIENT].maeAction[liActionIndex++] = E_ACTION_RESUME;
        maProcessActions[E_PROCESS_END_GAME_CLIENT].maeAction[liActionIndex++] = E_ACTION_WAIT_UNSTART_GAME;
        maProcessActions[E_PROCESS_END_GAME_CLIENT].maeAction[liActionIndex++] = E_ACTION_CHANGE_PLAYER_PARMS;

        // E_PROCESS_END_GAME_LEAVE_HOST : send results, end game, resume, wait unstart,
        //                                 change game params, leave game.
        liActionIndex = 0;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_HOST].maeAction[liActionIndex++] = E_ACTION_SEND_RESULTS;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_HOST].maeAction[liActionIndex++] = E_ACTION_END_GAME;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_HOST].maeAction[liActionIndex++] = E_ACTION_RESUME;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_HOST].maeAction[liActionIndex++] = E_ACTION_WAIT_UNSTART_GAME;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_HOST].maeAction[liActionIndex++] = E_ACTION_CHANGE_GAME_PARMS;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_HOST].maeAction[liActionIndex++] = E_ACTION_LEAVE_GAME;

        // E_PROCESS_END_GAME_LEAVE_CLIENT : send results, end game, resume, wait unstart,
        //                                   leave game.
        liActionIndex = 0;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_CLIENT].maeAction[liActionIndex++] = E_ACTION_SEND_RESULTS;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_CLIENT].maeAction[liActionIndex++] = E_ACTION_END_GAME;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_CLIENT].maeAction[liActionIndex++] = E_ACTION_RESUME;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_CLIENT].maeAction[liActionIndex++] = E_ACTION_WAIT_UNSTART_GAME;
        maProcessActions[E_PROCESS_END_GAME_LEAVE_CLIENT].maeAction[liActionIndex++] = E_ACTION_LEAVE_GAME;

        for (liProcessIndex = 0; liProcessIndex < E_PROCESS_COUNT; ++liProcessIndex)
        {
            if (liProcessIndex != E_PROCESS_END_ROUND)
            {
                CGS_ASSERT_AT(maProcessActions[liProcessIndex].maeAction[0] != E_ACTION_COUNT,
                    "No actions supplied for this process",
                    CGS_ARTIST_FILE, 176 /* ARTIST 0x825715AC */);
            }
        }
    }

    // -----------------------------------------------------------------------
    // Construct  (X360 @ 0x82576450)
    // -----------------------------------------------------------------------
    void PostRoundManager::Construct(BrnNetworkManager* lpNetworkManager)
    {
        InitialiseUpdateArray();
        InitialiseActionArray();

        // Store order of ARTIST 0x82576480..0x82576498 (and the PS3 body 0x5DD808).
        mpNetworkManager   = lpNetworkManager;
        mun8CurrentAction  = 0;
        meCurrentProcess   = E_PROCESS_COUNT;
        mCallback          = 0;
        mpCallbackUserData = 0;
        meSubState         = E_SUBSTATE_NONE;
        mbDidTheUserQuit   = false;
    }

    // -----------------------------------------------------------------------
    // Prepare  (X360 @ 0x82544D28)
    //   Reset the machine and re-Prepare the embedded result record (the virtual
    //   call through mGameResults' vtable in the asm is its inherited Prepare()).
    // -----------------------------------------------------------------------
    bool PostRoundManager::Prepare()
    {
        mun8CurrentAction  = 0;
        meCurrentProcess   = E_PROCESS_COUNT;
        mCallback          = 0;
        mpCallbackUserData = 0;
        meSubState         = E_SUBSTATE_NONE;
        mbDidTheUserQuit   = false;

        mGameResults.Prepare();
        return true;
    }

    // -----------------------------------------------------------------------
    // Release  (X360 @ 0x82544D80)
    // -----------------------------------------------------------------------
    bool PostRoundManager::Release()
    {
        mun8CurrentAction  = 0;
        meCurrentProcess   = E_PROCESS_COUNT;
        mCallback          = 0;
        mpCallbackUserData = 0;
        meSubState         = E_SUBSTATE_NONE;
        mbDidTheUserQuit   = false;
        return true;
    }

    // -----------------------------------------------------------------------
    // Destruct  (X360 @ 0x82544DB0)
    // -----------------------------------------------------------------------
    void PostRoundManager::Destruct()
    {
        mun8CurrentAction  = 0;
        meCurrentProcess   = E_PROCESS_COUNT;
        mCallback          = 0;
        mpCallbackUserData = 0;
        meSubState         = E_SUBSTATE_NONE;
        mbDidTheUserQuit   = false;
    }

    // -----------------------------------------------------------------------
    // Disconnected  (X360 @ 0x825451C0)
    //   The order differs from Destruct in the asm but the resulting state is the
    //   same reset; mbDidTheUserQuit is NOT touched here.
    // -----------------------------------------------------------------------
    void PostRoundManager::Disconnected()
    {
        mCallback          = 0;
        mpCallbackUserData = 0;
        meSubState         = E_SUBSTATE_NONE;
        mun8CurrentAction  = 0;
        meCurrentProcess   = E_PROCESS_COUNT;
    }

    // -----------------------------------------------------------------------
    // Update  (X360 @ 0x82544DD8)
    //   Dispatch the current substate's update handler (asserting it exists).
    // -----------------------------------------------------------------------
    void PostRoundManager::Update()
    {
        // No local: ARTIST 0x82544DEC / 0x82544E24 reads the table slot once for the assert and
        // again for the call.
        CGS_ASSERT_AT(maUpdateFunctions[meSubState] != 0,
            "No update function supplied for the current substate",
            CGS_ARTIST_FILE, 265 /* ARTIST 0x82544E1C */);
        (this->*maUpdateFunctions[meSubState])();
    }

    // -----------------------------------------------------------------------
    // Empty substate handlers. E_SUBSTATE_NONE and E_SUBSTATE_WAIT_CALLBACK have
    // nothing to do each frame (the X360 build folds both onto a shared empty
    // function -- 4-byte `blr` stubs at 0x...D9FC / 0x...DA00).
    // -----------------------------------------------------------------------
    void PostRoundManager::UpdateNone()
    {
    }

    void PostRoundManager::UpdateWaitCallback()
    {
    }

    // -----------------------------------------------------------------------
    // UpdateWaitIdle  (X360 @ 0x825715D0)
    //   Once the server interface reports idle, advance to the next action.
    // -----------------------------------------------------------------------
    void PostRoundManager::UpdateWaitIdle()
    {
        if (ServerInterfaceIdle())
        {
            SetNextAction();
        }
    }

    // -----------------------------------------------------------------------
    // UpdateWaitGameUnstart  (X360 @ 0x8256D338)
    //   Wait for the local player's game to leave the "started" state (the host has
    //   un-started it); when the games component reports that and the connection has
    //   gone idle, advance to the next action.
    // -----------------------------------------------------------------------
    void PostRoundManager::UpdateWaitGameUnstart()
    {
        CgsNetwork::ServerInterfaceGames* lpGamesComponent =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        if (!lpGamesComponent->IsLocalPlayerInGame() || !lpGamesComponent->IsGameStarted())
        {
            const BrnServerInterface::EStatus leStatus =
                mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_GAMES);
            if (leStatus == BrnServerInterface::E_STATUS_IDLE)
            {
                SetNextAction();
            }
        }
    }

    // -----------------------------------------------------------------------
    // UpdateWaitResume  (X360 @ 0x825508B8)
    //   While resuming the server interface after a game, just tick the suspension
    //   manager (it owns the resume sequencing and fires ResumeCompleteCallback).
    // -----------------------------------------------------------------------
    void PostRoundManager::UpdateWaitResume()
    {
        mpNetworkManager->GetSuspensionManager()->Update();
    }

    // -----------------------------------------------------------------------
    // ServerInterfaceIdle  (X360 @ 0x8256D3B8)
    //   Returns true when the server interface games component is idle and the
    //   current action did NOT error. On error it ends the process; while busy it
    //   returns false to keep waiting.
    // -----------------------------------------------------------------------
    bool PostRoundManager::ServerInterfaceIdle()
    {
        const BrnServerInterface::EStatus leStatus =
            mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_GAMES);

        switch (leStatus)
        {
        case BrnServerInterface::E_STATUS_BUSY:
            return false;

        case BrnServerInterface::E_STATUS_ERROR:
            // The action that errored is the one we just advanced past.
            if (maProcessActions[meCurrentProcess].maeAction[mun8CurrentAction - 1] == E_ACTION_SEND_RESULTS)
            {
                mpNetworkManager->GetServerInterface()->ClearLastError(CgsNetwork::E_COMPONENTS_GAMES);
                return true;
            }
            meSubState = E_SUBSTATE_NONE;
            ProcessComplete(false);
            return false;

        case BrnServerInterface::E_STATUS_IDLE:
            return true;

        default:
            CGS_FAIL_AT(
                "Invalid state returned by mpNetworkManager->GetServerInterface()->GetStatus() in PostRoundManager::ServerInterfaceIdle",
                CGS_ARTIST_FILE, 407 /* ARTIST 0x8256D408 */);
            return false;
        }
    }

    // -----------------------------------------------------------------------
    // SetNextAction  (X360 @ 0x82567610)
    //   Run the next action in the current process's list. A true return advances to
    //   the following action; a false return ends the process unsuccessfully; running
    //   off the end of the list (or hitting "no action") ends it successfully.
    // -----------------------------------------------------------------------
    void PostRoundManager::SetNextAction()
    {
        const u8 lu8Action = mun8CurrentAction;
        const EAction leAction = maProcessActions[meCurrentProcess].maeAction[lu8Action];

        bool lbSuccess;
        if (lu8Action == ProcessActions::KI_MAX_ACTIONS || leAction == E_ACTION_COUNT)
        {
            lbSuccess = true;
        }
        else
        {
            const ActionFunction lpfAction = maActionFunctions[leAction];
            if ((this->*lpfAction)())
            {
                ++mun8CurrentAction;
                return;
            }
            lbSuccess = false;
        }

        meSubState = E_SUBSTATE_NONE;
        ProcessComplete(lbSuccess);
    }

    // -----------------------------------------------------------------------
    // StartProcess  (X360 @ 0x825FC6EC)
    //   Arm the state machine for a process: record the completion callback, select
    //   the process, reset the action cursor and begin waiting for the server
    //   interface to go idle so the first action can run.
    //
    //   ARTIST 0x82544E58 (284 B): the callback assert (429), the streamed "already started"
    //   assert (431, strings 0x8207D980 / 0x8207D95C) and the five state stores. There is no
    //   range assert on the process (the sibling MatchMakingManager::StartProcess has the same
    //   two asserts).
    // -----------------------------------------------------------------------
    void PostRoundManager::StartProcess(EProcess leProcess, Callback lCallback, void* lpCallbackUserData)
    {
        CGS_ASSERT_AT(lCallback != 0, "lCallback", CGS_ARTIST_FILE, 429);
        CGS_ASSERT_STREAM_AT(mCallback == 0,
            "Process already started! meCurrentProcess=" << static_cast<s32>(meCurrentProcess)
            << " when trying to start leProcess=" << static_cast<s32>(leProcess),
            CGS_ARTIST_FILE, 431);

        mCallback          = lCallback;
        mpCallbackUserData = lpCallbackUserData;
        meCurrentProcess   = leProcess;
        mun8CurrentAction  = 0;
        meSubState         = E_SUBSTATE_WAIT_IDLE;
    }

    // -----------------------------------------------------------------------
    // StartEndOfRound  (X360 @ 0x825FC9CC)
    //   Kick off the end-of-round process (trivial wrapper over StartProcess).
    // -----------------------------------------------------------------------
    void PostRoundManager::StartEndOfRound(Callback lpfCallback, void* lpCallbackUserData)
    {
        StartProcess(E_PROCESS_END_ROUND, lpfCallback, lpCallbackUserData);
    }

    // -----------------------------------------------------------------------
    // StartEndOfGame  (X360 @ 0x825676C8)
    //   Choose the end-of-game process by host/client and whether the local player is
    //   leaving the session, then start it. If we are no longer logged in there is
    //   nothing to negotiate -- record the callback and complete immediately.
    // -----------------------------------------------------------------------
    void PostRoundManager::StartEndOfGame(bool lbQuit, bool lbLeaveGame,
                                          Callback lpfCallback, void* lpCallbackUserData)
    {
        mbDidTheUserQuit = lbQuit;

        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 562 /* ARTIST 0x82567710 */);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0,
            "mpNetworkManager->GetServerInterface()",
            CGS_ARTIST_FILE, 563 /* ARTIST 0x82567738 */);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface()->GetConnectionComponent() != 0,
            "mpNetworkManager->GetServerInterface()->GetConnectionComponent()",
            CGS_ARTIST_FILE, 564 /* ARTIST 0x82567764 */);

        // ARTIST lays the not-logged-in arm first (0x82567784..0x8256779C), then the host arm
        // (two calls: li 3 / li 1 before separate tail calls) and the client arm (`li 4 / bne /
        // li 2` before one tail-merged call).
        if (!mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
        {
            mCallback          = lpfCallback;
            mpCallbackUserData = lpCallbackUserData;
            ProcessComplete(true);
        }
        else
        {
            if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost())
            {
                if (lbLeaveGame)
                {
                    StartProcess(E_PROCESS_END_GAME_LEAVE_HOST, lpfCallback, lpCallbackUserData);
                }
                else
                {
                    StartProcess(E_PROCESS_END_GAME_HOST, lpfCallback, lpCallbackUserData);
                }
            }
            else
            {
                if (lbLeaveGame)
                {
                    StartProcess(E_PROCESS_END_GAME_LEAVE_CLIENT, lpfCallback, lpCallbackUserData);
                }
                else
                {
                    StartProcess(E_PROCESS_END_GAME_CLIENT, lpfCallback, lpCallbackUserData);
                }
            }
        }
    }

    // -----------------------------------------------------------------------
    // ProcessComplete  (X360 @ 0x82567470)
    //   Finish the current process: (optionally) re-read the local player's params
    //   while the interface is still in game, then clear and fire the stored callback.
    // -----------------------------------------------------------------------
    void PostRoundManager::ProcessComplete(bool lbSuccess)
    {
        // Declared first: ARTIST 0x82567490 stores the PlayerParams vftable ahead of the first
        // assert (one store; a block-local declaration stores the base and derived vftables).
        PlayerParams lLocalPlayerParams;

        CGS_ASSERT_AT(mCallback != 0,
            "mCallback",
            CGS_ARTIST_FILE, 460 /* ARTIST 0x825674B8 */);

        // ARTIST 0x825674C0..0x82567530: "ProcessComplete " << true/false << "\n".
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "ProcessComplete " << lbSuccess << "\n";

        BrnServerInterface* lpServerInterface = mpNetworkManager->GetServerInterface();
        CGS_ASSERT_AT(lpServerInterface != 0,
            "lpServerInterface",
            CGS_ARTIST_FILE, 465 /* ARTIST 0x82567558 */);

        CgsNetwork::ServerInterfaceGames* lpServerInterfaceGames = lpServerInterface->GetGameComponent();
        CGS_ASSERT_AT(lpServerInterfaceGames != 0,
            "lpServerInterfaceGames",
            CGS_ARTIST_FILE, 468 /* ARTIST 0x82567580 */);

        CgsNetwork::NetworkPlayerID lLocalNetworkPlayerID = static_cast<CgsNetwork::NetworkPlayerID>(-1);
        const bool lbHaveLocalPlayer =
            mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID);

        if (lbHaveLocalPlayer && lpServerInterfaceGames->IsLocalPlayerInGame())
        {
            lLocalPlayerParams.Prepare();
            lpServerInterfaceGames->GetPlayerParametersByPlayerID(lLocalNetworkPlayerID, &lLocalPlayerParams);
        }

        const Callback lpfCallback = mCallback;
        void* const lpCallbackUserData = mpCallbackUserData;
        mCallback          = 0;
        mpCallbackUserData = 0;

        lpfCallback(lbSuccess, lpCallbackUserData);
    }

    // -----------------------------------------------------------------------
    // ResumeCompleteCallback  (X360 @ 0x82567C78)
    //   Suspension-manager completion hook for the resume action. On success advance
    //   to the next action; on failure log (omitted) and complete the process.
    // -----------------------------------------------------------------------
    void PostRoundManager::ResumeCompleteCallback(bool lbSuccess, void* lpUserData)
    {
        PostRoundManager* lpPostRoundManager = static_cast<PostRoundManager*>(lpUserData);

        if (lbSuccess)
        {
            lpPostRoundManager->SetNextAction();
            return;
        }

        CGS_ASSERT_AT(lpPostRoundManager->mpNetworkManager != 0,
            "lpPostRoundManager->mpNetworkManager",
            CGS_ARTIST_FILE, 885 /* ARTIST 0x82567CCC */);
        CGS_ASSERT_AT(lpPostRoundManager->mpNetworkManager->GetServerInterface() != 0,
            "lpPostRoundManager->mpNetworkManager->GetServerInterface()",
            CGS_ARTIST_FILE, 886 /* ARTIST 0x82567CF4 */);

        // Failure diagnostics (ARTIST 0x82567CFC..0x82567DA8; no local, each use re-reads the
        // server interface through the manager): the overall interface status (component index
        // 12, the count/overall slot the suspension flow also queries) is checked for an error
        // and its last error logged, then a "not logged in" line.
        if (lpPostRoundManager->mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_COUNT)
            == BrnServerInterface::E_STATUS_ERROR)
        {
            const s32 liLastError =
                lpPostRoundManager->mpNetworkManager->GetServerInterface()->GetLastError(CgsNetwork::E_COMPONENTS_COUNT);
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "[NETWORK POSTROUND MGR]: Failed to resume server interface after game. Error: "
                << liLastError << "\n";
        }

        CGS_ASSERT_AT(lpPostRoundManager->mpNetworkManager->GetServerInterface()->GetConnectionComponent() != 0,
            "lpPostRoundManager->mpNetworkManager->GetServerInterface()->GetConnectionComponent()",
            CGS_ARTIST_FILE, 900 /* ARTIST 0x82567D7C */);

        if (!lpPostRoundManager->mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "[NETWORK POSTROUND MGR]: Failed to resume server interface after game as we are not logged in\n";
        }

        lpPostRoundManager->meSubState = E_SUBSTATE_NONE;
        lpPostRoundManager->ProcessComplete(false);
    }

    // -----------------------------------------------------------------------
    // ProcessRaceResults  (X360 @ 0x8255EC68)
    //   Stamp the embedded result record with this round's race results plus the
    //   number of online rivals.
    // -----------------------------------------------------------------------
    void PostRoundManager::ProcessRaceResults(const BrnGameState::GameStateModuleIO::OnlineGameResults* lpRaceResults)
    {
        mGameResults.Prepare();
        const s32 liNumberOfRivals = mpNetworkManager->GetLiveRevengeManager()->GetNumberOfRivals();
        mGameResults.SetGameStats(lpRaceResults, liNumberOfRivals);
    }

    // ===================================================================
    //  Actions. Each returns true to advance to the next action in the
    //  process, false to fail the process. (The X360 debug logging that
    //  opens every action is omitted -- see file header.)
    // ===================================================================

    // ActionSendResults  (X360 @ 0x82545040)
    bool PostRoundManager::ActionSendResults()
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        BrnServerInterface* lpServerInterface = mpNetworkManager->GetServerInterface();
        CGS_ASSERT_AT(lpServerInterface != 0,
            "lpServerInterface",
            CGS_ARTIST_FILE, 665 /* ARTIST 0x825450D8 */);

        CgsNetwork::ServerInterfaceGames* lpServerInterfaceGames = lpServerInterface->GetGameComponent();
        CGS_ASSERT_AT(lpServerInterfaceGames != 0,
            "lpServerInterfaceGames",
            CGS_ARTIST_FILE, 668 /* ARTIST 0x82545100 */);

        lpServerInterfaceGames->SendGameResult(&mGameResults);
        meSubState = E_SUBSTATE_WAIT_IDLE;
        return true;
    }

    // ActionResume  (X360 @ 0x8256D498, 176 B)
    //   Log the action, switch to the WAIT_RESUME substate and ask the suspension manager to
    //   resume the server interface; ResumeCompleteCallback (0x82567C78) fires when it is done
    //   (ARTIST 0x8256D50C..0x8256D528: li 4 / stw 0xb4, then SuspensionManager::Resume
    //   (0x82544C88) with that callback and `this`).
    bool PostRoundManager::ActionResume()
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        meSubState = E_SUBSTATE_WAIT_RESUME;
        mpNetworkManager->GetSuspensionManager()->Resume(ResumeCompleteCallback, this);
        return true;
    }

    // ActionLeaveGame  (X360 @ 0x82544F78)
    bool PostRoundManager::ActionLeaveGame()
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        meSubState = E_SUBSTATE_WAIT_IDLE;

        // ARTIST re-reads the manager and the games component for each call (no local).
        if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame())
        {
            mpNetworkManager->GetServerInterface()->GetGameComponent()->LeaveGame(0, 1);
        }
        return true;
    }

    // ActionUnstartGame  (X360 @ 0x82545128, 152 B)
    //   Log the action and switch to the WAIT_GAME_UNSTART substate (UpdateWaitGameUnstart
    //   advances once the game has been un-started): ARTIST 0x8254519C li 3 / stw 0xb4.
    bool PostRoundManager::ActionUnstartGame()
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        meSubState = E_SUBSTATE_WAIT_GAME_UNSTART;
        return true;
    }

    // ActionEndGame  (X360 @ 0x82567B18)
    //   Build the end-game data from every player: for each one, fetch its lobby params
    //   and append a {name, player id} record, then hand the data to the games
    //   component's EndGame (vtable slot +0x40). The records are not bounds-checked; the
    //   player count keeps them within the eight the payload holds.
    bool PostRoundManager::ActionEndGame()
    {
        // Declared first: ARTIST 0x82567B48 stores the end-game data's vftable ahead of the log.
        CgsNetwork::ServerInterfaceEndGameData lEndGameData;

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        lEndGameData.Prepare();

        {
            // No PlayerManager local: ARTIST 0x82567C04 re-reads the manager for every call.
            PlayerParams lPlayerParams;
            CgsNetwork::NetworkPlayerID lPlayerID = static_cast<CgsNetwork::NetworkPlayerID>(-1);
            s32 liRecord = 0;
            while (mpNetworkManager->GetPlayerManager()->GetNextPlayerID(&lPlayerID,
                       CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
            {
                lPlayerParams.Prepare();
                mpNetworkManager->GetServerInterface()->GetGameComponent()->GetPlayerParametersByPlayerID(
                    lPlayerID, &lPlayerParams);
                lEndGameData.maPlayerRecords[liRecord].miPlayerID = lPlayerID;
                lEndGameData.maPlayerRecords[liRecord].mpcName    = lPlayerParams.GetName();
                ++liRecord;
            }
        }

        meSubState = E_SUBSTATE_WAIT_IDLE;
        mpNetworkManager->GetServerInterface()->GetGameComponent()->EndGame(&lEndGameData);
        return true;
    }

    // ActionChangePlayerParams  (X360 @ 0x82567810)
    //   Re-push the local player's params with the ready flag cleared and the marked player
    //   reset to none at game end.
    bool PostRoundManager::ActionChangePlayerParams()
    {
        // Declared first: ARTIST 0x82567838 stores the PlayerParams vftable before the log.
        PlayerParams lLocalPlayerParams;

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        BrnServerInterface* lpServerInterface = mpNetworkManager->GetServerInterface();
        CGS_ASSERT_AT(lpServerInterface != 0,
            "lpServerInterface",
            CGS_ARTIST_FILE, 698 /* ARTIST 0x825678B4 */);

        CgsNetwork::ServerInterfaceGames* lpServerInterfaceGames = lpServerInterface->GetGameComponent();
        CGS_ASSERT_AT(lpServerInterfaceGames != 0,
            "lpServerInterfaceGames",
            CGS_ARTIST_FILE, 701 /* ARTIST 0x825678DC */);

        if (lpServerInterfaceGames->IsLocalPlayerInGame())
        {
            CgsNetwork::NetworkPlayerID lLocalNetworkPlayerID = static_cast<CgsNetwork::NetworkPlayerID>(-1);
            if (mpNetworkManager->GetPlayerManager()->GetNextLocalPlayerID(&lLocalNetworkPlayerID))
            {
                lLocalPlayerParams.Prepare();
                lpServerInterfaceGames->GetPlayerParametersByPlayerID(lLocalNetworkPlayerID, &lLocalPlayerParams);
                // ARTIST 0x8256793C..0x8256795C: clear the ready bit (rlwinm 0,30 on mxFlags, 1)
                // and store -1 into the marked-player word (+0x94), not the playing bit.
                lLocalPlayerParams.SetMarkedPlayerID(CgsNetwork::K_INVALID_PLAYER_ID);
                lLocalPlayerParams.SetReady(false);
                lpServerInterfaceGames->UpdatePlayerParameters(lLocalNetworkPlayerID, &lLocalPlayerParams);
            }
        }

        meSubState = E_SUBSTATE_WAIT_IDLE;
        return true;
    }

    // ActionChangeGameParams  (X360 @ 0x82567978)
    //   The host re-pushes the game params with the mode forced to the post-game
    //   lobby mode (15), stashing the previous mode first.
    bool PostRoundManager::ActionChangeGameParams()
    {
        // Declared first: ARTIST 0x82567984..0x825679B4 constructs the GameParams (vftable and the
        // six PlayerParams records) before the log; the destructor chain runs at the exit.
        GameParams lGameParams;

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "Starting action " << __FUNCTION__ << "\n";

        BrnServerInterface* lpServerInterface = mpNetworkManager->GetServerInterface();
        CGS_ASSERT_AT(lpServerInterface != 0,
            "lpServerInterface",
            CGS_ARTIST_FILE, 750 /* ARTIST 0x82567A40 */);

        CgsNetwork::ServerInterfaceGames* lpServerInterfaceGames = lpServerInterface->GetGameComponent();
        CGS_ASSERT_AT(lpServerInterfaceGames != 0,
            "lpServerInterfaceGames",
            CGS_ARTIST_FILE, 753 /* ARTIST 0x82567A68 */);

        if (lpServerInterfaceGames->IsLocalPlayerInGame())
        {
            lGameParams.Prepare();
            lpServerInterfaceGames->GetGameParameters(&lGameParams);

            const s32 liGameMode = lGameParams.GameMode();
            lGameParams.SetPreviousGameMode(liGameMode);
            lGameParams.SetGameMode(15);
            lGameParams.UnlockGame();

            lpServerInterfaceGames->UpdateGameParameters(&lGameParams);
        }

        meSubState = E_SUBSTATE_WAIT_IDLE;
        return true;
    }
}
