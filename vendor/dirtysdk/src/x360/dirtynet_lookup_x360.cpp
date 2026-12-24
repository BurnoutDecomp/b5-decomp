#include "dirtynet_x360_internal.h"
#include "dirtylsp.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <string.h>

extern "C" {
u32 SocketNtohl(u32 addr);
u32 SocketInTextGetAddr(const char*);
const char* SocketInAddrGetText(u32);
char* SockaddrInGetAddrText(const sockaddr*, char*, s32);
char* ds_strnzcpy(char*, const char*, s32);
}

// The XDK's public sockaddr (sa_family, then sa_data[14] as char): ARTIST reads and writes the port (sa_data[0..1]) and the
// IPv4 address (sa_data[2..5]) as individual network-order bytes (SocketMapAddress 0x82B2B170..0x82B2B2C4).
static s32 SocketReadPort(const sockaddr* value)
{
    return (static_cast<u8>(value->sa_data[0]) << 8) | static_cast<u8>(value->sa_data[1]);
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
    u32 match;
    const char* end = pattern + strlen(pattern) - 1;
    if (*pattern == '*')
    {
        const char* tail;
        for (tail = name + strlen(name) - 1; tail != name && end != pattern && *end == *tail; --end, --tail) {}
        if (*end == '*') { ++tail; ++end; }
        match = strcmp(tail, end) == 0;
    }
    else if (*end == '*')
    {
        const char* source;
        const char* wild;
        for (source = name, wild = pattern; *source && *wild && *source == *wild; ++source, ++wild) {}
        match = *wild == '*';
    }
    else
        match = strcmp(name, pattern) == 0;
    return match;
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
    SocketStateX360* state = _Socket_pState;
    SocketAddrMapX360* map = state->addressMap; // ARTIST 0x82B2B1AC, before the first call
    u32 address = (static_cast<u32>(static_cast<u8>(input->sa_data[2])) << 24) | (static_cast<u32>(static_cast<u8>(input->sa_data[3])) << 16) |
                  (static_cast<u32>(static_cast<u8>(input->sa_data[4])) << 8) | static_cast<u8>(input->sa_data[5]);
    const u32 port = (static_cast<u32>(static_cast<u8>(input->sa_data[0])) << 8) | static_cast<u8>(input->sa_data[1]);
    char text[16];
    SockaddrInGetAddrText(input, text, sizeof(text));
    SocketNameMapX360* named = SocketFindName(state, text);
    if (named)
    {
        if (named->remapAddress) address = named->remapAddress;
        else NetPrintfCode("dirtynetwin: warning -- could not map address %s using name map, as remap address is not yet specified\n", text);
    }
    for (; map->remap; ++map)
    {
        if (map->address == (map->mask & address) && (!map->port || !port || map->port == port))
        {
            const u32 newPort = map->remapPort ? map->remapPort : port;
            NetPrintfCode("dirtynetwin: addr remap %s:%d", SocketInAddrGetText(address), port);
            NetPrintfCode(" to %s:%d\n", SocketInAddrGetText(map->remap), newPort);
            memcpy(output, input, 16);
            input = output;
            SocketWritePort(output, newPort);
            SocketWriteAddr(output, map->remap);
            break;
        }
    }
    return input;
}

static s32 SocketLookupDnsDone(HostentT* host)
{
    // HostentT::sema / thread are DWARF's int32_t words (tested signed, ARTIST 0x82B2CBF8 cmpwi): the XNDNS record and its event.
    XNDNS* dns = reinterpret_cast<XNDNS*>(host->sema);
    if (host->thread && WaitForSingleObject(reinterpret_cast<HANDLE>(host->thread), 0) == WAIT_OBJECT_0)
    {
        if (dns->iStatus == 0)
        {
            host->done = 1;
            if (dns->cina > 0)
            {
                // ARTIST 0x82B2CC30..0x82B2CC54 reads the first address as four bytes, most significant first.
                host->addr = (static_cast<u32>(dns->aina[0].S_un.S_un_b.s_b1) << 24) | (static_cast<u32>(dns->aina[0].S_un.S_un_b.s_b2) << 16) | (static_cast<u32>(dns->aina[0].S_un.S_un_b.s_b3) << 8) | dns->aina[0].S_un.S_un_b.s_b4;
                NetPrintfCode("socketlookupdone: success, addr=%s\n", SocketInAddrGetText(host->addr));
            }
        }
        else if (dns->iStatus != WSAEINPROGRESS)
        {
            NetPrintfCode("socketlookupdone: failure, err=%d\n", dns->iStatus);
            host->done = -1;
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
        u32 index;
        SocketAddrMapX360* pMap;
        for (index = 0, pMap = state->addressMap; index < 32; ++index, ++pMap)
        {
            if (pMap->address == 0)
            {
                for (u32 i = 0; i < 32; ++i)
                {
                    SocketNameMapX360& name = state->nameMap[i];
                    if (strcmp(host->name, name.remapName) == 0)
                    {
                        if (index == 32) break;
                        name.remapAddress = host->addr;
                        pMap->address = host->addr; pMap->mask = ~0u; pMap->remap = resolved;
                        pMap->port = name.port; pMap->remapPort = name.remapPort;
                        ++index; ++pMap;
                    }
                }
                break;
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
// ARTIST 0x82B2C648 (DirtySDK's SocketControl, dirtynetwin.c). The options are tested one by one in ARTIST's order (0x82B2C670..0x82B2CBA0),
// an if-chain over the sorted codes (a switch compiles to a binary search). The 'poll' sets are the XDK's FD_ZERO / FD_SET macros
// (winsockx.h expands FD_SET inline; ARTIST 0x82B2C74C..0x82B2C81C is that expansion). DecFIGS dirtynetps3.c:1973 lists pState,
// iResult and the blocks val2 (:2035) / iPort (:2051, :2065); the winsock arms' timeval, fd_set and sockaddr locals have no DWARF entry.
extern "C" s32 SocketControl(SocketT* pSocket, s32 iOption, s32 iData, void* pData2, void* pData3)
{
    SocketStateX360* pState = _Socket_pState;
    s32 iResult;

    if (iOption == 0x6c616472) // ladr
    {
        pState->reservedF54 = iData;
        return 0;
    }
    if (iOption == 0x6d616472) // madr
    {
        sockaddr MappedAddr;
        memcpy(pData3, SocketMapAddress(&MappedAddr, static_cast<const sockaddr*>(pData2)), 16);
        return 0;
    }
    if (iOption == 0x6e646c79) // ndly
    {
        if (pSocket && pSocket->type == 1)
        {
            // winsock's setsockopt takes its option value as `const char*` (xtl.h); the value is SocketControl's `iData` argument by address (ARTIST 0x82B2C6E8).
            iResult = setsockopt(pSocket->socket, 6, 1, reinterpret_cast<const char*>(&iData), 4);
            return _XlatError(iResult);
        }
        return -1;
    }
    if (iOption == 0x706f6c6c) // poll
    {
        timeval Timeout;
        fd_set ReadSet, ErrorSet;
        s32 iCount;

        FD_ZERO(&ReadSet);
        FD_ZERO(&ErrorSet);
        Timeout.tv_sec = iData / 1000;
        Timeout.tv_usec = iData % 1000;
        if (pData2)
        {
            SocketT** ppSocket = static_cast<SocketT**>(pData2);
            for (iCount = 0; *ppSocket && iCount < 64; ++ppSocket, ++iCount)
            {
                FD_SET((*ppSocket)->socket, &ReadSet);
                FD_SET((*ppSocket)->socket, &ErrorSet);
            }
        }
        else
        {
            SocketT* pSock;
            NetCritEnter(0);
            for (pSock = pState->sockets, iCount = 0; pSock && iCount < 64; pSock = pSock->next, ++iCount)
            {
                FD_SET(pSock->socket, &ReadSet);
                FD_SET(pSock->socket, &ErrorSet);
            }
            NetCritLeave(0);
        }
        return select(iCount, &ReadSet, 0, &ErrorSet, &Timeout);
    }
    if (iOption == 0x70757368) // push
    {
        if (!pSocket) return -1;
        NetCritEnter(&pSocket->recvCrit);
        if (static_cast<u32>(iData) > 1264)
        {
            NetPrintfCode("dirtynetwin: request to push %d bytes of data discarded (max=%d)\n", iData, 1264);
            NetCritLeave(&pSocket->recvCrit);
            return -1;
        }
        if (pSocket->recvSize > 0) NetPrintfCode("dirtynetwin: warning, overwriting packet data with SocketControl('recv')\n");
        pSocket->recvSize = iData;
        memcpy(pSocket->recvData, pData2, iData);
        memcpy(&pSocket->recvFrom, pData3, 16);
        // The receive time lands in the last four bytes of the source address (ARTIST 0x82B2C9E8..0x82B2CA14): low byte first, then
        // the value shifted down a byte at a time, the same store sequence as SocketWriteAddr.
        u32 tick = NetTick();
        pSocket->recvFrom.sa_data[9] = static_cast<char>(tick); tick >>= 8;
        pSocket->recvFrom.sa_data[8] = static_cast<char>(tick); tick >>= 8;
        pSocket->recvFrom.sa_data[7] = static_cast<char>(tick); tick >>= 8;
        pSocket->recvFrom.sa_data[6] = static_cast<char>(tick);
        NetCritLeave(&pSocket->recvCrit);
        if (pSocket->callback && (pSocket->callbackFlags & 2)) pSocket->callback(pSocket, 0, pSocket->callbackRef);
        return 0;
    }
    if (iOption == 0x72616472) // radr
    {
        // winsock's setsockopt takes its option value as `const char*` (xtl.h); the value is SocketControl's `iData` argument by address (ARTIST 0x82B2C6E8).
        iResult = setsockopt(pSocket->socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&iData), 4);
        return _XlatError(iResult);
    }
    if (iOption == 0x73646362) // sdcb
    {
        // DWARF dirtynet.h SocketSendCallbackT; the option's void* argument is stored as the callback (ARTIST 0x82B2CA80 stw r29,0xf94(r30)).
        pState->sendCallback = reinterpret_cast<SocketSendCallbackT*>(pData2);
        pState->sendRef = pData3;
        return 0;
    }
    if (iOption == 0x76616464) // vadd
    {
        // ARTIST 0x82B2CA9C..0x82B2CAC8 scans for the free slot with no bound in the loop and tests the index afterwards.
        s32 iPort;
        for (iPort = 0; pState->virtualPorts[iPort] != 0; ++iPort) {}
        if (iPort >= 32) return -1;
        pState->virtualPorts[iPort] = static_cast<u16>(iData);
        return 0;
    }
    if (iOption == 0x7664656c) // vdel
    {
        s32 iPort;
        for (iPort = 0; iPort < 32; ++iPort) if (pState->virtualPorts[iPort] == static_cast<u16>(iData)) break;
        if (iPort >= 32) return -1;
        pState->virtualPorts[iPort] = 0;
        return 0;
    }
    if (iOption == 0x78646e73) // xdns
    {
        pState->dnsRemap = iData;
        return 0;
    }
    if (iOption == 0x786d6170) // xmap
    {
        iData *= sizeof(pState->addressMap[0]);
        if (iData > sizeof(pState->addressMap)) { NetPrintfCode("dirtynetwin: clamping addr map to %d entries\n", 32); iData = sizeof(pState->addressMap); }
        memcpy(pState->addressMap, pData2, iData);
        return 0;
    }
    if (iOption == 0x786e616d) // xnam
    {
        iData *= sizeof(pState->nameMap[0]);
        if (iData > sizeof(pState->nameMap)) { NetPrintfCode("dirtynetwin: clamping name map to %d entries\n", 32); iData = sizeof(pState->nameMap); }
        memcpy(pState->nameMap, pData2, iData);
        return 0;
    }
    return -1;
}

// ARTIST 0x82B2C2A0 (DirtySDK's SocketInfo, dirtynetwin.c; DecFIGS dirtynetps3.c:1647 is the PS3 platform's own function).
// The X360 arms differ from the PS3 file's, so DWARF's block locals map only where the role is the same (BindAddr / iFound of the
// bind lookup, SockAddr of the closed-connection probe); the winsock arms' fd_set / timeval / XNADDR locals have no DWARF entry.
// The peer and local-address queries pass the iLen parameter's own address as the name length (ARTIST 0x82B2C3B4 / 0x82B2C448 /
// 0x82B2C5A8 use the parameter's home slot at 0x334(r1)), so the function declares no separate length local.
extern "C" s32 SocketInfo(SocketT* pSocket, s32 iInfo, s32 iData, void* pBuf, s32 iLen)
{
    SocketStateX360* pState = _Socket_pState;

    if (pBuf) memset(pBuf, 0, iLen);

    if (!pSocket)
    {
        if (iInfo == 0x62696e64) // bind
        {
            sockaddr BindAddr;
            s32 iFound = -1;
            NetCritEnter(0);
            for (pSocket = pState->sockets; pSocket; pSocket = pSocket->next)
            {
                SocketInfo(pSocket, iInfo, 0, &BindAddr, sizeof(BindAddr));
                if (SocketReadPort(&BindAddr) == iData) { iFound = 0; *static_cast<SocketT**>(pBuf) = pSocket; }
            }
            NetCritLeave(0);
            return iFound;
        }
        if (iInfo == 0x6d617870) return 1264; // maxp
        if (iInfo == 0x786d6170 && pBuf && iLen > 0) // xmap
        {
            if (iLen > sizeof(pState->addressMap)) iLen = sizeof(pState->addressMap);
            memcpy(pBuf, pState->addressMap, iLen); return 0;
        }
        if (iInfo == 0x786e616d && pBuf && iLen > 0) // xnam
        {
            if (iLen > sizeof(pState->nameMap)) iLen = sizeof(pState->nameMap);
            memcpy(pBuf, pState->nameMap, iLen); return 0;
        }
        return -1;
    }
    if (iInfo == 0x62696e64) // bind
    {
        sockaddr* pAddr = static_cast<sockaddr*>(pBuf);
        if (pSocket->virtualSocket == 1)
        {
            // ARTIST 0x82B2C41C..0x82B2C430 stores the payload as one halfword and three words (sth 2(r31), sth 0(r31), stw 4 / 8 / 0xc(r31)),
            // the typed stores of dirtynet.c:402 (SockaddrInParse), as SocketConnect's clear (0x82B2BEB4).
            pAddr->sa_family = AF_INET;
            *reinterpret_cast<u16*>(pAddr->sa_data) = 0; // typed store: ARTIST 0x82B2C41C
            *reinterpret_cast<u32*>(pAddr->sa_data + 2) = 0; // typed store: ARTIST 0x82B2C428
            *reinterpret_cast<u32*>(pAddr->sa_data + 6) = 0; // typed store: ARTIST 0x82B2C42C
            *reinterpret_cast<u32*>(pAddr->sa_data + 10) = 0; // typed store: ARTIST 0x82B2C430
            pAddr->sa_data[0] = static_cast<char>(pSocket->virtualPort >> 8);
            pAddr->sa_data[1] = static_cast<char>(pSocket->virtualPort);
        }
        else getsockname(pSocket->socket, pAddr, &iLen);
        if (pSocket->type == SOCK_STREAM && ((static_cast<u8>(pAddr->sa_data[0]) << 8) | static_cast<u8>(pAddr->sa_data[1])))
        {
            XNADDR XnAddr;
            XNetGetTitleXnAddr(&XnAddr);
            SocketWriteAddr(pAddr, SocketNtohl(XnAddr.ina.s_addr));
        }
        return 0;
    }
    if (pSocket->socket == INVALID_SOCKET) return -7;
    if (iInfo == 0x636f6e6e || iInfo == 0x70656572) // conn, peer
    {
        getpeername(pSocket->socket, static_cast<sockaddr*>(pBuf), &iLen);
        return 0;
    }
    if (iInfo == 0x70726f74) return pSocket->protocol; // prot
    if (iInfo != 0x73746174) return -1; // stat
    if (!pSocket->opened)
    {
        fd_set Writable, Errors;
        timeval Timeout;
        Errors.fd_count = Writable.fd_count = 1;
        Errors.fd_array[0] = Writable.fd_array[0] = pSocket->socket;
        Timeout.tv_sec = Timeout.tv_usec = 0;
        if (select(1, 0, &Writable, &Errors, &Timeout))
        {
            if (Errors.fd_count) { NetPrintfCode("dirtynetwin: connection failed\n"); pSocket->opened = -1; }
            else if (Writable.fd_count) { NetPrintfCode("dirtynetwin: connection open\n"); pSocket->opened = 1; }
        }
    }
    if (pSocket->opened > 0)
    {
        sockaddr SockAddr;
        iLen = sizeof(SockAddr);
        if (_XlatError(getpeername(pSocket->socket, &SockAddr, &iLen)) == -2)
        {
            NetPrintfCode("dirtynetwin: connection closed\n"); pSocket->opened = -1;
        }
    }
    return pSocket->opened;
}
