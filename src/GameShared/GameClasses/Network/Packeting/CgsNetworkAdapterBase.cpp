#include "GameShared/GameClasses/Network/Packeting/CgsNetworkAdapterBase.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"   // KX_FILTER_GLOBAL
#include "GameShared/GameClasses/Network/CgsNetworkUtils.h"   // IPAddressIntToString
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemSet / MemCpy (ARTIST calls XMemSet / XMemCpy)
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\CgsNetworkAdapterBase.cpp"
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::NetworkAdapterPrepareParams::Construct @ 0x82581330
//   (called by BrnNetwork::BrnNetworkManager::Prepare)
//
// Bounds-checks the server type and the two required pointers (CGS_ASSERT trio), then
// writes the five param words store-for-store in the asm's order:
//   stw r25(a6), 0x00 ;  stw r29(leServerType), 0x04 ;  stw r28(lpHeapMalloc), 0x08
//   stw r27(lpNetworkManager), 0x0C ;  stw r26(a5), 0x10
// The server-type guard is the combined "(leServerType >= E_SERVER_TYPE_LOCAL) &&
// (leServerType < E_SERVER_TYPE_COUNT)" range test (the asm splits it into blt 0 / blt 7).

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\CgsNetworkAdapterBase.cpp".

namespace CgsNetwork
{

void NetworkAdapterPrepareParams::Construct(
        EServerType leServerType, void* lpHeapMalloc, void* lpNetworkManager,
        ServerInterfaceDirtySock* lpServerInterface, u32 luTitleID)
{
    // ARTIST 0x82581380 / 0x825813A4 / 0x825813C8: the header's own assert lines 280-282.
    CGS_ASSERT_AT((leServerType >= E_SERVER_TYPE_LOCAL) && (leServerType < E_SERVER_TYPE_COUNT),
               "(leServerType >= E_SERVER_TYPE_LOCAL) && (leServerType < E_SERVER_TYPE_COUNT)",
               "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/CgsNetworkAdapterBase.h", 280);
    CGS_ASSERT_AT(lpHeapMalloc, "lpHeapMalloc",
               "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/CgsNetworkAdapterBase.h", 281);
    CGS_ASSERT_AT(lpNetworkManager, "lpNetworkManager",
               "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/CgsNetworkAdapterBase.h", 282);

    muTitleID        = luTitleID;         // +0x00
    meServerType     = leServerType;      // +0x04
    mpHeapMalloc     = lpHeapMalloc;      // +0x08
    mpNetworkManager = lpNetworkManager;  // +0x0C
    mpServerInterface = lpServerInterface; // +0x10
}

// The game's packet kind on the link.
static const u8 KU8_GAME_PACKET_KIND = 7;

s32 NetworkAdapterBase::miSendPerfMon = -1;

// ---- Construct -----------------------------------------------------------------------
// No callback, manager, buffers or server type yet; the shared send monitor is registered
// by the first adapter constructed.
void NetworkAdapterBase::Construct()
{
    mpMessageSentCallbackFunction = 0;
    meServerType                  = E_SERVER_TYPE_COUNT;
    meLastError                   = E_NET_ERROR_NONE;
    mpNetworkManager              = 0;
    mpHeapMalloc                  = 0;
    mpRecvBuffer                  = 0;
    mbDuplicateLogin              = false;

    if (miSendPerfMon == -1)
    {
        miSendPerfMon = CgsDev::PerfMonCpu::AddMonitor("NetworkAdapter - Send", CgsDev::E_PMP_18, false, 5.0f, true);
    }
}

// ---- Prepare -------------------------------------------------------------------------
// Take the server type, manager, server interface and heap from the params and allocate the
// one-packet receive buffer.
NetworkAdapterBase::ENetworkStatus NetworkAdapterBase::Prepare(NetworkAdapterPrepareParams* lpPrepareParams)
{
    CGS_ASSERT_AT(lpPrepareParams,
        "lpPrepareParams",
        CGS_ARTIST_FILE, 84 /* ARTIST 0x82870F10 */);

    meServerType      = static_cast<EServerType>(lpPrepareParams->meServerType);
    mpNetworkManager  = lpPrepareParams->mpNetworkManager;
    mpServerInterface = lpPrepareParams->mpServerInterface;
    mbDuplicateLogin  = false;
    mpHeapMalloc      = static_cast<CgsMemory::HeapMalloc*>(lpPrepareParams->mpHeapMalloc);
    CGS_ASSERT_AT(mpHeapMalloc,
        "mpHeapMalloc",
        CGS_ARTIST_FILE, 92 /* ARTIST 0x82870F5C */);

    mpRecvBuffer = static_cast<u8*>(mpHeapMalloc->Malloc(static_cast<s32>(sizeof(NetGameMaxPacketT)), 4));

    CGS_ASSERT_AT(mpNetworkManager,
        "mpNetworkManager",
        CGS_ARTIST_FILE, 96 /* ARTIST 0x82870F98 */);
    CGS_ASSERT_AT(mpServerInterface,
        "mpServerInterface",
        CGS_ARTIST_FILE, 97 /* ARTIST 0x82870FC0 */);
    CGS_ASSERT_AT(mpRecvBuffer,
        "mpRecvBuffer",
        CGS_ARTIST_FILE, 98 /* ARTIST 0x82870FE8 */);
    return E_NET_STATUS_READY;
}

// ---- Release -------------------------------------------------------------------------
bool NetworkAdapterBase::Release()
{
    // Statement order as ARTIST 0x82871018..0x82871030 allocates it (the constant 7 is the first value
    // made, the receive-buffer test reads the second register; the PS3 body schedules the same stores).
    meServerType     = E_SERVER_TYPE_COUNT;
    mpNetworkManager = 0;
    mbDuplicateLogin = false;

    if (mpRecvBuffer != 0)
    {
        CGS_ASSERT_AT(mpHeapMalloc,
            "mpHeapMalloc",
            CGS_ARTIST_FILE, 135 /* ARTIST 0x8287105C */);
        mpHeapMalloc->Free(mpRecvBuffer);
        mpRecvBuffer = 0;
    }

    mpHeapMalloc = 0;
    return true;
}

// ---- SendTo --------------------------------------------------------------------------
// Wrap liLength bytes in one game packet and send it down the peer's link. On success the
// message-sent hook sees the data; on failure the peer's address is logged.
bool NetworkAdapterBase::SendTo(void* lpData, s32 liLength, ConnectionData lConnectionData)
{
    CGS_ASSERT_AT(lConnectionData.IsValid(),
        "lConnectionData.IsValid()",
        CGS_ARTIST_FILE, 206 /* ARTIST 0x828710EC */);

    NetGameMaxPacketT lPacket;
    CGS_ASSERT_AT((liLength) <= static_cast<int32_t>( sizeof(lPacket.body.data) ),
        "(liLength) <= static_cast<int32_t>( sizeof(lPacket.body.data) )",
        CGS_ARTIST_FILE, 208 /* ARTIST 0x82871110 */);

    CgsCore::MemSet(&lPacket, 0, sizeof(lPacket));
    lPacket.head.len  = static_cast<u16>(liLength);
    lPacket.head.kind = KU8_GAME_PACKET_KIND;
    CgsCore::MemCpy(lPacket.body.data, lpData, static_cast<size_t>(liLength));

    CgsDev::PerfMonCpu::StartMonitor(miSendPerfMon);
    s32 liRC = NetGameLinkSend(lConnectionData.mpNetGameLink, reinterpret_cast<NetGamePacketT*>(&lPacket), 1);
    CgsDev::PerfMonCpu::StopMonitor(miSendPerfMon);

    if (liRC <= 0)
    {
        char lacIPAddress[17];
        IPAddressIntToString(lacIPAddress, lConnectionData.miIPAddress);
        // The PS3 build streams this message under the filter test of the debug messages (:215, 0xBF99AC, tests
        // gxMessageFilterFlags & 1). ARTIST has no test left, but it calls the three operator<< (0x8287119C), which
        // the compiler expands when no condition stands around them: the mask alone is our reading of that condition.
        if (CgsDev::Message::KX_FILTER_GLOBAL)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "NetGameLinkSend failed to " << lacIPAddress << "\n";
        }
        return false;
    }

    if (mpMessageSentCallbackFunction != 0)
    {
        reinterpret_cast<void (*)(void*)>(mpMessageSentCallbackFunction)(lpData);
    }
    return true;
}

// ---- ReceiveFrom ---------------------------------------------------------------------
// Pull one packet off the peer's link into the receive buffer: *lppData points at its
// payload, the payload length is returned (0 when nothing is queued or there is no link).
s32 NetworkAdapterBase::ReceiveFrom(void** lppData, ConnectionData lConnectionData)
{
    s32 liLength = 0;
    NetGameMaxPacketT* lpPacket = reinterpret_cast<NetGameMaxPacketT*>(mpRecvBuffer);

    CGS_ASSERT_AT(lppData,
        "lppData", CGS_ARTIST_FILE, 262 /* ARTIST 0x8287122C */);
    CGS_ASSERT_AT(mpRecvBuffer,
        "mpRecvBuffer", CGS_ARTIST_FILE, 263 /* ARTIST 0x82871254 */);

    if (lConnectionData.mpNetGameLink == 0)
    {
        return 0;
    }

    if (NetGameLinkRecv(lConnectionData.mpNetGameLink, reinterpret_cast<NetGamePacketT*>(lpPacket), 1) > 0)
    {
        liLength = lpPacket->head.len;
        *lppData = lpPacket->body.data;
    }
    return liLength;
}

}

#undef CGS_ARTIST_FILE
