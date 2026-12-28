// DirtySDK 5.5.3 X360 dirtylib platform core, recovered from ARTIST.
#include <xtl.h>
#include "dirtylib.h"
#include "dirtylib_x360_internal.h"

#include <stdarg.h>
#include <stdio.h>

// The private record of a critical section (DWARF dirtylibps3.c:40 NetCritPrivT; the X360 fields follow ARTIST 0x82B29A28).
typedef struct NetCritPrivT
{
    DWORD iThreadId;
    u32 uAccessCt;   // compared unsigned (ARTIST 0x82B29C24 cmplwi)
    LONG iLock;
    CRITICAL_SECTION Section;
} NetCritPrivT;
CGS_STATIC_ASSERT((sizeof(NetCritPrivT) == sizeof(NetCritT)), "NetCritT holds the private record");

// ARTIST 82F82BDC initializes the print dispatch slot to NetPrintfCode.
s32 (*_NetLib_pPrintf)(const char* pFormat, ...) = NetPrintfCode;

// File statics on one anchor in ARTIST (0x8324EAD0..0x8324EB2C), as the PS3 platform file's _NetLib_GlobalCrit, _NetLib_IdleCrit,
// g_idlelife and g_idlethread (DWARF dirtylibps3.c:51..59); the tick source is X360 only.
static NetCritT _NetLib_GlobalCrit = { 0 };
static LARGE_INTEGER gCounterTicksPerMs = { 0 };
static NetCritT _NetLib_IdleCrit = { 0 };
static HANDLE g_idlethread = NULL;
static u32 (*gTickProc)(void) = NULL;
// DecFIGS dirtylib.c:24 declares `extern NetCritT * _NetLib_pIdleCrit`; ARTIST's NetIdleDone / NetIdleCall
// load it from .data (0x82F7F8B8 holds the address of the crit object at 0x8324EB00) on every use.
NetCritT* _NetLib_pIdleCrit = &_NetLib_IdleCrit;
static volatile LONG g_idlelife = -1;  // 0x82F7F8BC
u32 gCounterEnabled = 1;      // 0x82F7F8C0, tested by NetLibCreate before the performance counter is used

// ARTIST 0x82B298B8; DWARF dirtylibps3.c:87
static void _NetLibThread(void* pArg)
{
    g_idlelife = 1;
    while (g_idlethread)
    {
        NetIdleCall();
        Sleep(50);
    }
    g_idlelife = 0;
}

static u32 _NetTickCounter(void)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (u32)(counter.QuadPart / gCounterTicksPerMs.QuadPart);
}

static u32 _NetTickSystem(void)
{
    return GetTickCount();
}

// NetPrintfCode: the game build keeps DirtySDK's NetPrintf enabled; the text goes to the debugger output
// unless a debug hook is installed and swallows it. NetPrintfHook, the only writer of the hook, is not part
// of the build, so the hook is always unset.
static void* _NetLib_pDebugParm = NULL;
static s32 (*_NetLib_pDebugHook)(void* pParm, const char* pText) = NULL;

s32 NetPrintfCode(const char* pFormat, ...)
{
    va_list pFmtArgs;
    char strText[4096];
    const char* pText = strText;

    va_start(pFmtArgs, pFormat);
    if ((pFormat[0] == '%') && (pFormat[1] == 's') && (pFormat[2] == 0))
    {
        // a lone "%s" prints its argument directly
        pText = va_arg(pFmtArgs, const char*);
    }
    else
    {
        vsprintf(strText, pFormat, pFmtArgs);
    }
    va_end(pFmtArgs);

    if ((_NetLib_pDebugHook == NULL) || (_NetLib_pDebugHook(_NetLib_pDebugParm, pText) != 0))
    {
        OutputDebugStringA(pText);
    }
    return 0;
}

void NetCritInit(NetCritT* pCrit, const char* pCritName)
{
    NetCritPrivT* pPriv = (NetCritPrivT*)(pCrit ? pCrit : &_NetLib_GlobalCrit);
    pPriv->iThreadId = 0;
    pPriv->uAccessCt = 0;
    pPriv->iLock = 0;
    InitializeCriticalSection(&pPriv->Section);
}

// ARTIST 82B29A90 shares the store and return for supplied and default locks.
// ARTIST82B29A90: the native kill operation only releases the spin flag.
void NetCritKill(NetCritT* pCrit)
{
    NetCritPrivT* pPriv = (NetCritPrivT*)(pCrit ? pCrit : &_NetLib_GlobalCrit);
    pPriv->iLock = 0;
}

s32 NetCritTry(NetCritT* pCrit)
{
    NetCritPrivT* pPriv = (NetCritPrivT*)(pCrit ? pCrit : &_NetLib_GlobalCrit);   // ARTIST 0x82B29AC0 tests the argument
    DWORD iThreadId = GetCurrentThreadId(); // DWARF dirtylibps3.c:380
    // Two ends, each with its own count, as the PS3 lines :390 / :391 and :408 / :409.
    if (pPriv->iThreadId == iThreadId)
    {
        pPriv->uAccessCt += 1;
        return 1;
    }
    if (InterlockedExchange(&pPriv->iLock, 1) != 0) return 0;
    EnterCriticalSection(&pPriv->Section);
    pPriv->iThreadId = GetCurrentThreadId();
    pPriv->uAccessCt += 1;
    return 1;
}

void NetCritEnter(NetCritT* pCrit)
{
    NetCritPrivT* pPriv = (NetCritPrivT*)(pCrit ? pCrit : &_NetLib_GlobalCrit);
    if (!NetCritTry(pCrit))
    {
        // No DWARF covers the Xenon platform file. ARTIST keeps the exchange result in a register that both the
        // loop-exit test and the retry test read (0x82B29BBC `mr r11,r10` / 0x82B29BC0 `cmpwi cr6,r11,0`), and
        // lays the loop out once (0x82B29B98..0x82B29BE4): a do / while on that value.
        LONG locked;
        do
        {
            EnterCriticalSection(&pPriv->Section);
            locked = InterlockedExchange(&pPriv->iLock, 1);
            if (locked)
            {
                LeaveCriticalSection(&pPriv->Section);
                Sleep(1);
                if (NetCritTry(pCrit)) return;
            }
        } while (locked);
        pPriv->iThreadId = GetCurrentThreadId();
        ++pPriv->uAccessCt;
    }
}

void NetCritLeave(NetCritT* pCrit)
{
    NetCritPrivT* pPriv = (NetCritPrivT*)(pCrit ? pCrit : &_NetLib_GlobalCrit);
    // ARTIST 0x82B29C24 tests the nested count first.
    if (pPriv->uAccessCt > 1)
    {
        --pPriv->uAccessCt;
    }
    else
    {
        pPriv->iThreadId = 0;
        pPriv->uAccessCt = 0;
        pPriv->iLock = 0;
        LeaveCriticalSection(&pPriv->Section);
    }
}


u32 NetTick(void) { return gTickProc(); }

void NetLibCreate(s32 priority)
{
    DWORD threadId;
    NetIdleReset();
    g_idlelife = -1;
    NetCritInit(&_NetLib_GlobalCrit, "lib-global"); // 0x82F7F8C4
    NetCritInit(&_NetLib_IdleCrit, "lib-idle"); // 0x82F7F8D0
    g_idlethread = (HANDLE)(1);
    g_idlethread = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)_NetLibThread, 0, 0, &threadId);
    if (g_idlethread)
    {
        SetThreadPriority(g_idlethread, priority);
        CloseHandle(g_idlethread);
    }
    if (gCounterEnabled && QueryPerformanceFrequency(&gCounterTicksPerMs))
    {
        gTickProc = _NetTickCounter;
        gCounterTicksPerMs.QuadPart /= 1000;
    }
    else gTickProc = _NetTickSystem;
}

void NetLibDestroy(void)
{
    g_idlethread = 0;
    while (g_idlelife > 0) Sleep(1);
    NetCritKill(&_NetLib_GlobalCrit);
    NetCritKill(&_NetLib_IdleCrit);
}
