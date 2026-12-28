// DirtySDK native ProtoAdvt discovery owner, ARTIST82B3B348..82B3BF80.

#include <xtl.h>
#include "protoadvt.h"
#include "dirtylib_x360_internal.h"
#include "dirtymem.h"
#include "dirtynet.h"
#include "dirtylib.h"
#include <stddef.h>
#include <string.h>

typedef struct SocketT SocketT;
// DirtySDK protoadvt.c:42-77. The wire packet is the prefix of each local record.
typedef struct ProtoAdvtPacketT ProtoAdvtPacketT;
struct ProtoAdvtPacketT
{
    u8 ident[3];
    u8 freq;
    u8 seqn[4];
    char kind[32];
    char name[32];
    char note[192];
    char addr[120];
};

typedef struct ServListT ServListT;
struct ServListT
{
    ProtoAdvtPacketT packet;
    u32 timeout;
    char inetdot[16];
    u32 inetval;
    u32 hostval;
    s32 local;
    ServListT* next;
};

struct ProtoAdvtRefT
{
    NetCritT crit; ServListT* announced; ServListT* first; ServListT* end;
    s32 memGroup, probePending, reserved; SocketT* socket; struct sockaddr destination; u32 revision;
};
CGS_STATIC_ASSERT((sizeof(ServListT) == 420), "ARTIST advertisement record");
CGS_STATIC_ASSERT((sizeof(ProtoAdvtPacketT) == 384), "ARTIST packet extent");
CGS_STATIC_ASSERT((offsetof(ServListT, timeout) == 384), "ARTIST record packet prefix");
CGS_STATIC_ASSERT((offsetof(ServListT, next) == 416), "ARTIST list link");
CGS_STATIC_ASSERT((sizeof(ProtoAdvtRefT) == 88), "ARTIST advert module");
CGS_STATIC_ASSERT((offsetof(ProtoAdvtRefT, socket) == 64), "ARTIST advert socket");
SocketT* SocketOpen(s32, s32, s32);
s32 SocketBind(SocketT*, const struct sockaddr*, s32);
s32 SocketClose(SocketT*);
s32 SocketCallback(SocketT*, s32, s32, void*, s32 (*)(SocketT*, s32, void*));
s32 SocketSendto(SocketT*, const char*, s32, s32, const struct sockaddr*, s32);
s32 SocketRecvfrom(SocketT*, char*, s32, s32, struct sockaddr*, s32*);
s32 SocketHost(struct sockaddr*, s32, const struct sockaddr*, s32);
char* SockaddrInGetAddrText(const struct sockaddr*, char*, s32);
const char* SocketInAddrGetText(u32);
s32 ds_stricmp(const char*, const char*);
char* ds_strnzcpy(char*, const char*, s32);
// ARTIST uses one base for the adjacent globals g_count and g_ref (DecFIGS protoadvt.c:110-111).
typedef struct ProtoAdvtGlobals ProtoAdvtGlobals;
struct ProtoAdvtGlobals
{
    s32 g_count;
    ProtoAdvtRefT* g_ref;
};
static ProtoAdvtGlobals g_state;
CGS_STATIC_ASSERT(offsetof(ProtoAdvtGlobals, g_ref) == 4, "ARTIST advertisement globals");
static const s32 ADVT_MEM_ID = 0x70616476;
// DWARF protoadvt.c:137; expanded at every use.
static s32 _ProtoAdvtSendPacket(ProtoAdvtRefT* pRef, const ProtoAdvtPacketT* pPacket)
{
    s32 iPacketSize = sizeof(*pPacket);
    return SocketSendto(pRef->socket, (const char*)pPacket, iPacketSize, 0, &pRef->destination, sizeof(pRef->destination));
}

// DWARF protoadvt.c:190; expanded in _ProtoAdvtCallback.
static s32 _ProtoAdvtRecvPacket(ProtoAdvtRefT* pRef, ProtoAdvtPacketT* pPacket, struct sockaddr* pFrom)
{
    s32 iFromLen = sizeof(*pFrom);
    return SocketRecvfrom(pRef->socket, (char*)pPacket, sizeof(*pPacket), 0, pFrom, &iFromLen);
}

// DWARF protoadvt.c:240
static void _ProtoAdvtRequestSeed(ProtoAdvtRefT* pRef)
{
    ProtoAdvtPacketT Packet;
    memset(&Packet, 0, sizeof(Packet));
    Packet.ident[0] = "gEA"[0];
    Packet.ident[1] = "gEA"[1];
    Packet.ident[2] = "gEA"[2];
    Packet.kind[0] = '?';
    _ProtoAdvtSendPacket(pRef, &Packet);
}

// ARTIST 0x82B3B348; DWARF protoadvt.c:274.
static s32 _ProtoAdvtCallback(SocketT* sock, s32 flags, void* _ref)
{
    s32 len;
    s32 local;
    struct sockaddr base;
    struct sockaddr from;
    ServListT* list;
    ServListT* item;
    ServListT** link;
    ProtoAdvtPacketT packet;
    ProtoAdvtRefT* ref = (ProtoAdvtRefT*)_ref;
    u32 tick;

    if (!NetCritTry(&ref->crit))
    {
        NetPrintfCode("protoadvt: could not acquire critical section\n");
        return 0;
    }

    while (ref->socket != NULL)
    {
        // ask the other hosts for their adverts once
        if (ref->probePending > 0)
        {
            ref->probePending = 0;
            _ProtoAdvtRequestSeed(ref);
        }
        packet.kind[0] = 0;
        len = _ProtoAdvtRecvPacket(ref, &packet, &from);
        if ((len <= 0) || (packet.kind[0] == 0))
        {
            break;
        }

        // see if the sender is this host
        SocketHost(&base, sizeof(base), &from, sizeof(from));
        local = 0;
        if ((base.sa_family == from.sa_family) && (from.sa_family == AF_INET))
        {
            local = (memcmp(&from.sa_data, &base.sa_data, 6) == 0);
        }
        if ((packet.ident[0] != "gEA"[0]) || (packet.ident[1] != "gEA"[1]) || (packet.ident[2] != "gEA"[2]))
        {
            continue;
        }

        if ((packet.kind[0] == '?') && (packet.kind[1] == 0))
        {
            // a seed request: announce again within a second
            tick = NetTick() + 1000;
            for (list = ref->announced; list != NULL; list = list->next)
            {
                if (list->timeout > tick)
                {
                    list->timeout = tick;
                }
            }
            continue;
        }
        if (packet.name[0] == 0)
        {
            continue;
        }

        for (list = ref->first, item = NULL; list != ref->end; ++list)
        {
            if ((item == NULL) && (list->packet.name[0] == 0))
            {
                item = list;
            }
            if ((ds_stricmp(packet.kind, list->packet.kind) == 0) && (ds_stricmp(packet.name, list->packet.name) == 0) &&
                (memcmp(packet.seqn, list->packet.seqn, sizeof(packet.seqn)) == 0))
            {
                break;
            }
        }
        if ((list == ref->end) && (item != NULL))
        {
            list = item;
            memset(list, 0, sizeof(*list));
            memcpy(list->packet.seqn, packet.seqn, sizeof(list->packet.seqn));
            ds_strnzcpy(list->packet.kind, packet.kind, sizeof(list->packet.kind));
            ds_strnzcpy(list->packet.name, packet.name, sizeof(list->packet.name));
            ds_strnzcpy(list->packet.note, packet.note, sizeof(list->packet.note));
            ref->revision += 1;
            // as in the original, the four sequence bytes of the format have no arguments (0x82B3B610..0x82B3B658)
            NetPrintfCode("protoadvt: added new advert name=%s freq=%d addr=%s seqn=%02x%02x%02x%02x\n", list->packet.name, packet.freq,
                          SocketInAddrGetText(SockaddrInGetAddr(&from)));
        }
        if (list != ref->end)
        {
            ds_strnzcpy(list->packet.addr, packet.addr, sizeof(list->packet.addr));
            ds_strnzcpy(list->packet.note, packet.note, sizeof(list->packet.note));
            list->timeout = NetTick() + (packet.freq * 1000 * 2) + 1000;
            list->local = local;
            list->inetval = SockaddrInGetAddr(&from);
            list->hostval = SockaddrInGetAddr(&base);
            SockaddrInGetAddrText(&from, list->inetdot, sizeof(list->inetdot));
            ref->revision += 1;
        }
    }

    // drop the adverts that ran out
    tick = NetTick();
    for (list = ref->first; list != ref->end; ++list)
    {
        if ((list->packet.name[0] != 0) && ((list->packet.addr[0] == 0) || (list->timeout == 0) || (tick > list->timeout)))
        {
            NetPrintfCode("protoadvt: expiring advert name=%s\n", list->packet.name);
            list->packet.name[0] = 0;
            list->packet.kind[0] = 0;
            ref->revision += 1;
        }
    }

    // tell the others about cancelled announcements
    for (link = &ref->announced; *link != NULL;)
    {
        if ((*link)->timeout == 0)
        {
            item = *link;
            *link = item->next;
            NetPrintfCode("protoadvt: canceling announcement name=%s\n", item->packet.name);
            item->packet.addr[0] = 0;
            _ProtoAdvtSendPacket(ref, &item->packet);
            DirtyMemFree(item, ADVT_MEM_ID, ref->memGroup);
        }
        else
        {
            link = &(*link)->next;
        }
    }

    // repeat our own
    tick = NetTick();
    for (list = ref->announced; list != NULL; list = list->next)
    {
        if (tick > list->timeout)
        {
            _ProtoAdvtSendPacket(ref, &list->packet);
            list->timeout = tick + (list->packet.freq * 1000);
        }
    }
    NetCritLeave(&ref->crit);
    return 0;
}

s32 ProtoAdvtAnnounce(ProtoAdvtRefT* ref, const char* kind, const char* name,
                                  const char* note, const char* address, s32 frequency)
{
    ServListT *item, *list;
    u32 tick;
    if (!frequency) frequency = 30;
    if (frequency < 2) frequency = 2;
    if (frequency > 250) frequency = 250;
    if (!kind || !*kind) { NetPrintfCode("protoadvt: error, invalid kind\n"); return -1; }
    if (!name || !*name) { NetPrintfCode("protoadvt: error, invalid name\n"); return -2; }
    if (!note) { NetPrintfCode("protoadvt: error, invalid note\n"); return -3; }
    if (!address) { NetPrintfCode("protoadvt: error, invalid addr\n"); return -4; }
    for (list = ref->announced; list; list = list->next)
    {
        if (!ds_stricmp(kind, list->packet.kind) && !ds_stricmp(name, list->packet.name))
        {
            if (ds_stricmp(address, list->packet.addr))
            {
                ds_strnzcpy(list->packet.addr, address, sizeof(list->packet.addr));
                list->timeout = NetTick() - 1;
            }
            if (ds_stricmp(note, list->packet.note))
            {
                ds_strnzcpy(list->packet.note, note, sizeof(list->packet.note));
                list->timeout = NetTick() - 1;
            }
            return 0;
        }
    }

    item = (ServListT*)DirtyMemAlloc(sizeof(*item), ADVT_MEM_ID, ref->memGroup);
    tick = NetTick();
    item->timeout = tick;
    item->packet.ident[0] = "gEA"[0];
    item->packet.ident[1] = "gEA"[1];
    item->packet.ident[2] = "gEA"[2];
    item->packet.freq = frequency;
    item->packet.seqn[0] = tick >> 24;
    item->packet.seqn[1] = tick >> 16;
    item->packet.seqn[2] = tick >> 8;
    item->packet.seqn[3] = tick;
    ds_strnzcpy(item->packet.kind, kind, sizeof(item->packet.kind));
    ds_strnzcpy(item->packet.name, name, sizeof(item->packet.name));
    ds_strnzcpy(item->packet.addr, address, sizeof(item->packet.addr));
    ds_strnzcpy(item->packet.note, note, sizeof(item->packet.note));
    NetPrintfCode("protoadvt: broadcasting new announcement name=%s freq=%d\n", item->packet.name, item->packet.freq);
    SocketSendto(ref->socket, (const char*)&item->packet, sizeof(item->packet), 0, &ref->destination, 16);
    item->timeout = NetTick() + 250;
    NetCritEnter(&ref->crit);
    item->next = ref->announced;
    ref->announced = item;
    NetCritLeave(&ref->crit);
    return 0;
}
s32 ProtoAdvtCancel(ProtoAdvtRefT* ref, const char* kind, const char* name)
{
    ServListT* item;
    NetCritEnter(&ref->crit);
    item = ref->announced;
    for (; item; item = item->next)
        if ((!kind || !ds_stricmp(kind, item->packet.kind)) && (!name || !ds_stricmp(name, item->packet.name)))
        { item->timeout = 0; break; }
    NetCritLeave(&ref->crit);
    return item ? 0 : -1;
}
ProtoAdvtRefT* ProtoAdvtConstruct(s32 maxRecords)
{
    s32 group = DirtyMemGroupQuery();
    ProtoAdvtRefT* ref;
    SocketT* socket;
    s32 bytes;
    const u32 zero = 0;
    struct sockaddr_in bindaddr, peeraddr;
    u8 *localBytes, *destBytes;
    if (g_state.g_ref) { ++g_state.g_count; return g_state.g_ref; }
    ref = (ProtoAdvtRefT*)DirtyMemAlloc(sizeof(*ref), ADVT_MEM_ID, group);
    if (!ref) return 0;
    memset(ref, 0, sizeof(*ref)); ref->memGroup = group;
    if (maxRecords < 4) maxRecords = 4;
    bytes = maxRecords * sizeof(ServListT);
    ref->first = (ServListT*)DirtyMemAlloc(bytes, ADVT_MEM_ID, group);
    if (!ref->first) { DirtyMemFree(ref, ADVT_MEM_ID, ref->memGroup); return 0; }
    ref->end = ref->first + maxRecords;
    memset(ref->first, 0, (char*)ref->end - (char*)ref->first);
    ref->revision = 1;
    socket = SocketOpen(AF_INET, SOCK_DGRAM, 0);
    if (!socket) { DirtyMemFree(ref, ADVT_MEM_ID, ref->memGroup); return 0; }
    g_state.g_ref = ref; g_state.g_count = 1;
    NetCritInit(&ref->crit, "protoadvt"); NetCritEnter(&ref->crit);
    bindaddr.sin_port = 0;
    bindaddr.sin_family = AF_INET;
    bindaddr.sin_addr.s_addr = 0;
    memcpy(bindaddr.sin_zero, &zero, sizeof(zero));
    memcpy(bindaddr.sin_zero + sizeof(zero), &zero, sizeof(zero));
    localBytes = (u8*)&bindaddr;
    localBytes[2] = 0x27;
    localBytes[3] = 0x0f;
    SocketBind(socket, (struct sockaddr*)&bindaddr, sizeof(bindaddr));

    peeraddr.sin_addr.s_addr = 0;
    peeraddr.sin_port = 0;
    peeraddr.sin_family = AF_INET;
    memcpy(peeraddr.sin_zero, &zero, sizeof(zero));
    memcpy(peeraddr.sin_zero + sizeof(zero), &zero, sizeof(zero));
    destBytes = (u8*)&peeraddr;
    destBytes[2] = 0x27;
    destBytes[3] = 0x0f;
    destBytes[7] = 0xff; destBytes[6] = 0xff; destBytes[5] = 0xff; destBytes[4] = 0xff;
    memcpy(&ref->destination, &peeraddr, sizeof(peeraddr));
    ref->probePending = 1; ref->socket = socket;
    SocketCallback(socket, 2, 100, ref, _ProtoAdvtCallback);
    NetCritLeave(&ref->crit);
    _ProtoAdvtRequestSeed(ref);
    return ref;
}
void ProtoAdvtDestroy(ProtoAdvtRefT* ref)
{
    SocketT* socket;
    if (!ref) return;
    if (g_state.g_count > 1) { --g_state.g_count; return; }
    g_state.g_ref = 0;
    g_state.g_count = 0;
    while (ref->announced)
    {
        ProtoAdvtCancel(ref, ref->announced->packet.kind, ref->announced->packet.name);
        _ProtoAdvtCallback(ref->socket, 0, ref);
    }
    NetCritEnter(&ref->crit); socket = ref->socket; ref->socket = 0; NetCritLeave(&ref->crit);
    SocketClose(socket); NetCritKill(&ref->crit);
    DirtyMemFree(ref->first, ADVT_MEM_ID, ref->memGroup);
    DirtyMemFree(ref, ADVT_MEM_ID, ref->memGroup);
}
u32 ProtoAdvtLocate(ProtoAdvtRefT* ref, const char* kind, const char* name, u32* localAddress, u32 fallback)
{
    ServListT* item;
    if (ref)
    {
        for (item = ref->first; item != ref->end; ++item)
        {
            if (item->packet.name[0] && !item->local && (!kind || !*kind || !ds_stricmp(kind, item->packet.kind)) &&
                (!name || !*name || !ds_stricmp(item->packet.name, name)) && item->inetval)
            {
                if (localAddress) *localAddress = item->hostval;
                fallback = item->inetval;
                break;
            }
        }
    }
    return fallback;
}
