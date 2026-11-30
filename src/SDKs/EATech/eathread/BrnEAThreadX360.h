#pragma once

// X360-faithful EA::Thread facade + parameter-struct layouts for the Burnout 5
// (BURNOUT_X360_ARTIST.XEX) build.
//
// =====================================================================
// FLAG -- COMMITTED-TYPE / VENDOR-SNAPSHOT DIVERGENCE (do NOT silently swap):
// b5-decomp/vendor/EAThread is a *newer* upstream EAThread snapshot whose
// layouts DIFFER from the older variant linked into the X360 binary. The X360
// asm is authoritative here, so this header reconstructs the X360 shapes
// instead of #including the divergent vendor headers. Concrete differences
// proven from the X360 disassembly (per-addr exports under
// .ida-exports/BURNOUT_X360_ARTIST.XEX/):
//
//   * SemaphoreParameters: X360 stores ONLY {mInitialCount@0, mbIntraProcess@4,
//     mName@5}. The X360 ctor never writes an mMaxCount field -- the modern
//     vendor SemaphoreParameters (mInitialCount/mMaxCount/mbIntraProcess/mName)
//     has an extra int the X360 build does not. (0x82B42910)
//   * MutexParameters: X360 *does* copy pName into mName (mbIntraProcess@0,
//     mName@1). The modern vendor MutexParameters ignores both ctor args and
//     only sets mbIntraProcess(true). (0x82B42710)
//   * GetThreadPriority/SetThreadPriority: X360 calls the Win32 primitive on
//     handle -2 with NO kThreadPriorityDefault remapping; the modern vendor
//     remaps. (0x82B425D0 / 0x82B425D8)
//   * ThreadSleep: X360 takes a pointer to a millisecond count and branches
//     SleepEx/SwitchToThread; modern takes a ThreadTime value. (0x82B42610)
//   * AllocateThreadDynamicData/FreeThreadDynamicData: X360 uses a FIXED static
//     pool of 24 EAThreadDynamicData slots (68 bytes each) plus a parallel
//     24-entry lwarx/stwcx. spinlock table; the modern vendor uses an entirely
//     different factory mechanism. (0x82B43CF8 / 0x82B43DD8)
//
// The conductor should decide whether to gate these X360 facts behind an X360
// platform branch in the vendor tree or keep this reconstruction as the X360
// home. This file does NOT modify the committed vendor copies.
// =====================================================================

#include "SDKs/EATech/eathread/eathread_atomic.h"
#include "types.hpp"
#include <cstddef>
#include <xtl.h>   // native HANDLE and OS declarations

namespace EA
{
namespace Thread
{
    // ThreadId under Win32/X360 is a thread HANDLE (void*). The X360 asm treats
    // GetThreadId's result as a raw pointer-sized id.
    typedef void* ThreadId;

    // ---- Parameter PODs (X360 layouts -- see FLAG above) -------------------

    // 0x82B42650: BarrierParameters(int height, bool bIntraProcess, const char* pName)
    // Layout: mnHeight@0 (4B), mbIntraProcess@4 (1B), mName@5 (16B, name[15]=0).
    struct BarrierParameters
    {
        int  mnHeight;        // offset 0
        bool mbIntraProcess;  // offset 4
        char mName[16];       // offset 5

        BarrierParameters(int height = 0, bool bIntraProcess = true, const char* pName = 0);
    };

    // 0x82B42910: SemaphoreParameters(int initialCount, bool bIntraProcess, const char* pName)
    // Layout: mInitialCount@0 (4B), mbIntraProcess@4 (1B), mName@5 (16B).
    // NOTE (FLAG): no mMaxCount on X360.
    struct SemaphoreParameters
    {
        int  mInitialCount;   // offset 0
        bool mbIntraProcess;  // offset 4
        char mName[16];       // offset 5

        SemaphoreParameters(int initialCount = 0, bool bIntraProcess = true, const char* pName = 0);
    };

    // 0x82B42710: MutexParameters(bool bIntraProcess, const char* pName)
    // Layout: mbIntraProcess@0 (1B), mName@1 (16B). X360 copies pName.
    struct MutexParameters
    {
        bool mbIntraProcess;  // offset 0
        char mName[16];       // offset 1

        MutexParameters(bool bIntraProcess = true, const char* pName = 0);
    };

    // 0x82B426B0: ConditionParameters(bool bIntraProcess, const char* pName)
    // Layout: mbIntraProcess@0 (1B), mName@1 (16B). Same shape as MutexParameters.
    struct ConditionParameters
    {
        bool mbIntraProcess;  // offset 0
        char mName[16];       // offset 1

        ConditionParameters(bool bIntraProcess = true, const char* pName = 0);
    };

    // RWMutexParameters(bool bIntraProcess, const char* pName)
    // Layout: mbIntraProcess@0 (1B), mName@1 (16B). Same shape as MutexParameters
    // (EATech DWARF eathread_rwmutex.h:85). RWMutex::Init reads only mbIntraProcess
    // (it builds its two ConditionParameters from it); the X360 build does not call
    // an RWMutexParameters ctor in the recovered RWMutex TU, so this is declared as a
    // plain POD used by RWMutex::Init's signature.
    struct RWMutexParameters
    {
        bool mbIntraProcess;  // offset 0
        char mName[16];       // offset 1

        RWMutexParameters(bool bIntraProcess = true, const char* pName = 0);
    };

    // ---- Thread-dynamic-data pool (X360) -----------------------------------

    // EAThreadDynamicData is the per-thread bookkeeping record. The X360 binary
    // touches a 68-byte (0x44) record. Field meanings below are now grounded by
    // the EA::Thread::Thread object TU (Begin/GetStatus/SetName/~Thread @
    // 0x82B43F80/0x82B42EF8/0x82B43000/0x82B43E88) and the static thread-entry
    // trampoline sub_82B43EC8, cross-checked against the EATech DWARF
    // (eathread_thread.h). The X360 store offsets prove:
    //   +0x00 mhThread           : Win32 thread HANDLE (begin result; status
    //                              checks GetExitCodeThread/CloseHandle target).
    //   +0x08 mnStatus           : kStatusNone/Running/Ended (trampoline sets 1
    //                              then 2; GetStatus stores 2).
    //   +0x0C mnReturnValue      : trampoline stores the runnable's return; GetStatus
    //                              copies it out through its out-param.
    //   +0x10 mpStartContext[0]  : RunnableFunction / IRunnable* (Begin a2).
    //   +0x14 mpStartContext[1]  : user context pointer (Begin a3).
    //   +0x18 mhThreadHandleCopy : copy of mhThread handed to SetCurrentThreadHandle
    //                              inside the trampoline (a1[6]).
    //   +0x1C mpBeginThreadUserWrapper : optional begin-thread user wrapper (Begin a5).
    //   +0x20 mnRefCount         : AtomicInt32 refcount (lwarx/stwcx. inc in Begin,
    //                              dec in ~Thread / Begin-failure / trampoline; freed
    //                              when it reaches 0).
    //   +0x24 mName[32]          : thread name (SetName strncpy's 32 bytes, NUL@+0x43).
    //
    struct EAThreadDynamicData
    {
        EAThreadDynamicData();
        void AddRef();
        void Release();

        HANDLE mhThread;                  // +0x00
        u32    mnThreadId;                // +0x04  OS thread id (_beginthreadex writes it via the
                                          //        ThrdAddr=record+4 out-param @0x82B4409C; SetName reads it back @0x82B43068)
        s32    mnStatus;                  // +0x08
        s32    mnReturnValue;             // +0x0C
        void*  mpStartContext[2];         // +0x10, +0x14
        HANDLE mhThreadHandleCopy;        // +0x18
        void*  mpBeginThreadUserWrapper;  // +0x1C
        EA::Thread::AtomicInt32 mnRefCount; // +0x20
        char   mName[32];                 // +0x24..0x43
    };

    CGS_STATIC_ASSERT((sizeof(EAThreadDynamicData) == 0x44), "ARTIST thread record stride");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mnThreadId) == 4), "ARTIST OS thread id");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mnStatus) == 8), "ARTIST thread status");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mnReturnValue) == 0xC), "ARTIST thread return");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mpStartContext) == 0x10), "ARTIST thread entry arguments");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mhThreadHandleCopy) == 0x18), "ARTIST copied thread handle");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mpBeginThreadUserWrapper) == 0x1C), "ARTIST thread wrapper");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mnRefCount) == 0x20), "ARTIST thread references");
    CGS_STATIC_ASSERT((offsetof(EAThreadDynamicData, mName) == 0x24), "ARTIST thread name");

    // X360: 24 statically-allocated EAThreadDynamicData slots guarded by a
    // parallel 24-entry busy-flag table (one int per slot, claimed via
    // lwarx/stwcx. emitted by the native XDK interlocked intrinsics).
    const s32 KI_THREAD_DYNAMIC_DATA_COUNT = 24;

    // 0x82B43CF8
    // Callers construct the returned storage before accessing the record.
    EAThreadDynamicData* AllocateThreadDynamicData();
    // 0x82B43DD8
    void                 FreeThreadDynamicData(EAThreadDynamicData* pData);

    // ---- Facade ------------------------------------------------------------

    // 0x82B424C8: caches the current thread's HANDLE in module TLS and registers
    // it in the dynamic-thread-handle table when it was duplicated for us.
    void     SetCurrentThreadHandle(HANDLE hThread, bool bDynamic);
    // 0x82B42560
    ThreadId GetThreadId();
    // 0x82B425D0
    int      GetThreadPriority();
    // 0x82B425D8
    bool     SetThreadPriority(int nPriority);
    // 0x82B42610: a1 points at a millisecond count; 0 -> yield, else SleepEx.
    u32      ThreadSleep(const u32* lpuMilliseconds);
    // 0x82B42628: GetTickCount()+10000, with native 32-bit wrap.
    u32      GetThreadTime();

    // ---- Futex (X360 fast user-space mutex) --------------------------------

    // EA::Thread::Futex -- the EAThread fast lock. On the X360 (and every Microsoft
    // platform) the EATHREAD_MANUAL_FUTEX_ENABLED path is OFF, so Futex is simply a
    // CRITICAL_SECTION wrapper: the ctor RtlInitializeCriticalSection's an embedded
    // critical section, Lock()=RtlEnterCriticalSection, Unlock()=RtlLeaveCriticalSection,
    // TryLock()=RtlTryEnterCriticalSection, and the dtor RtlDeleteCriticalSection's it.
    //
    // The X360 .XEX proves this exact shape at the EA::Jobs::JobScheduler call sites:
    //   JobScheduler::JobScheduler @ 0x82BC9AA0 -> RtlInitializeCriticalSection(this+8)
    //   JobScheduler::AddThread    @ 0x82BCA5F8 -> RtlEnterCriticalSection(this+8) ...
    //                                              RtlLeaveCriticalSection(this+8)
    // i.e. the scheduler's mLock Futex lives at +0x08 and occupies the +0x08..+0x28
    // span on the 32-bit X360 image (mEnableProfiling is the next member at +0x28).
    //
    // This is the PROJECT home for EA::Thread::Futex. It must NOT pull the divergent
    // vendor eathread/eathread_futex.h (that header transitively defines a different
    // EA::Thread::MutexParameters than the X360-faithful one above, a C2011 collision).
    // The native CRITICAL_SECTION occupies the 32-byte EAThread platform span;
    // EAThread's Microsoft Futex path defines its hot lock methods inline.
    // ARTIST FileHandle::Read calls the XDK primitives directly at 0x8264AF0C and 0x8264AF30.
    class Futex
    {
    public:
        enum Result
        {
            kResultTimeout = -2
        };

        Futex();

        // RtlDeleteCriticalSection(&mCRITICAL_SECTION).
        ~Futex();

        // RtlTryEnterCriticalSection -- true if the lock was acquired.
        bool TryLock();

        // RtlEnterCriticalSection.
        void Lock();

        // RtlLeaveCriticalSection.
        void Unlock();

    private:
        // EAThread's Microsoft native declaration is four uint64_t words.
        // ARTIST BaseFile requires this8-byte alignment at its+56 lock.
        u64 mCRITICAL_SECTION[4];

        // Not copyable (the embedded critical section is not copyable).
        Futex(const Futex&);
        Futex& operator=(const Futex&);
    };

    inline Futex::Futex()
    {
        // ARTIST JobScheduler construction at 0x82BC9AB8 calls this XDK primitive directly.
        InitializeCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mCRITICAL_SECTION));
    }

    inline Futex::~Futex()
    {
        DeleteCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mCRITICAL_SECTION));
    }

    inline bool Futex::TryLock()
    {
        return TryEnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mCRITICAL_SECTION)) != 0;
    }

    inline void Futex::Lock()
    {
        EnterCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mCRITICAL_SECTION));
    }

    inline void Futex::Unlock()
    {
        LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION*>(mCRITICAL_SECTION));
    }

    CGS_STATIC_ASSERT((sizeof(Futex) == 32), "ARTIST Futex platform span");
    CGS_STATIC_ASSERT((__alignof(Futex) == 8), "ARTIST Futex native alignment");

    // ---- IRunnable + RunnableFunction (EATech DWARF eathread_thread.h) ------

    // A thread body can be either a free function (RunnableFunction) or an
    // IRunnable instance. The X360 trampoline (sub_82B43EC8) calls the stored
    // wrapper if present, else dispatches the raw function pointer.
    struct IRunnable
    {
        // Polymorphic base destructor, header-inline as in EAThread's
        // eathread_thread.h (`virtual ~IRunnable() { }`): ARTIST's
        // JobThread::~JobThread 0x82BC9EA8..0x82BC9EB0 inlines it as the bare
        // IRunnable vtable store (off_821823FC); the scalar deleting destructor
        // 0x82BC9930 is the COMDAT the compiler emits beside the vtable.
        virtual ~IRunnable() {}
        virtual intptr_t Run(void* pContext = 0) = 0;
    };

    // intptr_t RunnableFunction(void* pContext);
    typedef intptr_t (*RunnableFunction)(void* pContext);

    // The two optional global user-wrappers the trampoline can route through.
    typedef intptr_t (*RunnableFunctionUserWrapper)(RunnableFunction pFunction, void* pContext);
    typedef intptr_t (*RunnableClassUserWrapper)(IRunnable* pRunnable, void* pContext);
    extern RunnableClassUserWrapper sGlobalRunnableClassUserWrapper;

    // 0x82B42D58: ThreadParameters POD (EATech DWARF eathread_thread.h:404).
    // Only mnStackSize/mnPriority/mnProcessor/mpName are read by Begin (a4[1],
    // a4[2], a4[3], a4[5]); the X360 build threads them through unchanged.
    //
    // X360 default-ctor store order (@ 0x82B42D58):
    //   +0x0C mnProcessor = -1                (li r9,-1;            stw 0xC)
    //   +0x14 mpName      = &unk_821473E3      (lis/addi r10;       stw 0x14)
    //   +0x00 mpStack     = 0                  (stw r11(=0),0)
    //   +0x04 mnStackSize = 0                  (stw r11,4)
    //   +0x08 mnPriority  = 0                  (stw r11,8)
    //   +0x10 mbSuspended = 0                  (stb r11,0x10)
    // The mpName store targets a fixed pooled string constant at the unaligned
    // .rodata address 0x821473E3 -- the EA SDK empty-name literal "" (an odd,
    // char-pool-only address; the trailing-NUL slot of the string pool). The
    // X360 ctor therefore initializes mpName to a non-null pointer-to-"" rather
    // than to NULL.
    struct ThreadParameters
    {
        void*       mpStack;        // a4[0]
        size_t      mnStackSize;    // a4[1]  (-> _beginthreadex StackSize)
        int         mnPriority;     // a4[2]  (-> SetThreadPriority if nonzero)
        int         mnProcessor;    // a4[3]  (-> XSetThreadProcessor)
        bool        mbSuspended;    // a4[4]
        const char* mpName;         // a4[5]  (-> Thread::SetName)

        // Defined out-of-line in BrnEAThreadX360.cpp (the X360 ctor @ 0x82B42D58
        // is a real, called out-of-line function -- 12 call sites).
        ThreadParameters();
    };

    // ---- The Thread object (this TU) ---------------------------------------

    // EAThreadData is the single-pointer wrapper that is the Thread object's
    // only data member: mpData -> EAThreadDynamicData (or null when unstarted).
    struct EAThreadData
    {
        EAThreadDynamicData* mpData;
    };

    // EA::Thread::Thread -- the thread handle object. Its sole instance member
    // is mThreadData.mpData (== *this as an EAThreadDynamicData** in the asm,
    // which dereferences r3 at offset 0 to reach mpData).
    //
    // Recovered functions (X360 addrs):
    //   ~Thread                            0x82B43E88
    //   GetStatus                          0x82B42EF8
    //   SetGlobalRunnableFunctionUserWrapper 0x82B42D98
    //   GetId                              0x82B42FB8
    //   GetPriority                        0x82B42FD8
    //   SetName                            0x82B43000
    //   Begin                              0x82B43F80
    class Thread
    {
    public:
        // Status (EATech DWARF eathread_thread.h:364).
        enum Status
        {
            kStatusNone    = 0,
            kStatusRunning = 1,
            kStatusEnded   = 2
        };

        // @ 0x82B42DC0 -- default ctor: start with no attached dynamic-data record
        // (mThreadData.mpData = 0). The X360 body is a single `stw 0,0(this)`; it is
        // the construction JobThread runs on its embedded Thread subobject at +0xC.
        Thread();

        ~Thread();

        // ARTIST82B42DD0: absolute32-bit deadline first, optional return output second.
        Status WaitForEnd(const u32& timeoutAbsolute, intptr_t* pThreadReturnValue = 0);

        // Start a thread running pFunction(pContext), per pParameters. Returns
        // the new thread's HANDLE (ThreadId) or 0 on failure. (0x82B43F80)
        // The user-wrapper defaults are EAThread's own (eathread_thread.h:501/:520): a
        // caller that omits the wrapper calls GetGlobalRunnable*UserWrapper() at the call
        // site, as ARTIST's callers do (rw::core::filesys::Device::Start bl 0x82B42D88).
        ThreadId Begin(RunnableFunction       pFunction,
                       void*                   pContext     = 0,
                       const ThreadParameters* pParameters  = 0,
                       RunnableFunctionUserWrapper pUserWrapper = GetGlobalRunnableFunctionUserWrapper());

        // ARTIST82B442F8: the distinct IRunnable path uses its class entry trampoline.
        ThreadId Begin(IRunnable* pRunnable, void* pContext = 0,
                       const ThreadParameters* pParameters = 0,
                       RunnableClassUserWrapper pUserWrapper = GetGlobalRunnableClassUserWrapper());

        // Poll thread status; optionally writes the return value out. (0x82B42EF8)
        Status GetStatus(intptr_t* pThreadReturnValue = 0);

        // (0x82B42FB8) thread id or 0 if unstarted.
        ThreadId GetId() const;

        // (0x82B42FD8) Win32 priority, or 0x80000000 if unstarted.
        int GetPriority() const;

        // (0x82B43000) set the OS-visible thread name (and raise the VS
        // SetThreadName debugger exception on the X360 build).
        void SetName(const char* pName);

        // (0x82B42D98) latch the process-wide function user-wrapper once.
        static void SetGlobalRunnableFunctionUserWrapper(RunnableFunctionUserWrapper pUserWrapper);

        // (0x82B42D88) read back the process-wide function user-wrapper (the global
        // sGlobalRunnableFunctionUserWrapper). Begin's default 5th argument; rw::core::
        // filesys::Device::Start passes its result explicitly. Declared here (the Thread
        // home); the out-of-line body lives with the other Thread statics.
        static RunnableFunctionUserWrapper GetGlobalRunnableFunctionUserWrapper();

        // ARTIST82B42DB0: separate class-wrapper global at8324FF04.
        static RunnableClassUserWrapper GetGlobalRunnableClassUserWrapper();

    protected:
        EAThreadData mThreadData;
    };
}
}
