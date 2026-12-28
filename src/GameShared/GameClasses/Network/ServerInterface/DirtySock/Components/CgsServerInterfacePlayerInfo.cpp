#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfoData.h" // ServerInterfacePlayerInfoDataBase
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"   // ServerInterfaceDirtySock (GetLobbyAPIRef/GetSettingRef/GetMessageBuffer)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h" // DSErrorToServerInterfaceError(Table)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfacePlayerInfo.cpp"
#include "lobbyapi.h"        // LobbyApiStatus / LobbyApiRequestCB / LobbyApiSetCallback / LobbyApiClearCallback
#include "lobbyfinduser.h"   // LobbyFindUser* family
#include "lobbystatbook.h"   // LobbyStatbook* family
#include "lobbysetting.h"    // LobbySetting* family
#include "lobbytagfield.h"   // TagFieldFind / TagFieldGetString / TagFieldSetString
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"

#include <string.h>          // _strnicmp

#include "dirtyaddr.h"       // DirtyAddrToHostAddr

// ===========================================================================
// CgsNetwork::ServerInterfacePlayerInfo
//
// Reconstructed from the X360 ARTIST pseudocode + asm (the spine) and the
// CgsServerInterfacePlayerInfo.h DWARF (declaration shape). Only the 21 functions present in this
// TU's export are bodied here; the remaining declared members belong to functions not in this
// export.
//
// The three per-action tables below (names, lobby request codes, DirtySock-error
// mappings) hold the console rodata values word for word.
// ===========================================================================

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfacePlayerInfo.cpp".

namespace CgsNetwork
{
    // The per-action display names indexed by EAction (passed to StartActionCore).
    const char* ServerInterfacePlayerInfo::KAPC_ACTION_NAMES[ServerInterfacePlayerInfo::E_ACTION_COUNT] =
    {
        "Finding User Data",          // 0
        "Updating auxiliary data",    // 1
        "Selecting stat view",        // 2
        "Downloading stats",          // 3
        "Downloading view info",      // 4
        "Uploading user feedback",    // 5
        "Update settings",            // 6
        "Load settings",              // 7
        "Getting user xuids"          // 8
    };

    // The lobby request code StartAction sends for each action. 0x20 marks the actions
    // that are not lobby requests.
    const s32 ServerInterfacePlayerInfo::KAI_ACTION_CODE_MAPPING[ServerInterfacePlayerInfo::E_ACTION_COUNT] =
    {
        0x20,
        0x61757869,   // 'auxi'
        0x20,
        0x20,
        0x20,
        0x72657074,   // 'rept'
        0x20,
        0x20,
        0x6D616472    // 'madr'
    };

    // The DirtySock-error -> EServerInterfaceError mappings, laid out as one contiguous
    // block because that is how the console reads them: the load-settings lookup entry
    // below carries a count of 4 over a 3-entry table, so ConvertError also reads the
    // following 8 rodata bytes (the string "NEWS_URL"). That word pair is reproduced as
    // the block's last entry; its DirtySock code 'NEWS' is never returned by the lobby.
    static const DSErrorToServerInterfaceError KA_PLAYER_INFO_DS_ERROR_MAPPINGS[32] =
    {
        // [0] find user (the console pairs 'soon' with 55 and 'many' with 56)
        { 0x736F6F6E, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_FIND_BUSY },                 // 'soon'
        { 0x6D616E79, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_REQUEST_TOO_SOON },          // 'many'
        { 0x696E7670, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_FIND_INVALID_PARAMETERS },   // 'invp'
        // [3] update auxiliary data
        { 0x736F6F6E, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_FIND_BUSY },                 // 'soon'
        { 0x6D616E79, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_REQUEST_TOO_SOON },          // 'many'
        { 0x696E7670, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_FIND_INVALID_PARAMETERS },   // 'invp'
        // [6] stat-book actions (negative stat-book result codes)
        { -1, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_MISC },
        { -2, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_INVALID_VIEW },
        { -3, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_PLAYER_NOT_FOUND },
        { -4, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_VIEW_NOT_SELECTED },
        { -5, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_BAD_SLOT },
        { -6, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_BUSY },
        { -7, E_SERVER_INTERFACE_PLAYER_INFO_ERROR_STAT_TIMEOUT },
        // [13] user feedback
        { 0,          E_SERVER_INTERFACE_ERROR_NONE },
        { 0x6D617574, E_SERVER_INTERFACE_FEEDBACK_ERROR_MASTER_AUTH },          // 'maut'
        { 0x70617574, E_SERVER_INTERFACE_FEEDBACK_ERROR_PERSONA_AUTH },         // 'paut'
        { 0x64697361, E_SERVER_INTERFACE_FEEDBACK_ERROR_REPORTING_DISABLED },   // 'disa'
        { 0x69706572, E_SERVER_INTERFACE_FEEDBACK_ERROR_INVALID_PLAYER },       // 'iper'
        { 0x73656C66, E_SERVER_INTERFACE_FEEDBACK_ERROR_SELF },                 // 'self'
        { 0x776F6C66, E_SERVER_INTERFACE_FEEDBACK_ERROR_PLAYER_NOT_POSTED },    // 'wolf'
        // [20] update settings
        { 0,          E_SERVER_INTERFACE_ERROR_NONE },
        { 0x6D697373, E_SERVER_INTERFACE_PLAYER_INFO_UPDATE_SETTINGS_ERROR_MISSING_PARAM },     // 'miss'
        { 0x64626572, E_SERVER_INTERFACE_PLAYER_INFO_UPDATE_SETTINGS_ERROR_DATABASE_ERROR },    // 'dber'
        { 0x69706572, E_SERVER_INTERFACE_PLAYER_INFO_UPDATE_SETTINGS_ERROR_INVALID_PERSONA },   // 'iper'
        // [24] load settings
        { 0,          E_SERVER_INTERFACE_ERROR_NONE },
        { 0x6D697373, E_SERVER_INTERFACE_PLAYER_INFO_LOAD_SETTINGS_ERROR_MISSING_PARAM },       // 'miss'
        { 0x64626572, E_SERVER_INTERFACE_PLAYER_INFO_LOAD_SETTINGS_ERROR_DATABASE_ERROR },      // 'dber'
        { 0x69706572, E_SERVER_INTERFACE_PLAYER_INFO_LOAD_SETTINGS_ERROR_INVALID_PERSONA },     // 'iper'
        // [28] get user xuids
        { 0,          E_SERVER_INTERFACE_ERROR_NONE },
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x6E666E64, E_SERVER_INTERFACE_GENERAL_ERROR_INVALID_PERSONA },       // 'nfnd'
        // [31] the 8 bytes after the block ("NEWS_URL"), read through the count of 4
        { 0x4E455753, static_cast<EServerInterfaceError>(0x5F55524C) },
    };

    // Per-action { mapping table, count }. The three stat-book actions share one table.
    const DSErrorToServerInterfaceErrorTable
        ServerInterfacePlayerInfo::KA_DS_ERROR_TABLE_LOOKUP[ServerInterfacePlayerInfo::E_ACTION_COUNT] =
    {
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[0],  3 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[3],  3 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[6],  7 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[6],  7 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[6],  7 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[13], 7 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[20], 4 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[24], 4 },
        { &KA_PLAYER_INFO_DS_ERROR_MAPPINGS[28], 4 }
    };

    // DWARF CgsServerInterfacePlayerInfo.cpp:25: the lobby's code per feedback type; ARTIST 0x820E9210.
    const s32 KAI_FEEDBACK_TYPES_TO_LOBBY_FEEDBACK_TYPES[19] =
    {
        0x101, 0x102, 0x103, 0x201, 0x202, 0x203, 0x301, 0x401, 0x402, 0x403,
        0x501, 0x502, 0x503, 0x601, 0x602, 0x603, 0x701, 0x702, 0x703
    };

    // -----------------------------------------------------------------------------------
    // Construct @ 0x82878B78  [EXECUTED in goal trace]
    //   Reset to the idle leaf state. The base fields are set the same way the shared
    //   ServerInterfaceComponent::Construct would (vtable action ptr, status idle, error 0).
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::Construct()
    {
        // Base (+0x04..+0x0C): meStatus = 2 (idle), mpcCurrentAction set, miLastError = 0.
        ServerInterfaceComponent::Construct();

        mpServerInterface = 0;                       // +0x10
        meCurrentAction   = E_ACTION_COUNT;          // +0x14 (9)
        mpPlayerInfo      = 0;                        // +0x18
        mpFindUser        = 0;                        // +0x1C
        mpStatbook        = 0;                        // +0x20
        mpXUID = 0;                                   // +0x28 (one stw)
        miEventCallback   = -1;                       // +0x24
    }

    // -----------------------------------------------------------------------------------
    // Destruct @ 0x82878BC0
    //   Same field reset as Construct but without re-touching the base action/status.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::Destruct()
    {
        mpServerInterface = 0;                        // +0x10
        meCurrentAction   = E_ACTION_COUNT;           // +0x14 (9)
        mpPlayerInfo      = 0;                         // +0x18
        mpFindUser        = 0;                         // +0x1C
        mpStatbook        = 0;                         // +0x20
        mpXUID            = 0;                         // +0x28 (ARTIST 0x82878BE0 stores it before +0x24)
        miEventCallback   = -1;                        // +0x24
    }

    // -----------------------------------------------------------------------------------
    // Prepare @ 0x82888408
    //   Bind to the server interface, create the find-user + statbook modules, register
    //   the event-status callback, and set the find-user request pacing.
    // -----------------------------------------------------------------------------------
    bool ServerInterfacePlayerInfo::Prepare(ServerInterfaceDirtySock* lpServerInterface)
    {
        CGS_ASSERT_AT(miEventCallback == -1,
            "miEventCallback == -1",
            CGS_ARTIST_FILE, 265 /* ARTIST 0x82888444 */);
        CGS_ASSERT_AT(!mpFindUser,
            "!mpFindUser",
            CGS_ARTIST_FILE, 266 /* ARTIST 0x8288846C */);
        CGS_ASSERT_AT(!mpStatbook,
            "!mpStatbook",
            CGS_ARTIST_FILE, 267 /* ARTIST 0x82888494 */);

        mpServerInterface = lpServerInterface;
        mpPlayerInfo      = 0;
        meCurrentAction   = E_ACTION_COUNT;
        mpXUID = 0;                                   // +0x28 (one stw)

        mpFindUser = LobbyFindUserCreate(mpServerInterface->GetLobbyAPIRef());
        CGS_ASSERT_AT(mpFindUser,
            "mpFindUser",
            CGS_ARTIST_FILE, 277 /* ARTIST 0x828884DC */);

        mpStatbook = LobbyStatbookCreate(mpServerInterface->GetLobbyAPIRef(), 1);
        CGS_ASSERT_AT(mpStatbook,
            "mpStatbook",
            CGS_ARTIST_FILE, 280 /* ARTIST 0x82888514 */);

        miEventCallback = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(), 4,
                                              &ServerInterfacePlayerInfo::EventStatusCallback,
                                              this);

        // KI_MS_BETWEEN_PLAYER_INFO_REQUESTS (1000) / KI_MS_FOR_LOBBY_CACHE_EXPIRE (20000).
        LobbyFindUserSetParams(mpFindUser, 1000, 20000);
        return true;
    }

    // -----------------------------------------------------------------------------------
    // Release @ 0x82878BF0
    //   Tear down the lobby callback + modules and return to the idle state.
    // -----------------------------------------------------------------------------------
    bool ServerInterfacePlayerInfo::Release()
    {
        if (miEventCallback != -1)
        {
            LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miEventCallback);
            miEventCallback = -1;
        }
        if (mpFindUser)
        {
            LobbyFindUserDestroy(mpFindUser);
            mpFindUser = 0;
        }
        if (mpStatbook)
        {
            LobbyStatbookDestroy(mpStatbook);
            mpStatbook = 0;
        }

        mpServerInterface = 0;
        mpPlayerInfo      = 0;
        mpXUID = 0;                                   // +0x28 (one stw)
        meCurrentAction   = E_ACTION_COUNT;
        return true;
    }

    // -----------------------------------------------------------------------------------
    // OnEvent @ 0x82888640
    //   Event 0 (CONNECTED): re-establish the callback + modules.
    //   Event 1 (DISCONNECTED): tear them down.
    //   Event 5 (RESET): force idle.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::OnEvent(EServerInterfaceEvent leEvent, void* /*lpData*/)
    {
        // A switch, as ARTIST compiles it (0x82888658: unsigned compare against 1, then 5; the three arms).
        switch (leEvent)
        {
            case E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_CREATED:
            {
                if (miEventCallback == -1)
                {
                    miEventCallback = LobbyApiSetCallback(
                        mpServerInterface->GetLobbyAPIRef(), 4,
                        &ServerInterfacePlayerInfo::EventStatusCallback, this);
                }
                if (!mpFindUser)
                {
                    mpFindUser = LobbyFindUserCreate(mpServerInterface->GetLobbyAPIRef());
                    CGS_ASSERT_AT(mpFindUser,
                        "mpFindUser",
                        CGS_ARTIST_FILE, 449 /* ARTIST 0x8288873C */);
                }
                if (!mpStatbook)
                {
                    mpStatbook = LobbyStatbookCreate(mpServerInterface->GetLobbyAPIRef(), 1);
                    CGS_ASSERT_AT(mpStatbook,
                        "mpStatbook",
                        CGS_ARTIST_FILE, 455 /* ARTIST 0x82888780 */);
                }
                break;
            }
            case E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_DESTROYING:
            {
                if (miEventCallback != -1)
                {
                    LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miEventCallback);
                    miEventCallback = -1;
                }
                if (mpFindUser)
                {
                    LobbyFindUserDestroy(mpFindUser);
                    mpFindUser = 0;
                }
                if (mpStatbook)
                {
                    LobbyStatbookDestroy(mpStatbook);
                    mpStatbook = 0;
                }
                break;
            }
            case E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED:
            {
                meCurrentAction = E_ACTION_COUNT;
                mpPlayerInfo    = 0;
                break;
            }
            default:
                break;
        }
    }

    // -----------------------------------------------------------------------------------
    // EndAction @ 0x82878DD0
    //   Map the raw lobby error for the current action and finish the action.
    // -----------------------------------------------------------------------------------
    EServerInterfaceError ServerInterfacePlayerInfo::ConvertError(int liError, EAction leAction)
    {
        return ServerInterfaceComponent::ConvertError(liError, KA_DS_ERROR_TABLE_LOOKUP[leAction].mpMappingTable,
                                                      KA_DS_ERROR_TABLE_LOOKUP[leAction].miNumMappings);
    }

    void ServerInterfacePlayerInfo::EndAction(int liError)
    {
        // Qualified (direct) EndActionCore call through the inline ConvertError(int, EAction)
        // (DWARF CgsServerInterfacePlayerInfo.h; ARTIST 0x82878E0C bl, no vtable load).
        ServerInterfaceComponent::EndActionCore(ConvertError(liError, meCurrentAction));
        meCurrentAction = E_ACTION_COUNT;
    }

    // -----------------------------------------------------------------------------------
    // StartAction @ 0x82878D40
    //   Begin the action: record it, name it, and issue the lobby request.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::StartAction(EAction leAction, LobbyApiCallbackT* lpfCallback)
    {
        meCurrentAction = leAction;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[leAction]);   // direct: ARTIST 0x82878D68

        // One GetMessageBuffer (its h:719 assert once), evaluated first as the third argument.
        LobbyApiRequestCB(mpServerInterface->GetLobbyAPIRef(),
                          KAI_ACTION_CODE_MAPPING[meCurrentAction],
                          mpServerInterface->GetMessageBuffer(),
                          lpfCallback, this);
    }

    // -----------------------------------------------------------------------------------
    // GetPlayerXUIDByName @ 0x82888918
    //   ADDITIVE GROW (BrnNetwork::NetworkGamerCardManagerX360 TU): resolve a player's
    //   64-bit XUID from a gamer name. Stash the destination XUID slot at +0x28 (which
    //   otherwise holds the four account-settings flag bytes -- the two paths never
    //   coexist), seed the shared message buffer under the "PERS" tag, and issue the lobby
    //   request via the E_ACTION_LOAD_SETTINGS slot with the XUID completion callback.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::GetPlayerXUIDByName(const PlayerName* lpcPlayerName,
                                                        u64* lpXuidOut)
    {
        CGS_ASSERT_AT(lpXuidOut, "lpXUID", CGS_ARTIST_FILE, 1204 /* ARTIST 0x82888948 */);
        CGS_ASSERT_AT(lpcPlayerName, "lpPlayerName", CGS_ARTIST_FILE, 1205 /* ARTIST 0x8288896C */);

        mpXUID = lpXuidOut;   // +0x28 (aliases the account-settings flag bytes; stw @0x82888984)

        // GetMessageBuffer (h:719 assert) cleared in place, then fetched again for the tag.
        mpServerInterface->GetMessageBuffer()[0] = 0;

        // KI_MESSAGE_BUFFER_LEN (2048). The persona name reaches TagFieldSetString as a
        // const char* (the name buffer).
        TagFieldSetString(mpServerInterface->GetMessageBuffer(), 2048, "PERS",
                          reinterpret_cast<const char*>(lpcPlayerName));

        StartAction(E_ACTION_LOAD_SETTINGS, &ServerInterfacePlayerInfo::_GetPlayerXUIDCallback);
    }

    // -----------------------------------------------------------------------------------
    // _GetPlayerXUIDCallback @ 0x828796A0 (static; LobbyApiCallbackT-shaped)
    //   Lobby reports the resolved record for the XUID lookup. The component arrives via
    //   the void* user-data param (r5). On success (result == 0) decode the "MADDR" tag
    //   field into the caller's XUID slot via DirtyAddrToHostAddr; otherwise zero it. Then
    //   clear the pending XUID pointer, map the lobby result for the action, and finish.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::_GetPlayerXUIDCallback(LobbyApiRefT* /*lpRef*/,
                                                           LobbyApiMsgT* lpMsg, void* lpData)
    {
        ServerInterfacePlayerInfo* lpComponent =
            static_cast<ServerInterfacePlayerInfo*>(lpData);
        CGS_ASSERT_AT(lpComponent->mpXUID,
            "lpServerInterface->mpXUID",
            CGS_ARTIST_FILE, 1234 /* ARTIST 0x828796D8 */);

        // The lobby result code is read where it is used (ARTIST 0x828796E0 and 0x82879730).
        if (lpMsg->code == 0)
        {
            const char* lpField = TagFieldFind(lpMsg->pData, "MADDR");
            DirtyAddrToHostAddr(lpComponent->mpXUID, 8, reinterpret_cast<const DirtyAddrT*>(lpField));
        }
        else
        {
            *lpComponent->mpXUID = 0;
        }

        lpComponent->mpXUID = 0;                                 // stw 0,0x28
        lpComponent->EndAction(lpMsg->code);
    }

    // -----------------------------------------------------------------------------------
    // FindUserCallback @ 0x82878EC0 (static)
    //   Lobby reports a resolved user record; serialise it into the pending player-info
    //   destination and finish the FIND_USER action.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::FindUserCallback(void* lpUserData, const char* /*lpcName*/,
                                                     LobbyApiUserT* lpUser)
    {
        CGS_ASSERT_AT(lpUser, "lpUser", CGS_ARTIST_FILE, 736 /* ARTIST 0x82878EEC */);
        CGS_ASSERT_AT(lpUserData, "lpUserData", CGS_ARTIST_FILE, 737 /* ARTIST 0x82878F10 */);

        ServerInterfacePlayerInfo* lpPlayerInfoComponent =
            static_cast<ServerInterfacePlayerInfo*>(lpUserData);
        CGS_ASSERT_AT(lpPlayerInfoComponent, "lpPlayerInfoComponent", CGS_ARTIST_FILE, 741 /* ARTIST 0x82878F2C */);
        CGS_ASSERT_AT(lpPlayerInfoComponent->mpPlayerInfo, "lpPlayerInfoComponent->mpPlayerInfo",
                      CGS_ARTIST_FILE, 742 /* ARTIST 0x82878F54 */);

        lpPlayerInfoComponent->mpPlayerInfo->SerialiseFromUser(lpUser);
        // Direct (qualified) call: ARTIST 0x82878F88 bl, no vtable load.
        lpPlayerInfoComponent->ServerInterfaceComponent::EndActionCore(0);
        lpPlayerInfoComponent->meCurrentAction = E_ACTION_COUNT;
    }

    // -----------------------------------------------------------------------------------
    // GetLocalPlayerInfo @ 0x82878E30
    //   Query the local 'self' lobby user record and serialise it into lpPlayerInfo.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::GetLocalPlayerInfo(ServerInterfacePlayerInfoDataBase* lpPlayerInfo)
    {
        CGS_ASSERT_AT(lpPlayerInfo,
            "lpPlayerInfo", CGS_ARTIST_FILE, 652 /* ARTIST 0x82878E5C */);

        // Selector fourcc 0x73656C66 == 'self', buffer 0x234 (564) bytes into a local
        // scratch (recovered from the asm immediates @ 0x82878E78/0x82878E7C/0x82878E7C).
        u8 lacUserData[568];
        LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), 0x73656C66, lacUserData, 564);
        lpPlayerInfo->SerialiseFromUser(reinterpret_cast<const LobbyApiUserT*>(lacUserData));
    }

    // -----------------------------------------------------------------------------------
    // GetPlayerInfoByName @ 0x828887A0
    //   Begin an async find-user lookup of lpcPlayerName, routing the result into
    //   lpPlayerInfo. Translates the immediate find-user reject codes to action errors.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::GetPlayerInfoByName(const PlayerName* lpcPlayerName,
                                                        ServerInterfacePlayerInfoDataBase* lpPlayerInfo)
    {
        CGS_ASSERT_AT(lpcPlayerName,
            "lpcPlayerName",
            CGS_ARTIST_FILE, 675 /* ARTIST 0x828887DC */);
        CGS_ASSERT_AT(lpPlayerInfo,
            "lpPlayerInfo",
            CGS_ARTIST_FILE, 676 /* ARTIST 0x82888800 */);
        CGS_ASSERT_AT(mpFindUser,
            "Prepare the component before trying to use it",
            CGS_ARTIST_FILE, 677 /* ARTIST 0x82888828 */);

        mpPlayerInfo    = lpPlayerInfo;
        meCurrentAction = E_ACTION_FIND_USER;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[E_ACTION_FIND_USER]);   // direct call

        LobbyFindUserCancel(mpFindUser);

        // r4 is the persona name string; the PlayerName operand reaches LobbyFindUser as a
        // const char* (the name buffer). iFlags = 0, iWhatever = 1.
        s32 liResult = LobbyFindUser(mpFindUser,
                                     reinterpret_cast<const char*>(lpcPlayerName),
                                     &ServerInterfacePlayerInfo::FindUserCallback, this,
                                     0, 1);
        switch (liResult)
        {
        case 0:
            break;
        // ARTIST's jump table 0x82888898: -3 -> 'invp', -2 -> 'many', -1 -> 'soon'; the
        // blocks are laid out -1, -2, -3.
        case -1:
            EndAction(0x736F6F6E);   // 'soon' (too soon)
            break;
        case -2:
            EndAction(0x6D616E79);   // 'many' (too many requests)
            break;
        case -3:
            EndAction(0x696E7670);   // 'invp' (invalid player)
            break;
        default:
            CGS_FAIL_AT(
                "Unexpected return code from LobbyFindUser",
                CGS_ARTIST_FILE, 714 /* ARTIST 0x82888904 */);
            break;
        }
    }

    // -----------------------------------------------------------------------------------
    // SelectStatView @ 0x82878FA0
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::SelectStatView(const char* lpcView)
    {
        CGS_ASSERT_AT(mpStatbook,
            "mpStatbook",
            CGS_ARTIST_FILE, 797 /* ARTIST 0x82878FE0 */);

        meCurrentAction = E_ACTION_SELECT_VIEW;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[E_ACTION_SELECT_VIEW]);

        s32 liResult = LobbyStatbookFetchView(mpStatbook, lpcView);
        if (liResult < 0)
        {
            EndAction(liResult);   // inlined: ConvertError + the direct EndActionCore call
        }
    }

    // -----------------------------------------------------------------------------------
    // DownloadPlayersStats @ 0x82879070
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::DownloadPlayersStats(const char* lpacStatList)
    {
        CGS_ASSERT_AT(mpStatbook,
            "mpStatbook",
            CGS_ARTIST_FILE, 826 /* ARTIST 0x828790B0 */);

        meCurrentAction = E_ACTION_DOWNLOADING_STATS;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[E_ACTION_DOWNLOADING_STATS]);  // asm: off_82F33518 = table[3]

        s32 liResult = LobbyStatbookFetch(mpStatbook, 0, lpacStatList);
        if (liResult < 0)
        {
            EndAction(liResult);   // inlined: ConvertError + the direct EndActionCore call
        }
    }

    // -----------------------------------------------------------------------------------
    // DownloadStatViews @ 0x82879258
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::DownloadStatViews()
    {
        CGS_ASSERT_AT(mpStatbook,
            "mpStatbook",
            CGS_ARTIST_FILE, 973 /* ARTIST 0x82879290 */);

        meCurrentAction = E_ACTION_DOWNLOADING_VIEW_INFO;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[E_ACTION_DOWNLOADING_VIEW_INFO]);  // asm: off_82F3351C = table[4]

        s32 liResult = LobbyStatbookFetchViewInfo(mpStatbook);
        if (liResult < 0)
        {
            EndAction(liResult);   // inlined: ConvertError + the direct EndActionCore call
        }
    }

    // -----------------------------------------------------------------------------------
    // GetPlayerStats @ 0x82879140
    // -----------------------------------------------------------------------------------
    bool ServerInterfacePlayerInfo::GetPlayerStats(s32 liRow, char* lpacStatDataBuffer,
                                                   s32 liBufferLength)
    {
        CGS_ASSERT_AT(lpacStatDataBuffer,
            "lpacStatDataBuffer", CGS_ARTIST_FILE, 858 /* ARTIST 0x8287916C */);

        return LobbyStatbookRowData(mpStatbook, 0, static_cast<u32>(liRow),
                                    lpacStatDataBuffer, liBufferLength) != 0;
    }

    // -----------------------------------------------------------------------------------
    // GetRowType @ 0x828791B0
    //   Read the per-row info record and return its "type" field (record +0x110).
    // -----------------------------------------------------------------------------------
    bool ServerInterfacePlayerInfo::GetRowType(s32 liRow, s32* lpnType)
    {
        CGS_ASSERT_AT(lpnType,
            "lpnType", CGS_ARTIST_FILE, 913 /* ARTIST 0x828791D8 */);

        const LobbyStatbookRowInfoT* lpRowInfo =
            LobbyStatbookRowInfo(mpStatbook, static_cast<u32>(liRow));
        if (!lpRowInfo)
            return false;

        // The row "type" lives at +0x110 in the DirtySDK row-info record (named field).
        *lpnType = lpRowInfo->iType;
        return true;
    }

    // -----------------------------------------------------------------------------------
    // HasStatViewInfoBeenDownloaded @ 0x82879220
    // -----------------------------------------------------------------------------------
    bool ServerInterfacePlayerInfo::HasStatViewInfoBeenDownloaded()
    {
        return LobbyStatbookViewCount(mpStatbook) > 0;
    }

    // -----------------------------------------------------------------------------------
    // Update @ 0x82888560
    //   Poll any in-flight statbook action and finish it once complete (>0) or failed (<0).
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::Update()
    {
        if (meCurrentAction == E_ACTION_SELECT_VIEW && mpStatbook)
        {
            s32 liStatus = LobbyStatbookViewStatus(mpStatbook);
            if (liStatus > 0)
                EndAction(0);
            else if (liStatus < 0)
                EndAction(liStatus);
        }

        if (meCurrentAction == E_ACTION_DOWNLOADING_STATS && mpStatbook)
        {
            s32 liStatus = LobbyStatbookStatus(mpStatbook, 0);
            if (liStatus > 0)
                EndAction(0);
            else if (liStatus < 0)
                EndAction(liStatus);
        }

        if (meCurrentAction == E_ACTION_DOWNLOADING_VIEW_INFO && mpStatbook)
        {
            s32 liStatus = LobbyStatbookViewInfoStatus(mpStatbook);
            if (liStatus > 0)
                EndAction(0);
            else if (liStatus < 0)
                EndAction(liStatus);
        }
    }

    // -----------------------------------------------------------------------------------
    // EditAccount @ 0x82879458
    //   Write the three account-settings flags, then async-save them.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::EditAccount(bool lbAgreeToShareInfoEA,
                                                bool lbAgreeToShareInfoPartners,
                                                bool lbTelemetryEnable)
    {
        // The settings ref is fetched per call (ARTIST 0x82879478 / 0x828794AC / 0x828794C4 /
        // 0x82879504 reload mpServerInterface+0x88).
        // ARTIST makes all three numbers before the first call (0x82879468 to 0x828794A4), so each stands in a
        // local of its own. The PS3 build has other code here; the names follow DWARF's liTelemetryEnable of
        // GetAccountSettings (:1251).
        s32 liTelemetryEnable;
        if (lbTelemetryEnable)
        {
            liTelemetryEnable = 1;
        }
        else
        {
            liTelemetryEnable = 0;
        }
        s32 liAgreeToShareInfoEA;
        if (lbAgreeToShareInfoEA)
        {
            liAgreeToShareInfoEA = 1;
        }
        else
        {
            liAgreeToShareInfoEA = 0;
        }
        s32 liAgreeToShareInfoPartners;
        if (lbAgreeToShareInfoPartners)
        {
            liAgreeToShareInfoPartners = 1;
        }
        else
        {
            liAgreeToShareInfoPartners = 0;
        }

        LobbySettingSetNumber(mpServerInterface->GetSettingRef(), "TELE_NABL", liTelemetryEnable);
        LobbySettingSetNumber(mpServerInterface->GetSettingRef(), "SPM_EA",   liAgreeToShareInfoEA);
        LobbySettingSetNumber(mpServerInterface->GetSettingRef(), "SPM_PART", liAgreeToShareInfoPartners);

        meCurrentAction = E_ACTION_UPDATE_ACCOUNT;
        StartActionCore(KAPC_ACTION_NAMES[E_ACTION_UPDATE_ACCOUNT]);   // virtual here (bctrl 0x82879500)

        LobbySettingSave(mpServerInterface->GetSettingRef(),
                         &ServerInterfacePlayerInfo::UpdateSettingsCallback, this);
    }

    // -----------------------------------------------------------------------------------
    // GetAccountSettings @ 0x82879528
    //   Read the three account-settings flags back out of the lobby settings store.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::GetAccountSettings(bool* lpbAgreeToShareInfoEA,
                                                       bool* lpbAgreeToShareInfoPartners,
                                                       bool* lpbTelemetryEnable)
    {
        CGS_ASSERT_AT(lpbAgreeToShareInfoEA,
            "lpbAgreeToShareInfoEA",
            CGS_ARTIST_FILE, 1156 /* ARTIST 0x82879568 */);
        CGS_ASSERT_AT(lpbAgreeToShareInfoPartners,
            "lpbAgreeToShareInfoPartners",
            CGS_ARTIST_FILE, 1157 /* ARTIST 0x8287958C */);
        CGS_ASSERT_AT(lpbTelemetryEnable,
            "lpbTelemetryEnable",
            CGS_ARTIST_FILE, 1158 /* ARTIST 0x828795B0 */);

        // asm decodes all three flags identically: (cntlzw(GetNumber-1) & 0x20), i.e. == 1.
        // The settings ref is fetched per call (ARTIST 0x828795B8 / 0x828795EC / 0x82879614).
        *lpbAgreeToShareInfoEA       = LobbySettingGetNumber(mpServerInterface->GetSettingRef(), "SPM_EA", 0) == 1;
        *lpbAgreeToShareInfoPartners = LobbySettingGetNumber(mpServerInterface->GetSettingRef(), "SPM_PART", 0) == 1;
        *lpbTelemetryEnable          = LobbySettingGetNumber(mpServerInterface->GetSettingRef(), "TELE_NABL", 1) == 1;
    }

    // -----------------------------------------------------------------------------------
    // LoadSettings @ 0x82879638
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::LoadSettings()
    {
        meCurrentAction = E_ACTION_UPDATE_SETTINGS;   // asm stores 7 here
        StartActionCore(KAPC_ACTION_NAMES[E_ACTION_UPDATE_SETTINGS]);  // off_82F33528 "Load settings"

        LobbySettingLoad(mpServerInterface->GetSettingRef(),
                         &ServerInterfacePlayerInfo::LoadSettingsCallback, this);
    }

    // -----------------------------------------------------------------------------------
    // UpdateSettingsCallback @ 0x82879318 (static)
    //   Settings save/load completed: map the result and finish the action.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::UpdateSettingsCallback(DirtySock::LobbySettingRefT* /*lpRef*/,
                                                           s32 liResult, void* lpData)
    {
        CGS_ASSERT_AT(lpData, "lpData", CGS_ARTIST_FILE, 1055 /* ARTIST 0x8287933C */);
        ServerInterfacePlayerInfo* lpPlayerInfoComponent =
            static_cast<ServerInterfacePlayerInfo*>(lpData);
        CGS_ASSERT_AT(lpPlayerInfoComponent, "lpPlayerInfoComponent", CGS_ARTIST_FILE, 1057 /* ARTIST 0x82879360 */);

        lpPlayerInfoComponent->EndAction(liResult);
    }

    // Both empty: the owning server interface's suspend / resume fan-out reaches the shared
    // empty body for this component.
    void ServerInterfacePlayerInfo::Suspend()
    {
    }

    void ServerInterfacePlayerInfo::Resume()
    {
    }

    // -----------------------------------------------------------------------------------
    // LoadSettingsCallback (static)
    //   Settings load completed: map the result for the current action and finish it.
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::LoadSettingsCallback(DirtySock::LobbySettingRefT* /*lpRef*/,
                                                         s32 liResult, void* lpData)
    {
        CGS_ASSERT_AT(lpData, "lpData", CGS_ARTIST_FILE, 1077 /* ARTIST sub_828793B8 0x828793F0 */);
        ServerInterfacePlayerInfo* lpPlayerInfoComponent =
            static_cast<ServerInterfacePlayerInfo*>(lpData);
        CGS_ASSERT_AT(lpPlayerInfoComponent, "lpPlayerInfoComponent", CGS_ARTIST_FILE, 1079 /* ARTIST 0x8287940C */);

        lpPlayerInfoComponent->EndAction(liResult);
    }

    // -----------------------------------------------------------------------------------
    // EventStatusCallback (static)
    //   A lobby 'user' event about someone other than the local user: tell the component
    //   the player stats changed. The local user record ('self') is a LobbyApiUserT: its
    //   ident (+0) and its stat string (+0x28).
    // -----------------------------------------------------------------------------------
    void ServerInterfacePlayerInfo::EventStatusCallback(LobbyApiRefT* /*lpRef*/, LobbyApiMsgT* lpMsg,
                                                        void* lpData)
    {
        ServerInterfacePlayerInfo* lpPlayerInfoComponent = static_cast<ServerInterfacePlayerInfo*>(lpData);
        if (lpMsg->kind != 0x75736572)   // 'user'
        {
            return;
        }

        char lacStatData[260];
        LobbyApiUserT lUser;
        LobbyApiStatus(lpPlayerInfoComponent->mpServerInterface->GetLobbyAPIRef(), 0x73656C66 /* 'self' */,
                       &lUser, sizeof(lUser));

        TagFieldGetString(TagFieldFind(lpMsg->pData, "S"), lacStatData, sizeof(lacStatData), "");

        if (lUser.ident > 0
            && _strnicmp(lacStatData, lUser.stat, sizeof(lacStatData)) != 0)
        {
            lpPlayerInfoComponent->OnEvent(E_SERVER_INTERFACE_PLAYER_INFO_EVENT_STATS_CHANGED, 0);
        }
    }
}

#undef CGS_ARTIST_FILE
