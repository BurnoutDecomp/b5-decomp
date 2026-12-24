// DirtySDK 5.5.3 X360 dirtylib platform core, recovered from ARTIST.
#include "dirtylib.h"
#include "dirtylib_x360_internal.h"

#include <cstdarg>
#include <cstdio>

// ARTIST 82F82BDC initializes the print dispatch slot to NetPrintfCode.
extern "C"
{
s32 (*_NetLib_pPrintf)(const char* pFormat, ...) = NetPrintfCode;
}

// File statics on one anchor in ARTIST (0x8324EAD0..0x8324EB2C), as the PS3 platform file's _NetLib_GlobalCrit, _NetLib_IdleCrit,
// g_idlelife and g_idlethread (DWARF dirtylibps3.c:51..59); the tick source is X360 only.
static NetCritT _NetLib_GlobalCrit;
static LARGE_INTEGER gCounterTicksPerMs;
static NetCritT _NetLib_IdleCrit;
static HANDLE g_idlethread;
static u32 (*gTickProc)();
// DecFIGS dirtylib.c:24 declares `extern NetCritT * _NetLib_pIdleCrit`; ARTIST's NetIdleDone / NetIdleCall
// load it from .data (0x82F7F8B8 holds the address of the crit object at 0x8324EB00) on every use.
extern "C" NetCritT* _NetLib_pIdleCrit = &_NetLib_IdleCrit;
static volatile LONG g_idlelife = -1;  // 0x82F7F8BC
static u32 gCounterEnabled = 1;        // 0x82F7F8C0, tested by NetLibCreate before the performance counter is used

namespace {
u32 CounterTick()
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<u32>(counter.QuadPart / gCounterTicksPerMs.QuadPart);
}

u32 SystemTick() { return GetTickCount(); }
}

// NetPrintfCode: the game build keeps DirtySDK's NetPrintf enabled; the text goes to the debugger output
// unless a debug hook is installed and swallows it. NetPrintfHook, the only writer of the hook, is not part
// of the build, so the hook is always unset.
static void* _NetLib_pDebugParm = NULL;
static s32 (*_NetLib_pDebugHook)(void* pParm, const char* pText) = NULL;

extern "C" s32 NetPrintfCode(const char* pFormat, ...)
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

extern "C" void NetCritInit(NetCritT* crit, const char*)
{
    if (!crit) crit = &_NetLib_GlobalCrit;
    crit->owner = 0;
    crit->count = 0;
    crit->lock = 0;
    InitializeCriticalSection(&crit->section);
}

// ARTIST 82B29A90 shares the store and return for supplied and default locks.
// ARTIST82B29A90: the native kill operation only releases the spin flag.
extern "C" void NetCritKill(NetCritT* crit)
{
    NetCritT* pCrit = (crit != NULL) ? crit : &_NetLib_GlobalCrit;
    pCrit->lock = 0;
}

extern "C" s32 NetCritTry(NetCritT* crit)
{
    NetCritT* pCrit = (crit != 0) ? crit : &_NetLib_GlobalCrit;   // ARTIST 0x82B29AC0 tests the argument
    DWORD iThreadId = GetCurrentThreadId(); // DWARF dirtylibps3.c:380
    if (pCrit->owner != iThreadId)
    {
        if (InterlockedExchange(&pCrit->lock, 1) != 0) return 0;
        EnterCriticalSection(&pCrit->section);
        pCrit->owner = GetCurrentThreadId();
    }
    pCrit->count += 1;
    return 1;
}

extern "C" void NetCritEnter(NetCritT* crit)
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

extern "C" void NetCritLeave(NetCritT* crit)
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

namespace {
DWORD WINAPI IdleThread(void*)
{
    g_idlelife = 1;
    while (g_idlethread)
    {
        NetIdleCall();
        Sleep(50);
    }
    g_idlelife = 0;
    return 0;
}
}

extern "C" u32 NetTick(void) { return gTickProc(); }

extern "C" void NetLibCreate(s32 priority)
{
    NetIdleReset();
    g_idlelife = -1;
    NetCritInit(&_NetLib_GlobalCrit, "lib-global"); // 0x82F7F8C4
    NetCritInit(&_NetLib_IdleCrit, "lib-idle"); // 0x82F7F8D0
    g_idlethread = reinterpret_cast<HANDLE>(1);
    DWORD threadId;
    g_idlethread = CreateThread(0, 0, IdleThread, 0, 0, &threadId);
    if (g_idlethread)
    {
        SetThreadPriority(g_idlethread, priority);
        CloseHandle(g_idlethread);
    }
    if (gCounterEnabled && QueryPerformanceFrequency(&gCounterTicksPerMs))
    {
        gTickProc = CounterTick;
        gCounterTicksPerMs.QuadPart /= 1000;
    }
    else gTickProc = SystemTick;
}

extern "C" void NetLibDestroy(void)
{
    g_idlethread = 0;
    while (g_idlelife > 0) Sleep(1);
    NetCritKill(&_NetLib_GlobalCrit);
    NetCritKill(&_NetLib_IdleCrit);
}
