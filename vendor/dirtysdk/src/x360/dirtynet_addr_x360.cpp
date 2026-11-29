// DirtySDK 5.5.3 X360 native address operations. ARTIST 82B2D068,
// 82B2D238, 82B2D3C8 and 82B2D528.
#include "types.hpp"
#include "dirtylib.h"
#include <xtl.h>
#include <string.h>

// ARTIST82B2D340: octets accumulate as bytes and the fourth component
// accepts any terminator; malformed first three separators clear the address.
// Public XDK sockaddr is only two-byte aligned. ARTIST addresses are
// assembled and stored as individual network-order bytes.
static u32 SocketReadAddress(const void* value)
{
    const volatile u8* p = static_cast<const volatile u8*>(value);
    return (u32(p[4]) << 24) | (u32(p[5]) << 16) | (u32(p[6]) << 8) | p[7];
}
static void SocketWriteAddress(void* value, u32 address)
{
    volatile u8* p = static_cast<volatile u8*>(value);
    p[7] = static_cast<u8>(address);
    p[6] = static_cast<u8>(address >> 8);
    p[5] = static_cast<u8>(address >> 16);
    p[4] = static_cast<u8>(address >> 24);
}

extern "C" s32 SockaddrInSetAddrText(sockaddr* address, const char* text)
{
    u8* octets = reinterpret_cast<u8*>(address) + 4;
    for (s32 i = 0; i < 4; ++i)
    {
        octets[i] = 0;
        while (static_cast<signed char>(*text) >= '0' && static_cast<signed char>(*text) <= '9')
        {
            octets[i] = static_cast<u8>(octets[i] * 10 + (*text & 15));
            ++text;
        }
        if (i < 3 && *text != '.')
        {
            octets[0] = octets[1] = octets[2] = octets[3] = 0;
            return -1;
        }
        ++text;
    }
    return 0;
}

// ARTIST82B2D580. A failed parse returns zero.
extern "C" u32 SocketInTextGetAddr(const char* text)
{
    sockaddr_in address;
    if (SockaddrInSetAddrText(reinterpret_cast<sockaddr*>(&address), text) != 0)
        return 0;
    return SocketReadAddress(&address);
}

// ARTIST 82B2D3C8 uses signed division for decimal digits.
// DecFIGS dirtynet.c:149 confirms the signed octet temporary.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
extern "C" char* SockaddrInGetAddrText(const sockaddr* address, char* text, s32 length)
{
    char* out = text;
    if (length <= 0)
        return 0;
    if (length < 16)
    {
        *text = 0;
        return 0;
    }

    for (s32 i = 2; i < 6; ++i)
    {
        s32 value = static_cast<u8>(address->sa_data[i]);
        if (value > 99)
        {
            *out++ = static_cast<char>('0' + value / 100);
            value %= 100;
            *out++ = static_cast<char>('0' + value / 10);
            value %= 10;
        }
        if (value > 9)
        {
            *out++ = static_cast<char>('0' + value / 10);
            value %= 10;
        }
        *out++ = static_cast<char>('0' + value);
        if (i < 5)
            *out++ = '.';
    }
    *out = 0;
    return text;
}
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", off)
#endif

extern "C" const char* SocketInAddrGetText(u32 address)
{
    static char text[20]; // ARTIST 8324EBC4
    sockaddr sock;
    // DecFIGS dirtynet.c:336 uses a 32-bit unsigned cursor for the four octets.
    u32 value = address;
    u8* octets = reinterpret_cast<u8*>(sock.sa_data);
    octets[5] = static_cast<u8>(value);
    value >>= 8;
    octets[4] = static_cast<u8>(value);
    value >>= 8;
    octets[3] = static_cast<u8>(value);
    value >>= 8;
    octets[2] = static_cast<u8>(value);
    SockaddrInGetAddrText(&sock, text, sizeof(text));
    return text;
}

extern "C" s32 SocketHost(sockaddr* host, s32 hostLength, const sockaddr* dest, s32 destLength)
{
    if (hostLength != destLength)
    {
        NetPrintfCode("sockethost: len mismatch\n");
        return -1;
    }
    if (dest->sa_family != AF_INET)
    {
        memset(host, 0, hostLength);
        return -3;
    }
    memcpy(host, dest, hostLength);
    SocketWriteAddress(host, 0);
    XNADDR address;
    if ((XNetGetTitleXnAddr(&address) & 0x60) == 0) return -2;
    const volatile u8* source = reinterpret_cast<const volatile u8*>(&address.ina);
    const u32 ip = (u32(source[0]) << 24) | (u32(source[1]) << 16) | (u32(source[2]) << 8) | source[3];
    SocketWriteAddress(host, ip);
    return 0;
}

extern "C" u32 SocketGetLocalAddr()
{
    sockaddr_in destination;
    sockaddr_in host;
    memset(&destination, 0, sizeof(destination));
    memset(&host, 0, sizeof(host));
    destination.sin_family = AF_INET;
    volatile u8* bytes = reinterpret_cast<volatile u8*>(&destination);
    bytes[2] = 0; bytes[3] = 79;
    SocketWriteAddress(&destination, 0xC0A80101);
    SocketHost(reinterpret_cast<sockaddr*>(&host), sizeof(host),
               reinterpret_cast<const sockaddr*>(&destination), sizeof(destination));
    return SocketReadAddress(&host);
}
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
// ARTIST 82B2D2D8. Match the platform address payload after its family.
extern "C" s32 SockaddrCompare(const sockaddr* a, const sockaddr* b)
{
    s32 length = sizeof(a->sa_data);
    if (a->sa_family != b->sa_family)
        return static_cast<s32>(a->sa_family) - static_cast<s32>(b->sa_family);
    if (a->sa_family == AF_INET)
        length = 6;
    return memcmp(a->sa_data, b->sa_data, length);
}
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", off)
#endif
// ARTIST82B2D5D8: native compact address:local-port:peer-port parser.
extern "C" s32 SockaddrInParse2(u32* address, s32* localPort, s32* peerPort, const char* text)
{
    const u8* p = reinterpret_cast<const u8*>(text);
    while (*p > 0 && *p <= 32) ++p;
    u32 addr = 0;
    while ((*p >= '0' && *p <= '9') || *p == '.')
    {
        if (*p == '.') addr <<= 8;
        else addr += 9 * (addr & 0xffu) + (*p & 15);
        ++p;
    }
    *address = addr;
    s32 result = addr ? 1 : 0;
    while (*p && *p != ':') ++p;
    u32 local = 0;
    if (*p == ':')
    {
        ++p;
        while (*p >= '0' && *p <= '9') { local = local * 10 + (*p & 15); ++p; }
        result |= 2;
    }
    *localPort = static_cast<s32>(local);
    if (peerPort)
    {
        u32 peer = 0;
        if (*p == ':')
        {
            ++p;
            while (*p >= '0' && *p <= '9') { peer = peer * 10 + (*p & 15); ++p; }
            result |= 4;
        }
        *peerPort = static_cast<s32>(peer);
    }
    return result;
}

// ARTIST 0x82B2D718; DecFIGS dirtynet.c:397.
extern "C" s32 SockaddrInParse(sockaddr* address, const char* text)
{
    memset(address, 0, sizeof(*address));
    address->sa_family = AF_INET;

    u32 ip;
    s32 port;
    const s32 result = SockaddrInParse2(&ip, &port, 0, text);
    u8* bytes = reinterpret_cast<u8*>(address);
    bytes[7] = static_cast<u8>(ip);
    bytes[3] = static_cast<u8>(port);
    bytes[2] = static_cast<u8>(port >> 8);
    bytes[6] = static_cast<u8>(ip >> 8);
    bytes[5] = static_cast<u8>(ip >> 16);
    bytes[4] = static_cast<u8>(ip >> 24);
    return result;
}
