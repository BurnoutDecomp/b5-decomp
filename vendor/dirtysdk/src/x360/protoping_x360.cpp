// DirtySDK native X360 ProtoPing: ARTIST82B381F8..82B38C5C.

#include "types.hpp"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtyaddr.h"
#include "netconn.h"
#include <xtl.h>
#include <xonline.h>
#include <stddef.h>
#include <string.h>

struct ProtoPingRequestT
{
    ProtoPingRequestT* next; s32 ping; s32 sequence; s32 retries;
    XNQOS* qos; s32 state; s32 type; u32 address;
    XSESSION_INFO session; XSESSION_SEARCHRESULT_HEADER* search;
    XOVERLAPPED overlapped; s32 dataLength; u8 data[256];
};
struct ProtoPingRefT
{
    ProtoPingRequestT* requests; s32 sequence; s32 userIndex;
    XNKID listenKey; u32 listening; s32 probes, memGroup;   // listening is tested unsigned (ARTIST 0x82B38984 cmplwi)
};
struct ProtoPingResponseT
{
    DirtyAddrT Addr; u32 uAddr; s16 iPing; u16 uSeqn, uNumRetries; u8 uType, bServer;
};
CGS_STATIC_ASSERT((sizeof(ProtoPingRefT) == 32), "ARTIST ProtoPing module");
CGS_STATIC_ASSERT((sizeof(ProtoPingRequestT) == 384), "ARTIST ProtoPing request");
CGS_STATIC_ASSERT((offsetof(ProtoPingRequestT, session) == 32), "ARTIST session");
CGS_STATIC_ASSERT((offsetof(ProtoPingRequestT, search) == 92), "ARTIST session buffer");
CGS_STATIC_ASSERT((offsetof(ProtoPingRequestT, overlapped) == 96), "ARTIST session async");
CGS_STATIC_ASSERT((offsetof(ProtoPingRequestT, data) == 128), "ARTIST request data");
CGS_STATIC_ASSERT((sizeof(ProtoPingResponseT) == 76), "ARTIST response");
extern "C" { u32 NetTick(void); u32 SocketNtohl(u32); }
static const s32 PING_MEM_ID = 0x70706e67;

// ARTIST82B381F8: append request with original sequence and bounded payload.
static ProtoPingRequestT* PingAllocRequest(ProtoPingRefT* ref, s32 type, const u8* data, s32 length)
{
    ProtoPingRequestT* item = static_cast<ProtoPingRequestT*>(DirtyMemAlloc(sizeof(*item), PING_MEM_ID, ref->memGroup));
    if (!item) { NetPrintfCode("protopingxenon: error allocating request\n"); return 0; }
    memset(item, 0, sizeof(*item));
    item->type = type; item->sequence = ++ref->sequence;
    if (length < 0) length = static_cast<s32>(strlen(reinterpret_cast<const char*>(data))) + 1;
    // sizeof() makes the clamp test unsigned (ARTIST cmplwi 0x100 at 0x82B38298).
    if (length > sizeof(item->data)) { NetPrintfCode("protopingxenon: clamping data (length=%d) to %d bytes\n", length, sizeof(item->data)); length = sizeof(item->data); }
    if (length) memcpy(item->data, data, length);
    item->dataLength = length;
    // The DirtySDK list-tail walk from the head pointer viewed as a node (next is at +0):
    // ARTIST 0x82B382D8..0x82B382F8.
    ProtoPingRequestT* pLast;
    for (pLast = reinterpret_cast<ProtoPingRequestT*>(&ref->requests); pLast->next != 0; pLast = pLast->next)
        ;
    pLast->next = item;
    return item;
}

// ARTIST 82B38308 releases the request in its owning link. The native calls
// precede a fresh load of that link before accessing or unlinking the request.
static void PingFreeRequest(ProtoPingRefT* ref, ProtoPingRequestT* item)
{
    ProtoPingRequestT** link = &ref->requests;
    for (; *link; link = &(*link)->next)
    {
        if (*link == item)
        {
            if ((*link)->qos)
                XNetQosRelease((*link)->qos);
            if ((*link)->state == 1)
            {
                XCancelOverlapped(&(*link)->overlapped);
                if ((*link)->search)
                    DirtyMemFree((*link)->search, PING_MEM_ID, ref->memGroup);
            }
            *link = (*link)->next;
            DirtyMemFree(item, PING_MEM_ID, ref->memGroup);
            return;
        }
    }
}

// ARTIST82B383C0: session-id lookup first, then peer QoS query.
static void PingStartPeer(ProtoPingRefT* ref, ProtoPingRequestT* item)
{
    if (item->state == 0)
    {
        DWORD bytes = 0;
        if (XSessionSearchByID(item->session.sessionID, ref->userIndex, &bytes, 0, 0) == ERROR_INSUFFICIENT_BUFFER)
        {
            item->search = static_cast<XSESSION_SEARCHRESULT_HEADER*>(DirtyMemAlloc(bytes, PING_MEM_ID, ref->memGroup));
            if (!item->search)
            {
                NetPrintfCode("protopingxenon: error allocating session result buffer\n");
                return;
            }
            if (XSessionSearchByID(item->session.sessionID, ref->userIndex, &bytes, item->search,
                                   &item->overlapped) == ERROR_IO_PENDING)
                item->state = 1;
            else
            {
                NetPrintfCode("protopingxenon: error identifying session\n");
                item->state = 4;
                return;
            }
        }
        else
        {
            NetPrintfCode("protopingxenon: error identifying session\n");
            item->state = 4;
            return;
        }
    }

    if (item->state == 1)
    {
        const DWORD result = XGetOverlappedResult(&item->overlapped, 0, FALSE);
        if (result == ERROR_SUCCESS)
        {
            if (item->search->dwSearchResults == 1)
            {
                // ARTIST 82B384A0 through 82B384AC stages pointers to the request's
                // session members before copying the XDK session result into it.
                const XNADDR* pAddress = &item->session.hostAddress;
                const XNKID* pId = &item->session.sessionID;
                const XNKEY* pKey = &item->session.keyExchangeKey;
                memcpy(&item->session, &item->search->pResults->info, sizeof(item->session));
                item->state = XNetQosLookup(1, &pAddress, &pId, &pKey, 0, 0, 0, ref->probes, 0, 0, 0, &item->qos) ? 4 : 2;
            }
            else
                item->state = 4;
        }
        else if (result != ERROR_IO_INCOMPLETE)
        {
            NetPrintfCode("protopingxenon: error %d getting user session, aborting\n", result);
            item->ping = 0;
            item->state = 4;
        }
        if (item->state != 1)
            DirtyMemFree(item->search, PING_MEM_ID, ref->memGroup);
    }
}

// ARTIST82B38578: resolve local, service-id, or mapped server address.
static void PingStartServer(ProtoPingRefT* ref, ProtoPingRequestT* item)
{
    if (item->state == 0)
    {
        IN_ADDR address;
        DWORD service;
        s32 result;
        if (item->address == 0)
        {
            address.s_addr = NetConnStatus(0x686f7374, 0, 0, 0); // host
            service = NetConnStatus(0x73657276, 0, 0, 0); // serv
        }
        else if ((item->address & 0xffff0000u) == 0x45410000u)
        {
            XONLINE_SERVICE_INFO info;
            if (NetConnStatus(0x73657276, item->address, &info, sizeof(info)) < 0)
            {
                NetPrintfCode("protopingxenon: failed to lookup service 0x%08x\n", item->address);
                item->state = 4;
                return;
            }
            address.s_addr = SocketNtohl(info.serviceIP.s_addr);
            service = info.dwServiceID;
        }
        else
        {
            sockaddr input, mapped;
            u32 val2 = item->address;
            // ARTIST 0x82B38628..0x82B38670: the typed clears of SockaddrInit, then the address a byte at a time, low byte first.
            input.sa_family = AF_INET;
            *reinterpret_cast<u16*>(input.sa_data) = 0; // typed store: ARTIST 0x82B3863C
            *reinterpret_cast<u32*>(&input.sa_data[2]) = 0; // typed store: ARTIST 0x82B38628
            *reinterpret_cast<u32*>(&input.sa_data[6]) = 0; // typed store: ARTIST 0x82B38644
            *reinterpret_cast<u32*>(&input.sa_data[10]) = 0; // typed store: ARTIST 0x82B3864C
            input.sa_data[5] = static_cast<char>(val2); val2 >>= 8;
            input.sa_data[4] = static_cast<char>(val2); val2 >>= 8;
            input.sa_data[3] = static_cast<char>(val2); val2 >>= 8;
            input.sa_data[2] = static_cast<char>(val2);
            if (NetConnControl(0x6d616472, 0, 0, &input, &mapped) == 0) // madr
            {
                address.s_addr = (((((static_cast<u8>(mapped.sa_data[2]) << 8) | static_cast<u8>(mapped.sa_data[3])) << 8) |
                                   static_cast<u8>(mapped.sa_data[4])) << 8) | static_cast<u8>(mapped.sa_data[5]);
                service = NetConnStatus(0x73616472, address.s_addr, 0, 0); // sadr
                if (service == 0)
                {
                    service = NetConnStatus(0x786c7370, 0, 0, 0); // xlsp
                }
            }
            else
            {
                NetPrintfCode("protopingxenon: failed to resolve secure address 0x%08x\n", item->address);
                item->state = 4;
                return;
            }
        }
        result = XNetQosLookup(0, 0, 0, 0, 1, &address, &service, ref->probes, 0, 0, 0, &item->qos);
        if (result != 0)
        {
            NetPrintfCode("protopingxenon: [%d] QoS returned error 0x%08x\n", item->sequence, result);
        }
        item->state = (result != 0) ? 4 : 2;
    }
}
// ARTIST82B38770: progress outstanding native QoS work until one completes.
static ProtoPingRequestT* PingPoll(ProtoPingRefT* ref)
{
    for (ProtoPingRequestT* item = ref->requests; item; item = item->next)
    {
        if (NetConnStatus(0x6f6e6c6e, 0, 0, 0) != 1)
        {
            NetPrintfCode("protopingxenon: warning, attempting to ping while not online\n");
            item->state = 4;
        }
        if (item->state < 2)
        {
            if (item->type == 0) PingStartPeer(ref, item);
            if (item->type == 1) PingStartServer(ref, item);
        }
        if (item->state == 2 && (item->qos->axnqosinfo[0].bFlags & XNET_XNQOSINFO_COMPLETE))
        {
            item->ping = item->qos->axnqosinfo[0].wRttMedInMsecs;
            if (!item->ping) item->ping = 1;
            else if (item->ping == 0xffff) item->ping = 0;
            item->state = 3;
            NetPrintfCode("protopingxenon: [%d] ping=%d tick=%d\n", item->sequence, item->ping, NetTick());
            // ARTIST 82B38868 reloads the QoS pointer after the diagnostic call.
            const XNQOSINFO& info = item->qos->axnqosinfo[0];
            item->retries = info.cProbesXmit - info.cProbesRecv;
        }
        if (item->state == 3 || item->state == 4)
        {
            if (item->state == 4) NetPrintfCode("protopingxenon: request %d failed\n", item->sequence);
            return item;
        }
    }
    return 0;
}

extern "C" ProtoPingRefT* ProtoPingCreate(s32 maxPings)
{
    (void)maxPings;
    const s32 group = DirtyMemGroupQuery();
    ProtoPingRefT* ref = static_cast<ProtoPingRefT*>(DirtyMemAlloc(sizeof(*ref), PING_MEM_ID, group));
    if (!ref) return 0;
    memset(ref, 0, sizeof(*ref)); ref->memGroup = group; ref->probes = 1;
    return ref;
}
extern "C" void ProtoPingDestroy(ProtoPingRefT* ref)
{
    if (!ref) NetPrintfCode("protopingxenon: trying to destroy a NULL ref\n");
    while (ref->requests) PingFreeRequest(ref, ref->requests);
    if (ref->listening) XNetQosListen(&ref->listenKey, 0, 0, 0, 16);
    DirtyMemFree(ref, PING_MEM_ID, ref->memGroup);
}
// ARTIST 82B38A3C calls the CRT to clear the listener key.
#pragma function(memset)
extern "C" s32 ProtoPingControl(ProtoPingRefT* ref, s32 control, s32 value, void* data)
{
    if (control == 0x6e707262) { ref->probes = value; return 0; } // nprb
    if (control == 0x73657373) // sess
    {
        if (ref->listening)
        {
            XNetQosListen(&ref->listenKey, 0, 0, 0, 16);
            memset(&ref->listenKey, 0, sizeof(ref->listenKey)); ref->listening = 0;
        }
        if (data)
        {
            XNetQosListen(static_cast<XNKID*>(data), 0, 0, 0, 1);
            memcpy(&ref->listenKey, data, 8); ref->listening = 1;
        }
        return 0;
    }
    if (control == 0x75696478) { ref->userIndex = value; return 0; } // uidx
    return -1;
}
#pragma intrinsic(memset)

extern "C" s32 ProtoPingRequest(ProtoPingRefT* ref, DirtyAddrT* address, const u8* data,
                                 s32 length, s32 timeout, s32 ttl)
{
    (void)timeout; (void)ttl;
    ProtoPingRequestT* item = PingAllocRequest(ref, 0, data, length);
    if (!item) return 0;
    memcpy(&item->session.sessionID, address, 8);
    return item->sequence;
}
extern "C" s32 ProtoPingRequestServer(ProtoPingRefT* ref, u32 address, const u8* data,
                                       s32 length, s32 timeout, s32 ttl)
{
    (void)timeout; (void)ttl;
    if (!NetConnStatus(0x73656375, 0, 0, 0)) return 0; // secu
    ProtoPingRequestT* item = PingAllocRequest(ref, 1, data, length);
    if (!item) return 0;
    item->address = address;
    return item->sequence;
}
extern "C" s32 ProtoPingResponse(ProtoPingRefT* ref, u8* data, s32* length, ProtoPingResponseT* response)
{
    ProtoPingRequestT* item = PingPoll(ref);
    if (!item) return 0;
    const s32 ping = item->ping > 0 ? item->ping : -1;
    if (response)
    {
        memset(response, 0, sizeof(*response));
        response->iPing = static_cast<s16>(ping);
        response->uSeqn = static_cast<u16>(item->sequence);
        response->bServer = item->type == 1;
        response->uNumRetries = static_cast<u16>(item->retries);
        memcpy(&response->Addr, &item->session.sessionID, 8);
    }
    if (length)
    {
        if (*length > item->dataLength) *length = item->dataLength;
        if (*length) memcpy(data, item->data, *length);
    }
    PingFreeRequest(ref, item);
    return ping;
}
