// DirtySDK 5.5.3 dirtynet.c (DecFIGS core/source/dirtysock/dirtynet.c): the platform-independent address helpers and
// the byte-order functions; ARTIST 0x82B2D2D8..0x82B2D718. The platform half (SocketHost, SocketGetLocalAddr) stays
// in x360/dirtynet_addr_x360.cpp. DirtySDK is C, so the unit is a C source.
#include "dirtylib.h"
#include "dirtynet.h"
#include <xtl.h>
#include <string.h>

// dirtynet.c:74. ARTIST 0x82B2D2D8: match the platform address payload after its family.
s32 SockaddrCompare(const struct sockaddr* addr1, const struct sockaddr* addr2)
{
    s32 len;

    len = sizeof(addr1->sa_data);
    if (addr1->sa_family != addr2->sa_family)
        return (s32)addr1->sa_family - (s32)addr2->sa_family;
    if (addr1->sa_family == AF_INET)
        len = 6;
    return memcmp(addr1->sa_data, addr2->sa_data, len);
}

// dirtynet.c:110. ARTIST 0x82B2D340: octets accumulate as bytes and the fourth component accepts any terminator;
// a malformed first three separators clear the address.
s32 SockaddrInSetAddrText(struct sockaddr* addr, const char* s)
{
    s32 i;
    u8* ipaddr;

    ipaddr = (u8*)addr + 4;
    for (i = 0; i < 4; ++i)
    {
        ipaddr[i] = 0;
        while ((signed char)*s >= '0' && (signed char)*s <= '9')
        {
            ipaddr[i] = (u8)(ipaddr[i] * 10 + (*s & 15));
            ++s;
        }
        if (i < 3 && *s != '.')
        {
            // ARTIST 0x82B2D3B4..0x82B2D3C0 clears the octets in the order 1, 0, 3, 2: two chained pairs.
            ipaddr[0] = ipaddr[1] = 0;
            ipaddr[2] = ipaddr[3] = 0;
            return -1;
        }
        ++s;
    }
    return 0;
}

// dirtynet.c:149. ARTIST 0x82B2D3C8 uses signed division for decimal digits; the octet temporary is signed
// (DWARF val, :163).
char* SockaddrInGetAddrText(const struct sockaddr* addr, char* str, s32 len)
{
    s32 i;
    char* s;

    s = str;
    if (len <= 0)
        return 0;
    if (len < 16)
    {
        *str = 0;
        return 0;
    }

    for (i = 2; i < 6; ++i)
    {
        s32 val = (u8)addr->sa_data[i];
        if (val > 99)
        {
            *s++ = (char)('0' + val / 100);
            val %= 100;
            *s++ = (char)('0' + val / 10);
            val %= 10;
        }
        if (val > 9)
        {
            *s++ = (char)('0' + val / 10);
            val %= 10;
        }
        *s++ = (char)('0' + val);
        if (i < 5)
            *s++ = '.';
    }
    *s = 0;
    return str;
}

// dirtynet.c:204. ARTIST 0x82B2D4A8: the value goes through the union and its bytes are recombined.
u16 SocketHtons(u16 addr)
{
    union
    {
        u16 host;
        u8 netw[2];
    } x;

    x.host = addr;
    return (u16)((x.netw[0] << 8) | x.netw[1]);
}

// dirtynet.c:234. ARTIST 0x82B2D4C0
u32 SocketHtonl(u32 addr)
{
    union
    {
        u32 host;
        u8 netw[4];
    } x;

    x.host = addr;
    return (((((u32)x.netw[0] << 8) | x.netw[1]) << 8 | x.netw[2]) << 8) | x.netw[3];
}

// dirtynet.c:264. ARTIST 0x82B2D4E8
u16 SocketNtohs(u16 addr)
{
    union
    {
        u16 host;
        u8 netw[2];
    } x;

    x.netw[1] = (u8)addr;
    x.netw[0] = (u8)(addr >> 8);
    return x.host;
}

// dirtynet.c:296. ARTIST 0x82B2D500
u32 SocketNtohl(u32 addr)
{
    union
    {
        u32 host;
        u8 netw[4];
    } x;

    x.netw[3] = (u8)addr;
    addr >>= 8;
    x.netw[2] = (u8)addr;
    addr >>= 8;
    x.netw[1] = (u8)addr;
    addr >>= 8;
    x.netw[0] = (u8)addr;
    return x.host;
}

// dirtynet.c:332. ARTIST 0x82B2D528 (the text buffer is .bss 0x8324EBC4)
const char* SocketInAddrGetText(s32 addr)
{
    static char _addrtext[20];
    struct sockaddr sa;
    u32 val2;

    val2 = (u32)addr;
    ((u8*)sa.sa_data)[5] = (u8)val2;
    val2 >>= 8;
    ((u8*)sa.sa_data)[4] = (u8)val2;
    val2 >>= 8;
    ((u8*)sa.sa_data)[3] = (u8)val2;
    val2 >>= 8;
    ((u8*)sa.sa_data)[2] = (u8)val2;
    SockaddrInGetAddrText(&sa, _addrtext, sizeof(_addrtext));
    return _addrtext;
}

// dirtynet.c:362. ARTIST 0x82B2D580: a failed parse returns zero
s32 SocketInTextGetAddr(const char* pAddrText)
{
    struct sockaddr SockAddr;
    s32 iAddr;

    iAddr = 0;
    if (SockaddrInSetAddrText(&SockAddr, pAddrText) == 0)
        iAddr = SocketHtonl(*(u32*)&SockAddr.sa_data[2]);
    return iAddr;
}

// dirtynet.c:442. ARTIST 0x82B2D5D8: native compact address:local-port:peer-port parser.
s32 SockaddrInParse2(u32* pAddr, s32* pPort, s32* pPort2, const char* pParse)
{
    s32 iReturn;
    u32 uVal;

    iReturn = 0;
    while (*pParse > 0 && *pParse <= 32) ++pParse;
    uVal = 0;
    while ((*pParse >= '0' && *pParse <= '9') || *pParse == '.')
    {
        if (*pParse != '.') uVal += 9 * (uVal & 0xffu) + (*pParse & 15);
        else uVal <<= 8;
        ++pParse;
    }
    *pAddr = uVal;
    if (uVal != 0) iReturn = 1;
    while (*pParse != ':' && *pParse) ++pParse;
    uVal = 0;
    if (*pParse == ':')
    {
        ++pParse;
        while (*pParse >= '0' && *pParse <= '9') { uVal = uVal * 10 + (*pParse & 15); ++pParse; }
        iReturn |= 2;
    }
    *pPort = (s32)uVal;
    if (pPort2)
    {
        uVal = 0;
        if (*pParse == ':')
        {
            ++pParse;
            while (*pParse >= '0' && *pParse <= '9') { uVal = uVal * 10 + (*pParse & 15); ++pParse; }
            iReturn |= 4;
        }
        *pPort2 = (s32)uVal;
    }
    return iReturn;
}

// dirtynet.c:397. ARTIST 0x82B2D718
s32 SockaddrInParse(struct sockaddr* sa, const char* pParse)
{
    s32 iReturn;
    s32 iPort;
    u32 uAddr;
    u8* bytes;

    // ARTIST 0x82B2D72C..0x82B2D754 zeroes the 16 bytes with inline stores (sth, three stw) where this call stays a memset
    // call (score 39.4 on the remaining body); the original text of that zeroing is unrecovered.
    memset(sa, 0, sizeof(*sa));
    sa->sa_family = AF_INET;

    iReturn = SockaddrInParse2(&uAddr, &iPort, 0, pParse);
    bytes = (u8*)sa;
    bytes[7] = (u8)uAddr;
    bytes[3] = (u8)iPort;
    bytes[2] = (u8)(iPort >> 8);
    bytes[6] = (u8)(uAddr >> 8);
    bytes[5] = (u8)(uAddr >> 16);
    bytes[4] = (u8)(uAddr >> 24);
    return iReturn;
}
