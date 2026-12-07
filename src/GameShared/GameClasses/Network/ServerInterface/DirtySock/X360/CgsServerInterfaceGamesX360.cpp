#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/X360/CgsServerInterfaceGamesX360.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/X360/CgsServerInterfaceGameParamsX360.h" // ServerInterfaceGameParamsX360 (LIVE contexts + slot counts)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"           // ServerInterfaceDirtySock (GetMessageBuffer/GetConnAPIRef/GetLobbyAPIRef/OnEvent)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGameParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGameSearchParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceQuickJoinParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceEndGameData.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h" // CgsCore::SPrintf
#include "lobbytagfield.h"                              // DirtySDK TagFieldFind / TagFieldSetNumber
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\X360\\CgsServerInterfaceGamesX360.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX (CgsServerInterfaceGamesX360.cpp).
//   Construct              @ 0x8287F738   (tail-call to base)
//   OnEvent                @ 0x828997B8   (tail-call to base)
//   Prepare                @ 0x828997B0   (tail-call to base)
//   Release                @ 0x8288C0C8   (tail-call to base)
//   Update                 @ 0x8287F748
//   Suspend                @ 0x8288C0D0
//   Resume                 @ 0x8288C128
//   CreateGame             @ 0x8288C178
//   JoinGame               @ 0x8288C268
//   QuickJoinGame          @ 0x8288C300
//   SearchForGames         @ 0x8288C460
//   EndGame                @ 0x8288C5B8
//   UpdateGameParameters   @ 0x8288C770
//   SetSessionFlags        @ 0x8287F7B0
//   ReceivedGameEvent      @ 0x8288C808
//   GetPlayerXUIDByID      @ 0x8288C880
//   scalar deleting dtor   @ 0x827DFC88
//
// The X360 leaf injects the Xbox LIVE matchmaking context plumbing on top of the
// shared ServerInterfaceGames; it reuses the committed ServerInterfaceGameParamsX360
// / ServerInterfaceGameSearchParamsX360 / ServerInterfaceQuickJoinParamsX360 /
// ServerInterfaceEndGameDataX360 leaves and the committed LobbyApiPlayT play record.

// ---- External DirtySDK / XDK / lobby C-API entry points used by this leaf. -------
// These live in the DirtySDK vendor SDK / the Xbox 360 XDK (not reconstructed in
// vendor/). A not-yet-homed callee is satisfied by its declaration under cl /c; no
// body is needed. Mirrors the sibling CgsServerInterfacePlayerInfo.cpp extern block.
struct LobbyApiRefT;       // opaque DirtySDK lobby API ref (matches CgsServerInterfaceDirtySock.h)

#include "connapi.h"       // ConnApiControl / ConnApiStatus / ConnApiStop / ConnApiGetClientList

// The XDK's Xbox LIVE matchmaking context setter and DirtySDK's name compare come
// from their own headers: local extern "C" re-declarations collided with them once
// the network sources compile as one unity TU (CgsNetworkUnity).
#include <xtl.h>        // XUserSetContext
#include "lobbyname.h"  // LobbyNameCmp
#define CGS_ARTIST_CGSSERVERINTERFACEDIRTYSOCK_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/ServerInterface\\DirtySock\\CgsServerInterfaceDirtySock.h"



namespace CgsNetwork
{
    // The shared debug-log stream (X360 off_82F335C8). Bodied in the base games TU
    // (CgsServerInterfaceGames.cpp); declared here so the leaf's EndGame call sites
    // link. Declared-not-defined in this TU is acceptable under the compile gate.
    void DirtySockDebugLog(const char* lpcText);

    namespace
    {
        // The shared message-buffer size (mirrors the base component's anon-namespace
        // constant; not visible across TUs, so redefined leaf-local).
        // (record length: CgsServerInterfaceDirtySock.h's KI_MESSAGE_BUFFER_SIZE)
    }
}

namespace CgsNetwork
{
    // ===================================================================
    // Forwarding lifecycle overrides (single `b` tail-call to the base).
    // ===================================================================

    // Construct @ 0x8287F738 -- single `b` tail-call to the base; pure forwarding
    // override that only occupies the X360 leaf's vtable slot.
    void ServerInterfaceGamesX360::Construct()
    {
        ServerInterfaceGames::Construct();
    }

    // OnEvent @ 0x828997B8 -- single `b` tail-call to the base; pure forwarding override.
    void ServerInterfaceGamesX360::OnEvent(EServerInterfaceEvent leEvent, void* lpData)
    {
        ServerInterfaceGames::OnEvent(leEvent, lpData);
    }

    // Prepare @ 0x828997B0 -- bare tail-call thunk to the base.
    bool ServerInterfaceGamesX360::Prepare(ServerInterfaceDirtySock* lpServerInterface)
    {
        return ServerInterfaceGames::Prepare(lpServerInterface);
    }

    // Release @ 0x8288C0C8 -- bare tail-call thunk to the base.
    bool ServerInterfaceGamesX360::Release()
    {
        return ServerInterfaceGames::Release();
    }

    // ===================================================================
    // Found-games display-list lifecycle.
    // ===================================================================

    // Update @ 0x8287F748 -- when the found-games list has a pending change, re-order
    // it and raise the "update game params" event up through the server interface.
    void ServerInterfaceGamesX360::Update()
    {
        if (mpFoundGames != 0)
        {
            if (DispListChange(mpFoundGames, 0))
            {
                DispListOrder(mpFoundGames);
                mpServerInterface->OnEvent(static_cast<EServerInterfaceEvent>(7), 0);
            }
        }
    }

    // Suspend @ 0x8288C0D0 -- free the found-games display list; if an action is in
    // flight, cancel the outstanding lobby request and end the action.
    void ServerInterfaceGamesX360::Suspend()
    {
        ServerInterfaceGames::FreeDisplayLists();

        if (meCurrentAction != E_ACTION_COUNT)
        {
            LobbyApiCancelCB(mpServerInterface->GetLobbyAPIRef(), miRequestCallbackID);
            EndAction(0);
        }
    }

    // Resume @ 0x8288C128 -- rebuild the found-games display list; if a search-result
    // sort callback is registered, re-sort the found-games list through FoundGamesSort.
    void ServerInterfaceGamesX360::Resume()
    {
        AllocDisplayLists();
        if (mpSearchSortCallback)
        {
            DispListSort(mpFoundGames, this, 0, &FoundGamesSort);
        }
    }

    // ===================================================================
    // Action overrides (seed the Xbox LIVE search contexts, then chain to base).
    // ===================================================================

    // CreateGame @ 0x8288C178 -- seed the Xbox LIVE search contexts (XUserSetContext)
    // and the ConnApi 'slot' public/private slot counts, then chain to the base.
    void ServerInterfaceGamesX360::CreateGame(const ServerInterfaceGameParamsBase* lpGameParams,
                                              const ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        // The accessor's own assert (DirtySock.h:719) fires once and its result is read again after it
        // (ARTIST 0x8288C1A8 reloads +0x94 after the assert): one call, no hand-written duplicate.
        GetServerInterface()->GetMessageBuffer()[0] = 0;

        // On X360 the concrete game-params object is the committed leaf that carries
        // the LIVE matchmaking context array (maRankedContexts) + counters.
        const ServerInterfaceGameParamsX360* lpX360 =
            static_cast<const ServerInterfaceGameParamsX360*>(lpGameParams);

        CGS_ASSERT_AT(lpX360->GetContextCount() < KI_MAX_SEARCH_PARAMS,
                   "lpGameParams->miNumSearchContexts < KI_MAX_SEARCH_PARAMS", CGS_ARTIST_FILE, 202);

        for (s32 i = 0; i < lpX360->GetContextCount(); ++i)
        {
            const RankedContext& lrContext = lpX360->GetContext(i);
            XUserSetContext(lpX360->GetContextUserIndex(),
                            lrContext.muContextId,
                            lrContext.muValue);
        }

        // 'slot' == 0x736C6F74: set the public / private slot counts on the ConnApi.
        ConnApiControl(GetServerInterface()->GetConnAPIRef(), KI_CONN_CTRL_SLOT,
                       lpX360->GetNumPublicSlots(), lpX360->GetNumPrivateSlots(), 0);

        ServerInterfaceGames::CreateGame(lpGameParams, lpPlayerParams);
    }

    // JoinGame @ 0x8288C268 -- assert the search-context count, then chain to the base
    // (no XUserSetContext loop, unlike CreateGame).
    void ServerInterfaceGamesX360::JoinGame(const ServerInterfaceGameParamsBase* lpGameParams,
                                            const ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        // One accessor call, as in CreateGame (ARTIST 0x8288C28C..0x8288C2B8).
        GetServerInterface()->GetMessageBuffer()[0] = 0;

        const ServerInterfaceGameParamsX360* lpX360 =
            static_cast<const ServerInterfaceGameParamsX360*>(lpGameParams);
        CGS_ASSERT_AT(lpX360->GetContextCount() < KI_MAX_SEARCH_PARAMS,
                   "lpGameParams->miNumSearchContexts < KI_MAX_SEARCH_PARAMS", CGS_ARTIST_FILE, 242);

        ServerInterfaceGames::JoinGame(lpGameParams, lpPlayerParams);
    }

    // QuickJoinGame @ 0x8288C300 -- emit the Xbox LIVE search contexts into the outgoing
    // lobby record before chaining to the shared QuickJoinGame.
    void ServerInterfaceGamesX360::QuickJoinGame(const ServerInterfaceQuickJoinParamsBase* lpQuickJoinParams,
                                                 const ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        // The accessor asserts once (DirtySock.h:719); ARTIST has no second, hand-written test.
        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        const ServerInterfaceQuickJoinParamsX360* lpParams =
            static_cast<const ServerInterfaceQuickJoinParamsX360*>(lpQuickJoinParams);

        // QuickJoinGame / SearchForGames stay at 76.3 / 64.3 (STUCK, logs/net.md round 27): ARTIST holds
        // the context count in the parameters (reloaded at each use, done here) but names its saved registers
        // lpParams = r28, buffer = r29 (ours the other way round), walks the contexts with a pointer
        // biased to the value word (`lwz r6,-4(r30)` / `0(r30)`) and builds XNRANK as a branch, not cntlzw.
        // The search-context count (+0x9C) is read from the parameters at each use, as ARTIST reloads it
        // (0x8288C348 / 0x8288C390 / 0x8288C3C0 / 0x8288C430): no hoisted local.
        CGS_ASSERT_AT(static_cast<s32>(lpParams->muX360Field_9C) < KI_MAX_SEARCH_PARAMS,
                   "lpSearchParams->miNumSearchContexts < KI_MAX_SEARCH_PARAMS", CGS_ARTIST_FILE, 270);
        *lpcBuffer = 0;

        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "XNCONTEXTS", static_cast<s32>(lpParams->muX360Field_9C));
        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "XNRANK", lpParams->IsRanked() ? 1 : 0); // +0x48

        if (static_cast<s32>(lpParams->muX360Field_9C) > 0)
        {
            // Context {id,value} array begins at maX360Payload[0] (+0x4C); stride 8.
            const u32* lpauContext = reinterpret_cast<const u32*>(&lpParams->maX360Payload[0]);
            for (s32 i = 0; i < static_cast<s32>(lpParams->muX360Field_9C); ++i)
            {
                char lacKey[32];
                CgsCore::SPrintf(lacKey, 32, "XNCONTEXTID%d", i);
                TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey, lpauContext[0]);
                CgsCore::SPrintf(lacKey, 32, "XNCONTEXTVALUE%d", i);
                TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey, lpauContext[1]);
                lpauContext += 2;
            }
        }

        ServerInterfaceGames::QuickJoinGame(lpQuickJoinParams, lpPlayerParams);
    }

    // SearchForGames @ 0x8288C460 -- emit the Xbox LIVE search contexts into the outgoing
    // lobby record before chaining to the shared SearchForGames.
    void ServerInterfaceGamesX360::SearchForGames(ServerInterfaceGameSearchParamsBase* lpSearchParams)
    {
        // The accessor asserts once (DirtySock.h:719); ARTIST has no second, hand-written test.
        char* lpcBuffer = mpServerInterface->GetMessageBuffer();
        *lpcBuffer = 0;

        ServerInterfaceGameSearchParamsX360* lpParams =
            static_cast<ServerInterfaceGameSearchParamsX360*>(lpSearchParams);
        // The search-context count (+0x68) and the game-flags word (+0x10) are read from the parameters at each
        // use, as ARTIST reloads them (0x8288C4B0 / 0x8288C4E0 / 0x8288C4F4 / 0x8288C520): no hoisted locals.
        CGS_ASSERT_AT(static_cast<s32>(lpParams->muX360Field_68) < KI_MAX_SEARCH_PARAMS,
                   "lpSearchParams->miNumSearchContexts < KI_MAX_SEARCH_PARAMS", CGS_ARTIST_FILE, 328);

        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "XNCONTEXTS", static_cast<s32>(lpParams->muX360Field_68));
        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "XNRANK",
                          ((lpParams->GetGameFlagsValue() >> 10) & 1) != 0 ? 1 : 0);

        if (static_cast<s32>(lpParams->muX360Field_68) > 0)
        {
            // Context {id,value} array begins at maX360Payload[0] (+0x18); stride 8.
            const u32* lpauContext = reinterpret_cast<const u32*>(&lpParams->maX360Payload[0]);
            for (s32 i = 0; i < static_cast<s32>(lpParams->muX360Field_68); ++i)
            {
                char lacKey[32];
                CgsCore::SPrintf(lacKey, 32, "XNCONTEXTID%d", i);
                TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey, lpauContext[0]);
                CgsCore::SPrintf(lacKey, 32, "XNCONTEXTVALUE%d", i);
                TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey, lpauContext[1]);
                lpauContext += 2;
            }
        }

        ServerInterfaceGames::SearchForGames(lpSearchParams);
    }

    // UpdateGameParameters @ 0x8288C770 -- host-only; clear the message buffer, chain
    // to the base updater.
    void ServerInterfaceGamesX360::UpdateGameParameters(ServerInterfaceGameParamsBase* lpGameParams)
    {
        CGS_ASSERT_AT(IsLocalPlayerHost(), "IsLocalPlayerHost()", CGS_ARTIST_FILE, 448);
        *mpServerInterface->GetMessageBuffer() = 0;   // the accessor's own assert (DirtySock.h:719), once

        ServerInterfaceGames::UpdateGameParameters(lpGameParams);
    }

    // EndGame -- for each named player record, find that player in the
    // ConnApi client list and post the record's id with the 'skil' control, then stop
    // the ConnApi session.
    void ServerInterfaceGamesX360::EndGame(const ServerInterfaceEndGameDataBase* lpEndGameData)
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()",
            CGS_ARTIST_FILE, 381 /* ARTIST 0x8288C5F8 */);

        const ConnApiClientListT* lpClientList =
            ConnApiGetClientList(GetServerInterface()->GetConnAPIRef());

        if (lpClientList == 0)
        {
            CGS_FAIL_AT(
                "We have no clients when trying to update stats",
                CGS_ARTIST_FILE, 390 /* ARTIST 0x8288C62C */);
            ConnApiStop(GetServerInterface()->GetConnAPIRef());
            return;
        }

        // Every caller on this platform passes the platform leaf.
        const ServerInterfaceEndGameDataX360* lpData =
            static_cast<const ServerInterfaceEndGameDataX360*>(lpEndGameData);

        for (s32 liRecord = 0; liRecord < ServerInterfaceEndGameDataX360::KI_MAX_PLAYER_RECORDS; ++liRecord)
        {
            const char* lpcName    = lpData->maPlayerRecords[liRecord].mpcName;
            const s32   liPlayerID = lpData->maPlayerRecords[liRecord].miPlayerID;
            if (lpcName == 0)
                continue;

            s32 liIndex = 0;
            if (lpClientList->iNumClients > 0)
            {
                while (LobbyNameCmp(lpcName,
                                    lpClientList->Clients[liIndex].UserInfo.strName) != 0)
                {
                    ++liIndex;
                    if (liIndex >= lpClientList->iNumClients)
                        break;
                }

                if (liIndex < lpClientList->iNumClients)
                {
                    // 'skil' == 0x736B696C: post the record's id for this client.
                    ConnApiControl(GetServerInterface()->GetConnAPIRef(), KI_CONN_CTRL_SKILL,
                                   liIndex, liPlayerID, 0);
                }
            }

            if (liIndex == lpClientList->iNumClients)
            {
                DirtySockDebugLog("CgsNetwork::ServerInterfaceGamesX360::EndGame");
                DirtySockDebugLog(": Failed to find ");
                DirtySockDebugLog(lpcName);
                DirtySockDebugLog(" in the client list\n");
            }
        }

        ConnApiStop(GetServerInterface()->GetConnAPIRef());
    }

    // ===================================================================
    // X360 queries / session control.
    // ===================================================================

    // SetSessionFlags @ 0x8287F7B0 -- OR session-flag bits into the ConnApi session
    // flags ('sflg'), preserving the untouched bits.
    void ServerInterfaceGamesX360::SetSessionFlags(s32 liFlags)
    {
        CGS_ASSERT_AT(mpServerInterface->GetConnAPIRef() != 0,
            "mpServerInterface->GetConnAPIRef()",
                "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\X360\\CgsServerInterfaceGamesX360.cpp", 471 /* ARTIST 0x8287F7E4 */);


        s32 liStatus = ConnApiStatus(mpServerInterface->GetConnAPIRef(),
                                     KI_CONN_SESSION_FLAGS, 0, 0);
        ConnApiControl(mpServerInterface->GetConnAPIRef(),
                       KI_CONN_SESSION_FLAGS,
                       (liStatus & 0xFFFFF0FF) | liFlags, 0, 0);
    }

    // ReceivedGameEvent @ 0x8288C808 -- for create/join/quick-join (meCurrentAction <= 2)
    // end the action once the lobby message carries a "SESS" tagfield; otherwise chain
    // to the base.
    void ServerInterfaceGamesX360::ReceivedGameEvent(LobbyApiMsgT* lpMsg)
    {
        // ARTIST 0x8288C828: a switch on the action, one case per action (the three-compare tree
        // before the shared, tail-merged body); create / join / quick join each check the
        // session reply; every other action goes to the base handler.
        switch (meCurrentAction)
        {
        case E_ACTION_CREATE_GAME:
            if (TagFieldFind(lpMsg->pData, "SESS") != 0)
            {
                EndAction(lpMsg->code);
            }
            break;

        case E_ACTION_JOIN_GAME:
            if (TagFieldFind(lpMsg->pData, "SESS") != 0)
            {
                EndAction(lpMsg->code);
            }
            break;

        case E_ACTION_QUICK_JOIN_GAME:
            if (TagFieldFind(lpMsg->pData, "SESS") != 0)
            {
                EndAction(lpMsg->code);
            }
            break;

        default:
            ServerInterfaceGames::ReceivedGameEvent(lpMsg);
            break;
        }
    }

    // GetPlayerXUIDByID @ 0x8288C880 -- find the player with liPlayerID in the current
    // play record and decode their 8-byte secure XUID into lpXUIDOut.
    bool ServerInterfaceGamesX360::GetPlayerXUIDByID(s32 liPlayerID, void* lpXUIDOut)
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "Calling GetPlayerXUIDByIndex when not in a game",
            CGS_ARTIST_FILE, 574 /* ARTIST 0x8288C8C4 */);
        CGS_ASSERT_AT(lpXUIDOut != 0,
            "No XUID pointer supplied to GetXUIDOfGamerInGame",
            CGS_ARTIST_FILE, 575 /* ARTIST 0x8288C8E8 */);

        // No record local: ARTIST 0x8288C8F4 folds the record's offset into the slot address.
        for (s32 i = 0; i < KI_MAX_GAME_PLAYERS; ++i)
        {
            if (GetLastGameRecord()->aOpponents[i].iIdent == liPlayerID)
            {
                // The player's machine address text carries the 8-byte secure XUID.
                DirtyAddrToHostAddr(lpXUIDOut, 8,
                                    reinterpret_cast<const DirtyAddrT*>(GetLastGameRecord()->aOpponents[i].strMachineAddr));
                return true;
            }
        }
        return false;
    }

    // The scalar deleting destructor @ 0x827DFC88 is compiler-generated from the implicit
    // virtual destructor (it stores the component base vtable only).
}
