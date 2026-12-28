// DirtySDK 5.5.3 core/source/comm/commudp.c, a C file as DWARF has it (ARTIST 0x82B3DF00..0x82B404F8).

#include "commall_x360_internal.h"
#include "dirtylib_x360_internal.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtynet.h"
#include <stddef.h>
#include <string.h>

typedef struct sockaddr sockaddr;   // DirtySDK is C

typedef struct CommUDPRef CommUDPRef;
struct CommUDPRef
{
    CommRef common;
    CommUDPRef* next; SocketT* socket; sockaddr peer;
    s32 state; u32 connectionId, clientId, remoteId;
    s32 recvStride, recvSize, recvHead, recvTail; u8* recvBuffer;
    u32 recvSequence, recvUnreliable, recvUnused; s32 recvPending;
    s32 sendStride, sendSize, sendHead, sendTail, sendNext; u8* sendBuffer;
    u32 sendSequence, sendUnreliable; s32 sendError; u32 sendTick, recvTick;
    u32 idleTick;
    // DWARF commudp.h:94 declares the callback count volatile (`int32_t volatile callback`); ARTIST82B3F190 reads it twice.
    volatile s32 callbackDepth;
    u32 callbackFlags; void (*callback)(CommRef*, s32);
};
// commudp.c:99 and :116: a packet as it is queued, and its head alone.
typedef struct RawUDPPacketT RawUDPPacketT;
struct RawUDPPacketT
{
    struct { s32 len; u32 when; } head;
    struct { u32 seq, ack, scid, tcid; u8 data[1252]; } body;
};
typedef struct RawUDPPacketHeadT RawUDPPacketHeadT;
struct RawUDPPacketHeadT
{
    struct { s32 len; u32 when; } head;
    struct { u32 seq, ack, scid, tcid; } body;
};
CGS_STATIC_ASSERT((sizeof(CommRef) == 124), "ARTIST CommRef size");
CGS_STATIC_ASSERT((sizeof(CommUDPRef) == 260), "ARTIST CommUDP size");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, common) == 0), "ARTIST CommRef base offset");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, state) == 148), "ARTIST CommUDP state");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, recvBuffer) == 180), "ARTIST receive buffer");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, sendBuffer) == 220), "ARTIST send buffer");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, callback) == 256), "ARTIST callback");
CGS_STATIC_ASSERT((sizeof(RawUDPPacketHeadT) == 24), "ARTIST packet prefix");
// DecFIGS commudp.c:210-:222 declares the module's variables. ARTIST .bss: g_missed 0x8324EE60, g_inevent 0x8324EE64,
// _CommUDPProcessOutput's static packet 0x8324EE68, _CommUDPThreadData's static packet 0x8324F368, g_crit 0x8324F864,
// g_link 0x8324F88C.
static CommUDPRef* g_link = 0;
static NetCritT g_crit;
static s32 g_missed;
static s32 g_inevent;
static const char* g_strConnNames[6] = {
    "RAW_PACKET_INVALID", "RAW_PACKET_INIT", "RAW_PACKET_CONN",
    "RAW_PACKET_DISC", "RAW_PACKET_NAK", "RAW_PACKET_POKE"
};

#define COMMUDP_MEM_ID 'cudp'
u32 CommUDPTick(CommRef*);
s32 CommUDPListen(CommRef*, const char*);
s32 CommUDPConnect(CommRef*, const char*);
s32 CommUDPSend(CommRef*, const void*, s32, u32);
s32 SocketClose(SocketT*);
s32 SocketRecvfrom(SocketT*, char*, s32, s32, sockaddr*, s32*);
u32 SocketGetLocalAddr(void);
const char* SocketInAddrGetText(u32);
SocketT* SocketOpen(s32, s32, s32);
s32 SocketBind(SocketT*, const sockaddr*, s32);
s32 SocketInfo(SocketT*, s32, s32, void*, s32);
s32 SocketCallback(SocketT*, s32, s32, void*, s32 (*)(SocketT*, s32, void*));
s32 SockaddrInParse2(u32*, s32*, s32*, const char*);
s32 SockaddrCompare(const sockaddr*, const sockaddr*);
s32 SocketSendto(SocketT*, const char*, s32, s32, const sockaddr*, s32);
u32 SocketHtonl(u32); u32 SocketNtohl(u32);

// commudp.c:281
static void _CommUDPSetSocket(CommUDPRef* ref, SocketT* socket)
{
    ref->socket = socket;
    ref->common.sockptr = socket;
}
// commudp.c:303
static void _CommUDPSetConnID(CommUDPRef* ref, const char* pStrConn)
{
    const char* pConnID = strchr(pStrConn, '#');
    if (pConnID != 0)
    {
        ref->connectionId = NetHash(pConnID + 1);
    }
}
// commudp.c:331
static void _CommUDPResetTransfer(CommUDPRef* ref)
{
    ref->sendHead = 0;
    ref->sendTail = 0;
    ref->sendNext = 0;
    ref->sendSequence = 256;
    ref->sendUnreliable = 128;
    ref->recvHead = 0;
    ref->recvTail = 0;
    ref->recvSequence = 256;
    ref->recvUnreliable = 128;
    ref->recvPending = 0;
    ref->sendTick = NetTick() - 5000;
    ref->recvTick = NetTick() - 5000;
}

// ARTIST82B3DF00 (commudp.c:247, _CommUDPSetAddrInfo): record both addresses of the connection.
static void CommUDPRememberPeer(CommUDPRef* ref, sockaddr* sin)
{
    sockaddr SockAddr;

    ref->common.peerip = SockaddrInGetAddr(sin);
    ref->common.peerport = SockaddrInGetPort(sin);
    SocketInfo(ref->socket, 'bind', 0, &SockAddr, sizeof(SockAddr));
    ref->common.hostip = SocketGetLocalAddr();
    ref->common.hostport = SockaddrInGetPort(&SockAddr);
    NetPrintfCode("commudp: peer=%s:%d ", SocketInAddrGetText(ref->common.peerip), ref->common.peerport);
    NetPrintfCode("commudp: host=%s:%d\n", SocketInAddrGetText(ref->common.hostip), ref->common.hostport);
}
// commudp.c:378, inlined at ARTIST82B3E084. X360 only behind the first line: what the ports add to the header, the padding to
// eight bytes and 16 more; ARTIST 0x82B3E104 adds the padding to the header size before the running total.
static s32 _CommUDPOverhead(CommUDPRef* ref, s32 pktlen)
{
    s32 overhead = 28;
    if (ref->common.hostport != 1000 || ref->common.peerport != 1000)
    {
        if (ref->common.hostport > 1000 && ref->common.hostport < 1255 &&
            ref->common.peerport > 1000 && ref->common.peerport < 1255) overhead += 2;
        else overhead += 4;
    }
    overhead += (8 - (pktlen % 8)) % 8;
    return overhead + 16;
}
// ARTIST82B3DFD8 (commudp.c:432): send one packet and account for it.
static s32 _CommUDPWrite(CommUDPRef* ref, RawUDPPacketT* packet, sockaddr* peeraddr, u32 currtick)
{
    s32 err;
    s32 len = packet->head.len + sizeof(packet->body) - sizeof(packet->body.data);

    packet->body.seq = SocketHtonl(packet->body.seq);
    packet->body.ack = SocketHtonl(packet->body.ack);
    packet->body.scid = SocketHtonl(ref->clientId);
    packet->body.tcid = SocketHtonl(ref->remoteId);

    err = SocketSendto(ref->socket, (const char*)(&packet->body), len, 0, peeraddr, sizeof(*peeraddr));

    packet->body.seq = SocketNtohl(packet->body.seq);
    packet->body.ack = SocketNtohl(packet->body.ack);

    if (err == len)
    {
        ref->sendTick = currtick;
        ref->common.datasent += len;
        ref->common.packsent += 1;
        ref->common.overhead += _CommUDPOverhead(ref, len);
        if (packet->body.seq >= 256)
        {
            ref->recvPending = 0;
        }
    }
    else
    {
        NetPrintfCode("commudp: SocketSendto() returned %d\n", err);
        ref->sendError = err;
        err = -1;
    }
    return err;
}
// ARTIST82B3E150 (commudp.c:515): send the disconnect packet and close.
static s32 _CommUDPClose(CommUDPRef* ref, u32 currtick)
{
    RawUDPPacketHeadT packet;

    if (ref->state == 4)
    {
        if (ref->sendNext != ref->sendHead)
        {
            NetPrintfCode("commudp: unsent data pending\n");
        }
        else if (ref->sendTail != ref->sendHead)
        {
            NetPrintfCode("commudp: unacked data pending\n");
        }
        packet.head.len = 0;
        packet.body.seq = 3;
        packet.body.ack = ref->connectionId;
        _CommUDPWrite(ref, (RawUDPPacketT*)&packet, &ref->peer, currtick);
    }
    NetPrintfCode("commudp: closed connection\n");
    ref->connectionId = 0;
    ref->state = 5;
    return 0;
}
// ARTIST82B3E1F0 (commudp.c:566): handle the connection packets.
static void _CommUDPProcessSetup(CommUDPRef* ref, const RawUDPPacketT* packet, sockaddr* sin, u32 currtick)
{
    if (packet->body.ack != ref->connectionId)
    {
        NetPrintfCode("commudp: warning - connident mismatch (expected=0x%08x got=0x%08x)\n", ref->connectionId, packet->body.ack);
        if (packet->body.seq == 1)
        {
            ref->state = 5;
        }
        return;
    }

    ref->recvTick = currtick - 1000;

    if ((packet->body.seq == 1) || (packet->body.seq == 5))
    {
        RawUDPPacketHeadT connpacket;

        CommUDPRememberPeer(ref, sin);
        NetPrintfCode("commudp: sending CONN packet to %s:%d connident=0x%08x\n",
            SocketInAddrGetText(SockaddrInGetAddr(&ref->peer)), SockaddrInGetPort(&ref->peer), ref->connectionId);
        connpacket.head.len = 0;
        connpacket.body.seq = 2;
        connpacket.body.ack = ref->connectionId;
        _CommUDPWrite(ref, (RawUDPPacketT*)&connpacket, &ref->peer, currtick);
        return;
    }
    if (packet->body.seq == 2)
    {
        if (ref->state == 2)
        {
            CommUDPRememberPeer(ref, sin);
            ref->state = 4;
        }
        return;
    }
    if (packet->body.seq == 3)
    {
        if (ref->state == 4)
        {
            ref->state = 5;
        }
        NetPrintfCode("commudp: received DISC packet\n");
    }
}
// commudp.c:648, inlined at ARTIST82B3EE10
static void _CommUDPProcessInit(CommUDPRef* ref, u32 currtick)
{
    RawUDPPacketHeadT packet;

    NetPrintfCode("commudp: sending INIT packet to %s:%d connident=0x%08x clientident=0x%08x\n",
        SocketInAddrGetText(SockaddrInGetAddr(&ref->peer)), SockaddrInGetPort(&ref->peer), ref->connectionId, ref->clientId);
    packet.head.len = 0;
    packet.body.seq = 1;
    packet.body.ack = ref->connectionId;
    _CommUDPWrite(ref, (RawUDPPacketT*)&packet, &ref->peer, currtick);
}
// ARTIST82B3E358 (commudp.c:683): send the unsent packets, with earlier unacknowledged ones packed behind them.
static void _CommUDPProcessOutput(CommUDPRef* ref, u32 currtick)
{
    s32 index, count;
    s32 tlimit;
    s32 plimit;
    static RawUDPPacketT multi;
    RawUDPPacketT* buffer;
    static u32 mlimit = 0x20000000;

    tlimit = 2048;
    for (index = ref->sendTail; index != ref->sendNext; index = (index + ref->sendStride) % ref->sendSize)
    {
        tlimit -= ((RawUDPPacketT*)(ref->sendBuffer + index))->head.len;
    }
    if ((tlimit < 256) && (currtick - ref->sendTick > 250))
    {
        tlimit = 256;
    }

    while (tlimit > 0)
    {
        plimit = SocketInfo(0, 'maxp', 0, 0, 0) - 16;
        if (plimit > tlimit)
        {
            plimit = tlimit;
        }

        for (count = 0; (count < 8) && (plimit > 0) && (ref->sendNext != ref->sendHead); ++count)
        {
            buffer = (RawUDPPacketT*)(ref->sendBuffer + ref->sendNext);
            plimit -= buffer->head.len + 1;
            if ((count > 0) && (plimit <= 0))
            {
                break;
            }
            ref->sendNext = (ref->sendNext + ref->sendStride) % ref->sendSize;
            if (buffer->head.len > 250)
            {
                ++count;
                break;
            }
        }
        if (count == 0)
        {
            break;
        }

        index = (ref->sendNext + ref->sendSize - ref->sendStride) % ref->sendSize;
        buffer = (RawUDPPacketT*)(ref->sendBuffer + index);
        memcpy(&multi, buffer, buffer->head.len + sizeof(*buffer) - sizeof(buffer->body.data));

        for (--count; count > 0; --count)
        {
            index = (index + ref->sendSize - ref->sendStride) % ref->sendSize;
            buffer = (RawUDPPacketT*)(ref->sendBuffer + index);
            if (ref->common.SendCallback != 0)
            {
                ref->common.SendCallback(&ref->common, buffer->body.data, buffer->head.len, 0);
            }
            multi.body.seq += 0x10000000;
            memcpy(multi.body.data + multi.head.len, buffer->body.data, buffer->head.len);
            multi.head.len += buffer->head.len;
            multi.body.data[multi.head.len++] = (u8)(buffer->head.len);
        }

        while ((index != ref->sendTail) && (multi.body.seq <= mlimit))
        {
            index = (index + ref->sendSize - ref->sendStride) % ref->sendSize;
            buffer = (RawUDPPacketT*)(ref->sendBuffer + index);
            if (multi.head.len + buffer->head.len > 64)
            {
                break;
            }
            if (ref->common.SendCallback != 0)
            {
                ref->common.SendCallback(&ref->common, buffer->body.data, buffer->head.len, 0);
            }
            multi.body.seq += 0x10000000;
            memcpy(multi.body.data + multi.head.len, buffer->body.data, buffer->head.len);
            multi.head.len += buffer->head.len;
            multi.body.data[multi.head.len++] = (u8)(buffer->head.len);
        }

        if (index == ref->sendTail)
        {
            mlimit = 0x20000000;
        }
        else
        {
            mlimit = (mlimit < 0x80000000) ? mlimit * 2 : 0xf0000000;
        }

        ref->recvUnused = ref->recvSequence;
        multi.body.ack = ref->recvUnused - 1;
        if (_CommUDPWrite(ref, &multi, &ref->peer, currtick) < 0)
        {
            break;
        }
        tlimit -= multi.head.len;
    }
}
// ARTIST82B3E700 (commudp.c:810): free acknowledged packets, and restart from the oldest one on a NAK.
static void _CommUDPProcessFlow(CommUDPRef* ref, RawUDPPacketHeadT* packet, u32 currtick)
{
    RawUDPPacketT* buffer;
    s32 nak = (packet->body.seq == 4);
    u32 ack = nak ? packet->body.ack - 1 : packet->body.ack;

    while (ref->sendTail != ref->sendHead)
    {
        buffer = (RawUDPPacketT*)(ref->sendBuffer + ref->sendTail);
        if (ack < buffer->body.seq)
        {
            break;
        }
        if (ref->sendNext == ref->sendTail)
        {
            ref->sendNext = (ref->sendNext + ref->sendStride) % ref->sendSize;
        }
        ref->sendTail = (ref->sendTail + ref->sendStride) % ref->sendSize;
    }
    if (nak)
    {
        ref->sendNext = ref->sendTail;
        _CommUDPProcessOutput(ref, currtick);
    }
}
// ARTIST82B3E808 (commudp.c:867): put a data packet in the receive queue.
static s32 _CommUDPProcessInput(CommUDPRef* ref, RawUDPPacketHeadT* packet, u8* data, u32 currtick)
{
    RawUDPPacketT* buffer;

    if ((ref->recvHead + ref->recvStride) % ref->recvSize == ref->recvTail)
    {
        NetPrintfCode("commudp: input buffer overflow\n");
        return 2;
    }

    if ((packet->body.seq >= 128) && (packet->body.seq < 256))
    {
        s32 queuepos = (ref->recvSize - ref->recvTail + ref->recvHead) % ref->recvSize;
        s32 pktsfree = (ref->recvSize - queuepos) / ref->recvStride;
        s32 delta = (packet->body.seq - ref->recvUnreliable) & 127;

        if ((packet->body.seq > ref->recvUnreliable) || (delta < 32))
        {
            ref->common.packlost += delta;
        }
        ref->recvUnreliable = packet->body.seq + 1;
        if (ref->recvUnreliable >= 256)
        {
            ref->recvUnreliable -= 128;
        }
        if (pktsfree <= 4)
        {
            return 2;
        }
    }
    else
    {
        if (packet->body.seq < ref->recvSequence)
        {
            return 0;
        }
        if (packet->body.seq > ref->recvSequence)
        {
            ref->common.packlost += packet->body.seq - ref->recvSequence;
            packet->body.seq = 4;
            packet->body.ack = ref->recvSequence;
            packet->head.len = 0;
            _CommUDPWrite(ref, (RawUDPPacketT*)packet, &ref->peer, currtick);
            return -1;
        }
        if (packet->head.len == 0)
        {
            return 0;
        }
    }

    buffer = (RawUDPPacketT*)(ref->recvBuffer + ref->recvHead);
    memcpy(buffer, packet, sizeof(*packet));
    memcpy(buffer->body.data, data, packet->head.len);
    ref->callbackDepth += 1;
    ref->recvHead = (ref->recvHead + ref->recvStride) % ref->recvSize;
    if (packet->body.seq >= 256)
    {
        ref->recvSequence += 1;
        ref->recvPending += buffer->head.len;
    }
    ref->callbackFlags |= 1;
    if (ref->common.RecvCallback != 0)
    {
        ref->common.RecvCallback(&ref->common, buffer->body.data, buffer->head.len, buffer->head.when);
    }
    ref->callbackDepth -= 1;
    return 1;
}
// commudp.c:985, inlined at ARTIST82B3EFC8
static void _CommUDPProcessPoke(CommUDPRef* ref, u32 currtick)
{
    RawUDPPacketHeadT packet;

    NetPrintfCode("commudp: sending POKE packet to %s:%d connident=0x%08x clientident=0x%08x\n",
        SocketInAddrGetText(SockaddrInGetAddr(&ref->peer)), SockaddrInGetPort(&ref->peer), ref->connectionId, ref->clientId);
    packet.head.len = 0;
    packet.body.seq = 5;
    packet.body.ack = ref->connectionId;
    _CommUDPWrite(ref, (RawUDPPacketT*)&packet, &ref->peer, currtick);
}
// commudp.c:1022, inlined in _CommUDPThreadData: resend the last packet, or send an empty one that acknowledges.
static void _CommUDPProcessAlive(CommUDPRef* ref, u32 currtick)
{
    RawUDPPacketHeadT packet;

    if ((ref->sendTail != ref->sendHead) && (ref->sendNext == ref->sendHead))
    {
        ref->sendNext = (ref->sendNext + ref->sendSize - ref->sendStride) % ref->sendSize;
        _CommUDPProcessOutput(ref, currtick);
    }
    else
    {
        packet.head.len = 0;
        packet.body.seq = ref->sendSequence;
        ref->recvUnused = ref->recvSequence;
        packet.body.ack = ref->recvUnused - 1;
        _CommUDPWrite(ref, (RawUDPPacketT*)&packet, &ref->peer, currtick);
    }
}
// ARTIST82B3EA58 (commudp.c:1067, _CommUDPFlush): resend every packet that is not acknowledged yet.
static u32 CommUDPFlush(CommUDPRef* ref, u32 limit, u32 currtick)
{
    s32 iNumPackets;
    s32 index;
    RawUDPPacketT* buffer;

    iNumPackets = ((ref->sendHead + ref->sendSize - ref->sendTail) % ref->sendSize) / ref->sendStride;
    NetPrintfCode("commudp: flushing %d packets in send queue\n", iNumPackets);
    for (index = ref->sendTail; index != ref->sendNext; index = (index + ref->sendStride) % ref->sendSize)
    {
        buffer = (RawUDPPacketT*)(ref->sendBuffer + index);
        _CommUDPWrite(ref, buffer, &ref->peer, currtick);
    }
    return iNumPackets;
}
// ARTIST82B3EB40 (commudp.c:1104): receive one packet, hand it to its connection, and run every connection's timers.
static s32 _CommUDPThreadData(u32 currtick)
{
    s32 len;
    s32 count = 0;
    CommUDPRef* ref;
    CommUDPRef* pListen = 0;
    sockaddr sin;
    static RawUDPPacketT packet;
    SocketT* pSocket;
    u32 connidentmatch;

    memset(&sin, 0, sizeof(sin));

    packet.head.len = -1;
    for (ref = g_link, pSocket = 0; ref != 0; ref = ref->next)
    {
        if ((ref->socket != 0) && (ref->socket != pSocket))
        {
            pSocket = ref->socket;
            len = sizeof(sin);
            len = SocketRecvfrom(pSocket, (char*)(&packet.body), sizeof(packet.body), 0, &sin, &len);
            if (len > 0)
            {
                packet.head.len = len - (sizeof(packet.body) - sizeof(packet.body.data));
                packet.head.when = SockaddrInGetMisc(&sin);
                packet.body.seq = SocketNtohl(packet.body.seq);
                packet.body.ack = SocketNtohl(packet.body.ack);
                if ((packet.body.seq == 2) || (packet.body.seq == 1) || (packet.body.seq == 5))
                {
                    NetPrintfCode("commudp: got %s connident=0x%08x len=%d\n", g_strConnNames[packet.body.seq], packet.body.ack, packet.head.len);
                }
                packet.body.scid = SocketNtohl(packet.body.scid);
                packet.body.tcid = SocketNtohl(packet.body.tcid);
                ++count;
                break;
            }
        }
    }

    for (ref = g_link; ref != 0; ref = ref->next)
    {
        currtick = NetTick();

        if ((pListen == 0) && (pSocket == ref->socket) && (ref->state == 3) && (packet.head.len >= 0) &&
            ((packet.body.seq == 1) || (packet.body.seq == 2)) && (ref->connectionId == packet.body.ack))
        {
            pListen = ref;
        }

        connidentmatch = (packet.body.scid == ref->remoteId) && (packet.body.tcid == ref->clientId);

        if ((packet.head.len >= 0) && (ref->state != 3) && (ref->state != 5) && (pSocket == ref->socket) &&
            (SockaddrCompare(&ref->peer, &sin) == 0) && connidentmatch)
        {
            ref->common.datarcvd += packet.head.len;
            ref->common.packrcvd += 1;

            if ((ref->state == 2) && ((packet.body.seq == 128) || (packet.body.seq == 256)))
            {
                NetPrintfCode("commudp: transitioning to OPEN state due to received data from peer\n");
                ref->state = 4;
            }

            if ((packet.body.seq == 1) || (packet.body.seq == 5) || (packet.body.seq == 2) || (packet.body.seq == 3))
            {
                _CommUDPProcessSetup(ref, &packet, &sin, currtick);
            }
            else if (ref->state != 4)
            {
                continue;
            }
            else if (packet.body.seq == 4)
            {
                ref->recvTick = packet.head.when;
                _CommUDPProcessFlow(ref, (RawUDPPacketHeadT*)&packet, currtick);
            }
            else if (packet.body.seq > 0x10000000)
            {
                RawUDPPacketHeadT multi;
                u32 oldseq = ref->recvSequence;
                s32 count2 = packet.body.seq >> 28;

                multi.head.when = packet.head.when;
                multi.body.seq = (packet.body.seq & 0x0fffffff) - count2;
                multi.body.ack = packet.body.ack;
                for (ref->recvTick = packet.head.when; count2 >= 0; --count2)
                {
                    if (count2 > 0)
                    {
                        packet.head.len -= 1;
                        multi.head.len = packet.body.data[packet.head.len];
                    }
                    else
                    {
                        multi.head.len = packet.head.len;
                    }
                    packet.head.len -= multi.head.len;
                    _CommUDPProcessFlow(ref, &multi, currtick);
                    if (_CommUDPProcessInput(ref, &multi, packet.body.data + packet.head.len, currtick) < 0)
                    {
                        count2 = 0;
                    }
                    if ((count2 > 0) && (oldseq != ref->recvSequence))
                    {
                        oldseq = ref->recvSequence;
                    }
                    multi.body.seq += 1;
                }
            }
            else
            {
                ref->recvTick = packet.head.when;
                _CommUDPProcessFlow(ref, (RawUDPPacketHeadT*)&packet, currtick);
                _CommUDPProcessInput(ref, (RawUDPPacketHeadT*)&packet, packet.body.data, currtick);
            }
            packet.head.len = -1;
        }

        if ((ref->state == 2) && (currtick - ref->sendTick > 1000))
        {
            _CommUDPProcessInit(ref, currtick);
        }
        if ((ref->state == 4) && (ref->sendNext != ref->sendHead))
        {
            _CommUDPProcessOutput(ref, currtick);
        }
        if ((ref->state == 4) && (currtick - ref->recvTick > 120000) && (currtick - ref->sendTick < 2000))
        {
            NetPrintfCode("commudp: closing connection due to timeout\n");
            NetPrintfCode("commudp: tick=%d, rtick=%d, stick=%d\n", currtick, ref->recvTick, ref->sendTick);
            _CommUDPClose(ref, currtick);
        }
        // ARTIST82B3EF50 only: the PS3 build has no such test.
        if ((ref->sendError == -5) && ((ref->state == 4) || (ref->state == 2) || (ref->state == 3)))
        {
            NetPrintfCode("commudp: closing connection as host is unreachable\n");
            NetPrintfCode("commudp: tick=%d, rtick=%d, stick=%d\n", currtick, ref->recvTick, ref->sendTick);
            _CommUDPClose(ref, currtick);
            ref->sendError = 0;
        }
        if ((ref->state == 3) && (ref->peer.sa_family == AF_INET) && (currtick > ref->sendTick + 1000))
        {
            _CommUDPProcessPoke(ref, currtick);
        }
        if ((ref->callbackFlags == 0) && (currtick > ref->idleTick + 250))
        {
            ref->idleTick = currtick;
            ref->callbackFlags |= 4;
        }
        if ((ref->callbackDepth == 0) && (ref->callbackFlags != 0))
        {
            ref->callbackDepth += 1;
            if (ref->callback != 0)
            {
                ref->callback(&ref->common, ref->callbackFlags);
            }
            ref->callbackDepth -= 1;
            ref->callbackFlags = 0;
        }
        if ((ref->state == 4) && (ref->sendNext == ref->sendHead))
        {
            u32 timeout = currtick - ref->sendTick;

            if (((timeout > 150) && (ref->recvUnused != ref->recvSequence)) ||
                ((timeout > 150) && (ref->sendHead != ref->sendTail)) ||
                (timeout > 2500) || ((s32)(ref->recvPending) >= 2048))
            {
                ref->recvPending = 0;
                _CommUDPProcessAlive(ref, currtick);
            }
        }
    }

    if ((packet.head.len >= 0) && (sin.sa_family == AF_INET) &&
        ((packet.body.seq == 5) || (packet.body.seq == 1) || (packet.body.seq == 2)))
    {
        u32 bIgnored = 0;

        NetPrintfCode("commudp: received %s packet from %s:%d\n", g_strConnNames[packet.body.seq],
            SocketInAddrGetText(SockaddrInGetAddr(&sin)), SockaddrInGetPort(&sin));
        for (ref = g_link; ref != 0; ref = ref->next)
        {
            if (((ref->state == 2) || (ref->state == 3)) && (ref->peer.sa_family == AF_INET))
            {
                if (ref->connectionId == packet.body.ack)
                {
                    if ((pSocket == ref->socket) && (SockaddrInGetAddr(&ref->peer) == SockaddrInGetAddr(&sin)) &&
                        (SockaddrInGetPort(&ref->peer) != SockaddrInGetPort(&sin)))
                    {
                        NetPrintfCode("commudp: changing peer to %s:%d ", SocketInAddrGetText(SockaddrInGetAddr(&sin)), SockaddrInGetPort(&sin));
                        NetPrintfCode("(was expecting %s:%d)\n", SocketInAddrGetText(SockaddrInGetAddr(&ref->peer)), SockaddrInGetPort(&ref->peer));
                        memcpy(&ref->peer, &sin, sizeof(ref->peer));
                    }
                    break;
                }
                bIgnored = 1;
            }
        }
        if ((ref == 0) && (bIgnored == 1))
        {
            NetPrintfCode("commudp: ignoring %s packet with connident 0x%08x\n", g_strConnNames[packet.body.seq], packet.body.ack);
        }
    }

    if ((pListen != 0) && (packet.head.len >= 0) && ((packet.body.seq == 1) || (packet.body.seq == 2)))
    {
        s32 iPeerAddr = SockaddrInGetAddr(&pListen->peer);

        ref = pListen;
        if ((ref->connectionId == packet.body.ack) && ((iPeerAddr == 0) || (iPeerAddr == SockaddrInGetAddr(&sin))))
        {
            NetPrintfCode("commudp: transitioning to CONN state after receiving %s packet\n", g_strConnNames[packet.body.seq]);
            ref->state = 2;
            if (iPeerAddr == 0)
            {
                memcpy(&ref->peer, &sin, sizeof(ref->peer));
            }
            _CommUDPProcessSetup(ref, &packet, &sin, currtick);
        }
    }
    return count;
}
// ARTIST82B3F5B8 (commudp.c:1406): the socket's receive callback.
static s32 _CommUDPEvent(SocketT* sock, s32 flags, void* _ref)
{
    g_inevent = 1;
    if (NetCritTry(&g_crit))
    {
        u32 currtick = NetTick();
        while (_CommUDPThreadData(currtick) > 0)
        {
        }
        g_missed = 0;
        NetCritLeave(&g_crit);
    }
    else
    {
        ++g_missed;
    }
    g_inevent = 0;
    return 0;
}
s32 CommUDPUnlisten(CommRef* common)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    u32 currtick = NetTick();

    CommUDPFlush(ref, 200, currtick);
    if (ref->state == 3)
    {
        _CommUDPSetSocket(ref, 0);
    }
    if (ref->socket != 0)
    {
        _CommUDPClose(ref, currtick);
        SocketClose(ref->socket);
        _CommUDPSetSocket(ref, 0);
    }
    ref->state = 1;
    return 0;
}
s32 CommUDPUnconnect(CommRef* common)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    u32 currtick = NetTick();

    CommUDPFlush(ref, 200, currtick);
    if (ref->state == 3)
    {
        _CommUDPSetSocket(ref, 0);
    }
    if (ref->socket != 0)
    {
        _CommUDPClose(ref, currtick);
        SocketClose(ref->socket);
        _CommUDPSetSocket(ref, 0);
    }
    ref->state = 1;
    return 0;
}
// commudp.c:2047 (ARTIST 0x82B2A960, one body shared by the comm modules)
u32 CommUDPTick(CommRef* common)
{
    return NetTick();
}

// The original Unresolve slot is the shared single-instruction return at 82AD5078.
static void CommUDPOriginalUnresolve(CommRef* ref) {}
s32 CommUDPResolve(CommRef* ref, const char* addr, char* buf, s32 len, char div)
{
    NetPrintfCode("commudp: resolve functionality not supported\n"); return -1;
}
void CommUDPCallback(CommRef* common, void (*callback)(CommRef*, s32))
{
    CommUDPRef* ref = (CommUDPRef*)common;
    NetCritEnter(&g_crit);
    ref->callback = callback; ref->callbackFlags |= 2;
    NetCritLeave(&g_crit);
}
s32 CommTCPStatus(CommRef* common)
{
    s32 state = ((CommUDPRef*)common)->state;
    if (state == 2 || state == 3) return 2;
    if (state == 1 || state == 5) return 1;
    return state == 4 ? 3 : 4;
}
// ARTIST82B3FAD0, export hole: only the two native id selectors.
s32 CommUDPControl(CommRef* common, s32 selector, s32 value, void* pValue)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    if (selector == 0x636c6964) { ref->clientId = value; return 0; }
    if (selector == 0x72636964) { ref->remoteId = value; return 0; }
    return -1;
}
s32 CommUDPPeek(CommRef* common, void* data, s32 length, u32* tick)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    RawUDPPacketT* packet;
    if (ref->recvTail == ref->recvHead) return -7;
    packet = (RawUDPPacketT*)(ref->recvBuffer + ref->recvTail);
    if (length > 0)
    {
        if (length < packet->head.len) return -6;
        memcpy(data, packet->body.data, packet->head.len);
    }
    if (tick) *tick = packet->head.when;
    return packet->head.len;
}
s32 CommUDPRecv(CommRef* common, void* data, s32 length, u32* tick)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    s32 result = CommUDPPeek(common, data, length, tick);
    if (result >= 0) ref->recvTail = (ref->recvStride + ref->recvTail) % ref->recvSize;
    return result;
}

// commudp.c:1461
static void _CommUDPEnlistRef(CommUDPRef* ref)
{
    if (g_link == 0)
    {
        NetCritInit(&g_crit, "commudp-global");
        g_missed = 0;
        g_inevent = 0;
    }
    NetCritEnter(&g_crit);
    ref->next = g_link;
    g_link = ref;
    NetCritLeave(&g_crit);
}
// commudp.c:1496
static void _CommUDPDelistRef(CommUDPRef* ref)
{
    CommUDPRef** link;

    NetCritEnter(&g_crit);
    for (link = &g_link; *link != ref; link = &(*link)->next)
    {
    }
    *link = ref->next;
    NetCritLeave(&g_crit);
}
void CommUDPDestroy(CommRef* common)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    const u32 tick = NetTick(); CommUDPFlush(ref, 200, tick);
    _CommUDPDelistRef(ref);
    if (ref->state == 4) _CommUDPClose(ref, tick);
    if (ref->socket)
    {
        CommUDPRef* find;
        for (find = g_link; find != 0; find = find->next)
        {
            if (find->socket == ref->socket)
            {
                break;
            }
        }
        if (find == 0)
        {
            SocketClose(ref->socket);
            _CommUDPSetSocket(ref, 0);
        }
    }
    if (!g_link) NetCritKill(&g_crit);
    DirtyMemFree(ref->recvBuffer, COMMUDP_MEM_ID, ref->common.memgroup);
    DirtyMemFree(ref->sendBuffer, COMMUDP_MEM_ID, ref->common.memgroup);
    DirtyMemFree(ref, COMMUDP_MEM_ID, ref->common.memgroup);
}
CommUDPRef* CommUDPConstruct(s32 maxWidth, s32 maxInput, s32 maxOutput);
// ARTIST82B40310: allocate native rings and register the instance globally.
// The vtable methods below use the native socket and packet paths; the
// asynchronous receive/timer pump remains an external dependency.
CommUDPRef* CommUDPConstruct(s32 maxwid, s32 maxinp, s32 maxout)
{
    CommUDPRef* ref;
    s32 iMemGroup = DirtyMemGroupQuery();

    ref = (CommUDPRef*)(DirtyMemAlloc(sizeof(*ref), COMMUDP_MEM_ID, iMemGroup));
    if (ref == 0)
    {
        return 0;
    }
    memset(ref, 0, sizeof(*ref));
    ref->common.memgroup = iMemGroup;

    ref->common.Construct = (CommRef* (*)(s32, s32, s32))CommUDPConstruct;
    ref->common.Destroy = CommUDPDestroy;
    ref->common.Resolve = CommUDPResolve;
    ref->common.Unresolve = CommUDPOriginalUnresolve;
    ref->common.Listen = CommUDPListen;
    ref->common.Unlisten = CommUDPUnlisten;
    ref->common.Connect = CommUDPConnect;
    ref->common.Unconnect = CommUDPUnconnect;
    ref->common.Callback = CommUDPCallback;
    ref->common.Control = CommUDPControl;
    ref->common.Status = CommTCPStatus;
    ref->common.Tick = CommUDPTick;
    ref->common.Send = CommUDPSend;
    ref->common.Peek = CommUDPPeek;
    ref->common.Recv = CommUDPRecv;

    ref->common.maxwid = maxwid;
    ref->common.maxinp = maxinp;
    ref->common.maxout = maxout;

    ref->recvStride = maxwid + 24;
    ref->recvStride = (ref->recvStride + 3) & 0x7ffc;
    ref->recvSize = ref->recvStride * maxinp;
    ref->recvBuffer = (u8*)(DirtyMemAlloc(ref->recvSize, COMMUDP_MEM_ID, ref->common.memgroup));
    ref->sendStride = maxwid + 24;
    ref->sendStride = (ref->sendStride + 3) & 0x7ffc;
    ref->sendSize = ref->sendStride * maxout;
    ref->sendBuffer = (u8*)(DirtyMemAlloc(ref->sendSize, COMMUDP_MEM_ID, ref->common.memgroup));

    _CommUDPSetSocket(ref, 0);

    memset(&ref->peer, 0, sizeof(ref->peer));

    ref->state = 1;
    ref->connectionId = 0;

    _CommUDPEnlistRef(ref);
    return ref;
}

// ARTIST82B3F7E0 (commudp.c:1758): bind listener or reuse another CommUDP socket's port.
static s32 _CommUDPListen0(CommUDPRef* ref, SocketT* sock, sockaddr* bindaddr)
{
    s32 err;
    CommUDPRef* find;
    sockaddr glueaddr;

    if (ref->state != 1)
    {
        SocketClose(sock);
        return -2;
    }

    _CommUDPSetSocket(ref, 0);
    _CommUDPResetTransfer(ref);

    memset(&glueaddr, 0, sizeof(glueaddr));
    memset(&ref->peer, 0, sizeof(ref->peer));

    for (find = g_link; find != 0; find = find->next)
    {
        if ((find != ref) && (find->socket != 0))
        {
            if (SocketInfo(find->socket, 'bind', 0, &glueaddr, sizeof(glueaddr)) >= 0)
            {
                if (SockaddrInGetPort(bindaddr) == SockaddrInGetPort(&glueaddr))
                {
                    _CommUDPSetSocket(ref, find->socket);
                    SocketClose(sock);
                    break;
                }
            }
        }
    }

    if (find == 0)
    {
        err = SocketBind(sock, bindaddr, sizeof(*bindaddr));
        if (err < 0)
        {
            ref->state = 0;
            SocketClose(sock);
            return (err == -11) ? -9 : -5;
        }
        _CommUDPSetSocket(ref, sock);
        SocketCallback(sock, 2, 100, 0, _CommUDPEvent);
    }

    ref->state = 3;
    return 0;
}
// commudp.c:1890, inlined at ARTIST82B40234
static s32 _CommUDPConnect0(CommUDPRef* ref, SocketT* sock, sockaddr* peeraddr)
{
    if (ref->state != 1)
    {
        SocketClose(sock);
        return -2;
    }

    _CommUDPSetSocket(ref, 0);
    _CommUDPResetTransfer(ref);

    memcpy(&ref->peer, peeraddr, sizeof(ref->peer));

    _CommUDPSetSocket(ref, sock);
    SocketCallback(sock, 2, 100, 0, _CommUDPEvent);

    ref->state = 2;
    return 0;
}
s32 CommUDPListen(CommRef* common, const char* addr)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    s32 err, iListenPort, iConnPort;
    u32 poke;
    SocketT* sock;
    sockaddr bindaddr;

    SockaddrInit(&bindaddr, AF_INET);
    if ((SockaddrInParse2(&poke, &iListenPort, &iConnPort, addr) & 2) != 2)
    {
        return -3;
    }
    SockaddrInSetPort(&bindaddr, iListenPort);

    sock = SocketOpen(AF_INET, SOCK_DGRAM, 0);
    if (sock == 0)
    {
        return -4;
    }

    err = _CommUDPListen0(ref, sock, &bindaddr);

    _CommUDPSetConnID(ref, addr);
    NetPrintfCode("commudp: listen err=%d, bind=%d, connident=0x%08x\n", err, iListenPort, ref->connectionId);

    if ((err == 0) && (poke != 0))
    {
        if (iConnPort == 0)
        {
            iConnPort = iListenPort + 1;
        }
        NetPrintfCode("commudp: poke address=%08x:%d\n", poke, iConnPort);
        SockaddrInit(&ref->peer, AF_INET);
        SockaddrInSetAddr(&ref->peer, poke);
        SockaddrInSetPort(&ref->peer, iConnPort);
    }

    ref->sendError = 0;
    return err;
}
s32 CommUDPConnect(CommRef* common, const char* addr)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    s32 err, iConnPort, iListenPort;
    u32 uAddr;
    CommUDPRef* find;
    SocketT* sock;
    sockaddr bindaddr;
    sockaddr glueaddr;
    sockaddr peeraddr;

    SockaddrInit(&peeraddr, AF_INET);
    SockaddrInit(&bindaddr, AF_INET);

    err = SockaddrInParse2(&uAddr, &iListenPort, &iConnPort, addr);
    if ((err & 3) != 3)
    {
        return -3;
    }
    if (iConnPort == 0)
    {
        iConnPort = iListenPort++;
    }
    SockaddrInSetPort(&bindaddr, iListenPort);

    _CommUDPSetConnID(ref, addr);
    NetPrintfCode("commudp: connect addr=%08x, bind=%d, peer=%d connident=0x%08x\n", uAddr, iListenPort, iConnPort,
                  ref->connectionId);

    for (find = g_link, sock = 0; find != 0; find = find->next)
    {
        if ((find != ref) && (find->socket != 0))
        {
            if (SocketInfo(find->socket, 'bind', 0, &glueaddr, sizeof(glueaddr)) >= 0)
            {
                if (SockaddrCompare(&bindaddr, &glueaddr) == 0)
                {
                    sock = find->socket;
                    break;
                }
            }
        }
    }

    if (sock == 0)
    {
        sock = SocketOpen(AF_INET, SOCK_DGRAM, 0);
        if (sock == 0)
        {
            return -4;
        }
        err = SocketBind(sock, &bindaddr, sizeof(bindaddr));
        if (err < 0)
        {
            NetPrintfCode("commudp: bind to %d failed with %d\n", iListenPort, err);
            SockaddrInSetPort(&bindaddr, 0);
            err = SocketBind(sock, &bindaddr, sizeof(bindaddr));
            if (err < 0)
            {
                NetPrintfCode("commudp: bind to 0 failed with result %d\n", err);
                SocketClose(sock);
                return -5;
            }
            SocketInfo(sock, 'bind', 0, &bindaddr, sizeof(bindaddr));
            NetPrintfCode("commudp: bound socket to port %d\n", SockaddrInGetPort(&bindaddr));
        }
    }

    SockaddrInSetAddr(&peeraddr, uAddr);
    SockaddrInSetPort(&peeraddr, iConnPort);

    ref->sendError = 0;
    return _CommUDPConnect0(ref, sock, &peeraddr);
}
s32 CommUDPSend(CommRef* common, const void* buffer, s32 length, u32 flags)
{
    CommUDPRef* ref = (CommUDPRef*)common;
    RawUDPPacketT* packet;
    u32 currtick = NetTick();
    s32 pos;

    if (ref->state != 4)
    {
        return -2;
    }
    if (((ref->sendHead + ref->sendStride) % ref->sendSize) == ref->sendTail)
    {
        return 0;
    }
    if (length > ref->sendStride - 24)
    {
        NetPrintfCode("commudp: oversized packet send (%d bytes)\n", length);
        return -6;
    }
    if (length == 0)
    {
        pos = (((ref->sendHead + ref->sendSize) - ref->sendTail) % ref->sendSize) / ref->sendStride;
        return pos + 1;
    }

    packet = (RawUDPPacketT*)(ref->sendBuffer + ref->sendHead);
    packet->head.len = length;
    memcpy(packet->body.data, buffer, length);
    packet->head.when = currtick;

    if (flags & 1)
    {
        NetCritEnter(&g_crit);
        packet->body.seq = ref->sendUnreliable;
        packet->body.ack = ref->recvSequence - 1;
        if (flags & 2)
        {
            sockaddr peeraddr;
            memcpy(&peeraddr, &ref->peer, sizeof(peeraddr));
            SockaddrInSetAddr(&peeraddr, 0xffffffff);
            _CommUDPWrite(ref, packet, &peeraddr, currtick);
        }
        else
        {
            _CommUDPWrite(ref, packet, &ref->peer, currtick);
        }
        if (++ref->sendUnreliable >= 256)
        {
            ref->sendUnreliable = 128;
        }
        NetCritLeave(&g_crit);
        return 1;
    }

    packet->body.seq = ref->sendSequence++;
    packet->body.ack = ref->recvSequence - 1;

    ref->sendHead = (ref->sendHead + ref->sendStride) % ref->sendSize;
    pos = (((ref->sendHead + ref->sendSize) - ref->sendTail) % ref->sendSize) / ref->sendStride;

    if (pos < (ref->common.maxout >> 1))
    {
        NetCritEnter(&g_crit);
        _CommUDPProcessOutput(ref, currtick);
        if (g_missed != 0)
        {
            while (_CommUDPThreadData(currtick) > 0)
            {
            }
            g_missed = 0;
        }
        NetCritLeave(&g_crit);
    }
    if (pos > 0)
    {
        return pos;
    }
    return 1;
}
