// X360-faithful EA::Thread facade + parameter-struct ctors.
// Source of truth: per-addr exports under
// .ida-exports/BURNOUT_X360_ARTIST.XEX/ (X360 asm overrides DWARF).
// See BrnEAThreadX360.h for the committed-type / vendor-snapshot divergence FLAG.

#include <xtl.h>
#include <process.h>  // _beginthreadex
#include <string.h>   // strncpy
#include <new>        // operator new / operator delete

#include "SDKs/EATech/eathread/BrnEAThreadX360.h"
#include "SDKs/EATech/eathread/eathread.h"   // kTimeoutNone / kTimeoutImmediate (WaitForEnd)
#include "SDKs/EATech/eathread/eathread_atomic.h"

#include "SDKs/EATech/eathread/eathread_pc_dynamicthreadarray.h"

namespace
{
    // Module-global TLS index for the cached thread HANDLE.
    // X360: dword_82F862A8, initialized to -1 (TLS_OUT_OF_INDEXES).
    DWORD gdwThreadHandleTls = TLS_OUT_OF_INDEXES;

    // X360: &unk_8324FF10 -- the one DynamicThreadArray instance the facade uses.
    EA::Thread::DynamicThreadArray gThreadHandleTable;

    // ARTIST 8324F898 holds 24 unconstructed 0x44-byte records. Thread::Begin
    // constructs a record after claiming its corresponding busy flag at 8324FF90.
    CGS_ALIGN(8) u8 gThreadDynamicDataPool[EA::Thread::KI_THREAD_DYNAMIC_DATA_COUNT]
                                        [sizeof(EA::Thread::EAThreadDynamicData)];
    CGS_STATIC_ASSERT((sizeof(gThreadDynamicDataPool[0]) % __alignof(EA::Thread::EAThreadDynamicData) == 0),
                      "ARTIST thread pool slot alignment");
    CGS_STATIC_ASSERT((__alignof(gThreadDynamicDataPool) >= __alignof(EA::Thread::EAThreadDynamicData)),
                      "ARTIST thread pool base alignment");
    // Busy words touched only through InterlockedCompareExchange / InterlockedExchange
    // (LONG volatile*, XDK winbase.h:336/:355); EAThread's own atomic word is volatile too
    // (DWARF eathread/powerpc/eathread_atomic_powerpc.h:5 `int32_t volatile mValue`).
    volatile LONG gThreadDynamicDataBusy[EA::Thread::KI_THREAD_DYNAMIC_DATA_COUNT];

    // X360 module data globals touched by EA::Thread::Thread:
    //   dword_8324FF00 -- the latched global RunnableFunction user-wrapper.
    //   dword_82F862B0 -- the configured default processor (negative => "auto",
    //                     i.e. use/advance the round-robin counter).
    // FLAG: dword_82F862B0's writer lives outside this dossier; it is modeled
    // here as the EAThread default-processor global and initialized to -1 (auto),
    // which matches the X360 "no explicit processor" behavior.
    EA::Thread::RunnableFunctionUserWrapper gpGlobalRunnableFunctionUserWrapper = 0; // dword_8324FF00
    int                                      giDefaultProcessor    = -1;             // dword_82F862B0
}

namespace EA
{
namespace Thread
{
    // ARTIST 82C73A00 initializes the handle table and its critical section at startup.
    inline DynamicThreadArray::DynamicThreadArray()
    {
        memset(mhDynamicThreadArray, 0, sizeof(mhDynamicThreadArray));
        InitializeCriticalSection(&mCriticalSection);
    }

    // ARTIST 82C75A40 closes any handles still registered at exit.
    inline DynamicThreadArray::~DynamicThreadArray()
    {
        CheckDynamicThreadArray(true);
    }

    // The EAThread SDK's start-up helper for the thread handle slot (vendor eathread_pc.cpp).
    struct TLSAlloc
    {
        // 0x82B42478. The slot may already be set when a thread was registered before this runs.
        TLSAlloc()
        {
            if (gdwThreadHandleTls == TLS_OUT_OF_INDEXES)
                gdwThreadHandleTls = TlsAlloc();
        }
    };
    static TLSAlloc sTLSAlloc;              // 0x8324FF08, CRT slot 0x82CD0018

    // The last hardware thread Begin picked (vendor eathread_thread_pc.cpp).
    static AtomicInt32 nLastProcessor = 0;  // 0x8324FF0C, CRT slot 0x82CD001C

    // ARTIST8324FF04, also declared by the EAThread SDK.
    RunnableClassUserWrapper sGlobalRunnableClassUserWrapper = 0;

    // 0x82B42650
    BarrierParameters::BarrierParameters(int height, bool bIntraProcess, const char* pName)
    {
        mnHeight       = height;
        mbIntraProcess = bIntraProcess;
        if (pName)
        {
            strncpy(mName, pName, 15);
            mName[15] = 0;
        }
        else
        {
            mName[0] = 0;
        }
    }

    // 0x82B42710 -- X360 copies pName (unlike the modern vendor ctor).
    MutexParameters::MutexParameters(bool bIntraProcess, const char* pName)
    {
        mbIntraProcess = bIntraProcess;
        if (pName)
        {
            strncpy(mName, pName, 15);
            mName[15] = 0;
        }
        else
        {
            mName[0] = 0;
        }
    }

    // 0x82B426B0
    ConditionParameters::ConditionParameters(bool bIntraProcess, const char* pName)
    {
        mbIntraProcess = bIntraProcess;
        if (pName)
        {
            strncpy(mName, pName, 15);
            mName[15] = 0;
        }
        else
        {
            mName[0] = 0;
        }
    }

    // RWMutexParameters(bool, const char*) -- same shape/idiom as MutexParameters
    // (X360 copies pName). The recovered RWMutex TU does not call this ctor directly
    // (RWMutex::Init reads mbIntraProcess off the passed-in params), but the POD owns
    // a canonical ctor home here for completeness, mirroring the sibling params.
    RWMutexParameters::RWMutexParameters(bool bIntraProcess, const char* pName)
    {
        mbIntraProcess = bIntraProcess;
        if (pName)
        {
            strncpy(mName, pName, 15);
            mName[15] = 0;
        }
        else
        {
            mName[0] = 0;
        }
    }

    // 0x82B42D58 -- ThreadParameters default ctor.
    // X360 store-for-store (@ 0x82B42D58):
    //   stw r9(=-1),0xC                -> mnProcessor = -1
    //   stw r10(=&unk_821473E3),0x14   -> mpName      = "" (pooled empty-name)
    //   stw r11(=0),0                  -> mpStack     = 0
    //   stw r11,4                      -> mnStackSize = 0
    //   stw r11,8                      -> mnPriority  = 0
    //   stb r11,0x10                   -> mbSuspended = false
    // The mpName store targets the fixed unaligned .rodata pool constant
    // 0x821473E3 -- the EA SDK empty-name literal ""; faithfully a non-null
    // pointer-to-empty-string (NOT NULL, matching the asm's stw of a real addr).
    ThreadParameters::ThreadParameters()
    {
        mnProcessor = -1;   // +0x0C  li r9,-1;            stw 0xC
        mpName      = "";    // +0x14  lis/addi r10,&"";    stw 0x14
        mpStack     = 0;    // +0x00  stw r11(=0),0
        mnStackSize = 0;    // +0x04  stw r11,4
        mnPriority  = 0;    // +0x08  stw r11,8
        mbSuspended = false;// +0x10  stb r11,0x10
    }

    inline EAThreadDynamicData::EAThreadDynamicData()
        : mhThread(0)
        , mnThreadId(0)
        , mnStatus(0)
        , mnReturnValue(0)
        , mpBeginThreadUserWrapper(0)
        , mnRefCount(0)
    {
    }

    inline void EAThreadDynamicData::AddRef()
    {
        mnRefCount.Increment();
    }

    inline void EAThreadDynamicData::Release()
    {
        if (mnRefCount.Decrement() == 0)
            FreeThreadDynamicData(this);
    }

    // ARTIST 82B43CF8 claims a pool slot or constructs a heap record as a fallback.
    EAThreadDynamicData* AllocateThreadDynamicData()
    {
        for (size_t i = 0; i < KI_THREAD_DYNAMIC_DATA_COUNT; ++i)
        {
            if (InterlockedCompareExchange(&gThreadDynamicDataBusy[i], 1, 0) == 0)
                return reinterpret_cast<EAThreadDynamicData*>(gThreadDynamicDataPool[i]);
        }
        return new EAThreadDynamicData;
    }

    // 0x82B43DD8
    // If pData points inside the static pool, release its busy slot. Otherwise it
    // was heap-allocated: CloseHandle its HANDLE (if any) and operator-delete it.
    // The static-slot path also CloseHandles a live HANDLE.
    // ARTIST 82B43DD8 uses the byte range and stride of the raw pool.
    void FreeThreadDynamicData(EAThreadDynamicData* pData)
    {
        const uintptr_t uPoolBegin = reinterpret_cast<uintptr_t>(gThreadDynamicDataPool);
        const uintptr_t uPoolEnd = uPoolBegin + sizeof(gThreadDynamicDataPool);
        const uintptr_t uAddress = reinterpret_cast<uintptr_t>(pData);

        if (uAddress >= uPoolBegin && uAddress < uPoolEnd)
        {
            // ARTIST divides the signed byte offset by the native slot stride.
            const ptrdiff_t lOffset = static_cast<ptrdiff_t>(uAddress - uPoolBegin);
            const ptrdiff_t lIndex = lOffset / static_cast<ptrdiff_t>(sizeof(EAThreadDynamicData));
            InterlockedExchange(&gThreadDynamicDataBusy[lIndex], 0);

            HANDLE lhThread = pData->mhThread;
            if (lhThread)
                CloseHandle(lhThread);
        }
        else if (pData)
        {
            // Heap record.
            HANDLE lhThread = pData->mhThread;
            if (lhThread)
                CloseHandle(lhThread);
            delete pData;
        }
    }

    // 0x82B424C8
    void SetCurrentThreadHandle(HANDLE hThread, bool bDynamic)
    {
        if (gdwThreadHandleTls == TLS_OUT_OF_INDEXES)
        {
            gdwThreadHandleTls = TlsAlloc();
            if (gdwThreadHandleTls == TLS_OUT_OF_INDEXES)
                return;
        }

        gThreadHandleTable.CheckDynamicThreadArray(false);

        if (bDynamic)
        {
            if (hThread)
            {
                // Explicit handle supplied: register it as a dynamic handle.
                gThreadHandleTable.AddDynamicThreadHandle(hThread, true);
            }
            else
            {
                // No handle supplied: if one is already cached, drop it (the
                // caller is clearing the current thread's registration).
                HANDLE lhCached = TlsGetValue(gdwThreadHandleTls);
                if (lhCached)
                    gThreadHandleTable.AddDynamicThreadHandle(lhCached, false);
            }
        }

        TlsSetValue(gdwThreadHandleTls, hThread);
    }

    // 0x82B42560
    ThreadId GetThreadId()
    {
        if (gdwThreadHandleTls != TLS_OUT_OF_INDEXES)
        {
            void* lpCached = TlsGetValue(gdwThreadHandleTls);
            if (lpCached)
                return lpCached; // previously cached HANDLE for this thread
        }

        // Not created by EAThread (or not yet cached): duplicate the pseudo
        // handle for the current thread into a real, stable HANDLE and cache it.
        // X360 call: DuplicateHandle(-1, -2, -1, &handle, 0, 1, 2). The handle is not
        // pre-cleared (EAThread eathread_pc.cpp `HANDLE hThread, hThreadPseudo = ...`; ARTIST
        // passes &handle at 0x82B42594 with no prior store).
        HANDLE lhThread, lhThreadPseudo = GetCurrentThread();
        const BOOL lbResult = DuplicateHandle(GetCurrentProcess(), lhThreadPseudo, GetCurrentProcess(),
                                              &lhThread, 0, TRUE, DUPLICATE_SAME_ACCESS);
        if (lbResult)
            SetCurrentThreadHandle(lhThread, true);
        return lhThread;
    }

    // 0x82B425D0 -- NO priority remapping on X360 (see header FLAG).
    int GetThreadPriority()
    {
        return ::GetThreadPriority(GetCurrentThread());
    }

    // 0x82B425D8 -- NO priority remapping on X360.
    bool SetThreadPriority(int nPriority)
    {
        return ::SetThreadPriority(GetCurrentThread(), nPriority) != 0;
    }

    // 0x82B42610
    u32 ThreadSleep(const u32* lpuMilliseconds)
    {
        const u32 luMilliseconds = *lpuMilliseconds;
        if (luMilliseconds == kTimeoutImmediate)
            return SwitchToThread();
        return SleepEx(luMilliseconds, TRUE);
    }

    // ARTIST82B42628: biased 32-bit millisecond clock used by absolute deadlines.
    u32 GetThreadTime()
    {
        return ::GetTickCount() + 0x2710u;
    }

    // ---- EA::Thread::Thread (this TU) --------------------------------------

    // sub_82B43EC8 -- the static thread-entry trampoline _beginthreadex jumps to.
    // ARTIST 82B43EC8 is the CRT entry point used by the function-based Begin.
    // Save the signed result in the live record, then capture the CRT exit code
    // before dropping the record reference.
    static unsigned __stdcall RunnableFunctionInternal(void* pArg)
    {
        EAThreadDynamicData* const lpData = static_cast<EAThreadDynamicData*>(pArg);

        // Acquire the fields that Begin published.
        MemoryBarrier();

        RunnableFunction            lpFunction = reinterpret_cast<RunnableFunction>(lpData->mpStartContext[0]);
        void*                       lpContext  = lpData->mpStartContext[1];
        SetCurrentThreadHandle(lpData->mhThreadHandleCopy, false);

        RunnableFunctionUserWrapper lpWrapper  =
            reinterpret_cast<RunnableFunctionUserWrapper>(lpData->mpBeginThreadUserWrapper);

        lpData->mnStatus = Thread::kStatusRunning;

        if (lpWrapper)
            lpData->mnReturnValue = lpWrapper(lpFunction, lpContext);
        else
            lpData->mnReturnValue = lpFunction(lpContext);

        const unsigned int nExitCode = static_cast<unsigned int>(lpData->mnReturnValue);

        SetCurrentThreadHandle(0, false);
        lpData->mnStatus = Thread::kStatusEnded;

        // Release the begin-side refcount (lwarx/stwcx. decrement); free at zero.
        lpData->Release();

        return nExitCode;
    }

    // ARTIST 82B44248 invokes the object wrapper or IRunnable::Run.
    static unsigned __stdcall RunnableObjectInternal(void* pArg)
    {
        EAThreadDynamicData* const pData = static_cast<EAThreadDynamicData*>(pArg);
        MemoryBarrier();
        IRunnable* const pRunnable = static_cast<IRunnable*>(pData->mpStartContext[0]);
        void* const pContext = pData->mpStartContext[1];
        SetCurrentThreadHandle(pData->mhThreadHandleCopy, false);
        pData->mnStatus = Thread::kStatusRunning;
        RunnableClassUserWrapper const pWrapper =
            reinterpret_cast<RunnableClassUserWrapper>(pData->mpBeginThreadUserWrapper);
        if (pWrapper)
            pData->mnReturnValue = pWrapper(pRunnable, pContext);
        else
            pData->mnReturnValue = pRunnable->Run(pContext);

        const unsigned int nExitCode = static_cast<unsigned int>(pData->mnReturnValue);
        SetCurrentThreadHandle(0, false);
        pData->mnStatus = Thread::kStatusEnded;
        pData->Release();
        return nExitCode;
    }

    // 0x82B42DC0 -- single `stw 0,0(this)`: no dynamic-data record attached yet.
    // (Hex-Rays folds this body together with the identically-shaped
    // rw::movie::VideoRenderable::~VideoRenderable; it is the Thread default ctor
    // the JobThread ctor runs on its embedded Thread subobject.)
    Thread::Thread()
    {
        mThreadData.mpData = 0;
    }

    // 0x82B43E88
    Thread::~Thread()
    {
        if (mThreadData.mpData)
            mThreadData.mpData->Release();
    }

    // ARTIST 82B42DD0. EAThread's own shape: a started thread is waited on; an unstarted one
    // is polled until it starts or the deadline passes, then WaitForEnd(timeoutAbsolute) is
    // called again with the default return-value pointer. ARTIST turns that self tail call
    // into a loop (0x82B42E38 `li r29,0` then back to the barrier at 0x82B42E3C).
    // GetThreadTime (0x82B42628) and the one-millisecond ThreadSleep (0x82B42610) are inlined
    // as GetTickCount + 0x2710 and SleepEx(1, TRUE).
    Thread::Status Thread::WaitForEnd(const u32& timeoutAbsolute, intptr_t* pThreadReturnValue)
    {
        MemoryBarrier();

        if (mThreadData.mpData)
        {
            if (mThreadData.mpData->mhThread)
            {
                // The relative timeout: kTimeoutNone and kTimeoutImmediate pass through
                // (0x82B42E60 / 0x82B42E68), any other deadline is measured from now.
                u32 nTimeoutRelative = timeoutAbsolute;
                if (timeoutAbsolute != kTimeoutNone && timeoutAbsolute != kTimeoutImmediate)
                {
                    const u32 nNow = GetThreadTime();
                    nTimeoutRelative = timeoutAbsolute > nNow ? timeoutAbsolute - nNow : 0;
                }
                const DWORD dwResult = ::WaitForSingleObject(mThreadData.mpData->mhThread, nTimeoutRelative);
                if (dwResult == WAIT_TIMEOUT)
                    return kStatusRunning;

                ::CloseHandle(mThreadData.mpData->mhThread);
                mThreadData.mpData->mhThread = 0;
                mThreadData.mpData->mnStatus = kStatusEnded;
            }

            if (pThreadReturnValue)
            {
                MemoryBarrier();
                *pThreadReturnValue = mThreadData.mpData->mnReturnValue;
            }
            return kStatusEnded;
        }
        else
        {
            while ((!mThreadData.mpData || !mThreadData.mpData->mhThread) && (GetThreadTime() < timeoutAbsolute))
            {
                ::SleepEx(1, TRUE);
                MemoryBarrier();
            }
            if (mThreadData.mpData)
                return WaitForEnd(timeoutAbsolute);
        }
        return kStatusNone;
    }

    // 0x82B42EF8
    Thread::Status Thread::GetStatus(intptr_t* pThreadReturnValue)
    {
        MemoryBarrier();
        if (mThreadData.mpData)
        {
            DWORD ldwExitCode;
            if (mThreadData.mpData->mhThread && GetExitCodeThread(mThreadData.mpData->mhThread, &ldwExitCode))
            {
                if (ldwExitCode == STILL_ACTIVE)
                    return kStatusRunning;
                CloseHandle(mThreadData.mpData->mhThread);
                mThreadData.mpData->mhThread = 0;
            }
            if (pThreadReturnValue)
                *pThreadReturnValue = mThreadData.mpData->mnReturnValue;
            mThreadData.mpData->mnStatus = kStatusEnded;
            return kStatusEnded;
        }
        return kStatusNone;
    }

    // 0x82B42FB8
    ThreadId Thread::GetId() const
    {
        EAThreadDynamicData* const lpData = mThreadData.mpData;
        if (lpData)
            return lpData->mhThread;
        return 0;
    }

    // 0x82B42FD8 -- 0x80000000 sentinel when the thread was never started.
    int Thread::GetPriority() const
    {
        EAThreadDynamicData* const lpData = mThreadData.mpData;
        if (lpData)
            return ::GetThreadPriority(lpData->mhThread);
        return static_cast<int>(0x80000000u);
    }

    // 0x82B43000
    void Thread::SetName(const char* pName)
    {
        if (mThreadData.mpData && pName)
        {
            strncpy(mThreadData.mpData->mName, pName, 32);
            mThreadData.mpData->mName[31] = 0;

            if (mThreadData.mpData->mhThread)
            {
                ULONG_PTR lArguments[4];
                lArguments[0] = 0x1000;
                lArguments[1] = reinterpret_cast<ULONG_PTR>(mThreadData.mpData->mName);
                lArguments[2] = static_cast<ULONG_PTR>(mThreadData.mpData->mnThreadId);
                lArguments[3] = 0;
                // ARTIST 0x82B430B8 resumes after the debugger naming exception.
                __try
                {
                    RaiseException(0x406D1388u, 0, 4, lArguments);
                }
                __except (EXCEPTION_CONTINUE_EXECUTION)
                {
                }
            }
        }
    }

    // 0x82B42D98 -- latch once: only sets the global if it is still null.
    void Thread::SetGlobalRunnableFunctionUserWrapper(RunnableFunctionUserWrapper pUserWrapper)
    {
        if (!gpGlobalRunnableFunctionUserWrapper)
            gpGlobalRunnableFunctionUserWrapper = pUserWrapper;
    }

    // 0x82B42D88 -- return the process-wide wrapper loaded by the X360 body.
    RunnableFunctionUserWrapper Thread::GetGlobalRunnableFunctionUserWrapper()
    {
        return gpGlobalRunnableFunctionUserWrapper;
    }

    // ARTIST82B42DB0.
    RunnableClassUserWrapper Thread::GetGlobalRunnableClassUserWrapper()
    {
        return sGlobalRunnableClassUserWrapper;
    }

    // ARTIST82B43F80.
    ThreadId Thread::Begin(RunnableFunction pFunction, void* pContext,
        const ThreadParameters* pParameters, RunnableFunctionUserWrapper pUserWrapper)
    {
        EAThreadDynamicData* const pOld = mThreadData.mpData;
        if (pOld)
            pOld->Release();

        EAThreadDynamicData* const pStorage = AllocateThreadDynamicData();
        if (!pStorage)
        {
            mThreadData.mpData = 0;
            return 0;
        }
        EAThreadDynamicData* const pData = new (pStorage) EAThreadDynamicData;
        mThreadData.mpData = pData;
        pData->AddRef();
        mThreadData.mpData->AddRef();
        mThreadData.mpData->mhThread = 0;
        mThreadData.mpData->mpStartContext[0] = reinterpret_cast<void*>(pFunction);
        mThreadData.mpData->mpStartContext[1] = pContext;
        mThreadData.mpData->mpBeginThreadUserWrapper = reinterpret_cast<void*>(pUserWrapper);

        const unsigned nStackSize = pParameters ? static_cast<unsigned>(pParameters->mnStackSize) : 0;
        const uintptr_t nHandle = _beginthreadex(0, nStackSize, RunnableFunctionInternal,
            mThreadData.mpData, CREATE_SUSPENDED,
            reinterpret_cast<unsigned*>(&mThreadData.mpData->mnThreadId));
        mThreadData.mpData->mhThread = reinterpret_cast<HANDLE>(nHandle);
        if (mThreadData.mpData->mhThread)
        {
            if (pParameters)
                SetName(pParameters->mpName);
            mThreadData.mpData->mhThreadHandleCopy = mThreadData.mpData->mhThread;
            if (pParameters && pParameters->mnPriority != 0 && mThreadData.mpData)
                ::SetThreadPriority(mThreadData.mpData->mhThread, pParameters->mnPriority);

            int nProcessor;
            if (pParameters && pParameters->mnProcessor >= 0)
            {
                nProcessor = pParameters->mnProcessor;
                if (nProcessor == nLastProcessor)
                    ++nLastProcessor;
            }
            else
            {
                nProcessor = giDefaultProcessor;
                if (nProcessor < 0)
                    nProcessor = nLastProcessor.Increment();
            }
            if (mThreadData.mpData)
            {
                if (nProcessor < 0)
                    nProcessor = 0;
                XSetThreadProcessor(mThreadData.mpData->mhThread, static_cast<DWORD>(nProcessor % 6));
            }
            ResumeThread(mThreadData.mpData->mhThread);
            return mThreadData.mpData->mhThread;
        }
        mThreadData.mpData->Release();
        mThreadData.mpData->Release();
        mThreadData.mpData = 0;
        return 0;
    }

    // ARTIST82B442F8.
    ThreadId Thread::Begin(IRunnable* pRunnable, void* pContext,
        const ThreadParameters* pParameters, RunnableClassUserWrapper pUserWrapper)
    {
        EAThreadDynamicData* const pOld = mThreadData.mpData;
        if (pOld)
            pOld->Release();

        EAThreadDynamicData* const pStorage = AllocateThreadDynamicData();
        if (!pStorage)
        {
            mThreadData.mpData = 0;
            return 0;
        }
        EAThreadDynamicData* const pData = new (pStorage) EAThreadDynamicData;
        mThreadData.mpData = pData;
        pData->AddRef();
        mThreadData.mpData->AddRef();
        mThreadData.mpData->mhThread = 0;
        mThreadData.mpData->mpStartContext[0] = pRunnable;
        mThreadData.mpData->mpStartContext[1] = pContext;
        mThreadData.mpData->mpBeginThreadUserWrapper = reinterpret_cast<void*>(pUserWrapper);

        const unsigned nStackSize = pParameters ? static_cast<unsigned>(pParameters->mnStackSize) : 0;
        const uintptr_t nHandle = _beginthreadex(0, nStackSize, RunnableObjectInternal,
            mThreadData.mpData, CREATE_SUSPENDED,
            reinterpret_cast<unsigned*>(&mThreadData.mpData->mnThreadId));
        mThreadData.mpData->mhThread = reinterpret_cast<HANDLE>(nHandle);
        if (mThreadData.mpData->mhThread)
        {
            if (pParameters)
                SetName(pParameters->mpName);
            mThreadData.mpData->mhThreadHandleCopy = mThreadData.mpData->mhThread;
            if (pParameters && pParameters->mnPriority != 0 && mThreadData.mpData)
                ::SetThreadPriority(mThreadData.mpData->mhThread, pParameters->mnPriority);

            int nProcessor;
            if (pParameters && pParameters->mnProcessor >= 0)
            {
                nProcessor = pParameters->mnProcessor;
                if (nProcessor == nLastProcessor)
                    ++nLastProcessor;
            }
            else
            {
                nProcessor = giDefaultProcessor;
                if (nProcessor < 0)
                    nProcessor = nLastProcessor.Increment();
            }
            if (mThreadData.mpData)
            {
                if (nProcessor < 0)
                    nProcessor = 0;
                XSetThreadProcessor(mThreadData.mpData->mhThread, static_cast<DWORD>(nProcessor % 6));
            }
            ResumeThread(mThreadData.mpData->mhThread);
            return mThreadData.mpData->mhThread;
        }
        mThreadData.mpData->Release();
        mThreadData.mpData->Release();
        mThreadData.mpData = 0;
        return 0;
    }

}
}
