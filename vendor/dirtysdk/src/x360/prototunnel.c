// DirtySDK 5.5.3 core/source/proto/prototunnel.c, a C file as DWARF has it (ARTIST 0x82B2D7A8..0x82B2F5B0).
// The static functions carry their DWARF names, locals and order.

#include <xtl.h>
#include "prototunnel.h"
#include "cryptarc4.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtynet.h"
#include "dirtylib_x360_internal.h"
#include <stddef.h>
#include <string.h>

typedef struct SocketT SocketT;
typedef struct sockaddr sockaddr;

#define PROTOTUNNEL_MEMID 'ptun'

// prototunnel.c:169
typedef struct ProtoTunnelControlT ProtoTunnelControlT;
struct ProtoTunnelControlT
{
    u8 uPacketType;
    u8 aClientId[4];
    u8 uActive;
};
typedef struct ProtoTunnelStatT ProtoTunnelStatT;
struct ProtoTunnelStatT { u32 uNumBytes, uNumSubpacketBytes; u16 uNumPackets, uNumSubpackets; };
typedef struct ProtoTunnelT ProtoTunnelT;
struct ProtoTunnelT
{
    ProtoTunnelInfoT Info;
    u32 uVirtualAddr;
    s16 iDataSize;
    s8 iNumPackets;
    NetCritT PacketCrit;
    u16 uSendOffset, uRecvOffset;
    CryptArc4T CryptSendState, CryptRecvState;
    u32 uLastStatUpdate;
    ProtoTunnelStatT LastSendStat, SendStat, RecvStat;
    char aKeyList[8][128];
    u8 uActive, uRefCount, uSendKey, uRecvKey, bSendCtrlInfo;
    u8 aPacketData[1264];
};
struct ProtoTunnelRefT
{
    s32 iMemGroup;
    SocketT* pSocket;
    u32 uTunnelPort, uLocalClientId;
    s8 iNumTunnels, iMaxTunnels, iVerbosity;
    s32 eMode;
    u32 uVirtualAddr, uFlushRate, uLastFlush;
    s32 iPacketDrop;
    void (*pCallback)(ProtoTunnelRefT*,s32,const char*,s32,sockaddr*,void*);
    void* pUserData;
    NetCritT TunnelsCritS, TunnelsCritR;
    ProtoTunnelT Tunnels[1];
};
CGS_STATIC_ASSERT((sizeof(ProtoTunnelInfoT)==36), "tunnel info size");
CGS_STATIC_ASSERT((sizeof(ProtoTunnelT)==2940), "tunnel size");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelT,PacketCrit)==44), "tunnel lock");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelT,CryptSendState)==88), "tunnel cipher");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelT,aKeyList)==644), "tunnel keys");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelT,aPacketData)==1673), "tunnel packet");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelRefT,Tunnels)==128), "tunnel array");
SocketT* SocketOpen(s32, s32, s32);
s32 SocketBind(SocketT*, const sockaddr*, s32);
s32 SocketInfo(SocketT*, s32, s32, void*, s32);
s32 SocketClose(SocketT*);
s32 SocketCallback(SocketT*, s32, s32, void*, s32 (*)(SocketT*, s32, void*));
s32 SocketControl(SocketT*, s32, s32, void*, void*);
s32 SocketSendto(SocketT*, const char*, s32, s32, const sockaddr*, s32);
s32 SocketRecvfrom(SocketT*, char*, s32, s32, sockaddr*, s32*);
u16 SocketHtons(u16);
void NetPrintMemCode(const void*, s32, const char*);
const char* SocketInAddrGetText(u32);
char* ds_strnzcpy(char*, const char*, s32);
s32 ProtoTunnelValidatePacket(ProtoTunnelRefT* pRef, ProtoTunnelT* pTunnel, u8* pOutput, const u8* pPacket, s32 iLength, const char* pKey);

// prototunnel.c:259, inlined everywhere: keep the stream position on a 32-bit boundary.
static void _ProtoTunnelStreamAdvance(CryptArc4T* pCryptState, u16* pOffset, u32 uOffset)
{
    u32 uCryptAlign;

    *pOffset += (u16)(uOffset >> 2);
    if ((uCryptAlign = (uOffset & 3)) != 0)
    {
        CryptArc4Advance(pCryptState, 4 - uCryptAlign);
        *pOffset += 1;
    }
}
// ARTIST82B2D7A8 (prototunnel.c:350): copy the queued packets whose port flag equals uPortFlag.
static s32 _ProtoTunnelBufferCollect(ProtoTunnelT* pTunnel, s32 iHeadSize, u8* pPacketData, u8** ppHeaderDst, u8** ppPacketDst, u32 uPortFlag)
{
    s32 iDataSize, iPacket, iPacketSize;
    u8 *pHeaderSrc, *pPacketSrc;

    pHeaderSrc = pTunnel->aPacketData + 2;
    pPacketSrc = pTunnel->aPacketData + 18;
    for (iDataSize = 0, iPacket = 0; iPacket < pTunnel->iNumPackets; ++iPacket)
    {
        iPacketSize = (pHeaderSrc[1] >> 4) | (pHeaderSrc[0] << 4);
        if ((pTunnel->Info.aPortFlags[pHeaderSrc[1] & 0xf] & 1) == uPortFlag)
        {
            memcpy(*ppPacketDst, pPacketSrc, iPacketSize);
            (*ppHeaderDst)[0] = pHeaderSrc[0];
            (*ppHeaderDst)[1] = pHeaderSrc[1];
            iDataSize += iPacketSize;
            *ppPacketDst += iPacketSize;
            *ppHeaderDst += 2;
        }
        pHeaderSrc += 2;
        pPacketSrc += iPacketSize;
    }
    return iDataSize;
}
// ARTIST82B2D878 (prototunnel.c:402): send the queued packets as one datagram.
static void _ProtoTunnelBufferSend(ProtoTunnelRefT* pProtoTunnel, ProtoTunnelT* pTunnel)
{
    u8 aPacketData[1264];
    s32 iCryptSize, iDataSize, iHeadSize, iResult;
    u8 *pHeaderDst, *pPacketDst;
    sockaddr SendAddr;
    s32 iNumPackets;

    NetCritEnter(&pTunnel->PacketCrit);

    if ((pProtoTunnel->pSocket == 0) || (pTunnel->iDataSize <= 0))
    {
        NetCritLeave(&pTunnel->PacketCrit);
        return;
    }

    SockaddrInit(&SendAddr, AF_INET);
    SockaddrInSetAddr(&SendAddr, pTunnel->Info.uRemoteAddr);
    SockaddrInSetPort(&SendAddr, pTunnel->Info.uRemotePort);

    memset(aPacketData, 0, sizeof(aPacketData));
    iHeadSize = 2 + ((pTunnel->iNumPackets + pTunnel->bSendCtrlInfo) * 2);
    pHeaderDst = aPacketData + 2;
    pPacketDst = aPacketData + iHeadSize;

    if (pTunnel->bSendCtrlInfo)
    {
        ProtoTunnelControlT ControlPacket;

        memset(&ControlPacket, 0, sizeof(ControlPacket));
        ControlPacket.uPacketType = 0;
        ControlPacket.aClientId[0] = (u8)(pProtoTunnel->uLocalClientId >> 24);
        ControlPacket.aClientId[1] = (u8)(pProtoTunnel->uLocalClientId >> 16);
        ControlPacket.aClientId[2] = (u8)(pProtoTunnel->uLocalClientId >> 8);
        ControlPacket.aClientId[3] = (u8)pProtoTunnel->uLocalClientId;
        ControlPacket.uActive = pTunnel->uActive;
        memcpy(pPacketDst, &ControlPacket, sizeof(ControlPacket));
        pHeaderDst[0] = (u8)(sizeof(ControlPacket) >> 4);
        pHeaderDst[1] = (u8)(sizeof(ControlPacket) << 4) | 7;
        pHeaderDst += 2;
        pPacketDst += sizeof(ControlPacket);
        iCryptSize = sizeof(ControlPacket);
    }
    else
    {
        iCryptSize = 0;
    }

    iCryptSize += _ProtoTunnelBufferCollect(pTunnel, iHeadSize, aPacketData, &pHeaderDst, &pPacketDst, 1);
    iDataSize = iCryptSize + _ProtoTunnelBufferCollect(pTunnel, iHeadSize, aPacketData, &pHeaderDst, &pPacketDst, 0);
    iCryptSize += iHeadSize - 2;
    iDataSize += iHeadSize;

    if (pProtoTunnel->iVerbosity > 2)
    {
        NetPrintMemCode(aPacketData, (iDataSize < 64) ? iDataSize : 64, "prototunnel-send-nocrypt");
    }

    if (pProtoTunnel->eMode == 0)
    {
        aPacketData[0] = (u8)(pTunnel->uSendOffset >> 8);
        aPacketData[1] = (u8)pTunnel->uSendOffset;
        CryptArc4Apply(&pTunnel->CryptSendState, aPacketData + 2, iCryptSize);
        _ProtoTunnelStreamAdvance(&pTunnel->CryptSendState, &pTunnel->uSendOffset, iCryptSize);
    }
    else
    {
        iCryptSize = SocketHtons((u16)iCryptSize);
        aPacketData[0] = (u8)(iCryptSize >> 8);
        aPacketData[1] = (u8)iCryptSize;
    }

    pTunnel->SendStat.uNumBytes += iDataSize;
    pTunnel->SendStat.uNumSubpacketBytes += iDataSize - iHeadSize;
    pTunnel->SendStat.uNumPackets += 1;
    pTunnel->SendStat.uNumSubpackets += pTunnel->iNumPackets + pTunnel->bSendCtrlInfo;

    iNumPackets = pTunnel->iNumPackets + pTunnel->bSendCtrlInfo;
    pTunnel->iDataSize = 0;
    pTunnel->iNumPackets = 0;

    NetCritLeave(&pTunnel->PacketCrit);

    if ((s32)(NetTick() - pTunnel->uLastStatUpdate) > 5000)
    {
        ProtoTunnelStatT DiffStat;

        DiffStat.uNumBytes = pTunnel->SendStat.uNumBytes - pTunnel->LastSendStat.uNumBytes;
        DiffStat.uNumSubpacketBytes = pTunnel->SendStat.uNumSubpacketBytes - pTunnel->LastSendStat.uNumSubpacketBytes;
        DiffStat.uNumPackets = pTunnel->SendStat.uNumPackets - pTunnel->LastSendStat.uNumPackets;
        DiffStat.uNumSubpackets = pTunnel->SendStat.uNumSubpackets - pTunnel->LastSendStat.uNumSubpackets;
        memcpy(&pTunnel->LastSendStat, &pTunnel->SendStat, sizeof(pTunnel->LastSendStat));
        NetPrintfVerboseCode(pProtoTunnel->iVerbosity, 1, "prototunnel: pkts: %d eff: %.2f sent: %d eff: %.2f\n",
            DiffStat.uNumPackets, (float)DiffStat.uNumSubpackets / (float)DiffStat.uNumPackets,
            DiffStat.uNumBytes, (float)DiffStat.uNumSubpacketBytes / (float)DiffStat.uNumBytes);
        pTunnel->uLastStatUpdate = NetTick();
    }

    if (pProtoTunnel->iVerbosity > 2)
    {
        NetPrintMemCode(aPacketData, (iDataSize < 64) ? iDataSize : 64, "prototunnel-send");
    }

    iResult = SocketSendto(pProtoTunnel->pSocket, (char*)aPacketData, iDataSize, 0, &SendAddr, sizeof(SendAddr));
    if (iResult < 0)
    {
        NetPrintf(("prototunnel: [send] error %d sending buffered packet to %s:%d\n", iResult,
            SocketInAddrGetText(SockaddrInGetAddr(&SendAddr)), SockaddrInGetPort(&SendAddr)));
    }
    else
    {
        NetPrintfVerboseCode(pProtoTunnel->iVerbosity, 1, "prototunnel: [send] sent %d bytes [%d packets] to %s:%d\n", iDataSize, iNumPackets,
            SocketInAddrGetText(SockaddrInGetAddr(&SendAddr)), SockaddrInGetPort(&SendAddr));
    }
}
// ARTIST82B2DCC8 (prototunnel.c:568): queue one packet, sending the buffer first when it is full.
static s32 _ProtoTunnelBufferData(ProtoTunnelRefT* pProtoTunnel, ProtoTunnelT* pTunnel, const u8* pData, u32 uSize, u32 uPortIdx)
{
    u8* pBuffer;

    if ((uSize == 0) || (uSize >= 1260))
    {
        NetPrintf(("prototunnel: packet of size %d will not be tunneled\n", uSize));
        return 0;
    }

    NetCritEnter(&pTunnel->PacketCrit);

    if (((pTunnel->iDataSize + uSize) > sizeof(pTunnel->aPacketData)) || (pTunnel->iNumPackets == 8))
    {
        _ProtoTunnelBufferSend(pProtoTunnel, pTunnel);
    }
    if (pTunnel->iDataSize == 0)
    {
        pTunnel->iDataSize = 18;
        memset(pTunnel->aPacketData, 0, pTunnel->iDataSize);
    }

    pBuffer = pTunnel->aPacketData + 2 + (pTunnel->iNumPackets * 2);
    pBuffer[0] = (u8)(uSize >> 4);
    pBuffer[1] = (u8)((uSize << 4) | uPortIdx);
    memcpy(pTunnel->aPacketData + pTunnel->iDataSize, pData, uSize);
    pTunnel->iDataSize += (s16)uSize;
    pTunnel->iNumPackets += 1;

    NetCritLeave(&pTunnel->PacketCrit);
    return uSize;
}
// ARTIST82B2DDD0 (prototunnel.c:637): the socket layer's send hook, registered with SocketControl('sdcb').
static s32 _ProtoTunnelSendCallback(SocketT* pSocket, s32 iType, const u8* pData, s32 iDataSize, const sockaddr* pTo, void* pCallref)
{
    ProtoTunnelRefT* pProtoTunnel = (ProtoTunnelRefT*)pCallref;
    ProtoTunnelT* pTunnel = 0;
    u32 uAddr, uPort;
    s32 iPort = 0, iResult = 0, iTunnel;
    u32 bFound;

    if ((iType != SOCK_DGRAM) || (pProtoTunnel->pSocket == pSocket))
    {
        return 0;
    }

    // ARTIST82B2DE04 only: a VDP socket's packets start with a 2-byte header that is not tunneled.
    if (SocketInfo(pSocket, 'prot', 0, 0, 0) == IPPROTO_VDP)
    {
        pData += 2;
        iDataSize -= 2;
    }

    uAddr = SockaddrInGetAddr(pTo);
    uPort = SockaddrInGetPort(pTo);

    NetCritEnter(&pProtoTunnel->TunnelsCritS);

    for (iTunnel = 0, bFound = 0; (iTunnel < pProtoTunnel->iNumTunnels) && !bFound; ++iTunnel)
    {
        pTunnel = &pProtoTunnel->Tunnels[iTunnel];
        if (pTunnel->uVirtualAddr == uAddr)
        {
            for (iPort = 0; iPort < 8; ++iPort)
            {
                u32 uPort2 = pTunnel->Info.aRemotePortList[iPort];
                if (uPort2 == uPort)
                {
                    bFound = 1;
                    break;
                }
            }
        }
    }

    if (bFound == 1)
    {
        iResult = _ProtoTunnelBufferData(pProtoTunnel, pTunnel, pData, iDataSize, iPort);
    }
    else
    {
        NetPrintfVerboseCode(pProtoTunnel->iVerbosity, 1, "prototunnel: [send] no match for data sent to %s:%d\n", SocketInAddrGetText(uAddr), uPort);
    }

    NetCritLeave(&pProtoTunnel->TunnelsCritS);
    return iResult;
}
// ARTIST82B2DF50 (prototunnel.c:724): decrypt a packet in place; the stream state moves on only when its sizes add up.
static s32 _ProtoTunnelDecryptAndValidatePacket(ProtoTunnelT* pTunnel, u8* pPacketData, s32 iRecvLen)
{
    s32 iEncryptedSize, iNumPackets, iPacketOffset, iPacketSize;
    u16 aPacketHeader[18];
    u8* pPacketStart = pPacketData;
    u32 uRecvOffset;
    CryptArc4T CryptRecvState;

    memcpy(aPacketHeader, pPacketData, sizeof(aPacketHeader));
    uRecvOffset = (pPacketData[0] << 8) | pPacketData[1];
    memcpy(&CryptRecvState, &pTunnel->CryptRecvState, sizeof(CryptRecvState));

    if (uRecvOffset != pTunnel->uRecvOffset)
    {
        s32 iRecvDiff = uRecvOffset - pTunnel->uRecvOffset;

        if (iRecvDiff < 0)
        {
            if (iRecvDiff >= -16384)
            {
                NetPrintf(("prototunnel: received out of order packet (off=%d); discarding\n", iRecvDiff));
                return 0;
            }
            NetPrintf(("prototunnel: stream window wrap in sync\n"));
            iRecvDiff += 65536;
        }
        NetPrintf(("prototunnel: stream skip %d bytes\n", iRecvDiff * 4));
        CryptArc4Advance(&CryptRecvState, iRecvDiff * 4);
        pTunnel->uRecvOffset += (u16)iRecvDiff;
    }

    uRecvOffset = 0;
    pPacketData += 2;
    for (iPacketOffset = 2, iNumPackets = 0, iEncryptedSize = 0; iPacketOffset < iRecvLen; ++iNumPackets)
    {
        CryptArc4Apply(&CryptRecvState, pPacketData, 2);
        uRecvOffset += 2;
        iPacketSize = (pPacketData[0] << 4) | (pPacketData[1] >> 4);
        iPacketOffset += iPacketSize + 2;
        if (pTunnel->Info.aPortFlags[pPacketData[1] & 0xf] & 1)
        {
            iEncryptedSize += iPacketSize;
        }
        pPacketData += 2;
    }

    if (iPacketOffset != iRecvLen)
    {
        NetPrintf(("prototunnel: [recv] mismatched size in received packet (%d received, %d decoded)\n", iRecvLen, iPacketOffset));
        memcpy(pPacketStart, aPacketHeader, sizeof(aPacketHeader));
        return -1;
    }

    if (iEncryptedSize > 0)
    {
        CryptArc4Apply(&CryptRecvState, pPacketData, iEncryptedSize);
        uRecvOffset += iEncryptedSize;
    }

    memcpy(&pTunnel->CryptRecvState, &CryptRecvState, sizeof(pTunnel->CryptRecvState));
    _ProtoTunnelStreamAdvance(&pTunnel->CryptRecvState, &pTunnel->uRecvOffset, uRecvOffset);
    return iNumPackets;
}
// prototunnel.c:835, inlined at ARTIST82B2E714 and in _ProtoTunnelRecvData: count the packets of an unencrypted datagram.
static s32 _ProtoTunnelValidatePacket(const u8* pPacketData, s32 iRecvLen)
{
    s32 iPacketSize;
    s32 iNumPackets;

    for (pPacketData += 2, iRecvLen -= 2, iNumPackets = 0, iPacketSize = 0; iPacketSize < iRecvLen; ++iNumPackets)
    {
        iPacketSize += ((pPacketData[0] << 4) | (pPacketData[1] >> 4)) + 2;
        pPacketData += 2;
    }
    if (iPacketSize != iRecvLen)
    {
        NetPrintf(("prototunnel: [recv] mismatched size in received packet (%d received, %d decoded)\n", iRecvLen, iPacketSize));
        iNumPackets = -1;
    }
    return iNumPackets;
}
// prototunnel.c:883, inlined everywhere: find the control packet of a decrypted datagram.
static const ProtoTunnelControlT* _ProtoTunnelGetControlPacket(const u8* pPacketData, s32 iPacketSize, s32 iNumPackets)
{
    u32 uPktHead, uPktSize, uPortIdx;
    s32 iPacket, iPacketOffset;
    const u8* pPacketHead;

    for (iPacket = 0, iPacketOffset = 2 + (iNumPackets * 2), pPacketHead = pPacketData + 2; iPacket < iNumPackets; ++iPacket)
    {
        uPktHead = (pPacketHead[0] << 8) | pPacketHead[1];
        uPktSize = uPktHead >> 4;
        uPortIdx = uPktHead & 0xf;
        if (uPortIdx == 7)
        {
            return (const ProtoTunnelControlT*)(pPacketData + iPacketOffset);
        }
        pPacketHead += 2;
        iPacketOffset += uPktSize;
    }
    return 0;
}
// ARTIST82B2EAA8 (prototunnel.c:928): find the key that decrypts the packet, and check the sender on an inactive tunnel.
static s32 _ProtoTunnelMatchTunnel(ProtoTunnelRefT* pProtoTunnel, ProtoTunnelT* pTunnel, const u8* pPacketData, s32 iPacketSize)
{
    u8 aPacketData[1264];
    const ProtoTunnelControlT* pControl;
    s32 iNumPackets;
    s32 iRecvKey;

    for (iNumPackets = 0, iRecvKey = 0; iRecvKey < 8; ++iRecvKey)
    {
        if (pTunnel->aKeyList[iRecvKey][0] != '\0')
        {
            if ((iNumPackets = ProtoTunnelValidatePacket(pProtoTunnel, pTunnel, aPacketData, pPacketData, iPacketSize, pTunnel->aKeyList[iRecvKey])) > 0)
            {
                break;
            }
        }
    }
    if (iNumPackets <= 0)
    {
        return 0;
    }

    if (pTunnel->uActive)
    {
        NetPrintf(("prototunnel: successful rematch to key %d (%s)\n", iRecvKey, pTunnel->aKeyList[iRecvKey]));
        CryptArc4Init(&pTunnel->CryptRecvState, (const u8*)pTunnel->aKeyList[iRecvKey], (s32)strlen(pTunnel->aKeyList[iRecvKey]), 1);
        pTunnel->uRecvKey = (u8)iRecvKey;
        pTunnel->uRecvOffset = 0;
        return iNumPackets;
    }

    if ((pControl = _ProtoTunnelGetControlPacket(aPacketData, iPacketSize, iNumPackets)) != 0)
    {
        u32 uClientId;

        uClientId = pControl->aClientId[0] << 24;
        uClientId |= pControl->aClientId[1] << 16;
        uClientId |= pControl->aClientId[2] << 8;
        uClientId |= pControl->aClientId[3];
        if (uClientId == pTunnel->Info.uRemoteClientId)
        {
            if (iRecvKey != 0)
            {
                NetPrintf(("prototunnel: matched key with index=%d\n", iRecvKey));
            }
            CryptArc4Init(&pTunnel->CryptRecvState, (const u8*)pTunnel->aKeyList[iRecvKey], (s32)strlen(pTunnel->aKeyList[iRecvKey]), 1);
            pTunnel->uRecvKey = (u8)iRecvKey;
            pTunnel->uRecvOffset = 0;
            return 1;
        }
        NetPrintf(("prototunnel: packet clientId 0x%08x does not match tunnel clientId 0x%08x\n", uClientId, pTunnel->Info.uRemoteClientId));
        if (pProtoTunnel->iVerbosity > 2)
        {
            NetPrintMemCode(aPacketData, (iPacketSize < 64) ? iPacketSize : 64, "prototunnel-recv-decrypt");
        }
    }
    else
    {
        NetPrintf(("prototunnel: no control data included in packet on inactive tunnel\n"));
    }
    return 0;
}
// ARTIST82B2ECE0 (prototunnel.c:1032): find the tunnel of a received datagram and decrypt it.
static s32 _ProtoTunnelRecvData(ProtoTunnelRefT* pProtoTunnel, u16* pRemotePortList, s32 iPortListSize, u8* pPacketData, s32 iRecvLen, sockaddr* pRecvAddr)
{
    u32 uRecvAddr, uRecvPort;
    s32 iNumPackets, iTunnel;
    ProtoTunnelT* pTunnel;

    NetCritEnter(&pProtoTunnel->TunnelsCritR);

    uRecvAddr = SockaddrInGetAddr(pRecvAddr);
    uRecvPort = SockaddrInGetPort(pRecvAddr);
    for (iTunnel = 0; iTunnel < pProtoTunnel->iNumTunnels; ++iTunnel)
    {
        pTunnel = &pProtoTunnel->Tunnels[iTunnel];
        if ((pTunnel->Info.uRemoteAddr == uRecvAddr) && (pTunnel->Info.uRemotePort == uRecvPort))
        {
            if (pTunnel->uActive || _ProtoTunnelMatchTunnel(pProtoTunnel, pTunnel, pPacketData, iRecvLen))
            {
                break;
            }
        }
    }
    if (iTunnel == pProtoTunnel->iNumTunnels)
    {
        for (iTunnel = 0; iTunnel < pProtoTunnel->iNumTunnels; ++iTunnel)
        {
            pTunnel = &pProtoTunnel->Tunnels[iTunnel];
            if (!pTunnel->uActive && _ProtoTunnelMatchTunnel(pProtoTunnel, pTunnel, pPacketData, iRecvLen))
            {
                break;
            }
        }
    }

    if (iTunnel < pProtoTunnel->iNumTunnels)
    {
        pTunnel = &pProtoTunnel->Tunnels[iTunnel];
        if (!pTunnel->uActive)
        {
            pTunnel->Info.uRemoteAddr = uRecvAddr;
            pTunnel->Info.uRemotePort = (u16)uRecvPort;
            pTunnel->uActive = 1;
            NetPrintf(("prototunnel: matched incoming data from %s:%d to tunnelId 0x%08x / clientId 0x%08x\n",
                SocketInAddrGetText(uRecvAddr), uRecvPort, pTunnel->uVirtualAddr, pTunnel->Info.uRemoteClientId));
        }

        memcpy(pRemotePortList, pTunnel->Info.aRemotePortList, iPortListSize);
        NetPrintfVerboseCode(pProtoTunnel->iVerbosity, 1, "prototunnel: [recv] received %d bytes on tunnel 0x%08x from %s:%d\n",
            iRecvLen, pTunnel->uVirtualAddr, SocketInAddrGetText(uRecvAddr), uRecvPort);

        if (pProtoTunnel->eMode == 0)
        {
            iNumPackets = _ProtoTunnelDecryptAndValidatePacket(pTunnel, pPacketData, iRecvLen);
        }
        else
        {
            iNumPackets = _ProtoTunnelValidatePacket(pPacketData, iRecvLen);
        }

        if (iNumPackets > 0)
        {
            const ProtoTunnelControlT* pControl;

            pTunnel->RecvStat.uNumBytes += iRecvLen;
            pTunnel->RecvStat.uNumSubpacketBytes += iRecvLen - (iNumPackets * 2) - 2;
            pTunnel->RecvStat.uNumPackets += 1;
            pTunnel->RecvStat.uNumSubpackets += iNumPackets;

            if ((pControl = _ProtoTunnelGetControlPacket(pPacketData, iRecvLen, iNumPackets)) != 0)
            {
                if (pControl->uActive == 1)
                {
                    NetPrintf(("prototunnel: connection is active; disabling control packets\n"));
                    pTunnel->bSendCtrlInfo = 0;
                }
            }
            else if (pTunnel->bSendCtrlInfo && (pTunnel->uActive == 1))
            {
                NetPrintf(("prototunnel: connection is active; disabling control packets\n"));
                pTunnel->bSendCtrlInfo = 0;
            }

            SockaddrInSetAddr(pRecvAddr, pTunnel->uVirtualAddr);
        }
        else
        {
            NetPrintf(("prototunnel: attempting to rematch tunnel key\n"));
            _ProtoTunnelMatchTunnel(pProtoTunnel, pTunnel, pPacketData, iRecvLen);
        }
    }
    else
    {
        iNumPackets = -2;
    }

    NetCritLeave(&pProtoTunnel->TunnelsCritR);
    return iNumPackets;
}
// ARTIST82B2F078 (prototunnel.c:1183): the tunnel socket's receive callback; hands each packet to the socket bound to its port.
static s32 _ProtoTunnelRecvCallback(SocketT* pSocket, s32 iFlags, void* _pRef)
{
    ProtoTunnelRefT* pProtoTunnel = (ProtoTunnelRefT*)_pRef;
    sockaddr RecvAddr;
    s32 iPacket, iNumPackets;
    s32 iRecvAddrLen = sizeof(RecvAddr), iRecvLen;
    u8 *pPacketHead, *pPacketData, aPacketData[1264];
    u16 aRemotePortList[8];

    iRecvLen = SocketRecvfrom(pSocket, (char*)aPacketData, sizeof(aPacketData), 0, &RecvAddr, &iRecvAddrLen);
    if (iRecvLen <= 0)
    {
        return 0;
    }

    if (pProtoTunnel->iPacketDrop > 0)
    {
        pProtoTunnel->iPacketDrop -= 1;
        NetPrintf(("prototunnel: dropping received packet\n"));
        return 0;
    }

    iNumPackets = _ProtoTunnelRecvData(pProtoTunnel, aRemotePortList, sizeof(aRemotePortList), aPacketData, iRecvLen, &RecvAddr);
    if (iNumPackets == -1)
    {
        iNumPackets = _ProtoTunnelRecvData(pProtoTunnel, aRemotePortList, sizeof(aRemotePortList), aPacketData, iRecvLen, &RecvAddr);
    }
    if (iNumPackets == -2)
    {
        NetPrintf(("prototunnel: [recv] received %d byte packet on tunnel socket from unmapped source %s:%d\n", iRecvLen,
            SocketInAddrGetText(SockaddrInGetAddr(&RecvAddr)), SockaddrInGetPort(&RecvAddr)));
        if (pProtoTunnel->pCallback != 0)
        {
            pProtoTunnel->pCallback(pProtoTunnel, 0, (char*)aPacketData, iRecvLen, &RecvAddr, pProtoTunnel->pUserData);
        }
    }
    if (iNumPackets <= 0)
    {
        NetPrintf(("prototunnel: [recv] received unhandled %d bytes from %s:%d\n", iRecvLen,
            SocketInAddrGetText(SockaddrInGetAddr(&RecvAddr)), SockaddrInGetPort(&RecvAddr)));
        if (pProtoTunnel->iVerbosity > 2)
        {
            NetPrintMemCode(aPacketData, (iRecvLen < 64) ? iRecvLen : 64, "prototunnel-recv-nomatch");
        }
        return 0;
    }

    if (pProtoTunnel->iVerbosity > 2)
    {
        NetPrintMemCode(aPacketData, (iRecvLen < 64) ? iRecvLen : 64, "prototunnel-recv");
    }

    for (iPacket = 0, pPacketHead = aPacketData + 2, pPacketData = pPacketHead + (iNumPackets * 2); iPacket < iNumPackets; ++iPacket)
    {
        u32 uPktHead = (pPacketHead[0] << 8) | pPacketHead[1];
        u32 uPktSize = uPktHead >> 4;
        u32 uPortIdx = uPktHead & 0xf;
        u32 uPort = aRemotePortList[uPortIdx];

        if (uPortIdx != 7)
        {
            if (SocketInfo(0, 'bind', uPort, &pSocket, sizeof(pSocket)) == 0)
            {
                SockaddrInSetPort(&RecvAddr, uPort);
                NetPrintfVerboseCode(pProtoTunnel->iVerbosity, 1, "prototunnel: [recv] %db->%d\n", uPktSize, uPort);
                // ARTIST82B2F2A4 only: a VDP socket expects its 2-byte header in front of the data.
                if (SocketInfo(pSocket, 'prot', 0, 0, 0) == IPPROTO_VDP)
                {
                    pPacketData -= 2;
                    uPktSize += 2;
                }
                SocketControl(pSocket, 'push', uPktSize, pPacketData, &RecvAddr);
            }
            else
            {
                NetPrintf(("prototunnel: [recv] warning, got data for port %d with no socket bound to that port\n", uPort));
            }
        }
        else
        {
            NetPrintf(("prototunnel: [recv] received control packet\n"));
        }
        pPacketHead += 2;
        pPacketData += uPktSize;
    }
    return 0;
}
// ARTIST82B2F368 (prototunnel.c:1321): open and bind the tunnel socket.
static s32 _ProtoTunnelSocketOpen(ProtoTunnelRefT* pProtoTunnel, s32 iPort)
{
    sockaddr BindAddr;
    s32 iResult;

    if ((pProtoTunnel->pSocket = SocketOpen(AF_INET, SOCK_DGRAM, IPPROTO_VDP)) == 0)
    {
        NetPrintf(("prototunnel: unable to open socket\n"));
        return -1;
    }

    SockaddrInit(&BindAddr, AF_INET);
    SockaddrInSetPort(&BindAddr, iPort);
    if ((iResult = SocketBind(pProtoTunnel->pSocket, &BindAddr, sizeof(BindAddr))) != 0)
    {
        NetPrintf(("prototunnel: error %d binding to port %d, trying random\n", iResult, iPort));
        SockaddrInSetPort(&BindAddr, 0);
        if ((iResult = SocketBind(pProtoTunnel->pSocket, &BindAddr, sizeof(BindAddr))) != 0)
        {
            NetPrintf(("prototunnel: error %d binding to port\n", iResult));
            SocketClose(pProtoTunnel->pSocket);
            pProtoTunnel->pSocket = 0;
            return -1;
        }
    }

    SocketInfo(pProtoTunnel->pSocket, 'bind', 0, &BindAddr, sizeof(BindAddr));
    iPort = SockaddrInGetPort(&BindAddr);
    NetPrintf(("prototunnel: bound socket to port %d\n", iPort));
    pProtoTunnel->uTunnelPort = iPort;

    SocketCallback(pProtoTunnel->pSocket, 2, 100, pProtoTunnel, _ProtoTunnelRecvCallback);
    return 0;
}
ProtoTunnelRefT* ProtoTunnelCreate(s32 iMaxTunnels,s32 iTunnelPort)
{
    s32 iMemGroup=DirtyMemGroupQuery();
    s32 iRefSize=sizeof(ProtoTunnelRefT)+(iMaxTunnels-1)*sizeof(ProtoTunnelT);
    ProtoTunnelRefT* pRef=(ProtoTunnelRefT*)DirtyMemAlloc(iRefSize,PROTOTUNNEL_MEMID,iMemGroup);
    if (!pRef) { NetPrintf(("prototunnel: could not allocate module state\n")); return 0; }
    memset(pRef,0,iRefSize);
    pRef->iMemGroup=iMemGroup; pRef->iMaxTunnels=(s8)iMaxTunnels;
    pRef->uTunnelPort=iTunnelPort; pRef->uVirtualAddr=0x01000000; pRef->eMode=2;
    if (_ProtoTunnelSocketOpen(pRef,iTunnelPort)<0) { DirtyMemFree(pRef,PROTOTUNNEL_MEMID,pRef->iMemGroup); return 0; }
    NetCritInit(&pRef->TunnelsCritS,"prototunnel-global-send");
    NetCritInit(&pRef->TunnelsCritR,"prototunnel-global-recv");
    SocketControl(0,0x73646362,0,(void*)_ProtoTunnelSendCallback,pRef);
    pRef->uLastFlush=NetTick();
    return pRef;
}
void ProtoTunnelDestroy(ProtoTunnelRefT* pRef)
{
    SocketControl(0,0x73646362,0,0,0);
    SocketClose(pRef->pSocket);
    NetCritKill(&pRef->TunnelsCritR); NetCritKill(&pRef->TunnelsCritS);
    DirtyMemFree(pRef,PROTOTUNNEL_MEMID,pRef->iMemGroup);
}
s32 ProtoTunnelAlloc(ProtoTunnelRefT* pRef,ProtoTunnelInfoT* pInfo,const char* pKey)
{
    ProtoTunnelT* pTunnel;
    s32 i;
    NetCritEnter(&pRef->TunnelsCritS); NetCritEnter(&pRef->TunnelsCritR);
    for (i=0;i<pRef->iNumTunnels;++i) {
        pTunnel=&pRef->Tunnels[i];
        if (pTunnel->Info.uRemoteClientId == pInfo->uRemoteClientId) {
            // ARTIST 82B2E1D0 through 82B2E23C keeps the requested client ID and snapshots
            // the assigned tunnel ID before logging.
            s32 keyIndex, freeKey;
            s32 result = (s32)(pTunnel->uVirtualAddr);
            NetPrintf(("prototunnel: refcounting tunnel with id=0x%08x key=%s clientId=0x%08x\n", pTunnel->uVirtualAddr, pKey, pInfo->uRemoteClientId));
            ++pTunnel->uRefCount;
            keyIndex = 0;
            freeKey = -1;
            do {
                if (!strcmp(pKey, pTunnel->aKeyList[keyIndex]))
                    NetPrintf(("prototunnel: warning - duplicate key %s on alloc\n", pKey));
                if (freeKey == -1 && !pTunnel->aKeyList[keyIndex][0])
                    freeKey = keyIndex;
            } while (++keyIndex < 8);
            if (freeKey != -1)
                ds_strnzcpy(pTunnel->aKeyList[freeKey], pKey, 128);
            else {
                NetPrintf(("prototunnel: error - key overflow on alloc\n"));
                result = -1;
            }
            NetCritLeave(&pRef->TunnelsCritR);
            NetCritLeave(&pRef->TunnelsCritS);
            return result;
        }
    }
    if (pRef->iNumTunnels==pRef->iMaxTunnels) {
        NetPrintf(("prototunnel: could not allocate a new tunnel\n"));
        NetCritLeave(&pRef->TunnelsCritR); NetCritLeave(&pRef->TunnelsCritS); return -1;
    }
    pTunnel=&pRef->Tunnels[pRef->iNumTunnels++];
    memset(pTunnel,0,sizeof(*pTunnel)); memcpy(&pTunnel->Info,pInfo,sizeof(*pInfo));
    NetCritInit(&pTunnel->PacketCrit,"prototunnel-tunnel");
    CryptArc4Init(&pTunnel->CryptSendState,(const u8*)pKey,(s32)strlen(pKey),1);
    ds_strnzcpy(pTunnel->aKeyList[0],pKey,128);
    pTunnel->uRefCount=1; pTunnel->Info.aPortFlags[7]=1; pTunnel->bSendCtrlInfo=1;
    pTunnel->uVirtualAddr=pRef->uVirtualAddr++;
    if (!pTunnel->Info.uRemotePort) pTunnel->Info.uRemotePort=(u16)pRef->uTunnelPort;
    pTunnel->uLastStatUpdate=NetTick();
    NetCritLeave(&pRef->TunnelsCritR); NetCritLeave(&pRef->TunnelsCritS);
    NetPrintf(("prototunnel: creating map to remote client %s:%d (id=0x%08x)\n",SocketInAddrGetText(pTunnel->Info.uRemoteAddr),pTunnel->Info.uRemotePort,pTunnel->Info.uRemoteClientId));
    for (i=0;i<8 && pTunnel->Info.aRemotePortList[i];++i) NetPrintf(("prototunnel: [%d] %d\n",i,pTunnel->Info.aRemotePortList[i]));
    NetPrintf(("prototunnel: allocated tunnel with id 0x%08x key=%s\n",pTunnel->uVirtualAddr,pTunnel->aKeyList[0]));
    return (s32)pTunnel->uVirtualAddr;
}
void ProtoTunnelFree(ProtoTunnelRefT* pRef,u32 id,const char* key)
{
    ProtoTunnelT* pTunnel;
    s32 iTunnel, iKey, k;
    u32 bFound = 0;
    NetCritEnter(&pRef->TunnelsCritS); NetCritEnter(&pRef->TunnelsCritR);
    for (iTunnel = 0, pTunnel = pRef->Tunnels; iTunnel < pRef->iNumTunnels; ++iTunnel, ++pTunnel) {
        if (pTunnel->uVirtualAddr!=id) continue;
        bFound = 1;
        if (pTunnel->uRefCount==1) {
            NetPrintf(("prototunnel: freeing tunnel 0x%08x\n",id));
            _ProtoTunnelBufferSend(pRef,pTunnel); NetCritKill(&pTunnel->PacketCrit);
            if (iTunnel!=pRef->iNumTunnels-1) memmove(pTunnel,pTunnel+1,(pRef->iNumTunnels-iTunnel-1)*sizeof(*pTunnel));
            --pRef->iNumTunnels;
        } else {
            NetPrintf(("prototunnel: decrementing refcount of tunnel 0x%08x (clientId=0x%08x)\n",id,pTunnel->Info.uRemoteClientId));
            iKey=0;
            for (;iKey<8;++iKey) if (!strcmp(key,pTunnel->aKeyList[iKey])) { memset(pTunnel->aKeyList[iKey],0,128); break; }
            // ARTIST 82B2E5C8 compares the stored key number to an 8-bit index.
            if (pTunnel->uSendKey == (u8)iKey) {
                NetPrintf(("prototunnel: free of current send key; picking another\n"));
                for (k=0;k<8;++k) if (pTunnel->aKeyList[k][0]) {
                    NetPrintf(("prototunnel: picking key %d (%s) offset=%d\n",k,pTunnel->aKeyList[k],pTunnel->uSendOffset));
                    CryptArc4Init(&pTunnel->CryptSendState,(const u8*)pTunnel->aKeyList[k],(s32)strlen(pTunnel->aKeyList[k]),1);
                    CryptArc4Advance(&pTunnel->CryptSendState,pTunnel->uSendOffset*4);
                    pTunnel->uSendKey=(u8)k; break;
                }
            } else if (iKey==8) NetPrintf(("prototunnel: could not find key %s in key list on free\n",key));
            --pTunnel->uRefCount;
        }
        break;
    }
    if (pRef->iNumTunnels>0 && !bFound) NetPrintf(("prototunnel: could not find tunnel with id 0x%08x to free\n",id));
    NetCritLeave(&pRef->TunnelsCritR); NetCritLeave(&pRef->TunnelsCritS);
}
// ARTIST 82B2E6D0. The original accepts the caller's packet length without
// checking it against this local buffer; retain that inherited input behavior.
s32 ProtoTunnelValidatePacket(ProtoTunnelRefT* pProtoTunnel, ProtoTunnelT* pTunnel, u8* pOutputData, const u8* pPacketData, s32 iPacketSize, const char* pKey)
{
    u8 aPacketData[1264], *_pPacketData;
    s32 iEncryptedSize, iNumPackets, iPacketOffset, iSubPacketSize;
    CryptArc4T CryptRecvState;
    u32 uRecvOffset;

    if (pProtoTunnel->eMode != 0)
    {
        if (pOutputData != 0)
        {
            memcpy(pOutputData, pPacketData, iPacketSize);
        }
        return _ProtoTunnelValidatePacket(pPacketData, iPacketSize);
    }

    memcpy(aPacketData, pPacketData, iPacketSize);
    _pPacketData = aPacketData;
    uRecvOffset = (_pPacketData[0] << 8) | _pPacketData[1];
    CryptArc4Init(&CryptRecvState, (const u8*)pKey, (s32)strlen(pKey), 1);

    if (uRecvOffset != 0)
    {
        s32 iRecvDiff = uRecvOffset;
        NetPrintf(("prototunnel: stream skip %d bytes\n", iRecvDiff * 4));
        CryptArc4Advance(&CryptRecvState, iRecvDiff * 4);
    }

    uRecvOffset = 0;
    _pPacketData += 2;
    for (iPacketOffset = 2, iNumPackets = 0, iEncryptedSize = 0; iPacketOffset < iPacketSize; ++iNumPackets)
    {
        CryptArc4Apply(&CryptRecvState, _pPacketData, 2);
        uRecvOffset += 2;
        iSubPacketSize = (_pPacketData[0] << 4) | (_pPacketData[1] >> 4);
        iPacketOffset += iSubPacketSize + 2;
        if (pTunnel->Info.aPortFlags[_pPacketData[1] & 0xf] & 1)
        {
            iEncryptedSize += iSubPacketSize;
        }
        _pPacketData += 2;
    }

    if (iPacketOffset != iPacketSize)
    {
        NetPrintf(("prototunnel: [recv] mismatched size in received packet (%d received, %d decoded)\n", iPacketSize, iPacketOffset));
        return -1;
    }

    if (pOutputData != 0)
    {
        if (iEncryptedSize > 0)
        {
            CryptArc4Apply(&CryptRecvState, _pPacketData, iEncryptedSize);
        }
        memcpy(pOutputData, aPacketData, iPacketSize);
    }
    return iNumPackets;
}
s32 ProtoTunnelControl(ProtoTunnelRefT* pRef,s32 iControl,s32 iValue,s32 iValue2,const void* pValue)
{
    if (iControl==0x636c6964) { NetPrintf(("prototunnel: setting local clientId=0x%08x\n",iValue)); pRef->uLocalClientId=iValue; return 0; }
    if (iControl==0x64726f70) { pRef->iPacketDrop=iValue; return 0; }
    if (iControl==0x666c7368) {
        s32 i;
        NetCritEnter(&pRef->TunnelsCritS); NetCritEnter(&pRef->TunnelsCritR);
        for (i=0;i<pRef->iNumTunnels;++i) {
            ProtoTunnelT* pTunnel=&pRef->Tunnels[i];
            if (pTunnel->uVirtualAddr==(u32)iValue) {
                NetPrintf(("prototunnel: explicitly flushing tunnel 0x%08x\n",pTunnel->uVirtualAddr));
                _ProtoTunnelBufferSend(pRef,pTunnel); break;
            }
        }
        NetCritLeave(&pRef->TunnelsCritR); NetCritLeave(&pRef->TunnelsCritS); return 0;
    }
    if (iControl==0x6d6f6465) { pRef->eMode=iValue; return 0; }
    if (iControl==0x72617465) { pRef->uFlushRate=iValue; return 0; }
    if (iControl==0x7370616d) { pRef->iVerbosity=(s8)iValue; return 0; }
    return SocketControl(0,iControl,iValue,0,0);
}
void ProtoTunnelUpdate(ProtoTunnelRefT* pRef)
{
    u32 tick=NetTick();
    if ((s32)(tick-pRef->uLastFlush)>=(s32)pRef->uFlushRate) {
        s32 i;
        NetCritEnter(&pRef->TunnelsCritS); NetCritEnter(&pRef->TunnelsCritR);
        for (i=0;i<pRef->iNumTunnels;++i) _ProtoTunnelBufferSend(pRef,&pRef->Tunnels[i]);
        NetCritLeave(&pRef->TunnelsCritR); NetCritLeave(&pRef->TunnelsCritS);
        pRef->uLastFlush=tick;
    }
}
