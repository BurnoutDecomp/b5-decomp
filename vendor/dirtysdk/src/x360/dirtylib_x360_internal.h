#ifndef DIRTYSDK_DIRTYLIB_X360_INTERNAL_H
#define DIRTYSDK_DIRTYLIB_X360_INTERNAL_H
#include "types.hpp"
// DWARF dirtylib.h:229: words only; the platform file lays its private record (NetCritPrivT) over them. 40 bytes on X360.
typedef struct NetCritT NetCritT;   // DirtySDK is C
struct NetCritT
{
    s32 data[10];
};
#ifdef __cplusplus
extern "C" {
#endif
extern NetCritT* _NetLib_pIdleCrit;   // DecFIGS dirtylib.c:24; defined by the platform file
u32 NetTick(void);
void NetIdleReset(void);
void NetIdleAdd(void (*pProc)(void*), void* pRef);
void NetIdleDel(void (*pProc)(void*), void* pRef);
void NetIdleDone(void);
void NetIdleCall(void);
void NetCritInit(NetCritT*, const char*);
void NetCritKill(NetCritT*);
s32 NetCritTry(NetCritT*);
void NetCritEnter(NetCritT*);
void NetCritLeave(NetCritT*);
#ifdef __cplusplus
}
#endif
#endif
