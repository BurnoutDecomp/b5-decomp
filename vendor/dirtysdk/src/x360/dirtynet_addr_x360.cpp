// DirtySDK 5.5.3 X360 platform address operations (SocketHost 0x82B2D068, SocketGetLocalAddr 0x82B2D238). The
// platform-independent half (SockaddrCompare .. SockaddrInParse) is src/dirtynet.c (DWARF dirtynet.c).
#include "types.hpp"
#include "dirtylib.h"
#include <xtl.h>
#include <string.h>

// The XDK's public sockaddr (sa_family, then sa_data[14] as char) is only two-byte aligned. ARTIST reads and writes
// the port (sa_data[0..1]) and the IPv4 address (sa_data[2..5]) as individual network-order bytes
// (SocketHost 0x82B2D0C0..0x82B2D124, SocketGetLocalAddr 0x82B2D274..0x82B2D29C).
static u32 SocketReadAddress(const sockaddr* value)
{
    return (u32(static_cast<u8>(value->sa_data[2])) << 24) | (u32(static_cast<u8>(value->sa_data[3])) << 16) |
           (u32(static_cast<u8>(value->sa_data[4])) << 8) | static_cast<u8>(value->sa_data[5]);
}
static void SocketWriteAddress(sockaddr* value, u32 address)
{
    value->sa_data[5] = static_cast<char>(address); address >>= 8;
    value->sa_data[4] = static_cast<char>(address); address >>= 8;
    value->sa_data[3] = static_cast<char>(address); address >>= 8;
    value->sa_data[2] = static_cast<char>(address);
}

extern "C" s32 SocketHost(sockaddr* host, s32 hostLength, const sockaddr* dest, s32 destLength)
{
    if (hostLength != destLength)
    {
        NetPrintfCode("sockethost: len mismatch\n");
        return -1;
    }
    if (dest->sa_family == AF_INET)
    {
        memcpy(host, dest, hostLength);
        SocketWriteAddress(host, 0);
        XNADDR address;
        if ((XNetGetTitleXnAddr(&address) & 0x60) != 0)
        {
            const u32 ip = (u32(address.ina.S_un.S_un_b.s_b1) << 24) | (u32(address.ina.S_un.S_un_b.s_b2) << 16) |
                           (u32(address.ina.S_un.S_un_b.s_b3) << 8) | address.ina.S_un.S_un_b.s_b4;
            SocketWriteAddress(host, ip);
            return 0;
        }
        return -2;
    }
    memset(host, 0, hostLength);
    return -3;
}

extern "C" u32 SocketGetLocalAddr()
{
    sockaddr destination;
    sockaddr host;
    memset(&destination, 0, sizeof(destination));
    memset(&host, 0, sizeof(host));
    destination.sa_family = AF_INET;
    destination.sa_data[0] = 0; destination.sa_data[1] = 79;
    SocketWriteAddress(&destination, 0xC0A80101);
    SocketHost(&host, sizeof(host), &destination, sizeof(destination));
    return SocketReadAddress(&host);
}