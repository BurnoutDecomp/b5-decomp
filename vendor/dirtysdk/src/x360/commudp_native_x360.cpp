// DirtySDK native X360 CommUDP ownership and lifecycle, ARTIST82B40310.

#include "commall_x360_internal.h"
#include "dirtylib_x360_internal.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <xtl.h>
#include <stddef.h>
#include <string.h>

struct CommUDPRef
{
    CommRef common;
    CommUDPRef* next; SocketT* socket; sockaddr peer;
    s32 state; u32 connectionId, clientId, remoteId;
    s32 recvStride, recvSize, recvHead, recvTail; u8* recvBuffer;
    u32 recvSequence, recvUnreliable, recvUnused, recvPending;
    s32 sendStride, sendSize, sendHead, sendTail, sendNext; u8* sendBuffer;
    u32 sendSequence, sendUnreliable; s32 sendError; u32 sendTick, recvTick;
    u32 reserved[2]; u32 callbackFlags; void (*callback)(CommRef*, s32);
};
struct CommUDPPacket { s32 length; u32 tick, sequence, ack, clientId, remoteId; };
CGS_STATIC_ASSERT((sizeof(CommRef) == 124), "ARTIST CommRef size");
CGS_STATIC_ASSERT((sizeof(CommUDPRef) == 260), "ARTIST CommUDP size");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, common) == 0), "ARTIST CommRef base offset");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, state) == 148), "ARTIST CommUDP state");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, recvBuffer) == 180), "ARTIST receive buffer");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, sendBuffer) == 220), "ARTIST send buffer");
CGS_STATIC_ASSERT((offsetof(CommUDPRef, callback) == 256), "ARTIST callback");
CGS_STATIC_ASSERT((sizeof(CommUDPPacket) == 24), "ARTIST packet prefix");
// DecFIGS commudp.c:210-:222 declares the module's variables. ARTIST .bss: g_missed 0x8324EE60, g_inevent 0x8324EE64,
// _CommUDPProcessOutput's static packet 0x8324EE68, _CommUDPThreadData's static packet 0x8324F368, g_crit 0x8324F864,
// g_link 0x8324F88C.
static CommUDPRef* g_link = 0;
static NetCritT g_crit;
static s32 g_missed = 0;
static s32 g_inevent = 0;
static const char* g_strConnNames[6] = {
    "RAW_PACKET_INVALID", "RAW_PACKET_INIT", "RAW_PACKET_CONN",
    "RAW_PACKET_DISC", "RAW_PACKET_NAK", "RAW_PACKET_POKE"
};

// The DirtySDK sockaddr accessors: the PS3 line table gives every use one line, with these stores
// (commudp.c:2302, :2309, :2336 with DWARF's block local val2); the native sa_family is two bytes wide.
#define SockaddrInit(pAddr, iFamily) { (pAddr)->sa_family = (iFamily); *(u16*)(pAddr)->sa_data = 0; \
    *(u32*)&(pAddr)->sa_data[2] = 0; *(u32*)&(pAddr)->sa_data[6] = 0; *(u32*)&(pAddr)->sa_data[10] = 0; }
#define SockaddrInSetPort(pAddr, iPort) { (pAddr)->sa_data[0] = (u8)((iPort) >> 8); (pAddr)->sa_data[1] = (u8)(iPort); }
#define SockaddrInSetAddr(pAddr, uAddr) { u32 val2 = (uAddr); (pAddr)->sa_data[5] = (u8)val2; val2 >>= 8; \
    (pAddr)->sa_data[4] = (u8)val2; val2 >>= 8; (pAddr)->sa_data[3] = (u8)val2; val2 >>= 8; (pAddr)->sa_data[2] = (u8)val2; }
#define SockaddrInGetAddr(pAddr) (((((((u8)(pAddr)->sa_data[2] << 8) | (u8)(pAddr)->sa_data[3]) << 8) | \
    (u8)(pAddr)->sa_data[4]) << 8) | (u8)(pAddr)->sa_data[5])
#define SockaddrInGetPort(pAddr) (((u8)(pAddr)->sa_data[0] << 8) | (u8)(pAddr)->sa_data[1])

static const s32 COMMUDP_MEM_ID = 0x63756470;
extern "C" {
u32 CommUDPTick(CommUDPRef*);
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
s32 NetHash(const char*);
// ARTIST82B3EB40: native receive/timer pump.
s32 CommUDPPumpNative(u32);
s32 SocketSendto(SocketT*, const char*, s32, s32, const sockaddr*, s32);
u32 SocketHtonl(u32); u32 SocketNtohl(u32);
}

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

// CommRef is the offset-zero base of the native CommUDP object.
static u32 CommUDPTickAdapter(CommRef* common)
{
    return CommUDPTick(reinterpret_cast<CommUDPRef*>(common));
}

// The original Unresolve slot is the shared single-instruction return at 82AD5078.
static void CommUDPOriginalUnresolve(CommRef*) {}
extern "C" s32 CommUDPResolve(CommRef*, const char*, char*, s32, char)
{
    NetPrintfCode("commudp: resolve functionality not supported\n"); return -1;
}
extern "C" void CommUDPCallback(CommRef* common, void (*callback)(CommRef*, s32))
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
    NetCritEnter(&g_crit);
    ref->callback = callback; ref->callbackFlags |= 2;
    NetCritLeave(&g_crit);
}
extern "C" s32 CommTCPStatus(CommRef* common)
{
    s32 state = reinterpret_cast<CommUDPRef*>(common)->state;
    if (state == 2 || state == 3) return 2;
    if (state == 1 || state == 5) return 1;
    return state == 4 ? 3 : 4;
}
// ARTIST82B3FAD0, export hole: only the two native id selectors.
extern "C" s32 CommUDPControl(CommRef* common, s32 selector, s32 value, void*)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
    if (selector == 0x636c6964) { ref->clientId = value; return 0; }
    if (selector == 0x72636964) { ref->remoteId = value; return 0; }
    return -1;
}
extern "C" s32 CommUDPPeek(CommRef* common, void* data, s32 length, u32* tick)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
    if (ref->recvTail == ref->recvHead) return -7;
    CommUDPPacket* packet = reinterpret_cast<CommUDPPacket*>(ref->recvBuffer + ref->recvTail);
    if (length > 0)
    {
        if (length < packet->length) return -6;
        memcpy(data, packet + 1, packet->length);
    }
    if (tick) *tick = packet->tick;
    return packet->length;
}
extern "C" s32 CommUDPRecv(CommRef* common, void* data, s32 length, u32* tick)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
    s32 result = CommUDPPeek(common, data, length, tick);
    if (result >= 0) ref->recvTail = (ref->recvStride + ref->recvTail) % ref->recvSize;
    return result;
}

// ARTIST82B3DFD8: transmit the 16-byte protocol header plus queued payload.
static s32 CommUDPSendPacket(CommUDPRef* ref, CommUDPPacket* packet, const sockaddr* target, u32 tick)
{
    const s32 size = packet->length + 16;
    packet->sequence = SocketHtonl(packet->sequence); packet->ack = SocketHtonl(packet->ack);
    packet->clientId = SocketHtonl(ref->clientId); packet->remoteId = SocketHtonl(ref->remoteId);
    s32 sent = SocketSendto(ref->socket, reinterpret_cast<const char*>(&packet->sequence), size, 0, target, 16);
    packet->sequence = SocketNtohl(packet->sequence); packet->ack = SocketNtohl(packet->ack);
    if (sent != size)
    {
        NetPrintfCode("commudp: SocketSendto() returned %d\n", sent); ref->sendError = sent; return -1;
    }
    ++ref->common.packsent; ref->common.datasent += size; ref->sendTick = tick;
    s32 header = 32;
    if (ref->common.hostport == 1000 && ref->common.peerport == 1000) header = 28;
    else if (ref->common.hostport > 1000 && ref->common.hostport < 1255 &&
             ref->common.peerport > 1000 && ref->common.peerport < 1255) header = 30;
    ref->common.overhead += (8 - size % 8) % 8 + header + 16;
    if (packet->sequence >= 256) ref->recvPending = 0;
    return sent;
}
// ARTIST82B3E358: combine unsent packets and selected unacknowledged
// payloads in the native global scratch frame before sending.

struct CommUDPAggregate { CommUDPPacket packet; u8 data[1256]; };
static void CommUDPTransmitPendingNative(CommUDPRef* ref, u32 tick)
{
    static CommUDPAggregate multi;
    static u32 mlimit = 0x20000000;
    s32 budget = 2048;
    for (s32 offset = ref->sendTail; offset != ref->sendNext; offset = (offset + ref->sendStride) % ref->sendSize)
        budget -= reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + offset)->length;
    if (budget < 256 && tick - ref->sendTick > 250) budget = 256;
    if (budget <= 0) return;
    do
    {
        s32 available = SocketInfo(0, 0x6d617870, 0, 0, 0) - 16;
        if (available > budget) available = budget;
        s32 count = 0;
        while (available > 0 && ref->sendNext != ref->sendHead)
        {
            CommUDPPacket* packet = reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + ref->sendNext);
            available -= packet->length + 1;
            if (count > 0 && available <= 0) break;
            ++count;
            ref->sendNext = (ref->sendNext + ref->sendStride) % ref->sendSize;
            if (packet->length > 250 || count >= 8) break;
        }
        if (!count) break;
        s32 offset = (ref->sendNext - ref->sendStride + ref->sendSize) % ref->sendSize;
        CommUDPPacket* packet = reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + offset);
        memcpy(&multi, packet, packet->length + 24);
        while (--count > 0)
        {
            offset = (ref->sendSize - ref->sendStride + offset) % ref->sendSize;
            packet = reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + offset);
            if (ref->common.SendCallback) ref->common.SendCallback(&ref->common, packet + 1, packet->length, 0);
            multi.packet.sequence += 0x10000000;
            memcpy(multi.data + multi.packet.length, packet + 1, packet->length);
            multi.packet.length += packet->length;
            multi.data[multi.packet.length++] = static_cast<u8>(packet->length);
        }
        u32 threshold = mlimit;
        while (offset != ref->sendTail && multi.packet.sequence <= threshold)
        {
            offset = (ref->sendSize - ref->sendStride + offset) % ref->sendSize;
            packet = reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + offset);
            if (multi.packet.length + packet->length > 64) break;
            if (ref->common.SendCallback)
            {
                ref->common.SendCallback(&ref->common, packet + 1, packet->length, 0);
                threshold = mlimit;
            }
            multi.packet.sequence += 0x10000000;
            memcpy(multi.data + multi.packet.length, packet + 1, packet->length);
            multi.packet.length += packet->length;
            multi.data[multi.packet.length++] = static_cast<u8>(packet->length);
        }
        mlimit = offset == ref->sendTail ? 0x20000000 :
            (threshold >= 0x80000000 ? 0xf0000000 : threshold * 2);
        ref->recvUnused = ref->recvSequence;
        multi.packet.ack = ref->recvSequence - 1;
        if (CommUDPSendPacket(ref, &multi.packet, &ref->peer, tick) < 0) break;
        budget -= multi.packet.length;
    } while (budget > 0);
}

// ARTIST82B3EA58: flush each packet from unacknowledged through sendNext.
static s32 CommUDPFlush(CommUDPRef* ref, s32, u32 tick)
{
    s32 count = ((ref->sendHead - ref->sendTail + ref->sendSize) % ref->sendSize) / ref->sendStride;
    NetPrintfCode("commudp: flushing %d packets in send queue\n", count);
    for (s32 offset = ref->sendTail; offset != ref->sendNext; offset = (offset + ref->sendStride) % ref->sendSize)
        CommUDPSendPacket(ref, reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + offset), &ref->peer, tick);
    return count;
}
// ARTIST82B3E150: transmit close frame only from an established state.
static void CommUDPCloseConnection(CommUDPRef* ref, u32 tick)
{
    if (ref->state == 4)
    {
        if (ref->sendNext != ref->sendHead) NetPrintfCode("commudp: unsent data pending\n");
        else if (ref->sendTail != ref->sendHead) NetPrintfCode("commudp: unacked data pending\n");
        CommUDPPacket packet;
        packet.length = 0; packet.sequence = 3; packet.ack = ref->connectionId;
        CommUDPSendPacket(ref, &packet, &ref->peer, tick);
    }
    NetPrintfCode("commudp: closed connection\n"); ref->connectionId = 0; ref->state = 5;
}
static s32 CommUDPDisconnect(CommUDPRef* ref)
{
    u32 tick = NetTick(); CommUDPFlush(ref, 200, tick);
    if (ref->state == 3) { ref->socket = 0; ref->common.sockptr = 0; }
    if (ref->socket)
    {
        CommUDPCloseConnection(ref, tick); SocketClose(ref->socket);
        ref->socket = 0; ref->common.sockptr = 0;
    }
    ref->state = 1; return 0;
}
extern "C" s32 CommUDPUnlisten(CommRef* ref) { return CommUDPDisconnect(reinterpret_cast<CommUDPRef*>(ref)); }
extern "C" s32 CommUDPUnconnect(CommRef* ref) { return CommUDPDisconnect(reinterpret_cast<CommUDPRef*>(ref)); }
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
extern "C" void CommUDPDestroy(CommRef* common)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
    const u32 tick = NetTick(); CommUDPFlush(ref, 200, tick);
    _CommUDPDelistRef(ref);
    if (ref->state == 4) CommUDPCloseConnection(ref, tick);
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
extern "C" CommUDPRef* CommUDPConstruct(s32 maxWidth, s32 maxInput, s32 maxOutput);
// ARTIST82B40310: allocate native rings and register the instance globally.
// The vtable methods below use the native socket and packet paths; the
// asynchronous receive/timer pump remains an external dependency.
extern "C" CommUDPRef* CommUDPConstruct(s32 maxwid, s32 maxinp, s32 maxout)
{
    CommUDPRef* ref;
    s32 iMemGroup = DirtyMemGroupQuery();

    ref = static_cast<CommUDPRef*>(DirtyMemAlloc(sizeof(*ref), COMMUDP_MEM_ID, iMemGroup));
    if (ref == 0)
    {
        return 0;
    }
    memset(ref, 0, sizeof(*ref));
    ref->common.memgroup = iMemGroup;

    ref->common.Construct = reinterpret_cast<CommRef* (*)(s32, s32, s32)>(CommUDPConstruct);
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
    ref->common.Tick = CommUDPTickAdapter;
    ref->common.Send = CommUDPSend;
    ref->common.Peek = CommUDPPeek;
    ref->common.Recv = CommUDPRecv;

    ref->common.maxwid = maxwid;
    ref->common.maxinp = maxinp;
    ref->common.maxout = maxout;

    ref->recvStride = maxwid + 24;
    ref->recvStride = (ref->recvStride + 3) & 0x7ffc;
    ref->recvSize = ref->recvStride * maxinp;
    ref->recvBuffer = static_cast<u8*>(DirtyMemAlloc(ref->recvSize, COMMUDP_MEM_ID, ref->common.memgroup));
    ref->sendStride = maxwid + 24;
    ref->sendStride = (ref->sendStride + 3) & 0x7ffc;
    ref->sendSize = ref->sendStride * maxout;
    ref->sendBuffer = static_cast<u8*>(DirtyMemAlloc(ref->sendSize, COMMUDP_MEM_ID, ref->common.memgroup));

    _CommUDPSetSocket(ref, 0);

    memset(&ref->peer, 0, sizeof(ref->peer));

    ref->state = 1;
    ref->connectionId = 0;

    _CommUDPEnlistRef(ref);
    return ref;
}

// ARTIST82B3F5B8: socket callback schedules the native protocol pump.
static s32 CommUDPSocketCallback(SocketT*, s32, void*)
{
    g_inevent = 1;
    if (NetCritTry(&g_crit))
    {
        const u32 tick = NetTick();
        while (CommUDPPumpNative(tick) > 0) {}
        g_missed = 0;
        NetCritLeave(&g_crit);
    }
    else ++g_missed;
    g_inevent = 0;
    return 0;
}
static u16 CommUDPPort(const sockaddr* address)
{
    return static_cast<u16>((u16(static_cast<u8>(address->sa_data[0])) << 8) | static_cast<u8>(address->sa_data[1]));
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
        SocketCallback(sock, 2, 100, 0, CommUDPSocketCallback);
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
    SocketCallback(sock, 2, 100, 0, CommUDPSocketCallback);

    ref->state = 2;
    return 0;
}
extern "C" s32 CommUDPListen(CommRef* common, const char* addr)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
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
extern "C" s32 CommUDPConnect(CommRef* common, const char* addr)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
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
extern "C" s32 CommUDPSend(CommRef* common, const void* buffer, s32 length, u32 flags)
{
    CommUDPRef* ref = reinterpret_cast<CommUDPRef*>(common);
    CommUDPPacket* packet;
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

    packet = reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + ref->sendHead);
    packet->length = length;
    memcpy(packet + 1, buffer, length);
    packet->tick = currtick;

    if (flags & 1)
    {
        NetCritEnter(&g_crit);
        packet->sequence = ref->sendUnreliable;
        packet->ack = ref->recvSequence - 1;
        if (flags & 2)
        {
            sockaddr peeraddr;
            memcpy(&peeraddr, &ref->peer, sizeof(peeraddr));
            SockaddrInSetAddr(&peeraddr, 0xffffffff);
            CommUDPSendPacket(ref, packet, &peeraddr, currtick);
        }
        else
        {
            CommUDPSendPacket(ref, packet, &ref->peer, currtick);
        }
        if (++ref->sendUnreliable >= 256)
        {
            ref->sendUnreliable = 128;
        }
        NetCritLeave(&g_crit);
        return 1;
    }

    packet->sequence = ref->sendSequence++;
    packet->ack = ref->recvSequence - 1;

    ref->sendHead = (ref->sendHead + ref->sendStride) % ref->sendSize;
    pos = (((ref->sendHead + ref->sendSize) - ref->sendTail) % ref->sendSize) / ref->sendStride;

    if (pos < (ref->common.maxout >> 1))
    {
        NetCritEnter(&g_crit);
        CommUDPTransmitPendingNative(ref, currtick);
        if (g_missed != 0)
        {
            while (CommUDPPumpNative(currtick) > 0)
            {
            }
            g_missed = 0;
        }
        NetCritLeave(&g_crit);
    }
    return (pos > 0) ? pos : 1;
}

// ARTIST82B3DF00: update host/peer identity from a native handshake.
static void CommUDPRememberPeer(CommUDPRef* ref, const sockaddr* from)
{
    ref->common.peerip = (u32(static_cast<u8>(from->sa_data[2])) << 24) | (u32(static_cast<u8>(from->sa_data[3])) << 16) |
                         (u32(static_cast<u8>(from->sa_data[4])) << 8) | static_cast<u8>(from->sa_data[5]);
    ref->common.peerport = CommUDPPort(from);
    sockaddr bound;
    SocketInfo(ref->socket, 0x62696e64, 0, &bound, 16);
    ref->common.hostip = SocketGetLocalAddr();
    ref->common.hostport = CommUDPPort(&bound);
    NetPrintfCode("commudp: peer=%s:%d ", SocketInAddrGetText(ref->common.peerip), ref->common.peerport);
    NetPrintfCode("commudp: host=%s:%d\n", SocketInAddrGetText(ref->common.hostip), ref->common.hostport);
}

// ARTIST82B3E1F0: native INIT/CONN/POKE/DISC control packets.
static void CommUDPHandleControl(CommUDPRef* ref, CommUDPPacket* packet, const sockaddr* from, u32 tick)
{
    if (packet->ack != ref->connectionId)
    {
        NetPrintfCode("commudp: warning - connident mismatch (expected=0x%08x got=0x%08x)\n", ref->connectionId, packet->ack);
        if (packet->sequence == 1) ref->state = 5;
        return;
    }
    ref->recvTick = tick - 1000;
    if (packet->sequence == 1 || packet->sequence == 5)
    {
        CommUDPRememberPeer(ref, from);
        const sockaddr* peer = &ref->peer;
        u32 address = (u32(static_cast<u8>(peer->sa_data[2])) << 24) | (u32(static_cast<u8>(peer->sa_data[3])) << 16) |
                      (u32(static_cast<u8>(peer->sa_data[4])) << 8) | static_cast<u8>(peer->sa_data[5]);
        NetPrintfCode("commudp: sending CONN packet to %s:%d connident=0x%08x\n", SocketInAddrGetText(address), CommUDPPort(&ref->peer), ref->connectionId);
        CommUDPPacket reply; reply.length = 0; reply.sequence = 2; reply.ack = ref->connectionId;
        CommUDPSendPacket(ref, &reply, &ref->peer, tick);
    }
    else if (packet->sequence == 2)
    {
        if (ref->state == 2) { CommUDPRememberPeer(ref, from); ref->state = 4; }
    }
    else if (packet->sequence == 3)
    {
        if (ref->state == 4) ref->state = 5;
        NetPrintfCode("commudp: received DISC packet\n");
    }
}

// ARTIST82B3E700, export hole: consume ACKs and restart the send cursor on NAK.
static void CommUDPHandleAck(CommUDPRef* ref, CommUDPPacket* packet, u32 tick)
{
    const bool nak = packet->sequence == 4;
    const u32 ack = nak ? packet->ack - 1 : packet->ack;
    while (ref->sendTail != ref->sendHead)
    {
        CommUDPPacket* queued = reinterpret_cast<CommUDPPacket*>(ref->sendBuffer + ref->sendTail);
        if (ack < queued->sequence) break;
        if (ref->sendNext == ref->sendTail) ref->sendNext = (ref->sendNext + ref->sendStride) % ref->sendSize;
        ref->sendTail = (ref->sendTail + ref->sendStride) % ref->sendSize;
    }
    if (nak) { ref->sendNext = ref->sendTail; CommUDPTransmitPendingNative(ref, tick); }
}

// ARTIST82B3E808, export hole: validate sequence and enqueue the actual packet.
static s32 CommUDPHandleData(CommUDPRef* ref, CommUDPPacket* packet, const u8* data, u32 tick)
{
    const s32 next = (ref->recvHead + ref->recvStride) % ref->recvSize;
    if (next == ref->recvTail) { NetPrintfCode("commudp: input buffer overflow\n"); return 2; }
    if (packet->sequence >= 128 && packet->sequence < 256)
    {
        const s32 freeSlots = (ref->recvSize - ((ref->recvSize - ref->recvTail + ref->recvHead) % ref->recvSize)) / ref->recvStride;
        const u32 difference = (packet->sequence - ref->recvUnreliable) & 127;
        if (packet->sequence > ref->recvUnreliable || difference < 32) ref->common.packlost += difference;
        ref->recvUnreliable = packet->sequence + 1;
        if (ref->recvUnreliable >= 256) ref->recvUnreliable -= 128;
        if (freeSlots <= 4) return 2;
    }
    else
    {
        if (packet->sequence < ref->recvSequence) return 0;
        if (packet->sequence > ref->recvSequence)
        {
            ref->common.packlost += packet->sequence - ref->recvSequence;
            packet->sequence = 4; packet->length = 0; packet->ack = ref->recvSequence;
            CommUDPSendPacket(ref, packet, &ref->peer, tick);
            return -1;
        }
        if (!packet->length) return 0;
    }
    CommUDPPacket* dest = reinterpret_cast<CommUDPPacket*>(ref->recvBuffer + ref->recvHead);
    memcpy(dest, packet, 24); memcpy(dest + 1, data, packet->length);
    ref->recvHead = next; ++ref->reserved[1];
    if (packet->sequence >= 256) { ++ref->recvSequence; ref->recvPending += dest->length; }
    ref->callbackFlags |= 1;
    if (ref->common.RecvCallback) ref->common.RecvCallback(&ref->common, dest + 1, dest->length, dest->tick);
    --ref->reserved[1];
    return 1;
}

// ARTIST82B3EB40: global 0x4FC-byte receive scratch, owned under g_crit.
struct CommUDPIncoming { CommUDPPacket packet; u8 data[1252]; };
static u32 CommUDPAddress(const sockaddr* address)
{
    return (u32(static_cast<u8>(address->sa_data[2])) << 24) | (u32(static_cast<u8>(address->sa_data[3])) << 16) |
           (u32(static_cast<u8>(address->sa_data[4])) << 8) | static_cast<u8>(address->sa_data[5]);
}
static u32 CommUDPTimestamp(const sockaddr* address)
{
    return (u32(static_cast<u8>(address->sa_data[6])) << 24) | (u32(static_cast<u8>(address->sa_data[7])) << 16) |
           (u32(static_cast<u8>(address->sa_data[8])) << 8) | static_cast<u8>(address->sa_data[9]);
}

extern "C" s32 CommUDPPumpNative(u32 tick)
{
    static CommUDPIncoming incoming;
    CommUDPPacket* packet = &incoming.packet;
    sockaddr from; memset(&from, 0, 16);
    packet->length = -1;
    SocketT* socket = 0;
    s32 processed = 0;
    CommUDPRef* listener = 0;
    for (CommUDPRef* item = g_link; item; item = item->next)
    {
        if (item->socket && item->socket != socket)
        {
            socket = item->socket;
            s32 fromLength = 16;
            s32 received = SocketRecvfrom(socket, reinterpret_cast<char*>(&packet->sequence), 1268, 0, &from, &fromLength);
            if (received > 0)
            {
                packet->length = received - 16;
                packet->tick = CommUDPTimestamp(&from);
                packet->sequence = SocketNtohl(packet->sequence);
                packet->ack = SocketNtohl(packet->ack);
                if (packet->sequence == 1 || packet->sequence == 2 || packet->sequence == 5)
                    NetPrintfCode("commudp: got %s connident=0x%08x len=%d\n", g_strConnNames[packet->sequence], packet->ack, packet->length);
                packet->clientId = SocketNtohl(packet->clientId);
                packet->remoteId = SocketNtohl(packet->remoteId);
                processed = 1;
                break;
            }
        }
    }
    for (CommUDPRef* ref = g_link; ref; ref = ref->next)
    {
        tick = NetTick();
        if (!listener && socket == ref->socket && ref->state == 3 && packet->length >= 0 &&
            (packet->sequence == 1 || packet->sequence == 2) && ref->connectionId == packet->ack)
            listener = ref;
        const bool identity = packet->clientId == ref->remoteId && packet->remoteId == ref->clientId;
        if (packet->length >= 0 && ref->state != 3 && ref->state != 5 && socket == ref->socket &&
            !SockaddrCompare(&ref->peer, &from) && identity)
        {
            ref->common.datarcvd += packet->length; ++ref->common.packrcvd;
            if (ref->state == 2 && (packet->sequence == 128 || packet->sequence == 256))
            {
                NetPrintfCode("commudp: transitioning to OPEN state due to received data from peer\n");
                ref->state = 4;
            }
            if (packet->sequence == 1 || packet->sequence == 2 || packet->sequence == 3 || packet->sequence == 5)
            {
                CommUDPHandleControl(ref, packet, &from, tick);
                packet->length = -1;
            }
            else if (ref->state == 4)
            {
                ref->recvTick = packet->tick;
                if (packet->sequence == 4) CommUDPHandleAck(ref, packet, tick);
                else if (packet->sequence <= 0x10000000)
                {
                    CommUDPHandleAck(ref, packet, tick);
                    CommUDPHandleData(ref, packet, incoming.data, tick);
                }
                else
                {
                    u32 currentRecv = ref->recvSequence;
                    s32 count = packet->sequence >> 28;
                    CommUDPPacket part;
                    part.tick = packet->tick; part.ack = packet->ack;
                    part.sequence = (packet->sequence & 0x0fffffffu) - count;
                    do
                    {
                        s32 size;
                        if (count > 0) { --packet->length; size = incoming.data[packet->length]; }
                        else size = packet->length;
                        part.length = size; packet->length -= size;
                        CommUDPHandleAck(ref, &part, tick);
                        if (CommUDPHandleData(ref, &part, incoming.data + packet->length, tick) < 0) count = 0;
                        if (count > 0 && currentRecv != ref->recvSequence) currentRecv = ref->recvSequence;
                        ++part.sequence;
                    } while (--count >= 0);
                }
                packet->length = -1;
            }
            else continue;
        }
        if (ref->state == 2 && tick - ref->sendTick > 1000)
        {
            NetPrintfCode("commudp: sending INIT packet to %s:%d connident=0x%08x clientident=0x%08x\n",
                SocketInAddrGetText(CommUDPAddress(&ref->peer)), CommUDPPort(&ref->peer), ref->connectionId, ref->clientId);
            CommUDPPacket init; init.length = 0; init.sequence = 1; init.ack = ref->connectionId;
            CommUDPSendPacket(ref, &init, &ref->peer, tick);
        }
        if (ref->state == 4 && ref->sendNext != ref->sendHead) CommUDPTransmitPendingNative(ref, tick);
        if (ref->state == 4 && tick - ref->recvTick > 120000 && tick - ref->sendTick < 2000)
        {
            NetPrintfCode("commudp: closing connection due to timeout\n");
            NetPrintfCode("commudp: tick=%d, rtick=%d, stick=%d\n", tick, ref->recvTick, ref->sendTick);
            CommUDPCloseConnection(ref, tick);
        }
        if (ref->sendError == -5 && (ref->state == 4 || ref->state == 2 || ref->state == 3))
        {
            NetPrintfCode("commudp: closing connection as host is unreachable\n");
            NetPrintfCode("commudp: tick=%d, rtick=%d, stick=%d\n", tick, ref->recvTick, ref->sendTick);
            CommUDPCloseConnection(ref, tick); ref->sendError = 0;
        }
        if (ref->state == 3 && ref->peer.sa_family == AF_INET && tick > ref->sendTick + 1000)
        {
            NetPrintfCode("commudp: sending POKE packet to %s:%d connident=0x%08x clientident=0x%08x\n",
                SocketInAddrGetText(CommUDPAddress(&ref->peer)), CommUDPPort(&ref->peer), ref->connectionId, ref->clientId);
            CommUDPPacket poke; poke.length = 0; poke.sequence = 5; poke.ack = ref->connectionId;
            CommUDPSendPacket(ref, &poke, &ref->peer, tick);
        }
        if (!ref->callbackFlags && tick > ref->reserved[0] + 250)
        { ref->reserved[0] = tick; ref->callbackFlags = 4; }
        if (!ref->reserved[1] && ref->callbackFlags)
        {
            ++ref->reserved[1];
            if (ref->callback) ref->callback(&ref->common, ref->callbackFlags);
            ref->callbackFlags = 0; --ref->reserved[1];
        }
        if (ref->state == 4 && ref->sendNext == ref->sendHead)
        {
            const u32 elapsed = tick - ref->sendTick;
            if ((elapsed > 150 && (ref->recvUnused != ref->recvSequence || ref->sendHead != ref->sendTail)) ||
                elapsed > 2500 || ref->recvPending >= 2048)
            {
                ref->recvPending = 0;
                if (ref->sendTail == ref->sendHead)
                {
                    CommUDPPacket ack; ack.length = 0; ack.sequence = ref->sendSequence;
                    ref->recvUnused = ref->recvSequence; ack.ack = ref->recvSequence - 1;
                    CommUDPSendPacket(ref, &ack, &ref->peer, tick);
                }
                else
                {
                    ref->sendNext = (ref->sendNext - ref->sendStride + ref->sendSize) % ref->sendSize;
                    CommUDPTransmitPendingNative(ref, tick);
                }
            }
        }
    }
    if (packet->length >= 0 && from.sa_family == AF_INET &&
        (packet->sequence == 5 || packet->sequence == 1 || packet->sequence == 2))
    {
        NetPrintfCode("commudp: received %s packet from %s:%d\n", g_strConnNames[packet->sequence],
            SocketInAddrGetText(CommUDPAddress(&from)), CommUDPPort(&from));
        bool mismatched = false;
        CommUDPRef* match = g_link;
        for (; match; match = match->next)
        {
            if ((match->state == 2 || match->state == 3) && match->peer.sa_family == AF_INET)
            {
                if (match->connectionId == packet->ack) break;
                mismatched = true;
            }
        }
        if (!match && mismatched)
            NetPrintfCode("commudp: ignoring %s packet with connident 0x%08x\n", g_strConnNames[packet->sequence], packet->ack);
        if (match && socket == match->socket && CommUDPAddress(&match->peer) == CommUDPAddress(&from) &&
            CommUDPPort(&match->peer) != CommUDPPort(&from))
        {
            NetPrintfCode("commudp: changing peer to %s:%d ", SocketInAddrGetText(CommUDPAddress(&from)), CommUDPPort(&from));
            NetPrintfCode("(was expecting %s:%d)\n", SocketInAddrGetText(CommUDPAddress(&match->peer)), CommUDPPort(&match->peer));
            memcpy(&match->peer, &from, 16);
        }
    }
    if (listener && packet->length >= 0 && (packet->sequence == 1 || packet->sequence == 2))
    {
        u32 expected = CommUDPAddress(&listener->peer);
        if (listener->connectionId == packet->ack && (!expected || expected == CommUDPAddress(&from)))
        {
            NetPrintfCode("commudp: transitioning to CONN state after receiving %s packet\n", g_strConnNames[packet->sequence]);
            listener->state = 2;
            if (!expected) memcpy(&listener->peer, &from, 16);
            CommUDPHandleControl(listener, packet, &from, tick);
        }
    }
    return processed;
}
