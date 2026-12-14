// DirtySDK native X360 socket I/O: ARTIST82B2BD28..82B2C29C.
#include "dirtynet_x360_internal.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <string.h>

// The XDK's public sockaddr (sa_family, then sa_data[14] as char): the port sits in sa_data[0..1], the IPv4 address in
// sa_data[2..5] and DirtySDK's time stamp in sa_data[6..9], all network order; ARTIST reads and writes them byte by byte
// (SocketBind 0x82B2BD38..0x82B2BDA4, SocketRecvfrom 0x82B2C144..0x82B2C15C).
static u32 SocketAddressBytes(const sockaddr* address)
{
    return (static_cast<u32>(static_cast<u8>(address->sa_data[2])) << 24) | (static_cast<u32>(static_cast<u8>(address->sa_data[3])) << 16) |
           (static_cast<u32>(static_cast<u8>(address->sa_data[4])) << 8) | static_cast<u8>(address->sa_data[5]);
}
static u16 SocketPortBytes(const sockaddr* address)
{
    return static_cast<u16>((static_cast<u16>(static_cast<u8>(address->sa_data[0])) << 8) | static_cast<u8>(address->sa_data[1]));
}
static void SocketStoreAddress(sockaddr* address, u32 value)
{
    address->sa_data[5] = static_cast<char>(value); value >>= 8;
    address->sa_data[4] = static_cast<char>(value); value >>= 8;
    address->sa_data[3] = static_cast<char>(value); value >>= 8;
    address->sa_data[2] = static_cast<char>(value);
}
static void SocketStoreTimestamp(sockaddr* address, u32 value)
{
    address->sa_data[9] = static_cast<char>(value); value >>= 8;
    address->sa_data[8] = static_cast<char>(value); value >>= 8;
    address->sa_data[7] = static_cast<char>(value); value >>= 8;
    address->sa_data[6] = static_cast<char>(value);
}
// ARTIST82B2BD28: optional local bind override and virtual-port lookup.
extern "C" s32 SocketBind(SocketT* entry, const sockaddr* address, s32 length)
{
    SocketStateX360* state = _Socket_pState;
    sockaddr overridden;
    // No DWARF covers the Xenon platform file. ARTIST loads the override address once, inside the test
    // (0x82B2BD70 lwz r31,0xf54(r28)), and keeps it in a register across the memcpy (0x82B2BD88 shifts it).
    if (!SocketAddressBytes(address))
    {
        u32 uBindAddr = state->reservedF54;
        if (uBindAddr)
        {
            memcpy(&overridden, address, 16);
            address = &overridden;
            SocketStoreAddress(&overridden, uBindAddr);
        }
    }
    if (entry->type == SOCK_DGRAM)
    {
        const u16 port = SocketPortBytes(address);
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
    s32 result = _XlatError(bind(entry->socket, address, length));
    if (!result && (entry->type == SOCK_DGRAM || entry->type == 3)) WSASetEvent(state->recvEvent);
    return result;
}

// ARTIST82B2BE88: bind to the local address before remapping/connect.
extern "C" s32 SocketConnect(SocketT* entry, const sockaddr* address, s32 length)
{
    SocketStateX360* state = _Socket_pState;
    sockaddr SockAddr;
    // ARTIST 0x82B2BEB4..0x82B2BECC stores the family (halfword) and the 14 payload bytes as one halfword and three
    // words, the typed stores dirtynet.c:402 (SockaddrInParse) makes too.
    SockAddr.sa_family = AF_INET;
    *reinterpret_cast<u16*>(SockAddr.sa_data) = 0; // typed store: ARTIST 0x82B2BEB4 sth r11,0x52(r1), as dirtynet.c:402
    *reinterpret_cast<u32*>(&SockAddr.sa_data[2]) = 0; // typed store: ARTIST 0x82B2BEC0 stw r11,0x54(r1)
    *reinterpret_cast<u32*>(&SockAddr.sa_data[6]) = 0; // typed store: ARTIST 0x82B2BEC4 stw r11,0x58(r1)
    *reinterpret_cast<u32*>(&SockAddr.sa_data[10]) = 0; // typed store: ARTIST 0x82B2BECC stw r11,0x5c(r1)
    entry->opened = 0;
    s32 iResult = SocketBind(entry, &SockAddr, 16);
    if (iResult < 0 && iResult != -11) return iResult;
    const sockaddr* destination = SocketMapAddress(&SockAddr, address);
    iResult = _XlatError(connect(entry->socket, destination, length));
    if (!iResult && (entry->type == SOCK_DGRAM || entry->type == 3)) WSASetEvent(state->recvEvent);
    return iResult;
}

extern "C" s32 SocketListen(SocketT* entry, s32 backlog)
{
    return _XlatError(listen(entry->socket, backlog)); // ARTIST82B2BF38
}

// ARTIST 82B2BF60. DecFIGS dirtynetps3.c:1381 names the locals iIncoming and pOpen (the PS3 platform file; the Xenon
// body is read from the asm): li r30,0 is pOpen, the two early failures return a literal 0 (0x82B2BF88) and the
// family test guards the accept (0x82B2BFA8), whose result is wrapped by _SocketOpen (0x82B2BFC8).
extern "C" SocketT* SocketAccept(SocketT* entry, sockaddr* address, s32* length)
{
    SocketT* pOpen = 0;
    if (entry->socket == INVALID_SOCKET) return 0;
    if (address && static_cast<u32>(*length) < 16) return 0;
    if (entry->family == AF_INET)
    {
        SOCKET iIncoming = accept(entry->socket, address, length);
        if (iIncoming != INVALID_SOCKET) pOpen = _SocketOpen(iIncoming, entry->family, entry->type, entry->protocol);
    }
    return pOpen;
}

// ARTIST82B2BFF0: callback intercepts only when it returns a positive count.
extern "C" s32 SocketSendto(SocketT* entry, const char* data, s32 length, s32 flags,
                             const sockaddr* destination, s32 destLength)
{
    (void)flags;
    SocketStateX360* pState = _Socket_pState;
    s32 iResult = -1;
    if (pState->sendCallback)
    {
        // SocketSendCallbackT takes const uint8_t * (DWARF dirtynet.h) where pBuf is const char * (dirtynetps3.c:1440).
        iResult = (*pState->sendCallback)(entry, entry->type, reinterpret_cast<const u8*>(data), length, destination, pState->sendRef);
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
extern "C" s32 SocketRecvfrom(SocketT* entry, char* data, s32 length, s32 flags,
                               sockaddr* from, s32* fromLength)
{
    (void)flags;
    SocketStateX360* state = _Socket_pState;
    // ARTIST holds the native error in r31 to the ladder (0x82B2C224..0x82B2C26C): WSAGetLastError() right after the receive
    // (0x82B2C16C) or the error the receive worker stored (0x82B2C200), translated by the ladder _XlatError also holds.
    s32 iRecv, error;
    if (entry->type != SOCK_DGRAM && entry->type != 3)
    {
        if (entry->socket == INVALID_SOCKET) return -11;
        if (from)
        {
            iRecv = recvfrom(entry->socket, data, length, 0, from, fromLength);
            if (iRecv > 0) SocketStoreTimestamp(from, NetTick());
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
// ARTIST82B2C5F8: install the socket's real callback and idle interval.
extern "C" s32 SocketCallback(SocketT* entry, s32 flags, s32 interval, void* context,
                               s32 (*callback)(SocketT*, s32, void*))
{
    entry->callbackInterval = interval;
    entry->callbackFlags = flags;
    entry->callbackRef = context;
    entry->callback = callback;
    return 0;
}
