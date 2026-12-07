#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // full ServerInterfaceDirtySock (GetLobbyAPIRef/GetGameManagerRef/GetConnAPIRef/GetMessageBuffer/GetSKU)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceComponent.h" // ServerInterfaceComponent (StartActionCore/EndActionCore/ConvertError)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h" // DSErrorToServerInterfaceError(Table)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGameParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGameSearchParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceQuickJoinParams.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGameResults.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePingRegions.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfoData.h" // EConversionFlags
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint / CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h" // CgsCore::SPrintf / SnPrintf / StrCat
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"
#include <string.h>                                      // memcpy / strlen / strcmp
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceGames.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX (CgsServerInterfaceGames.cpp).
// The DirtySock "games" component: owns the local play record (mLastGameRecord,
// a LobbyApiPlayT) and drives create/join/quick-join/search/leave/kick/lock/
// start/results actions through the lobby + game-manager DirtySDK handles.
//
// Member access is by name throughout; the LobbyApiPlayT field offsets are pinned
// in the header (grounded against this TU's asm).
//
// FLAGGED placeholder (honest -- contents live in unrecovered .rdata):
//   * gServerInterfaceErrorData    -- the static error-string table (shared with the
//                                     other components; Construct points mpErrorData at it).
// The per-action name, request-code and DirtySock-error tables hold the console values.

// ---- External DirtySDK / lobby C-API entry points used by this component. -------
// These live in the DirtySDK vendor SDK (not yet fully reconstructed in vendor/).
// A not-yet-homed callee is satisfied by its declaration under cl /c; no body needed.
struct LobbyApiRefT;
#include "connapi.h"   // ConnApiControl, DirtySock::ConnApiRefT / ConnApiCbInfoT

#include "lobbyname.h"       // LobbyNameCmp
#include "lobbytagfield.h"   // TagFieldFind / TagFieldGetNumber / TagFieldSet*
#include <xtl.h>             // XMemSet
// The DirtySDK and XDK entry points come from their own headers: a local extern "C"
// re-declaration with other parameter types collided with them in CgsNetworkUnity.
//
//
//
//
//
//
//
//
//

#define CGS_ARTIST_SERVER_GAMES_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceGames.cpp"

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceGames.cpp".

namespace CgsNetwork
{
    // ConvertFlags: decode a LobbyApiPlayT's uSysflags into the logical flag word the
    // queries test (locked == bit 5, started == bit 11). Homed elsewhere in CgsNetwork.
    u32 ConvertFlags(u32 luSysflags, EConversionFlags leDirection);

    // The shared debug-log stream (X360 off_82F335C8). The component routes its
    // "DirtySock: ..." progress lines through this global StrStream. Modelled as a free
    // helper so the call sites stay readable; the real sink is the network debug channel.
    void DirtySockDebugLog(const char* lpcText);

    // Raise a server-interface event up through the owning DirtySock interface. The X360
    // build invokes the interface's OnEvent vtable slot (this+0, +0x20); modelled here as
    // a free helper that forwards to OnEvent so the games component stays member-by-name.
    void RaiseServerInterfaceEvent(ServerInterfaceDirtySock* lpInterface, s32 liEvent, void* lpData);

    namespace
    {
        // ---- Selector / control / request fourccs (big-endian packed, as the asm
        //      immediates show). ----
        const s32 KI_SELECT_USERINFO   = 1936026726; // 'self'-style self-info status select
        const s32 KI_STATUS_BUF_SIZE   = 564;

        const s32 KI_GM_SELECT_ISSERVER = 1735616353; // GameManager "is server game" select
        const s32 KI_GM_SELECT_HASSRV   = 1735619190; // GameManager game-server select/control
        const s32 KI_GM_SELECT_PLAYREC  = 1735288431; // GameManager play-record status select
        const s32 KI_GM_REQ_NULL        = 1768386159; // synthesised request-failure tag

        const s32 KI_CONN_CTRL_DISCONNECT = 1936028531; // ConnApi disconnect control
        const s32 KI_CONN_CTRL_LATENCY    = 1936486260; // ConnApi latency-update control
        const s32 KI_CONN_CTRL_CONNTYPE   = 1735620146; // ConnApi connection-type control

        const s32 KI_LIST_FOUND_GAMES = 3;  // LobbyApi list id for the found-games display list

        const s32 KI_CB_CHANNEL_EVENT = 4;  // LobbyApi event-status callback channel
        const s32 KI_CB_CHANNEL_RESP  = 0;  // LobbyApi response callback channel

        // EventStatusCallback dispatch tags (asm switch cases).
        const s32 KI_EVENT_TAG_PLAYERS = 1886151033;
        const s32 KI_EVENT_TAG_RESET   = 1734438245;
        const s32 KI_EVENT_TAG_KICKED  = 1802068843;

        // SearchForGamesCallback "no results" synthesised error fourcc.
        const s32 KI_ERR_NO_RESULTS = 1852206692;

        // The shared message-buffer size.
        // (record length: CgsServerInterfaceDirtySock.h's KI_MESSAGE_BUFFER_SIZE)
        const s32 KI_PLAYER_RECORD_SIZE = 2136;

        // EventStatusCallback / OnEvent event ids passed up to the server interface.
        // (Values are E_SERVER_INTERFACE_EVENT enumerators; pinned from the asm `li r4,N`.)
        const s32 KI_EVT_PLAYER_PARAMS_CHANGED = 8;
        const s32 KI_EVT_GAME_RESET            = 9;
        const s32 KI_EVT_PLAYERS_CHANGED       = 14;
        const s32 KI_EVT_PARAM_CHANGED         = 15;
        const s32 KI_EVT_GAME_PARAMS_CHANGED   = 16;
        const s32 KI_EVT_DISCONNECTED          = 17;
        const s32 KI_EVT_HOST_MIGRATED         = 18;
    }

    // ---- Per-action tables (console rodata). ----
    // The per-action display names indexed by EAction (passed to StartActionCore).
    const char* ServerInterfaceGames::KAPC_ACTION_NAMES[ServerInterfaceGames::E_ACTION_COUNT] =
    {
        "Create Game",                // 0
        "Join game",                  // 1
        "Quick join",                 // 2
        "Search for games",           // 3
        "Cancel Search for games",    // 4
        "Leave game",                 // 5
        "Kick player",                // 6
        "Update game parameters",     // 7
        "Update player parameters",   // 8
        "Lock game",                  // 9
        "Unlock game",                // 10
        "Start game",                 // 11
        "Send Game Results"           // 12
    };

    // The DirtySDK request message code each action sends.
    const s32 ServerInterfaceGames::KAI_ACTION_CODE_MAPPING[ServerInterfaceGames::E_ACTION_COUNT] =
    {
        0x67637265,   // 'gcre'
        0x676A6F69,   // 'gjoi'
        0x6771776B,   // 'gqwk'
        0x67736561,   // 'gsea'
        0x67736561,   // 'gsea'
        0x676C6561,   // 'glea'
        0x67736574,   // 'gset'
        0x67736574,   // 'gset'
        0x67736574,   // 'gset'
        0x67736574,   // 'gset'
        0x67736574,   // 'gset'
        0x67737461,   // 'gsta'
        0x72616E6B    // 'rank'
    };

    // The DirtySock-error -> EServerInterfaceError mappings, laid out as one contiguous
    // block because that is how the console reads them: the search and cancel-search
    // lookup entries carry a count of 22 over the 2-entry search table, so ConvertError
    // walks on through the leave, kick/params/lock and start tables and the first four
    // entries of the results table.
    const DSErrorToServerInterfaceError KA_GAMES_DS_ERROR_MAPPINGS[76] =
    {
        // [0] create game
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x696E7670, E_SERVER_INTERFACE_GENERAL_ERROR_INVALID_PARAMS },        // 'invp'
        { 0x6D617574, E_SERVER_INTERFACE_GENERAL_ERROR_MASTER_NOT_AUTH },       // 'maut'
        { 0x696E676D, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_IN_GAME },         // 'ingm'
        { 0x6475706C, E_SERVER_INTERFACE_GAMES_ERROR_NAME_ALREADY_EXISTS },     // 'dupl'
        { 0x75726F6D, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_ROOM },            // 'urom'
        { 0x75757374, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_USERSET },         // 'uust'
        { 0x6E6C6F6B, E_SERVER_INTERFACE_GAMES_ERROR_USERSET_NOT_LOCKED },      // 'nlok'
        { 0x61757468, E_SERVER_INTERFACE_GAMES_ERROR_NOT_USERSET_HOST },        // 'auth'
        { 0x6D616E79, E_SERVER_INTERFACE_GAMES_ERROR_TOO_MANY_GAMES_IN_ROOM },  // 'many'
        // [10] join game
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x7567616D, E_SERVER_INTERFACE_GAMES_ERROR_UNKOWN_GAME },             // 'ugam'
        { 0x6D617574, E_SERVER_INTERFACE_GENERAL_ERROR_MASTER_NOT_AUTH },       // 'maut'
        { 0x616A6F69, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_JOINED },          // 'ajoi'
        { 0x696E676D, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_IN_GAME },         // 'ingm'
        { 0x66756C6C, E_SERVER_INTERFACE_GAMES_ERROR_GAME_FULL },               // 'full'
        { 0x6E737063, E_SERVER_INTERFACE_GAMES_ERROR_GAME_FULL },               // 'nspc'
        { 0x70617373, E_SERVER_INTERFACE_GAMES_ERROR_INVALID_PASSWORD },        // 'pass'
        { 0x61737461, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED },         // 'asta'
        { 0x6C6F636B, E_SERVER_INTERFACE_GAMES_ERROR_GAME_LOCKED },             // 'lock'
        { 0x70617274, E_SERVER_INTERFACE_GAMES_ERROR_INVALID_PARTITION },       // 'part'
        { 0x75757374, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_USERSET },         // 'uust'
        { 0x6E6C6F6B, E_SERVER_INTERFACE_GAMES_ERROR_USERSET_NOT_LOCKED },      // 'nlok'
        { 0x62616E64, E_SERVER_INTERFACE_GAMES_ERROR_PLAYER_BANNED },           // 'band'
        { 0x6A6F696E, E_SERVER_INTERFACE_GAMES_ERROR_USER_NOT_JOINED },         // 'join'
        // [25] quick join
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x7567616D, E_SERVER_INTERFACE_GAMES_ERROR_UNKOWN_GAME },             // 'ugam'
        { 0x6D617574, E_SERVER_INTERFACE_GENERAL_ERROR_MASTER_NOT_AUTH },       // 'maut'
        { 0x616A6F69, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_JOINED },          // 'ajoi'
        { 0x696E676D, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_IN_GAME },         // 'ingm'
        { 0x66756C6C, E_SERVER_INTERFACE_GAMES_ERROR_GAME_FULL },               // 'full'
        { 0x6E737063, E_SERVER_INTERFACE_GAMES_ERROR_GAME_FULL },               // 'nspc'
        { 0x70617373, E_SERVER_INTERFACE_GAMES_ERROR_INVALID_PASSWORD },        // 'pass'
        { 0x61737461, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED },         // 'asta'
        { 0x6C6F636B, E_SERVER_INTERFACE_GAMES_ERROR_GAME_LOCKED },             // 'lock'
        { 0x70617274, E_SERVER_INTERFACE_GAMES_ERROR_INVALID_PARTITION },       // 'part'
        { 0x75757374, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_USERSET },         // 'uust'
        { 0x6E6C6F6B, E_SERVER_INTERFACE_GAMES_ERROR_USERSET_NOT_LOCKED },      // 'nlok'
        { 0x62616E64, E_SERVER_INTERFACE_GAMES_ERROR_PLAYER_BANNED },           // 'band'
        { 0x6A6F696E, E_SERVER_INTERFACE_GAMES_ERROR_USER_NOT_JOINED },         // 'join'
        { 0x6E666E64, E_SERVER_INTERFACE_GAMES_ERROR_NO_GAMES_FOUND },          // 'nfnd'
        { 0x78697374, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_QUICK_JOINING },   // 'xist'
        { 0x696E7670, E_SERVER_INTERFACE_GENERAL_ERROR_INVALID_PARAMS },        // 'invp'
        { 0x6475706C, E_SERVER_INTERFACE_GAMES_ERROR_NAME_ALREADY_EXISTS },     // 'dupl'
        { 0x75726F6D, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_ROOM },            // 'urom'
        { 0x61757468, E_SERVER_INTERFACE_GAMES_ERROR_NOT_USERSET_HOST },        // 'auth'
        { 0x6D616E79, E_SERVER_INTERFACE_GAMES_ERROR_TOO_MANY_GAMES_IN_ROOM },  // 'many'
        // [47] search / cancel search
        { 0x6E666E64, E_SERVER_INTERFACE_GAMES_ERROR_NO_GAMES_FOUND },          // 'nfnd'
        { 0x75726F6D, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_ROOM },            // 'urom'
        // [49] leave game
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x7567616D, E_SERVER_INTERFACE_GAMES_ERROR_UNKOWN_GAME },             // 'ugam'
        { 0x6D617574, E_SERVER_INTERFACE_GENERAL_ERROR_MASTER_NOT_AUTH },       // 'maut'
        { 0x6A6F696E, E_SERVER_INTERFACE_GAMES_ERROR_USER_NOT_JOINED },         // 'join'
        { 0x67687374, E_SERVER_INTERFACE_GAMES_ERROR_HOST_CANT_LEAVE },         // 'ghst'
        { 0x61737461, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED },         // 'asta'
        { 0x6C6F636B, E_SERVER_INTERFACE_GAMES_ERROR_GAME_LOCKED },             // 'lock'
        { 0x61757468, E_SERVER_INTERFACE_GAMES_ERROR_NOT_USERSET_HOST },        // 'auth'
        // [57] kick player, update game/player parameters, lock, unlock
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x7567616D, E_SERVER_INTERFACE_GAMES_ERROR_UNKOWN_GAME },             // 'ugam'
        { 0x6D617574, E_SERVER_INTERFACE_GENERAL_ERROR_MASTER_NOT_AUTH },       // 'maut'
        { 0x6E676874, E_SERVER_INTERFACE_GAMES_ERROR_NOT_HOST },                // 'nght'
        { 0x6E67616D, E_SERVER_INTERFACE_GAMES_ERROR_NOT_IN_GAME },             // 'ngam'
        { 0x61737461, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED },         // 'asta'
        { 0x696E7670, E_SERVER_INTERFACE_GENERAL_ERROR_INVALID_PARAMS },        // 'invp'
        { 0x6E6F776E, E_SERVER_INTERFACE_GAMES_ERROR_NOT_OWNER_OF_GUEST },      // 'nown'
        // [65] start game
        { 0x6D697373, E_SERVER_INTERFACE_GENERAL_ERROR_MISSING_PARAMS },        // 'miss'
        { 0x7567616D, E_SERVER_INTERFACE_GAMES_ERROR_UNKOWN_GAME },             // 'ugam'
        { 0x6D617574, E_SERVER_INTERFACE_GENERAL_ERROR_MASTER_NOT_AUTH },       // 'maut'
        { 0x6E676874, E_SERVER_INTERFACE_GAMES_ERROR_NOT_HOST },                // 'nght'
        { 0x6E67616D, E_SERVER_INTERFACE_GAMES_ERROR_NOT_IN_GAME },             // 'ngam'
        { 0x61737461, E_SERVER_INTERFACE_GAMES_ERROR_ALREADY_STARTED },         // 'asta'
        { 0x6E65706C, E_SERVER_INTERFACE_GAMES_ERROR_NOT_ENOUGH_PLAYERS },      // 'nepl'
        // [72] send game results
        { 0x75757372, E_SERVER_INTERFACE_GAMES_ERROR_UNKNOWN_USER },            // 'uusr'
        { 0x626F6775, E_SERVER_INTERFACE_GAMES_ERROR_BOGUS_RESULT },            // 'bogu'
        { 0x71756974, E_SERVER_INTERFACE_GAMES_ERROR_QUIT },                    // 'quit'
        { 0x736F6F6E, E_SERVER_INTERFACE_GAMES_ERROR_RESULT_TOO_SOON },         // 'soon'
    };

    // Per-action { mapping table, count } used by EndAction -> ConvertError.
    const DSErrorToServerInterfaceErrorTable ServerInterfaceGames::KA_DS_ERROR_TABLE_LOOKUP[ServerInterfaceGames::E_ACTION_COUNT] =
    {
        { &KA_GAMES_DS_ERROR_MAPPINGS[0],  10 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[10], 15 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[25], 22 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[47], 22 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[47], 22 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[49], 8 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[57], 8 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[57], 8 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[57], 8 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[57], 8 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[57], 8 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[65], 7 },
        { &KA_GAMES_DS_ERROR_MAPPINGS[72], 4 }
    };
    CGS_STATIC_ASSERT((sizeof(KA_GAMES_DS_ERROR_MAPPINGS) / sizeof(KA_GAMES_DS_ERROR_MAPPINGS[0]) == 47 + 22 + 7),
                  "the search entry's count of 22 ends inside the results table");

    // ===================================================================
    // Lifecycle
    // ===================================================================

    void ServerInterfaceGames::Construct()
    {
        // The base's +0x04 slot (mpcCurrentAction) starts at the empty string and the
        // component is marked idle.
        mpcCurrentAction     = "";                          // +0x04
        meStatus             = 2;                           // +0x08
        miLastError          = 0;                           // +0x0C
        mpFoundGames         = 0;                            // +0x868
        mpServerInterface    = 0;                            // +0x86C
        meCurrentAction      = E_ACTION_COUNT;               // +0x870
        miEventCallback      = -1;                           // +0x874
        miRespCallback       = -1;                           // +0x878
        miRequestCallbackID  = -1;                           // +0x87C
        XMemSet(&mLastGameRecord, 0, KI_PLAYER_RECORD_SIZE);
        mpSearchSortCallback  = 0;                           // +0x880
        mpSearchSortUserData  = 0;                           // +0x884
        mpGameParamsA         = 0;                           // +0x888
        mpGameParamsB         = 0;                           // +0x88C
    }

    void ServerInterfaceGames::Destruct()
    {
        miEventCallback     = -1;
        mpFoundGames        = 0;
        mpServerInterface   = 0;
        meCurrentAction     = E_ACTION_COUNT;
        miRespCallback      = -1;
        miRequestCallbackID = -1;
        XMemSet(&mLastGameRecord, 0, KI_PLAYER_RECORD_SIZE);
        mpSearchSortCallback = 0;
        mpSearchSortUserData = 0;
        mpGameParamsA        = 0;
        mpGameParamsB        = 0;
    }

    bool ServerInterfaceGames::Prepare(ServerInterfaceDirtySock* lpServerInterface)
    {
        CGS_ASSERT_AT(miEventCallback == -1, "miEventCallback == -1", CGS_ARTIST_SERVER_GAMES_FILE, 313);
        CGS_ASSERT_AT(miRespCallback == -1, "miRespCallback == -1", CGS_ARTIST_SERVER_GAMES_FILE, 314);
        CGS_ASSERT_AT(mpFoundGames == 0, "!mpFoundGames", CGS_ARTIST_SERVER_GAMES_FILE, 315);

        mpServerInterface = lpServerInterface;
        meCurrentAction   = E_ACTION_COUNT;

        miEventCallback = LobbyApiSetCallback(lpServerInterface->GetLobbyAPIRef(),
                                              KI_CB_CHANNEL_EVENT,
                                              &EventStatusCallback,
                                              this);
        miRespCallback  = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(),
                                              KI_CB_CHANNEL_RESP,
                                              &RespCallback,
                                              this);
        AllocDisplayLists();

        // Register the per-game ConnAPI callback on the server interface and the
        // game-manager play-record callback.
        mpServerInterface->SetConnApiComponentCallback(E_COMPONENTS_GAMES, &ServerInterfaceGames::ConnApiCallback);
        GameManagerSetCallback(mpServerInterface->GetGameManagerRef(),
                               &GameManagerCallback,
                               this);

        XMemSet(&mLastGameRecord, 0, KI_PLAYER_RECORD_SIZE);
        mpSearchSortCallback = 0;
        mpSearchSortUserData = 0;
        mpGameParamsA        = 0;
        mpGameParamsB        = 0;
        return true;
    }

    bool ServerInterfaceGames::Release()
    {
        meCurrentAction = E_ACTION_COUNT;
        if (miEventCallback != -1)
        {
            LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miEventCallback);
            miEventCallback = -1;
        }
        if (miRespCallback != -1)
        {
            LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miRespCallback);
            miRespCallback = -1;
        }
        FreeDisplayLists();
        XMemSet(&mLastGameRecord, 0, KI_PLAYER_RECORD_SIZE);
        mpSearchSortCallback = 0;
        mpSearchSortUserData = 0;
        mpGameParamsA        = 0;
        mpGameParamsB        = 0;
        mpServerInterface    = 0;
        return true;
    }

    void ServerInterfaceGames::FreeDisplayLists()
    {
        if (mpFoundGames)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "********++++++++++\nFREEING FOUND GAMES\n********++++++++++\n";
            LobbyApiListFree(mpServerInterface->GetLobbyAPIRef(), KI_LIST_FOUND_GAMES, mpFoundGames);
            mpFoundGames = 0;
        }
    }

    // ===================================================================
    // Action plumbing
    // ===================================================================

    void ServerInterfaceGames::StartAction(EAction leAction, LobbyApiCallbackT* lpfnCallback)
    {
        meCurrentAction = leAction;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[leAction]);   // direct call

        // One GetMessageBuffer (its h:719 assert once), evaluated first as the third argument.
        s32 liResult = LobbyApiRequestCB(mpServerInterface->GetLobbyAPIRef(),
                                         KAI_ACTION_CODE_MAPPING[meCurrentAction],
                                         mpServerInterface->GetMessageBuffer(), lpfnCallback, this);
        miRequestCallbackID = liResult;
        if (liResult <= 0)
            miRequestCallbackID = -1;
    }

    void ServerInterfaceGames::StartGameManagerAction(EAction leAction, LobbyApiCallbackT* lpfnCallback)
    {
        meCurrentAction = leAction;
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[leAction]);

        // One GetMessageBuffer (its h:719 assert once), evaluated first as the third argument.
        s32 liResult = GameManagerRequestCb(mpServerInterface->GetGameManagerRef(),
                                            KAI_ACTION_CODE_MAPPING[meCurrentAction],
                                            mpServerInterface->GetMessageBuffer(), lpfnCallback, this);
        if (liResult < 0)
        {
            // Synthesise an immediate failure callback when the request could not be sent.
            LobbyApiMsgT lMsg;
            XMemSet(&lMsg, 0, sizeof(lMsg));
            lMsg.code = KI_GM_REQ_NULL;
            lpfnCallback(mpServerInterface->GetLobbyAPIRef(), &lMsg, this);
        }
    }

    void ServerInterfaceGames::EndAction(s32 liError)
    {
        CGS_ASSERT_AT(meCurrentAction != E_ACTION_COUNT,
            "meCurrentAction != E_ACTION_COUNT",
            CGS_ARTIST_SERVER_GAMES_FILE, 1013 /* ARTIST 0x82877F88 */);

        const EServerInterfaceError leMapped = ServerInterfaceComponent::ConvertError(
            liError, KA_DS_ERROR_TABLE_LOOKUP[meCurrentAction].mpMappingTable,
            KA_DS_ERROR_TABLE_LOOKUP[meCurrentAction].miNumMappings);
        ServerInterfaceComponent::EndActionCore(leMapped);

        meCurrentAction     = E_ACTION_COUNT;
        miRequestCallbackID = -1;
    }

    // ===================================================================
    // Static callbacks
    // ===================================================================

    void ServerInterfaceGames::DefaultCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg, void* lpUserData)
    {
        static_cast<ServerInterfaceGames*>(lpUserData)->EndAction(lpMsg->code);
    }

    void ServerInterfaceGames::LeaveGameCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg, void* lpUserData)
    {
        ServerInterfaceGames* lpSelf = static_cast<ServerInterfaceGames*>(lpUserData);
        CGS_ASSERT_AT(lpSelf != 0,
            "lpLobbyComponent", CGS_ARTIST_FILE, 661 /* ARTIST 0x82891384 */);
        ConnApiControl(lpSelf->mpServerInterface->GetConnAPIRef(),
                       KI_CONN_CTRL_DISCONNECT, 0, 0, "");
        if (lpSelf->IsLocalPlayerInGame())
        {
            s32 liError = lpMsg->code;
            if (liError)
            {
                lpSelf->EndAction(liError);
            }
        }
    }

    void ServerInterfaceGames::SearchForGamesCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg,
                                                      void* lpUserData)
    {
        // DWARF CgsServerInterfaceGames.cpp:1208 lists only lpGamesComponent. ARTIST (0x82878008..0x82878048)
        // keeps the message in a register and re-reads its code word for the plain EndAction call.
        ServerInterfaceGames* lpGamesComponent = static_cast<ServerInterfaceGames*>(lpUserData);
        if (lpMsg->code == 0 && TagFieldGetNumber(TagFieldFind(lpMsg->pData, "COUNT"), 0) == 0)
        {
            lpGamesComponent->EndAction(KI_ERR_NO_RESULTS);
        }
        else
        {
            lpGamesComponent->EndAction(lpMsg->code);
        }
    }

    void ServerInterfaceGames::ReceivedGameEvent(LobbyApiMsgT* lpMsg)
    {
        ServerInterfaceGames* lpSelf = this;
        if (static_cast<u32>(lpSelf->meCurrentAction) < 3u)
        {
            const char* lpField = TagFieldFind(lpMsg->pData, "IDENT");
            s32 liIdent = TagFieldGetNumber(lpField, -1);
            if (liIdent == lpSelf->mLastGameRecord.iIdent)
            {
                lpSelf->EndAction(lpMsg->code);
            }
        }
    }

    void ServerInterfaceGames::EventStatusCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg,
                                                   void* lpUserData)
    {
        // Prepare registers `this` directly as the callback user data.
        ServerInterfaceGames* lpSelf = static_cast<ServerInterfaceGames*>(lpUserData);
        // ARTIST 0x82877D00..0x82877D74 tests the three tags in this order ('play', 'game', 'kick'),
        // not in value order: an if / else-if chain (a switch sorts its compares by value).
        if (lpMsg->kind == KI_EVENT_TAG_PLAYERS)
        {
            RaiseServerInterfaceEvent(lpSelf->mpServerInterface, KI_EVT_PLAYER_PARAMS_CHANGED, 0);
        }
        else if (lpMsg->kind == KI_EVENT_TAG_RESET)
        {
            // The lobby 'game' event goes to the (virtual) ReceivedGameEvent with the message.
            lpSelf->ReceivedGameEvent(lpMsg);
        }
        else if (lpMsg->kind == KI_EVENT_TAG_KICKED)
        {
            const char* lpField = TagFieldFind(lpMsg->pData, "REASON");
            s32 liReason = TagFieldGetNumber(lpField, 5);
            s32 laReason[4];
            laReason[0] = liReason;
            RaiseServerInterfaceEvent(lpSelf->mpServerInterface, KI_EVT_GAME_RESET, laReason);
        }
    }

    void ServerInterfaceGames::GameManagerCallback(GameManagerRefT* /*lpGameManager*/, GameManagerCBDataT* lpCBData,
                                                   void* lpUserData)
    {
        ServerInterfaceGames* lpSelf = static_cast<ServerInterfaceGames*>(lpUserData);
        switch (lpCBData->eType)
        {
        case GAMEMANAGER_CBTYPE_PRE_ADD:
        case GAMEMANAGER_CBTYPE_POST_ADD:
        case GAMEMANAGER_CBTYPE_PRE_DEL:
            return;
        case GAMEMANAGER_CBTYPE_POST_DEL:
            XMemSet(&lpSelf->mLastGameRecord, 0, KI_PLAYER_RECORD_SIZE);
            if (lpSelf->meCurrentAction == E_ACTION_LEAVE_GAME)
            {
                lpSelf->EndAction(0);
            }
            else
            {
                lpSelf->mpServerInterface->OnEvent(E_SERVER_INTERFACE_GAMES_EVENT_GAME_DELETED, 0);
                ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Game connection disconnected\n";
            }
            ConnApiControl(lpSelf->mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_DISCONNECT, 0, 0, "");
            return;
        case GAMEMANAGER_CBTYPE_PLAYINFO:
            lpSelf->ProcessGameManagerPlayRecord();
            return;
        default:
            CGS_FAIL_AT(
                "Unknown GameManager event",
                CGS_ARTIST_SERVER_GAMES_FILE, 764 /* ARTIST 0x82891514 */);
            return;
        }
    }

    s32 ServerInterfaceGames::FoundGamesSort(void* lpSortRef, s32 /*liSortCon*/, void* lpGameA, void* lpGameB)
    {
        ServerInterfaceGames* lpSelf = static_cast<ServerInterfaceGames*>(lpSortRef);
        if (!lpSelf->mpGameParamsA || !lpSelf->mpGameParamsB)
            return 0;
        lpSelf->mpGameParamsA->SerialiseFromGame(lpGameA);
        lpSelf->mpGameParamsB->SerialiseFromGame(lpGameB);
        return lpSelf->mpSearchSortCallback(lpSelf->mpSearchSortUserData,
                                            lpSelf->mpGameParamsA, lpSelf->mpGameParamsB);
    }

    // ===================================================================
    // Actions
    // ===================================================================

    void ServerInterfaceGames::CreateGame(const ServerInterfaceGameParamsBase* lpGameParams,
                                          const ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: CreateGame\n";

        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        lpGameParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);
        lpPlayerParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);

        // Game-server games append the ping-region preference list to the request.
        if (GameManagerStatus(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_HASSRV, 0, 0) == 1)
        {
            char lacRegions[250];
            lacRegions[0] = 0;

            ServerInterfacePingRegions* lpPingRegions =
                static_cast<ServerInterfacePingRegions*>(mpServerInterface->GetPingRegionsComponent());
            if (lpPingRegions)
            {
                s32 liCount = lpPingRegions->GetNumberOfPingRegions();
                if (liCount > 0)
                {
                    for (s32 i = 0; i < liCount; ++i)
                    {
                        char lacValue[6];
                        s32 liPing = lpPingRegions->GetPingValue(i);
                        if (liPing > -1)
                            CgsCore::SnPrintf(lacValue, sizeof(lacValue), "%d", liPing);
                        else
                            CgsCore::SnPrintf(lacValue, sizeof(lacValue), "9999");
                        CgsCore::StrCat(lacRegions, sizeof(lacRegions), lacValue);
                        if (i < liCount - 1)
                            CgsCore::StrCat(lacRegions, sizeof(lacRegions), ",");
                    }
                    lacRegions[sizeof(lacRegions) - 1] = 0;
                    TagFieldSetRaw(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "REGIONS",
                                   lacRegions);
                }
            }
        }

        StartGameManagerAction(E_ACTION_CREATE_GAME, &OnlyFinishOnErrorCallback);
    }

    void ServerInterfaceGames::JoinGame(const ServerInterfaceGameParamsBase* lpGameParams,
                                        const ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: JoinGame\n";

        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        lpGameParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);
        lpPlayerParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);

        StartGameManagerAction(E_ACTION_JOIN_GAME, &OnlyFinishOnErrorCallback);
    }

    void ServerInterfaceGames::QuickJoinGame(const ServerInterfaceQuickJoinParamsBase* lpQuickJoinParams,
                                             const ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: QuickJoinGame\n";

        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "MODE", 0);
        lpQuickJoinParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);
        lpPlayerParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);

        StartGameManagerAction(E_ACTION_QUICK_JOIN_GAME, &OnlyFinishOnErrorCallback);
    }

    void ServerInterfaceGames::SearchForGames(ServerInterfaceGameSearchParamsBase* lpSearchParams)
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: SearchForGames \n";
        CGS_ASSERT_AT(mpFoundGames != 0, "mpFoundGames", CGS_ARTIST_SERVER_GAMES_FILE, 1176 /* ARTIST 0x82886FEC */);

        // GetMessageBuffer asserts itself (h:719); no second check here.
        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        LobbyApiListFlush(mpServerInterface->GetLobbyAPIRef(), KI_LIST_FOUND_GAMES);
        DispListClear(mpFoundGames);
        DispListOrder(mpFoundGames);
        lpSearchParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);

        StartAction(E_ACTION_SEARCH_FOR_GAMES, &SearchForGamesCallback);
    }

    void ServerInterfaceGames::CancelSearchForGames()
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: CancelSearchForGames \n";
        if (meCurrentAction == E_ACTION_CANCEL_SEARCH_FOR_GAMES)
            return;

        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        lpcBuffer[0] = 0;
        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "CANCEL", 1);
        StartAction(E_ACTION_CANCEL_SEARCH_FOR_GAMES, &DefaultCallback);
    }

    void ServerInterfaceGames::UpdateGameParameters(ServerInterfaceGameParamsBase* lpGameParams)
    {
        CGS_ASSERT_AT(IsLocalPlayerHost(), "IsLocalPlayerHost()", CGS_ARTIST_SERVER_GAMES_FILE, 1705 /* ARTIST 0x828874F0 */);

        // GetMessageBuffer asserts itself (h:719); no second check here.
        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        lpGameParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);
        StartAction(E_ACTION_UPDATE_GAME_PARAMS, &DefaultCallback);
    }

    void ServerInterfaceGames::LockGame()
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE, 1952 /* ARTIST 0x82887EF0 */);
        CGS_ASSERT_AT(IsLocalPlayerHost(), "IsLocalPlayerHost()", CGS_ARTIST_SERVER_GAMES_FILE, 1953 /* ARTIST 0x82887F20 */);

        // GetMessageBuffer asserts itself (h:719); no second check here.
        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        lpcBuffer[0] = 0;
        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "SYSFLAGS",
                          static_cast<s32>(mLastGameRecord.uSysflags | 0x1000));
        StartAction(E_ACTION_LOCK_GAME, &DefaultCallback);
    }

    void ServerInterfaceGames::UnlockGame()
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE, 1924 /* ARTIST 0x82887DF0 */);
        CGS_ASSERT_AT(IsLocalPlayerHost(), "IsLocalPlayerHost()", CGS_ARTIST_SERVER_GAMES_FILE, 1925 /* ARTIST 0x82887E20 */);

        // GetMessageBuffer asserts itself (h:719); no second check here.
        char* lpcBuffer = mpServerInterface->GetMessageBuffer();

        lpcBuffer[0] = 0;
        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "SYSFLAGS",
                          static_cast<s32>(mLastGameRecord.uSysflags & 0xFFFFEFFF));
        StartAction(E_ACTION_UNLOCK_GAME, &DefaultCallback);
    }

    void ServerInterfaceGames::KickPlayerByID(s32 liPlayerID, EKickReason leReason, bool lbBan)
    {
        for (s32 i = 0; ; ++i)
        {
            CGS_ASSERT_AT(IsLocalPlayerInGame(),
                "IsLocalPlayerInGame()", CGS_ARTIST_FILE, 1726 /* ARTIST 0x8289166C */);

            if (i >= mLastGameRecord.iCount)
                break;
            if (mLastGameRecord.aOpponents[i].iIdent == liPlayerID)
            {
                KickPlayer(mLastGameRecord.aOpponents[i].strPers, leReason, lbBan);
                return;
            }
        }
    }

    void ServerInterfaceGames::SetGameServerConnectionType(EGameServerConnectionType leConnectionType)
    {
        CGS_ASSERT_AT(mpServerInterface->GetGameManagerRef() != 0,
                      "mpServerInterface->GetGameManagerRef()", CGS_ARTIST_SERVER_GAMES_FILE, 2267);
        CGS_ASSERT_AT(mpServerInterface->GetConnAPIRef() != 0,
                      "mpServerInterface->GetConnAPIRef()", CGS_ARTIST_SERVER_GAMES_FILE, 2268);

        switch (leConnectionType)
        {
        case E_GAME_SERVER_CONNECTION_TYPE_NONE:
            GameManagerControl(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_HASSRV, 0, 0, 0);
            ConnApiControl(mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_CONNTYPE, 3, 0, 0);
            break;
        case E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_BOTH:
            GameManagerControl(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_HASSRV, 1, 0, 0);
            ConnApiControl(mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_CONNTYPE, 3, 3, 0);
            break;
        case E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_VOIP_ONLY:
            GameManagerControl(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_HASSRV, 1, 0, 0);
            ConnApiControl(mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_CONNTYPE, 3, 2, 0);
            break;
        case E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_GAME_ONLY:
            GameManagerControl(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_HASSRV, 1, 0, 0);
            ConnApiControl(mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_CONNTYPE, 3, 1, 0);
            break;
        case E_GAME_SERVER_CONNECTION_TYPE_NO_FALLBACK:
            GameManagerControl(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_HASSRV, 1, 0, 0);
            ConnApiControl(mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_CONNTYPE, 3, 0, 0);
            break;
        default:
            CGS_FAIL_AT("Invalid game server connection type\n", CGS_ARTIST_SERVER_GAMES_FILE, 2309);
            break;
        }
    }

    void ServerInterfaceGames::RegisterGameSearchSortCallback(SearchResultsSortCallback lpfnCallback,
                                                              void* lpUserData,
                                                              ServerInterfaceGameParamsBase* lpParamsA,
                                                              ServerInterfaceGameParamsBase* lpParamsB)
    {
        mpSearchSortCallback = lpfnCallback;
        mpSearchSortUserData = lpUserData;
        mpGameParamsA        = lpParamsA;
        mpGameParamsB        = lpParamsB;
        DispListSort(mpFoundGames, this, 0, &FoundGamesSort);
    }

    void ServerInterfaceGames::SendGameResult(const ServerInterfaceGameResultsBase* lpGameResults)
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySockLobby: SendGameResult";

        LobbyApiUserT lUser;
        LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_USERINFO,
                       &lUser, sizeof(lUser));

        char* lpcBuffer = mpServerInterface->GetMessageBuffer();
        CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE, 2038);

        // When the game has a server-auth string, it must be present.
        const bool lbHasServerAuth = ((mLastGameRecord.uSysflags >> 18) & 1) != 0;
        if (lbHasServerAuth)
        {
            CGS_ASSERT_AT(::strlen(mLastGameRecord.strAuth) > 0,
                          "strlen( mLastGameRecord.strAuth ) > 0", CGS_ARTIST_SERVER_GAMES_FILE, 2043);
        }

        lpcBuffer[0] = 0;
        TagFieldSetEpoch(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "WHEN",
                         mLastGameRecord.uWhen);
        TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "REPT", lUser.name);
        TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "AUTH", mLastGameRecord.strAuth);
        TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "VENUE", 0);
        TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "SKU", mpServerInterface->GetSKU());

        for (s32 i = 0; i < mLastGameRecord.iCount; ++i)
        {
            char lacKey[32];
            CgsCore::SPrintf(lacKey, 32, "NAME%d", i);
            TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey,
                              mLastGameRecord.aOpponents[i].strPers);
            CgsCore::SPrintf(lacKey, 32, "TEAM%d", i);
            TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey, i);
            CgsCore::SPrintf(lacKey, 32, "WEIGHT%d", i);
            TagFieldSetNumber(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, lacKey, 0);
        }

        lpGameResults->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Uploading: " << lpcBuffer << "\n";

        StartAction(E_ACTION_SEND_RESULTS, &DefaultCallback);
    }

    void ServerInterfaceGames::UpdatePlayerParameters(s32 liPlayerID,
                                                      ServerInterfacePlayerParamsBase* lpPlayerParams)
    {
        CGS_ASSERT_AT(lpPlayerParams != 0, "lpPlayerParams", CGS_ARTIST_SERVER_GAMES_FILE, 1827);
        CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE, 1828);
        CGS_ASSERT_AT(liPlayerID != -1, "Invalid player ID", CGS_ARTIST_SERVER_GAMES_FILE, 1829);

        s32 i = 0;
        for (; ; ++i)
        {
            CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE, 1726);
            if (i >= mLastGameRecord.iCount || mLastGameRecord.aOpponents[i].iIdent == liPlayerID)
                break;
        }

        char lacSelf[576];
        LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_USERINFO,
                       lacSelf, KI_STATUS_BUF_SIZE);
        CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE, 1726);
        CGS_ASSERT(i < mLastGameRecord.iCount, "Could not find PlayerID");

        const s32 liLocalPlayerID = *reinterpret_cast<s32*>(lacSelf);
        const bool lbDifferentPlayer = (mLastGameRecord.aOpponents[i].iIdent != liLocalPlayerID);

        if (lbDifferentPlayer)
        {
            char lacSelf2[576];
            LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_USERINFO,
                           lacSelf2, KI_STATUS_BUF_SIZE);
            bool lbIsHost = false;
            if (IsLocalPlayerInGame() && *reinterpret_cast<s32*>(lacSelf2) == GetHostPlayerID())
                lbIsHost = true;
            CGS_ASSERT_AT(lbIsHost,
                       "Not the host but trying to modify another player's parameters", CGS_ARTIST_SERVER_GAMES_FILE, 1845);
        }

        char* lpcBuffer = mpServerInterface->GetMessageBuffer();
        CGS_ASSERT(lpcBuffer != 0, "mpacMessageBuffer");
        lpcBuffer[0] = 0;

        lpcBuffer = mpServerInterface->GetMessageBuffer();
        CGS_ASSERT(lpcBuffer != 0, "mpacMessageBuffer");
        lpPlayerParams->SerialiseToString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE);

        if (lbDifferentPlayer)
        {
            char lacSelf3[576];
            LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_USERINFO,
                           lacSelf3, KI_STATUS_BUF_SIZE);
            bool lbIsHost = false;
            if (IsLocalPlayerInGame() && *reinterpret_cast<s32*>(lacSelf3) == GetHostPlayerID())
                lbIsHost = true;
            if (lbIsHost)
            {
                lpcBuffer = mpServerInterface->GetMessageBuffer();
                CGS_ASSERT(lpcBuffer != 0, "mpacMessageBuffer");
                TagFieldSetString(lpcBuffer, KI_MESSAGE_BUFFER_SIZE, "PERS",
                                  mLastGameRecord.aOpponents[i].strPers);
            }
        }

        StartAction(E_ACTION_UPDATE_PLAYER_PARAMS, &DefaultCallback);
    }

    // ===================================================================
    // Play-record diffing
    // ===================================================================

    void ServerInterfaceGames::ProcessGameManagerPlayRecord()
    {
        DirtySock::LobbyApiPlayT lNewRecord;
        memcpy(&lNewRecord, &mLastGameRecord, KI_PLAYER_RECORD_SIZE);
        GameManagerStatus(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_PLAYREC,
                          &mLastGameRecord, KI_PLAYER_RECORD_SIZE);

        if (mLastGameRecord.strName[0])
        {
            bool lbPlayersLeft = CheckForPlayerChange(&mLastGameRecord, &lNewRecord,
                                                      E_SERVER_INTERFACE_GAMES_EVENT_PLAYER_ADDED,
                                                      E_SERVER_INTERFACE_GAMES_EVENT_ADDED_TO_GAME);
            bool lbPlayersJoined = CheckForPlayerChange(&lNewRecord, &mLastGameRecord,
                                                        E_SERVER_INTERFACE_GAMES_EVENT_PLAYER_REMOVED,
                                                        E_SERVER_INTERFACE_GAMES_EVENT_REMOVED_FROM_GAME);
            if (lbPlayersJoined | lbPlayersLeft)
                mpServerInterface->OnEvent(E_SERVER_INTERFACE_GAMES_EVENT_PLAYER_LIST_CHANGED, 0);

            // Slots / privilege change -> push a latency-update control. asm sign-extends
            // bMaxsize (extsb) before comparing/subtracting.
            const s8 liMaxsize    = mLastGameRecord.iMaxsize;
            const s8 liNewMaxsize = lNewRecord.iMaxsize;
            if (liMaxsize != liNewMaxsize ||
                mLastGameRecord.iPrivSlots != lNewRecord.iPrivSlots)
            {
                ConnApiControl(mpServerInterface->GetConnAPIRef(), KI_CONN_CTRL_LATENCY,
                               liMaxsize - mLastGameRecord.iPrivSlots,
                               mLastGameRecord.iPrivSlots, 0);
            }

            if (::strcmp(mLastGameRecord.strParams, lNewRecord.strParams) != 0 ||
                mLastGameRecord.uSysflags != lNewRecord.uSysflags ||
                mLastGameRecord.uCustflags != lNewRecord.uCustflags)
            {
                mpServerInterface->OnEvent(E_SERVER_INTERFACE_GAMES_EVENT_GAME_PARAMETERS_CHANGED, 0);
            }

            CheckForPlayerParameterChange(&lNewRecord, &mLastGameRecord);

            if (mLastGameRecord.iIdent != lNewRecord.iIdent &&
                mLastGameRecord.iIdent && lNewRecord.iIdent)
            {
                mpServerInterface->OnEvent(E_SERVER_INTERFACE_GAMES_EVENT_GAME_ID_CHANGED, 0);
            }
        }
    }

    // DWARF CgsServerInterfaceGames.cpp:2091..:2095 lists exactly these locals (the local user record is
    // read through GetLocalPlayerUserData, ARTIST 0x82878404 inlines it); the event data of the general
    // event is the player's ident (PS3 passes it as the second OnEvent argument, ARTIST re-reads it
    // from the record at 0x82878470).
    bool ServerInterfaceGames::CheckForPlayerChange(const DirtySock::LobbyApiPlayT* lpFirstGameReport,
                                                    const DirtySock::LobbyApiPlayT* lpSecondGameReport,
                                                    EServerInterfaceEvent leGeneralPlayerChangeEvent,
                                                    EServerInterfaceEvent leLocalPlayerChangeEvent)
    {
        s32 liFirstGamePlayerIndex;
        s32 liSecondGamePlayerIndex;
        bool lbPlayerListChanged = false;
        bool lbPlayerFound;
        LobbyApiUserT lUser;

        GetLocalPlayerUserData(&lUser);
        for (liFirstGamePlayerIndex = 0; liFirstGamePlayerIndex < lpFirstGameReport->iCount; ++liFirstGamePlayerIndex)
        {
            lbPlayerFound = false;
            for (liSecondGamePlayerIndex = 0; liSecondGamePlayerIndex < lpSecondGameReport->iCount; ++liSecondGamePlayerIndex)
            {
                if (lpSecondGameReport->aOpponents[liSecondGamePlayerIndex].iIdent ==
                    lpFirstGameReport->aOpponents[liFirstGamePlayerIndex].iIdent)
                {
                    lbPlayerFound = true;
                    break;
                }
            }
            if (!lbPlayerFound)
            {
                lbPlayerListChanged = true;
                mpServerInterface->OnEvent(leGeneralPlayerChangeEvent,
                    reinterpret_cast<void*>(static_cast<intptr_t>(lpFirstGameReport->aOpponents[liFirstGamePlayerIndex].iIdent)));
                if (lpFirstGameReport->aOpponents[liFirstGamePlayerIndex].iIdent == lUser.ident)
                {
                    mpServerInterface->OnEvent(leLocalPlayerChangeEvent, 0);
                }
            }
        }
        return lbPlayerListChanged;
    }

    // DWARF CgsServerInterfaceGames.cpp:2144..:2146 (lbChanged, liOldGamePlayerIndex, liNewGamePlayerIndex).
    // ARTIST 0x82878580: `li r4,0xF` with r5 left holding the new report's matching index
    // (the loop counter lives in r5), and the PS3 body passes that index (`OnEvent(15, v11)`):
    // the event's data is the player's index in the NEW report, not 0.
    bool ServerInterfaceGames::CheckForPlayerParameterChange(const DirtySock::LobbyApiPlayT* lpOldGameReport,
                                                             const DirtySock::LobbyApiPlayT* lpNewGameReport)
    {
        bool lbChanged;
        s32 liOldGamePlayerIndex;
        s32 liNewGamePlayerIndex;

        lbChanged = false;
        for (liOldGamePlayerIndex = 0; liOldGamePlayerIndex < lpOldGameReport->iCount; ++liOldGamePlayerIndex)
        {
            for (liNewGamePlayerIndex = 0; liNewGamePlayerIndex < lpNewGameReport->iCount; ++liNewGamePlayerIndex)
            {
                if (lpOldGameReport->aOpponents[liOldGamePlayerIndex].iIdent ==
                    lpNewGameReport->aOpponents[liNewGamePlayerIndex].iIdent)
                {
                    if (::strcmp(lpOldGameReport->aOpponents[liOldGamePlayerIndex].strParams,
                                 lpNewGameReport->aOpponents[liNewGamePlayerIndex].strParams) != 0)
                    {
                        mpServerInterface->OnEvent(E_SERVER_INTERFACE_GAMES_EVENT_PLAYER_PARAMETERS_CHANGED,
                                                   reinterpret_cast<void*>(static_cast<intptr_t>(liNewGamePlayerIndex)));
                        lbChanged = true;   // after the call: ARTIST 0x82878594 `li r3,1` follows the bctrl
                    }
                    break;
                }
            }
        }
        return lbChanged;
    }

    // ===================================================================
    // Queries
    // ===================================================================

    s32 ServerInterfaceGames::GetGameID()
    {
        if (!IsLocalPlayerInGame())
            return -1;
        return mLastGameRecord.iIdent;
    }

    char* ServerInterfaceGames::GetGameName()
    {
        return mLastGameRecord.strName;
    }

    void ServerInterfaceGames::GetGameParameters(ServerInterfaceGameParamsBase* lpOut)
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()", CGS_ARTIST_FILE, 1688 /* ARTIST 0x82887474 */);

        lpOut->SerialiseFromGame(&mLastGameRecord);
    }

    s32 ServerInterfaceGames::GetHostPlayerID() const
    {
        s32 liPlayerIndex = 0;
        for (; liPlayerIndex < mLastGameRecord.iCount; ++liPlayerIndex)
        {
            if (LobbyNameCmp(mLastGameRecord.strHost, mLastGameRecord.aOpponents[liPlayerIndex].strPers) == 0)
            {
                return mLastGameRecord.aOpponents[liPlayerIndex].iIdent;
            }
        }
        CGS_ASSERT_AT(liPlayerIndex >= 0 && liPlayerIndex < mLastGameRecord.iCount,
                      "Host not found!", CGS_ARTIST_SERVER_GAMES_FILE, 1490);
        return -1;
    }

    s32 ServerInterfaceGames::GetNumberOfFoundGames() const
    {
        CGS_ASSERT_AT(mpFoundGames != 0,
            "mpFoundGames", CGS_ARTIST_FILE, 1337 /* ARTIST 0x82878130 */);
        return DispListCount(mpFoundGames);
    }

    s32 ServerInterfaceGames::GetNumberPlayersInGame()
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()", CGS_ARTIST_FILE, 1726 /* ARTIST 0x8288759C */);

        return mLastGameRecord.iCount;
    }

    void ServerInterfaceGames::GetPlayerParametersByIndex(s32 liIndex,
                                                           ServerInterfacePlayerParamsBase* lpOut) const
    {
        CGS_ASSERT_AT(lpOut != 0,
            "lpPlayerParams",
            CGS_ARTIST_SERVER_GAMES_FILE, 1744 /* ARTIST 0x8288760C */);
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()",
            CGS_ARTIST_SERVER_GAMES_FILE, 1745 /* ARTIST 0x82887640 */);
        if (liIndex >= 0)
        {
            CGS_ASSERT_AT(IsLocalPlayerInGame(),
                "IsLocalPlayerInGame()",
                CGS_ARTIST_SERVER_GAMES_FILE, 1726 /* ARTIST 0x82887674 */);
        }
        CGS_ASSERT_AT(liIndex >= 0 && liIndex < mLastGameRecord.iCount,
            "Invalid player index",
            CGS_ARTIST_SERVER_GAMES_FILE, 1746 /* ARTIST 0x8288769C */);
        lpOut->SerialiseFromPlayer(&mLastGameRecord.aOpponents[liIndex]);
    }

    void ServerInterfaceGames::GetPlayerParametersByPlayerID(s32 liPlayerID,
                                                             ServerInterfacePlayerParamsBase* lpOut) const
    {
        CGS_ASSERT_AT(lpOut != 0,
            "lpPlayerParams",
            CGS_ARTIST_SERVER_GAMES_FILE, 1766 /* ARTIST 0x8288770C */);
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()",
            CGS_ARTIST_SERVER_GAMES_FILE, 1767 /* ARTIST 0x82887740 */);
        for (s32 i = 0; ; ++i)
        {
            CGS_ASSERT_AT(IsLocalPlayerInGame(),
                "IsLocalPlayerInGame()",
                CGS_ARTIST_SERVER_GAMES_FILE, 1726 /* ARTIST 0x82887774 */);
            if (i < mLastGameRecord.iCount)
            {
                if (mLastGameRecord.aOpponents[i].iIdent == liPlayerID)
                {
                    lpOut->SerialiseFromPlayer(&mLastGameRecord.aOpponents[i]);
                    return;
                }
                continue;
            }
            CGS_FAIL_AT(
                "This player is not in the game",
                CGS_ARTIST_SERVER_GAMES_FILE, 1778 /* ARTIST 0x828877DC */);
            return;
        }
    }

    void ServerInterfaceGames::GetPlayerParametersByPlayerName(const char* lpcName,
                                                               ServerInterfacePlayerParamsBase* lpOut) const
    {
        CGS_ASSERT_AT(lpOut != 0,
            "lpPlayerParams",
            CGS_ARTIST_SERVER_GAMES_FILE, 1796 /* ARTIST 0x8288782C */);
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()",
            CGS_ARTIST_SERVER_GAMES_FILE, 1797 /* ARTIST 0x82887860 */);
        for (s32 i = 0; ; ++i)
        {
            CGS_ASSERT_AT(IsLocalPlayerInGame(),
                "IsLocalPlayerInGame()",
                CGS_ARTIST_SERVER_GAMES_FILE, 1726 /* ARTIST 0x82887894 */);
            if (i < mLastGameRecord.iCount)
            {
                if (LobbyNameCmp(lpcName, mLastGameRecord.aOpponents[i].strPers) == 0)
                {
                    lpOut->SerialiseFromPlayer(&mLastGameRecord.aOpponents[i]);
                    return;
                }
                continue;
            }
            CGS_FAIL_AT(
                "This player is not in the game",
                CGS_ARTIST_SERVER_GAMES_FILE, 1808 /* ARTIST 0x82887904 */);
            return;
        }
    }

    inline void ServerInterfaceGames::GetLocalPlayerUserData(LobbyApiUserT* lpUser) const
    {
        LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), KI_SELECT_USERINFO, lpUser, sizeof(*lpUser));
    }

    bool ServerInterfaceGames::IsLocalPlayerInGame() const
    {
        LobbyApiUserT lLocalUser;
        GetLocalPlayerUserData(&lLocalUser);
        for (s32 i = 0; i < mLastGameRecord.iCount; ++i)
        {
            if (LobbyNameCmp(mLastGameRecord.aOpponents[i].strPers, lLocalUser.name) == 0)
                return true;
        }
        return false;
    }

    bool ServerInterfaceGames::IsLocalPlayerHost() const
    {
        LobbyApiUserT lLocalUser;
        GetLocalPlayerUserData(&lLocalUser);
        return IsLocalPlayerInGame() && lLocalUser.ident == GetHostPlayerID();
    }

    bool ServerInterfaceGames::IsPlayerInGame(const char* lpcName) const
    {
        for (s32 i = 0; i < mLastGameRecord.iCount; ++i)
        {
            if (LobbyNameCmp(mLastGameRecord.aOpponents[i].strPers, lpcName) == 0)
                return true;
        }
        return false;
    }

    bool ServerInterfaceGames::IsGameLocked()
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()", CGS_ARTIST_FILE, 1903 /* ARTIST 0x82887D7C */);

        return ((ConvertFlags(mLastGameRecord.uSysflags, E_FLAGS_GAMESHARED) >> 5) & 1) != 0;
    }

    bool ServerInterfaceGames::IsGameStarted()
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(),
            "IsLocalPlayerInGame()", CGS_ARTIST_FILE, 1881 /* ARTIST 0x82887D14 */);

        return ((ConvertFlags(mLastGameRecord.uSysflags, E_FLAGS_GAMESHARED) >> 11) & 1) != 0;
    }

    bool ServerInterfaceGames::IsGameServerGame() const
    {
        if (!IsLocalPlayerInGame())
            return false;
        // No local in DWARF: the accessor is tested directly (ARTIST cmpwi at 0x828883BC).
        if (mpServerInterface->GetGameManagerRef())
            return GameManagerStatus(mpServerInterface->GetGameManagerRef(), KI_GM_SELECT_ISSERVER, 0, 0) == 1;
        // No game-manager: a "game server" game iff the first player's persona name starts
        // with '@' (64) -- asm reads the SIGNED first byte of aOpponents[0].strPers.
        return static_cast<s8>(mLastGameRecord.aOpponents[0].strPers[0]) == 64;
    }

    // ===================================================================
    // Display list, events, leave / kick / start
    // ===================================================================

    void ServerInterfaceGames::AllocDisplayLists()
    {
        if (mpFoundGames == 0)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint
                    << "********++++++++++\nALLOCING FOUND GAMES\n********++++++++++\n";
            }
            mpFoundGames = LobbyApiListAlloc(mpServerInterface->GetLobbyAPIRef(), KI_LIST_FOUND_GAMES, NULL, NULL);
            CGS_ASSERT_AT(mpFoundGames != 0, "Failed to create found game list",
                          CGS_ARTIST_SERVER_GAMES_FILE, 467);
        }
    }

    void ServerInterfaceGames::OnlyFinishOnErrorCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg,
                                                         void* lpUserData)
    {
        // The create / join / quick-join requests finish on the game event instead; only
        // a failed request ends the action here.
        if (lpMsg->code != 0)
        {
            static_cast<ServerInterfaceGames*>(lpUserData)->EndAction(lpMsg->code);
        }
    }

    void ServerInterfaceGames::RespCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* /*lpMsg*/,
                                            void* /*lpUserData*/)
    {
    }

    void ServerInterfaceGames::OnEvent(EServerInterfaceEvent leEvent, void* /*lpData*/)
    {
        if (leEvent == static_cast<EServerInterfaceEvent>(0))   // lobby API created
        {
            AllocDisplayLists();
            if (mpSearchSortCallback != 0)
            {
                DispListSort(mpFoundGames, this, 0, &FoundGamesSort);
            }
            if (miEventCallback == -1)
            {
                miEventCallback = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(),
                                                      KI_CB_CHANNEL_EVENT,
                                                      &EventStatusCallback,
                                                      this);
            }
            if (miRespCallback == -1)
            {
                miRespCallback = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(),
                                                     KI_CB_CHANNEL_RESP,
                                                     &RespCallback,
                                                     this);
            }
            GameManagerSetCallback(mpServerInterface->GetGameManagerRef(),
                                   &GameManagerCallback, this);
        }
        else if (leEvent == static_cast<EServerInterfaceEvent>(1))   // lobby API destroying
        {
            if (miEventCallback != -1)
            {
                LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miEventCallback);
                miEventCallback = -1;
            }
            if (miRespCallback != -1)
            {
                LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miRespCallback);
                miRespCallback = -1;
            }
            FreeDisplayLists();
        }
        else if (leEvent == static_cast<EServerInterfaceEvent>(5))   // disconnected
        {
            meCurrentAction = E_ACTION_COUNT;
            XMemSet(&mLastGameRecord, 0, KI_PLAYER_RECORD_SIZE);
        }
    }

    bool ServerInterfaceGames::GetFoundGame(s32 liIndex, ServerInterfaceGameParamsBase* lpOut) const
    {
        if (liIndex >= 0 && liIndex < GetNumberOfFoundGames())
        {
            void* lpGame = DispListIndex(mpFoundGames, liIndex);
            if (lpGame == 0)
            {
                return false;
            }
            lpOut->SerialiseFromGame(lpGame);
            return true;
        }

        // ARTIST 0x82878204..0x828782EC (line 1360): the failed index and the found-game total.
        CGS_FAIL_STREAM_AT("Invalid game index specified: " << liIndex << " Total=" << GetNumberOfFoundGames() << "\n",
                           CGS_ARTIST_FILE, 1360);
        return false;
    }

    bool ServerInterfaceGames::IsLocalPlayerLeavingGame() const
    {
        return meCurrentAction == E_ACTION_LEAVE_GAME;
    }

    bool ServerInterfaceGames::IsPlayerInGame(s32 liPlayerID) const
    {
        for (s32 i = 0; i < mLastGameRecord.iCount; ++i)
        {
            if (mLastGameRecord.aOpponents[i].iIdent == liPlayerID)
                return true;
        }
        return false;
    }

    void ServerInterfaceGames::LeaveGame(bool lbTakeUserset, bool lbForceLeave)
    {
        // ARTIST 0x8289153C..0x82891564 logs through the network stream first.
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: LeaveGame \n";

        // DWARF CgsServerInterfaceGames.cpp:1393..:1396 declares the buffer, its size and the two parameter strings
        // as locals; ARTIST stores the buffer's first byte and selects both strings before the first TagFieldSetString
        // (0x8289158C..0x828915D8).
        char* lpcMessageBuffer;
        s32 liMessageBufferSize;
        const char* lpcUserSetParam;
        const char* lpcForceLeaveParam;

        lpcMessageBuffer = mpServerInterface->GetMessageBuffer();
        lpcMessageBuffer[0] = 0;
        liMessageBufferSize = KI_MESSAGE_BUFFER_SIZE;
        lpcUserSetParam = lbTakeUserset ? "1" : "0";
        lpcForceLeaveParam = lbForceLeave ? "1" : "0";
        TagFieldSetString(lpcMessageBuffer, liMessageBufferSize, "SET", lpcUserSetParam);
        TagFieldSetString(lpcMessageBuffer, liMessageBufferSize, "FORCE", lpcForceLeaveParam);
        StartGameManagerAction(E_ACTION_LEAVE_GAME, &LeaveGameCallback);
    }

    void ServerInterfaceGames::KickPlayer(const char* lpacUserName, EKickReason leKickReason, bool lbKickUserset)
    {
        // DWARF CgsServerInterfaceGames.cpp:1603 / :1604: the message buffer and its size are locals.
        char* lpcMessageBuffer;
        s32 liMessageBufferSize;

        // ARTIST 0x828872BC..0x82887358: the call is logged first (DWARF declares the reason as EKickReason, the
        // ban flag as bool; the name's null test is the usual <NULLSTRING> guard).
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: KickPlayer ";
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << (lpacUserName ? lpacUserName : "<NULLSTRING>");
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << " reason ";
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << static_cast<s32>(leKickReason) << "\n";

        lpcMessageBuffer = mpServerInterface->GetMessageBuffer();
        liMessageBufferSize = KI_MESSAGE_BUFFER_SIZE;
        if (IsLocalPlayerInGame() && IsLocalPlayerHost())
        {
            lpcMessageBuffer[0] = 0;
            TagFieldSetString(lpcMessageBuffer, liMessageBufferSize, "KICK", lpacUserName);
            TagFieldSetNumber(lpcMessageBuffer, liMessageBufferSize, "KICK_REASON", static_cast<s32>(leKickReason));
            TagFieldSetString(lpcMessageBuffer, liMessageBufferSize, "KICK_SET", lbKickUserset ? "1" : "0");
            StartAction(E_ACTION_KICK_PLAYER, &DefaultCallback);
        }
    }

    void ServerInterfaceGames::StartGame()
    {
        CGS_ASSERT_AT(IsLocalPlayerInGame(), "IsLocalPlayerInGame()", CGS_ARTIST_SERVER_GAMES_FILE,
                      1980 /* ARTIST 0x82887FFC */);
        CGS_ASSERT_AT(IsLocalPlayerHost(), "IsLocalPlayerHost()", CGS_ARTIST_SERVER_GAMES_FILE,
                      1981 /* ARTIST 0x8288802C */);

        mpServerInterface->GetMessageBuffer()[0] = 0;
        StartAction(E_ACTION_START_GAME, &DefaultCallback);
    }

    // ===================================================================
    // Free helpers (debug log + event raising). The X360 routes debug lines through a
    // global StrStream and raises component events through the interface's OnEvent slot.
    // ===================================================================

    void DirtySockDebugLog(const char* lpcText)
    {
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput << lpcText;
    }

    void RaiseServerInterfaceEvent(ServerInterfaceDirtySock* lpInterface, s32 liEvent, void* lpData)
    {
        lpInterface->OnEvent(static_cast<EServerInterfaceEvent>(liEvent), lpData);
    }
}

// FOLDED FROM CgsServerInterfaceGames_wN2_01.cpp
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint
#include "connapi.h"                                          // DirtySock::ConnApiCbInfoT

// CgsNetwork::ServerInterfaceGames::ConnApiCallback -- the games component's ConnApi status
// hook (registered in its server-interface slot): it only logs the change.

namespace CgsNetwork
{

void ServerInterfaceGames::ConnApiCallback(DirtySock::ConnApiCbInfoT* lpCbInfo,
                                           ServerInterfaceComponent* /*lpComponent*/)
{
    ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "CgsNetwork::ServerInterfaceGames::ConnApiCallback" << ": eType "
                               << lpCbInfo->eType << " eOldStatus " << lpCbInfo->eOldStatus
                               << " eNewStatus " << lpCbInfo->eNewStatus << "\n";
}

}
