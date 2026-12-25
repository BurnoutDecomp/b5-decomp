#ifndef CGS_SERVER_INTERFACE_SERVER_INFO_H
#define CGS_SERVER_INTERFACE_SERVER_INFO_H

#include "types.hpp"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceComponent.h"

struct LobbyApiRefT;   // DirtySDK opaque lobby handle (vendor/dirtysdk/include/lobbyapi.h)

// ===========================================================================
// CgsNetwork::ServerInterfaceServerInfo
//   Home: GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/
//         CgsServerInterfaceServerInfo.{h,cpp}
//
// The server-info component: queries the lobby's "client config" tagfield records
// for URLs (TOS, news, telemetry auth) and per-key config strings, and tracks news
// freshness. Derives from CgsNetwork::ServerInterfaceComponent.
//
// Layout: the ServerInterfaceComponent base (+0x00..+0x0F: vptr, mpcCurrentAction,
// meStatus, miLastError), then this component's own members:
//   +0x10  mpServerInterface  (ServerInterfaceDirtySock*)
//   +0x14  mpGameNewsCallback (CgsLobbyGameNewsCallback)
//   +0x18  mpGameNewsData     (void*)
//   +0x1C  meCurrentAction    (EAction)
//   +0x20  miRequestedNewsIndex (s32)
// (offsets verified against Construct @0x8287A510 / Prepare @0x8287A558 /
//  Release @0x8287A580 / Destruct @0x8287A540.)
//
// mpServerInterface->GetLobbyAPIRef() sits at offset +0x78 of the DirtySock
// interface (the asm reads *(mpServerInterface + 0x78)); it is exposed by name.
// ===========================================================================

namespace CgsNetwork
{
    // Forward-declared DirtySock interface; only its GetLobbyAPIRef() accessor is used.
    // (The full definition lives in CgsServerInterfaceDirtySock.h; a TU that needs to
    //  *call* GetLobbyAPIRef -- e.g. this component's own .cpp -- includes that header.)
    struct ServerInterfaceDirtySock;

    class ServerInterfaceServerInfo : public ServerInterfaceComponent
    {
    public:
        // CgsServerInterfaceServerInfo.h:53
        typedef bool (*CgsLobbyGameNewsCallback)(bool, const char*, void*);

        // CgsServerInterfaceServerInfo.h:77
        enum EAction
        {
            E_ACTION_GET_GAME_NEWS = 0,
            E_ACTION_COUNT         = 1,
        };

        // CgsServerInterfaceServerInfo.h:75
        static const s32 KI_URL_LENGTH = 256;

        // Establishes the vtable slot at offset 0 (the X360 type is polymorphic;
        // Construct/OnEvent/dtor are virtual). The data members below therefore
        // start at +0x04, matching the asm.
        // Constructor and virtual destructor implicit (DWARF: defined at the class line h:72).

        // Lifecycle (CgsServerInterfaceServerInfo.cpp).
        virtual void Construct();
        // The console slot is the shared empty handler: server info reacts to no event.
        virtual void OnEvent(EServerInterfaceEvent leEvent, void* lpData);
        void Destruct();
        bool Prepare(ServerInterfaceDirtySock* lpServerInterface);
        bool Release();
        // The server interface's per-frame and suspend / resume fan-outs reach the shared empty
        // body for this component.
        void Update();
        void Suspend();
        void Resume();

        // Queries.
        void GetTosUrl(char* lpcOut, s32 liOutLen);
        void GetNewsUrl(char* lpcOut, s32 liOutLen);
        void GetTelemetryAuthString(char* lpcOut, s32 liOutLen);
        void GetStringFromClientConfig(const char* lpcKey, char* lpcOut, s32 liOutLen);

        // ADDITIVE GROW (BrnNetworkRoadRulesManager TU): read a client-config record as a
        // timestamp (X360 GetTimeStampFromClientConfig, called by NetworkRoadRulesManager::
        // OnAutoLogin for "ROAD_RULES_RESET_DATE"). Returns the parsed timestamp word that the
        // caller stores into a 4-byte network event payload. Declared-only here; the body lives
        // in this component's own .cpp.
        u32 GetTimeStampFromClientConfig(const char* lpcKey);

        bool IsNewsUpdated() const;

    private:
        // CgsServerInterfaceServerInfo.cpp:54 / :68 / :73
        static const int KAI_ACTION_CODE_MAPPING[E_ACTION_COUNT];
        static const struct DSErrorToServerInterfaceErrorTable KA_DS_ERROR_TABLE_LOOKUP[E_ACTION_COUNT];
        static const char* KAPC_ACTION_NAMES[E_ACTION_COUNT];

        // CgsServerInterfaceServerInfo.cpp:353 -- format <urlKey>'s record into lpcOut,
        // substituting the language code.
        void FindUrl(const char* lpcUrlKey, char* lpcOut, s32 liOutLen);

        // --- own members (after the ServerInterfaceComponent base, +0x00..+0x0F) ---
        ServerInterfaceDirtySock* mpServerInterface;   // +0x10
        CgsLobbyGameNewsCallback  mpGameNewsCallback;   // +0x14
        void*                     mpGameNewsData;        // +0x18
        EAction                   meCurrentAction;       // +0x1C
        s32                       miRequestedNewsIndex;  // +0x20
    };
}

#endif // CGS_SERVER_INTERFACE_SERVER_INFO_H
