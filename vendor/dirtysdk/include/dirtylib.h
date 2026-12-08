#ifndef DIRTYSDK_DIRTYLIB_H
#define DIRTYSDK_DIRTYLIB_H

#include "types.hpp"

// DirtySDK 5.5.3 - core/include/dirtylib.h (debug print subset).
// NetPrintf((fmt, ...)) is the SDK's debug print; the game build keeps it enabled and
// routes it through NetPrintfCode, which writes to the debugger output.
// Bodies: ../src/dirtylib.c (NetPrintfVerboseCode, the idle list, NetPrintWrapCode, NetPrintMemCode) and
// ../src/x360/dirtylib_x360.cpp (NetPrintfCode).

#ifdef __cplusplus
extern "C" {
#endif

s32 NetPrintfCode(const char* pFormat, ...);
void NetPrintfVerboseCode(s32 iVerbosityLevel, s32 iCheckLevel, const char* pFormat, ...);

#ifdef __cplusplus
}
#endif

#define NetPrintf(_x) NetPrintfCode _x

#endif // DIRTYSDK_DIRTYLIB_H
