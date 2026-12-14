#include "dirtynet_x360_internal.h"
#include "dirtylsp.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <string.h>

extern "C" {
u32 SocketInTextGetAddr(const char*);
const char* SocketInAddrGetText(u32);
char* SockaddrInGetAddrText(const sockaddr*, char*, s32);
char* ds_strnzcpy(char*, const char*, s32);
}

// The XDK's public sockaddr (sa_family, then sa_data[14] as char): ARTIST reads and writes the port (sa_data[0..1]) and the
// IPv4 address (sa_data[2..5]) as individual network-order bytes (SocketMapAddress 0x82B2B170..0x82B2B2C4).
static u16 SocketReadPort(const sockaddr* value)
{
    return static_cast<u16>((static_cast<u16>(static_cast<u8>(value->sa_data[0])) << 8) | static_cast<u8>(value->sa_data[1]));
}
static void SocketWriteAddr(sockaddr* value, u32 address)
{
    value->sa_data[5] = static_cast<char>(address); address >>= 8;
    value->sa_data[4] = static_cast<char>(address); address >>= 8;
    value->sa_data[3] = static_cast<char>(address); address >>= 8;
    value->sa_data[2] = static_cast<char>(address);
}
static void SocketWritePort(sockaddr* value, u32 port)
{
    value->sa_data[1] = static_cast<char>(port);
    value->sa_data[0] = static_cast<char>(port >> 8);
}
// ARTIST82B2AF40: wildcard supported only at the start or end.
static u32 SocketNameMatch(const char* name, const char* pattern)
{
    const char* end = pattern + strlen(pattern) - 1;
    if (*pattern == '*')
    {
        const char* tail = name + strlen(name);
        while (--tail != name && end != pattern && *tail == *end) --end;
        if (*end == '*') { ++tail; ++end; }
        return strcmp(tail, end) == 0;
    }
    if (*end == '*')
    {
        while (*name && *pattern && *name == *pattern) { ++name; ++pattern; }
        return *pattern == '*';
    }
    return strcmp(name, pattern) == 0;
}

// ARTIST82B2B0A0: first matching nonempty name-map record.
static SocketNameMapX360* SocketFindName(SocketStateX360* state, const char* name)
{
    SocketNameMapX360* map = state->nameMap;
    while (*map->match)
    {
        if (SocketNameMatch(name, map->match))
        {
            NetPrintfCode("dirtynetwin: name remap %s", name);
            NetPrintfCode(" to %s\n", map->remapAddress ? SocketInAddrGetText(map->remapAddress) : map->remapName);
            break;
        }
        ++map;
    }
    // ARTIST 0x82B2B120 tests the record after the loop (the first byte of its match string) on the way out.
    return *map->match ? map : 0;
}

// ARTIST82B2B150: name remapping precedes the native address/port map.
const sockaddr* SocketMapAddress(sockaddr* output, const sockaddr* input)
{
    u32 address = (static_cast<u32>(static_cast<u8>(input->sa_data[2])) << 24) | (static_cast<u32>(static_cast<u8>(input->sa_data[3])) << 16) |
                  (static_cast<u32>(static_cast<u8>(input->sa_data[4])) << 8) | static_cast<u8>(input->sa_data[5]);
    const u32 port = (static_cast<u32>(static_cast<u8>(input->sa_data[0])) << 8) | static_cast<u8>(input->sa_data[1]);
    char text[16];
    SockaddrInGetAddrText(input, text, sizeof(text));
    SocketStateX360* state = _Socket_pState;
    SocketNameMapX360* named = SocketFindName(state, text);
    if (named)
    {
        if (named->remapAddress) address = named->remapAddress;
        else NetPrintfCode("dirtynetwin: warning -- could not map address %s using name map, as remap address is not yet specified\n", text);
    }
    for (SocketAddrMapX360* map = state->addressMap; map->remap; ++map)
    {
        if (map->address == (map->mask & address) && (!map->port || !port || map->port == port))
        {
            const u32 newPort = map->remapPort ? map->remapPort : port;
            NetPrintfCode("dirtynetwin: addr remap %s:%d", SocketInAddrGetText(address), port);
            NetPrintfCode(" to %s:%d\n", SocketInAddrGetText(map->remap), newPort);
            memcpy(output, input, 16);
            SocketWritePort(output, newPort);
            SocketWriteAddr(output, map->remap);
            return output;
        }
    }
    return input;
}

static s32 SocketLookupDnsDone(HostentT* host)
{
    XNDNS* dns = reinterpret_cast<XNDNS*>(host->sema);
    HANDLE event = reinterpret_cast<HANDLE>(host->thread);
    if (event && WaitForSingleObject(event, 0) == WAIT_OBJECT_0)
    {
        if (dns->iStatus)
        {
            if (dns->iStatus != WSAEINPROGRESS)
            {
                NetPrintfCode("socketlookupdone: failure, err=%d\n", dns->iStatus);
                host->done = -1;
            }
        }
        else
        {
            host->done = 1;
            if (dns->cina)
            {
                host->addr = dns->aina[0].s_addr;
                NetPrintfCode("socketlookupdone: success, addr=%s\n", SocketInAddrGetText(host->addr));
            }
        }
    }
    return host->done;
}
static void SocketLookupDnsFree(HostentT* host)
{
    SocketStateX360* state = _Socket_pState;
    if (host->sema) XNetDnsRelease(reinterpret_cast<XNDNS*>(host->sema));
    if (host->thread) WSACloseEvent(reinterpret_cast<HANDLE>(host->thread));
    DirtyMemFree(host, SOCKET_MEM_ID, state->memGroup);
}

static s32 SocketLookupLspDone(HostentT* host)
{
    SocketStateX360* state = _Socket_pState;
    if (host->done == 1) return 1;
    s32 result = DirtyLSPQueryDone(state->lsp, host);
    if (result == 1)
    {
        u32 resolved = host->addr;
        host->addr = state->nextAddress++;
        u32 index = 0;
        while (index < 32 && state->addressMap[index].address) ++index;
        if (index < 32)
        {
            for (u32 i = 0; i < 32; ++i)
            {
                SocketNameMapX360& name = state->nameMap[i];
                if (strcmp(host->name, name.remapName) == 0)
                {
                    if (index == 32) break;
                    name.remapAddress = host->addr;
                    SocketAddrMapX360& map = state->addressMap[index++];
                    map.address = host->addr; map.mask = ~0u; map.remap = resolved;
                    map.port = name.port; map.remapPort = name.remapPort;
                }
            }
        }
        if (index == 32) NetPrintfCode("dirtynetwin: warning -- could not add lsp query result to address map\n");
    }
    return result;
}
static void SocketLookupLspFree(HostentT* host)
{
    SocketStateX360* state = _Socket_pState;
    DirtyLSPQueryFree(state->lsp, host);
    DirtyMemFree(host, SOCKET_MEM_ID, state->memGroup);
}

extern "C" HostentT* SocketLookup(const char* pText, s32 iTimeout)
{
    SocketStateX360* pState = _Socket_pState;
    HostentT* pHost;
    s32 iAddr;
    if (iTimeout < 0) return 0;
    pHost = static_cast<HostentT*>(DirtyMemAlloc(sizeof(*pHost), SOCKET_MEM_ID, pState->memGroup));
    memset(pHost, 0, sizeof(*pHost));
    pHost->Done = SocketLookupDnsDone; pHost->Free = SocketLookupDnsFree;
    NetPrintfCode("dirtynetwin: looking up address for '%s'\n", pText);
    if (pState->dnsRemap)
    {
        SocketNameMapX360* map = SocketFindName(pState, pText);
        if (map)
        {
            if (!map->remapAddress)
            {
                ds_strnzcpy(pHost->name, map->remapName, sizeof(pHost->name));
                iAddr = DirtyLSPQueryStart(pState->lsp, pHost);
                if (iAddr)
                {
                    NetPrintfCode("dirtynetwin: error %d initiating service query\n", iAddr);
                    SocketLookupLspFree(pHost);
                    return 0;
                }
                pHost->Done = SocketLookupLspDone; pHost->Free = SocketLookupLspFree;
                return pHost;
            }
            iAddr = map->remapAddress;
        }
        else
        {
            iAddr = SocketInTextGetAddr(pText);
            if (!iAddr)
            {
                NetPrintfCode("dirtynetwin: dns remap %s to %s\n", pText, SocketInAddrGetText(pState->dnsRemap));
                iAddr = pState->dnsRemap;
            }
        }
        // ARTIST 0x82B2CFD8 is the one place `host->addr` and `host->done = 1` are stored: the name-map hit and the remap
        // fallback reach it from here, the plain lookup below from its own test (0x82B2CFF4).
        pHost->addr = iAddr; pHost->done = 1; return pHost;
    }
    iAddr = SocketInTextGetAddr(pText);
    if (iAddr) { pHost->addr = iAddr; pHost->done = 1; return pHost; }
    // HostentT::thread is an int32_t (DWARF dirtynet.h:189) that holds the native event handle (ARTIST 0x82B2CFF8 stores WSACreateEvent's result at +0x54).
    pHost->thread = reinterpret_cast<s32>(WSACreateEvent());
    pHost->sema = 0;
    ds_strnzcpy(pHost->name, pText, sizeof(pHost->name));
    // ARTIST 0x82B2D014 passes the host's own `sema` slot (host + 0x50) as XNetDnsLookup's result pointer.
    iAddr = XNetDnsLookup(pHost->name, reinterpret_cast<HANDLE>(pHost->thread), reinterpret_cast<XNDNS**>(&pHost->sema));
    if (iAddr)
    {
        NetPrintfCode("dirtynetwin: error %d initiating DNS lookup\n", iAddr);
        // The same int32_t slot holds the event handle (ARTIST 0x82B2D040 reloads it from +0x54).
        WSACloseEvent(reinterpret_cast<HANDLE>(pHost->thread));
        pHost->thread = 0; pHost->addr = 0; pHost->done = -1;
    }
    return pHost;
}
// ARTIST82B2B2D8 (168 B, the ladder expanded inside it): DirtySDK's _XlatError, DecFIGS dirtynetps3.c:181 `int32_t
// _XlatError(int32_t iErr)`. It reads the native error after the call and translates it only for a negative result.
s32 _XlatError(s32 iErr)
{
    return SocketTranslateErrorCode(iErr, WSAGetLastError());
}
static void SocketFdAdd(fd_set* set, SOCKET nativeSocket)
{
    for (u32 i = 0; i < set->fd_count; ++i) if (set->fd_array[i] == nativeSocket) return;
    if (set->fd_count < 64) set->fd_array[set->fd_count++] = nativeSocket;
}

extern "C" s32 SocketControl(SocketT* socket, s32 option, s32 data, void* data2, void* data3)
{
    SocketStateX360* state = _Socket_pState;
    switch (option)
    {
    case 0x6c616472: state->reservedF54 = data; return 0; // ladr
    case 0x6d616472: // madr
    {
        sockaddr mapped;
        const sockaddr* result = SocketMapAddress(&mapped, static_cast<const sockaddr*>(data2));
        memcpy(data3, result, 16); return 0;
    }
    case 0x6e646c79: // ndly
        if (!socket || socket->type != 1) return -1;
        // winsock's setsockopt takes its option value as `const char*` (xtl.h); the value is SocketControl's `data` argument by address (ARTIST 0x82B2C648).
        return _XlatError(setsockopt(socket->socket, 6, 1, reinterpret_cast<const char*>(&data), 4));
    case 0x706f6c6c: // poll
    {
        timeval timeout; timeout.tv_sec = data / 1000; timeout.tv_usec = data % 1000;
        fd_set reads, errors; reads.fd_count = errors.fd_count = 0;
        s32 count = 0;
        if (data2)
        {
            SocketT** list = static_cast<SocketT**>(data2);
            while (*list && count < 64)
            {
                SocketFdAdd(&reads, (*list)->socket); SocketFdAdd(&errors, (*list)->socket);
                ++list; ++count;
            }
        }
        else
        {
            NetCritEnter(0);
            for (SocketT* item = state->sockets; item && count < 64; item = item->next, ++count)
            {
                SocketFdAdd(&reads, item->socket); SocketFdAdd(&errors, item->socket);
            }
            NetCritLeave(0);
        }
        return select(count, &reads, 0, &errors, &timeout);
    }
    case 0x70757368: // push
        if (!socket) return -1;
        NetCritEnter(&socket->recvCrit);
        if (static_cast<u32>(data) <= 1264)
        {
            if (socket->recvSize > 0) NetPrintfCode("dirtynetwin: warning, overwriting packet data with SocketControl('recv')\n");
            socket->recvSize = data;
            memcpy(socket->recvData, data2, data);
            memcpy(&socket->recvFrom, data3, 16);
            u32 tick = NetTick();
            u8* stamp = reinterpret_cast<u8*>(&socket->recvFrom) + 8;
            stamp[0] = tick >> 24; stamp[1] = tick >> 16; stamp[2] = tick >> 8; stamp[3] = tick;
            NetCritLeave(&socket->recvCrit);
            if (socket->callback && (socket->callbackFlags & 2)) socket->callback(socket, 0, socket->callbackRef);
            return 0;
        }
        NetPrintfCode("dirtynetwin: request to push %d bytes of data discarded (max=%d)\n", data, 1264);
        NetCritLeave(&socket->recvCrit); return -1;
    case 0x72616472: // radr
        // winsock's setsockopt takes its option value as `const char*` (xtl.h); the value is SocketControl's `data` argument by address (ARTIST 0x82B2C648).
        return _XlatError(setsockopt(socket->socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&data), 4));
    case 0x73646362: state->sendCallback = reinterpret_cast<SocketSendCallbackT*>(data2); state->sendRef = data3; return 0; // sdcb
    case 0x76616464: // vadd
        for (u32 i = 0; i < 32; ++i) if (!state->virtualPorts[i]) { state->virtualPorts[i] = static_cast<u16>(data); return 0; }
        return -1;
    case 0x7664656c: // vdel
        for (u32 i = 0; i < 32; ++i) if (state->virtualPorts[i] == static_cast<u16>(data)) { state->virtualPorts[i] = 0; return 0; }
        return -1;
    case 0x78646e73: state->dnsRemap = data; return 0; // xdns
    case 0x786d6170: // xmap
    {
        u32 bytes = static_cast<u32>(data) * 16;
        if (bytes > 512) { NetPrintfCode("dirtynetwin: clamping addr map to %d entries\n", 32); bytes = 512; }
        memcpy(state->addressMap, data2, bytes); return 0;
    }
    case 0x786e616d: // xnam
    {
        u32 bytes = static_cast<u32>(data) * 104;
        if (bytes > 3328) { NetPrintfCode("dirtynetwin: clamping name map to %d entries\n", 32); bytes = 3328; }
        memcpy(state->nameMap, data2, bytes); return 0;
    }
    }
    return -1;
}

extern "C" s32 SocketInfo(SocketT* socket, s32 info, s32 data, void* output, s32 length)
{
    SocketStateX360* state = _Socket_pState;
    if (output) memset(output, 0, length);
    if (!socket)
    {
        if (info == 0x62696e64) // bind
        {
            s32 result = -1;
            NetCritEnter(0);
            for (SocketT* item = state->sockets; item; item = item->next)
            {
                sockaddr bound;
                SocketInfo(item, info, 0, &bound, sizeof(bound));
                if (SocketReadPort(&bound) == data) { result = 0; *static_cast<SocketT**>(output) = item; }
            }
            NetCritLeave(0);
            return result;
        }
        if (info == 0x6d617870) return 1264; // maxp
        if (info == 0x786d6170 && output && length > 0)
        {
            if (length > 512) length = 512;
            memcpy(output, state->addressMap, length); return 0;
        }
        if (info == 0x786e616d && output && length > 0)
        {
            if (length > 3328) length = 3328;
            memcpy(output, state->nameMap, length); return 0;
        }
        return -1;
    }
    if (info == 0x62696e64)
    {
        sockaddr* bound = static_cast<sockaddr*>(output);
        if (socket->virtualSocket == 1)
        {
            bound->sa_data[0] = 0; bound->sa_data[1] = 0;
            bound->sa_family = AF_INET;
            for (s32 i = 2; i < 14; ++i) bound->sa_data[i] = 0;
            bound->sa_data[0] = static_cast<char>(socket->virtualPort >> 8);
            bound->sa_data[1] = static_cast<char>(socket->virtualPort);
        }
        else getsockname(socket->socket, bound, &length);
        if (socket->type == SOCK_STREAM && SocketReadPort(bound))
        {
            XNADDR local;
            XNetGetTitleXnAddr(&local);
            SocketWriteAddr(bound, local.ina.s_addr);
        }
        return 0;
    }
    if (socket->socket == INVALID_SOCKET) return -7;
    if (info == 0x636f6e6e || info == 0x70656572)
    {
        getpeername(socket->socket, static_cast<sockaddr*>(output), &length);
        return 0;
    }
    if (info == 0x70726f74) return socket->protocol;
    if (info != 0x73746174) return -1;
    if (!socket->opened)
    {
        fd_set writable, errors;
        writable.fd_count = errors.fd_count = 1;
        writable.fd_array[0] = errors.fd_array[0] = socket->socket;
        timeval timeout; timeout.tv_sec = timeout.tv_usec = 0;
        if (select(1, 0, &writable, &errors, &timeout))
        {
            if (errors.fd_count) { NetPrintfCode("dirtynetwin: connection failed\n"); socket->opened = -1; }
            else if (writable.fd_count) { NetPrintfCode("dirtynetwin: connection open\n"); socket->opened = 1; }
        }
    }
    if (socket->opened > 0)
    {
        sockaddr peer; s32 peerLength = 16;
        if (_XlatError(getpeername(socket->socket, &peer, &peerLength)) == -2)
        {
            NetPrintfCode("dirtynetwin: connection closed\n"); socket->opened = -1;
        }
    }
    return socket->opened;
}
