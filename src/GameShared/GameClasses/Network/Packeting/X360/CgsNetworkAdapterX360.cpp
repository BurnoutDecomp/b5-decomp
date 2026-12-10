#include <xtl.h>
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::NetworkAdapterX360::Construct          @ 0x8287F4D8
//   CgsNetwork::NetworkAdapterX360::Release            @ 0x8287F5B8
//   CgsNetwork::NetworkAdapterX360::StartupNetworking  @ 0x8287F610
//   CgsNetwork::NetworkAdapterX360::Prepare            @ 0x8288BD90
//   CgsNetwork::NetworkAdapterX360::Update             @ 0x8288BEC0
//
// The Xbox-360 concrete network adapter. It wraps the DirtySock (DirtySDK) NetConn* API:
// NetConnStartup brings the stack up against a named environment, NetConnConnect opens the
// online connection, NetConnIdle pumps it each frame, NetConnStatus polls it, and
// NetConnDisconnect / NetConnShutdown tear it down. The base NetworkAdapter handles the
// platform-agnostic packet path; this subclass layers the X360 connection lifecycle and the
// per-server-type network-environment selection on top.
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\X360\\CgsNetworkAdapterX360.cpp"
#include "GameShared/GameClasses/Network/Packeting/X360/CgsNetworkAdapterX360.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h"  // ServerInterfaceConnection::GetServerInterface
#include "lobbyapi.h"   // LobbyApiRefT, LobbyApiDisconnect
#include "GameSource/Network/BrnNetworkManager.h"   // BrnNetwork::BrnNetworkManager::GetLocalUserControllerPort

#include "netconn.h"    // NetConnStartup / Control / Connect / Idle / Status / Disconnect / Shutdown

// LobbyApiDisconnect (the X360 online-lobby disconnect hook, Demonware/Lobby glue) is
// declared in the DirtySDK vendor shim "lobbyapi.h" (included above), matching its real
// SDK signature (LobbyApiRefT*, int32_t) rather than a locally re-typed shim.

namespace CgsNetwork
{

// The network-environment names selected per server type (X360 .data words 0x82F335BC /
// 0x82F335C0). "45410000" is the live/insecure-capable environment, "45410004" the
// secure one; both are DirtySDK environment identifiers. They are POINTER VARIABLES, not
// constants: StartupNetworking reads each from its .data word (`lwz r11,-4(r11)` @0x8287F678,
// `lwz r11,0x35c0(r11)` @0x8287F6B4) where a const pointer would fold to the literal.
static const char* KPC_ENVIRONMENT_LIVE   = "45410000";
static const char* KPC_ENVIRONMENT_SECURE = "45410004";

// DirtySDK NetConnControl four-character control selectors (asm immediates).
static const int KI_NETCONN_CTRL_FRRT = 0x66727274; // 'frrt' -- connect retry/timeout
static const int KI_NETCONN_CTRL_XLSP = 0x786C7370; // 'xlsp'
static const int KI_NETCONN_CTRL_SERV = 0x73657276; // 'serv' -- select environment
static const int KI_NETCONN_CTRL_CONN = 0x636F6E6E; // 'conn' -- connection status selector

// Connect-timeout in milliseconds (asm: NetConnControl('frrt', 5000, ...)).
static const int KI_CONNECT_TIMEOUT_MS = 5000;

// Environment selector values paired with the 'serv' control (asm immediates 0x45410006/7).
static const int KI_SERV_VALUE_6 = 0x45410006;
static const int KI_SERV_VALUE_7 = 0x45410007;

// NetConnStatus high-byte sentinel meaning "the connection is down" ('-', asm cmpwi 0x2D on
// the sign-extended top byte of the status word).
static const int KI_NETCONN_STATUS_DOWN_HIGH_BYTE = 0x2D;

// Specific NetConnStatus value that means "disconnected because of a duplicate login"
// ('-dup', asm subtracts the status from 0x2D647570 and tests for zero).
static const int KI_NETCONN_STATUS_DUPLICATE_LOGIN = 0x2D647570;

// ----------------------------------------------------------------------------------------
// Construct @ 0x8287F4D8
// ----------------------------------------------------------------------------------------
void NetworkAdapterX360::Construct()
{
    mePrepareState = E_PREPARE_INIT;   // +0x2C = 0
    mbConnecting   = false;            // +0x30 = 0
    mpEnvironment  = 0;          // +0x28 = 0

    miIdlePerfMon       = CgsDev::PerfMonCpu::AddMonitor("AdaptorX360 - Idle",       CgsDev::E_PMP_8, false, 1.0f, true);
    miConnectPerfMon    = CgsDev::PerfMonCpu::AddMonitor("AdaptorX360 - Connect",    CgsDev::E_PMP_8, false, 1.0f, true);
    miDisconnectPerfMon = CgsDev::PerfMonCpu::AddMonitor("AdaptorX360 - Disconnect", CgsDev::E_PMP_8, false, 1.0f, true);
    miCallBasePerfMon   = CgsDev::PerfMonCpu::AddMonitor("AdaptorX360 - CallBase",   CgsDev::E_PMP_8, false, 1.0f, true);

    NetworkAdapterBase::Construct();
}

// ----------------------------------------------------------------------------------------
// Prepare @ 0x8288BD90
// ----------------------------------------------------------------------------------------
NetworkAdapterBase::ENetworkStatus NetworkAdapterX360::Prepare(NetworkAdapterPrepareParams* lpParams)
{
    // ARTIST dispatches on the state with the XDK's switch lowering (cmplwi 1 / blt / beq / cmplwi 3 / blt at
    // 0x8288BDA8..0x8288BDB8): INIT falls into PREPARING, PREPARING falls into the shared tail, and a state
    // outside 0..2 asserts and reports ready.
    switch (mePrepareState)
    {
        case E_PREPARE_INIT:
            // ARTIST's INIT arm has its own store of the state value 0 (`stw r31,0x2c(r26)` with r31 = 0 at
            // 0x8288BE60) before it joins PREPARING's store at 0x8288BE64; the compare chain keeps the two
            // cases apart (cmplwi 1 / blt / beq). The X360 adapter has no DWARF entry of its own.
            mePrepareState = E_PREPARE_INIT;
            // fall through

        case E_PREPARING_NETADAPTER:
            mePrepareState = E_PREPARING_NETADAPTER;

            // Run the base prepare first; while it is still busy, stay in PREPARING and report busy.
            if (NetworkAdapterBase::Prepare(lpParams) == E_NET_STATUS_BUSY)
            {
                return E_NET_STATUS_BUSY;
            }

            // Base is up: bring the X360 network stack up, then fall into the shared tail.
            StartupNetworking();
            // fall through

        case E_FULLY_PREPARED:
            // Shared tail (asm 0x8288BE8C, reached from PREPARING after StartupNetworking AND for
            // FULLY_PREPARED): re-arm the connect timeout, clear the connecting flag, settle as prepared.
            NetConnControl(KI_NETCONN_CTRL_FRRT, KI_CONNECT_TIMEOUT_MS, 0, 0, 0);
            mbConnecting   = false;
            mePrepareState = E_FULLY_PREPARED;
            return E_NET_STATUS_READY;

        default:
            CGS_FAIL_STREAM_AT(__FUNCTION__ << ": Unknown prepare state " << mePrepareState << "\n", CGS_ARTIST_FILE, 128);
            return E_NET_STATUS_READY;
    }
}

// ----------------------------------------------------------------------------------------
// Release @ 0x8287F5B8
// ----------------------------------------------------------------------------------------
bool NetworkAdapterX360::Release()
{
    if (mePrepareState != E_PREPARE_INIT)
    {
        NetConnDisconnect();
        NetConnShutdown(0);
    }

    mpEnvironment  = 0;        // +0x28
    mbConnecting   = false;          // +0x30
    mePrepareState = E_PREPARE_INIT; // +0x2C

    return NetworkAdapterBase::Release();
}

// ----------------------------------------------------------------------------------------
// StartupNetworking @ 0x8287F610
// ----------------------------------------------------------------------------------------
void NetworkAdapterX360::StartupNetworking()
{
    switch (meServerType)
    {
        case E_SERVER_TYPE_LOCAL:
        case E_SERVER_TYPE_ARTIST:
        case E_SERVER_TYPE_DEMO_1:
            mpEnvironment = const_cast<char*>(KPC_ENVIRONMENT_LIVE);
            NetConnStartup("-nosecure");
            break;

        case E_SERVER_TYPE_TEST:
            mpEnvironment = const_cast<char*>(KPC_ENVIRONMENT_LIVE);
            NetConnStartup("");
            break;

        case E_SERVER_TYPE_COUNT:
            CGS_FAIL_AT(
                "Unknown server type\n",
                CGS_ARTIST_FILE, 315 /* ARTIST 0x8287F6A8 */);
            // fall through
        case E_SERVER_TYPE_DEV:
        case E_SERVER_TYPE_JUICE:
        case E_SERVER_TYPE_DEMO_2:
            mpEnvironment = const_cast<char*>(KPC_ENVIRONMENT_SECURE);
            NetConnStartup("");
            break;

        default:
            break;
    }

    NetConnControl(KI_NETCONN_CTRL_XLSP, 0, 0, 0, 0);
    NetConnControl(KI_NETCONN_CTRL_SERV, KI_SERV_VALUE_6, 0, 0, 0);
    NetConnControl(KI_NETCONN_CTRL_SERV, KI_SERV_VALUE_7, 0, 0, 0);
}

// ----------------------------------------------------------------------------------------
// Update @ 0x8288BEC0
// ----------------------------------------------------------------------------------------
void NetworkAdapterX360::Update()
{
    CgsDev::PerfMonCpu::StartMonitor(miIdlePerfMon);
    NetConnIdle();
    CgsDev::PerfMonCpu::StopMonitor(miIdlePerfMon);

    // --- connect-when-ready -------------------------------------------------------------
    CgsDev::PerfMonCpu::StartMonitor(miConnectPerfMon);
    if (mePrepareState == E_FULLY_PREPARED && !mbConnecting)
    {
        // mpNetworkManager's active-user index (asm lwz r3,0x60(r11)) is
        // BrnNetworkManager::GetLocalUserControllerPort() -- the same X360 +0x60 member that
        // accessor documents (BrnNetworkManager.h), reached here through the concrete Brn
        // manager type by name instead of a raw offset cast.
        BrnNetwork::BrnNetworkManager* lpNetworkManager =
            static_cast<BrnNetwork::BrnNetworkManager*>(mpNetworkManager);
        const s32 liUserIndex = lpNetworkManager->GetLocalUserControllerPort();
        if (liUserIndex > -1 && XUserGetSigninState(liUserIndex) == eXUserSigninState_SignedInToLive)
        {
            CGS_ASSERT_AT(mpEnvironment != 0,
                "Environment to use not set up\n",
                CGS_ARTIST_FILE, 168 /* ARTIST 0x8288BF4C */);

            const s32 liConnectResult = NetConnConnect(0, static_cast<const char*>(mpEnvironment));
            mbConnecting = (liConnectResult == 1);
            if (mbConnecting)
            {
                mbDuplicateLogin = false;
            }
        }
    }
    CgsDev::PerfMonCpu::StopMonitor(miConnectPerfMon);

    // --- poll for disconnect ------------------------------------------------------------
    CgsDev::PerfMonCpu::StartMonitor(miDisconnectPerfMon);
    if (mbConnecting)
    {
        const s32 liStatus = NetConnStatus(KI_NETCONN_CTRL_CONN, 0, 0, 0);
        if (static_cast<s8>(liStatus >> 24) == KI_NETCONN_STATUS_DOWN_HIGH_BYTE)
        {
            mbConnecting = false;
            mbDuplicateLogin = (liStatus == KI_NETCONN_STATUS_DUPLICATE_LOGIN);
            NetConnDisconnect();

            CGS_ASSERT_AT(mpServerInterface != 0,
                "mpServerInterface",
                CGS_ARTIST_FILE, 192 /* ARTIST 0x8288C000 */);
            CGS_ASSERT_AT(mpServerInterface->GetConnectionComponent() != 0,
                "mpServerInterface->GetConnectionComponent()",
                CGS_ARTIST_FILE, 193 /* ARTIST 0x8288C02C */);

            // mpServerInterface->GetConnectionComponent()->GetServerInterface()->GetLobbyAPIRef()
            // (asm walks +0x04 -> +0x10 -> +0x78): the connection component's owning DirtySock
            // interface's lobby-API ref handle, named via the real component types instead of
            // the raw pointer chain.
            ServerInterfaceConnection* lpConnection = static_cast<ServerInterfaceConnection*>(
                mpServerInterface->GetConnectionComponent());
            LobbyApiDisconnect(lpConnection->GetServerInterface()->GetLobbyAPIRef(), 0);
        }
    }
    CgsDev::PerfMonCpu::StopMonitor(miDisconnectPerfMon);

    // --- the base-update timing bracket (empty body besides the perfmon pair) -----------
    CgsDev::PerfMonCpu::StartMonitor(miCallBasePerfMon);
    NetworkAdapterBase::Update();
    CgsDev::PerfMonCpu::StopMonitor(miCallBasePerfMon);
}

// ----------------------------------------------------------------------------------------
// SetServerType
// ----------------------------------------------------------------------------------------
void NetworkAdapterX360::SetServerType(EServerType leServerType)
{
    if (meServerType == leServerType)
    {
        return;
    }

    meServerType     = leServerType;
    mbConnecting     = false;
    mbDuplicateLogin = false;
    NetConnDisconnect();
    NetConnShutdown(0);
    StartupNetworking();
}

}

#undef CGS_ARTIST_FILE
