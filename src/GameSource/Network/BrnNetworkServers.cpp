#include "GameSource/Network/BrnNetworkServers.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/BrnNetworkServers.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Network/BrnNetworkManager.h"
#include "GameSource/Network/BrnServerInterface.h"   // BrnServerInterface::GetConnectionComponent
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // DisconnectFromServer

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/BrnNetworkServers.cpp".

namespace BrnNetwork
{
    namespace
    {
        // DWARF BrnNetworkServers.cpp:53..:83 declares the server addresses as file-scope `const char *`
        // VARIABLES without `extern` (internal linkage): ARTIST loads each pointer from .data
        // (0x82F29A68..0x82F29A7C, `lwz r11,-0x6598(r11)` at 0x82582CB4) instead of forming the literal's address.
        // The binding of the five DWARF names to the enum values is the PS3 one (LOCAL, DEV, TEST, JUICE,
        // ARTIST); ARTIST's strings: 0x820046A7 "", 0x82086F30 "xblburnout08.ea.com", 0x82086EF8
        // "sdevlobby03.online.ea.com", 0x82086F14 "stestlobby03.beta.ea.com", 0x82086ED8
        // "stestotgfe03.pt.abn-iad.ea.com". The sixth slot (0x82F29A78, E_SERVER_TYPE_DEMO_2) is X360-only
        // and holds the same text as the JUICE one.
        const char* KPC_MY_PCS_IP = "";
        const char* KPC_SDEV_SERVER_IP = "xblburnout08.ea.com";
        const char* KPC_JUICE_SERVER_IP = "stestlobby03.beta.ea.com";
        const char* KPC_STEST_SERVER_IP = "sdevlobby03.online.ea.com";
        // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F29A78
        const char* KPC_DEMO_2_SERVER_IP = "stestlobby03.beta.ea.com";
        const char* KPC_ARTIST_SERVER_IP = "stestotgfe03.pt.abn-iad.ea.com";

        const s32 KI_SERVER_PORT = 21860;
        const s32 KI_DEMO_2_SERVER_PORT = 21880;
    }

    const char* NetworkServers::GetServerIP() const
    {
        CGS_ASSERT_AT(mpcServerIP,
            "mpcServerIP", CGS_ARTIST_FILE, 171 /* ARTIST 0x82582BC0 */);
        return mpcServerIP;
    }

    s32 NetworkServers::GetServerPort() const
    {
        CGS_ASSERT_AT(miServerPort > 0,
            "miServerPort > 0", CGS_ARTIST_FILE, 189 /* ARTIST 0x82582C18 */);
        return miServerPort;
    }

    void NetworkServers::SetIPAndPort()
    {
        if (meServerType == CgsNetwork::E_SERVER_TYPE_DEV)
            meServerType = CgsNetwork::E_SERVER_TYPE_JUICE;

        // The port is stored in each arm (ARTIST 0x82582D18 is the shared li/stw tail; DEMO_2 stores its own
        // at 0x82582CC0 and joins at 0x82582D1C). The arms sit in ARTIST's order (0x82582CB0 LOCAL, 0x82582CBC
        // DEMO_2, 0x82582CCC JUICE, 0x82582CD8 ARTIST, 0x82582CE4 DEV) and the TEST and DEMO_1 table slots
        // (0x82582C98..0x82582CA8) jump past the default arm's assert to its shared body at 0x82582D10.
        switch (meServerType)
        {
        case CgsNetwork::E_SERVER_TYPE_LOCAL:
            mpcServerIP = KPC_MY_PCS_IP;
            miServerPort = KI_SERVER_PORT;
            break;

        case CgsNetwork::E_SERVER_TYPE_DEMO_2:
            mpcServerIP = KPC_DEMO_2_SERVER_IP;
            miServerPort = KI_DEMO_2_SERVER_PORT;
            break;

        case CgsNetwork::E_SERVER_TYPE_JUICE:
            mpcServerIP = KPC_JUICE_SERVER_IP;
            miServerPort = KI_SERVER_PORT;
            break;

        case CgsNetwork::E_SERVER_TYPE_ARTIST:
            mpcServerIP = KPC_ARTIST_SERVER_IP;
            miServerPort = KI_SERVER_PORT;
            break;

        case CgsNetwork::E_SERVER_TYPE_DEV:
            mpcServerIP = KPC_SDEV_SERVER_IP;
            miServerPort = KI_SERVER_PORT;
            break;

        default:
            CGS_FAIL_AT(
                "Unknown server type",
                CGS_ARTIST_FILE, 319 /* ARTIST 0x82582D08 */);
            // Falls through: an unknown type takes the TEST address.
        case CgsNetwork::E_SERVER_TYPE_TEST:
        case CgsNetwork::E_SERVER_TYPE_DEMO_1:
            mpcServerIP = KPC_STEST_SERVER_IP;
            miServerPort = KI_SERVER_PORT;
            break;
        }
    }

    // Store the type and resolve its address (which may remap it), then mirror the resolved type
    // into the manager's version display, drop the server connection and re-target the adapter.
    void NetworkServers::SetServerType(CgsNetwork::EServerType leServerType)
    {
        meServerType = leServerType;
        SetIPAndPort();

        mpNetworkManager->mVersionDisplay.meServerType = meServerType;
        mpNetworkManager->GetServerInterface()->GetConnectionComponent()->DisconnectFromServer();
        mpNetworkManager->mNetworkAdapter.SetServerType(meServerType);
    }
}
