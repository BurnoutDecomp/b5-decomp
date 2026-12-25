#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"  // ServerInterfaceDirtySock::GetLobbyLoginRef
#include "lobbylogin.h"   // DirtySDK LobbyLoginGetContext / LobbyLoginGetStatus
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterfaceErrors.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySockErrorHelpers.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "lobbyapi.h"       // LobbyApiStatus / LobbyApiInfo / LobbyApiRequestCB / LobbyApiSetCallback / ...
#include "lobbytagfield.h"  // TagFieldFind / TagFieldGetEpoch / TagFieldSetString / TagFieldSetNumber
#include "netconn.h"       // NetConnStatus
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceConnection.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::ServerInterfaceConnection::GetLoginStatus               @ 0x82876F18
//   CgsNetwork::ServerInterfaceConnection::~ServerInterfaceConnection   @ 0x827DE118
//
// GetLoginStatus polls the lobby-login module the connection owns through its
// server interface (mpServerInterface->GetLobbyLoginRef(), the +0x7C ref):
//   * no login ref           -> E_LOGIN_STATUS_NUM (14)
//   * LobbyLoginGetStatus != 0 (step still mid-flight) -> E_LOGIN_STATUS_BUSY (13)
//   * otherwise              -> the LobbyLoginGetContext() value cast to ELoginStatus
// The DirtySDK LobbyLoginContextE enum maps 1:1 onto ELoginStatus, so the context
// is returned verbatim.

namespace CgsNetwork
{

ServerInterfaceConnection::ELoginStatus ServerInterfaceConnection::GetLoginStatus()
{
    if (mpServerInterface->GetLobbyLoginRef() != 0)
    {
        // The DirtySock LobbyLoginRefT and the SDK ::LobbyLoginRefT are the same opaque
        // login-module handle; bridge across the namespace-forward-decl boundary.
        const s32 liContext = LobbyLoginGetContext(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));
        if (LobbyLoginGetStatus(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext) == 0)
            return static_cast<ELoginStatus>(liContext);

        return E_LOGIN_STATUS_BUSY;
    }

    return E_LOGIN_STATUS_NUM;
}

// ---------------------------------------------------------------------------
// The login state machine. ConnectToServer and LogInToServer open with their
// "DirtySock: ..." progress line on the network log channel
// (ServerInterfaceDirtySock::mNetStreamLogChannelOutput).
// ---------------------------------------------------------------------------

namespace
{
    // The per-action display names handed to StartActionCore.
    // Non-const pointers: ARTIST loads each name from .data (AgreeShareInfo 0x82876F00, table 0x82F334C4).
    const char* KAPC_CONNECTION_ACTION_NAMES[ServerInterfaceConnection::E_ACTION_COUNT] =
    {
        "Connect To Server",
        "Issue select",
        "Log in To Server",
        "Agreeing to TOS",
        "Agreeing to share info"
    };

    // Lobby-login alert -> EServerInterfaceError (ConvertError). A zero alert never
    // reaches the table.
    const DSErrorToServerInterfaceError KA_LOGIN_ALERT_ERROR_MAPPINGS[16] =
    {
        { 0,  E_SERVER_INTERFACE_CONNECTION_ERROR_GENERAL },
        { 1,  E_SERVER_INTERFACE_CONNECTION_ERROR_DATABASE_ERROR },
        { 2,  E_SERVER_INTERFACE_CONNECTION_ERROR_FILTER },
        { 3,  E_SERVER_INTERFACE_CONNECTION_ERROR_INVALID_MASTER },
        { 4,  E_SERVER_INTERFACE_CONNECTION_ERROR_MISSING_PARAMETERS },
        { 5,  E_SERVER_INTERFACE_CONNECTION_ERROR_ALREADY_LOGGED_IN },
        { 6,  E_SERVER_INTERFACE_CONNECTION_ERROR_LOCKED },
        { 10, E_SERVER_INTERFACE_CONNECTION_ERROR_RESERVED },
        { 11, E_SERVER_INTERFACE_CONNECTION_ERROR_CONNECTION_TIMEOUT },
        { 12, E_SERVER_INTERFACE_CONNECTION_ERROR_SERVER_DOWN },
        { 13, E_SERVER_INTERFACE_CONNECTION_ERROR_DISCONNECT },
        { 14, E_SERVER_INTERFACE_CONNECTION_ERROR_CHEAT_DEVICE },
        { 15, E_SERVER_INTERFACE_CONNECTION_ERROR_DASHBOARD },
        { 16, E_SERVER_INTERFACE_CONNECTION_ERROR_PERSONA_SET },
        { 17, E_SERVER_INTERFACE_CONNECTION_ERROR_INVALID_PASSWORD },
        { 18, E_SERVER_INTERFACE_CONNECTION_ERROR_INVALID_REGKEY },
    };

    // DWARF CgsServerInterfaceConnection.cpp:13, the login tag's name; ARTIST 0x820E8D60.
    const char KAC_ACCOUNT_NAME[5] = "GTAG";

    // The 'sele' action's DirtySock-error mapping (the only action finished through
    // EndAction): a single entry mapping 0 to no error.
    const DSErrorToServerInterfaceError KA_ISSUE_SELECT_DS_ERROR_MAPPINGS[1] =
    {
        { 0, E_SERVER_INTERFACE_ERROR_NONE }
    };

    // Per-action { mapping table, count } used by EndAction.
    const DSErrorToServerInterfaceErrorTable
        KA_CONNECTION_DS_ERROR_TABLE_LOOKUP[ServerInterfaceConnection::E_ACTION_COUNT] =
    {
        { 0, 0 },
        { KA_ISSUE_SELECT_DS_ERROR_MAPPINGS, 1 },
        { 0, 0 },
        { 0, 0 },
        { 0, 0 }
    };
}

// The lobby request kind per action: only the select goes through the lobby (ARTIST 0x820E8C68).
const int ServerInterfaceConnection::KAI_ACTION_CODE_MAPPING[ServerInterfaceConnection::E_ACTION_COUNT] =
{
    0, 'sele', 0, 0, 0
};

void ServerInterfaceConnection::Construct()
{
    ServerInterfaceComponent::Construct();
    mpServerInterface = 0;
    meCurrentAction   = E_ACTION_COUNT;
    miConnectCallback = -1;
    mbConnecting      = false;
    mbConnected       = false;
}

void ServerInterfaceConnection::Destruct()
{
    mpServerInterface = 0;
    meCurrentAction   = E_ACTION_COUNT;
    miConnectCallback = -1;
    mbConnecting      = false;
    mbConnected       = false;
}

bool ServerInterfaceConnection::Prepare(ServerInterfaceDirtySock* lpServerInterface)
{
    CGS_ASSERT_AT(miConnectCallback == -1,
        "miConnectCallback == -1",
            "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceConnection.cpp", 192 /* ARTIST 0x82886330 */);


    mpServerInterface = lpServerInterface;
    meCurrentAction   = E_ACTION_COUNT;
    mbConnecting      = false;
    miConnectCallback = LobbyApiSetCallback(lpServerInterface->GetLobbyAPIRef(), 3,
                                            &ServerInterfaceConnection::ConnStatusCallback, this);
    return true;
}

bool ServerInterfaceConnection::Release()
{
    if (miConnectCallback > -1)
    {
        LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miConnectCallback);
        miConnectCallback = -1;
    }
    mpServerInterface = 0;
    meCurrentAction   = E_ACTION_COUNT;
    mbConnecting      = false;
    return true;
}

// While connecting, poll the lobby-login module: a finished login brings the lobby
// online, dropping back offline reports a failed connect, and an alert ends the
// current action with the mapped error.
void ServerInterfaceConnection::Update()
{
    if (!mbConnecting)
    {
        return;
    }

    const s32 liContext = LobbyLoginGetContext(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));
    const s32 liStatus  = LobbyLoginGetStatus(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext);
    if (liStatus == LOBBYLOGIN_STATUS_IDLE)
    {
        if (liContext == LOBBYLOGIN_CONTEXT_DONE)
        {
            mpServerInterface->OnEvent(E_SERVER_INTERFACE_CONNECTION_EVENT_CONNECTED, 0);
            mbConnecting = false;
            mbConnected  = true;
        }
        else if (liContext == LOBBYLOGIN_CONTEXT_OFFLINE)
        {
            mpServerInterface->OnEvent(E_SERVER_INTERFACE_CONNECTION_EVENT_CONNECT_FAILED, 0);
            mbConnecting = false;
        }
    }
    else if (liStatus == LOBBYLOGIN_STATUS_ALERT)
    {
        const LobbyLoginAlertT* lpAlert = LobbyLoginAlert(
            reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext);
        const LobbyLoginAlertE leAlertEnum = LobbyLoginGetAlertEnum(
            reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), lpAlert);
        EndActionCore(ConvertError(leAlertEnum, meCurrentAction));
    }
}

void ServerInterfaceConnection::Suspend()
{
}

void ServerInterfaceConnection::Resume()
{
}

void ServerInterfaceConnection::OnEvent(EServerInterfaceEvent leEvent, void* /*lpData*/)
{
    // A switch, as ARTIST compiles it (0x828864CC: unsigned compare against 1, then 5; the three arms).
    switch (leEvent)
    {
        case E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_CREATED:
        {
            if (miConnectCallback == -1)
            {
                miConnectCallback = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(), 3,
                                                        &ServerInterfaceConnection::ConnStatusCallback, this);
            }
            break;
        }
        case E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_DESTROYING:
        {
            if (miConnectCallback > -1)
            {
                LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miConnectCallback);
                miConnectCallback = -1;
            }
            break;
        }
        case E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED:
        {
            meCurrentAction = E_ACTION_COUNT;
            mbConnecting    = false;
            break;
        }
        default:
            break;
    }
}

bool ServerInterfaceConnection::IsLoggedIn() const
{
    // One && expression (ARTIST 0x82877008..0x82877014 builds a single bool).
    return LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), 0x6C6F676E /* 'logn' */, 0, 0) == 1
        && LobbyApiStatus(mpServerInterface->GetLobbyAPIRef(), 0x73746174 /* 'stat' */, 0, 0)
               != 0x6F66666C /* 'offl' */;
}

bool ServerInterfaceConnection::IsFirstLogin() const
{
    const char* lpcRecord =
        static_cast<const char*>(LobbyApiInfo(mpServerInterface->GetLobbyAPIRef(), 0x70657264 /* 'perd' */));
    return TagFieldGetEpoch(TagFieldFind(lpcRecord, "LAST"), 1) == 1;
}

bool ServerInterfaceConnection::IsConnectedToNetworkService() const
{
    return NetConnStatus(0x6F6E6C6E /* 'onln' */, 0, 0, 0) == 1;
}

void ServerInterfaceConnection::DisconnectFromServer()
{
    LobbyApiDisconnect(mpServerInterface->GetLobbyAPIRef(), 0);
}

void ServerInterfaceConnection::ConnectToServer(const char* lpcServerIP, s32 liServerPort, s32 liTimeoutMs)
{
    // ARTIST 0x828910D4..0x82891170: "DirtySock: ConnectToServer <ip> <port>\n" before the action starts
    // (strings 0x820EF90C / 0x82004094; a null address streams as <NULLSTRING>).
    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: ConnectToServer " << lpcServerIP
        << " " << liServerPort << "\n";

    meCurrentAction = E_ACTION_CONNECTTOSERVER;
    StartActionCore(KAPC_CONNECTION_ACTION_NAMES[E_ACTION_CONNECTTOSERVER]);
    mbConnecting = true;

    CGS_ASSERT_AT(mpServerInterface->GetLobbyLoginRef() != 0, "mpServerInterface->GetLobbyLoginRef() != NULL", CGS_ARTIST_FILE, 486);
    LobbyLoginReset(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));
    LobbyLoginSetContextCB(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()),
                           LOBBYLOGIN_CONTEXT_CONNECT, 0, 0);
    const s32 liContext =
        LobbyLoginGetContext(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));

    mpServerInterface->GetMessageBuffer()[0] = 0;
    TagFieldSetString(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "NAME", lpcServerIP);
    TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "PORT", liServerPort);
    TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "TIME", liTimeoutMs);
    LobbyLoginSubmitCB(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext,
                       mpServerInterface->GetMessageBuffer(),
                       &ServerInterfaceConnection::ServerConnectCallback, this);
}

void ServerInterfaceConnection::LogInToServer(const char* lpcUserName, const char* lpcPassword, void* /*lpUnused*/)
{
    // ARTIST 0x82886658..0x828866D0: the progress line goes out before the asserts
    // (string 0x820EE020; a null name streams as <NULLSTRING>).
    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "DirtySock: LogInToServer " << lpcUserName << "\n";

    CGS_ASSERT_AT(mpServerInterface->GetLobbyLoginRef() != 0, "mpServerInterface->GetLobbyLoginRef() != NULL", CGS_ARTIST_FILE, 563);
    CGS_ASSERT_AT(lpcUserName, "lpcUsername", CGS_ARTIST_FILE, 564);

    mbConnecting = true;
    const s32 liContext =
        LobbyLoginGetContext(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));

    mpServerInterface->GetMessageBuffer()[0] = 0;
    TagFieldSetString(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, KAC_ACCOUNT_NAME, lpcUserName);
    if (lpcPassword != 0 && lpcPassword[0] != 0)
    {
        TagFieldSetString(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "PASS", lpcPassword);
    }
    LobbyLoginSubmitCB(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext,
                       mpServerInterface->GetMessageBuffer(),
                       &ServerInterfaceConnection::ServerLoginCallback, this);

    meCurrentAction = E_ACTION_LOGINTOSERVER;
    StartActionCore(KAPC_CONNECTION_ACTION_NAMES[E_ACTION_LOGINTOSERVER]);
}

void ServerInterfaceConnection::AgreeTOS(bool lbAgree)
{
    // The answer is converted before the context call (ARTIST 0x82876C68..0x82876C78), as
    // AgreeShareInfo builds its flag string first.
    const s32 liAgree = lbAgree ? 1 : 0;
    const s32 liContext =
        LobbyLoginGetContext(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));

    mpServerInterface->GetMessageBuffer()[0] = 0;
    TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "TOS", liAgree);
    LobbyLoginSubmitCB(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext,
                       mpServerInterface->GetMessageBuffer(),
                       &ServerInterfaceConnection::ServerLoginCallback, this);

    meCurrentAction = E_ACTION_AGREETOS;
    StartActionCore(KAPC_CONNECTION_ACTION_NAMES[E_ACTION_AGREETOS]);
}

void ServerInterfaceConnection::AgreeShareInfo(bool lbAgreeShare1, bool lbAgreeShare2)
{
    // The two share answers as a two-letter Y/N flag string.
    char lacSpam[3];
    lacSpam[0] = lbAgreeShare1 ? 'Y' : 'N';
    lacSpam[1] = lbAgreeShare2 ? 'Y' : 'N';
    lacSpam[2] = 0;

    const s32 liContext =
        LobbyLoginGetContext(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()));

    mpServerInterface->GetMessageBuffer()[0] = 0;
    TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "SHARE", 1);
    TagFieldSetString(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_SIZE, "SPAM", lacSpam);
    LobbyLoginSubmitCB(reinterpret_cast<LobbyLoginRefT*>(mpServerInterface->GetLobbyLoginRef()), liContext,
                       mpServerInterface->GetMessageBuffer(),
                       &ServerInterfaceConnection::ServerLoginCallback, this);

    meCurrentAction = E_ACTION_AGREESHAREINFO;
    StartActionCore(KAPC_CONNECTION_ACTION_NAMES[E_ACTION_AGREESHAREINFO]);
}

void ServerInterfaceConnection::EndAction(s32 liError)
{
    ServerInterfaceComponent::EndActionCore(ConvertError(liError, meCurrentAction));
    meCurrentAction = E_ACTION_COUNT;
}

// The DirtySock-error overload (DWARF cpp:413), inlined into EndAction: both table words are read
// before the table assert (ARTIST 0x82876B68 / 0x82876B6C), whose message names the local.
EServerInterfaceError ServerInterfaceConnection::ConvertError(s32 liError, EAction leAction)
{
    const DSErrorToServerInterfaceError* lpMappingTable = KA_CONNECTION_DS_ERROR_TABLE_LOOKUP[leAction].mpMappingTable;
    const s32 liNumMappings = KA_CONNECTION_DS_ERROR_TABLE_LOOKUP[leAction].miNumMappings;
    CGS_ASSERT_AT(lpMappingTable,
        "lpMappingTable",
        "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceConnection.cpp", 421 /* ARTIST 0x82876B80 */);
    return ServerInterfaceComponent::ConvertError(liError, lpMappingTable, liNumMappings);
}

// Out of line in ARTIST (0x82876AE8, an unnamed export hole). The unhandled result is set first
// (ARTIST `li r3,1` at entry, kept on the not-found path).
EServerInterfaceError ServerInterfaceConnection::ConvertError(LobbyLoginAlertE liLoginAlert, EAction /*leAction*/)
{
    EServerInterfaceError leError = E_SERVER_INTERFACE_ERROR_UNHANDLED;
    if (liLoginAlert == 0)
    {
        leError = E_SERVER_INTERFACE_ERROR_NONE;
    }
    else
    {
        for (s32 liIndex = 0; liIndex < 16; ++liIndex)
        {
            if (KA_LOGIN_ALERT_ERROR_MAPPINGS[liIndex].miDSCode == liLoginAlert)
            {
                leError = KA_LOGIN_ALERT_ERROR_MAPPINGS[liIndex].meError;
                break;
            }
        }
    }
    return leError;
}

void ServerInterfaceConnection::ServerConnectCallback(LobbyLoginRefT* /*lpLoginRef*/, LobbyLoginContextE leContext,
                                                      LobbyLoginStatusE leStatus, void* lpUserData)
{
    ServerInterfaceConnection* lpConnection = static_cast<ServerInterfaceConnection*>(lpUserData);

    if (leStatus == LOBBYLOGIN_STATUS_GOTO)
    {
        // Connected: issue the standard lobby select.
        lpConnection->meCurrentAction = E_ACTION_ISSUESELECT;
        LobbyApiRequestCB(lpConnection->mpServerInterface->GetLobbyAPIRef(), 0x73656C65 /* 'sele' */,
                          lpConnection->mpServerInterface->GetStandardSelectOptions(),
                          &ServerInterfaceConnection::DefaultCallback, lpConnection);
        return;
    }

    if (lpConnection->meStatus == 0)
    {
        const LobbyLoginAlertT* lpAlert =
            LobbyLoginAlert(reinterpret_cast<LobbyLoginRefT*>(lpConnection->mpServerInterface->GetLobbyLoginRef()),
                            leContext);
        const LobbyLoginAlertE leAlertEnum =
            LobbyLoginGetAlertEnum(reinterpret_cast<LobbyLoginRefT*>(lpConnection->mpServerInterface->GetLobbyLoginRef()), lpAlert);
        lpConnection->EndActionCore(lpConnection->ConvertError(leAlertEnum, lpConnection->meCurrentAction));
    }
    lpConnection->meCurrentAction = E_ACTION_COUNT;
}

void ServerInterfaceConnection::ServerLoginCallback(LobbyLoginRefT* lpLoginRef, LobbyLoginContextE leContext,
                                                    LobbyLoginStatusE leStatus, void* lpUserData)
{
    ServerInterfaceConnection* lpConnection = static_cast<ServerInterfaceConnection*>(lpUserData);

    // A switch: ARTIST 0x82876BDC tests ALERT then GOTO and lays the GOTO arm out first.
    switch (leStatus)
    {
    case LOBBYLOGIN_STATUS_GOTO:
        LobbyLoginGetContext(lpLoginRef);
        lpConnection->EndActionCore(0);
        break;
    case LOBBYLOGIN_STATUS_ALERT:
    {
        const LobbyLoginAlertT* lpAlert =
            LobbyLoginAlert(reinterpret_cast<LobbyLoginRefT*>(lpConnection->mpServerInterface->GetLobbyLoginRef()),
                            leContext);
        const LobbyLoginAlertE leAlertEnum =
            LobbyLoginGetAlertEnum(reinterpret_cast<LobbyLoginRefT*>(lpConnection->mpServerInterface->GetLobbyLoginRef()), lpAlert);
        lpConnection->EndActionCore(lpConnection->ConvertError(leAlertEnum, lpConnection->meCurrentAction));
        break;
    }
    default:
        break;
    }
}

void ServerInterfaceConnection::ConnStatusCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg,
                                                   void* lpUserData)
{
    ServerInterfaceConnection* lpConnection = static_cast<ServerInterfaceConnection*>(lpUserData);
    if (lpMsg->kind == 0x64697363 /* 'disc' */)
    {
        lpConnection->mpServerInterface->OnEvent(E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED,
                                                 const_cast<char*>(lpMsg->pData));
        lpConnection->mbConnected = false;
    }
}

void ServerInterfaceConnection::DefaultCallback(LobbyApiRefT* /*lpLobbyApi*/, LobbyApiMsgT* lpMsg,
                                                void* lpUserData)
{
    static_cast<ServerInterfaceConnection*>(lpUserData)->EndAction(lpMsg->code);
}

}
