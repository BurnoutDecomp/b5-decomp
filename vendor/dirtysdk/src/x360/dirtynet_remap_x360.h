// DirtySDK X360: the address and name remap records the lobby login layer parses (_LobbyLoginParseAddrRemap
// 0x82B1FD80, _LobbyLoginParseNameRemap 0x82B20070) and the socket layer applies. Plain C so that the C
// units (lobbylogin.c) and the C++ socket units share one definition.
#ifndef DIRTYSDK_X360_REMAP_H
#define DIRTYSDK_X360_REMAP_H

typedef struct SocketAddrMapX360 SocketAddrMapX360;   // DirtySDK is C
struct SocketAddrMapX360 { u32 address, mask, remap; u16 port, remapPort; };
typedef struct SocketNameMapX360 SocketNameMapX360;   // DirtySDK is C
struct SocketNameMapX360 { char match[64], remapName[32]; u32 remapAddress; u16 port, remapPort; };
typedef char SocketAddrMapX360SizeCheck[sizeof(SocketAddrMapX360) == 16 ? 1 : -1];   // ARTIST address map
typedef char SocketNameMapX360SizeCheck[sizeof(SocketNameMapX360) == 104 ? 1 : -1];  // ARTIST name map

#endif
