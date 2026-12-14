// Native DirtySDK 5.5.3 X360 socket lifecycle and receive worker.

#include "dirtynet_x360_internal.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <string.h>

extern "C" {
void NetCritKill(NetCritT*);
void NetIdleAdd(void (*)(void*), void*);
void NetIdleDel(void (*)(void*), void*);
void NetIdleDone(void);
void NetLibCreate(s32);
void NetLibDestroy(void);
DirtyLSPRefT* DirtyLSPCreate(void);
void DirtyLSPDestroy(DirtyLSPRefT*);
}

// ARTIST 82B2B5F0. DecFIGS dirtynetps3.c:464 identifies the idle callback.
static void _SocketIdle(void* context)
{
    SocketStateX360* state = static_cast<SocketStateX360*>(context);
    u32 tick = NetTick();
    NetCritEnter(0);
    for (SocketT* socket = state->sockets; socket; socket = socket->next)
    {
        if (socket->callbackInterval && socket->callback && socket->callbackTick != -1 &&
            tick - static_cast<u32>(socket->callbackTick) > socket->callbackInterval)
        {
            socket->callbackTick = -1;
            socket->callback(socket, 0, socket->callbackRef);
            tick = NetTick();
            socket->callbackTick = tick;
        }
    }
    SocketT* socket;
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
        socket->recvFrom.sa_data[9] = static_cast<char>(tick); tick >>= 8;
        socket->recvFrom.sa_data[8] = static_cast<char>(tick); tick >>= 8;
        socket->recvFrom.sa_data[7] = static_cast<char>(tick); tick >>= 8;
        socket->recvFrom.sa_data[6] = static_cast<char>(tick);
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
    if (socket->recvSize || socket->recvPending == 1 || socket->virtualSocket == 1) return 0;
    WSABUF buffer;
    // WSABUF::buf is a `char*` (winsockx.h) over the receive area at socket+0xb4 (ARTIST 0x82B2B790 addi r9,r31,0xb4, stored at 0x82B2B7B0).
    buffer.buf = reinterpret_cast<char*>(socket->recvData); buffer.len = 1264;
    socket->recvFlags = 0;
    s32 error;
    if (socket->type == SOCK_DGRAM)
    {
        socket->fromLength = 16;
        error = WSARecvFrom(socket->socket, &buffer, 1, reinterpret_cast<DWORD*>(&socket->recvSize),
                            &socket->recvFlags, &socket->recvFrom, &socket->fromLength, &socket->overlapped, 0);
    }
    else
        error = WSARecv(socket->socket, &buffer, 1, reinterpret_cast<DWORD*>(&socket->recvSize),
                        &socket->recvFlags, &socket->overlapped, 0);
    if (error)
    {
        socket->recvSize = error;
        socket->recvError = WSAGetLastError();
        if (socket->recvError == WSA_IO_PENDING) socket->recvPending = 1;
        else NetPrintfCode("dirtynetwin: error %d trying to receive from socket %d\n", socket->recvError, socket->socket);
        return 0;
    }
    const s32 received = socket->recvSize;
    if (received > 0) SocketRecvComplete(socket);
    return received;
}

// ARTIST82B2B860: the event lock serializes wait snapshots with close.
// ARTIST 0x82B2BA68 returns without setting r3 (the epilogue follows the recvActive store): the routine returns nothing, so the thread
// start below casts it to the start-routine type.
static void SocketRecvThread(void*)
{
    SocketStateX360* state = _Socket_pState;
    NetPrintfCode("dirtynetwin: receive thread started (thid=%d)\n", GetCurrentThreadId());
    state->recvActive = 1;
    HANDLE events[64] = {};
    while (state->recvRun)
    {
        NetCritEnter(0);
        s32 count = 1;
        events[0] = state->recvEvent;
        for (SocketT* socket = state->sockets; socket && count < 64; socket = socket->next)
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
                        reinterpret_cast<DWORD*>(&socket->recvSize), FALSE, &socket->recvFlags) == TRUE)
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
        s32 selected = WSAWaitForMultipleEvents(count, events, FALSE, WSA_INFINITE, FALSE);
        NetCritLeave(&state->recvEventCrit);
        if (selected >= 0 && selected < count)
        {
            NetCritEnter(0);
            u32 present = 0;
            for (SocketT* socket = state->sockets; socket; socket = socket->next)
                if (socket->overlapped.hEvent == events[selected]) { present = 1; break; }
            if (selected == 0 || present == 1) WSAResetEvent(events[selected]);
            NetCritLeave(0);
        }
    }
    NetPrintfCode("dirtynetwin: receive thread exit\n");
    state->recvActive = 0;
}

// ARTIST 82B2B4C8. The native close selector is the second argument;
// DecFIGS dirtynetps3.c:403 corroborates the socket-list cursor.
static s32 _SocketClose(SocketT* socket, u32 closeSocket)
{
    SocketStateX360* state = _Socket_pState;
    bool found = false;
    NetCritEnter(0);
    for (SocketT** link = &state->sockets; *link; link = &(*link)->next)
    {
        if (*link == socket)
        {
            found = true;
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
    NetCritT* eventCrit = &state->recvEventCrit;
    NetCritEnter(eventCrit);
    NetCritKill(&socket->recvCrit);
    WSACloseEvent(socket->overlapped.hEvent);
    socket->overlapped.hEvent = 0;
    NetCritLeave(eventCrit);
    NetCritLeave(0);
    if (closeSocket == 1 && static_cast<s32>(socket->socket) != static_cast<s32>(INVALID_SOCKET))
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

// ARTIST 82B2B380: DirtySDK's _SocketOpen (DecFIGS dirtynetps3.c:331; its X360 form takes no iOpened). With an invalid
// socket it creates one first, then links the record into the module's list. ARTIST expands it into SocketOpen
// (82B2BBF0) and calls it from SocketAccept (82B2BF60).
extern "C" SocketT* _SocketOpen(SOCKET iSocket, s32 family, s32 type, s32 protocol)
{
    SocketStateX360* state = _Socket_pState;
    u_long enabled = 1;
    if (static_cast<s32>(iSocket) == static_cast<s32>(INVALID_SOCKET))
    {
        iSocket = socket(family, type, protocol);
        if (static_cast<s32>(iSocket) == static_cast<s32>(INVALID_SOCKET))
        {
            NetPrintfCode("dirtynetwin: error %d creating socket\n", WSAGetLastError());
            return 0;
        }
    }
    SocketT* entry = static_cast<SocketT*>(DirtyMemAlloc(sizeof(*entry), SOCKET_MEM_ID, state->memGroup));
    memset(entry, 0, sizeof(*entry));
    entry->socket = iSocket;
    ioctlsocket(iSocket, FIONBIO, &enabled);
    // winsock's setsockopt takes the option value as `const char*` (xtl.h); ARTIST passes the address of the same
    // u_long `enabled` it used for ioctlsocket (0x82B2B41C stores it at 0x50(r1), 0x82B2B448 reuses it).
    if (type == SOCK_DGRAM && protocol != 254)
        setsockopt(iSocket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&enabled), 4);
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

extern "C" SocketT* SocketOpen(s32 family, s32 type, s32 protocol)
{
    return _SocketOpen(INVALID_SOCKET, family, type, protocol);
}

extern "C" s32 SocketClose(SocketT* socket)
{
    return _SocketClose(socket, 1);
}

extern "C" s32 SocketCreate(s32 priority)
{
    SocketStateX360* previous = _Socket_pState;
    s32 group = DirtyMemGroupQuery();
    if (previous)
    {
        return NetPrintfCode("dirtynetwin: SocketCreate() called while module is already active\n");
    }
    NetPrintfCode("dirtynetwin: DirtySock SDK v%d.%d.%d.%d\n", 5, 5, 3, 0);
    SocketStateX360* state = static_cast<SocketStateX360*>(DirtyMemAlloc(sizeof(*state), SOCKET_MEM_ID, group));
    if (!state)
    {
        return NetPrintfCode("dirtynetpc: unable to allocate module state\n");
    }
    memset(state, 0, sizeof(*state));
    _Socket_pState = state;
    state->memGroup = group;
    NetLibCreate(priority);
    NetIdleAdd(_SocketIdle, state);
    WSADATA data;
    memset(&data, 0, sizeof(data));
    WSAStartup(0x202, &data);
    state->wsaVersion = (data.wVersion >> 8) | ((data.wVersion & 255) << 8);
    state->recvEvent = CreateEventA(0, FALSE, FALSE, 0);
    NetCritInit(&state->recvEventCrit, "recv-event-crit");
    state->recvRun = reinterpret_cast<HANDLE>(1);
    DWORD threadId;
    // CreateThread takes the XDK's start-routine type; ARTIST 0x82B2BB90 passes the routine's address as is (see SocketRecvThread).
    if ((state->recvRun = CreateThread(0, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(SocketRecvThread), 0, 0, &threadId)) != 0)
    {
        SetThreadPriority(state->recvRun, priority);
        CloseHandle(state->recvRun);
    }
    else NetPrintfCode("dirtynetwin: error %d creating socket receive thread\n", state->recvRun);
    state->lsp = DirtyLSPCreate();
    state->nextAddress = 0x01000000;
    return reinterpret_cast<s32>(state->lsp);
}

// DecFIGS dirtynetps3.c:301 `extern void SocketDestroy(uint32_t uFlags)`: ARTIST's body returns nothing (no result
// register is set on any path) and tests the flags word unsigned (0x82B2D224 `cmplwi cr6,r29,0`).
extern "C" void SocketDestroy(u32 flags)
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