// DirtySDK 5.5.3 core/source/voip/voipconnection.c, a C file as DWARF has it: the peer connection list, its packets and
// socket (ARTIST 0x82B39380..0x82B3AB88). The static functions carry their DWARF names, locals and order.

#include "voip_x360_internal.h"
#include "dirtynet.h"

s32 SockaddrCompare(const struct sockaddr* pAddr1, const struct sockaddr* pAddr2);

// voippacket.h, in the X360 form (sizes from ARTIST: 96, 14 and 18 bytes).
typedef struct VoipConnPacketT
{
    VoipPacketHeadT Head;
    u8 aRemoteClientId[4];
    u8 aSessionId[4];
    u8 _pad12[6];
    u64 aLocalXuids[4];
    u64 aRemoteXuids[4];
    s8 iLocalUserIndex;
    s8 iRemoteUserIndex;
    u8 bConnected;
} VoipConnPacketT;

typedef struct VoipPingPacketT
{
    VoipPacketHeadT Head;
    u8 aRemoteClientId[4];
} VoipPingPacketT;

typedef struct VoipDiscPacketT
{
    VoipPacketHeadT Head;
    u8 aRemoteClientId[4];
    u8 aSessionId[4];
} VoipDiscPacketT;

// The packet of 10-byte voice frames, cut from the queued one (ARTIST 0x82B39748 copies its 68 bytes).
typedef struct VoipMicrPacketT
{
    VoipPacketHeadT Head;
    u8 aSendMask[4];
    u8 _pad0E[2];
    u8 uNumPackets;
    u8 aData[5 * 10];
} VoipMicrPacketT;

CGS_STATIC_ASSERT((sizeof(VoipConnPacketT) == 96), "X360 connect packet size");
CGS_STATIC_ASSERT((sizeof(VoipPingPacketT) == 14), "X360 ping packet size");
CGS_STATIC_ASSERT((sizeof(VoipDiscPacketT) == 18), "X360 disconnect packet size");
CGS_STATIC_ASSERT((sizeof(VoipMicrPacketT) == 68), "X360 voice packet size");

// voipconnection.c:63..72 (ARTIST 0x82F84290, 0x82F8429C, 0x82F842A8, 0x82F842B4).
static VoipPacketHeadT Voip_ConnPacket = { sizeof(VoipConnPacketT) - 2, { 'C', 'O', 'c' }, 0, { 0, 0, 0, 0 } };
static VoipPacketHeadT Voip_DiscPacket = { sizeof(VoipPacketHeadT) - 2, { 'D', 'S', 'C' }, 0, { 0, 0, 0, 0 } };
static VoipPacketHeadT Voip_PingPacket = { sizeof(VoipPacketHeadT) - 2, { 'P', 'N', 'G' }, 0, { 0, 0, 0, 0 } };
static VoipPacketHeadT Voip_MicrPacket = { sizeof(VoipPacketHeadT) - 2, { 'M', 'I', 'C' }, 0, { 0, 0, 0, 0 } };

// The halves of a XUID, for the texts that print one. ARTIST shows two small functions: each half is an inlined call, worked out
// before the calls that read the address (0x82B3A2BC..0x82B3A2CC, 0x82B3A7C8..0x82B3A7D8). No build has their names.
static u32 _VoipXuidHigh(u64 Xuid)
{
    return (u32)(Xuid >> 32);
}
static u32 _VoipXuidLow(u64 Xuid)
{
    return (u32)Xuid;
}
// voipconnection.c:93
static u32 _VoipDecodeU32(const u8* pValue)
{
    u32 uValue;

    uValue = pValue[0] << 24;
    uValue |= pValue[1] << 16;
    uValue |= pValue[2] << 8;
    uValue |= pValue[3];
    return uValue;
}
// voipconnection.c:118
static void _VoipEncodeU32(u8* pValue, u32 uValue)
{
    pValue[0] = (u8)(uValue >> 24);
    pValue[1] = (u8)(uValue >> 16);
    pValue[2] = (u8)(uValue >> 8);
    pValue[3] = (u8)uValue;
}
// voipconnection.c:223
static s32 _VoipSocketSendto(SocketT* pSocket, u32 uClientId, VoipPacketHeadT* pBuf, s32 iLen, s32 iFlags, SOCKADDR_IN* pTo, s32 iToLen)
{
    if (pSocket == 0)
    {
        return 0;
    }
    _VoipEncodeU32(pBuf->aClientId, uClientId);
    return SocketSendto(pSocket, pBuf, iLen, iFlags, pTo, iToLen);
}
// ARTIST 0x82B39380 (voipconnection.c:255)
static void _VoipConnectionConn(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection, u32 uTick)
{
    VoipConnPacketT ConnPacket;

    if (pConnection->SendAddr.sin_addr.s_addr == 0)
    {
        return;
    }
    NetPrintf(("voipconnection: [%d] sending connect packet to %s:%d\n", pConnection - pConnectionlist->pConnections,
        SocketInAddrGetText(SocketNtohl(pConnection->SendAddr.sin_addr.s_addr)), SocketNtohs(pConnection->SendAddr.sin_port)));

    memcpy(&ConnPacket.Head, &Voip_ConnPacket, sizeof(ConnPacket.Head));
    _VoipEncodeU32(ConnPacket.aRemoteClientId, pConnection->uClientId);
    _VoipEncodeU32(ConnPacket.aSessionId, pConnection->uSessionId);
    memcpy(ConnPacket.aLocalXuids, pConnectionlist->aLocalXuids, sizeof(ConnPacket.aLocalXuids));
    memcpy(ConnPacket.aRemoteXuids, pConnection->aRemoteXuids, sizeof(ConnPacket.aRemoteXuids));
    ConnPacket.iLocalUserIndex = (s8)pConnectionlist->iLocalUserIndex;
    ConnPacket.iRemoteUserIndex = (s8)pConnection->iLocalUserIndex;
    ConnPacket.bConnected = (pConnection->iRecvPackets > 0) ? 1 : 0;

    pConnection->iLastSendResult = _VoipSocketSendto(pConnectionlist->pSocket, pConnectionlist->uClientId, &ConnPacket.Head, sizeof(ConnPacket), 0,
        &pConnection->SendAddr, sizeof(pConnection->SendAddr));
    pConnection->uLastSend = uTick;
}
// ARTIST 0x82B39510 (voipconnection.c:298)
static void _VoipConnectionDisc(u32 uClientId, u32 uRemoteClientId, u32 uSessionId, SOCKADDR_IN* pRemoteAddr, SocketT* pSocket)
{
    VoipDiscPacketT DiscPacket;

    NetPrintf(("voipconnection: sending disconnect packet to %s:%d\n", SocketInAddrGetText(SocketNtohl(pRemoteAddr->sin_addr.s_addr)),
        SocketNtohs(pRemoteAddr->sin_port)));

    memcpy(&DiscPacket.Head, &Voip_DiscPacket, sizeof(DiscPacket.Head));
    _VoipEncodeU32(DiscPacket.aRemoteClientId, uRemoteClientId);
    _VoipEncodeU32(DiscPacket.aSessionId, uSessionId);
    _VoipSocketSendto(pSocket, uClientId, &DiscPacket.Head, sizeof(DiscPacket), 0, pRemoteAddr, sizeof(*pRemoteAddr));
}
// ARTIST 0x82B39608 (voipconnection.c:333, _VoipConnectionInit): the first packet of a peer opens the connection.
static void VoipConnectionActivate(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection)
{
    NetPrintf(("voipconnection: [%d] connection established\n", pConnection - pConnectionlist->pConnections));
    pConnection->eState = ST_ACTV;
    pConnection->bBroadband = 0;
    pConnection->uRemoteStatus = 1;
    pConnectionlist->uLastVoiceData = NetTick();
    NetPrintf(("voipconnection: [%d] talking to user qwUserID=0x%08x%08x dwUserFlags=0x%08x\n", pConnection - pConnectionlist->pConnections,
        _VoipXuidHigh(*(u64*)VoipUserForConnection(pConnection)), _VoipXuidLow(*(u64*)VoipUserForConnection(pConnection)), 0));
    pConnectionlist->pRegUserCb(VoipUserForConnection(pConnection), pConnectionlist->pCbUserData, 1);
}
// voipconnection.c:368, inlined at ARTIST 0x82B3A918
static void _VoipConnectionPing(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection, u32 uTick)
{
    VoipPingPacketT PingPacket;

    memcpy(&PingPacket.Head, &Voip_PingPacket, sizeof(PingPacket.Head));
    _VoipEncodeU32(PingPacket.aRemoteClientId, pConnection->uClientId);
    pConnection->iLastSendResult = _VoipSocketSendto(pConnectionlist->pSocket, pConnectionlist->uClientId, &PingPacket.Head, sizeof(PingPacket), 0,
        &pConnection->SendAddr, sizeof(pConnection->SendAddr));
    pConnection->uLastSend = uTick;
    pConnectionlist->uLocalStatus &= ~0x100;
}
// ARTIST 0x82B396C0 (voipconnection.c:408): send the queued voice when the packet is full, old enough or flushed.
static void _VoipConnectionSendSingle(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection, u32 uTick, u32 bFlush)
{
    VoipPacketT* pPacket = &pConnection->VoipPacket;

    if ((pPacket->uNumPackets == 5) || (bFlush == 1) || ((pPacket->uNumPackets > 0) && ((s32)(uTick - pConnectionlist->uLastVoiceData) >= 100)))
    {
        pConnection->VoipPacket.Head.uSeqn = (u8)pConnection->uSendSequence++;
        _VoipEncodeU32(pConnection->VoipPacket.aSendMask, pConnectionlist->uSendMask);

        if (!pConnection->bBroadband)
        {
            VoipMicrPacketT MicrPacket;

            memcpy(&MicrPacket, pPacket, sizeof(MicrPacket));
            MicrPacket.uNumPackets = pPacket->uNumPackets;
            pConnection->iLastSendResult = _VoipSocketSendto(pConnectionlist->pSocket, pConnectionlist->uClientId, &MicrPacket.Head,
                sizeof(MicrPacket) - sizeof(MicrPacket.aData) + (pPacket->uNumPackets * 10), 0, &pConnection->SendAddr, sizeof(pConnection->SendAddr));
        }
        else
        {
            pConnection->iLastSendResult = _VoipSocketSendto(pConnectionlist->pSocket, pConnectionlist->uClientId, &pPacket->Head,
                sizeof(*pPacket) - sizeof(pPacket->aData) + (pPacket->uNumPackets * 47), 0, &pConnection->SendAddr, sizeof(pConnection->SendAddr));
        }

        if (!pConnectionlist->bServer)
        {
            pConnection->uLastSend = uTick;
        }
        pConnection->uLastVoiceSend = uTick;
        pConnectionlist->uLocalStatus |= 0x100;
        pPacket->uNumPackets = 0;
    }
}
// ARTIST 0x82B39E10 (voipconnection.c:502): handle one packet of a known peer.
static void _VoipConnectionRecvSingle(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection, SOCKADDR_IN* pRemoteAddr, VoipPacketT* pPacket, s32 iSize)
{
    s32 iConnID = pConnection - pConnectionlist->pConnections;
    u32 uClientId = _VoipDecodeU32(pPacket->Head.aClientId);
    u32 uTick = NetTick();

    pConnection->iRecvPackets += 1;
    pConnection->iRecvData += iSize;

    if (pConnection->SendAddr.sin_port != pRemoteAddr->sin_port)
    {
        NetPrintf(("voipsocket: [%d] port remap #%d: %d bytes from %d instead of %d\n", iConnID, pConnection->iChangePort++, iSize,
            pRemoteAddr->sin_port, pConnection->SendAddr.sin_port));
        pConnection->SendAddr.sin_port = pRemoteAddr->sin_port;
        pConnection->iRecvPackets = 0;
    }
    if (pConnection->SendAddr.sin_addr.s_addr == 0)
    {
        pConnection->SendAddr.sin_addr.s_addr = pRemoteAddr->sin_addr.s_addr;
    }

    if (memcmp(pPacket->Head.aType, Voip_ConnPacket.aType, sizeof(pPacket->Head.aType)) == 0)
    {
        VoipConnPacketT* pConnPacket = (VoipConnPacketT*)pPacket;
        u32 uSessionId = _VoipDecodeU32(pConnPacket->aSessionId);

        NetPrintf(("voipconnection: [%d] received conn packet bConnected=%d eState=%d uClientId=0x%08x, uSessionId=0x%08x\n",
            iConnID, pConnPacket->bConnected, pConnection->eState, uClientId, uSessionId));
        if (uSessionId == pConnection->uSessionId)
        {
            memcpy(pConnection->aRemoteXuids, pConnPacket->aLocalXuids, sizeof(pConnection->aRemoteXuids));
            pConnection->iLocalUserIndex = pConnPacket->iLocalUserIndex;
            if (pConnPacket->bConnected && (pConnection->eState == ST_CONN))
            {
                VoipConnectionActivate(pConnectionlist, pConnection);
            }
            pConnection->uLastRecv = uTick;
        }
        else
        {
            NetPrintf(("voipconnection: [%d] ignoring conn packet with sessionId=0x%08x (expecting sessionId=0x%08x)\n",
                iConnID, uSessionId, pConnection->uSessionId));
        }
    }
    else if (memcmp(pPacket->Head.aType, Voip_PingPacket.aType, sizeof(pPacket->Head.aType)) == 0)
    {
        if (pConnection->eState == ST_CONN)
        {
            VoipConnectionActivate(pConnectionlist, pConnection);
        }
        pConnection->uRemoteStatus &= ~2;
        pConnection->uRemoteStatus |= 4;
        pConnection->uLastRecv = uTick;
    }
    else if (memcmp(pPacket->Head.aType, Voip_MicrPacket.aType, sizeof(pPacket->Head.aType)) == 0)
    {
        if (pConnection->eState == ST_CONN)
        {
            VoipConnectionActivate(pConnectionlist, pConnection);
        }
        pConnection->uRemoteStatus |= 0xe;
        pConnection->uLastRecv = uTick;
        if (pConnectionlist->uRecvMask & (1 << iConnID))
        {
            pConnectionlist->pVoiceCb(VoipUserForConnection(pConnection), pPacket, pConnectionlist->pCbUserData);
        }
    }
    else if (memcmp(pPacket->Head.aType, Voip_DiscPacket.aType, sizeof(pPacket->Head.aType)) == 0)
    {
        VoipDiscPacketT* pDiscPacket = (VoipDiscPacketT*)pPacket;
        u32 uSessionId = _VoipDecodeU32(pDiscPacket->aSessionId);

        if (uSessionId == pConnection->uSessionId)
        {
            NetPrintf(("voipconnection: [%d] remote peer 0x%08x has disconnected\n", iConnID, uClientId));
            VoipConnectionStop(pConnectionlist, iConnID);
        }
        else
        {
            NetPrintf(("voipconnection: [%d] ignoring disc packet with sessionId=0x%08x (expecting sessionId=0x%08x)\n",
                iConnID, uSessionId, pConnection->uSessionId));
        }
    }
    else
    {
        NetPrintf(("voipconnection: [%d] received unknown packet type 0x%02x%02x%02x\n",
            iConnID, pPacket->Head.aType[0], pPacket->Head.aType[1], pPacket->Head.aType[2]));
    }
}
// voipconnection.c:653, inlined in VoipConnectionUpdate
static u32 _VoipConnectionUpdateSingle(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection, s32 iConnId, u32 uTick)
{
    s32 iTimeout;

    if (pConnection->eState == ST_DISC)
    {
        return 0;
    }
    if (uTick - pConnection->uLastSend > 500)
    {
        if (pConnection->eState == ST_CONN)
        {
            _VoipConnectionConn(pConnectionlist, pConnection, uTick);
        }
        else
        {
            _VoipConnectionPing(pConnectionlist, pConnection, uTick);
        }
    }
    _VoipConnectionSendSingle(pConnectionlist, pConnection, uTick, 0);

    iTimeout = (pConnection->eState == ST_ACTV) ? pConnectionlist->iDataTimeout : 10000;
    if ((s32)(uTick - pConnection->uLastRecv) > iTimeout)
    {
        NetPrintf(("voipconnection: [%d] timing out connection due to inactivity\n", iConnId));
        VoipConnectionStop(pConnectionlist, iConnId);
    }
    if (pConnection->iLastSendResult == -5)
    {
        NetPrintf(("voipconnection: [%d] closing connection due to error %d\n", iConnId, pConnection->iLastSendResult));
        VoipConnectionStop(pConnectionlist, iConnId);
    }
    return (pConnection->uRemoteStatus & 2) ? (1 << iConnId) : 0;
}
// ARTIST 0x82B3A190 (voipconnection.c:712): match a connect packet of an unknown sender to a connection by user and session.
static void _VoipConnectionMatch(VoipConnectionListT* pConnectionlist, VoipPacketT* pRecvPacket, SOCKADDR_IN* pRecvAddr, s32 iRecvSize)
{
    VoipConnPacketT* pConnPacket = (VoipConnPacketT*)pRecvPacket;
    VoipConnectionT* pConnection;
    u32 uSessionId;
    s32 iConnID;

    for (iConnID = 0; iConnID < pConnectionlist->iMaxConnections; ++iConnID)
    {
        pConnection = &pConnectionlist->pConnections[iConnID];
        uSessionId = _VoipDecodeU32(pConnPacket->aSessionId);
        if ((memcmp(&pConnPacket->aLocalXuids[pConnPacket->iLocalUserIndex], &pConnection->aRemoteXuids[0], sizeof(u64)) == 0) && (uSessionId == pConnection->uSessionId))
        {
            break;
        }
    }
    if (iConnID < pConnectionlist->iMaxConnections)
    {
        memcpy(&pConnection->SendAddr, pRecvAddr, sizeof(pConnection->SendAddr));
        pConnection->uClientId = _VoipDecodeU32(pRecvPacket->Head.aClientId);
        NetPrintf(("voipconnection: [%d] setting up connection to user 0x%08x%08x (addr=%s:%d, clientId=0x%08x)\n", iConnID,
            _VoipXuidHigh(*(u64*)VoipUserForConnection(pConnection)), _VoipXuidLow(*(u64*)VoipUserForConnection(pConnection)),
            SocketInAddrGetText(SocketNtohl(pConnection->SendAddr.sin_addr.s_addr)), SocketNtohs(pConnection->SendAddr.sin_port), pConnection->uClientId));
        _VoipConnectionRecvSingle(pConnectionlist, pConnection, pRecvAddr, pRecvPacket, iRecvSize);
    }
    else
    {
        NetPrintf(("voipconnection: received conn packet from unconnected user 0x%08x%08x\n",
            _VoipXuidHigh(pConnPacket->aLocalXuids[pConnPacket->iLocalUserIndex]), _VoipXuidLow(pConnPacket->aLocalXuids[pConnPacket->iLocalUserIndex])));
    }
}
// ARTIST 0x82B3A360 (voipconnection.c:775)
static s32 _VoipConnectionRecv(VoipConnectionListT* pConnectionlist)
{
    SOCKADDR_IN RecvAddr;
    s32 iAddrLen, iRecvSize;
    VoipPacketT RecvPacket;

    if (pConnectionlist->pSocket == 0)
    {
        return 0;
    }
    iAddrLen = sizeof(RecvAddr);
    iRecvSize = SocketRecvfrom(pConnectionlist->pSocket, &RecvPacket, sizeof(RecvPacket), 0, &RecvAddr, &iAddrLen);
    if (iRecvSize > 0)
    {
        VoipConnectionT* pConnection;
        s32 iConnID;
        u32 uClientId;

        uClientId = _VoipDecodeU32(RecvPacket.Head.aClientId);
        for (iConnID = 0, pConnection = 0; iConnID < pConnectionlist->iMaxConnections; ++iConnID)
        {
            pConnection = &pConnectionlist->pConnections[iConnID];
            if (pConnectionlist->uClientId != 0)
            {
                if (uClientId == pConnection->uClientId)
                {
                    break;
                }
            }
            else if (SockaddrCompare((struct sockaddr*)&RecvAddr, (struct sockaddr*)&pConnection->SendAddr) == 0)
            {
                break;
            }
        }
        if (iConnID < pConnectionlist->iMaxConnections)
        {
            _VoipConnectionRecvSingle(pConnectionlist, pConnection, &RecvAddr, &RecvPacket, iRecvSize);
        }
        else if (memcmp(RecvPacket.Head.aType, Voip_ConnPacket.aType, sizeof(RecvPacket.Head.aType)) == 0)
        {
            _VoipConnectionMatch(pConnectionlist, &RecvPacket, &RecvAddr, iRecvSize);
        }
        // ARTIST 0x82B3A498 compares with the connect type a second time.
        else if ((memcmp(RecvPacket.Head.aType, Voip_ConnPacket.aType, sizeof(RecvPacket.Head.aType)) != 0) &&
                 (memcmp(RecvPacket.Head.aType, Voip_DiscPacket.aType, sizeof(RecvPacket.Head.aType)) != 0))
        {
            NetPrintf(("voipconnection: ignoring %c%c%c packet from clientId=0x%08x\n",
                RecvPacket.Head.aType[0], RecvPacket.Head.aType[1], RecvPacket.Head.aType[2], uClientId));
        }
    }
    return iRecvSize;
}
// ARTIST 0x82B3A538 (voipconnection.c:863)
static s32 _VoipConnectionRecvCallback(SocketT* pSocket, s32 iFlags, void* pRef)
{
    VoipConnectionListT* pConnectionlist = (VoipConnectionListT*)pRef;

    if (NetCritTry(&pConnectionlist->NetCrit))
    {
        _VoipConnectionRecv(pConnectionlist);
        NetCritLeave(&pConnectionlist->NetCrit);
    }
    else
    {
        NetPrintf(("voipconnection: could not acquire connectionlist critical section\n"));
    }
    return 0;
}
// ARTIST 0x82B39828 (voipconnection.c:903)
static void _VoipConnectionStop(VoipConnectionListT* pConnectionlist, VoipConnectionT* pConnection, s32 iConnID)
{
    NetCritEnter(&pConnectionlist->NetCrit);
    if (pConnection->eState == ST_DISC)
    {
        NetCritLeave(&pConnectionlist->NetCrit);
        return;
    }

    NetPrintf(("voipconnection: [%d] disconnecting from %s:%d\n", iConnID,
        SocketInAddrGetText(SocketNtohl(pConnection->SendAddr.sin_addr.s_addr)), SocketNtohs(pConnection->SendAddr.sin_port)));
    _VoipConnectionDisc(pConnectionlist->uClientId, pConnection->uClientId, pConnection->uSessionId, &pConnection->SendAddr, pConnectionlist->pSocket);

    pConnection->eState = ST_DISC;
    pConnectionlist->pRegUserCb(VoipUserForConnection(pConnection), pConnectionlist->pCbUserData, 0);
    memset(pConnection, 0, sizeof(*pConnection));
    pConnection->uRemoteStatus = 0x80;
    pConnectionlist->uLocalStatus &= ~0x100;
    NetCritLeave(&pConnectionlist->NetCrit);
}

// voipconnection.c:951 (locals uHi, uLo, uMask :952); ARTIST 0x82B39908 shifts with a plain slw.
u32 VoipConnectionRemoveConnFromMask(u32 uSrcMask, u32 uConnId)
{
    u32 uHi;
    u32 uLo;
    u32 uMask;

    uMask = (1u << uConnId) - 1;
    uHi = (uSrcMask >> 1) & ~uMask;
    uLo = uSrcMask & uMask;
    return uHi | uLo;
}

s32 VoipConnectionStartup(VoipConnectionListT* pList,
                                      VoipUserT* pLocalUser,
                                      s32 iMaxPeers)
{
    const u32 allocationSize = 368u * (u32)iMaxPeers;
    pList->pConnections = (VoipConnectionT*)(
        DirtyMemAlloc((s32)allocationSize, kVoipMemModule,
                      VoipMemGroupQuery()));
    if (!pList->pConnections)
    {
        NetPrintfCode("voipconnection: error, unable to allocate connectionlist\n");
        return -1;
    }

    memset(pList->pConnections, 0, allocationSize);
    pList->aLocalXuids[0] = *(const u64*)(pLocalUser->data);
    NetCritInit(&pList->NetCrit, "voipconnection");
    pList->iMaxConnections = iMaxPeers;
    pList->iDataTimeout = 15000;
    // ARTIST 0x82B399B8 shifts with a plain slw; DWARF lists no local for the mask.
    pList->uSendMask = pList->uRecvMask = (1u << iMaxPeers) - 1;
    return 0;
}

void VoipConnectionSetCallbacks(VoipConnectionListT* pList,
                                            VoipConnectRecvVoiceCbT* pVoiceCb,
                                            VoipConnectRegUserCbT* pRegUserCb,
                                            void* pUserData)
{
    pList->pRegUserCb = pRegUserCb;
    pList->pVoiceCb = pVoiceCb;
    pList->pCbUserData = pUserData;
}

void VoipConnectionShutdown(VoipConnectionListT* pList)
{
    DirtyMemFree(pList->pConnections, kVoipMemModule, VoipMemGroupQuery());
    if (pList->pSocket)
        SocketClose(pList->pSocket);
    NetCritKill(&pList->NetCrit);
    memset(pList, 0, 0x90);
}

s32 VoipConnectionAllocate(VoipConnectionListT* pList)
{
    s32 iConnID;
    for (iConnID = 0; iConnID < pList->iMaxConnections; ++iConnID)
    {
        if (pList->pConnections[iConnID].eState == 0)
            return iConnID;
    }
    NetPrintfCode("voipconnection: error, could not allocate a connection\n");
    return -1;
}

// ARTIST 0x82B3A5A0 (voipconnection.c:1090)
s32 VoipConnectionStart(VoipConnectionListT* pConnectionlist, s32 iConnID, VoipUserT* pUserID, u32 uAddr, u32 uConnPort, u32 uBindPort, u32 uClientId, u32 uSessionId)
{
    VoipConnectionT* pConnection = &pConnectionlist->pConnections[iConnID];
    struct sockaddr BindAddr;

    if (pConnectionlist->pSocket == 0)
    {
        s32 iResult;

        if ((pConnectionlist->pSocket = SocketOpen(AF_INET, SOCK_DGRAM, IPPROTO_VDP)) == 0)
        {
            NetPrintf(("voipconnection: error creating socket\n"));
            return -1;
        }
        SockaddrInit(&BindAddr, AF_INET);
        SockaddrInSetPort(&BindAddr, uBindPort);
        if ((iResult = SocketBind(pConnectionlist->pSocket, &BindAddr, sizeof(BindAddr))) != 0)
        {
            NetPrintf(("voipconnection: error %d binding socket to port %d, trying random\n", iResult, uBindPort));
            SockaddrInSetPort(&BindAddr, 0);
            if ((iResult = SocketBind(pConnectionlist->pSocket, &BindAddr, sizeof(BindAddr))) != 0)
            {
                NetPrintf(("voipconnection: error %d binding socket\n", iResult));
                SocketClose(pConnectionlist->pSocket);
                pConnectionlist->pSocket = 0;
                return -1;
            }
        }
        SocketInfo(pConnectionlist->pSocket, 'bind', 0, &BindAddr, sizeof(BindAddr));
        uBindPort = SockaddrInGetPort(&BindAddr);
        NetPrintf(("voipconnection: bound socket to port %d\n", uBindPort));
        pConnectionlist->uBindPort = uBindPort;
        SocketCallback(pConnectionlist->pSocket, 2, 5000, pConnectionlist, _VoipConnectionRecvCallback);
    }

    if (uBindPort != (u32)pConnectionlist->uBindPort)
    {
        NetPrintf(("voipconnection: error, only one global bind port is currently supported\n"));
        return -2;
    }

    memset(pConnection, 0, sizeof(*pConnection));
    pConnection->SendAddr.sin_family = AF_INET;
    pConnection->SendAddr.sin_addr.s_addr = SocketHtonl(uAddr);
    pConnection->SendAddr.sin_port = SocketHtons((u16)uConnPort);
    pConnection->uClientId = uClientId;
    pConnection->uSessionId = uSessionId;
    pConnection->uRemoteStatus = 0;
    pConnection->eState = ST_CONN;
    pConnection->uLastRecv = NetTick();
    if (pUserID != 0)
    {
        pConnection->aRemoteXuids[0] = *(u64*)pUserID;
    }
    memcpy(&pConnection->VoipPacket.Head, &Voip_MicrPacket, sizeof(pConnection->VoipPacket.Head));
    pConnectionlist->uSendMask |= 1 << iConnID;
    pConnectionlist->uRecvMask |= 1 << iConnID;
    NetPrintf(("voipconnection: [%d] connecting to user=0x%08x%08x %s:%d clientId=0x%08x\n", iConnID,
        _VoipXuidHigh(*(u64*)VoipUserForConnection(pConnection)), _VoipXuidLow(*(u64*)VoipUserForConnection(pConnection)),
        SocketInAddrGetText(SocketNtohl(pConnection->SendAddr.sin_addr.s_addr)), SocketNtohs(pConnection->SendAddr.sin_port), pConnection->uClientId));
    return 0;
}

// ARTIST 0x82B3A818 (voipconnection.c:1194)
void VoipConnectionUpdate(VoipConnectionListT* pConnectionlist)
{
    s32 iConnId, iNumConnections;
    u32 uTick;

    NetCritEnter(&pConnectionlist->NetCrit);
    while (_VoipConnectionRecv(pConnectionlist) > 0)
    {
    }
    for (iConnId = 0, iNumConnections = 0; iConnId < pConnectionlist->iMaxConnections; ++iConnId)
    {
        if (pConnectionlist->pConnections[iConnId].eState != ST_DISC)
        {
            ++iNumConnections;
        }
    }
    if ((iNumConnections == 0) && (pConnectionlist->pSocket != 0))
    {
        NetPrintf(("voipconnection: stopped last connection, destroying socket\n"));
        SocketClose(pConnectionlist->pSocket);
        pConnectionlist->pSocket = 0;
    }
    NetCritLeave(&pConnectionlist->NetCrit);

    pConnectionlist->uRecvVoice = 0;
    for (iConnId = 0, uTick = NetTick(); iConnId < pConnectionlist->iMaxConnections; ++iConnId)
    {
        pConnectionlist->uRecvVoice |= _VoipConnectionUpdateSingle(pConnectionlist, &pConnectionlist->pConnections[iConnId], iConnId, uTick);
    }
}

// DecFIGS voipconnection.c:226 declares no return value. ARTIST callers
// 82B29274, 82B293A0, 82B3A160, 82B3AA0C and 82B3AA34 discard r3.
void VoipConnectionStop(VoipConnectionListT* pList, s32 iConnID)
{
    s32 index;
    if (iConnID == -2)
    {
        for (index = 0; index < pList->iMaxConnections; ++index)
            _VoipConnectionStop(pList, &pList->pConnections[index], index);
    }
    else if (iConnID < 0 || iConnID >= pList->iMaxConnections)
        NetPrintfCode("voipconnection: disconnect with iConnID=%d is invalid\n",
                      iConnID);
    else
        _VoipConnectionStop(pList, &pList->pConnections[iConnID], iConnID);
}

void VoipConnectionRemove(VoipConnectionListT* pList, s32 iConnID)
{
    if (iConnID >= 0 && iConnID < pList->iMaxConnections)
    {
        if (iConnID != pList->iMaxConnections - 1)
        {
            VoipConnectionT* pConnection = &pList->pConnections[iConnID];
            const s32 iConnectionsToMove = pList->iMaxConnections - iConnID - 1;
            VoipConnectionSetRecvMask(pList, pList->uRecvMask & ~(1u << iConnID));
            NetPrintfCode("voipconnection: removing connId %d from list\n", iConnID);
            memmove(pConnection, pConnection + 1,
                         sizeof(VoipConnectionT) * (size_t)iConnectionsToMove);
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

// ARTIST 0x82B39B50 (voipconnection.c:1334): queue voice data for every connection of the send mask.
void VoipConnectionSend(VoipConnectionListT* pConnectionlist, const void* pVoiceData, s32 iDataSize)
{
    u32 uCurTick = NetTick();
    s32 iConnID;

    for (iConnID = 0; iConnID < pConnectionlist->iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pConnectionlist->pConnections[iConnID];
        if ((pConnection->eState == ST_ACTV) && (pConnectionlist->uSendMask & (1 << iConnID)))
        {
            VoipPacketT* pPacket = &pConnection->VoipPacket;

            pConnection->bBroadband = (iDataSize == 47) ? 1 : 0;
            if (pPacket->uNumPackets < 5)
            {
                memcpy(pPacket->aData + (pPacket->uNumPackets * iDataSize), pVoiceData, iDataSize);
                pPacket->uNumPackets += 1;
                pConnectionlist->uLastVoiceData = uCurTick;
            }
            if (pPacket->uNumPackets == 5)
            {
                _VoipConnectionSendSingle(pConnectionlist, pConnection, uCurTick, 0);
            }
            if (pConnectionlist->bServer == 1)
            {
                break;
            }
        }
    }
}

s32 VoipConnectionFlush(VoipConnectionListT* pList, s32 iConnID)
{
    VoipConnectionT* pConnection = &pList->pConnections[iConnID];
    s32 iNumPackets = pConnection->VoipPacket.uNumPackets;
    if (pConnection->eState == 2 && (pList->uSendMask & (1u << iConnID)) && iNumPackets > 0)
        _VoipConnectionSendSingle(pList, pConnection, NetTick(), 1);
    else
        iNumPackets = 0;
    return iNumPackets;
}

// ARTIST 0x82B39CB8 leaves r3 untouched when the mask is unchanged.
void VoipConnectionSetSendMask(VoipConnectionListT* pList, u32 uSendMask)
{
    if (pList->uSendMask != uSendMask)
    {
        NetPrintfCode("voipconnection: updating send mask to 0x%08x\n", uSendMask);
        pList->uSendMask = uSendMask;
    }
}

// Returns nothing: ARTIST 0x82B39E04 goes straight to the epilogue.
void VoipConnectionSetRecvMask(VoipConnectionListT* pList,
                                           u32 uRecvMask)
{
    s32 iConnID;
    if (pList->uRecvMask == uRecvMask)
        return;

    for (iConnID = 0; iConnID < pList->iMaxConnections; ++iConnID)
    {
        const u32 bit = 1u << iConnID;
        u8 uRegister;
        VoipConnectionT* pConnection;
        if (!((pList->uRecvMask ^ uRecvMask) & bit))
            continue;

        uRegister = (uRecvMask & bit) != 0;
        pConnection = &pList->pConnections[iConnID];
        if (pConnection->eState == 1 && uRegister == 1)
        {
            NetPrintfCode("voipconnection: [%d] setrecvmask skip register during connect\n",
                          (s32)(pConnection - pList->pConnections));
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
