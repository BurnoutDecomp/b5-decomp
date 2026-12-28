// DirtySDK native X360 CommSRP; ARTIST 82B3DD68 and direct lifecycle.

#include <xtl.h>
#include "commall_x360_internal.h"
#include "dirtylib_x360_internal.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <stddef.h>
#include <string.h>

struct CommSRPRef
{
    CommRef common;
    s32 reserved124;
    SocketT* socket;
    sockaddr peer;
    s32 state, connectionId;
    s32 recvStride, recvLimit, recvSize, recvHead, recvTail;
    u8* recvBuffer;
    s32 sendStride, sendSize, sendHead, sendTail;
    u8* sendBuffer;
    u32 lastSend, lastRecv, sendUnreliable, recvUnreliable, sendReliable;
    u32 recvReliable;
    u8 protocol[272];
    NetCritT crit;
    // DWARF commsrp.h: `callback` is volatile int32_t, `gotevent` int32_t; ARTIST reloads the depth it has just tested (0x82B3D498).
    volatile s32 callbackDepth;
    s32 callbackFlags;
    void (*callback)(CommRef*, s32);
};
struct CommSRPPacket { u32 tick; s32 length; u8 code; };
CGS_STATIC_ASSERT((sizeof(CommSRPRef) == 548), "ARTIST CommSRP size");
CGS_STATIC_ASSERT((offsetof(CommSRPRef, common) == 0), "ARTIST CommRef base");
CGS_STATIC_ASSERT((offsetof(CommSRPRef, state) == 148), "ARTIST state");
CGS_STATIC_ASSERT((offsetof(CommSRPRef, recvBuffer) == 176), "ARTIST input buffer");
CGS_STATIC_ASSERT((offsetof(CommSRPRef, sendBuffer) == 196), "ARTIST output buffer");
CGS_STATIC_ASSERT((offsetof(CommSRPRef, crit) == 496), "ARTIST critical section");
CGS_STATIC_ASSERT((offsetof(CommSRPRef, callback) == 544), "ARTIST callback");
static const s32 COMM_SRP_MEM_ID = 0x63737270;

// The DirtySDK sockaddr accessors: the PS3 line table gives every use one line, with these stores
// (commsrp.c:1561, :1568, :1605 with DWARF's block local val2); the native sa_family is two bytes wide.
#define SockaddrInit(pAddr, iFamily) { (pAddr)->sa_family = (iFamily); *(u16*)(pAddr)->sa_data = 0; \
    *(u32*)&(pAddr)->sa_data[2] = 0; *(u32*)&(pAddr)->sa_data[6] = 0; *(u32*)&(pAddr)->sa_data[10] = 0; }
#define SockaddrInSetPort(pAddr, iPort) { (pAddr)->sa_data[0] = (u8)((iPort) >> 8); (pAddr)->sa_data[1] = (u8)(iPort); }
#define SockaddrInSetAddr(pAddr, uAddr) { u32 val2 = (uAddr); (pAddr)->sa_data[5] = (u8)val2; val2 >>= 8; \
    (pAddr)->sa_data[4] = (u8)val2; val2 >>= 8; (pAddr)->sa_data[3] = (u8)val2; val2 >>= 8; (pAddr)->sa_data[2] = (u8)val2; }
#define SockaddrInGetAddr(pAddr) (((((((u8)(pAddr)->sa_data[2] << 8) | (u8)(pAddr)->sa_data[3]) << 8) | \
    (u8)(pAddr)->sa_data[4]) << 8) | (u8)(pAddr)->sa_data[5])
#define SockaddrInGetPort(pAddr) (((u8)(pAddr)->sa_data[0] << 8) | (u8)(pAddr)->sa_data[1])

extern "C" {
CommSRPRef* CommSRPConstruct(s32, s32, s32);
u32 CommUDPTick(struct CommUDPRef*); // native shared body 82B2A960
s32 SocketClose(SocketT*);
s32 SockaddrInParse2(u32*, s32*, s32*, const char*);
SocketT* SocketOpen(s32, s32, s32);
s32 SocketBind(SocketT*, const sockaddr*, s32);
s32 SocketCallback(SocketT*, s32, s32, void*, s32 (*)(SocketT*, s32, void*));
s32 SocketSendto(SocketT*, const char*, s32, s32, const sockaddr*, s32);
s32 SocketRecvfrom(SocketT*, char*, s32, s32, sockaddr*, s32*);
s32 SocketInfo(SocketT*, s32, s32, void*, s32);
u32 SocketGetLocalAddr(void);
}

// ARTIST 82B3CDE0, immediate packet transmission.
static s32 CommSRPSendImmediate(CommSRPRef* ref, CommSRPPacket* packet)
{
    const s32 size = packet->length + 1;
    s32 sent = SocketSendto(ref->socket, reinterpret_cast<const char*>(&packet->code), size, 0, &ref->peer, 16);
    if (sent != size) { NetPrintfCode("_CommSRPSendImmediate: SocketSendto returned %d\n", sent); return -1; }
    ref->lastSend = NetTick(); ref->common.datasent += size; ++ref->common.packsent;
    return size;
}

static void _CommSRPSetAddrInfo(CommSRPRef* ref, const sockaddr* address)
{
    const u8* bytes = reinterpret_cast<const u8*>(address);
    ref->common.peerip = (u32(bytes[4]) << 24) | (u32(bytes[5]) << 16) | (u32(bytes[6]) << 8) | bytes[7];
    ref->common.peerport = (u16(bytes[2]) << 8) | bytes[3];
    sockaddr local;
    SocketInfo(ref->socket, 0x62696e64, 0, &local, 16);
    ref->common.hostip = SocketGetLocalAddr();
    bytes = reinterpret_cast<const u8*>(&local);
    ref->common.hostport = (u16(bytes[2]) << 8) | bytes[3];
    NetPrintfCode("commsrp: peer=0x%08x:%d, host=0x%08x:%d\n", ref->common.peerip,
        ref->common.peerport, ref->common.hostip, ref->common.hostport);
}
// DWARF commsrp.c:401; ARTIST has it inlined at each control packet.
static void _CommSRPSendCtrl(CommSRPRef* ref, u8 code)
{
    CommSRPPacket packet;
    packet.length = 0;
    packet.code = code;
    CommSRPSendImmediate(ref, &packet);
}
// ARTIST 82B3CE78, setup retransmission.
static void _CommSRPProcessInitRequest(CommSRPRef* ref)
{
    const u8* bytes = reinterpret_cast<const u8*>(ref->peer.sa_data);
    if (((((((bytes[2] << 8) | bytes[3]) << 8) | bytes[4]) << 8) | bytes[5]) && ((bytes[0] << 8) | bytes[1]) &&
        NetTick() - ref->lastSend >= 1000)
    {
        if (ref->state == 1) _CommSRPSendCtrl(ref, 16);
        else if (ref->state == 2) _CommSRPSendCtrl(ref, 17);
    }
}
// ARTIST 82B3CF38, connection control packets.
static void _CommSRPProcessCtrl(CommSRPRef* ref, CommSRPPacket* packet, const sockaddr* from)
{
    ref->lastRecv = NetTick() - 1000;
    switch (packet->code)
    {
    case 16:
        if (ref->state == 2) { memcpy(&ref->peer, from, 16); _CommSRPSetAddrInfo(ref, from); ref->state = 3; }
        _CommSRPSendCtrl(ref, 18);
        break;
    case 17: if (ref->state == 1) memcpy(&ref->peer, from, 16); break;
    case 18: if (ref->state == 1) { _CommSRPSetAddrInfo(ref, from); ref->state = 3; } break;
    case 19: break;
    case 20: if (ref->state == 3) ref->state = 4; break;
    default: NetPrintfCode("_CommSRPProcessSetup: Unrecognized control packet type %d\n", packet->code); break;
    }
}
// ARTIST 82B3D048, input-ring admission and sequence checking.
static s32 _CommSRPProcessData(CommSRPRef* ref, CommSRPPacket* packet)
{
    if (packet->code >= 64 && packet->code < 128)
    {
        const s32 queuepos = (ref->recvSize - ref->recvTail + ref->recvHead) % ref->recvSize;
        const s32 pktsfree = (ref->recvSize - queuepos) / ref->recvStride;
        if (pktsfree <= ref->recvLimit) return -1;
        ref->recvUnreliable = packet->code - 64;
    }
    else
    {
        if ((ref->recvHead + ref->recvStride) % ref->recvSize == ref->recvTail)
        { NetPrintfCode("_CommSRPProcessData: Reliable packet discarded due to input buffer overrun\n"); return -1; }
        const u32 uPacketId = packet->code - 128;
        if (uPacketId == ((ref->recvReliable + 1) & 63)) ref->recvReliable = uPacketId;
        else return uPacketId == ref->recvReliable;
    }
    CommSRPPacket* buffer = reinterpret_cast<CommSRPPacket*>(ref->recvBuffer + ref->recvHead);
    memcpy(buffer, packet, ref->recvStride);
    ++ref->callbackDepth;
    ref->recvHead = (ref->recvHead + ref->recvStride) % ref->recvSize;
    ref->callbackFlags |= 1;
    if (ref->common.RecvCallback) ref->common.RecvCallback(&ref->common, &buffer->code + 1, buffer->length, buffer->tick);
    --ref->callbackDepth;
    return 1;
}

// DWARF commsrp.c:470; ARTIST has it inlined in the receive loop (0x82B3D2C8..0x82B3D314).
static void _CommSRPProcessACK(CommSRPRef* ref, CommSRPPacket* packet)
{
    CommSRPPacket* refpkt = reinterpret_cast<CommSRPPacket*>(ref->sendBuffer + ref->sendTail);
    const u32 ackseqnid = packet->code - 192;
    const u32 refseqnid = refpkt->code - 128;
    if (ackseqnid == refseqnid) ref->sendTail = (ref->sendTail + ref->sendStride) % ref->sendSize;
}

// ARTIST 82B3D208: drain input, acknowledge reliable data and release sent packets.
static void _CommSRPProcessRecvQueue(CommSRPRef* ref)
{
    s32 iResult = 0;
    while (ref->state >= 1 && ref->state <= 3 && iResult >= 0)
    {
        CommSRPPacket* packet = reinterpret_cast<CommSRPPacket*>(ref->recvBuffer + ref->recvHead);
        sockaddr sin; s32 sinlen = 16;
        s32 len = SocketRecvfrom(ref->socket, reinterpret_cast<char*>(&packet->code), ref->recvStride, 0, &sin, &sinlen);
        if (len <= 0)
        {
            if (len < 0) { NetPrintfCode("_CommSRPProcessRecvQueue: Error %d - closing connection\n", len); ref->state = 4; }
            break;
        }
        packet->length = len;
        const u8* bytes = reinterpret_cast<const u8*>(&sin);
        packet->tick = (u32(bytes[8]) << 24) | (u32(bytes[9]) << 16) | (u32(bytes[10]) << 8) | bytes[11];
        if (packet->code >= 16 && packet->code <= 63) _CommSRPProcessCtrl(ref, packet, &sin);
        else if (packet->code >= 192) _CommSRPProcessACK(ref, packet);
        else
        {
            iResult = _CommSRPProcessData(ref, packet);
            if (iResult == 1 && packet->code >= 128 && packet->code < 192)
                _CommSRPSendCtrl(ref, static_cast<u8>(packet->code + 64));
        }
    }
}

// DWARF commsrp.c:736; ARTIST has it inlined in _CommSRPEvent0.
static void _CommSRPProcessAlive(CommSRPRef* ref)
{
    if (ref->state == 3 && ref->sendHead == ref->sendTail && NetTick() > ref->lastSend + 5000)
        _CommSRPSendCtrl(ref, 19);
}

// DWARF commsrp.c:851; ARTIST has it inlined in _CommSRPEvent0.
static void _CommSRPProcessSendQueue(CommSRPRef* ref)
{
    if (ref->state == 3 && ref->sendHead != ref->sendTail)
    {
        CommSRPPacket* packet = reinterpret_cast<CommSRPPacket*>(ref->sendBuffer + ref->sendTail);
        if (!packet->tick || NetTick() - packet->tick >= 250)
            if (CommSRPSendImmediate(ref, packet) >= 0) packet->tick = NetTick();
    }
}

// ARTIST 82B3D3A0: setup, input processing, keepalive, retransmission, callback.
static void _CommSRPEvent0(CommSRPRef* ref)
{
    if (ref->state == 1 || ref->state == 2) _CommSRPProcessInitRequest(ref);
    _CommSRPProcessRecvQueue(ref);
    _CommSRPProcessAlive(ref);
    _CommSRPProcessSendQueue(ref);
    if (!ref->callbackDepth && ref->callbackFlags)
    {
        ++ref->callbackDepth;
        if (ref->callback) ref->callback(&ref->common, ref->callbackFlags);
        ref->callbackFlags = 0; --ref->callbackDepth;
    }
}

// ARTIST 82B3D4D8, serialized socket callback.
static s32 CommSRPSocketCallback(SocketT*, s32, void* data)
{
    CommSRPRef* ref = static_cast<CommSRPRef*>(data);
    if (NetCritTry(&ref->crit)) { _CommSRPEvent0(ref); NetCritLeave(&ref->crit); }
    return 0;
}
// ARTIST 82B3D530, enqueue a reliable packet and run the socket callback.
static s32 CommSRPQueue(CommSRPRef* ref, CommSRPPacket* packet)
{
    packet->tick = 0;
    ref->sendHead = (ref->sendHead + ref->sendStride) % ref->sendSize;
    CommSRPSocketCallback(ref->socket, 0, ref);
    return ((ref->sendSize - ref->sendTail + ref->sendHead) % ref->sendSize) / ref->sendStride;
}
// ARTIST 82B3D7F8: reliable packets are queued; unreliable packets send immediately.
static s32 CommSRPSend(CommRef* common, const void* data, s32 size, u32 flags)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    if (ref->state != 3) return -2;
    if ((ref->sendHead + ref->sendStride) % ref->sendSize == ref->sendTail)
    { NetPrintfCode("commsrp: input queue full\n"); return 0; }
    if (size > ref->sendStride - 11)
    { NetPrintfCode("commsrp: oversized packet send (%d bytes)\n", size); return -6; }
    if (!size) return ((ref->sendSize - ref->sendTail + ref->sendHead) % ref->sendSize) / ref->sendStride + 1;
    CommSRPPacket* packet = reinterpret_cast<CommSRPPacket*>(ref->sendBuffer + ref->sendHead);
    packet->length = size; memcpy(&packet->code + 1, data, size);
    if (flags & 1)
    {
        packet->code = static_cast<u8>(ref->sendUnreliable + 64);
        ref->sendUnreliable = (ref->sendUnreliable + 1) & 63;
        CommSRPSendImmediate(ref, packet);
    }
    else
    {
        packet->code = static_cast<u8>(ref->sendReliable + 128);
        ref->sendReliable = (ref->sendReliable + 1) & 63;
        const s32 result = CommSRPQueue(ref, packet);
        if (result > 0) return result;
    }
    return 1;
}

// ARTIST 82B3D5F8, including the on-wire close packet.
static void CommSRPDestroy(CommRef* common)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    if (ref->state == 3)
    {
        CommSRPPacket packet; packet.length = 0; packet.code = 20;
        CommSRPSendImmediate(ref, &packet); ref->connectionId = 0; ref->state = 4;
    }
    if (ref->socket) { SocketClose(ref->socket); ref->socket = 0; common->sockptr = 0; }
    NetCritKill(&ref->crit);
    DirtyMemFree(ref->recvBuffer, COMM_SRP_MEM_ID, common->memgroup);
    DirtyMemFree(ref->sendBuffer, COMM_SRP_MEM_ID, common->memgroup);
    DirtyMemFree(ref, COMM_SRP_MEM_ID, common->memgroup);
}
static void CommSRPCallback(CommRef* common, void (*callback)(CommRef*, s32))
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    ref->callback = callback; ref->callbackFlags |= 2;
}
// ARTIST 82B3D7A8, unnamed export hole reached from the constructor slot.
static s32 CommSRPStatus(CommRef* common)
{
    const s32 state = reinterpret_cast<CommSRPRef*>(common)->state;
    if (state == 1 || state == 2) return 2;
    if (state == 0 || state == 4) return 1;
    return state == 3 ? 3 : 4;
}
static s32 CommSRPResolve(CommRef*, const char*, char*, s32, char)
{ NetPrintfCode("commsrp: resolve functionality not supported\n"); return -1; }
// ARTIST's shared return instruction at the Unresolve slot.
static void CommSRPUnresolve(CommRef*) {}
static s32 CommSRPUnlisten(CommRef* common)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    if (ref->socket) { SocketClose(ref->socket); ref->socket = 0; common->sockptr = 0; }
    ref->state = 0; return 0;
}
static s32 CommSRPUnconnect(CommRef* common)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    if (ref->socket) { SocketClose(ref->socket); ref->socket = 0; common->sockptr = 0; }
    ref->state = 0; return 0;
}
// commsrp.c:282
static void _CommSRPSetSocket(CommSRPRef* ref, SocketT* socket)
{
    ref->socket = socket;
    ref->common.sockptr = socket;
}
// commsrp.c:303
static void _CommSRPResetTransfer(CommSRPRef* ref)
{
    ref->sendHead = 0;
    ref->sendTail = 0;
    ref->recvHead = 0;
    ref->recvTail = 0;
    ref->lastSend = NetTick() - 5000;
    ref->recvReliable = -1;
}
// ARTIST 82B3DA40, including its bind-failure cleanup.
static s32 CommSRPListen(CommRef* common, const char* addr)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    s32 err, iListenPort, iConnPort;
    u32 uPokeAddr;
    sockaddr bindaddr;
    SocketT* sock;

    if ((ref->state != 0) || (ref->socket != 0))
    {
        return -2;
    }

    SockaddrInit(&bindaddr, AF_INET);
    if ((SockaddrInParse2(&uPokeAddr, &iListenPort, &iConnPort, addr) & 2) != 2)
    {
        return -3;
    }
    SockaddrInSetPort(&bindaddr, iListenPort);

    _CommSRPResetTransfer(ref);

    sock = SocketOpen(AF_INET, SOCK_DGRAM, 0);
    _CommSRPSetSocket(ref, sock);
    if (ref->socket == 0)
    {
        return -4;
    }

    err = SocketBind(ref->socket, &bindaddr, sizeof(bindaddr));
    if (err < 0)
    {
        NetPrintfCode("commsrp: error %d binding socket\n", err);
        SocketClose(ref->socket);
        _CommSRPSetSocket(ref, 0);
        return -5;
    }

    SocketCallback(ref->socket, 2, 100, ref, CommSRPSocketCallback);

    if (uPokeAddr != 0)
    {
        if (iConnPort == 0)
        {
            iConnPort = iListenPort + 1;
        }
        SockaddrInit(&ref->peer, AF_INET);
        SockaddrInSetAddr(&ref->peer, uPokeAddr);
        SockaddrInSetPort(&ref->peer, iConnPort);
    }

    ref->state = 2;
    return 0;
}
// ARTIST 82B3DBD8 leaves the open socket owned by the object on bind failure.
static s32 CommSRPConnect(CommRef* common, const char* pAddr)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    sockaddr bindaddr;
    s32 iErr, iConnPort, iListenPort;
    u32 uAddr;
    SocketT* sock;

    if ((ref->state != 0) || (ref->socket != 0))
    {
        return -2;
    }

    if ((SockaddrInParse2(&uAddr, &iListenPort, &iConnPort, pAddr) & 3) != 3)
    {
        return -3;
    }
    if (iConnPort == 0)
    {
        iConnPort = iListenPort++;
    }

    _CommSRPResetTransfer(ref);

    sock = SocketOpen(AF_INET, SOCK_DGRAM, 0);
    _CommSRPSetSocket(ref, sock);
    if (ref->socket == 0)
    {
        return -4;
    }

    SockaddrInit(&bindaddr, AF_INET);
    SockaddrInSetPort(&bindaddr, iListenPort);

    iErr = SocketBind(ref->socket, &bindaddr, sizeof(bindaddr));
    if (iErr < 0)
    {
        NetPrintfCode("commsrp: error %d binding socket\n", iErr);
        return -5;
    }

    SockaddrInit(&ref->peer, AF_INET);
    SockaddrInSetAddr(&ref->peer, uAddr);
    SockaddrInSetPort(&ref->peer, iConnPort);

    SocketCallback(ref->socket, 2, 100, ref, CommSRPSocketCallback);

    ref->state = 1;
    return 0;
}
static s32 CommSRPPeek(CommRef* common, void* out, s32 capacity, u32* tick)
{
    CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
    if (ref->recvTail == ref->recvHead) return -7;
    CommSRPPacket* packet = reinterpret_cast<CommSRPPacket*>(ref->recvBuffer + ref->recvTail);
    const s32 size = packet->length - 1;
    memcpy(out, &packet->code + 1, size < capacity ? size : capacity);
    if (tick) *tick = packet->tick;
    return size;
}
static s32 CommSRPRecv(CommRef* common, void* out, s32 capacity, u32* tick)
{
    s32 result = CommSRPPeek(common, out, capacity, tick);
    if (result >= 0)
    {
        CommSRPRef* ref = reinterpret_cast<CommSRPRef*>(common);
        ref->recvTail = (ref->recvTail + ref->recvStride) % ref->recvSize;
    }
    return result;
}

extern "C" CommSRPRef* CommSRPConstruct(s32 maxwid, s32 maxinp, s32 maxout)
{
    CommSRPRef* ref;
    s32 iMemGroup = DirtyMemGroupQuery();

    ref = static_cast<CommSRPRef*>(DirtyMemAlloc(sizeof(*ref), COMM_SRP_MEM_ID, iMemGroup));
    if (ref == 0)
    {
        return 0;
    }
    memset(ref, 0, sizeof(*ref));
    ref->common.memgroup = iMemGroup;

    ref->common.Construct = reinterpret_cast<CommRef* (*)(s32, s32, s32)>(CommSRPConstruct);
    ref->common.Destroy = CommSRPDestroy;
    ref->common.Resolve = CommSRPResolve;
    ref->common.Unresolve = CommSRPUnresolve;
    ref->common.Listen = CommSRPListen;
    ref->common.Unlisten = CommSRPUnlisten;
    ref->common.Connect = CommSRPConnect;
    ref->common.Unconnect = CommSRPUnconnect;
    ref->common.Callback = CommSRPCallback;
    ref->common.Status = CommSRPStatus;
    ref->common.Tick = reinterpret_cast<u32 (*)(CommRef*)>(CommUDPTick);
    ref->common.Send = CommSRPSend;
    ref->common.Peek = CommSRPPeek;
    ref->common.Recv = CommSRPRecv;

    ref->common.maxwid = maxwid;
    ref->common.maxinp = maxinp;
    ref->common.maxout = maxout;

    NetCritInit(&ref->crit, "commsrp");

    ref->recvStride = maxwid + 11;
    ref->recvStride = (ref->recvStride + 3) & 0x7ffc;
    ref->recvSize = ref->recvStride * maxinp;
    ref->recvBuffer = static_cast<u8*>(DirtyMemAlloc(ref->recvSize, COMM_SRP_MEM_ID, ref->common.memgroup));
    ref->sendStride = maxwid + 11;
    ref->sendStride = (ref->sendStride + 3) & 0x7ffc;
    ref->sendSize = ref->sendStride * maxout;
    ref->sendBuffer = static_cast<u8*>(DirtyMemAlloc(ref->sendSize, COMM_SRP_MEM_ID, ref->common.memgroup));

    ref->recvLimit = maxinp / 8;

    _CommSRPSetSocket(ref, 0);

    ref->state = 0;
    ref->connectionId = 0;
    return ref;
}
