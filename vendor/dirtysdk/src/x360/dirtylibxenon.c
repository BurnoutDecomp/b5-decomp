// DirtySDK 5.5.3 X360 dirtylib platform core, recovered from ARTIST.
#include "dirtylib.h"
#include "dirtylib_x360_internal.h"

#include <stdarg.h>
#include <stdio.h>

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

void NetCritInit(NetCritT* crit, const char* pCritName)
{
    if (!crit) crit = &_NetLib_GlobalCrit;
    crit->owner = 0;
    crit->count = 0;
    crit->lock = 0;
    InitializeCriticalSection(&crit->section);
}

// ARTIST 82B29A90 shares the store and return for supplied and default locks.
// ARTIST82B29A90: the native kill operation only releases the spin flag.
void NetCritKill(NetCritT* crit)
{
    NetCritT* pCrit = (crit != NULL) ? crit : &_NetLib_GlobalCrit;
    pCrit->lock = 0;
}

s32 NetCritTry(NetCritT* crit)
{
    NetCritT* pCrit = (crit != 0) ? crit : &_NetLib_GlobalCrit;   // ARTIST 0x82B29AC0 tests the argument
    DWORD iThreadId = GetCurrentThreadId(); // DWARF dirtylibps3.c:380
    if (pCrit->owner != iThreadId)
    {
        if (InterlockedExchange(&pCrit->lock, 1) != 0) return 0;
        EnterCriticalSection(&pCrit->section);
        iThreadId = GetCurrentThreadId();
        pCrit->owner = iThreadId;
    }
    pCrit->count += 1;
    return 1;
}

void NetCritEnter(NetCritT* crit)
{
    NetCritT* actual = crit ? crit : &_NetLib_GlobalCrit;
    if (!NetCritTry(crit))
    {
        // No DWARF covers the Xenon platform file. ARTIST keeps the exchange result in a register that both the
        // loop-exit test and the retry test read (0x82B29BBC `mr r11,r10` / 0x82B29BC0 `cmpwi cr6,r11,0`), and
        // lays the loop out once (0x82B29B98..0x82B29BE4): a do / while on that value.
        LONG locked;
        do
        {
            EnterCriticalSection(&actual->section);
            locked = InterlockedExchange(&actual->lock, 1);
            if (locked)
            {
                LeaveCriticalSection(&actual->section);
                Sleep(1);
                if (NetCritTry(crit)) return;
            }
        } while (locked);
        actual->owner = GetCurrentThreadId();
        ++actual->count;
    }
}

void NetCritLeave(NetCritT* crit)
{
    if (!crit) crit = &_NetLib_GlobalCrit;
    // ARTIST 0x82B29C24 tests the nested count first.
    if (crit->count > 1)
    {
        --crit->count;
    }
    else
    {
        crit->owner = 0;
        crit->count = 0;
        crit->lock = 0;
        LeaveCriticalSection(&crit->section);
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
