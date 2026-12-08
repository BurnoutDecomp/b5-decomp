// DirtySDK dirtysock -- dirtylib.c (DecFIGS core/source/dirtysock/dirtylib.c): the idle-function list and
// NetPrintfVerboseCode. NetPrintfCode belongs to the platform file (x360/dirtylib_x360.cpp, ARTIST
// 0x82B29970 sits with the platform's critical-section and thread code), not to this unit.

#include "dirtylib.h"
#include "platform.h"
#include "x360/dirtylib_x360_internal.h"

#include <cstdarg>
#include <cstdio>

#define WIN32_LEAN_AND_MEAN
#include <xtl.h>

// DecFIGS dirtylib.c:33 and :40: the idle list and its size are file-scope statics (printed without
// `extern`, global namespace). ARTIST keeps the size word right after the 256-byte list (0x8324EBE0 +
// 0x100), the two statics being all the .bss this source file owns.
static int32_t _NetLib_iIdleSize;
static struct { void (*pProc)(void*); void* pRef; } _NetLib_IdleList[32];

// DecFIGS dirtylib.c:70
extern "C" void NetIdleReset(void) { _NetLib_iIdleSize = 0; }

// DecFIGS dirtylib.c:94 (no locals)
extern "C" void NetIdleAdd(void (*pProc)(void*), void* pRef)
{
    if (pProc == NULL)
    {
        NetPrintfCode("dirtylib: attempt to add an invalid idle function\n");
    }
    else
    {
        _NetLib_IdleList[_NetLib_iIdleSize].pProc = pProc;
        _NetLib_IdleList[_NetLib_iIdleSize++].pRef = pRef;
    }
}

// DecFIGS dirtylib.c:127
extern "C" void NetIdleDel(void (*pProc)(void*), void* pRef)
{
    int32_t iProc;
    if (!pProc)
    {
        NetPrintfCode("dirtylib: attempt to delete an invalid idle function\n");
        return;
    }
    for (iProc = 0; iProc < _NetLib_iIdleSize; ++iProc)
        if (_NetLib_IdleList[iProc].pProc == pProc && _NetLib_IdleList[iProc].pRef == pRef)
        {
            _NetLib_IdleList[iProc].pProc = 0;
            _NetLib_IdleList[iProc].pRef = 0;
            return;
        }
}

// DecFIGS dirtylib.c:167; ARTIST 0x82B2FE70 loads the crit pointer from .data (0x82F7F8B8) on every use.
extern "C" void NetIdleDone(void)
{
    NetCritEnter(_NetLib_pIdleCrit);
    NetCritLeave(_NetLib_pIdleCrit);
}

// DecFIGS dirtylib.c:190: locals iProc (:191), pProc / pRef (:200, :201 in the call arm)
extern "C" void NetIdleCall(void)
{
    int32_t iProc;
    if (NetCritTry(_NetLib_pIdleCrit))
    {
        for (iProc = 0; iProc < _NetLib_iIdleSize; ++iProc)
        {
            void (*pProc)(void*) = _NetLib_IdleList[iProc].pProc;
            void* pRef = _NetLib_IdleList[iProc].pRef;
            if (pProc == NULL)
            {
                _NetLib_IdleList[iProc].pProc = _NetLib_IdleList[_NetLib_iIdleSize - 1].pProc;
                _NetLib_IdleList[iProc].pRef = _NetLib_IdleList[_NetLib_iIdleSize - 1].pRef;
                _NetLib_IdleList[_NetLib_iIdleSize - 1].pProc = NULL;
                _NetLib_IdleList[_NetLib_iIdleSize - 1].pRef = NULL;
                --_NetLib_iIdleSize;
                --iProc;
            }
            else
            {
                pProc(pRef);
            }
        }
        NetCritLeave(_NetLib_pIdleCrit);
    }
}

// ARTIST 0x82B2FFA0 formats before testing the signed verbosity threshold.
extern "C" s32 NetPrintfVerboseCode(s32 iVerbosity, s32 iThreshold, const char* pFormat, ...)
{
    char strText[1024];
    va_list Args;
    va_start(Args, pFormat);
    const s32 iLength = ds_vsnzprintf(strText, sizeof(strText), pFormat, Args);
    va_end(Args);

    return iVerbosity > iThreshold ? NetPrintfCode("%s", strText) : iLength;
}
