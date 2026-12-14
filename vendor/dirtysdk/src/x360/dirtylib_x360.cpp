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

namespace {
NetCritT gGlobalCrit;
NetCritT gIdleCrit;
volatile LONG gThreadActive = -1;
HANDLE volatile gThreadRun;
LARGE_INTEGER gCounterTicksPerMs;
u32 (*gTickProc)();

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
    if (!crit) crit = &gGlobalCrit;
    crit->owner = 0;
    crit->count = 0;
    crit->lock = 0;
    InitializeCriticalSection(&crit->section);
}

// ARTIST 82B29A90 shares the store and return for supplied and default locks.
// ARTIST82B29A90: the native kill operation only releases the spin flag.
extern "C" void NetCritKill(NetCritT* crit)
{
    NetCritT* pCrit = (crit != NULL) ? crit : &gGlobalCrit;
    pCrit->lock = 0;
}

extern "C" s32 NetCritTry(NetCritT* crit)
{
    NetCritT* pCrit = (crit != 0) ? crit : &gGlobalCrit;   // ARTIST 0x82B29AC0 tests the argument
    if (pCrit->owner != GetCurrentThreadId())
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
    NetCritT* actual = crit ? crit : &gGlobalCrit;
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
    if (!crit) crit = &gGlobalCrit;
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

// DecFIGS dirtylib.c:24 declares `extern NetCritT * _NetLib_pIdleCrit`; ARTIST's NetIdleDone / NetIdleCall
// load it from .data (0x82F7F8B8 holds the address of the crit object at 0x8324EB00) on every use.
extern "C" NetCritT* _NetLib_pIdleCrit = &gIdleCrit;

namespace {
DWORD WINAPI IdleThread(void*)
{
    gThreadActive = 1;
    while (gThreadRun)
    {
        NetIdleCall();
        Sleep(50);
    }
    gThreadActive = 0;
    return 0;
}
}

extern "C" u32 NetTick(void) { return gTickProc(); }

extern "C" void NetLibCreate(s32 priority)
{
    NetIdleReset();
    gGlobalCrit.owner = 0;
    gGlobalCrit.count = 0;
    gThreadActive = -1;
    gGlobalCrit.lock = 0;
    InitializeCriticalSection(&gGlobalCrit.section);
    gIdleCrit.owner = 0;
    gIdleCrit.count = 0;
    gIdleCrit.lock = 0;
    InitializeCriticalSection(&gIdleCrit.section);
    gThreadRun = reinterpret_cast<HANDLE>(1);
    DWORD threadId;
    gThreadRun = CreateThread(0, 0, IdleThread, 0, 0, &threadId);
    if (gThreadRun)
    {
        SetThreadPriority(gThreadRun, priority);
        CloseHandle(gThreadRun);
    }
    if (QueryPerformanceFrequency(&gCounterTicksPerMs))
    {
        gTickProc = CounterTick;
        gCounterTicksPerMs.QuadPart /= 1000;
    }
    else gTickProc = SystemTick;
}

extern "C" void NetLibDestroy(void)
{
    gThreadRun = 0;
    while (gThreadActive > 0) Sleep(1);
    gGlobalCrit.lock = 0;
    gIdleCrit.lock = 0;
}
