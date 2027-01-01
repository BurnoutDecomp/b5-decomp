#include "SDKs/EATech/eajobs/local_backend.h"

#include "eathread/eathread_semaphore.h"
#include "SDKs/EATech/eajobs/jobs.h"               // EA::Jobs::Allocator / GetAllocator (off_8327F280 Free)

#include <xtl.h>  // _InterlockedCompareExchange / _InterlockedExchange (atomic CAS)
#include <cstring>   // std::memcpy (the parameters blob copy)
#include <cstddef>   // offsetof (the uncalled _AssertLayout layout pins)
#include <new>       // placement new (conditional semaphore construction)

// ============================================================================
// SDKs/EATech/eajobs/local_backend.cpp
//
// EA::Jobs::LocalBackend::JobInstance::AutoTryLockEventList ctor/dtor, reconstructed
// store-for-store from the X360 .XEX:
//   AutoTryLockEventList::AutoTryLockEventList @ 0x82BCA658
//   AutoTryLockEventList::~AutoTryLockEventList @ 0x82BC9C68
//
// ctor (@ 0x82BCA658):
//   *this        = pJobInstance        ; stw r4,0(r3)
//   this->locked = false               ; stb r10(=0),4(r3)
//   r11 = &pJobInstance->lock          ; addi r11,r4,0x284
//   if (*r11 != 0) return              ; lwz r9,0(r11) / bnelr  (already held -> bail)
//   // try-CAS the lock 0 -> 1:
//   reservation: old = lock; if (old == 0) lock = 1; observe `old`
//   if (old == 0) this->locked = true  ; the lock was free and we took it
//
// dtor (@ 0x82BC9C68):
//   if (!this->locked) return          ; lbz r11,4(r3) / beqlr
//   // CAS the lock 1 -> 0 (release what we took):
//   reservation: if (lock == 1) lock = 0
//
// XDK interlocked intrinsics emit the native masked-interrupt reservation loops.
//
// Vendor EA code reconstructed in its canonical home.
// ============================================================================

namespace EA
{
namespace Jobs
{
namespace LocalBackend
{
    // =======================================================================
    // EA::Jobs::LocalBackend::JobInstance
    // =======================================================================

    // ARTIST 82BCBB50 releases the event lock after constructing both event lists.
    JobInstance::JobInstance()
        : mStatus(0)
        , mGarbageCollectorLock(0)
        , mEventListLock(0)
    {
        mbHasEventListPlayed[Event::EVENT_WHEN_JOB_BEGIN] = false;
        mbHasEventListPlayed[Event::EVENT_WHEN_JOB_END] = false;
    }

    // ARTIST 82BCB6C8 relies on reverse-order member destruction for the event lists.
    // Clear owns the conditional semaphore teardown.
    JobInstance::~JobInstance()
    {
    }

    // @ 0x82BCAA18 -- (re)initialise the slot from a submitted job.
    void JobInstance::Initialize(const EntryPoint* pParameters, const Param* pArguments)
    {
        // memcpy(this+4, src, 0x2C) -- copy the 44-byte job-parameters blob.
        mParameters = *pParameters;

        // Stamp the start time with the FULL 64-bit performance counter (asm `ld r11,var_30 /
        // std r11,0x30`). The mbHasSemaphore byte (+0x29) only GATES the semaphore-build branch
        // below; it is NOT merged into the timestamp (the Hex-Rays HIDWORD merge was an artifact).
        LARGE_INTEGER lCounter;
        QueryPerformanceCounter(&lCounter);
        mStartTimeStamp = static_cast<u64>(lCounter.QuadPart);

        mExecution.mArgumentWords[0] = pArguments[0].muValue;
        mExecution.mArgumentWords[1] = pArguments[1].muValue;
        mExecution.mArgumentWords[2] = pArguments[2].muValue;
        mExecution.mArgumentWords[3] = pArguments[3].muValue;
        mStatus = 0;
        mGarbageCollectorLock = 1;

        // The completion semaphore starts without permits (0x82BCAA8C).
        if (mParameters.mAllowSleepOn)
            new (Semaphore()) EA::Thread::Semaphore(0);

        mbHasEventListPlayed[Event::EVENT_WHEN_JOB_BEGIN] = false;
        mbHasEventListPlayed[Event::EVENT_WHEN_JOB_END] = false;
        mEventLists[Event::EVENT_WHEN_JOB_BEGIN].Clear();
        mEventLists[Event::EVENT_WHEN_JOB_END].Clear();
    }

    // ARTIST82BCC2F0..82BCC388, absent from the exporter. r3-r6 receive
    // the four saved job arguments; profiling reuses that storage after return.
    void JobInstance::Run()
    {
        PlayEventList(Event::EVENT_WHEN_JOB_BEGIN);
        if (mParameters.mBreakOnEntry) DebugBreak();
        // Both ARTIST timer calls use the same stack slot at +0x50.
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        // ARTIST82BCC324..32C permits event-only jobs with no code entry.
        if (mParameters.mpfnLocalJob)
            mParameters.mpfnLocalJob(Param(mExecution.mArgumentWords[0]), Param(mExecution.mArgumentWords[1]),
                                    Param(mExecution.mArgumentWords[2]), Param(mExecution.mArgumentWords[3]));
        const EA::Thread::ThreadId threadId = EA::Thread::GetThreadId();
        mExecution.mProfile.mThreadId = reinterpret_cast<uintptr_t>(threadId);
        mExecution.mProfile.mBegin = static_cast<u64>(counter.QuadPart);
        QueryPerformanceCounter(&counter);
        mExecution.mProfile.mEnd = static_cast<u64>(counter.QuadPart);
        PlayEventList(Event::EVENT_WHEN_JOB_END);
    }

    // @ 0x82BCA968 -- garbage-collect the slot.
    void JobInstance::Clear()
    {
        // One strong CAS matches the console reservation loop: reservation loss
        // retries internally; either comparison result then proceeds to cleanup.
        volatile long* lpGcLock =
            reinterpret_cast<volatile long*>(&mGarbageCollectorLock);
        _InterlockedCompareExchange(lpGcLock, 0, 1);

        // Destruct the semaphore iff one was built (lbz 0x29 gate).
        if (mParameters.mAllowSleepOn)
            Semaphore()->~Semaphore();

        // Clear the played flags and both event lists.
        mbHasEventListPlayed[Event::EVENT_WHEN_JOB_BEGIN] = false;
        mbHasEventListPlayed[Event::EVENT_WHEN_JOB_END] = false;
        mEventLists[Event::EVENT_WHEN_JOB_BEGIN].Clear();
        mEventLists[Event::EVENT_WHEN_JOB_END].Clear();
    }

    // The "infinite" absolute-timeout sentinel SleepOn hands to Semaphore::Wait. The
    // X360 passes &unk_821823E8; its role is the documented wait-forever deadline
    // (Semaphore::Wait treats -1 / INFINITE as a pass-through), so the sentinel holds
    // the INFINITE value. (The exact rodata bits at 0x821823E8 are not in the export
    // set; the value is grounded by Wait's documented INFINITE pass-through, not
    // invented as an arbitrary timeout.)
    static const u32 KU_INFINITE_TIMEOUT = 0xFFFFFFFFu;

    // @ 0x82BCAAE8 -- wait on then re-post the completion semaphore (if owned).
    void JobInstance::SleepOn()
    {
        if (!mParameters.mAllowSleepOn)
            return;

        EA::Thread::Semaphore* lpSemaphore = Semaphore();
        lpSemaphore->Wait(&EA::Thread::kTimeoutNone);
        lpSemaphore->Post(1);
    }

    // @ 0x82BCBC00 -- run every event in one phase's event-list chain.
    void JobInstance::PlayEventList(Event::When eWhen)
    {
        for (;;)
        {
            AutoTryLockEventList lock(this);
            if (lock.Locked())
            {
                mbHasEventListPlayed[eWhen] = true;
                break;
            }
        }

        Detail::BucketListNode<Event, 16>::Iterator iterator = mEventLists[eWhen].GetIterator();
        while (iterator.Next())
            iterator->Run();
    }

    // ========================================================================
    // EA::Jobs::LocalBackend::LocalBackend
    //
    // All bodies reconstructed store-for-store from the X360 .XEX (addresses on each
    // method). The packed-slot-word atomics (lwarx/ldarx + stdcx./stwcx. under a brief
    // interrupt mask) use the native XDK _InterlockedCompareExchange and
    // _InterlockedCompareExchange64 intrinsics.
    // ========================================================================

    // ARTIST82BCBCB8: exact native fields, including natural alignment before
    // the submission counter after the32worker array ends at594hex.
    static void LocalBackend_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mpJobInstances) == 4), "ARTIST job instances");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mpPriorityQueue) == 8), "ARTIST priority queue");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mNextSlot) == 0xC), "ARTIST allocation cursor");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mNumSlots) == 0x10), "ARTIST job capacity");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mThreads) == 0x14), "ARTIST worker array");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mThreads) + sizeof(((LocalBackend*)0)->mThreads) == 0x594), "ARTIST worker array end");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mSubmissionCounter) == 0x598), "ARTIST submission counter");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mpProfilingCallback) == 0x5A0), "ARTIST profiling callback");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mpProfilingContext) == 0x5A4), "ARTIST profiling context");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mGarbageCollectorCursor) == 0x5A8), "ARTIST garbage collector cursor");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mpEnableProfiling) == 0x5AC), "ARTIST profiling flag");
        CGS_STATIC_ASSERT((offsetof(LocalBackend, mJobThreadSleepTimeoutMS) == 0x5B0), "ARTIST worker sleep timeout");
        CGS_STATIC_ASSERT((sizeof(LocalBackend) == 0x5B8), "ARTIST local scheduler size");
    }

    // @ 0x82BCBCB8
    LocalBackend::LocalBackend(u32 uMaxJobs, bool* pEnableProfiling)
        : mpJobInstances(0)
        , mNextSlot(0)
        , mNumSlots(static_cast<s32>(uMaxJobs))
        , mSubmissionCounter(0)
        , mpProfilingCallback(0)
        , mpProfilingContext(0)
        , mGarbageCollectorCursor(0)
        , mpEnableProfiling(pEnableProfiling)
        , mJobThreadSleepTimeoutMS(1)
    {
        mpJobInstances = new JobInstance[uMaxJobs];
        mpPriorityQueue = new PriorityQueueEntry[uMaxJobs];
    }

    // @ 0x82BCBF38
    LocalBackend::~LocalBackend()
    {
        // (vtable +0x0 was restamped to off_82182500 by the C++ ABI dtor prologue.)
        // Tell every worker to quit and wake it.
        for (int liThread = 0; liThread < KI_NUM_THREADS; ++liThread)
        {
            mThreads[liThread].mbQuit = true;     // stb 1,-0x1F(thread+0x3C) == thread+0x09
            SetEvent(mThreads[liThread].mhEvent);
        }

        // Join them all.
        for (int liThread = 0; liThread < KI_NUM_THREADS; ++liThread)
            mThreads[liThread].WaitForEnd();

        // Final forced garbage-collection pass.
        TryToRunJobInstanceGarbageCollector(1);

        delete[] mpJobInstances;

        delete[] mpPriorityQueue;

        // Destruct the 32 worker threads (reverse order, matching the X360 walk).
        // The typed worker array destructs once through normal C++ lifetime.

        // (The C++ ABI dtor epilogue stamps the Detail::SchedulerBackend base vtable
        // off_82182408 into vtable +0x0 -- the X360's final `stw off_82182408,0(this)`.)
    }

    // The performance counter as one number. ARTIST expands it twice in AddNotReady (0x82BCC050 and 0x82BCC150): the start of the
    // wait lies above the later reading on the stack, which is the order of two temporaries of an inline call, not of two locals.
    // The name is ours, after TicksToSeconds.
    inline u64 GetTicks()
    {
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return static_cast<u64>(counter.QuadPart);
    }

    // @ 0x82BCC010 (vtable +0x28) -- AddNotReady / AddNotReady.
    JobInstanceHandle LocalBackend::AddNotReady(const EntryPoint* pEntryPoint, const Param* pParams)
    {
        const u64 submissionId = mSubmissionCounter.Increment();

        const u64 startTicks = GetTicks();

        int index = mNextSlot + 1;
        for (;;)
        {
            for (; index < mNumSlots; ++index)
            {
                if (mpPriorityQueue[index].IsReclaimed())
                {
                    // Not ready (state 2) until the last prerequisite clears the state bits.
                    PriorityQueueEntry entry;
                    entry.mPacked = submissionId & 0x7FFFFFFFFFFFull;
                    entry.mWords.mHighWord = (entry.mWords.mHighWord & 0x7FFFu)
                        | ((((~static_cast<u32>(static_cast<u8>(pEntryPoint->GetAffinity())) << 8) & 0x3F00u)
                            | 0x8000u | static_cast<u8>(pEntryPoint->GetPriority())) << 15);

                    if (AtomicCompareAndSwap(&mpPriorityQueue[index].mPacked, static_cast<u64>(-1), entry.mPacked))
                    {
                        mpJobInstances[index].Initialize(pEntryPoint, pParams);
                        mNextSlot = index;
                        return JobInstanceHandle(this, static_cast<u16>(index), submissionId);
                    }
                }
            }

            index = 0;
            TryToRunJobInstanceGarbageCollector(0);

            // Twelve seconds (0x82013FB0) without a free slot, and the callback gives up.
            if (TicksToSeconds(GetTicks() - startTicks) >= 12.0f)
            {
                // Read twice, as in WaitOnYieldHelper: ARTIST copies the tested pointer before the call (0x82BCC17C). The
                // PS3 compiler joins the two calls in both functions (0xDADB4C, 0xDA876C).
                if (GetTimeOutCallback() && !GetTimeOutCallback()())
                    return JobInstanceHandle();
            }
        }
    }

    // @ 0x82BC9D88 (vtable +0x30) -- IsDone / IsDone.
    bool LocalBackend::IsDone(JobInstanceHandle hInstance) const
    {
        if (ToJobInstance(hInstance))
        {
            const int index = hInstance.mIndex;
            return mpPriorityQueue[index].IsFree() || mpPriorityQueue[index].IsReclaimed()
                || hInstance.mSubmissionId != mpPriorityQueue[index].SubmissionId();
        }

        return true;
    }

    // @ 0x82BCC1D8 (vtable +0x34) -- AddEvent / AddEvent.
    void LocalBackend::AddEvent(JobInstanceHandle hInstance, const Event& rEvent,
                                  Event::When iWhen)
    {
        JobInstance* const pInstance = ToJobInstance(hInstance);
        if (pInstance)
        {
            const PriorityQueueEntry& rEntry = mpPriorityQueue[hInstance.mIndex];
            while (!rEntry.IsFree() && rEntry.SubmissionId() == hInstance.mSubmissionId
                   && !pInstance->mbHasEventListPlayed[iWhen])
            {
                JobInstance::AutoTryLockEventList lock(pInstance);
                if (lock.Locked())
                {
                    // The job may have finished while the lock was taken.
                    if (!rEntry.IsFree() && rEntry.SubmissionId() == hInstance.mSubmissionId
                        && !pInstance->mbHasEventListPlayed[iWhen])
                    {
                        pInstance->mEventLists[iWhen].Add(rEvent);
                    }
                    else
                    {
                        rEvent.Run();
                    }
                    return;
                }
            }
        }

        rEvent.Run();
    }

    // @ 0x82BCA7B8 (vtable +0x38): increment this instance's prerequisite count
    // and return the event which enables its packed queue word on the final signal.
    Event LocalBackend::AddBarrier(JobInstanceHandle hInstance)
    {
        const u32 index=hInstance.mIndex;
        JobInstance* instance=(hInstance.mSubmissionId==(static_cast<u64>(mpPriorityQueue[index].mPacked)&0x7FFFFFFFFFFFull))
            ? &mpJobInstances[index] : 0;
        u32* location=0;u32 value=0;
        GetEnabler(hInstance,location,value);
        ++instance->mStatus;
        return Event(Event::EVENT_TYPE_WRITE,value,location,&instance->mStatus);
    }

    void LocalBackend::GetEnabler(JobInstanceHandle hInstance, u32*& pLocation, u32& uValue) const
    {
        PriorityQueueEntry& slot = mpPriorityQueue[hInstance.mIndex];
        PriorityQueueEntry enabled = slot;
        enabled.mWords.mHighWord &= 0x1FFFFFFFu;
        uValue = static_cast<u32>(enabled.mPacked >> 32);
        pLocation = &slot.mWords.mHighWord;
    }

    // @ 0x82BCA878 (vtable +0x40), 0 == not sleepable. The leading
    // `(*(*this + 48))(this)` in the asm is THIS object's vtable +0x30 == IsDone.
    int LocalBackend::GetAllowSleepOn(JobInstanceHandle hInstance) const
    {
        if (!IsDone(hInstance))
        {
            const u64 uSubmissionId = hInstance.mSubmissionId;
            const u16 uIndex = hInstance.mIndex;
            const u64 uEntry = mpPriorityQueue[uIndex].mPacked;
            const JobInstance* pInstance =
                (uSubmissionId == (uEntry & 0x7FFFFFFFFFFFull)) ? &mpJobInstances[uIndex] : 0;
            if (pInstance)
                return pInstance->mParameters.GetAllowSleepOn();
        }
        return 0;
    }

    // @ 0x82BCBA80 (vtable +0x3C) -- SleepOn.
    void LocalBackend::SleepOn(JobInstanceHandle hInstance)
    {
        if (!IsDone(hInstance))
        {
            const u64 uSubmissionId = hInstance.mSubmissionId;
            const u16 uIndex = hInstance.mIndex;
            const u64 uEntry = mpPriorityQueue[uIndex].mPacked;
            JobInstance* pInstance =
                (uSubmissionId == (uEntry & 0x7FFFFFFFFFFFull)) ? &mpJobInstances[uIndex] : 0;
            if (pInstance)
            {
                Detail::ReferenceCount* pReferenceCount = pInstance->RefCount();
                // ARTIST 0x82BCBAF4..0x82BCBB38 holds the reference through the wait.
                const bool acquired = pReferenceCount->Increment();
                if (acquired && !IsDone(hInstance))
                    pInstance->SleepOn();
                if (acquired)
                    pReferenceCount->Decrement();
            }
        }
    }

    // ARTIST 82BCC490 (vtable +0x50) searches the typed packed queue.
    bool LocalBackend::RunSingleJob(int iAffinity)
    {
        PriorityQueueEntry affinityFill;
        affinityFill.mPacked = 0;
        affinityFill.mWords.mHighWord = ((~static_cast<u32>(static_cast<u8>(iAffinity))) & 0x3Fu) << 23;

        u64 uBestWord = static_cast<u64>(-1);
        s32 iBest = -1;
        s32 iSlot = 0;
        const s32 iCount = mNumSlots;
        if (iCount > 0)
        {
            PriorityQueueEntry* const pQueue = mpPriorityQueue;
            const PriorityQueueEntry* pScan = pQueue;
            do
            {
                const u64 uWord = pScan->mPacked | affinityFill.mPacked;
                if (uWord < uBestWord)
                {
                    uBestWord = uWord;
                    iBest = iSlot;
                }
                ++iSlot;
                ++pScan;
            } while (iSlot < iCount);

            if (iBest >= 0)
            {
                // Volatile atomic queue word: see the claim in AddNotReady.
                volatile __int64* pEntry = reinterpret_cast<volatile __int64*>(&pQueue[iBest].mPacked);
                // Take one qword snapshot. ARTIST 82BCC514..82BCC540 derives
                // the ready and running high words from this same queue entry.
                PriorityQueueEntry original;
                original.mPacked = static_cast<u64>(*pEntry);
                PriorityQueueEntry running = original;
                PriorityQueueEntry ready = original;
                const u32 uInitialHigh = ready.mWords.mHighWord;
                const u32 uReadyHigh = uInitialHigh & 0x1FFFFFFFu;
                const u32 uJobAffinity = (uInitialHigh >> 23) & 0x3Fu;
                ready.mWords.mHighWord = uReadyHigh;
                running.mWords.mHighWord = uReadyHigh | 0x20000000u;
                if (static_cast<u8>(iAffinity & ~uJobAffinity) != 0)
                {
                    const __int64 iRunning = running.mPacked;
                    const bool bClaimed = static_cast<u64>(_InterlockedCompareExchange64(
                        pEntry, iRunning, ready.mPacked)) == ready.mPacked;

                    if (bClaimed)
                    {
                        JobInstance* lpInstance = &mpJobInstances[iBest];
                        lpInstance->Run();

                        PriorityQueueEntry done = original;
                        done.mWords.mHighWord = uReadyHigh | 0x60000000u;
                        const __int64 iDone = done.mPacked;
                        if (lpInstance->mParameters.mAllowSleepOn)
                        {
                            // Sleep-on jobs: hold a reference, publish DONE, post the
                            // completion permit, then drop the reference.
                            lpInstance->RefCount()->Increment();
                            _InterlockedCompareExchange64(pEntry, iDone, iRunning);
                            if (lpInstance->mParameters.mAllowSleepOn)
                            lpInstance->Semaphore()->Post(1);
                            lpInstance->RefCount()->Decrement();
                        }
                        else if (*mpEnableProfiling)
                        {
                            // Keep the completed record for GC while scheduler profiling is enabled.
                            _InterlockedCompareExchange64(pEntry, iDone, iRunning);
                        }
                        else
                        {
                            // Mark the slot free/done (-1 republish via the running word).
                            _InterlockedCompareExchange64(pEntry, -1, iRunning);
                        }

                        // Wake the workers so they pick up newly-ready / completed work.
                        WakeThreads();
                        return true;
                    }
                }
            }
        }
        return false;
    }

    // @ 0x82BCBE60 (vtable +0x54) -- GetSleepTimeoutMs.
    u32 LocalBackend::GetSleepTimeoutMs()
    {
        return mJobThreadSleepTimeoutMS;
    }

    // @ 0x82BCA910 (vtable +0x1C) -- WakeThreads.
    void LocalBackend::WakeThreads()
    {
        for (int liThread = 0; liThread < KI_NUM_THREADS; ++liThread)
        {
            if (mThreads[liThread].mbStarted)
                SetEvent(mThreads[liThread].mhEvent);
        }
    }

    // ARTIST 82BCA6C0 returns the first available worker's typed handle.
    JobThreadHandle LocalBackend::AddThread(const JobThreadParameters& rParameters)
    {
        for (int index = 0; index < KI_NUM_THREADS; ++index)
        {
            if (!mThreads[index].mbStarted)
            {
                mThreads[index].Start(&rParameters, this);
                return JobThreadHandle(this, static_cast<u32>(index));
            }
        }

        return JobThreadHandle();
    }

    int LocalBackend::GetNumThreads() const
    {
        // ARTIST 0x82BC9D5C starts from all 32 workers and drops each idle one.
        int count = KI_NUM_THREADS;
        for (int index = 0; index < KI_NUM_THREADS; ++index)
            if (!mThreads[index].mbStarted) --count;
        return count;
    }

    int LocalBackend::GetNumJobsInFlight() const
    {
        int count = 0;
        // ARTIST 82BC9D04 tests the signed slot count before counting down.
        const s32 numSlots = mNumSlots;
        if (numSlots > 0)
        {
            const PriorityQueueEntry* slot = mpPriorityQueue;
            u32 remaining = static_cast<u32>(numSlots);
            do
            {
                if (!slot->IsFree() && !slot->IsReclaimed())
                    ++count;
                ++slot;
            } while (--remaining != 0);
        }
        return count;
    }

    // ARTIST82BCBA40: the low word selects a worker; wake it after publishing quit.
    void LocalBackend::RequestEnd(JobThreadHandle hThread)
    {
        JobThread& worker = mThreads[hThread.Handle()];
        worker.mbQuit = true;
        ::SetEvent(worker.mhEvent);
    }

    // ARTIST82BCA738.
    void LocalBackend::WaitForEnd(JobThreadHandle hThread)
    {
        mThreads[hThread.Handle()].WaitForEnd();
    }

    // ARTIST82BC9E20: hidden return buffer precedes this and the handle word.
    JobThreadHandle LocalBackend::GetThreadHandle(u32 uHandle) const
    {
        return JobThreadHandle(const_cast<LocalBackend*>(this), uHandle);
    }

    // ARTIST82BC9E30: zero-extend the worker's native thread HANDLE.
    u64 LocalBackend::GetThreadId(JobThreadHandle hThread) const
    {
        return static_cast<u64>(reinterpret_cast<uintptr_t>(
            mThreads[hThread.Handle()].mThread.GetId()));
    }

    // ARTIST82BCA770: the24-byte structure is returned in the hidden buffer.
    JobThreadParameters LocalBackend::GetThreadParameters(JobThreadHandle hThread) const
    {
        return mThreads[hThread.Handle()].mParameters;
    }

    // @ 0x82BC9CB8 -- GetEnabler.

    // @ 0x82BC9E68 -- SetProfilingCallback.
    void LocalBackend::SetProfilingCallback(ProfilerCallback* pCallback)
    {
        mpProfilingCallback = pCallback;
    }

    // @ 0x82BC9E70 -- SetProfilingContext.
    void LocalBackend::SetProfilingContext(void* pContext)
    {
        mpProfilingContext = pContext;
    }

    // @ 0x82BCBB48 -- FlushProfile.
    void LocalBackend::FlushProfile()
    {
        TryToRunJobInstanceGarbageCollector(1);
    }

    // @ 0x82BCBE68 -- SetJobThreadSleepTimeoutMS.
    void LocalBackend::SetJobThreadSleepTimeoutMS(u32 uTimeoutMS)
    {
        mJobThreadSleepTimeoutMS = uTimeoutMS;
    }

    // The per-slot profiling-metric record harvested by the garbage collector when a
    // profiling callback is installed (X360 init @ 0x82BCB750, harvest @ 0x82BCB938;
    // 0x50 == 80-byte stride from `mulli r10,r25,0x50`). The GC builds a 23-entry stack
    // array and hands the callback a pointer + count. Field NAMES follow each store's
    // role; OFFSETS/SIZES are all asm-grounded and pinned below.
    //
    //   harvest: +0x00 <= instance+0x30 ; +0x08 <= instance+0x40
    //            +0x10 <= instance+0x48 ; +0x18 <= instance+0x38
    //            memcpy(+0x20, instance+0x04, 0x2C)
    //   init   : +0x20=0(byte) +0x30=0x80 +0x34=0x3F +0x38=0 +0x3C=0
    //            +0x40=1 +0x44=0(byte) +0x45=0(byte) +0x48=0
    //
    // The trailing EntryPoint is default-constructed, then assigned on harvest.

    // @ 0x82BCB718 -- TryToRunJobInstanceGarbageCollector.
    void LocalBackend::TryToRunJobInstanceGarbageCollector(int bForce)
    {
        int window = 32;
        if (mNumSlots < 32)
            window = mNumSlots;

        JobMetrics metrics[23];
        int numMetrics = 0;

        int start = mGarbageCollectorCursor;
        if (bForce == 1)
            start = 0;
        mGarbageCollectorCursor = (mGarbageCollectorCursor + window) % mNumSlots;

        int firstFreed = -1;
        int index = start;
        while (index < mNumSlots)
        {
            u64* const pEntry = &mpPriorityQueue[index].mPacked;

            // Take a finished entry (state 3) for the collector (state 4), 0x82BCB7E4-0x82BCB844.
            PriorityQueueEntry original = mpPriorityQueue[index];
            PriorityQueueEntry collecting;
            PriorityQueueEntry done;
            collecting.mPacked = original.mPacked;
            done.mPacked = original.mPacked;
            const u32 slot = original.mWords.mHighWord & 0x1FFFFFFFu;
            collecting.mWords.mHighWord = slot | 0x80000000u;
            done.mWords.mHighWord = slot | 0x60000000u;
            if (AtomicCompareAndSwap(pEntry, done.mPacked, collecting.mPacked))
            {
                if (mpJobInstances[index].mParameters.mAllowSleepOn
                    && !AtomicCompareAndSwap(&mpJobInstances[index].mGarbageCollectorLock, 1, 0))
                {
                    // A sleeper still holds the instance: hand the entry back.
                    AtomicCompareAndSwap(pEntry, collecting.mPacked, done.mPacked);
                    ++index;
                    continue;
                }

                if (mpProfilingCallback)
                {
                    mpJobInstances[index].GetMetrics(metrics[numMetrics]);
                    if (++numMetrics == 23)
                    {
                        mpProfilingCallback(metrics, 23, mpProfilingContext);
                        numMetrics = 0;
                    }
                }

                mpJobInstances[index].Clear();
                if (firstFreed == -1)
                    firstFreed = index;
                AtomicCompareAndSwap(pEntry, *pEntry, static_cast<u64>(-1));

                if (bForce != 1 && index - start > window && firstFreed != -1)
                    break;
            }

            // The end of the queue came before the window was used up: go on from the start.
            if (bForce != 1 && index + 1 == mNumSlots && index - start + 1 < window)
            {
                window -= start;
                start = 0;
                index = 0;
            }
            else
            {
                ++index;
            }
        }

        if (firstFreed != -1)
            mNextSlot = firstFreed - 1;

        if (numMetrics > 0 && mpProfilingCallback)
            mpProfilingCallback(metrics, numMetrics, mpProfilingContext);
    }

}
}
}
