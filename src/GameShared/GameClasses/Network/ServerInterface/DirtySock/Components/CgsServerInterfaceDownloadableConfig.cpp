#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceDownloadableConfig.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include <string.h>                                           // strlen / strcmp (ParseConfigFile)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"
#include "lobbyapi.h"                                 // LobbyApiRequestCB / LobbyApiMsgT / LobbyApiCallbackT
#include "lobbytagfield.h"                            // TagFieldFind / Get* / SetNumber
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceDownloadableConfig.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::ServerInterfaceDownloadableConfig::Construct                    @ 0x8287ACC0
//   CgsNetwork::ServerInterfaceDownloadableConfig::Destruct                     @ 0x8287ACF0
//   CgsNetwork::ServerInterfaceDownloadableConfig::Prepare                      @ 0x8287AD08
//   CgsNetwork::ServerInterfaceDownloadableConfig::Release                      @ 0x8287AD30
//   CgsNetwork::ServerInterfaceDownloadableConfig::Suspend                      @ 0x8287AD50
//   CgsNetwork::ServerInterfaceDownloadableConfig::OnEvent                      @ 0x8287AD68
//   CgsNetwork::ServerInterfaceDownloadableConfig::StartAction                  @ 0x8287AD88
//   CgsNetwork::ServerInterfaceDownloadableConfig::EndAction                    @ 0x8287AE18
//   CgsNetwork::ServerInterfaceDownloadableConfig::ParseConfigFile              @ 0x8287AE78
//   CgsNetwork::ServerInterfaceDownloadableConfig::GetGameNewsCallback          @ 0x82888CB0
//   CgsNetwork::ServerInterfaceDownloadableConfig::GetConfigurationDataFromNews @ 0x828916C8
//
// The component drives a single action -- "download configuration from game news" --
// over the DirtySock lobby. GetConfigurationDataFromNews stashes the caller's parse
// table + requested news index, writes the index into the shared message buffer as the
// "NAME" tagfield, then StartAction fires a LobbyApiRequestCB. When the response lands,
// GetGameNewsCallback checks the result fourcc ('new0' + index on success), parses the
// returned config record into the registered memory addresses (ParseConfigFile), and
// EndAction records the outcome.
//
// The request fourcc table and the DirtySock error-code mapping are the console .rdata
// tables.

namespace CgsNetwork
{
    namespace
    {
        // The four-character codes are multi-character literals, constants the compiler folds:
        // ARTIST uses immediates (GetGameNewsCallback 0x82888CD0 addis 0x6E65 / addi 0x7730,
        // 0x82888CF0 lis 0x6E66 / ori 0x6E64) and a static .rdata error map, not values
        // computed at start-up.

        // The "game news" lobby request fourcc StartAction sends (with the index as the
        // "NAME" field). GetGameNewsCallback accepts a response whose code ==
        // miRequestedNewsIndex + 'new0' (the asm adds 0x6E657730).
        const int KI_REQUEST_GAME_NEWS = 'news';   // 0x6E657773

        // Result codes the callback / parser produce explicitly (X360 immediates).
        const int KI_RESULT_NEWS_BASE  = 'new0';   // 0x6E657730 ('new0'+idx)
        const int KI_RESULT_NOT_FOUND  = 'nfnd';   // 0x6E666E64 ('nfnd')

        // The "NAME" tagfield carries the requested news index in the outgoing request.
        const int KI_NAME_FIELD_RECLEN = 2048;   // == KI_MESSAGE_BUFFER_SIZE

        // OnEvent resets on E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED (5).

    }

    // The lobby request kind sent for each action (StartAction: dword_820E936C[action]).
    const int ServerInterfaceDownloadableConfig::KAI_ACTION_CODE_MAPPING[E_ACTION_COUNT] =
    {
        KI_REQUEST_GAME_NEWS,
    };

    namespace
    {
        // DirtySock-error -> EServerInterfaceError map for the game-news download
        // (2 entries, as the console rodata holds them): no error maps to none, and
        // 'nfnd' maps to the server-info item-not-found error (93), not to a
        // downloadable-config error.
        const DSErrorToServerInterfaceError KA_CONFIGDOWNLOAD_NEWS_SERVER_INTERFACE_ERROR_MAPPING[2] =
        {
            { 0,                          E_SERVER_INTERFACE_ERROR_NONE },
            { 'nfnd',                     E_SERVER_INTERFACE_SERVER_INFO_ERROR_ITEM_NOT_FOUND },
        };
    }

    // ---- Static lookup tables (indexed by EAction) --------------------------------


    // The human-readable action name (StartActionCore: off_82F33598[action]).
    const char* ServerInterfaceDownloadableConfig::KAPC_ACTION_NAMES[E_ACTION_COUNT] =
    {
        "Download Configuration From Game News",
    };

    // Per-action { error mapping table, count } (EndAction/GetGameNewsCallback:
    // off_820E9380[action] / dword_820E9384[action]).
    const DSErrorToServerInterfaceErrorTable
    ServerInterfaceDownloadableConfig::KA_DS_ERROR_TABLE_LOOKUP[E_ACTION_COUNT] =
    {
        { KA_CONFIGDOWNLOAD_NEWS_SERVER_INTERFACE_ERROR_MAPPING, 2 },
    };

    // ===========================================================================
    // Lifecycle
    // ===========================================================================

    // @ 0x8287ACC0 -- initialise the base component error slots and our own state.
    void ServerInterfaceDownloadableConfig::Construct()
    {
        meStatus             = 2;                          // +0x08 (E_STATUS_IDLE)
        mpcCurrentAction     = "";        // +0x04 (base error-data slot)
        miLastError          = 0;                          // +0x0C
        mpaDataIDToMemAddrs  = 0;                           // +0x14
        miMemAddrTableSize   = 0;                           // +0x1C
        meCurrentAction      = E_ACTION_COUNT;             // +0x18 (== 1)
    }

    // @ 0x8287ACF0 -- reset the in-flight action.
    void ServerInterfaceDownloadableConfig::Destruct()
    {
        mpaDataIDToMemAddrs = 0;                            // +0x14
        miMemAddrTableSize  = 0;                            // +0x1C
        meCurrentAction     = E_ACTION_COUNT;              // +0x18
    }

    // @ 0x8287AD08 -- bind the server interface and clear the action state.
    bool ServerInterfaceDownloadableConfig::Prepare(ServerInterfaceDirtySock* lpServerInterface)
    {
        mpServerInterface   = lpServerInterface;           // +0x10
        mpaDataIDToMemAddrs = 0;                            // +0x14
        meCurrentAction     = E_ACTION_COUNT;              // +0x18
        miMemAddrTableSize  = 0;                            // +0x1C
        return true;
    }

    // @ 0x8287AD30 -- clear the action state.
    bool ServerInterfaceDownloadableConfig::Release()
    {
        mpaDataIDToMemAddrs = 0;                            // +0x14
        meCurrentAction     = E_ACTION_COUNT;              // +0x18
        miMemAddrTableSize  = 0;                            // +0x1C
        return true;
    }

    // @ 0x8287AD50 -- pause: drop any in-flight action.
    void ServerInterfaceDownloadableConfig::Suspend()
    {
        mpaDataIDToMemAddrs = 0;                            // +0x14
        meCurrentAction     = E_ACTION_COUNT;              // +0x18
        miMemAddrTableSize  = 0;                            // +0x1C
    }

    // Empty: the owning server interface's resume fan-out reaches the shared empty body for
    // this component.
    void ServerInterfaceDownloadableConfig::Resume()
    {
    }

    // @ 0x8287AD68 -- on the reset event (id 5) drop the in-flight action.
    void ServerInterfaceDownloadableConfig::OnEvent(EServerInterfaceEvent leEvent, void* /*lpData*/)
    {
        if (leEvent == E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED)
        {
            mpaDataIDToMemAddrs = 0;                        // +0x14
            meCurrentAction     = E_ACTION_COUNT;          // +0x18
            miMemAddrTableSize  = 0;                        // +0x1C
        }
    }

    // ===========================================================================
    // Action plumbing
    // ===========================================================================

    // @ 0x8287AD88 -- record the action, tell the base it has started, then fire the
    // lobby request with the assembled message buffer + completion callback.
    void ServerInterfaceDownloadableConfig::StartAction(EAction leAction, LobbyApiCallbackT* lpCallback)
    {
        meCurrentAction = leAction;                        // +0x18
        ServerInterfaceComponent::StartActionCore(KAPC_ACTION_NAMES[leAction]);   // direct call

        // One GetMessageBuffer (its h:719 assert once), evaluated first as the third argument.
        LobbyApiRequestCB(mpServerInterface->GetLobbyAPIRef(),
                          KAI_ACTION_CODE_MAPPING[meCurrentAction],
                          mpServerInterface->GetMessageBuffer(),
                          lpCallback,
                          this);
    }

    // @ 0x8287AE18 -- convert the DirtySock error for the current action, hand it to the
    // base to record, then return to idle.
    void ServerInterfaceDownloadableConfig::EndAction(int32_t liErrorCode)
    {
        ServerInterfaceComponent::EndActionCore(ConvertError(liErrorCode, meCurrentAction));   // direct call
        meCurrentAction = E_ACTION_COUNT;                  // +0x18 (== 1)
    }

    // The derived ConvertError wrapper (declared in the header; the X360 build inlines it
    // into EndAction / GetGameNewsCallback). Looks up this action's mapping table and
    // forwards to the base. Behaviour matches the inlined call sites.
    EServerInterfaceError ServerInterfaceDownloadableConfig::ConvertError(int32_t liErrorCode,
                                                                          EAction leAction)
    {
        return ServerInterfaceComponent::ConvertError(liErrorCode,
                                                       KA_DS_ERROR_TABLE_LOOKUP[leAction].mpMappingTable,
                                                       KA_DS_ERROR_TABLE_LOOKUP[leAction].miNumMappings);
    }

    // ===========================================================================
    // Public API
    // ===========================================================================

    // @ 0x828916C8 -- begin a game-news config download for liRequestIndex, registering
    // lpaDataIDToMemAddrs[liSize] as the destination for the parsed fields.
    void ServerInterfaceDownloadableConfig::GetConfigurationDataFromNews(
        int32_t liRequestIndex,
        DataIDToMemoryAddr* lpaDataIDToMemAddrs,
        int32_t liSize)
    {
        CGS_ASSERT_AT(lpaDataIDToMemAddrs != 0, "lpaDataIDToMemAddrs", CGS_ARTIST_FILE, 243 /* ARTIST 0x828916FC */);
        CGS_ASSERT_AT(mpaDataIDToMemAddrs == 0, "mpaDataIDToMemAddrs == NULL", CGS_ARTIST_FILE, 244 /* ARTIST 0x82891724 */);
        CGS_ASSERT_AT(mpServerInterface != 0, "mpServerInterface", CGS_ARTIST_FILE, 245 /* ARTIST 0x8289174C */);

        miMemAddrTableSize   = liSize;                     // +0x1C  (a4)
        miRequestedNewsIndex = liRequestIndex;             // +0x20  (a2)
        mpaDataIDToMemAddrs  = lpaDataIDToMemAddrs;         // +0x14  (a3)

        // Start the request from a freshly-emptied shared message buffer, then write the
        // requested index into it as the "NAME" field. ARTIST fetches the buffer twice, each
        // through the asserting GetMessageBuffer (h:719): first the one the tag is written to
        // (0x828917A8), then the one it clears (0x828917D0).
        char* lpacMessageBuffer = mpServerInterface->GetMessageBuffer();
        mpServerInterface->GetMessageBuffer()[0] = 0;
        TagFieldSetNumber(lpacMessageBuffer, KI_NAME_FIELD_RECLEN, "NAME", liRequestIndex);

        StartAction(E_ACTION_DOWNLOADING_GAME_NEWS, GetGameNewsCallback);
    }

    // No standalone X360 body in the milestone func set; reconstructed from the LegacySrc
    // declaration. Parses the already-downloaded "conf" config record directly (no lobby
    // round-trip) into the registered memory addresses. NOT asm-verified.
    void ServerInterfaceDownloadableConfig::GetConfigurationDataFromConf(
        DataIDToMemoryAddr* lpaDataIDToMemAddrs,
        int32_t liSize)
    {
        // ARTIST holds no copy of this member (DWARF declares it, CgsServerInterfaceDownloadableConfig.h; its only
        // asserts are GetConfigurationDataFromNews's, 0x82891708 / 0x82891758, lines 243 / 245), so no assert here:
        // the two plain asserts this body carried had no ARTIST site and linked the local path.

        mpaDataIDToMemAddrs = lpaDataIDToMemAddrs;
        miMemAddrTableSize  = liSize;

        const char* lpacConf = static_cast<const char*>(
            LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), 'conf'));
        ParseConfigFile(lpacConf);
    }

    // ===========================================================================
    // Completion / parsing
    // ===========================================================================

    // @ 0x82888CB0 -- the LobbyApiRequestCB completion for the game-news download.
    void ServerInterfaceDownloadableConfig::GetGameNewsCallback(LobbyApiRefT* /*lpApiRef*/,
                                                                LobbyApiMsgT* lpMsg,
                                                                void* lpData)
    {
        ServerInterfaceDownloadableConfig* lpThis =
            static_cast<ServerInterfaceDownloadableConfig*>(lpData);

        if (lpMsg->code == lpThis->miRequestedNewsIndex + KI_RESULT_NEWS_BASE)
        {
            // Success: the response carries the config record. An empty record means the
            // config file was not present on the server (ARTIST tests the empty case first).
            if (lpMsg->pData[0] == 0)
            {
                lpThis->EndAction(KI_RESULT_NOT_FOUND);
            }
            else
            {
                lpThis->ParseConfigFile(lpMsg->pData);
                lpThis->EndAction(0);
            }
        }
        else
        {
            // The lobby reported an error fourcc instead of our news response.
            lpThis->EndAction(lpMsg->code);
        }
    }

    // @ 0x8287AE78 -- walk the registered field table, pulling each named field out of the
    // downloaded record and writing it into its destination memory address. Locals are DWARF's
    // (CgsServerInterfaceDownloadableConfig.cpp:395..:401); the string length and the "TRUE" test are
    // the compiler's inline strlen / strcmp expansions (ARTIST 0x8287AF28.. and 0x8287AFE0..).
    void ServerInterfaceDownloadableConfig::ParseConfigFile(const char* lpacConfigData)
    {
        int32_t     liIndex;
        int32_t*    lpnValue;
        char*       lpcValue;
        f32*  lpfValue;
        bool*       lpbValue;
        char        lacBoolValue[6] = "";   // PS3 :400 copies the first byte from the empty literal
        const char* lpacStringValue;

        CGS_ASSERT_AT(lpacConfigData != 0,
            "NULL != lpacConfigData",
            CGS_ARTIST_FILE, 416 /* ARTIST 0x8287AED4 */);
        CGS_ASSERT_AT(mpaDataIDToMemAddrs != 0,
            "mpaDataIDToMemAddrs != NULL",
            CGS_ARTIST_FILE, 417 /* ARTIST 0x8287AEFC */);

        for (liIndex = 0; liIndex < miMemAddrTableSize; ++liIndex)
        {
            // Skip fields that are absent from the record.
            if (TagFieldFind(lpacConfigData, mpaDataIDToMemAddrs[liIndex].mpacName))
            {
                switch (mpaDataIDToMemAddrs[liIndex].meDataType)
                {
                    case E_TYPE_INTEGER:
                    {
                        // The table stores byte offsets into this object (DataIDToMemoryAddr::miOffset): the cast only types the field address ARTIST forms as this + offset (0x8287AF68).
                        lpnValue = reinterpret_cast<int32_t*>(reinterpret_cast<char*>(this) + mpaDataIDToMemAddrs[liIndex].miOffset);
                        *lpnValue = TagFieldGetNumber(
                            TagFieldFind(lpacConfigData, mpaDataIDToMemAddrs[liIndex].mpacName), 0);
                        break;
                    }

                    case E_TYPE_STRING:
                    {
                        // The table stores byte offsets into this object (DataIDToMemoryAddr::miOffset): the cast only types the field address ARTIST forms as this + offset (0x8287AF68).
                        lpcValue = reinterpret_cast<char*>(this) + mpaDataIDToMemAddrs[liIndex].miOffset;
                        lpacStringValue = TagFieldFind(lpacConfigData, mpaDataIDToMemAddrs[liIndex].mpacName);
                        TagFieldGetString(lpacStringValue, lpcValue, strlen(lpacStringValue), "");
                        break;
                    }

                    case E_TYPE_FLOAT:
                    {
                        // The table stores byte offsets into this object (DataIDToMemoryAddr::miOffset): the cast only types the field address ARTIST forms as this + offset (0x8287AF68).
                        lpfValue = reinterpret_cast<f32*>(reinterpret_cast<char*>(this) + mpaDataIDToMemAddrs[liIndex].miOffset);
                        *lpfValue = TagFieldGetFloat(
                            TagFieldFind(lpacConfigData, mpaDataIDToMemAddrs[liIndex].mpacName), 0.0f);
                        break;
                    }

                    case E_TYPE_BOOL:
                    {
                        TagFieldGetString(TagFieldFind(lpacConfigData, mpaDataIDToMemAddrs[liIndex].mpacName),
                                          lacBoolValue, 6, "");
                        // The table stores byte offsets into this object (DataIDToMemoryAddr::miOffset): the cast only types the field address ARTIST forms as this + offset (0x8287AF68).
                        lpbValue = reinterpret_cast<bool*>(reinterpret_cast<char*>(this) + mpaDataIDToMemAddrs[liIndex].miOffset);
                        *lpbValue = (strcmp(lacBoolValue, "TRUE") == 0);
                        break;
                    }

                    default:
                    {
                        CGS_FAIL_AT(
                            "Invalid Data Type",
                            CGS_ARTIST_FILE, 478 /* ARTIST 0x8287B0A4 */);
                        break;
                    }
                }
            }
        }
    }
}
