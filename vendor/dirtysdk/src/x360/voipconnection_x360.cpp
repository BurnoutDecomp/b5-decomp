// DirtySDK 5.5.3 X360 voice-connection module (DWARF voip/voipconnection.c): the peer
// connection list, its packets and socket; ARTIST 0x82B39908..0x82B3AB88.
// XDK size optimization matches ARTIST at 0x82B399E0, 0x82B39A48 and 0x82B39CB8.

#include "voip_x360_internal.h"

namespace
{
// voippacket.h:34..63. The X360 packets open with a halfword (0x0008 in every header at 0x82F84290),
// which ARTIST copies by halfwords (0x82B39574, 0x82B3A928).
struct VoipPacketHeadT
{
    u16 uDataSize;
    u8 aType[3];
    u8 bBroadband;
    u8 aClientId[4];
};

struct VoipPingPacketT
{
    VoipPacketHeadT Head;
    u8 aRemoteClientId[4];
};

struct VoipDiscPacketT
{
    VoipPacketHeadT Head;
    u8 aRemoteClientId[4];
    u8 aSessionId[4];
};

// voipconnection.c:63..72 (ARTIST 0x82F84290..0x82F842BE).
const u8 gVoipConnectionStartHeader[10] = {
    0x00, 0x5e, 0x43, 0x4f, 0x63, 0x00, 0x00, 0x00, 0x00, 0x00
};

const VoipPacketHeadT gVoipDisconnectHeader = { 0x0008, { 'D', 'S', 'C' }, 0, { 0, 0, 0, 0 } };

const VoipPacketHeadT gVoipPingHeader = { 0x0008, { 'P', 'N', 'G' }, 0, { 0, 0, 0, 0 } };

const u8 gVoipConnectionVoiceHeader[10] = {
    0x00, 0x08, 0x4d, 0x49, 0x43, 0x00, 0x00, 0x00, 0x00, 0x00
};

void VoipStoreBigEndian32(u8* pBytes, u32 value)
{
    pBytes[0] = static_cast<u8>(value >> 24);
    pBytes[1] = static_cast<u8>(value >> 16);
    pBytes[2] = static_cast<u8>(value >> 8);
    pBytes[3] = static_cast<u8>(value);
}

// voipconnection.c:223
s32 VoipSocketSendto(SocketT* pSocket, u32 uClientId, VoipPacketHeadT* pBuf, s32 iLen,
                     SOCKADDR_IN* pTo, s32 iToLen)
{
    if (!pSocket)
        return 0;

    VoipStoreBigEndian32(pBuf->aClientId, uClientId);
    return SocketSendto(pSocket, reinterpret_cast<u8*>(pBuf), iLen, 0, pTo, iToLen);
}

// voipconnection.c:298 (ARTIST 0x82B39510: the sender logs before building or sending).
void VoipConnectionDisc(u32 uClientId, u32 uRemoteClientId, u32 uSessionId,
                        SOCKADDR_IN* pRemoteAddr, SocketT* pSocket)
{
    VoipDiscPacketT DiscPacket;

    NetPrintfCode("voipconnection: sending disconnect packet to %s:%d\n",
                  SocketInAddrGetText(SocketNtohl(pRemoteAddr->sin_addr.s_addr)),
                  SocketNtohs(pRemoteAddr->sin_port));
    DiscPacket.Head = gVoipDisconnectHeader;
    VoipStoreBigEndian32(DiscPacket.aRemoteClientId, uRemoteClientId);
    VoipStoreBigEndian32(DiscPacket.aSessionId, uSessionId);
    VoipSocketSendto(pSocket, uClientId, &DiscPacket.Head, sizeof(DiscPacket),
                     pRemoteAddr, sizeof(*pRemoteAddr));
}

// voipconnection.c:368 (inlined, 0x82B3A918..0x82B3A9B8).
inline void VoipConnectionPing(VoipConnectionListT* pList, VoipConnectionT* pConnection, u32 uTick)
{
    VoipPingPacketT PingPacket;

    PingPacket.Head = gVoipPingHeader;
    VoipStoreBigEndian32(PingPacket.aRemoteClientId, pConnection->uClientId);
    pConnection->iLastSendResult = VoipSocketSendto(pList->pSocket, pList->uClientId,
                                                    &PingPacket.Head, sizeof(PingPacket),
                                                    &pConnection->SendAddr,
                                                    sizeof(pConnection->SendAddr));
    pConnection->uLastSend = uTick;
    pList->uLocalStatus &= ~0x100u;
}

}

static u32 VoipLoadBigEndian32(const u8* pBytes)
{
    return (static_cast<u32>(pBytes[0]) << 24) |
           (static_cast<u32>(pBytes[1]) << 16) |
           (static_cast<u32>(pBytes[2]) << 8) |
           static_cast<u32>(pBytes[3]);
}

// ARTIST sub_82B39380 sends the X360 connection-start datagram and records its
// timestamp/result on the connection. The fixed prefix and four local/remote
// XUID slots are the data words loaded from 0x82F84290 and the live list.
extern "C" s32 _VoipConnectionConn(VoipConnectionListT* pList,
                                                VoipConnectionT* pConnection,
                                                u32 tick)
{
    if (!pConnection->SendAddr.sin_addr.s_addr)
        return 0;

    const s32 iConnID = static_cast<s32>(
        (reinterpret_cast<u8*>(pConnection) -
         reinterpret_cast<u8*>(pList->pConnections)) / sizeof(VoipConnectionT));
    NetPrintfCode("voipconnection: [%d] sending connect packet to %s:%d\n",
                  iConnID,
                  SocketInAddrGetText(SocketNtohl(pConnection->SendAddr.sin_addr.s_addr)),
                  SocketNtohs(pConnection->SendAddr.sin_port));

    u8 packet[96];
    std::memcpy(packet, gVoipConnectionStartHeader,
                sizeof(gVoipConnectionStartHeader));
    VoipStoreBigEndian32(packet + 10, pConnection->uClientId);
    VoipStoreBigEndian32(packet + 14, pConnection->uSessionId);
    std::memcpy(packet + 24, pList->aLocalXuids, sizeof(pList->aLocalXuids));
    std::memcpy(packet + 56, pConnection->aRemoteXuids,
                sizeof(pConnection->aRemoteXuids));
    packet[88] = static_cast<u8>(pList->iLocalUserIndex);
    packet[89] = static_cast<u8>(pConnection->iLocalUserIndex);
    packet[90] = static_cast<u8>(pConnection->iRecvPackets > 0);

    s32 result = 0;
    if (pList->pSocket)
    {
        VoipStoreBigEndian32(packet + 6, pList->uClientId);
        result = SocketSendto(pList->pSocket, packet, sizeof(packet), 0,
                              &pConnection->SendAddr,
                              sizeof(pConnection->SendAddr));
    }
    pConnection->iLastSendResult = result;
    pConnection->uLastSend = tick;
    return result;
}

// ARTIST 0x82B2D2D8 compares sockaddr families and then the family-specific
// address bytes. The receive path uses this result only for equality.
static s32 VoipSocketAddressCompare(const SOCKADDR_IN* pLeft,
                                    const SOCKADDR_IN* pRight)
{
    if (pLeft->sin_family != pRight->sin_family)
        return static_cast<s32>(pLeft->sin_family) -
               static_cast<s32>(pRight->sin_family);

    const u8* pLeftBytes = reinterpret_cast<const u8*>(pLeft) + 2;
    const u8* pRightBytes = reinterpret_cast<const u8*>(pRight) + 2;
    const s32 byteCount = pLeft->sin_family == AF_INET ? 6 : 14;
    for (s32 index = 0; index < byteCount; ++index)
    {
        if (pLeftBytes[index] != pRightBytes[index])
            return static_cast<s32>(pLeftBytes[index]) -
                   static_cast<s32>(pRightBytes[index]);
    }
    return 0;
}

// ARTIST 0x82B39608 transitions a pending connection and registers its user.
static void VoipConnectionActivate(VoipConnectionListT* pList,
                                    VoipConnectionT* pConnection)
{
    s32 iConnID = static_cast<s32>(
        (reinterpret_cast<u8*>(pConnection) -
         reinterpret_cast<u8*>(pList->pConnections)) / static_cast<s32>(sizeof(VoipConnectionT)));
    NetPrintfCode("voipconnection: [%d] connection established\n", iConnID);
    pConnection->eState = VoipConnectionT::ST_ACTV;
    pConnection->bBroadband = 0;
    pConnection->uRemoteStatus = 1;
    pList->uLastVoiceData = NetTick();
    iConnID = static_cast<s32>(
        (reinterpret_cast<u8*>(pConnection) -
         reinterpret_cast<u8*>(pList->pConnections)) / static_cast<s32>(sizeof(VoipConnectionT)));
    u64 remoteXuid = 0;
    std::memcpy(&remoteXuid, VoipUserForConnection(pConnection)->data, sizeof(remoteXuid));
    NetPrintfCode("voipconnection: [%d] talking to user qwUserID=0x%08x%08x dwUserFlags=0x%08x\n",
                  iConnID, static_cast<u32>(remoteXuid >> 32),
                  static_cast<u32>(remoteXuid), 0);
    pList->pRegUserCb(VoipUserForConnection(pConnection), pList->pCbUserData, 1);
}

extern "C" s32 VoipConnectionSendQueuedPacket(VoipConnectionListT* pList,
                                               VoipConnectionT* pConnection,
                                               u32 tick, s32 bFlush)
{
    if (pConnection->uNumDataPackets != 5 && bFlush != 1 &&
        (!pConnection->uNumDataPackets ||
         static_cast<s32>(tick - pList->uLastVoiceData) < 100))
        return 0;

    pConnection->aPacketHeader[5] = static_cast<u8>(pConnection->uSendSequence);
    ++pConnection->uSendSequence;
    VoipStoreBigEndian32(pConnection->aPacketHeader + 10, pList->uSendMask);

    s32 result = 0;
    if (pConnection->bBroadband)
    {
        const s32 dataSize = 17 + 47 * pConnection->uNumDataPackets;
        if (pList->pSocket)
        {
            VoipStoreBigEndian32(pConnection->aPacketHeader + 6,
                                 pList->uClientId);
            result = SocketSendto(pList->pSocket, pConnection->aPacketHeader,
                                  dataSize, 0, &pConnection->SendAddr,
                                  sizeof(pConnection->SendAddr));
        }
    }
    else
    {
        u8 packet[68];
        std::memcpy(packet, pConnection->aPacketHeader, sizeof(packet));
        VoipStoreBigEndian32(packet + 6, pList->uClientId);
        const s32 dataSize = 18 + 10 * pConnection->uNumDataPackets;
        if (pList->pSocket)
            result = SocketSendto(pList->pSocket, packet, dataSize, 0,
                                  &pConnection->SendAddr,
                                  sizeof(pConnection->SendAddr));
    }

    pConnection->iLastSendResult = result;
    if (pList->bServer == 0)
        pConnection->uLastSend = tick;
    pConnection->uLastVoiceSend = tick;
    pList->uLocalStatus |= 0x100;
    pConnection->uNumDataPackets = 0;
    return result;
}

// ARTIST sub_82B39E10 parses one datagram for an already configured peer.
static void _VoipConnectionRecvSingle(VoipConnectionListT* pList,
                                        VoipConnectionT* pConnection,
                                        const SOCKADDR_IN* pRemoteAddr,
                                        const u8* pPacket,
                                        s32 iPacketSize)
{
    const s32 iConnID = static_cast<s32>(
        (reinterpret_cast<u8*>(pConnection) -
         reinterpret_cast<u8*>(pList->pConnections)) / sizeof(VoipConnectionT));
    const u32 uClientId = VoipLoadBigEndian32(pPacket + 6);
    const u32 uSessionId = VoipLoadBigEndian32(pPacket + 14);
    const u32 tick = NetTick();

    pConnection->iRecvPackets = static_cast<s32>(
        static_cast<u32>(pConnection->iRecvPackets) + 1);
    pConnection->iRecvData = static_cast<s32>(
        static_cast<u32>(pConnection->iRecvData) +
        static_cast<u32>(iPacketSize));

    if (pConnection->SendAddr.sin_port != pRemoteAddr->sin_port)
    {
        const u16 oldPort = pConnection->SendAddr.sin_port;
        const s32 iPortChange = pConnection->iChangePort;
        pConnection->iChangePort = static_cast<s32>(
            static_cast<u32>(pConnection->iChangePort) + 1);
        NetPrintfCode("voipsocket: [%d] port remap #%d: %d bytes from %d instead of %d\n",
                      iConnID, iPortChange, iPacketSize,
                      pRemoteAddr->sin_port, oldPort);
        pConnection->SendAddr.sin_port = pRemoteAddr->sin_port;
        pConnection->iRecvPackets = 0;
    }
    if (pConnection->SendAddr.sin_addr.s_addr == 0)
        pConnection->SendAddr.sin_addr.s_addr = pRemoteAddr->sin_addr.s_addr;

    if (std::memcmp(pPacket + 2, gVoipConnectionStartHeader + 2, 3) == 0)
    {
        NetPrintfCode("voipconnection: [%d] received conn packet bConnected=%d eState=%d uClientId=0x%08x, uSessionId=0x%08x\n",
                      iConnID, pPacket[0x5a], pConnection->eState,
                      uClientId, uSessionId);
        if (uSessionId == pConnection->uSessionId)
        {
            std::memcpy(pConnection->aRemoteXuids, pPacket + 0x18,
                        sizeof(pConnection->aRemoteXuids));
            pConnection->iLocalUserIndex = static_cast<s8>(pPacket[0x58]);
            if (pPacket[0x5a] != 0 && pConnection->eState == 1)
                VoipConnectionActivate(pList, pConnection);
            pConnection->uLastRecv = tick;
        }
        else
        {
            NetPrintfCode("voipconnection: [%d] ignoring conn packet with sessionId=0x%08x (expecting sessionId=0x%08x)\n",
                          iConnID, uSessionId, pConnection->uSessionId);
        }
        return;
    }

    if (std::memcmp(pPacket + 2, gVoipPingHeader.aType, sizeof(gVoipPingHeader.aType)) == 0)
    {
        if (pConnection->eState == 1)
            VoipConnectionActivate(pList, pConnection);
        pConnection->uLastRecv = tick;
        pConnection->uRemoteStatus = (pConnection->uRemoteStatus & ~0x6u) | 0x4u;
        return;
    }

    if (std::memcmp(pPacket + 2, gVoipConnectionVoiceHeader + 2, 3) == 0)
    {
        if (pConnection->eState == 1)
            VoipConnectionActivate(pList, pConnection);
        pConnection->uLastRecv = tick;
        pConnection->uRemoteStatus |= 0xe;
        const u32 bit = 1u << (static_cast<u32>(iConnID) & 31);
        if (pList->uRecvMask & bit)
            pList->pVoiceCb(VoipUserForConnection(pConnection),
                            reinterpret_cast<VoipPacketT*>(
                                const_cast<u8*>(pPacket)),
                            pList->pCbUserData);
        return;
    }

    if (std::memcmp(pPacket + 2, gVoipDisconnectHeader.aType, 3) == 0)
    {
        if (uSessionId == pConnection->uSessionId)
        {
            NetPrintfCode("voipconnection: [%d] remote peer 0x%08x has disconnected\n",
                          iConnID, uClientId);
            VoipConnectionStop(pList, iConnID);
        }
        else
        {
            NetPrintfCode("voipconnection: [%d] ignoring disc packet with sessionId=0x%08x (expecting sessionId=0x%08x)\n",
                          iConnID, uSessionId, pConnection->uSessionId);
        }
        return;
    }

    NetPrintfCode("voipconnection: [%d] received unknown packet type 0x%02x%02x%02x\n",
                  iConnID, pPacket[2], pPacket[3], pPacket[4]);
}

// ARTIST 0x82B3A190 matches an unsolicited connection packet to a configured
// remote user before handing it to the same per-peer parser.
static void _VoipConnectionMatch(VoipConnectionListT* pList,
                                          const SOCKADDR_IN* pRemoteAddr,
                                          const u8* pPacket,
                                          s32 iPacketSize)
{
    const u32 uClientId = VoipLoadBigEndian32(pPacket + 6);
    const u32 uSessionId = VoipLoadBigEndian32(pPacket + 14);
    const s32 iUserIndex = static_cast<s8>(pPacket[0x58]);
    const u8* pSelectedXuid = pPacket + (iUserIndex + 3) * 8;
    s32 iConnID = 0;

    for (; iConnID < pList->iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pList->pConnections[iConnID];
        if (std::memcmp(pSelectedXuid, pConnection->aRemoteXuids,
                        sizeof(u64)) == 0 &&
            pConnection->uSessionId == uSessionId)
            break;
    }

    if (iConnID < pList->iMaxConnections)
    {
        VoipConnectionT* pConnection = &pList->pConnections[iConnID];
        std::memcpy(&pConnection->SendAddr, pRemoteAddr, sizeof(pConnection->SendAddr));
        pConnection->uClientId = uClientId;
        VoipUserT* pRemoteUser = VoipUserForConnection(pConnection);
        u64 remoteXuid = 0;
        std::memcpy(&remoteXuid, pRemoteUser->data, sizeof(remoteXuid));
        const u16 remotePort = SocketNtohs(pRemoteAddr->sin_port);
        const u32 remoteAddress = SocketNtohl(pRemoteAddr->sin_addr.s_addr);
        NetPrintfCode("voipconnection: [%d] setting up connection to user 0x%08x%08x (addr=%s:%d, clientId=0x%08x)\n",
                      iConnID, static_cast<u32>(remoteXuid >> 32),
                      static_cast<u32>(remoteXuid),
                      SocketInAddrGetText(remoteAddress), remotePort, uClientId);
        _VoipConnectionRecvSingle(pList, pConnection, pRemoteAddr,
                                    pPacket, iPacketSize);
    }
    else
    {
        u64 remoteXuid = 0;
        std::memcpy(&remoteXuid, pSelectedXuid, sizeof(remoteXuid));
        NetPrintfCode("voipconnection: received conn packet from unconnected user 0x%08x%08x\n",
                      static_cast<u32>(remoteXuid >> 32),
                      static_cast<u32>(remoteXuid));
    }
}

extern "C" s32 VoipConnectionReceivePackets(VoipConnectionListT* pList)
{
    if (!pList->pSocket)
        return 0;

    SOCKADDR_IN remoteAddr;
    s32 addressLength = sizeof(remoteAddr);
    u8 packet[0xfc];
    const s32 packetSize = SocketRecvfrom(pList->pSocket, packet,
                                           sizeof(packet), 0, &remoteAddr,
                                           &addressLength);
    if (packetSize <= 0)
        return packetSize;

    const u32 uClientId = VoipLoadBigEndian32(packet + 6);
    s32 iConnID = 0;
    for (; iConnID < pList->iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pList->pConnections[iConnID];
        if (pList->uClientId != 0)
        {
            if (pConnection->uClientId == uClientId)
                break;
        }
        else if (VoipSocketAddressCompare(&remoteAddr,
                                         &pConnection->SendAddr) == 0)
            break;
    }

    if (iConnID < pList->iMaxConnections)
    {
        _VoipConnectionRecvSingle(pList, &pList->pConnections[iConnID],
                                    &remoteAddr, packet, packetSize);
    }
    else if (std::memcmp(packet + 2, gVoipConnectionStartHeader + 2, 3) == 0)
    {
        _VoipConnectionMatch(pList, &remoteAddr, packet, packetSize);
    }
    else if (std::memcmp(packet + 2, gVoipDisconnectHeader.aType, 3) != 0)
    {
        NetPrintfCode("voipconnection: ignoring %c%c%c packet from clientId=0x%08x\n",
                      packet[2], packet[3], packet[4], uClientId);
    }
    return packetSize;
}

namespace
{
s32 VoipConnectionSocketCallback(SocketT*, s32, void* pData)
{
    VoipConnectionListT* pList = static_cast<VoipConnectionListT*>(pData);
    if (NetCritTry(&pList->NetCrit))
    {
        VoipConnectionReceivePackets(pList);
        NetCritLeave(&pList->NetCrit);
    }
    else
        NetPrintfCode("voipconnection: could not acquire connectionlist critical section\n");
    return 0;
}

void _VoipConnectionStop(VoipConnectionListT* pList,
                             VoipConnectionT* pConnection, s32 iConnID)
{
    NetCritEnter(&pList->NetCrit);
    if (pConnection->eState != 0)
    {
        const u16 remotePort = SocketNtohs(pConnection->SendAddr.sin_port);
        const u32 remoteAddress = SocketNtohl(pConnection->SendAddr.sin_addr.s_addr);
        NetPrintfCode("voipconnection: [%d] disconnecting from %s:%d\n",
                      iConnID, SocketInAddrGetText(remoteAddress), remotePort);

        VoipConnectionDisc(pList->uClientId, pConnection->uClientId, pConnection->uSessionId,
                           &pConnection->SendAddr, pList->pSocket);

        pConnection->eState = VoipConnectionT::ST_DISC;
        pList->pRegUserCb(VoipUserForConnection(pConnection), pList->pCbUserData, 0);
        std::memset(pConnection, 0, sizeof(*pConnection));
        pConnection->uRemoteStatus = 0x80;
        pList->uLocalStatus &= ~0x100u;
    }
    NetCritLeave(&pList->NetCrit);
}
}

// voipconnection.c:951 (locals uHi, uLo, uMask :952); ARTIST 0x82B39908 shifts with a plain slw.
extern "C" u32 VoipConnectionRemoveConnFromMask(u32 uSrcMask, u32 uConnId)
{
    u32 uHi;
    u32 uLo;
    u32 uMask;

    uMask = (1u << uConnId) - 1;
    uHi = (uSrcMask >> 1) & ~uMask;
    uLo = uSrcMask & uMask;
    return uHi | uLo;
}

extern "C" s32 VoipConnectionStartup(VoipConnectionListT* pList,
                                      VoipUserT* pLocalUser,
                                      s32 iMaxPeers)
{
    const u32 allocationSize = 368u * static_cast<u32>(iMaxPeers);
    pList->pConnections = static_cast<VoipConnectionT*>(
        DirtyMemAlloc(static_cast<s32>(allocationSize), kVoipMemModule,
                      VoipMemGroupQuery()));
    if (!pList->pConnections)
    {
        NetPrintfCode("voipconnection: error, unable to allocate connectionlist\n");
        return -1;
    }

    std::memset(pList->pConnections, 0, allocationSize);
    pList->aLocalXuids[0] = *reinterpret_cast<const u64*>(pLocalUser->data);
    NetCritInit(&pList->NetCrit, "voipconnection");
    pList->iMaxConnections = iMaxPeers;
    pList->iDataTimeout = 15000;
    // ARTIST 0x82B399B8 shifts with a plain slw; DWARF lists no local for the mask.
    pList->uSendMask = pList->uRecvMask = (1u << iMaxPeers) - 1;
    return 0;
}

extern "C" void VoipConnectionSetCallbacks(VoipConnectionListT* pList,
                                            VoipConnectRecvVoiceCbT* pVoiceCb,
                                            VoipConnectRegUserCbT* pRegUserCb,
                                            void* pUserData)
{
    pList->pRegUserCb = pRegUserCb;
    pList->pVoiceCb = pVoiceCb;
    pList->pCbUserData = pUserData;
}

extern "C" void VoipConnectionShutdown(VoipConnectionListT* pList)
{
    DirtyMemFree(pList->pConnections, kVoipMemModule, VoipMemGroupQuery());
    if (pList->pSocket)
        SocketClose(pList->pSocket);
    NetCritKill(&pList->NetCrit);
    std::memset(pList, 0, 0x90);
}

extern "C" s32 VoipConnectionAllocate(VoipConnectionListT* pList)
{
    for (s32 iConnID = 0; iConnID < pList->iMaxConnections; ++iConnID)
    {
        if (pList->pConnections[iConnID].eState == 0)
            return iConnID;
    }
    NetPrintfCode("voipconnection: error, could not allocate a connection\n");
    return -1;
}

extern "C" s32 VoipConnectionStart(VoipConnectionListT* pList, s32 iConnID,
                                    VoipUserT* pRemoteUser, u32 uAddress,
                                    u32 uConnPort, u32 uBindPort,
                                    u32 uClientId, u32 uSessionId)
{
    if (!pList->pSocket)
    {
        pList->pSocket = SocketOpen(AF_INET, SOCK_DGRAM, 254);
        if (!pList->pSocket)
        {
            NetPrintfCode("voipconnection: error creating socket\n");
            return -1;
        }

        SOCKADDR_IN bindAddress;
        std::memset(&bindAddress, 0, sizeof(bindAddress));
        bindAddress.sin_family = AF_INET;
        bindAddress.sin_port = static_cast<u16>(uBindPort);
        s32 bindResult = SocketBind(pList->pSocket, &bindAddress,
                                    sizeof(bindAddress));
        if (bindResult != 0)
        {
            NetPrintfCode("voipconnection: error %d binding socket to port %d, trying random\n",
                          bindResult, uBindPort);
            bindAddress.sin_port = 0;
            bindResult = SocketBind(pList->pSocket, &bindAddress,
                                    sizeof(bindAddress));
            if (bindResult != 0)
            {
                NetPrintfCode("voipconnection: error %d binding socket\n", bindResult);
                SocketClose(pList->pSocket);
                pList->pSocket = 0;
                return -1;
            }
        }
        SocketInfo(pList->pSocket, 0x62696e64, 0, &bindAddress,
                   sizeof(bindAddress));
        uBindPort = SocketNtohs(bindAddress.sin_port);
        NetPrintfCode("voipconnection: bound socket to port %d\n", uBindPort);
        pList->uBindPort = static_cast<s32>(uBindPort);
        SocketCallback(pList->pSocket, 2, 5000, pList,
                       VoipConnectionSocketCallback);
    }

    if (uBindPort != static_cast<u32>(pList->uBindPort))
    {
        NetPrintfCode("voipconnection: error, only one global bind port is currently supported\n");
        return -2;
    }

    VoipConnectionT* pConnection = &pList->pConnections[iConnID];
    std::memset(pConnection, 0, sizeof(*pConnection));
    pConnection->eState = VoipConnectionT::ST_CONN;
    pConnection->SendAddr.sin_family = AF_INET;
    pConnection->SendAddr.sin_port = SocketHtons(static_cast<u16>(uConnPort));
    pConnection->SendAddr.sin_addr.s_addr = SocketHtonl(uAddress);
    pConnection->uClientId = uClientId;
    pConnection->uSessionId = uSessionId;
    pConnection->uRemoteStatus = 0;
    pConnection->uLastRecv = NetTick();
    if (pRemoteUser)
        std::memcpy(&pConnection->aRemoteXuids[0], pRemoteUser->data,
                    sizeof(u64));
    std::memcpy(pConnection->aPacketHeader, gVoipConnectionVoiceHeader,
                sizeof(gVoipConnectionVoiceHeader));

    const u32 bit = 1u << (static_cast<u32>(iConnID) & 31);
    pList->uSendMask |= bit;
    pList->uRecvMask |= bit;
    const u64 xuid = pConnection->aRemoteXuids[0];
    NetPrintfCode("voipconnection: [%d] connecting to user=0x%08x%08x %s:%d clientId=0x%08x\n",
                  iConnID, static_cast<u32>(xuid >> 32), static_cast<u32>(xuid),
                  SocketInAddrGetText(SocketNtohl(pConnection->SendAddr.sin_addr.s_addr)),
                  SocketNtohs(pConnection->SendAddr.sin_port), uClientId);
    return 0;
}

// ARTIST 82B28E70 calls this for state updates, with no result consumer.
// DecFIGS voipconnection.c:1194 corroborates the void declaration.
extern "C" void VoipConnectionUpdate(VoipConnectionListT* pList)
{
    s32 iConnID;
    s32 iNumConnections;

    NetCritEnter(&pList->NetCrit);
    while (VoipConnectionReceivePackets(pList) > 0)
    {
    }

    for (iConnID = 0, iNumConnections = 0; iConnID < pList->iMaxConnections; ++iConnID)
        if (pList->pConnections[iConnID].eState != 0)
            ++iNumConnections;
    if (iNumConnections == 0 && pList->pSocket)
    {
        NetPrintfCode("voipconnection: stopped last connection, destroying socket\n");
        SocketClose(pList->pSocket);
        pList->pSocket = 0;
    }
    NetCritLeave(&pList->NetCrit);

    pList->uRecvVoice = 0;
    const u32 uTick = NetTick();
    for (iConnID = 0; iConnID < pList->iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pList->pConnections[iConnID];
        if (pConnection->eState == 0)
            continue;

        if (uTick - pConnection->uLastSend > 500)
        {
            if (pConnection->eState == 1)
                _VoipConnectionConn(pList, pConnection, uTick);
            else
                VoipConnectionPing(pList, pConnection, uTick);
        }
        VoipConnectionSendQueuedPacket(pList, pConnection, uTick, 0);

        const s32 iTimeout = pConnection->eState == 2 ? pList->iDataTimeout : 10000;
        if (static_cast<s32>(uTick - pConnection->uLastRecv) > iTimeout)
        {
            NetPrintfCode("voipconnection: [%d] timing out connection due to inactivity\n",
                          iConnID);
            VoipConnectionStop(pList, iConnID);
        }
        if (pConnection->iLastSendResult == -5)
        {
            NetPrintfCode("voipconnection: [%d] closing connection due to error %d\n",
                          iConnID, -5);
            VoipConnectionStop(pList, iConnID);
        }
        pList->uRecvVoice |= (pConnection->uRemoteStatus & 2) ? (1u << iConnID) : 0;
    }
}

// DecFIGS voipconnection.c:226 declares no return value. ARTIST callers
// 82B29274, 82B293A0, 82B3A160, 82B3AA0C and 82B3AA34 discard r3.
extern "C" void VoipConnectionStop(VoipConnectionListT* pList, s32 iConnID)
{
    if (iConnID == -2)
    {
        for (s32 index = 0; index < pList->iMaxConnections; ++index)
            _VoipConnectionStop(pList, &pList->pConnections[index], index);
    }
    else if (iConnID < 0 || iConnID >= pList->iMaxConnections)
        NetPrintfCode("voipconnection: disconnect with iConnID=%d is invalid\n",
                      iConnID);
    else
        _VoipConnectionStop(pList, &pList->pConnections[iConnID], iConnID);
}

extern "C" void VoipConnectionRemove(VoipConnectionListT* pList, s32 iConnID)
{
    if (iConnID >= 0 && iConnID < pList->iMaxConnections)
    {
        if (iConnID != pList->iMaxConnections - 1)
        {
            VoipConnectionT* pConnection = &pList->pConnections[iConnID];
            const s32 iConnectionsToMove = pList->iMaxConnections - iConnID - 1;
            VoipConnectionSetRecvMask(pList, pList->uRecvMask & ~(1u << iConnID));
            NetPrintfCode("voipconnection: removing connId %d from list\n", iConnID);
            std::memmove(pConnection, pConnection + 1,
                         sizeof(VoipConnectionT) * static_cast<usize>(iConnectionsToMove));
            NetPrintfCode("voipconnection: flags pre-update:  send=0x%08x recv=0x%08x, rvoice=0x%08x\n",
                          pList->uSendMask, pList->uRecvMask, pList->uRecvVoice);
            pList->uSendMask = VoipConnectionRemoveConnFromMask(pList->uSendMask, iConnID);
            pList->uRecvMask = VoipConnectionRemoveConnFromMask(pList->uRecvMask, iConnID);
            pList->uRecvVoice = VoipConnectionRemoveConnFromMask(pList->uRecvVoice, iConnID);
            NetPrintfCode("voipconnection: flags post-update: send=0x%08x recv=0x%08x, rvoice=0x%08x\n",
                          pList->uSendMask, pList->uRecvMask, pList->uRecvVoice);
        }
    }
    else
        NetPrintfCode("voipconnection: removal with iConnID=%d is invalid\n", iConnID);
}

extern "C" s32 VoipConnectionSend(VoipConnectionListT* pList,
                                   const void* pData, s32 iDataSize)
{
    const u32 tick = NetTick();
    s32 result = 0;
    for (s32 iConnID = 0; iConnID < pList->iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pList->pConnections[iConnID];
        const u32 bit = 1u << (static_cast<u32>(iConnID) & 31);
        if (pConnection->eState != 2 || !(pList->uSendMask & bit))
            continue;

        pConnection->bBroadband = (iDataSize == 47);
        if (pConnection->uNumDataPackets < 5)
        {
            u8* pVoice = reinterpret_cast<u8*>(pConnection->aPacketHeader);
            pVoice += 17 + pConnection->uNumDataPackets * iDataSize;
            std::memcpy(pVoice, pData, static_cast<usize>(iDataSize));
            ++pConnection->uNumDataPackets;
            pList->uLastVoiceData = tick;
        }
        if (pConnection->uNumDataPackets == 5)
            result = VoipConnectionSendQueuedPacket(pList, pConnection, tick, 0);
        if (pList->bServer == 1)
            break;
    }
    return result;
}

extern "C" s32 VoipConnectionFlush(VoipConnectionListT* pList, s32 iConnID)
{
    VoipConnectionT* pConnection = &pList->pConnections[iConnID];
    s32 iNumPackets = pConnection->uNumDataPackets;
    if (pConnection->eState == 2 && (pList->uSendMask & (1u << iConnID)) && iNumPackets > 0)
        VoipConnectionSendQueuedPacket(pList, pConnection, NetTick(), 1);
    else
        iNumPackets = 0;
    return iNumPackets;
}

// ARTIST 0x82B39CB8 leaves r3 untouched when the mask is unchanged.
extern "C" void VoipConnectionSetSendMask(VoipConnectionListT* pList, u32 uSendMask)
{
    if (pList->uSendMask != uSendMask)
    {
        NetPrintfCode("voipconnection: updating send mask to 0x%08x\n", uSendMask);
        pList->uSendMask = uSendMask;
    }
}

// Returns nothing: ARTIST 0x82B39E04 goes straight to the epilogue.
extern "C" void VoipConnectionSetRecvMask(VoipConnectionListT* pList,
                                           u32 uRecvMask)
{
    if (pList->uRecvMask == uRecvMask)
        return;

    for (s32 iConnID = 0; iConnID < pList->iMaxConnections; ++iConnID)
    {
        const u32 bit = 1u << iConnID;
        if (!((pList->uRecvMask ^ uRecvMask) & bit))
            continue;

        const u8 uRegister = (uRecvMask & bit) != 0;
        VoipConnectionT* pConnection = &pList->pConnections[iConnID];
        if (pConnection->eState == 1 && uRegister == 1)
        {
            NetPrintfCode("voipconnection: [%d] setrecvmask skip register during connect\n",
                          static_cast<s32>(pConnection - pList->pConnections));
            continue;
        }
        if (pConnection->eState == 0 && uRegister)
        {
            uRecvMask &= ~bit;
            continue;
        }
        pList->pRegUserCb(VoipUserForConnection(pConnection), pList->pCbUserData,
                          uRegister);
    }

    NetPrintfCode("voipconnection: updating recv mask to 0x%08x\n", uRecvMask);
    pList->uRecvMask = uRecvMask;
}
