// netconn_x360_unity: the X360 NetConn platform file (DirtySDK's netconn platform layer) as one translation unit, ARTIST
// 0x82B12C08-0x82B13A50 (the public functions). The unit's NAME is ours (DecFIGS has netconnps3.c for the PS3 build; the X360 file's name is not
// attested). Each member also compiles on its own; this file holds only their includes.
// Evidence that the range is one compile unit (D1): NetConnStartup 0x82B12C08 is followed by Query / Connect /
// Disconnect / Control (0x82B12EA0..0x82B13120) and Status 0x82B13248, and the same file's Sleep 0x82B13A48 and
// Shutdown 0x82B13A50 come after them, so the functions of the tree's owner / connection / status files interleave;
// the module pointer is a file-scope variable (DWARF netconnps3.c:244 `_NetConn_pRef`, no extern), which ARTIST's
// NetConnShutdown 0x82B13A50 loads once and keeps across two stores (0x82B13AEC): internal linkage, one TU.
#include "netconn_owner_x360.cpp"
#include "netconn_connection_x360.cpp"
#include "netconn_status_x360.cpp"
#include "netconn_users_x360.cpp"
#include "netconn_friends_x360.cpp"
