// ===================================================================================
// BrnNetwork::NetworkGamerCardManagerX360 -- behaviour
//   b5-decomp/src/GameSource/Network/Managers/X360/BrnNetworkGamerCardManagerX360.cpp
//
// The 21 X360-recovered members of the Xbox-360 gamer-card / player-profile-card manager.
// Layout, dispatch-table contents and every constant below are grounded in the recovered
// asm (see the owning header for the per-offset map and the dispatch-table dimensions).
//
// The state machine is a tiny three-level table walk:
//   * meProcess (KI_PROCESS_NONE == idle) selects a row of maProcessActions[meProcess*4 + i];
//   * SetNextAction reads the next action id from that row and dispatches mapActionFunctions[id];
//   * meSubState selects the per-frame mapUpdateFunctions[meSubState] that ProcessBeforeSimulation
//     ticks, which (on completion) calls SetNextAction to advance the action cursor.
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/X360/BrnNetworkGamerCardManagerX360.cpp"
#include "GameSource/Network/Managers/X360/BrnNetworkGamerCardManagerX360.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations

#include "GameSource/Network/BrnServerInterface.h"  // BrnServerInterface::GetPlayerInfoComponent / GetGameComponent
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h" // ServerInterfacePlayerInfo (GetStatus / GetLastError / ClearLastError)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"      // ServerInterfaceGames (IsLocalPlayerInGame / IsPlayerInGame / GetPlayerParametersByPlayerName)
#include "GameSource/Network/Parameters/BrnNetworkPlayerParamsClass.h" // BrnNetwork::PlayerParams (stack params object for ShowGamerCard)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"  // CGS_ASSERT

#include <cstring>   // std::memcpy (X360 GetXuidForPlayer / ShowGamerCard)

// Xbox Guide / Live entry points used by the show / sign-in / notification paths: the XDK's own
// declarations (XShowGamerCardUI, XShowSigninUI, XUserGetSigninState, XNotifyCreateListener,
// XNotifyGetNext, CloseHandle).
#include <xtl.h>

#include "dirtyaddr.h"   // DirtyAddrToHostAddr

namespace BrnNetwork
{
    // X360 0x8254CA78 -- fill maProcessActions with the per-process action sequences.
    // Every slot starts at KI_NO_ACTION (3); the real action ids are then written in. The
    // trailing assert loop walks the 5 processes and fires if a process's FIRST action slot
    // is still KI_NO_ACTION (no actions supplied).
    void NetworkGamerCardManagerX360::InitialiseProcessArray()
    {
        for (s32 li = 0; li < KI_NUMBER_OF_PROCESSES * KI_ACTIONS_PER_PROCESS; ++li)
        {
            maProcessActions[li] = KI_NO_ACTION;   // *v1++ = 3
        }

        // Action ids: 0 == ActionReqXuidByName, 1 == ActionShowSignInUI,
        //             2 == ActionShowGamercardUI, 3 == KI_NO_ACTION.
        maProcessActions[1]  = 2;   // result[1]  = 2
        maProcessActions[6]  = 2;   // result[6]  = 2
        maProcessActions[8]  = 2;   // result[8]  = 2
        maProcessActions[13] = 2;   // result[13] = 2
        maProcessActions[0]  = 0;   // *result    = 0
        maProcessActions[4]  = 0;   // result[4]  = 0
        maProcessActions[5]  = 1;   // result[5]  = 1
        maProcessActions[12] = 1;   // result[12] = 1
        maProcessActions[16] = 0;   // result[16] = 0

        // The X360 asserts the first action slot of each of the 5 processes is not KI_NO_ACTION.
        for (s32 liProcess = 0; liProcess < KI_NUMBER_OF_PROCESSES; ++liProcess)
        {
            CGS_ASSERT_AT(maProcessActions[liProcess * KI_ACTIONS_PER_PROCESS] != KI_NO_ACTION,
                "No actions supplied for this process",
                    CGS_ARTIST_FILE, 262 /* ARTIST 0x8254CAF8 */);

        }
    }

    // X360 0x8255E838 -- fill mapUpdateFunctions and assert every slot is non-null. Slot 0 is
    // the idle/no-op update (COMDAT-folded with an empty Destruct in the image).
    void NetworkGamerCardManagerX360::InitialiseUpdateArray()
    {
        // ARTIST 0x8255E85C..0x8255E86C: the slots are cleared first (three unrolled stores of zero).
        for (s32 liClear = 0; liClear < KI_NUMBER_OF_SUBSTATES; ++liClear)
        {
            mapUpdateFunctions[liClear] = 0;
        }

        mapUpdateFunctions[0] = &NetworkGamerCardManagerX360::UpdateIdle;            // result[20]
        mapUpdateFunctions[1] = &NetworkGamerCardManagerX360::UpdateWaitPlayerInfo;  // result[21]
        mapUpdateFunctions[2] = &NetworkGamerCardManagerX360::UpdateWaitSignInFinish;// result[22]

        for (s32 li = 0; li < KI_NUMBER_OF_SUBSTATES; ++li)
        {
            CGS_ASSERT_AT(mapUpdateFunctions[li] != 0,
                "No update function supplied for this substate",
                CGS_ARTIST_FILE, 179 /* ARTIST 0x8255E8B0 */);
        }
    }

    // X360 0x82557AC8 -- fill mapActionFunctions and assert every slot is non-null.
    void NetworkGamerCardManagerX360::InitialiseActionArray()
    {
        for (s32 liClear = 0; liClear < KI_NUMBER_OF_ACTIONS; ++liClear)
        {
            mapActionFunctions[liClear] = 0;
        }

        mapActionFunctions[0] = &NetworkGamerCardManagerX360::ActionReqXuidByName;   // result[23]
        mapActionFunctions[1] = &NetworkGamerCardManagerX360::ActionShowSignInUI;    // result[24]
        mapActionFunctions[2] = &NetworkGamerCardManagerX360::ActionShowGamercardUI; // result[25]

        for (s32 li = 0; li < KI_NUMBER_OF_ACTIONS; ++li)
        {
            CGS_ASSERT_AT(mapActionFunctions[li] != 0,
                "No function supplied for this action",
                CGS_ARTIST_FILE, 211 /* ARTIST 0x82557B40 */);
        }
    }

    // X360 0x82561890 -- build the dispatch tables and bring the manager to its idle state.
    void NetworkGamerCardManagerX360::Construct(BrnServerInterface* lpServerInterface)
    {
        InitialiseUpdateArray();
        InitialiseActionArray();
        InitialiseProcessArray();

        CGS_ASSERT_AT(lpServerInterface,
            "lpServerInterface",
                CGS_ARTIST_FILE, 58 /* ARTIST 0x825618D0 */);


        mpServerInterface          = lpServerInterface;   // *(a1 + 148) = a2
        maRequestedPlayerName.macName[0] = '\0';          // stb 0, 0x68
        mRequestedGamerCardXUID    = 0;                   // std 0, 0x78
        muRequestingControllerPort = KU_NUMBER_OF_PADS;   // stw 4, 0x80
        meSubState                 = 0;                   // stw 0, 0x84
        meProcess                  = KI_PROCESS_NONE;     // stw 5, 0x88
        miActionIndex              = 0;                   // stb 0, 0x8C
        mpCompleteCallback         = 0;             // stw 0, 0x98
        miCompleteUserData         = 0;                   // stw 0, 0x9C
    }

    // X360 0x8254CA40 -- tear the manager back down to its zero/idle state.
    void NetworkGamerCardManagerX360::Destruct()
    {
        miCompleteUserData         = 0;                   // stw 0, 0x9C
        mpCompleteCallback         = 0;             // stw 0, 0x98
        miActionIndex              = 0;                   // stb 0, 0x8C
        meProcess                  = KI_PROCESS_NONE;     // stw 5, 0x88
        meSubState                 = 0;                   // stw 0, 0x84
        maRequestedPlayerName.macName[0] = '\0';          // stb 0, 0x68
        mRequestedGamerCardXUID    = 0;                   // std 0, 0x78
        muRequestingControllerPort = KU_NUMBER_OF_PADS;   // stw 4, 0x80
        mpServerInterface          = 0;             // stw 0, 0x94
    }

    // X360 0x8254D348 -- reset the request state on a network disconnect.
    void NetworkGamerCardManagerX360::Disconnected()
    {
        maRequestedPlayerName.macName[0] = '\0';          // stb 0, 0x68
        mRequestedGamerCardXUID    = 0;                   // std 0, 0x78
        muRequestingControllerPort = KU_NUMBER_OF_PADS;   // stw 4, 0x80
        meSubState                 = 0;                   // stw 0, 0x84
        meProcess                  = KI_PROCESS_NONE;     // stw 5, 0x88
        miActionIndex              = 0;                   // stb 0, 0x8C
    }

    // X360 0x8254C9A8 -- create the Live notification listener and clear the sub-state.
    bool NetworkGamerCardManagerX360::Prepare()
    {
        mNotifyListener = XNotifyCreateListener(1);   // stw XNotifyCreateListener(1), 0x90
        meSubState      = 0;                          // stw 0, 0x84
        return true;                                  // li r3, 1
    }

    // X360 0x8254C9F0 -- close the Live notification listener.
    bool NetworkGamerCardManagerX360::Release()
    {
        void* lpListener = mNotifyListener;           // r3 = *(a1 + 144)
        meSubState       = 0;                         // stw 0, 0x84
        if (lpListener)
        {
            CloseHandle(lpListener);
            mNotifyListener = 0;                // stw 0, 0x90
        }
        return true;                                  // li r3, 1
    }

    // X360 0x8254CC50 -- dispatch the update function for the current sub-state.
    bool NetworkGamerCardManagerX360::ProcessBeforeSimulation()
    {
        CGS_ASSERT_STREAM_AT(mapUpdateFunctions[meSubState] != 0, "No update function supplied for the current substate", CGS_ARTIST_FILE, 375);

        return (this->*mapUpdateFunctions[meSubState])();
    }

    // X360 0x8254CB28 -- finish the current request: fire the completion callback (if any) and
    // reset the manager to idle. Returns liStatus (or the callback's return when it fired).
    bool NetworkGamerCardManagerX360::ProcessComplete(bool lbSuccess)
    {
        bool lbResult = lbSuccess;                      // r3 = a2

        CompleteCallback lpfnComplete = mpCompleteCallback;   // r11 = *(a1 + 152)
        if (lpfnComplete)
        {
            s32 liUserData = miCompleteUserData;      // r5 = *(a1 + 156)
            u64 lXuid      = mRequestedGamerCardXUID; // r4 = *(a1 + 120)
            mpCompleteCallback = 0;             // stw 0, 0x98
            miCompleteUserData = 0;                   // stw 0, 0x9C
            lbResult = lpfnComplete(lbSuccess, lXuid, liUserData);  // bctrl (r3=status, r4=xuid, r5=userdata)
        }

        maRequestedPlayerName.macName[0] = '\0';      // stb 0, 0x68
        mRequestedGamerCardXUID    = 0;               // std 0, 0x78
        meSubState                 = 0;               // stw 0, 0x84
        miActionIndex              = 0;               // stb 0, 0x8C
        muRequestingControllerPort = KU_NUMBER_OF_PADS;// stw 4, 0x80
        meProcess                  = KI_PROCESS_NONE; // stw 5, 0x88
        return lbResult;
    }

    // X360 0x8254CBA8 -- advance to the next action in the current process (or complete it).
    bool NetworkGamerCardManagerX360::SetNextAction()
    {
        s32 liActionId = maProcessActions[meProcess * KI_ACTIONS_PER_PROCESS + miActionIndex];

        // The end-of-process cursor (4) or a KI_NO_ACTION slot both finish the process with
        // status 1.
        if (miActionIndex == KI_ACTIONS_PER_PROCESS || liActionId == KI_NO_ACTION)
        {
            return ProcessComplete(true);
        }

        bool lbActionResult = (this->*mapActionFunctions[liActionId])();   // bctrl mapActionFunctions[id]
        if (lbActionResult)
        {
            ++miActionIndex;                          // ++*(a1 + 140)
            return lbActionResult;
        }
        return ProcessComplete(false);
    }

    // X360 0x82557B60 -- poll the by-name xuid request, then advance the action sequence.
    bool NetworkGamerCardManagerX360::UpdateWaitPlayerInfo()
    {
        bool lbResult = PlayerInfoIdle();
        if (lbResult)
        {
            return SetNextAction();
        }
        return lbResult;
    }

    // X360 0x82557BA0 -- poll the sign-in, then advance the action sequence.
    bool NetworkGamerCardManagerX360::UpdateWaitSignInFinish()
    {
        bool lbResult = IsSignedInToLive();
        if (lbResult)
        {
            return SetNextAction();
        }
        return lbResult;
    }

    // mapUpdateFunctions[0] -- the idle/no-op sub-state update (empty in the image).
    bool NetworkGamerCardManagerX360::UpdateIdle()
    {
        return 0;
    }

    // X360 0x8254CD18 -- ask the player-info component to resolve the requested name's XUID.
    bool NetworkGamerCardManagerX360::ActionReqXuidByName()
    {
        if (maRequestedPlayerName.macName[0] != '\0')
        {
            // BrnNetwork::PlayerName and CgsNetwork::PlayerName share the same 16-byte char[16]
            // layout (BrnNetworkSharedIO.h mirrors the committed CgsNetwork::PlayerName); the X360
            // passes the raw this+0x68 name pointer to the Cgs query.
            mpServerInterface->GetPlayerInfoComponent()->GetPlayerXUIDByName(
                reinterpret_cast<const CgsNetwork::PlayerName*>(&maRequestedPlayerName),
                &mRequestedGamerCardXUID);
            meSubState = 1;                           // stw 1, 0x84
            return 1;                                 // li r3, 1
        }

        CGS_FAIL_STREAM_AT("Trying to request gamercard for an empty player name\n", CGS_ARTIST_FILE, 453);
        return 0;
    }

    // X360 0x8254CDE0 -- pop the Xbox Guide sign-in UI; enter the wait-for-sign-in sub-state.
    bool NetworkGamerCardManagerX360::ActionShowSignInUI()
    {
        u32 luResult = XShowSigninUI(1, 2);           // XShowSigninUI(1u, 2u)
        meSubState   = 2;                             // stw 2, 0x84
        return 0 == luResult;                         // constant on the left: ARTIST addi r11,r3,0; cntlzw
    }

    // X360 0x8254CE28 -- pop the Xbox Guide gamer-card UI for the requested XUID; enter the
    // wait-for-sign-in sub-state.
    bool NetworkGamerCardManagerX360::ActionShowGamercardUI()
    {
        CGS_ASSERT_AT(muRequestingControllerPort != KU_NUMBER_OF_PADS,
            "muRequestingControllerPort != CgsInput::KU_NUMBER_OF_PADS",
            CGS_ARTIST_FILE, 499 /* ARTIST 0x8254CE68 */);
        CGS_ASSERT_AT(mRequestedGamerCardXUID != 0,
            "mRequestedGamerCardXUID != 0",
            CGS_ARTIST_FILE, 500 /* ARTIST 0x8254CE90 */);

        // The X360 sets up only two arg registers: r3 = the controller/user-index member
        // (lwz r3, 0x80(r30)) and r4 = the full 64-bit requested XUID (ld r4, 0x78(r30)).
        s32 liResult = XShowGamerCardUI(muRequestingControllerPort, mRequestedGamerCardXUID);
        meSubState   = 2;                             // stw 2, 0x84
        return 0 == liResult;                         // same shape (ARTIST 0x8254CEAC)
    }

    // X360 0x8254CED0 -- poll the player-info component's idle/error state for the request.
    bool NetworkGamerCardManagerX360::PlayerInfoIdle()
    {
        CGS_ASSERT_AT(mpServerInterface, "mpServerInterface", CGS_ARTIST_FILE, 518);
        CGS_ASSERT_AT(mpServerInterface->GetPlayerInfoComponent(),
                   "mpServerInterface->GetPlayerInfoComponent()", CGS_ARTIST_FILE, 519);

        // ARTIST 0x8254CF48: the status compare chain of a switch over the component's EStatus
        // (cmplwi 1 / blt busy / beq error / cmplwi 3 / blt idle / default).
        switch (static_cast<u32>(mpServerInterface->GetPlayerInfoComponent()->GetStatus()))
        {
        case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_BUSY:
            // Busy: nothing to do yet.
            break;
        case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR:
            // Error: report it (process id and the component's last error code, ARTIST
            // 0x8254CFDC..0x8254D084, strings 0x8207F894 / 0x8207F884 / 0x8202720C), clear it
            // and abandon the request.
            CGS_FAIL_STREAM_AT("ERROR running gamercard process: " << meProcess << ". ErrorCode: "
                << mpServerInterface->GetPlayerInfoComponent()->GetLastError() << " \n",
                CGS_ARTIST_FILE, 535);
            mpServerInterface->GetPlayerInfoComponent()->ClearLastError();
            ProcessComplete(0);
            break;
        case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE:
            // Idle / complete: proceed.
            return 1;
        default:
            CGS_FAIL_STREAM_AT("Player info component is in a bad state.\n", CGS_ARTIST_FILE, 554);
            break;
        }
        return 0;
    }

    // X360 0x8254D0B0 -- poll the Live notification queue for the sign-in-completed event.
    bool NetworkGamerCardManagerX360::IsSignedInToLive()
    {
        // XNotifyGetNext(handle, filter, PDWORD id, PULONG_PTR param): ARTIST passes id at
        // sp+0x50 and the single param at sp+0x54, with no zero-initialisation of either.
        DWORD     luNotification;
        ULONG_PTR luParam;
        if (XNotifyGetNext(mNotifyListener, 0, &luNotification, &luParam))
        {
            // ARTIST tests the sign-in id (9) first and lays its body after the invite-id arm,
            // the compare chain of a two-case switch.
            switch (luNotification)
            {
            case KI_NOTIFY_SIGNIN_CHANGED:
                if (!luParam)
                {
                    if (XUserGetSigninState(muRequestingControllerPort) == KI_SIGNIN_STATE_LIVE)
                    {
                        return 1;
                    }
                    ProcessComplete(0);
                }
                break;
            case KI_NOTIFY_INVITE_ACCEPTED:
                CGS_FAIL_STREAM_AT("Invite notification processed by Online main menu screen. This could break cross game invites\n",
                    CGS_ARTIST_FILE,
                    605);
                break;
            }
        }
        return 0;
    }

    // X360 0x8254D258 -- request a remote player's XUID by gamer name. Only starts from idle
    // (meProcess == KI_PROCESS_NONE). Arms the by-name xuid process (process 4).
    bool NetworkGamerCardManagerX360::GetXuidForPlayer(u32 luRequestingControllerPort,
                                                       const PlayerName* lpPlayerName,
                                                       CompleteCallback lpfnComplete,
                                                       s32 liUserData)
    {
        if (meProcess == KI_PROCESS_NONE)
        {
            std::memcpy(&maRequestedPlayerName, lpPlayerName, sizeof(PlayerName)); // memcpy(a1+104, a3, 16)
            muRequestingControllerPort = luRequestingControllerPort;              // stw r31, 0x80
            mRequestedGamerCardXUID    = 0;                                       // std 0, 0x78

            CGS_ASSERT_STREAM_AT(maRequestedPlayerName.macName[0] != '\0',
                "Trying to request xuid for an empty player name\n", CGS_ARTIST_FILE, 742);

            mpCompleteCallback = lpfnComplete;            // stw r26, 0x98
            miCompleteUserData = liUserData;              // stw r25, 0x9C
            miActionIndex      = 0;                        // stb 0, 0x8C
            meProcess          = 4;                        // stw 4, 0x88
            meSubState         = 1;                        // stw 1, 0x84
            return true;
        }

        return false;
    }

    // X360 0x8254D1A0 -- show a remote player's gamer card by XUID. Only starts from idle.
    void NetworkGamerCardManagerX360::ShowGamerCardForXuid(u32 luRequestingControllerPort,
                                                           u64 lPlayerXuid)
    {
        if (meProcess == KI_PROCESS_NONE)
        {
            CGS_ASSERT_AT(luRequestingControllerPort != KU_NUMBER_OF_PADS,
                "luRequestingControllerPort != CgsInput::KU_NUMBER_OF_PADS",
                CGS_ARTIST_FILE, 694 /* ARTIST 0x8254D1E8 */);
            CGS_ASSERT_AT(lPlayerXuid != 0,
                "lPlayerXuid != 0",
                CGS_ARTIST_FILE, 695 /* ARTIST 0x8254D20C */);

            mRequestedGamerCardXUID    = lPlayerXuid;             // std r28, 0x78
            muRequestingControllerPort = luRequestingControllerPort; // stw r29, 0x80

            // Signed in to Live -> jump straight to the show-card process (2); otherwise the
            // sign-in-first process (3).
            if (XUserGetSigninState(luRequestingControllerPort) != KI_SIGNIN_STATE_LIVE)
            {
                meProcess          = 3;
                mpCompleteCallback = 0;
                miCompleteUserData = 0;
                miActionIndex      = 0;
                meSubState         = 1;
            }
            else
            {
                meProcess          = 2;
                mpCompleteCallback = 0;
                miCompleteUserData = 0;
                miActionIndex      = 0;
                meSubState         = 1;
            }
        }
    }

    // X360 0x8256C9F0 -- show a remote player's gamer card, identifying them by name.
    //   * If the player is in the local game, resolve their XUID through the games component's
    //     player-parameters host address and arm the show-card process (2).
    //   * Otherwise, when idle, latch the name, query the local sign-in state, and arm the
    //     show process (signed-in -> 0, else 1) keyed by the by-name path.
    void NetworkGamerCardManagerX360::ShowGamerCard(u32 luRequestingControllerPort,
                                                    const PlayerName* lpPlayerName)
    {
        CgsNetwork::ServerInterfaceGames* lpGameComponent = mpServerInterface->GetGameComponent();
        CGS_ASSERT_AT(lpGameComponent, "lpGameComponent", CGS_ARTIST_FILE, 630);

        if (lpGameComponent->IsLocalPlayerInGame())
        {
            CGS_ASSERT_STREAM_AT(lpPlayerName->macName[0] != '\0',
                "Trying to request gamercard for an empty player name\n", CGS_ARTIST_FILE, 636);

            if (lpGameComponent->IsPlayerInGame(lpPlayerName->macName))
            {
                // Resolve the in-game player's host address (and thence XUID) through the
                // games component's player parameters. The X360 builds a PlayerParams object
                // on the stack (vtable off_82083550), arms it via the inherited
                // PlayerParamsBase::Prepare, then fills it through the games component; the
                // host-address helper reads the XUID back out.
                BrnNetwork::PlayerParams lPlayerParams;
                lPlayerParams.Prepare();
                lpGameComponent->GetPlayerParametersByPlayerName(lpPlayerName->macName, &lPlayerParams);

                u64 lHostAddr;   // written by DirtyAddrToHostAddr: ARTIST does not zero it first
                DirtyAddrToHostAddr(&lHostAddr, 8, static_cast<const DirtyAddrT*>(lPlayerParams.GetDirtyAddrT()));

                mRequestedGamerCardXUID    = lHostAddr;                    // std r11, 0x78, in front of the port's store
                muRequestingControllerPort = luRequestingControllerPort;  // stw r21, 0x80
                meProcess                  = 2;                           // li 2 ; stw 0x88

                mpCompleteCallback = 0;         // *(a1 + 152) = 0
                miCompleteUserData = 0;               // *(a1 + 156) = 0
                miActionIndex      = 0;               // *(a1 + 140) = 0
                meSubState         = 1;               // *(a1 + 132) = 1
                return;
            }
        }

        if (meProcess == KI_PROCESS_NONE)
        {
            std::memcpy(&maRequestedPlayerName, lpPlayerName, sizeof(PlayerName)); // memcpy(a1+104, a3, 16)
            mRequestedGamerCardXUID    = 0;                              // *(a1 + 120) = 0
            muRequestingControllerPort = luRequestingControllerPort;     // *(a1 + 128) = a2

            CGS_ASSERT_STREAM_AT(maRequestedPlayerName.macName[0] != '\0',
                "Trying to request gamercard for an empty player name\n", CGS_ARTIST_FILE, 663);

            // Signed in to Live -> process 0 (show), else process 1 (sign-in then show).
            if (XUserGetSigninState(luRequestingControllerPort) != KI_SIGNIN_STATE_LIVE)
            {
                meProcess          = 1;
                mpCompleteCallback = 0;
                miCompleteUserData = 0;
                miActionIndex      = 0;
                meSubState         = 1;
            }
            else
            {
                meProcess          = 0;
                mpCompleteCallback = 0;
                miCompleteUserData = 0;
                miActionIndex      = 0;
                meSubState         = 1;
            }
        }
    }
}

#undef CGS_ARTIST_FILE
