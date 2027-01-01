// DirtySDK 5.5.3 DirtyNet platform layer, Xbox 360 (the "dirtynetwin:" file of its own log strings). ARTIST 0x82B2AF40..0x82B2D2D4,
// one C file: its functions interleave, the module pointer is a file-scope static (DWARF dirtynetps3.c:155 has no extern), and the
// "" of the unit follows it in .bss. DWARF dirtynetps3.c (the PS3 platform file) gives the public signatures, `_XlatError`,
// `_SocketOpen`, `_SocketClose` and `_SocketIdle`; the other static helpers exist only here and their names are ours.
#include <xtl.h>
#include <stddef.h>
#include <string.h>

#include "types.hpp"
#include "dirtynet.h"
#include "dirtylsp.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtylib_x360_internal.h"
#include "dirtynet_remap_x360.h"

typedef struct sockaddr sockaddr;
typedef struct SocketT SocketT;   // DirtySDK is C
struct SocketT
{
    SocketT* next; SocketT* killedNext;
    s32 family, type, protocol;
    s8 opened; u8 pad15; u8 virtualSocket; u8 pad17;
    SOCKET socket;
    u8 pad1c[32]; u16 virtualPort; u8 pad3e[2];
    u32 callbackFlags; s32 callbackTick; u32 callbackInterval;
    void* callbackRef; s32 (*callback)(SocketT*, s32, void*);
    WSAOVERLAPPED overlapped;
    NetCritT recvCrit;
    s32 recvError; s32 fromLength; DWORD recvFlags;
    u8 recvPending; u8 pad9d;
    sockaddr recvFrom; u8 padAE[2];
    s32 recvSize; u8 recvData[1264];
};
typedef struct DirtyLSPRefT DirtyLSPRefT;   // DirtySDK is C
struct DirtyLSPRefT;
typedef struct SocketStateX360 SocketStateX360;   // DirtySDK is C
// DecFIGS dirtynet.h: the send callback type SocketStateT::pSendCallback (dirtynetps3.c:148) holds.
typedef s32 (SocketSendCallbackT)(SocketT*, s32, const u8*, s32, const sockaddr*, void*);
struct SocketStateX360
{
    SocketT* sockets; SocketT* killed;
    SocketAddrMapX360 addressMap[32]; SocketNameMapX360 nameMap[32]; u16 virtualPorts[32];
    s32 dnsRemap; s32 memGroup; s32 wsaVersion; u32 reservedF54;
    DirtyLSPRefT* lsp; u32 nextAddress;
    HANDLE volatile recvRun; volatile s32 recvActive; HANDLE recvEvent;
    NetCritT recvEventCrit; SocketSendCallbackT* sendCallback; void* sendRef;
};
CGS_STATIC_ASSERT((offsetof(SocketT, overlapped) == 84), "socket overlapped");
CGS_STATIC_ASSERT((offsetof(SocketT, recvCrit) == 104), "socket recv lock");
CGS_STATIC_ASSERT((offsetof(SocketT, recvSize) == 176), "socket recv size");
CGS_STATIC_ASSERT((offsetof(SocketT, recvFrom) == 158), "socket source");
CGS_STATIC_ASSERT((offsetof(SocketT, recvData) == 180), "socket recv data");
CGS_STATIC_ASSERT((sizeof(SocketT) == 1444), "ARTIST socket size");
CGS_STATIC_ASSERT((offsetof(SocketStateX360, memGroup) == 3916), "socket group");
CGS_STATIC_ASSERT((offsetof(SocketStateX360, recvEventCrit) == 3948), "socket event lock");
CGS_STATIC_ASSERT((sizeof(SocketStateX360) == 3996), "ARTIST module size");
// DWARF dirtynetps3.c:155 `SocketStateT * _Socket_pState;` (no extern: internal linkage). The X360 platform file is one translation
// unit in ARTIST (dirtynet_x360_unity.cpp), so the module pointer is a file-static there, as netconn's _NetConn_pRef.
static SocketStateX360* _Socket_pState = NULL;
static const s32 SOCKET_MEM_ID = 'dsoc';


u32 SocketNtohl(u32 addr);
u32 SocketInTextGetAddr(const char*);
const char* SocketInAddrGetText(u32);
char* SockaddrInGetAddrText(const sockaddr*, char*, s32);
char* ds_strnzcpy(char*, const char*, s32);
void NetCritKill(NetCritT*);
void NetIdleAdd(void (*)(void*), void*);
void NetIdleDel(void (*)(void*), void*);
void NetIdleDone(void);
void NetLibCreate(s32);
void NetLibDestroy(void);
DirtyLSPRefT* DirtyLSPCreate(void);
void DirtyLSPDestroy(DirtyLSPRefT*);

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
    else
    {
        // Each arm takes its own copy of the pattern: ARTIST makes it behind the comparison (0x82B2B014)
        if (*end == '*')
        {
            const char* wild = pattern;
            const char* source;
            for (source = name; *source && *wild && *source == *wild; ++source, ++wild) {}
            match = *wild == '*';
        }
        else
        {
            const char* wild = pattern;
            match = strcmp(name, wild) == 0;
        }
    }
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
    u32 address = ((u32)((u8)(input->sa_data[2])) << 24) | ((u32)((u8)(input->sa_data[3])) << 16) |
                  ((u32)((u8)(input->sa_data[4])) << 8) | (u8)(input->sa_data[5]);
    const u32 port = ((u32)((u8)(input->sa_data[0])) << 8) | (u8)(input->sa_data[1]);
    char text[16];
    SocketNameMapX360* named;
    SockaddrInGetAddrText(input, text, sizeof(text));
    named = SocketFindName(state, text);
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
            SockaddrInSetAddr(output, map->remap);
            SockaddrInSetPort(output, newPort);
            break;
        }
    }
    return input;
}

// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B2B2D8 (_XlatError's ladder) and 0x82B2C208..0x82B2C290
// (the same ladder expanded in SocketRecvfrom, over the error its receive worker stored instead of WSAGetLastError()).
static s32 SocketTranslateErrorCode(s32 value, s32 error)
{
    // ARTIST tests the codes one by one in this order (0x82B2B300..0x82B2B358): an if-chain, not a switch (a switch
    // compiles to a binary search over the sorted codes).
    if (value < 0)
    {
        if (error == WSAEWOULDBLOCK || error == WSAECONNRESET || error == ERROR_IO_PENDING) value = 0;
        else if (error == WSAENETUNREACH || error == WSAEHOSTUNREACH) value = -5;
        else if (error == WSAENOTCONN) value = -2;
        else if (error == WSAECONNREFUSED) value = -6;
        else if (error == WSAEINVAL) value = -11;
        else value = -7;
    }
    return value;
}

// ARTIST82B2B2D8 (168 B, the ladder expanded inside it): DirtySDK's _XlatError, DecFIGS dirtynetps3.c:181 `int32_t
// _XlatError(int32_t iErr)`. It reads the native error after the call and translates it only for a negative result.
s32 _XlatError(s32 iErr)
{
    return SocketTranslateErrorCode(iErr, WSAGetLastError());
}

// ARTIST 82B2B380: DirtySDK's _SocketOpen (DecFIGS dirtynetps3.c:331; its X360 form takes no iOpened). With an invalid
// socket it creates one first, then links the record into the module's list. ARTIST expands it into SocketOpen
// (82B2BBF0) and calls it from SocketAccept (82B2BF60).
SocketT* _SocketOpen(SOCKET iSocket, s32 family, s32 type, s32 protocol)
{
    SocketStateX360* state = _Socket_pState;
    u_long enabled = 1;
    SocketT* entry;
    if ((s32)(iSocket) == (s32)(INVALID_SOCKET))
    {
        iSocket = socket(family, type, protocol);
        if ((s32)(iSocket) == (s32)(INVALID_SOCKET))
        {
            NetPrintfCode("dirtynetwin: error %d creating socket\n", WSAGetLastError());
            return 0;
        }
    }
    entry = (SocketT*)(DirtyMemAlloc(sizeof(*entry), SOCKET_MEM_ID, state->memGroup));
    memset(entry, 0, sizeof(*entry));
    entry->socket = iSocket;
    ioctlsocket(iSocket, FIONBIO, &enabled);
    // winsock's setsockopt takes the option value as `const char*` (xtl.h); ARTIST passes the address of the same
    // u_long `enabled` it used for ioctlsocket (0x82B2B41C stores it at 0x50(r1), 0x82B2B448 reuses it).
    if (type == SOCK_DGRAM && protocol != 254)
        setsockopt(iSocket, SOL_SOCKET, SO_BROADCAST, (const char*)(&enabled), 4);
    entry->family = family;
    entry->type = type;
    entry->protocol = protocol;
    // ARTIST 82B2BCC4 through 82B2BCD4 clears the native overlapped record.
    memset(&entry->overlapped, 0, sizeof(entry->overlapped));
    entry->overlapped.hEvent = WSACreateEvent();
    NetCritInit(&entry->recvCrit, "recvthread");
    NetCritEnter(0);
    entry->next = state->sockets;
    state->sockets = entry;
    NetCritLeave(0);
    return entry;
}

// ARTIST 82B2B4C8. The native close selector is the second argument;
// DecFIGS dirtynetps3.c:403 corroborates the socket-list cursor.
static s32 _SocketClose(SocketT* socket, u32 closeSocket)
{
    SocketStateX360* state = _Socket_pState;
    u8 found = 0;
    NetCritT* eventCrit;
    SocketT** link;
    NetCritEnter(0);
    for (link = &state->sockets; *link; link = &(*link)->next)
    {
        if (*link == socket)
        {
            found = 1;
            *link = socket->next;
            break;
        }
    }
    NetCritLeave(0);
    if (!found)
    {
        NetPrintfCode("dirtynetwin: warning, trying to close socket 0x%08x that is not in the socket list\n", socket);
        return -1;
    }
    NetIdleDone();
    NetCritEnter(0);
    WSASetEvent(state->recvEvent);
    eventCrit = &state->recvEventCrit;
    NetCritEnter(eventCrit);
    NetCritKill(&socket->recvCrit);
    WSACloseEvent(socket->overlapped.hEvent);
    socket->overlapped.hEvent = 0;
    NetCritLeave(eventCrit);
    NetCritLeave(0);
    if (closeSocket == 1 && (s32)(socket->socket) != (s32)(INVALID_SOCKET))
    {
        shutdown(socket->socket, 2);
        closesocket(socket->socket);
    }
    socket->opened = 0;
    socket->socket = INVALID_SOCKET;
    NetCritEnter(0);
    socket->killedNext = state->killed;
    state->killed = socket;
    NetCritLeave(0);
    return 0;
}

// ARTIST 82B2B5F0. DecFIGS dirtynetps3.c:464 identifies the idle callback.
static void _SocketIdle(void* context)
{
    SocketStateX360* state = (SocketStateX360*)(context);
    u32 tick = NetTick();
    SocketT* socket;
    NetCritEnter(0);
    for (socket = state->sockets; socket; socket = socket->next)
    {
        if (socket->callbackInterval && socket->callback && socket->callbackTick != -1 &&
            tick - (u32)(socket->callbackTick) > socket->callbackInterval)
        {
            socket->callbackTick = -1;
            socket->callback(socket, 0, socket->callbackRef);
            tick = NetTick();
            socket->callbackTick = tick;
        }
    }
    while ((socket = state->killed) != 0)
    {
        state->killed = socket->killedNext;
        DirtyMemFree(socket, SOCKET_MEM_ID, state->memGroup);
    }
    NetCritLeave(0);
}

// ARTIST82B2B6B0: notify the receiver after an overlapped completion.
static void SocketRecvComplete(SocketT* socket)
{
    if (socket->type != 1)
    {
        // The receive time lands in the last four bytes of the source address, low byte first and the value shifted down a byte at a
        // time (ARTIST 0x82B2B6D0..0x82B2B6F0, the same store sequence as SocketControl's 'push' at 0x82B2C9E8).
        u32 tick = NetTick();
        SockaddrInSetMisc(&socket->recvFrom, tick);
    }
    if (socket->callbackTick != -1 && socket->callback && (socket->callbackFlags & 2))
    {
        socket->callbackTick = -1;
        socket->callback(socket, 0, socket->callbackRef);
        socket->callbackTick = NetTick();
    }
}

// ARTIST82B2B750: retain the native asynchronous receive and error state.
static s32 SocketRecvStart(SocketT* socket)
{
    s32 result = 0;
    WSABUF buffer;
    s32 error;
    if (socket->recvSize || socket->recvPending == 1 || socket->virtualSocket == 1) return 0;
    // WSABUF::buf is a `char*` (winsockx.h) over the receive area at socket+0xb4 (ARTIST 0x82B2B790 addi r9,r31,0xb4, stored at 0x82B2B7B0).
    buffer.buf = (char*)(socket->recvData); buffer.len = 1264;
    socket->recvFlags = 0;
    if (socket->type == SOCK_DGRAM)
    {
        socket->fromLength = 16;
        error = WSARecvFrom(socket->socket, &buffer, 1, (DWORD*)(&socket->recvSize),
                            &socket->recvFlags, &socket->recvFrom, &socket->fromLength, &socket->overlapped, 0);
    }
    else
        error = WSARecv(socket->socket, &buffer, 1, (DWORD*)(&socket->recvSize),
                        &socket->recvFlags, &socket->overlapped, 0);
    if (error)
    {
        socket->recvSize = error;
        if ((socket->recvError = WSAGetLastError()) == WSA_IO_PENDING) socket->recvPending = 1;
        else NetPrintfCode("dirtynetwin: error %d trying to receive from socket %d\n", socket->recvError, socket->socket);
    }
    else if ((result = socket->recvSize) > 0) SocketRecvComplete(socket);
    return result;
}

// ARTIST82B2B860: the event lock serializes wait snapshots with close.
// ARTIST 0x82B2BA68 returns without setting r3 (the epilogue follows the recvActive store): the routine returns nothing, so the thread
// start below casts it to the start-routine type.
static void SocketRecvThread(void* pArg)
{
    HANDLE events[64];
    SocketStateX360* state = _Socket_pState;
    NetPrintfCode("dirtynetwin: receive thread started (thid=%d)\n", GetCurrentThreadId());
    state->recvActive = 1;
    memset(events, 0, sizeof(events));
    while (state->recvRun)
    {
        s32 count;
        SocketT* socket;
        s32 selected;
        NetCritEnter(0);
        count = 1;
        events[0] = state->recvEvent;
        for (socket = state->sockets; socket && count < 64; socket = socket->next)
        {
            if (socket->type != SOCK_DGRAM && socket->type != 3) continue;
            NetCritEnter(&socket->recvCrit);
            if (socket->recvSize <= 0)
            {
                events[count++] = socket->overlapped.hEvent;
                if (socket->recvPending == 1)
                {
                    // The transfer count is the socket's recvSize word (ARTIST 0x82B2B934..0x82B2B944): a DWORD* view of the s32 field.
                    if (WSAGetOverlappedResult(socket->socket, &socket->overlapped,
                        (DWORD*)(&socket->recvSize), FALSE, &socket->recvFlags) == TRUE)
                    {
                        socket->recvPending = 0;
                        SocketRecvComplete(socket);
                    }
                    else
                    {
                        s32 error = WSAGetLastError();
                        if (error != WSA_IO_INCOMPLETE)
                        {
                            if (error != WSAECONNRESET)
                                NetPrintfCode("dirtynetwin: WSAGetOverlappedResult error %d\n", error);
                            socket->recvPending = 0;
                        }
                    }
                }
                SocketRecvStart(socket);
            }
            NetCritLeave(&socket->recvCrit);
        }
        NetCritEnter(&state->recvEventCrit);
        NetCritLeave(0);
        selected = WSAWaitForMultipleEvents(count, events, FALSE, WSA_INFINITE, FALSE);
        NetCritLeave(&state->recvEventCrit);
        if (selected >= 0 && selected < count)
        {
            u32 present;
            SocketT* socket;
            NetCritEnter(0);
            present = 0;
            for (socket = state->sockets; socket; socket = socket->next)
                if (socket->overlapped.hEvent == events[selected]) { present = 1; break; }
            if (selected == 0 || present == 1) WSAResetEvent(events[selected]);
            NetCritLeave(0);
        }
    }
    NetPrintfCode("dirtynetwin: receive thread exit\n");
    state->recvActive = 0;
}

s32 SocketCreate(s32 priority)
{
    SocketStateX360* previous = _Socket_pState;
    s32 group = DirtyMemGroupQuery();
    SocketStateX360* state;
    WSADATA data;
    DWORD threadId;
    if (previous)
    {
        return NetPrintfCode("dirtynetwin: SocketCreate() called while module is already active\n");
    }
    NetPrintfCode("dirtynetwin: DirtySock SDK v%d.%d.%d.%d\n", 5, 5, 3, 0);
    state = (SocketStateX360*)(DirtyMemAlloc(sizeof(*state), SOCKET_MEM_ID, group));
    if (!state)
    {
        return NetPrintfCode("dirtynetpc: unable to allocate module state\n");
    }
    memset(state, 0, sizeof(*state));
    _Socket_pState = state;
    state->memGroup = group;
    NetLibCreate(priority);
    NetIdleAdd(_SocketIdle, state);
    memset(&data, 0, sizeof(data));
    WSAStartup(0x202, &data);
    state->wsaVersion = ((u32)(LOBYTE(data.wVersion)) << 8) | HIBYTE(data.wVersion);
    state->recvEvent = CreateEventA(0, FALSE, FALSE, 0);
    NetCritInit(&state->recvEventCrit, "recv-event-crit");
    state->recvRun = (HANDLE)(1);
    // CreateThread takes the XDK's start-routine type; ARTIST 0x82B2BB90 passes the routine's address as is (see SocketRecvThread).
    if ((state->recvRun = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)(SocketRecvThread), 0, 0, &threadId)) != 0)
    {
        SetThreadPriority(state->recvRun, priority);
        CloseHandle(state->recvRun);
    }
    else NetPrintfCode("dirtynetwin: error %d creating socket receive thread\n", state->recvRun);
    state->lsp = DirtyLSPCreate();
    state->nextAddress = 0x01000000;
    return (s32)(state->lsp);
}

// DecFIGS dirtynetps3.c:301 `extern void SocketDestroy(uint32_t uFlags)`: ARTIST's body returns nothing (no result
// register is set on any path) and tests the flags word unsigned (0x82B2D224 `cmplwi cr6,r29,0`).
void SocketDestroy(u32 flags)
{
    SocketStateX360* state = _Socket_pState;
    if (state == NULL)
    {
        NetPrintfCode("dirtynetpc: SocketDestroy() called while module is not active\n");
        return;
    }
    NetPrintfCode("dirtynetpc: shutting down\n");
    NetIdleDel(_SocketIdle, state);
    NetIdleDone();
    DirtyLSPDestroy(state->lsp);
    state->recvRun = 0;
    WSASetEvent(state->recvEvent);
    while (state->recvActive > 0) Sleep(1);
    while (state->sockets) _SocketClose(state->sockets, 1);
    _SocketIdle(state);
    NetCritKill(&state->recvEventCrit);
    CloseHandle(state->recvEvent);
    DirtyMemFree(state, SOCKET_MEM_ID, state->memGroup);
    _Socket_pState = 0;
    NetLibDestroy();
    if (flags == 0) WSACleanup();
}

SocketT* SocketOpen(s32 family, s32 type, s32 protocol)
{
    return _SocketOpen(INVALID_SOCKET, family, type, protocol);
}

s32 SocketClose(SocketT* socket)
{
    return _SocketClose(socket, 1);
}

// ARTIST82B2BD28: optional local bind override and virtual-port lookup.
s32 SocketBind(SocketT* entry, const sockaddr* address, s32 length)
{
    SocketStateX360* state = _Socket_pState;
    sockaddr overridden;
    s32 result;
    // No DWARF covers the Xenon platform file. ARTIST loads the override address once, inside the test
    // (0x82B2BD70 lwz r31,0xf54(r28)), and keeps it in a register across the memcpy (0x82B2BD88 shifts it).
    if (!SockaddrInGetAddr(address))
    {
        u32 uBindAddr = state->reservedF54;
        if (uBindAddr)
        {
            memcpy(&overridden, address, 16);
            address = &overridden;
            SockaddrInSetAddr(&overridden, uBindAddr);
        }
    }
    if (entry->type == SOCK_DGRAM)
    {
        const u16 port = SockaddrInGetPort(address);
        if (port)
        {
            s32 index = 0;
            while (index < 32 && state->virtualPorts[index] != port) ++index;
            if (index < 32)
            {
                NetPrintfCode("dirtynetwin: making socket bound to port %d virtual\n", port);
                if (entry->socket != INVALID_SOCKET)
                {
                    shutdown(entry->socket, 2); closesocket(entry->socket);
                    entry->socket = INVALID_SOCKET;
                }
                entry->virtualPort = port; entry->virtualSocket = 1;
                return 0;
            }
        }
    }
    result = _XlatError(bind(entry->socket, address, length));
    if (!result && (entry->type == SOCK_DGRAM || entry->type == 3)) WSASetEvent(state->recvEvent);
    return result;
}

// ARTIST82B2BE88: bind to the local address before remapping/connect.
s32 SocketConnect(SocketT* entry, const sockaddr* address, s32 length)
{
    SocketStateX360* state = _Socket_pState;
    sockaddr SockAddr;
    s32 iResult;
    const sockaddr* destination;
    SockaddrInit(&SockAddr, AF_INET);
    entry->opened = 0;
    iResult = SocketBind(entry, &SockAddr, 16);
    if (iResult < 0 && iResult != -11) return iResult;
    destination = SocketMapAddress(&SockAddr, address);
    iResult = _XlatError(connect(entry->socket, destination, length));
    if (!iResult && (entry->type == SOCK_DGRAM || entry->type == 3)) WSASetEvent(state->recvEvent);
    return iResult;
}

s32 SocketListen(SocketT* entry, s32 backlog)
{
    return _XlatError(listen(entry->socket, backlog)); // ARTIST82B2BF38
}

// ARTIST 82B2BF60. DecFIGS dirtynetps3.c:1381 names the locals iIncoming and pOpen (the PS3 platform file; the Xenon
// body is read from the asm): li r30,0 is pOpen, the two early failures return a literal 0 (0x82B2BF88) and the
// family test guards the accept (0x82B2BFA8), whose result is wrapped by _SocketOpen (0x82B2BFC8).
SocketT* SocketAccept(SocketT* entry, sockaddr* address, s32* length)
{
    SocketT* pOpen = 0;
    if (entry->socket == INVALID_SOCKET) return 0;
    if (address && (u32)(*length) < 16) return 0;
    if (entry->family == AF_INET)
    {
        SOCKET iIncoming = accept(entry->socket, address, length);
        if (iIncoming != INVALID_SOCKET) pOpen = _SocketOpen(iIncoming, entry->family, entry->type, entry->protocol);
    }
    return pOpen;
}

// ARTIST82B2BFF0: callback intercepts only when it returns a positive count.
s32 SocketSendto(SocketT* entry, const char* data, s32 length, s32 flags,
                             const sockaddr* destination, s32 destLength)
{
    SocketStateX360* pState;
    s32 iResult;
    (void)flags;
    pState = _Socket_pState;
    iResult = -1;
    if (pState->sendCallback)
    {
        // SocketSendCallbackT takes const uint8_t * (DWARF dirtynet.h) where pBuf is const char * (dirtynetps3.c:1440).
        iResult = (*pState->sendCallback)(entry, entry->type, (const u8*)(data), length, destination, pState->sendRef);
        if (iResult > 0) return iResult;
    }
    if (entry->socket == INVALID_SOCKET) return -11;
    if (entry->type == 3) return 0;
    if (!destination) iResult = send(entry->socket, data, length, 0);
    else
    {
        sockaddr SockAddr;
        iResult = sendto(entry->socket, data, length, 0, SocketMapAddress(&SockAddr, destination), destLength);
    }
    return _XlatError(iResult);
}

// ARTIST82B2C0C0, an export hole: stream uses direct XDK receive while
// datagram/raw consume the receive worker's single packet under its lock.
s32 SocketRecvfrom(SocketT* entry, char* data, s32 length, s32 flags,
                               sockaddr* from, s32* fromLength)
{
    s32 iRecv;
    s32 error;
    SocketStateX360* state;
    (void)flags;
    state = _Socket_pState;
    // ARTIST holds the native error in r31 to the ladder (0x82B2C224..0x82B2C26C): WSAGetLastError() right after the receive
    // (0x82B2C16C) or the error the receive worker stored (0x82B2C200), translated by the ladder _XlatError also holds.
    if (entry->type != SOCK_DGRAM && entry->type != 3)
    {
        if (entry->socket == INVALID_SOCKET) return -11;
        if (from)
        {
            iRecv = recvfrom(entry->socket, data, length, 0, from, fromLength);
            if (iRecv > 0) SockaddrInSetMisc(from, NetTick());
        }
        else iRecv = recv(entry->socket, data, length, 0);
        error = WSAGetLastError();
    }
    else
    {
        NetCritEnter(&entry->recvCrit);
        iRecv = entry->recvSize;
        if (iRecv && length > 0)
        {
            if (from) { memcpy(from, &entry->recvFrom, 16); *fromLength = 16; }
            if (iRecv > 0)
            {
                if (iRecv > length) iRecv = length;
                memcpy(data, entry->recvData, iRecv);
                entry->recvError = 0;
            }
            entry->recvSize = 0;
        }
        if (entry->recvError != WSA_IO_PENDING)
        {
            entry->recvError = 0;
            WSASetEvent(state->recvEvent);
        }
        error = entry->recvError;
        NetCritLeave(&entry->recvCrit);
    }
    return !iRecv ? -1 : SocketTranslateErrorCode(iRecv, error);
}

// ARTIST 0x82B2C2A0 (DirtySDK's SocketInfo, dirtynetwin.c; DecFIGS dirtynetps3.c:1647 is the PS3 platform's own function).
// The X360 arms differ from the PS3 file's, so DWARF's block locals map only where the role is the same (BindAddr / iFound of the
// bind lookup, SockAddr of the closed-connection probe); the winsock arms' fd_set / timeval / XNADDR locals have no DWARF entry.
// The peer and local-address queries pass the iLen parameter's own address as the name length (ARTIST 0x82B2C3B4 / 0x82B2C448 /
// 0x82B2C5A8 use the parameter's home slot at 0x334(r1)), so the function declares no separate length local.
s32 SocketInfo(SocketT* pSocket, s32 iInfo, s32 iData, void* pBuf, s32 iLen)
{
    SocketStateX360* pState = _Socket_pState;

    if (pBuf) memset(pBuf, 0, iLen);

    if (!pSocket)
    {
        if (iInfo == 'bind')
        {
            sockaddr BindAddr;
            s32 iFound = -1;
            NetCritEnter(0);
            for (pSocket = pState->sockets; pSocket; pSocket = pSocket->next)
            {
                SocketInfo(pSocket, iInfo, 0, &BindAddr, sizeof(BindAddr));
                if (SockaddrInGetPort(&BindAddr) == iData) { iFound = 0; *(SocketT**)(pBuf) = pSocket; }
            }
            NetCritLeave(0);
            return iFound;
        }
        if (iInfo == 'maxp') return 1264;
        if (iInfo == 'xmap' && pBuf && iLen > 0)
        {
            if (iLen > sizeof(pState->addressMap)) iLen = sizeof(pState->addressMap);
            memcpy(pBuf, pState->addressMap, iLen); return 0;
        }
        if (iInfo == 'xnam' && pBuf && iLen > 0)
        {
            if (iLen > sizeof(pState->nameMap)) iLen = sizeof(pState->nameMap);
            memcpy(pBuf, pState->nameMap, iLen); return 0;
        }
        return -1;
    }
    if (iInfo == 'bind')
    {
        sockaddr* pAddr = (sockaddr*)(pBuf);
        if (pSocket->virtualSocket == 1)
        {
            SockaddrInit(pAddr, AF_INET);
            SockaddrInSetPort(pAddr, pSocket->virtualPort);
        }
        else getsockname(pSocket->socket, pAddr, &iLen);
        if (pSocket->type == SOCK_STREAM && (SockaddrInGetPort(pAddr) != 0))
        {
            XNADDR XnAddr;
            XNetGetTitleXnAddr(&XnAddr);
            SockaddrInSetAddr(pAddr, SocketNtohl(XnAddr.ina.s_addr));
        }
        return 0;
    }
    if (pSocket->socket == INVALID_SOCKET) return -7;
    if (iInfo == 'conn' || iInfo == 'peer') // conn, peer
    {
        getpeername(pSocket->socket, (sockaddr*)(pBuf), &iLen);
        return 0;
    }
    if (iInfo == 'prot') return pSocket->protocol;
    if (iInfo == 'stat')
    {
        fd_set Writable, Errors;
        struct timeval Timeout;
        sockaddr SockAddr;
        if (!pSocket->opened)
        {
            FD_ZERO(&Writable);
            FD_ZERO(&Errors);
            FD_SET(pSocket->socket, &Writable);
            FD_SET(pSocket->socket, &Errors);
            Timeout.tv_sec = Timeout.tv_usec = 0;
            if (select(1, 0, &Writable, &Errors, &Timeout))
            {
                if (Errors.fd_count) { NetPrintfCode("dirtynetwin: connection failed\n"); pSocket->opened = -1; }
                else if (Writable.fd_count) { NetPrintfCode("dirtynetwin: connection open\n"); pSocket->opened = 1; }
            }
        }
        if (pSocket->opened > 0)
        {
            iLen = sizeof(SockAddr);
            if (_XlatError(getpeername(pSocket->socket, &SockAddr, &iLen)) == -2)
            {
                NetPrintfCode("dirtynetwin: connection closed\n"); pSocket->opened = -1;
            }
        }
        return pSocket->opened;
    }
    return -1;
}

// Install the socket's real callback and idle interval. ARTIST 0x82B2C5F8 is not optimised: the five parameters are stored and
// read again before each use, in an object that is /Os everywhere else.
#pragma optimize("", off)
s32 SocketCallback(SocketT* entry, s32 flags, s32 interval, void* context,
                               s32 (*callback)(SocketT*, s32, void*))
{
    entry->callbackInterval = interval;
    entry->callbackFlags = flags;
    entry->callbackRef = context;
    entry->callback = callback;
    return 0;
}
#pragma optimize("", on)

// ARTIST 0x82B2C648 (DirtySDK's SocketControl, dirtynetwin.c). The options are tested one by one in ARTIST's order (0x82B2C670..0x82B2CBA0),
// an if-chain over the sorted codes (a switch compiles to a binary search). The 'poll' sets are the XDK's FD_ZERO / FD_SET macros
// (winsockx.h expands FD_SET inline; ARTIST 0x82B2C74C..0x82B2C81C is that expansion). DecFIGS dirtynetps3.c:1973 lists pState,
// iResult and the blocks val2 (:2035) / iPort (:2051, :2065); the winsock arms' timeval, fd_set and sockaddr locals have no DWARF entry.
s32 SocketControl(SocketT* pSocket, s32 iOption, s32 iData, void* pData2, void* pData3)
{
    SocketStateX360* pState = _Socket_pState;
    s32 iResult;

    if (iOption == 'ladr')
    {
        pState->reservedF54 = iData;
        return 0;
    }
    if (iOption == 'madr')
    {
        sockaddr MappedAddr;
        memcpy(pData3, SocketMapAddress(&MappedAddr, (const sockaddr*)(pData2)), 16);
        return 0;
    }
    if ((iOption == 'ndly') && (pSocket != NULL) && (pSocket->type == SOCK_STREAM))
    {
        iResult = setsockopt(pSocket->socket, IPPROTO_TCP, TCP_NODELAY, (const char*)&iData, sizeof(iData));
        return _XlatError(iResult);
    }
    if (iOption == 'poll')
    {
        struct timeval Timeout;
        fd_set ReadSet, ErrorSet;
        s32 iCount;

        FD_ZERO(&ReadSet);
        FD_ZERO(&ErrorSet);
        Timeout.tv_sec = iData / 1000;
        Timeout.tv_usec = iData % 1000;
        if (pData2)
        {
            SocketT** ppSocket = (SocketT**)(pData2);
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
    if (iOption == 'push')
    {
        u32 tick;
        if (!pSocket) return -1;
        NetCritEnter(&pSocket->recvCrit);
        if ((u32)(iData) > 1264)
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
        tick = NetTick();
        SockaddrInSetMisc(&pSocket->recvFrom, tick);
        NetCritLeave(&pSocket->recvCrit);
        if (pSocket->callback && (pSocket->callbackFlags & 2)) pSocket->callback(pSocket, 0, pSocket->callbackRef);
        return 0;
    }
    if (iOption == 'radr')
    {
        // winsock's setsockopt takes its option value as `const char*` (xtl.h); the value is SocketControl's `iData` argument by address (ARTIST 0x82B2C6E8).
        iResult = setsockopt(pSocket->socket, SOL_SOCKET, SO_REUSEADDR, (const char*)(&iData), 4);
        return _XlatError(iResult);
    }
    if (iOption == 'sdcb')
    {
        // DWARF dirtynet.h SocketSendCallbackT; the option's void* argument is stored as the callback (ARTIST 0x82B2CA80 stw r29,0xf94(r30)).
        pState->sendCallback = (SocketSendCallbackT*)(pData2);
        pState->sendRef = pData3;
        return 0;
    }
    if (iOption == 'vadd')
    {
        // ARTIST 0x82B2CA9C..0x82B2CAC8 scans for the free slot with no bound in the loop and tests the index afterwards.
        s32 iPort;
        for (iPort = 0; pState->virtualPorts[iPort] != 0; ++iPort) {}
        if (iPort >= 32) return -1;
        pState->virtualPorts[iPort] = (u16)(iData);
        return 0;
    }
    if (iOption == 'vdel')
    {
        s32 iPort;
        for (iPort = 0; iPort < 32; ++iPort) if (pState->virtualPorts[iPort] == (u16)(iData)) break;
        if (iPort >= 32) return -1;
        pState->virtualPorts[iPort] = 0;
        return 0;
    }
    if (iOption == 'xdns')
    {
        pState->dnsRemap = iData;
        return 0;
    }
    if (iOption == 'xmap')
    {
        iData *= sizeof(pState->addressMap[0]);
        if (iData > sizeof(pState->addressMap)) { NetPrintfCode("dirtynetwin: clamping addr map to %d entries\n", 32); iData = sizeof(pState->addressMap); }
        memcpy(pState->addressMap, pData2, iData);
        return 0;
    }
    if (iOption == 'xnam')
    {
        iData *= sizeof(pState->nameMap[0]);
        if (iData > sizeof(pState->nameMap)) { NetPrintfCode("dirtynetwin: clamping name map to %d entries\n", 32); iData = sizeof(pState->nameMap); }
        memcpy(pState->nameMap, pData2, iData);
        return 0;
    }
    return -1;
}

u32 SocketGetLocalAddr(void)
{
    sockaddr destination;
    sockaddr host;
    memset(&destination, 0, sizeof(destination));
    memset(&host, 0, sizeof(host));
    destination.sa_family = AF_INET;
    destination.sa_data[0] = 0; destination.sa_data[1] = 79;
    SockaddrInSetAddr(&destination, 0xC0A80101);
    SocketHost(&host, sizeof(host), &destination, sizeof(destination));
    return SockaddrInGetAddr(&host);
}

static s32 SocketLookupDnsDone(HostentT* host)
{
    // HostentT::sema / thread are DWARF's int32_t words (tested signed, ARTIST 0x82B2CBF8 cmpwi): the XNDNS record and its event.
    XNDNS* dns = (XNDNS*)(host->sema);
    if (host->thread && WaitForSingleObject((HANDLE)(host->thread), 0) == WAIT_OBJECT_0)
    {
        if (dns->iStatus == 0)
        {
            host->done = 1;
            if (dns->cina > 0)
            {
                // ARTIST 0x82B2CC30..0x82B2CC54 reads the first address as four bytes, most significant first.
                host->addr = ((u32)(dns->aina[0].S_un.S_un_b.s_b1) << 24) | ((u32)(dns->aina[0].S_un.S_un_b.s_b2) << 16) | ((u32)(dns->aina[0].S_un.S_un_b.s_b3) << 8) | dns->aina[0].S_un.S_un_b.s_b4;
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
    if (host->sema) XNetDnsRelease((XNDNS*)(host->sema));
    if (host->thread) WSACloseEvent((HANDLE)(host->thread));
    DirtyMemFree(host, SOCKET_MEM_ID, state->memGroup);
}

static s32 SocketLookupLspDone(HostentT* host)
{
    SocketStateX360* state = _Socket_pState;
    s32 result;
    if (host->done == 1) return 1;
    result = DirtyLSPQueryDone(state->lsp, host);
    if (result == 1)
    {
        u32 resolved = host->addr;
        u32 index;
        SocketAddrMapX360* pMap;
        host->addr = state->nextAddress++;
        for (index = 0; index < 32; ++index)
        {
            pMap = &state->addressMap[index];   // ranked below the name records in ARTIST (r10, 0x82B2CD78), which a second stepped pointer is not
            if (pMap->address == 0)
            {
                u32 i;
                for (i = 0; i < 32; ++i)
                {
                    if (strcmp(host->name, state->nameMap[i].remapName) == 0)
                    {
                        if (index == 32) break;
                        state->nameMap[i].remapAddress = host->addr;
                        pMap->address = host->addr; pMap->mask = ~0u; pMap->remap = resolved;
                        pMap->port = state->nameMap[i].port; pMap->remapPort = state->nameMap[i].remapPort;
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

HostentT* SocketLookup(const char* pText, s32 iTimeout)
{
    SocketStateX360* pState = _Socket_pState;
    HostentT* pHost;
    s32 iAddr;
    if (iTimeout < 0) return 0;
    pHost = (HostentT*)(DirtyMemAlloc(sizeof(*pHost), SOCKET_MEM_ID, pState->memGroup));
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
    pHost->thread = (s32)(WSACreateEvent());
    pHost->sema = 0;
    ds_strnzcpy(pHost->name, pText, sizeof(pHost->name));
    // ARTIST 0x82B2D014 passes the host's own `sema` slot (host + 0x50) as XNetDnsLookup's result pointer.
    iAddr = XNetDnsLookup(pHost->name, (HANDLE)(pHost->thread), (XNDNS**)(&pHost->sema));
    if (iAddr)
    {
        NetPrintfCode("dirtynetwin: error %d initiating DNS lookup\n", iAddr);
        // The same int32_t slot holds the event handle (ARTIST 0x82B2D040 reloads it from +0x54).
        WSACloseEvent((HANDLE)(pHost->thread));
        pHost->thread = 0; pHost->addr = 0; pHost->done = -1;
    }
    return pHost;
}

s32 SocketHost(sockaddr* host, s32 hostLength, const sockaddr* dest, s32 destLength)
{
    if (hostLength != destLength)
    {
        NetPrintfCode("sockethost: len mismatch\n");
        return -1;
    }
    if (dest->sa_family == AF_INET)
    {
        XNADDR address;
        memcpy(host, dest, hostLength);
        SockaddrInSetAddr(host, 0);
        if ((XNetGetTitleXnAddr(&address) & 0x60) != 0)
        {
            const u32 ip = ((u32)(address.ina.S_un.S_un_b.s_b1) << 24) | ((u32)(address.ina.S_un.S_un_b.s_b2) << 16) |
                           ((u32)(address.ina.S_un.S_un_b.s_b3) << 8) | address.ina.S_un.S_un_b.s_b4;
            SockaddrInSetAddr(host, ip);
            return 0;
        }
        return -2;
    }
    memset(host, 0, hostLength);
    return -3;
}
