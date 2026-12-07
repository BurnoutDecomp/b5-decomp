// Bodies for the network server-interface debug component, reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Construct   @ 0x82585700
//   Disconnect  @ 0x825857A8  (static menu-action callback)
//   GetName     @ 0x82585798
//   OnActivate  @ 0x8258AD10
//   Update      @ 0x8258AC70
//   RenderConnectionStatus @ 0x82594AC0   RenderHUD @ 0x82597690
//   ServerTypeSelectCallback @ 0x82585800
//
// The component mirrors / drives the BrnServerInterfaceBase it is constructed with: a "Disconnect"
// menu action and two enum variables (connection type, server type) plus a display-status toggle.
// The connection and server-type pokes are deferred to the next Update (mbDisconnectNextUpdate /
// mbApplyServerTypeNextUpdate) so they happen on the network thread's tick, not from the menu.

#include "GameSource/Network/Debug Components/BrnNetworkServerInterfaceDebugComponent.h"

#include "GameSource/Network/BrnNetworkManager.h"        // BrnNetworkManager::GetNetworkServers
#include "GameSource/Network/BrnNetworkServers.h"        // NetworkServers::GetServerType / SetServerType
#include "GameSource/Network/BrnServerInterface.h"        // BrnServerInterface::GetGameComponent / GetPlayerInfoComponent / GetConnAPIRef
#include "GameSource/Network/Parameters/BrnNetworkPlayerInfoData.h" // BrnNetwork::PlayerInfoData (concrete leaf; vtable off_820821EC)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // DisconnectFromServer
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"      // EGameServerConnectionType / IsLocalPlayerInGame
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h"  // GetLocalPlayerInfo
#include "GameShared/GameClasses/Development/DebugSystem/Core/Internal/CgsDebugInternal.h" // CgsDev::Internal::DebugInternal::GetUI
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h" // CgsDev::DebugUI::DebugUI::GetMetrics
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h" // CgsDev::DebugUI::StringList / Metrics / RGBA
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // CgsDev::Debug2DImmediateRender (the DrawText target, X360 0x82824048)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT

#include "connapi.h"                                       // ConnApiGetClientList / ConnApiClientListT
#include "lobbyname.h"                                     // LobbyNameCmp

// The shared debug-HUD text helper (its own TU).

// ARTIST's assert path (0x820887F8): "..\\..\\..\\GameSource\\Network/Debug Components/BrnNetworkServerInterfaceDebugComponent.cpp".
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Debug Components/BrnNetworkServerInterfaceDebugComponent.cpp"

namespace BrnNetwork
{
    namespace
    {
        // Debug-menu option labels for the two enum variables (the console's .rdata StringList
        // tables; each ends with a { 0, null } terminator).
        // ARTIST places the tables at 0x820873A8 and 0x820873D8. Keep the first table
        // on the same eight-byte boundary so the XDK emits OnActivate's -0x30 offset.
        __declspec(align(8)) const CgsDev::DebugUI::StringList KA_CONNECTION_TYPE_OPTIONS[] =
        {
            { CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_NONE,              "Not using rebroadcaster"                    },
            { CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_BOTH,     "Game and voip direct first"                 },
            { CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_VOIP_ONLY,"Voip direct first"                          },
            { CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_GAME_ONLY,"Game direct first"                          },
            { CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_NO_FALLBACK,       "Game and voip always through rebroadcaster" },
            { 0, 0 },
        };

        const CgsDev::DebugUI::StringList KA_SERVER_TYPE_OPTIONS[] =
        {
            { CgsNetwork::E_SERVER_TYPE_LOCAL,  "Local Server"       },
            { CgsNetwork::E_SERVER_TYPE_DEV,    "Auto detect Server" },
            { CgsNetwork::E_SERVER_TYPE_TEST,   "Dev Server"         },
            { CgsNetwork::E_SERVER_TYPE_JUICE,  "Test Server"        },
            { CgsNetwork::E_SERVER_TYPE_ARTIST, "Juice Server"       },
            { CgsNetwork::E_SERVER_TYPE_DEMO_1, "Artist Server"      },
            { CgsNetwork::E_SERVER_TYPE_DEMO_2, "Demo Server 1"      },
            { 0, 0 },
        };

        // Every cell in the connection-status table is drawn white (X360 r29 = -1 == 0xFFFFFFFF,
        // the constant colour argument to every DrawText call). Matches the sibling
        // CgsNetworkPlayerManagerDebugComponent KU_TEXT_COLOUR.
        // KU_TEXT_COLOUR retired (no DWARF name): its 24 use(s) spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave

    }

    // ARTIST's .data holds these two blocks back to back at 0x82F2A010 (two label pointers) and
    // 0x82F2A018 (nine floats, up to 0x82F2A038); RenderConnectionStatus loads every use from memory
    // (`lfs f0,N(r31)`, `lwz r4,N(r28)`), so they are file-scope variables, not constants. No DWARF
    // names them (the dump of this file holds only KA_CONNECTION_TYPE_OPTIONS: its PS3 version has
    // no connection-status table).
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F2A010 .. 0x82F2A038
    // The connection-type labels, indexed by (conn flags & 2) == 2.
    static const char* sapcConnectionTypeLabels[2] = { "Peer-peer", "GameServer" };

    // Per-column X offsets (from the left screen border) of the "not in game" banner and the eight
    // connection-status table columns, in table order.
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F2A018 .. 0x82F2A038
    static f32 KF_COL_MESSAGE        = 0.0f;
    static f32 KF_COL_PLAYER         = 230.0f;
    static f32 KF_COL_LOCAL          = 300.0f;
    static f32 KF_COL_GAME_STATUS    = 370.0f;
    static f32 KF_COL_GAME_DEMANGLE  = 470.0f;
    static f32 KF_COL_VOIP_STATUS    = 580.0f;
    static f32 KF_COL_VOIP_DEMANGLE  = 670.0f;
    static f32 KF_COL_GAME_CONN_TYPE = 780.0f;
    static f32 KF_COL_VOIP_CONN_TYPE = 890.0f;

    // @ 0x82585700. Initialise the component for the server interface it debugs, then register it
    // with the debug manager. ARTIST calls the folded empty 0x8284CB38 at 0x82585770 between the
    // member stores and Register: the base DebugComponent::Construct, as every sibling does.
    void ServerInterfaceDebugComponent::Construct(BrnServerInterfaceBase* lpServerInterfaceBase)
    {
        CGS_ASSERT_AT(lpServerInterfaceBase != 0,
            "lpServerInterfaceBase",
            __FILE__, 86 /* ARTIST 0x8258573C */);

        mpServerInterfaceBase       = lpServerInterfaceBase;
        miConnectionType            = CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_GAME_ONLY; // 3
        mbDisconnectNextUpdate      = false;
        mbApplyServerTypeNextUpdate = false;
        mbDisplayConnectionStatus   = false;
        mpNetworkManager            = 0;
        miServerType                = CgsNetwork::E_SERVER_TYPE_COUNT; // 7 (sentinel: no server type yet)

        DebugComponent::Construct();
        Register();
    }

    // Back to the default connection type with nothing pending or displayed, and pick up the
    // manager's current server type when there is a manager.
    bool ServerInterfaceDebugComponent::Prepare()
    {
        miConnectionType            = CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_GAME_ONLY;
        mbDisconnectNextUpdate      = false;
        mbApplyServerTypeNextUpdate = false;
        mbDisplayConnectionStatus   = false;
        if (mpNetworkManager != 0)
        {
            miServerType = mpNetworkManager->GetNetworkServers()->GetServerType();
        }
        return true;
    }

    // Back to the default connection type with nothing pending or displayed.
    bool ServerInterfaceDebugComponent::Release()
    {
        miConnectionType            = CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_GAME_ONLY;
        mbDisconnectNextUpdate      = false;
        mbApplyServerTypeNextUpdate = false;
        mbDisplayConnectionStatus   = false;
        return true;
    }

    // Base teardown, then the Release reset plus both back-pointers dropped.
    void ServerInterfaceDebugComponent::Destruct()
    {
        CgsDev::DebugComponent::Destruct();

        mbDisconnectNextUpdate      = false;
        miConnectionType            = CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_FALLBACK_GAME_ONLY;
        mbApplyServerTypeNextUpdate = false;
        mbDisplayConnectionStatus   = false;
        mpServerInterfaceBase       = 0;
        mpNetworkManager            = 0;
    }

    // @ 0x825857A8. "Disconnect" menu action: flag a disconnect for the next Update tick. The void*
    // user-data is the component (registered via RegisterFunction(&Disconnect, this, "Disconnect")).
    void ServerInterfaceDebugComponent::Disconnect(void* lpData)
    {
        CGS_ASSERT_AT(lpData != 0,
            "lpServerInterfaceDebugComponent",
                __FILE__, 235 /* ARTIST 0x825857CC */);

        static_cast<ServerInterfaceDebugComponent*>(lpData)->mbDisconnectNextUpdate = true;
    }

    // @ 0x82585798.
    const char* ServerInterfaceDebugComponent::GetName() const
    {
        return "ServerInterface";
    }

    // @ 0x8258AD10. Register the menu surface when the component is activated: the Disconnect
    // action, the connection-type enum, the display-status toggle, and -- only when a network
    // manager is attached -- the server-type enum (seeded from the manager's current server type,
    // with a select callback that applies the change).
    void ServerInterfaceDebugComponent::OnActivate()
    {
        RegisterFunction(&ServerInterfaceDebugComponent::Disconnect, this, "Disconnect");

        s32* lpiConnectionType = reinterpret_cast<s32*>(&miConnectionType);
        RegisterVariable(lpiConnectionType, "Connection Type");
        SetRange(lpiConnectionType, 0, CgsNetwork::ServerInterfaceGames::E_GAME_SERVER_CONNECTION_TYPE_NO_FALLBACK); // [0,4]
        SetOptions(lpiConnectionType, KA_CONNECTION_TYPE_OPTIONS);

        RegisterVariable(&mbDisplayConnectionStatus, "Display Connection Status");

        if (mpNetworkManager != 0)
        {
            miServerType = mpNetworkManager->GetNetworkServers()->GetServerType();

            s32* lpiServerType = reinterpret_cast<s32*>(&miServerType);
            RegisterVariable(lpiServerType, "Server Type");
            SetRange(lpiServerType, 0, CgsNetwork::E_SERVER_TYPE_DEMO_2); // [0,6]
            SetOptions(lpiServerType, KA_SERVER_TYPE_OPTIONS);
            SetSelectCallback(lpiServerType, &ServerInterfaceDebugComponent::ServerTypeSelectCallback, this);
        }
    }

    // @ 0x8258AC70. Per-tick: apply any pending disconnect / server-type change requested from the
    // debug menu (each deferred here so it runs on the network update rather than the UI thread).
    void ServerInterfaceDebugComponent::Update()
    {
        if (mbDisconnectNextUpdate)
        {
            mbDisconnectNextUpdate = false;
            static_cast<CgsNetwork::ServerInterfaceConnection*>(
                mpServerInterfaceBase->GetConnectionComponent())->DisconnectFromServer();
        }

        if (mbApplyServerTypeNextUpdate)
        {
            mbApplyServerTypeNextUpdate = false;
            CGS_ASSERT_AT(mpNetworkManager != 0,
                "mpNetworkManager", __FILE__, 190 /* ARTIST 0x8258ACCC */);
            mpNetworkManager->GetNetworkServers()->SetServerType(static_cast<CgsNetwork::EServerType>(miServerType));
        }
    }

    // ================================================================================================
    // RenderConnectionStatus  @0x82594AC0  (called by RenderHUD when "Display Connection Status" is on)
    // ------------------------------------------------------------------------------------------------
    // The DirtySDK ConnApi connection-status HUD table. Reads the debug-UI screen metrics (text size +
    // top/left border origin), then: if the local player is NOT in a game, draws a single banner;
    // otherwise walks the ConnApi client list and draws one row per connected client -- the client's
    // lobby name, whether it is the local player (name-compared against the local player-info record),
    // and, for remote peers, the game/voip connection status, demangling flags and connection type.
    //
    // The local-player row tag reads the local player's name from a stack BrnNetwork::PlayerInfoData
    // (the CONCRETE leaf whose vtable off_820821EC the X360 stores into the record; it overrides the
    // five ServerInterfaceStructureInterface pure virtuals, so it is instantiable). It is upcast to
    // the ServerInterfacePlayerInfoDataBase* GetLocalPlayerInfo expects -- the same stack-record idiom
    // as LoginManagerBase::UpdateWaitingForPlayerID. The record is constructed unconditionally at the
    // top (matching the X360's unconditional vptr store).
    void ServerInterfaceDebugComponent::RenderConnectionStatus(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        // ARTIST calls DebugInternal::GetUI() once per metric (0x82594ADC / 0x82594AE4 / 0x82594AEC).
        const f32 lfBaseX    = CgsDev::Internal::DebugInternal::GetUI().GetMetrics().mfScreenBorderLeft;   // f30 (UI+0x70)
        f32       lfRowY     = CgsDev::Internal::DebugInternal::GetUI().GetMetrics().mfScreenBorderTop;    // f29 (UI+0x74)
        const f32 lfTextSize = CgsDev::Internal::DebugInternal::GetUI().GetMetrics().mfTextSize;           // f31 (UI+0x5C)

        // The debug component is embedded by value in the BrnServerInterface it debugs; the X360 reads
        // the games/player-info components and the ConnApi handle straight off the shared DirtySock
        // sub-object (base +0x0C / +0x14 / +0x80), which the named leaf accessors return.

        BrnNetwork::PlayerInfoData lLocalPlayerInfo;   // vtable off_820821EC stored by the ctor

        if (!static_cast<BrnServerInterface*>(mpServerInterfaceBase)->GetGameComponent()->IsLocalPlayerInGame())
        {
            lpDisplay->DrawText("Local Player not in game",
                          lfBaseX + KF_COL_MESSAGE, lfRowY - (lfTextSize * 1.5f), lfTextSize * 1.5f,
                          rw::RGBA(255, 255, 255, 255));
            return;
        }

        CgsNetwork::DirtySock::ConnApiRefT* lpConnApi = static_cast<BrnServerInterface*>(mpServerInterfaceBase)->GetConnAPIRef();
        if (lpConnApi == 0)
        {
            return;
        }

        const ConnApiClientListT* lpClientList = ConnApiGetClientList(lpConnApi);
        if (lpClientList == 0)
        {
            return;
        }

        static_cast<BrnServerInterface*>(mpServerInterfaceBase)->GetPlayerInfoComponent()->GetLocalPlayerInfo(&lLocalPlayerInfo);

        // Column headers, one text line above the first data row.
        const f32 lfHeaderY = lfRowY - lfTextSize;
        lpDisplay->DrawText("Player",         lfBaseX + KF_COL_PLAYER,         lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Local",          lfBaseX + KF_COL_LOCAL,          lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Game Status",    lfBaseX + KF_COL_GAME_STATUS,    lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Game Demang",    lfBaseX + KF_COL_GAME_DEMANGLE,  lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Voip Status",    lfBaseX + KF_COL_VOIP_STATUS,    lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Voip Demang",    lfBaseX + KF_COL_VOIP_DEMANGLE,  lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Game Conn Type", lfBaseX + KF_COL_GAME_CONN_TYPE, lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Voip Conn Type", lfBaseX + KF_COL_VOIP_CONN_TYPE, lfHeaderY, lfTextSize, rw::RGBA(255, 255, 255, 255));

        for (s32 liIndex = 0; liIndex < lpClientList->iNumClients; ++liIndex)
        {
            const ConnApiClientT& lrClient = lpClientList->Clients[liIndex];

            // The client's lobby name.
            lpDisplay->DrawText(lrClient.UserInfo.strName, lfBaseX + KF_COL_PLAYER, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));

            if (LobbyNameCmp(lLocalPlayerInfo.GetName(), lrClient.UserInfo.strName) == 0)
            {
                // The local player: mark the row local and dash out the peer-only columns.
                lpDisplay->DrawText("Yes", lfBaseX + KF_COL_LOCAL,          lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawText("-",   lfBaseX + KF_COL_GAME_STATUS,    lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawText("-",   lfBaseX + KF_COL_GAME_DEMANGLE,  lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawText("-",   lfBaseX + KF_COL_VOIP_STATUS,    lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawText("-",   lfBaseX + KF_COL_VOIP_DEMANGLE,  lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawText("-",   lfBaseX + KF_COL_GAME_CONN_TYPE, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawText("-",   lfBaseX + KF_COL_VOIP_CONN_TYPE, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
            }
            else
            {
                // A remote peer: show the full connection status. ARTIST writes the seven-case status
                // switch out once per column (FireAssert lines 0x192 and 0x1C9, the plain
                // "Unknown connapi status" literal), each arm drawing its own label; there is no helper.
                lpDisplay->DrawText("No", lfBaseX + KF_COL_LOCAL, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));

                switch (lrClient.GameInfo.eStatus)
                {
                case 0:
                    lpDisplay->DrawText("Init", lfBaseX + KF_COL_GAME_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 1:
                    lpDisplay->DrawText("Connecting", lfBaseX + KF_COL_GAME_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 2:
                    lpDisplay->DrawText("Demangling", lfBaseX + KF_COL_GAME_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 3:
                    lpDisplay->DrawText("Active", lfBaseX + KF_COL_GAME_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 4:
                    lpDisplay->DrawText("Closing", lfBaseX + KF_COL_GAME_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 5:
                case 6:
                    lpDisplay->DrawText("Disconnected", lfBaseX + KF_COL_GAME_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                default:
                    CGS_FAIL_AT("Unknown connapi status", CGS_ARTIST_FILE, 402);
                    break;
                }

                lpDisplay->DrawText((lrClient.GameInfo.bDemangling != 0) ? "Yes" : "No",
                              lfBaseX + KF_COL_GAME_DEMANGLE, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));

                switch (lrClient.VoipInfo.eStatus)
                {
                case 0:
                    lpDisplay->DrawText("Init", lfBaseX + KF_COL_VOIP_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 1:
                    lpDisplay->DrawText("Connecting", lfBaseX + KF_COL_VOIP_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 2:
                    lpDisplay->DrawText("Demangling", lfBaseX + KF_COL_VOIP_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 3:
                    lpDisplay->DrawText("Active", lfBaseX + KF_COL_VOIP_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 4:
                    lpDisplay->DrawText("Closing", lfBaseX + KF_COL_VOIP_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                case 5:
                case 6:
                    lpDisplay->DrawText("Disconnected", lfBaseX + KF_COL_VOIP_STATUS, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
                    break;
                default:
                    CGS_FAIL_AT("Unknown connapi status", CGS_ARTIST_FILE, 457);
                    break;
                }

                lpDisplay->DrawText((lrClient.VoipInfo.bDemangling != 0) ? "Yes" : "No",
                              lfBaseX + KF_COL_VOIP_DEMANGLE, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));

                lpDisplay->DrawText(
                              ((lrClient.GameInfo.uConnFlags & 2) == 2) ? sapcConnectionTypeLabels[1] : sapcConnectionTypeLabels[0],
                              lfBaseX + KF_COL_GAME_CONN_TYPE, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));

                lpDisplay->DrawText(
                              ((lrClient.VoipInfo.uConnFlags & 2) == 2) ? sapcConnectionTypeLabels[1] : sapcConnectionTypeLabels[0],
                              lfBaseX + KF_COL_VOIP_CONN_TYPE, lfRowY, lfTextSize, rw::RGBA(255, 255, 255, 255));
            }

            lfRowY += lfTextSize;
        }
    }

    // ================================================================================================
    // RenderHUD  @0x82597690  (CgsDev::DebugComponent::RenderHUD override)
    // ------------------------------------------------------------------------------------------------
    // Gate the connection-status table on the "Display Connection Status" menu toggle (+0x1E). The X360
    // tail-calls RenderConnectionStatus, passing the display through unchanged.
    void ServerInterfaceDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        if (mbDisplayConnectionStatus)
        {
            RenderConnectionStatus(lpDisplay);
        }
    }

    // ================================================================================================
    // ServerTypeSelectCallback  @0x82585800
    // ------------------------------------------------------------------------------------------------
    // Debug-menu select callback for the "Server Type" enum: flag the change to be applied on the next
    // Update tick (deferred so it runs on the network thread). The menu passes the changed value in the
    // first argument (unused here) and the registered component in the second. The X360 asserts the
    // component is non-null, then unconditionally sets the deferred-apply flag.
    void ServerInterfaceDebugComponent::ServerTypeSelectCallback(void* /*lpData*/, void* lpUserData)
    {
        CGS_ASSERT_AT(lpUserData != 0,
            "lpServerInterfaceDebugComponent",
                __FILE__, 541 /* ARTIST 0x82585824 */);

        static_cast<ServerInterfaceDebugComponent*>(lpUserData)->mbApplyServerTypeNextUpdate = true;
    }
}
