#ifndef CGS_SERVER_INTERFACE_CONNECTION_H
#define CGS_SERVER_INTERFACE_CONNECTION_H

#include "types.hpp"

#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceComponent.h"
#include "lobbylogin.h"   // LobbyLoginRefT, LobbyLoginContextE, LobbyLoginStatusE (callback shapes)

struct LobbyApiRefT;
struct LobbyApiMsgT;

// ===========================================================================
// CgsNetwork::ServerInterfaceConnection
//   Home: GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/
//         CgsServerInterfaceConnection.{h,cpp}
//
// The DirtySock "connection" server-interface component: it drives the lobby
// connect/login state machine and reports the current login step to the front
// end. Derives from CgsNetwork::ServerInterfaceComponent (DWARF
// CgsServerInterfaceConnection.h:64
// `ServerInterfaceConnection : public CgsNetwork::ServerInterfaceComponent`).
//
// Layout (CgsServerInterfaceConnection.h DWARF), after the 4-word Component base:
//     +0x10  mpServerInterface   (ServerInterfaceDirtySock*)
//     +0x14  meCurrentAction     (EAction)
//     +0x18  miConnectCallback   (s32)
//     +0x1C  mbConnecting        (bool)
//     +0x1D  mbConnected         (bool)
//
// This TU owns:
//   * GetLoginStatus (ledger "GetLogi") @ 0x82876F18  -- poll the lobby-login
//     module via mpServerInterface->GetLobbyLoginRef(); returns an ELoginStatus.
//   * the X360 vector-deleting destructor @ 0x827DE118 (stores the component
//     vtable off_820CDBF8 at this+0 and conditionally frees).
// The behavioural methods (Construct / Prepare / Update / ConnectToServer / ...)
// are declared for layout fidelity but bodied in their own TUs.
// ===========================================================================

namespace CgsNetwork
{
    struct ServerInterfaceDirtySock;  // forward; pointer member only

    class ServerInterfaceConnection : public ServerInterfaceComponent
    {
    public:
        // CgsServerInterfaceConnection.h:68 -- the front-end login step. Mirrors the
        // DirtySDK LobbyLoginContextE 1:1; GetLoginStatus returns one of these.
        enum ELoginStatus
        {
            E_LOGIN_STATUS_INVALID              = -1,
            E_LOGIN_STATUS_OFFLINE              = 0,
            E_LOGIN_STATUS_CONNECT              = 1,
            E_LOGIN_STATUS_CREATE               = 2,
            E_LOGIN_STATUS_LOGIN                = 3,
            E_LOGIN_STATUS_DUPLICATE_ACCOUNT    = 4,
            E_LOGIN_STATUS_AGREE_TOS            = 5,
            E_LOGIN_STATUS_AGREE_SHARE_INFO     = 6,
            E_LOGIN_STATUS_ENTER_PARENTAL_EMAIL = 7,
            E_LOGIN_STATUS_INAVLID_REGISTRY_KEY = 8,
            E_LOGIN_STATUS_SELECT_PERSONA       = 9,
            E_LOGIN_STATUS_DEACTIVATED          = 10,
            E_LOGIN_STATUS_NUCLEUS_WELCOME      = 11,
            E_LOGIN_STATUS_LOGIN_DONE           = 12,
            E_LOGIN_STATUS_BUSY                 = 13,
            E_LOGIN_STATUS_NUM                  = 14,
        };

        // CgsServerInterfaceConnection.h:90 -- the active server-interface action.
        enum EAction
        {
            E_ACTION_CONNECTTOSERVER = 0,
            E_ACTION_ISSUESELECT     = 1,
            E_ACTION_LOGINTOSERVER   = 2,
            E_ACTION_AGREETOS        = 3,
            E_ACTION_AGREESHAREINFO  = 4,
            E_ACTION_COUNT           = 5,
        };

        // Inlined into the owning server-interface constructor (vtable store only).
        ServerInterfaceConnection() {}

        // CgsServerInterfaceConnection.h:64 -- vector deleting destructor @ 0x827DE118.
        // Header-inline (DWARF CgsServerInterfaceConnection.h dump: the destructor is defined in the header);
        // the X360 deleting destructor restores the component vtable at this+0 then conditionally frees.
        virtual ~ServerInterfaceConnection() {}

        // @ X360 0x82876F18 (DWARF GetLoginStatus, cpp:736). Reached from
        // BrnNetwork::LoginManagerBase::UpdateLoggingIn.
        ELoginStatus GetLoginStatus();
        bool IsLoggedIn() const;
        bool IsFirstLogin() const;
        bool IsConnectedToNetworkService() const;
        void DisconnectFromServer();

        // --- component overrides and lifecycle ---
        virtual void Construct();
        virtual void OnEvent(EServerInterfaceEvent leEvent, void* lpData);
        void Destruct();
        bool Prepare(ServerInterfaceDirtySock* lpServerInterface);
        bool Release();
        void Update();
        // Both empty: the owning server interface's suspend / resume fan-out reaches the
        // shared empty body for this component.
        void Suspend();
        void Resume();

        // ADDITIVE GROW (CgsNetworkAdapterX360 group): the owning DirtySock server
        // interface (== mpServerInterface, the +0x10 member). CgsNetwork::NetworkAdapterX360
        // ::Update (X360 0x8288BEC0) walks *(GetConnectionComponent() + 0x10) to reach it,
        // then reads its +0x78 lobby-API ref (ServerInterfaceDirtySock::GetLobbyAPIRef()) to
        // drive LobbyApiDisconnect on a duplicate-login kick. Exposed by name instead of
        // widening friendship; the member stays private and the layout is unchanged.
        ServerInterfaceDirtySock* GetServerInterface() const { return mpServerInterface; }

        // ---- ADDITIVE GROW (BrnNetworkLoginManagerBase TU) --------------------------------
        // The login state machine drives the connect / log-in / agreement actions on this
        // component (X360 reaches them through *(mpNetworkManager+0x38EC), the connection slot):
        //   ConnectToServer  -- LoginManagerBase::UpdateConnectingOnline @ 0x8254F880
        //                       (ConnectToServer(conn, ip, port, 15000)).
        //   LogInToServer    -- LoginManagerBase::LogInToServer @ 0x82543AD0
        //                       (LogInToServer(conn, userName, password, NULL) -- r6 = 0).
        //   AgreeTOS         -- LoginManagerBase::AnswerAgreeTOS @ 0x82566478
        //                       (AgreeTOS(conn, true) -- r4 == 1).
        //   AgreeShareInfo   -- LoginManagerBase::AnswerOpenUsAccount @ 0x82543B30
        //                       (AgreeShareInfo(conn, mbAgreeShare1, mbAgreeShare2)).
        // The 15000 ms connect timeout literal is the asm immediate at the call site. Declared-only
        // here; the bodies live in this component's own (DirtySock) TUs.
        void ConnectToServer(const char* lpcServerIP, s32 liServerPort, s32 liTimeoutMs);
        // DWARF (CgsServerInterfaceConnection.h:171): LogInToServer(const char*, const char*,
        // void*). ARTIST's body (0x82886650) never reads the third argument (no r6 use).
        void LogInToServer(const char* lpcUserName, const char* lpcPassword, void* lpUnused);
        void AgreeTOS(bool lbAgree);
        void AgreeShareInfo(bool lbAgreeShare1, bool lbAgreeShare2);

    private:
        void EndAction(s32 liError);
        // DWARF CgsServerInterfaceConnection.cpp:376 / :413: one overload maps a lobby-login alert,
        // the other a DirtySock error through the action's table (inlined into EndAction).
        EServerInterfaceError ConvertError(LobbyLoginAlertE leLoginAlert, EAction leAction);
        EServerInterfaceError ConvertError(s32 liError, EAction leAction);

        // DirtySDK callbacks registered by address (user data = the component).
        static void ServerConnectCallback(LobbyLoginRefT* lpLoginRef, LobbyLoginContextE leContext,
                                          LobbyLoginStatusE leStatus, void* lpUserData);
        static void ServerLoginCallback(LobbyLoginRefT* lpLoginRef, LobbyLoginContextE leContext,
                                        LobbyLoginStatusE leStatus, void* lpUserData);
        static void ConnStatusCallback(LobbyApiRefT* lpLobbyApi, LobbyApiMsgT* lpMsg, void* lpUserData);
        static void DefaultCallback(LobbyApiRefT* lpLobbyApi, LobbyApiMsgT* lpMsg, void* lpUserData);

        ServerInterfaceDirtySock* mpServerInterface;   // +0x10
        EAction                   meCurrentAction;       // +0x14
        s32                       miConnectCallback;     // +0x18
        bool                      mbConnecting;          // +0x1C
        bool                      mbConnected;           // +0x1D
    };
}

#endif // CGS_SERVER_INTERFACE_CONNECTION_H
