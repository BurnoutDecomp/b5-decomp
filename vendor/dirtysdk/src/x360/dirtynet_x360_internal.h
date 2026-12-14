#pragma once
#include "types.hpp"
#include <xtl.h>
#include "dirtylib_x360_internal.h"
#include <stddef.h>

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
#include "dirtynet_remap_x360.h"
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
static SocketStateX360* _Socket_pState;
static const s32 SOCKET_MEM_ID = 0x64736f63;
// Shared ARTIST 82B2B150 / 82B2B2D8 native socket helpers.
const sockaddr* SocketMapAddress(sockaddr* output, const sockaddr* input);
s32 _XlatError(s32 iErr);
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
// ARTIST 82B2B380 (DirtySDK's _SocketOpen): wrap or create a native socket and link it.
extern "C" SocketT* _SocketOpen(SOCKET iSocket, s32 family, s32 type, s32 protocol);
