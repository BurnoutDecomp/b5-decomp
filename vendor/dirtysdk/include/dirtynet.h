#ifndef DIRTYSDK_DIRTYNET_H
#define DIRTYSDK_DIRTYNET_H

#include "types.hpp"

// DirtySDK 5.5.3 - platform/dirtynet.h (hash and address subset).
// NetHash is the SDK's string hash (the game manager's client ids).
// Body: ../src/dirtylib.c (DWARF dirtylib.c:245).

// A source that does not include the platform's socket header takes the address type from here. Its bytes are unsigned: ARTIST
// stores the broadcast address of commudp.c as 0xff (0x82B3FC6C), where dirtynetwin.c, which has winsock's `char sa_data[14]`,
// stores the bytes of its constant address as -0x58 and -0x40 (0x82B2D290, 0x82B2D298).
#ifndef _WINSOCKAPI_
#define AF_INET 2
#define SOCK_DGRAM 2
struct sockaddr
{
    u16 sa_family;
    u8 sa_data[14];
};
#endif

// The sockaddr accessors are macros: the PS3 line table gives every use one line, with these stores
// (commudp.c:2302, :2309, :2336 with DWARF's block local val2); the native sa_family is two bytes wide.
#define SockaddrInit(pAddr, iFamily) { (pAddr)->sa_family = (iFamily); *(u16*)(pAddr)->sa_data = 0; \
    *(u32*)&(pAddr)->sa_data[2] = 0; *(u32*)&(pAddr)->sa_data[6] = 0; *(u32*)&(pAddr)->sa_data[10] = 0; }
#define SockaddrInSetPort(pAddr, iPort) { (pAddr)->sa_data[0] = (u8)((iPort) >> 8); (pAddr)->sa_data[1] = (u8)(iPort); }
#define SockaddrInSetAddr(pAddr, uAddr) { u32 val2 = (uAddr); (pAddr)->sa_data[5] = (u8)val2; val2 >>= 8; \
    (pAddr)->sa_data[4] = (u8)val2; val2 >>= 8; (pAddr)->sa_data[3] = (u8)val2; val2 >>= 8; (pAddr)->sa_data[2] = (u8)val2; }
#define SockaddrInSetMisc(pAddr, uMisc) { u32 val2 = (uMisc); (pAddr)->sa_data[9] = (char)val2; val2 >>= 8; \
    (pAddr)->sa_data[8] = (char)val2; val2 >>= 8; (pAddr)->sa_data[7] = (char)val2; val2 >>= 8; (pAddr)->sa_data[6] = (char)val2; }
#define SockaddrInGetAddr(pAddr) (((((((u8)(pAddr)->sa_data[2] << 8) | (u8)(pAddr)->sa_data[3]) << 8) | \
    (u8)(pAddr)->sa_data[4]) << 8) | (u8)(pAddr)->sa_data[5])
#define SockaddrInGetMisc(pAddr) (((((((u8)(pAddr)->sa_data[6] << 8) | (u8)(pAddr)->sa_data[7]) << 8) | \
    (u8)(pAddr)->sa_data[8]) << 8) | (u8)(pAddr)->sa_data[9])
#define SockaddrInGetPort(pAddr) (((u8)(pAddr)->sa_data[0] << 8) | (u8)(pAddr)->sa_data[1])

#ifdef __cplusplus
extern "C" {
#endif

// Hash of a NUL-terminated string: h = (h >> 27) ^ (h << 5) ^ c over the bytes.
s32 NetHash(const char* pString);

#ifdef __cplusplus
}
#endif

#endif // DIRTYSDK_DIRTYNET_H
