#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkTeamSelectionManager.cpp"
#include "GameSource/Network/Managers/BrnNetworkTeamSelectionManager.h"
#include "GameSource/Network/BrnNetworkManager.h"          // BrnNetwork::BrnNetworkManager (GetPlayerManager/GetServerInterface/GetActiveRaceCarIndex/GetCurrentFrame)
#include "GameSource/Network/BrnServerInterface.h"         // BrnNetwork::BrnServerInterface::GetGameComponent
#include "GameSource/Network/BrnNetworkModuleIO.h"         // BrnNetworkModuleIO::OutputBuffer / NetworkEventQueue
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"   // CgsNetwork::PlayerManager
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"   // CgsNetwork::NetworkPlayer (Register/UnRegisterMessageType)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h" // ServerInterfaceGames
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h" // BrnNetwork::PlayerParams (stack lobby params)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"       // CgsModule::VariableEventQueue<14000,16>
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"         // CGS_ASSERT

#include <cstddef>                                         // offsetof (uncalled layout pin)

// Reconstructed from BURNOUT_X360_ARTIST.XEX (no DecFIGS DWARF for this TU):
//   Construct                          @ 0x82573938   AddPlayer                     @ 0x82556F00
//   Destruct                           @ 0x8254B7E8   RemovePlayer                  @ 0x82557018
//   Disconnected                       @ 0x82557100   InitialiseUpdateArray         @ 0x8255E738
//   InitialiseActionArray              @ 0x8256FF10   StartTeamSelection            @ 0x8254BB58
//   StartProcess                       @ 0x8254B978   SetNextAction                 @ 0x8254BA70
//   ProcessBeforeSimulation            @ 0x825656D8   ProcessAfterSimulation        @ 0x8254B8B0
//   ActionAssignCoopStuntRunTeams      @ 0x8254BC48   ActionBroadcastFinalTeamSelection @ 0x82557178
//   ActionAssignFFAStuntRunTeams       @ 0x8256C278   ActionAutobalanceStuntRunTeams    @ 0x8256C4C8
//   _TeamSelectionMessageArrivedCallback @ 0x8254BE78
//   (UpdateWaitIdle @ 0x82556EE8 / ActionWaitFinalTeamSelection @ 0x8254BE60 are inline in the header.)

namespace BrnNetwork
{
    // The concrete network event queue behind the OutputBuffer's incomplete NetworkEventQueue
    // forward (same pattern as BrnChallengeSuccessManager.cpp / BrnEventScoresManager.cpp).
    namespace
    {
        typedef CgsModule::VariableEventQueue<14000, 16> NetworkEventQueueConcrete;

        inline NetworkEventQueueConcrete* AsConcreteQueue(
            BrnNetworkModuleIO::NetworkEventQueue* lpQueue)
        {
            return reinterpret_cast<NetworkEventQueueConcrete*>(lpQueue);
        }
    }

    // ---------------------------------------------------------------------------------
    // InitialiseUpdateArray @ 0x8255E738
    //   Seeds the two update-state drivers (idle no-op @ [0], UpdateWaitIdle @ [1]) and asserts
    //   neither slot is null.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::InitialiseUpdateArray()
    {
        for (s32 liInit = 0; liInit < KI_NUM_UPDATE_FUNCTIONS; ++liInit)
            maUpdateFunctions[liInit] = 0;

        maUpdateFunctions[0] = &TeamSelectionManager::UpdateNone;
        maUpdateFunctions[1] = &TeamSelectionManager::UpdateWaitIdle;

        for (s32 liIndex = 0; liIndex < KI_NUM_UPDATE_FUNCTIONS; ++liIndex)
            CGS_ASSERT_AT(maUpdateFunctions[liIndex] != 0,
                "No update function supplied for this sub state",
                CGS_ARTIST_FILE, 113 /* ARTIST 0x8255E7A0 */);
    }

    // ---------------------------------------------------------------------------------
    // InitialiseActionArray @ 0x8256FF10
    //   Seeds the five process-action drivers, asserts none is null, fills the per-process action
    //   table with the KI_NO_ACTION sentinel, then writes the real action indices and asserts no
    //   active process slot is left as the sentinel.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::InitialiseActionArray()
    {
        for (s32 liInit = 0; liInit < KI_NUM_ACTION_FUNCTIONS; ++liInit)
            maActionFunctions[liInit] = 0;

        maActionFunctions[0] = &TeamSelectionManager::ActionAssignFFAStuntRunTeams;
        maActionFunctions[1] = &TeamSelectionManager::ActionAssignCoopStuntRunTeams;
        maActionFunctions[2] = &TeamSelectionManager::ActionAutobalanceStuntRunTeams;
        maActionFunctions[3] = &TeamSelectionManager::ActionBroadcastFinalTeamSelection;
        maActionFunctions[4] = &TeamSelectionManager::ActionWaitFinalTeamSelection;

        for (s32 liCheck = 0; liCheck < KI_NUM_ACTION_FUNCTIONS; ++liCheck)
            CGS_ASSERT_AT(maActionFunctions[liCheck] != 0, "No update function supplied for this substate", CGS_ARTIST_FILE, 147);

        // Fill every action slot with the "no action" sentinel (X360 fills 8 slots with 5).
        for (s32 liFill = 0; liFill < KI_NUM_PROCESSES * KI_ACTIONS_PER_PROCESS; ++liFill)
            maProcessActions[liFill] = KI_NO_ACTION;

        // Write the real action indices per process (X360 stores: [0]=0,[2]=1,[4]=2,[5]=3,[6]=4).
        maProcessActions[0] = 0;   // FFA:               action 0
        maProcessActions[2] = 1;   // co-op:             action 1
        maProcessActions[4] = 2;   // autobalance host:  action 2
        maProcessActions[5] = 3;   // autobalance host:  then broadcast
        maProcessActions[6] = 4;   // autobalance client: wait-for-final

        // Assert no active process row was left with the sentinel still in slot 0 (X360 walks the
        // 4 process rows at stride 2 and asserts slot[0] != 5).
        for (s32 liProcess = 0; liProcess < KI_NUM_PROCESSES; ++liProcess)
            CGS_ASSERT_STREAM_AT(maProcessActions[liProcess * KI_ACTIONS_PER_PROCESS] != KI_NO_ACTION,
                       "No actions supplied for this process", CGS_ARTIST_FILE, 181);
    }

    // ---------------------------------------------------------------------------------
    // Construct @ 0x82573938
    //   Constructs every per-player slot's two messages (and frees the slot), clears the active-
    //   race-car team table, seeds the state-machine scalars, asserts the network manager, and
    //   builds the two function-pointer tables.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::Construct( BrnNetworkManager* lpNetworkManager )
    {
        for (s32 liPlayer = 0; liPlayer < KI_MAX_PLAYERS; ++liPlayer)
        {
            maTeamSelectionData[liPlayer].mPlayerID = KI_INVALID_PLAYER_ID;
            maTeamSelectionData[liPlayer].mMessageSend.Construct();
            maTeamSelectionData[liPlayer].mMessageRecv.Construct();
        }

        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            maActiveRaceCarTeam[leCar].mPlayerID = KI_INVALID_PLAYER_ID;
            maActiveRaceCarTeam[leCar].miTeam    = 0;
        }

        miNumPlayersAssigned     = 0;
        mbReceivedFinalSelection = false;
        mpNetworkManager         = lpNetworkManager;
        CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 71);

        mu8ActionIndex        = 0;
        mpfCompletionCallback = 0;
        mpCompletionUserData  = 0;
        meUpdateState         = 0;
        meCurrentProcess      = KI_PROCESS_NONE;   // 4
        meSubState            = KI_SUBSTATE_IDLE;   // 2

        InitialiseUpdateArray();
        InitialiseActionArray();
    }

    // ---------------------------------------------------------------------------------
    // Prepare / Release: nothing to acquire or free, always ready.
    // ---------------------------------------------------------------------------------
    bool TeamSelectionManager::Prepare()
    {
        return true;
    }

    bool TeamSelectionManager::Release()
    {
        return true;
    }

    // ---------------------------------------------------------------------------------
    // Destruct @ 0x8254B7E8
    //   Resets the state-machine scalars and the network-manager pointer, re-Constructs every
    //   slot's two messages (and frees the slot), and clears the active-race-car team table.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::Destruct()
    {
        mu8ActionIndex        = 0;
        meSubState            = KI_SUBSTATE_IDLE;   // 2
        meCurrentProcess      = KI_PROCESS_NONE;    // 4
        mpfCompletionCallback = 0;
        mpCompletionUserData  = 0;
        meUpdateState         = 0;
        mpNetworkManager      = 0;

        for (s32 liPlayer = 0; liPlayer < KI_MAX_PLAYERS; ++liPlayer)
        {
            maTeamSelectionData[liPlayer].mPlayerID = KI_INVALID_PLAYER_ID;
            maTeamSelectionData[liPlayer].mMessageSend.Construct();
            maTeamSelectionData[liPlayer].mMessageRecv.Construct();
        }

        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            maActiveRaceCarTeam[leCar].mPlayerID = KI_INVALID_PLAYER_ID;
            maActiveRaceCarTeam[leCar].miTeam    = 0;
        }

        miNumPlayersAssigned     = 0;
        mbReceivedFinalSelection = false;
    }

    // ---------------------------------------------------------------------------------
    // GetTeamSelectionDataEntry  (the slot-scan shared by RemovePlayer / the broadcast)
    // ---------------------------------------------------------------------------------
    TeamSelectionManager::TeamSelectionData*
    TeamSelectionManager::GetTeamSelectionDataEntry( NetworkPlayerID lPlayerID )
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
        {
            if (maTeamSelectionData[liIndex].mPlayerID == lPlayerID)
                return &maTeamSelectionData[liIndex];
        }
        return 0;
    }

    // ---------------------------------------------------------------------------------
    // AddPlayer @ 0x82556F00
    //   Looks the joined player up in the registry; if present, claims the first FREE slot
    //   (mPlayerID == -1, asserting one exists), registers the team-select reliable message type
    //   on that player (type 43, length 116, the slot's send/recv messages, the arrived callback,
    //   a no-op delivered callback, manager `this` as user data), then stamps the slot id.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::AddPlayer( NetworkPlayerID lPlayerID )
    {
        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 502 /* ARTIST 0x82556F3C */);
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0,
            "mpNetworkManager->GetPlayerManager()",
            CGS_ARTIST_FILE, 503 /* ARTIST 0x82556F64 */);

        CgsNetwork::PlayerManager* lpPlayerManager = mpNetworkManager->GetPlayerManager();
        CgsNetwork::NetworkPlayer* lpNetworkPlayer = lpPlayerManager->GetPlayerByID(lPlayerID);

        if (lpNetworkPlayer != 0)
        {
            // The free slot is the one tracking the invalid id (the sibling SelectedRoutesManager::
            // AddPlayer's DWARF has lpDataEntry but no loop index: the search is the inlined helper).
            TeamSelectionData* lpDataEntry = GetTeamSelectionDataEntry(KI_INVALID_PLAYER_ID);
            CGS_ASSERT_AT(lpDataEntry != 0,
                "lpDataEntry",
                CGS_ARTIST_FILE, 514 /* ARTIST 0x82556FD8 */);

            lpNetworkPlayer->RegisterMessageType(
                KI_TEAM_SELECT_MESSAGE_TYPE,
                static_cast<s32>(sizeof(TeamSelectMessage)),   // console 0x74
                &lpDataEntry->mMessageSend,
                &lpDataEntry->mMessageRecv,
                _TeamSelectionMessageArrivedCallback,
                _TeamSelectionMessageDeliveredCallback,
                this);

            lpDataEntry->mPlayerID = lPlayerID;
        }
    }

    // ---------------------------------------------------------------------------------
    // RemovePlayer @ 0x82557018
    //   Frees the slot tracking lPlayerID (mark free + re-Construct its two messages), then -- if
    //   the player is still in the registry -- unregisters the reliable message type from it.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::RemovePlayer( NetworkPlayerID lPlayerID )
    {
        TeamSelectionData* lpEntry = GetTeamSelectionDataEntry(lPlayerID);
        if (lpEntry != 0)
        {
            lpEntry->mPlayerID = KI_INVALID_PLAYER_ID;
            lpEntry->mMessageSend.Construct();
            lpEntry->mMessageRecv.Construct();
        }

        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 554 /* ARTIST 0x825570A4 */);
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0,
            "mpNetworkManager->GetPlayerManager()",
            CGS_ARTIST_FILE, 555 /* ARTIST 0x825570CC */);

        CgsNetwork::PlayerManager* lpPlayerManager = mpNetworkManager->GetPlayerManager();
        CgsNetwork::NetworkPlayer* lpNetworkPlayer = lpPlayerManager->GetPlayerByID(lPlayerID);
        if (lpNetworkPlayer != 0)
            lpNetworkPlayer->UnRegisterMessageType(KI_TEAM_SELECT_MESSAGE_TYPE);
    }

    // ---------------------------------------------------------------------------------
    // Disconnected @ 0x82557100
    //   Session-wide teardown: RemovePlayer every still-tracked slot (asserting it was freed).
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::Disconnected()
    {
        for (s32 liPlayerIndex = 0; liPlayerIndex < KI_MAX_PLAYERS; ++liPlayerIndex)
        {
            if (maTeamSelectionData[liPlayerIndex].mPlayerID != KI_INVALID_PLAYER_ID)
            {
                RemovePlayer(maTeamSelectionData[liPlayerIndex].mPlayerID);
                CGS_ASSERT_AT(maTeamSelectionData[liPlayerIndex].mPlayerID == KI_INVALID_PLAYER_ID,
                    "maTeamSelectionData[liPlayerIndex].mPlayerID == CgsNetwork::K_INVALID_PLAYER_ID",
                        CGS_ARTIST_FILE, 584 /* ARTIST 0x8255714C */);

            }
        }
    }

    // ---------------------------------------------------------------------------------
    // StartProcess @ 0x8254B978
    //   Asserts no process is already running, captures the completion callback + user data + the
    //   process selector, resets the action cursor, and arms the update state machine.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::StartProcess( s32 leProcess, CompletionCallback lpfCompletionCallback,
                                             void* lpUserData )
    {
        CGS_ASSERT_STREAM_AT(mpfCompletionCallback == 0, "Process already started! meCurrentProcess=" << meCurrentProcess << " when trying to start leProcess=" << leProcess, CGS_ARTIST_FILE, 414);

        mpfCompletionCallback = lpfCompletionCallback;
        mpCompletionUserData  = lpUserData;
        meCurrentProcess      = leProcess;
        mu8ActionIndex        = 0;
        meUpdateState         = 1;
    }

    // ---------------------------------------------------------------------------------
    // StartTeamSelection @ 0x8254BB58
    //   Maps the game-state launch type onto a process selector (autobalance splits on whether the
    //   local player is the host) and starts it. For any other launch type just fires the
    //   completion callback with success.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::StartTeamSelection( s32 liLaunchType,
                                                   CompletionCallback lpfCompletionCallback,
                                                   void* lpUserData )
    {
        // One StartProcess per arm (no process local): ARTIST tail-merges the four calls onto
        // one bl 0x8254BC3C and selects r4 per arm (li 2 / bne / li 3 for autobalance).
        switch (liLaunchType)
        {
            case KI_LAUNCH_TYPE_AUTOBALANCE: // 12
            {
                CGS_ASSERT_AT(mpNetworkManager != 0,
                    "mpNetworkManager",
                    CGS_ARTIST_FILE, 610 /* ARTIST 0x8254BBE0 */);
                CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0,
                    "mpNetworkManager->GetServerInterface()",
                    CGS_ARTIST_FILE, 611 /* ARTIST 0x8254BC08 */);

                if (mpNetworkManager->GetServerInterface()->GetGameComponent()->IsLocalPlayerHost())
                    StartProcess(KI_PROCESS_AUTOBALANCE_HOST, lpfCompletionCallback, lpUserData);   // 2
                else
                    StartProcess(KI_PROCESS_AUTOBALANCE_CLIENT, lpfCompletionCallback, lpUserData); // 3
                return;
            }
            case KI_LAUNCH_TYPE_FFA: // 14
                StartProcess(KI_PROCESS_FFA, lpfCompletionCallback, lpUserData);
                return;
            case KI_LAUNCH_TYPE_COOP: // 17
                StartProcess(KI_PROCESS_COOP, lpfCompletionCallback, lpUserData);
                return;
            default:
                if (lpfCompletionCallback != 0)
                    lpfCompletionCallback(true, lpUserData);
                return;
        }
    }

    // ---------------------------------------------------------------------------------
    // SetNextAction @ 0x8254BA70
    //   Drives one action of the current process. If the action cursor reached the end of the
    //   process (index == 2) or the slot holds the no-action sentinel, the process is finished:
    //   reset and fire the completion callback with success. Otherwise run the action; on success
    //   advance the cursor, on failure reset and fire the completion callback with failure.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::SetNextAction()
    {
        const u32 luActionCursor = mu8ActionIndex;
        const s32 leAction = maProcessActions[KI_ACTIONS_PER_PROCESS * meCurrentProcess + luActionCursor];

        if (luActionCursor == KI_ACTIONS_PER_PROCESS || leAction == KI_NO_ACTION)
        {
            CompletionCallback lpfCallback = mpfCompletionCallback;
            void*              lpUserData  = mpCompletionUserData;
            meUpdateState         = 0;
            mpfCompletionCallback = 0;
            mpCompletionUserData  = 0;
            if (lpfCallback != 0)
                lpfCallback(true, lpUserData);
            return;
        }

        if ((this->*maActionFunctions[leAction])())
        {
            ++mu8ActionIndex;
            return;
        }

        CompletionCallback lpfCallback = mpfCompletionCallback;
        void*              lpUserData  = mpCompletionUserData;
        meUpdateState         = 0;
        mpfCompletionCallback = 0;
        mpCompletionUserData  = 0;
        if (lpfCallback != 0)
            lpfCallback(false, lpUserData);
    }

    // ---------------------------------------------------------------------------------
    // ProcessAfterSimulation @ 0x8254B8B0
    //   Runs the current update-state driver (asserting it is present).
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::ProcessAfterSimulation()
    {
        CGS_ASSERT_STREAM_AT(maUpdateFunctions[meUpdateState] != 0, "No update function supplied for the current process substate", CGS_ARTIST_FILE, 349);

        (this->*maUpdateFunctions[meUpdateState])();
    }

    // ---------------------------------------------------------------------------------
    // ProcessBeforeSimulation @ 0x825656D8
    //   Substate 0: if a final selection arrived, advance to substate 1.
    //   Substate 1: copy the active-race-car team ids into a stack event, publish it onto the
    //               OutputBuffer's network event queue (event id 21, 32 bytes), advance to
    //               substate 2, and assert every active-race-car slot now holds a team.
    //   Substate >= 2: nothing.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::ProcessBeforeSimulation( BrnNetworkModuleIO::OutputBuffer* lpOutput )
    {
        if (meSubState < 1)
        {
            if (mbReceivedFinalSelection)
            {
                meSubState               = 1;
                mbReceivedFinalSelection = false;
            }
            return;
        }
        if (meSubState != 1)
            return;

        // Copy each active-race-car slot's team id into the 32-byte event payload (8 s32 teams).
        s32 laTeams[KI_MAX_ACTIVE_RACE_CARS];
        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
            laTeams[leCar] = maActiveRaceCarTeam[leCar].miTeam;

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 301);
        CGS_ASSERT_AT(lpOutput->GetNetworkEventQueue() != 0, "lpOutput->GetNetworkEventQueue()", CGS_ARTIST_FILE, 302);

        AsConcreteQueue(lpOutput->GetNetworkEventQueue())->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(laTeams),
            KI_OUTEVENT_TEAM_SELECTION, KI_OUTEVENT_TEAM_SELECTION_SIZE);

        meSubState = 2;

        // Assert every active-race-car slot now holds a (non-zero) team.
        s32 liNumOnTeams = 0;
        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            if (maActiveRaceCarTeam[leCar].miTeam != 0)
                ++liNumOnTeams;
        }
        CGS_ASSERT_STREAM_AT(miNumPlayersAssigned == liNumOnTeams,
            "Outputting teams when some players are not on one\n", CGS_ARTIST_FILE, 323);
    }

    // ---------------------------------------------------------------------------------
    // ActionAssignCoopStuntRunTeams @ 0x8254BC48
    //   Clears the active-race-car team table, then assigns every in-game player to the single
    //   co-op team (KI_COOP_TEAM), keyed by their active-race-car index, and arms the output.
    // ---------------------------------------------------------------------------------
    bool TeamSelectionManager::ActionAssignCoopStuntRunTeams()
    {
        CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 734);
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 735);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 739);

        CgsNetwork::PlayerManager*       lpPlayerManager = mpNetworkManager->GetPlayerManager();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            maActiveRaceCarTeam[leCar].mPlayerID = KI_INVALID_PLAYER_ID;
            maActiveRaceCarTeam[leCar].miTeam    = 0;
        }
        miNumPlayersAssigned = 0;

        NetworkPlayerID lPlayerID = KI_INVALID_PLAYER_ID;
        while (lpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
        {
            if (lpGames->IsPlayerInGame(lPlayerID))
            {
                const s32 liActiveRaceCarIndex = mpNetworkManager->GetActiveRaceCarIndex(lPlayerID);
                CGS_ASSERT_STREAM_AT(liActiveRaceCarIndex != -1,
                    "Trying to assign a team to a player with no race car index\n", CGS_ARTIST_FILE, 762);

                maActiveRaceCarTeam[liActiveRaceCarIndex].miTeam    = KI_COOP_TEAM;
                maActiveRaceCarTeam[liActiveRaceCarIndex].mPlayerID = lPlayerID;
                ++miNumPlayersAssigned;
            }
        }

        meSubState = 1;
        return true;
    }

    // ---------------------------------------------------------------------------------
    // ActionAssignFFAStuntRunTeams @ 0x8256C278
    //   Same skeleton as the co-op action, but every in-game player gets its OWN team: fetch that
    //   player's lobby parameters and derive the team from its player-colour index (team =
    //   colour + 1, so the colours 0..N map onto teams 1..N+1). Arms the output substate.
    // ---------------------------------------------------------------------------------
    bool TeamSelectionManager::ActionAssignFFAStuntRunTeams()
    {
        CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 669);
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 670);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 674);

        CgsNetwork::PlayerManager*        lpPlayerManager = mpNetworkManager->GetPlayerManager();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        miNumPlayersAssigned = 0;
        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            maActiveRaceCarTeam[leCar].mPlayerID = KI_INVALID_PLAYER_ID;
            maActiveRaceCarTeam[leCar].miTeam    = 0;
        }

        NetworkPlayerID lPlayerID = KI_INVALID_PLAYER_ID;
        while (lpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
        {
            if (lpGames->IsPlayerInGame(lPlayerID))
            {
                // The stack-built lobby params (X360 seeds the leaf vptr off_82083550 here, then
                // restores the base chain's off_8207C88C at scope end -- the inlined ctor/dtor).
                PlayerParams lPlayerParams;
                lPlayerParams.PreparePattern();
                lpGames->GetPlayerParametersByPlayerID(lPlayerID, &lPlayerParams);

                const s32 liActiveRaceCarIndex = mpNetworkManager->GetActiveRaceCarIndex(lPlayerID);
                CGS_ASSERT_STREAM_AT(liActiveRaceCarIndex != -1,
                    "Trying to assign a team to a player with no race car index\n", CGS_ARTIST_FILE, 703);

                // X360: lbz mData.mi8PlayerColourIndex ; extsb ; addi 1.
                const s32 liTeam = lPlayerParams.GetPlayerColourIndex() + 1;

                maActiveRaceCarTeam[liActiveRaceCarIndex].mPlayerID = lPlayerID;
                maActiveRaceCarTeam[liActiveRaceCarIndex].miTeam    = liTeam;
                ++miNumPlayersAssigned;
            }
        }

        meSubState = 1;
        return true;
    }

    // ---------------------------------------------------------------------------------
    // ActionAutobalanceStuntRunTeams @ 0x8256C4C8
    //   Same skeleton again, but the team is the parity of the player-colour index: an EVEN colour
    //   goes on team 2, an ODD colour on team 1 -- splitting the lobby into two balanced sides.
    //   Unlike the FFA/co-op actions this one does NOT arm the output substate; the autobalance
    //   process runs the broadcast action next, which does.
    // ---------------------------------------------------------------------------------
    bool TeamSelectionManager::ActionAutobalanceStuntRunTeams()
    {
        CGS_ASSERT_AT(mpNetworkManager != 0, "mpNetworkManager", CGS_ARTIST_FILE, 793);
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0, "mpNetworkManager->GetPlayerManager()", CGS_ARTIST_FILE, 794);
        CGS_ASSERT_AT(mpNetworkManager->GetServerInterface() != 0, "mpNetworkManager->GetServerInterface()", CGS_ARTIST_FILE, 798);

        CgsNetwork::PlayerManager*        lpPlayerManager = mpNetworkManager->GetPlayerManager();
        CgsNetwork::ServerInterfaceGames* lpGames =
            mpNetworkManager->GetServerInterface()->GetGameComponent();

        miNumPlayersAssigned = 0;
        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
        {
            maActiveRaceCarTeam[leCar].mPlayerID = KI_INVALID_PLAYER_ID;
            maActiveRaceCarTeam[leCar].miTeam    = 0;
        }

        NetworkPlayerID lPlayerID = KI_INVALID_PLAYER_ID;
        while (lpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_ALL_PLAYERS))
        {
            if (lpGames->IsPlayerInGame(lPlayerID))
            {
                PlayerParams lPlayerParams;
                lPlayerParams.PreparePattern();
                lpGames->GetPlayerParametersByPlayerID(lPlayerID, &lPlayerParams);

                const s32 liActiveRaceCarIndex = mpNetworkManager->GetActiveRaceCarIndex(lPlayerID);
                CGS_ASSERT_STREAM_AT(liActiveRaceCarIndex != -1,
                    "Trying to assign a team to a player with no race car index\n", CGS_ARTIST_FILE, 827);

                // X360 computes this branchlessly as `((cntlzw(colour & 1) >> 5) & 1) + 1`: the
                // count-leading-zeros of a single bit is 32 when the bit is clear and 31 when it is
                // set, so bit 5 of the count IS the "(colour & 1) == 0" predicate. Even colour -> 2,
                // odd colour -> 1.
                const s32 liTeam = ((lPlayerParams.GetPlayerColourIndex() & 1) == 0) ? 2 : 1;

                maActiveRaceCarTeam[liActiveRaceCarIndex].mPlayerID = lPlayerID;
                maActiveRaceCarTeam[liActiveRaceCarIndex].miTeam    = liTeam;
                ++miNumPlayersAssigned;
            }
        }

        return true;
    }

    // ---------------------------------------------------------------------------------
    // ActionBroadcastFinalTeamSelection @ 0x82557178
    //   For every finalised player that is NOT the local player, find its team-selection slot and
    //   send it the final team table (the active-race-car team table reinterpreted as the message
    //   PlayerTeamInfo[] payload; numTeams 1, autobalance false, finalSelection true). Arms output.
    // ---------------------------------------------------------------------------------
    bool TeamSelectionManager::ActionBroadcastFinalTeamSelection()
    {
        CGS_ASSERT_AT(mpNetworkManager != 0,
            "mpNetworkManager",
            CGS_ARTIST_FILE, 864 /* ARTIST 0x825571B0 */);
        CGS_ASSERT_AT(mpNetworkManager->GetPlayerManager() != 0,
            "mpNetworkManager->GetPlayerManager()",
            CGS_ARTIST_FILE, 865 /* ARTIST 0x825571D8 */);

        CgsNetwork::PlayerManager* lpPlayerManager = mpNetworkManager->GetPlayerManager();
        const NetworkPlayerID lLocalPlayerID = lpPlayerManager->GetLocalPlayerID();

        // The active-race-car team table IS the wire PlayerTeamInfo[] payload (both are the 8-byte
        // {NetworkPlayerID, s32 team} record); reinterpret it for PrepareForSend.
        const TeamSelectMessage::PlayerTeamInfo* lpaPlayerTeamInfo =
            reinterpret_cast<const TeamSelectMessage::PlayerTeamInfo*>(maActiveRaceCarTeam);

        const u16 lu16Frame = static_cast<u16>(mpNetworkManager->GetCurrentFrame() % 0xFFFFu);

        NetworkPlayerID lPlayerID = KI_INVALID_PLAYER_ID;
        while (lpPlayerManager->GetNextPlayerID(&lPlayerID,
                                                CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            const bool lbIsLocalPlayer = (lLocalPlayerID == lPlayerID) && (lPlayerID != KI_INVALID_PLAYER_ID);
            if (!lbIsLocalPlayer)
            {
                TeamSelectionData* lpTeamSelectionData = GetTeamSelectionDataEntry(lPlayerID);
                CGS_ASSERT_AT(lpTeamSelectionData != 0,
                    "lpTeamSelectionData",
                    CGS_ARTIST_FILE, 877 /* ARTIST 0x82557290 */);

                lpTeamSelectionData->mMessageSend.PrepareForSend(
                    lu16Frame, lpaPlayerTeamInfo, miNumPlayersAssigned,
                    /*liNumTeams*/ 1, /*lbAutobalance*/ false, /*lbFinalSelection*/ true);
            }
        }

        meSubState = 1;
        return true;
    }

    // ---------------------------------------------------------------------------------
    // _TeamSelectionMessageArrivedCallback @ 0x8254BE78
    //   Remote receipt of the host's final team table: Retrieve the message, and (only for the
    //   FINAL selection) clear the active-race-car team table, then for each player in the table
    //   look its active-race-car index up and store {player id, team} there. Latch the count and
    //   the "received final selection" flag.
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::_TeamSelectionMessageArrivedCallback(
        CgsNetwork::ReliableMessage* lpMessage,
        NetworkPlayerID /*lSendingPlayerID*/,
        void* lpUserData )
    {
        CGS_ASSERT_AT(lpMessage != 0, "lpTeamSelectMessage", CGS_ARTIST_FILE, 961);

        TeamSelectMessage* lpTeamSelectMessage = reinterpret_cast<TeamSelectMessage*>(lpMessage);
        TeamSelectMessage::PlayerTeamInfo laPlayerTeamInfo[KI_TEAM_SELECT_MAX_PLAYERS];
        s32  liNumPlayers   = 0;
        s32  liNumTeams     = 0;
        bool lbAutobalance  = false;
        bool lbFinalSelection = false;

        const bool lbRetrieved = lpTeamSelectMessage->Retrieve(
            laPlayerTeamInfo, &liNumPlayers, &liNumTeams, &lbAutobalance, &lbFinalSelection);
        CGS_ASSERT_AT(lbRetrieved,
                   "lpTeamSelectMessage->Retrieve( laPlayerTeamInfo, &liNumPlayers, &liNumTeams, &lbAutobalance, &lbFinalSelection )", CGS_ARTIST_FILE, 968);
        CGS_ASSERT_AT(lbFinalSelection, "lbFinalSelection", CGS_ARTIST_FILE, 971);

        if (lbFinalSelection)
        {
            TeamSelectionManager* lpTeamSelectionManager =
                reinterpret_cast<TeamSelectionManager*>(lpUserData);
            CGS_ASSERT_AT(lpTeamSelectionManager != 0, "lpTeamSelectionManager", CGS_ARTIST_FILE, 980);

            lpTeamSelectionManager->miNumPlayersAssigned = 0;
            for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
            {
                lpTeamSelectionManager->maActiveRaceCarTeam[leCar].miTeam    = 0;
                lpTeamSelectionManager->maActiveRaceCarTeam[leCar].mPlayerID = KI_INVALID_PLAYER_ID;
            }

            for (s32 liPlayer = 0; liPlayer < liNumPlayers; ++liPlayer)
            {
                CGS_ASSERT_AT(lpTeamSelectionManager->mpNetworkManager != 0,
                           "lpTeamSelectionManager->mpNetworkManager", CGS_ARTIST_FILE, 994);

                const s32 liActiveRaceCarIndex =
                    lpTeamSelectionManager->mpNetworkManager->GetActiveRaceCarIndex(laPlayerTeamInfo[liPlayer].mPlayerID);
                CGS_ASSERT_STREAM_AT(liActiveRaceCarIndex != -1,
                    "Trying to assign a team to a player with no race car index\n", CGS_ARTIST_FILE, 997);

                ActiveRaceCarTeam& lSlot =
                    lpTeamSelectionManager->maActiveRaceCarTeam[liActiveRaceCarIndex];
                lSlot.mPlayerID = laPlayerTeamInfo[liPlayer].mPlayerID;
                lSlot.miTeam    = laPlayerTeamInfo[liPlayer].miTeam;
            }

            lpTeamSelectionManager->miNumPlayersAssigned     = liNumPlayers;
            lpTeamSelectionManager->mbReceivedFinalSelection = true;
        }
    }

    // ---------------------------------------------------------------------------------
    // _TeamSelectionMessageDeliveredCallback -- empty; ARTIST folds it into the shared bare
    //   `blr` 0x8284CB38, whose address AddPlayer registers (0x82556FE4).
    // ---------------------------------------------------------------------------------
    void TeamSelectionManager::_TeamSelectionMessageDeliveredCallback(
        bool /*lbDelivered*/, bool /*lbWasReliable*/, CgsNetwork::SignalMessage* /*lpMessage*/,
        NetworkPlayerID /*lToPlayerID*/, void* /*lpUserData*/ )
    {
    }


    // Uncalled layout pin. The committed TeamSelectMessage base is reconstructed larger than the
    // X360 original, so the ABSOLUTE byte offsets do NOT survive onto the LLP64 gate host; only the
    // pointer-INVARIANT intra-record facts the asm relies on are pinned -- the 8-byte
    // {NetworkPlayerID, s32} stride of both the team table and the broadcast PlayerTeamInfo payload
    // (they alias each other in ActionBroadcastFinalTeamSelection), and the per-slot field order.
    void TeamSelectionManager_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(TeamSelectionManager::ActiveRaceCarTeam) == 8),
                      "ActiveRaceCarTeam is an 8-byte {NetworkPlayerID, s32 team} pair");
        CGS_STATIC_ASSERT((offsetof(TeamSelectionManager::ActiveRaceCarTeam, mPlayerID) == 0),
                      "ActiveRaceCarTeam.mPlayerID @ +0x00");
        CGS_STATIC_ASSERT((offsetof(TeamSelectionManager::ActiveRaceCarTeam, miTeam) == 4),
                      "ActiveRaceCarTeam.miTeam @ +0x04");
        // The broadcast aliases maActiveRaceCarTeam onto the message PlayerTeamInfo payload, so the
        // two records must share their size + field order.
        CGS_STATIC_ASSERT((sizeof(TeamSelectMessage::PlayerTeamInfo) == sizeof(TeamSelectionManager::ActiveRaceCarTeam)),
                      "ActiveRaceCarTeam aliases the wire PlayerTeamInfo record in the broadcast");
        CGS_STATIC_ASSERT((offsetof(TeamSelectionManager::TeamSelectionData, mMessageRecv)
                          == offsetof(TeamSelectionManager::TeamSelectionData, mMessageSend) + sizeof(TeamSelectMessage)),
                      "the recv message immediately follows the send message in a TeamSelectionData slot");
    }
} // namespace BrnNetwork

#undef CGS_ARTIST_FILE
