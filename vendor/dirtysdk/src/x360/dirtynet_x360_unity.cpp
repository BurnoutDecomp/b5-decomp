// dirtynet_x360_unity: the X360 DirtyNet platform file (DirtySDK's dirtynet platform layer) as one translation unit, ARTIST
// 0x82B2B2D8-0x82B2D238. The unit's NAME is ours (DecFIGS has dirtynetps3.c for the PS3 build; the X360 file's name is not
// attested). Each member also compiles on its own; this file holds only their includes.
// Evidence that the range is one compile unit (D1, round 74/75): the platform file's functions interleave (the error
// translation 0x82B2B2D8 and the address mapping 0x82B2B150 sit before the socket lifecycle 0x82B2B380.., the receive
// worker and the idle callback between the lifecycle entries, the I/O entries 0x82B2BD28..0x82B2C29C after them, then
// SocketHost 0x82B2D068 / SocketGetLocalAddr 0x82B2D238), and the module pointer is a file-scope variable (DWARF
// dirtynetps3.c:155 `_Socket_pState`, no extern: internal linkage).
#include "dirtynet_lookup_x360.cpp"
#include "dirtynet_lifecycle_x360.cpp"
#include "dirtynet_io_x360.cpp"
#include "dirtynet_addr_x360.cpp"
