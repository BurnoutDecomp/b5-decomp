#ifndef EA_JOBS_LOCAL_BACKEND_H
#define EA_JOBS_LOCAL_BACKEND_H

#include "types.hpp"

#include "SDKs/EATech/eajobs/jobs.h"         // GetAllocator (the class allocation operators)
#include "SDKs/EATech/eajobs/event.h"        // EA::Jobs::Event + Detail::BucketListNode<Event,16>
#include "SDKs/EATech/eajobs/job_types.h"    // EA::Jobs::JobInstanceHandle / JobPriority / JobAffinity / Detail::SchedulerBackend
#include "SDKs/EATech/eajobs/entry_point.h"  // EA::Jobs::EntryPoint (AddNotReady entry argument)
#include "SDKs/EATech/eajobs/reference_count.h" // EA::Jobs::Detail::ReferenceCount (the +0x270 word)
#include "SDKs/EATech/eajobs/job_thread.h"   // EA::Jobs::LocalBackend::JobThread (32 embedded worker threads)
#include "SDKs/EATech/eajobs/job_thread_handle.h" // EA::Jobs::JobThreadHandle (AddThread / GetThreadHandle out-struct)
#include "SDKs/EATech/eajobs/profiling.h"
#include "eathread/eathread_semaphore.h" // Native EAThread semaphore (conditional member).

// SDKs/EATech/eajobs/local_backend.h
//
// EA::Jobs::LocalBackend::JobInstance -- one slot in the LocalBackend scheduler's
// job-instance table: the per-submission state (entry point + arguments + start
// timestamp), the per-phase begin/end event lists, an optional completion
// semaphore, and the two spinlocks (a garbage-collector reservation word and the
// event-list try-lock word). Plus the nested AutoTryLockEventList RAII helper.
//
// Reconstructed store-for-store from the X360 .XEX:
//   JobInstance::JobInstance              @ 0x82BCBB50
//   JobInstance::~JobInstance             @ 0x82BCB6C8
//   JobInstance::`vector deleting dtor'   @ 0x82BCBE70
//   JobInstance::Initialize               @ 0x82BCAA18
//   JobInstance::Clear                    @ 0x82BCA968
//   JobInstance::SleepOn                  @ 0x82BCAAE8
//   JobInstance::PlayEventList            @ 0x82BCBC00
//   AutoTryLockEventList()                @ 0x82BCA658
//   ~AutoTryLockEventList()               @ 0x82BC9C68
//
// X360 LAYOUT (sizeof 0x290 == 656, the 0x290 element stride in the vector deleting
// destructor's `mulli r10,r11,0x290`):
//   +0x000 mStatus            (u32)                       -- stw 0,0(this)
//   +0x004 mParameters        (44-byte job params blob)   -- memcpy(this+4, src, 0x2C)
//          within mParameters: +0x10 priority(=128 default), +0x14 affinity(=63 default),
//          +0x25 the "has semaphore" flag (lbz 0x29(this) gates the semaphore).
//   +0x030 mStartTimeStamp    (u64; full QueryPerformanceCounter timestamp)
//   +0x038 mExecution        (four arguments, then thread/begin/end qwords)
//   +0x050 mEventLists[2]     (Detail::BucketListNode<Event,16>, 272B each: begin/end)
//   +0x270 mGarbageCollectorLock (u32 reservation word)
//   +0x274 mSemaphore         (EA::Thread::Semaphore, 16B; constructed only if flag set)
//   +0x284 mEventListLock     (EAThread atomic try-lock word)
//   +0x288 mbHasEventListPlayed (one bool per Event::When)
//
// Vendor EA code reconstructed in its canonical home.

namespace EA
{
namespace Jobs
{
    // ARTIST 82BC9CB8..F0 and 82BC9D18..30 access the same eight-byte entry
    // as a packed qword and as its native big-endian high control word.
    union PriorityQueueEntry
    {
        struct Words
        {
            u32 mHighWord;
            u32 mLowWord;
        };

        u64 mPacked;
        Words mWords;

        // A new queue starts with every entry unused (0x82BCBE2C).
        PriorityQueueEntry() : mPacked(static_cast<u64>(-1)) {}

        static void* operator new[](size_t size) throw()
        {
            return EA::Jobs::GetAllocator()->Alloc(size, "EA::Jobs::PriorityQueueEntry", 0, 128, 0);
        }
        static void operator delete[](void* p)
        {
            if (p)
                EA::Jobs::GetAllocator()->Free(p, 0);
        }

        bool IsFree() const { return (mWords.mHighWord & 0xE0000000u) == 0x60000000u; }
        u64 SubmissionId() const { return mPacked & 0x7FFFFFFFFFFFull; }
        bool IsReclaimed() const { return mPacked == static_cast<u64>(-1); }
    };
    CGS_STATIC_ASSERT(sizeof(PriorityQueueEntry) == 8, "ARTIST priority-queue entry stride");
    CGS_STATIC_ASSERT(__alignof(PriorityQueueEntry) == 8, "ARTIST priority-queue entry alignment");

namespace LocalBackend
{
    // ARTIST Initialize copies a complete EntryPoint (44 bytes on X360).
    // Typed native assignment preserves its wider function pointer.
    typedef EntryPoint JobInstanceParameters;

    // EA::Jobs::LocalBackend::JobInstance -- one scheduler slot (see header banner).
    struct JobInstance
    {
        // event.h:When -- 2 phases (begin/end), so 2 event-list nodes.
        enum { KI_NUM_EVENT_LISTS = Event::EVENT_WHEN_NUM };

        // @ 0x82BCBB50 -- zero the slot, default the parameters (priority 128, affinity
        // 63, flags24 1), construct the two empty begin/end event lists, release the
        // garbage-collector reservation word and the event-list lock, and clear the
        // begin/end "played" flags. Does NOT construct the semaphore.
        JobInstance();

        // @ 0x82BCB6C8 -- tear down both event lists (free their overflow chains and
        // null mNext/mSize). Does NOT touch the (conditionally-built) semaphore.
        ~JobInstance();

        static void* operator new[](size_t size) throw()
        {
            return EA::Jobs::GetAllocator()->Alloc(size, "EA::Jobs::LocalBackend::JobInstance", 1, 16, 0);
        }
        static void operator delete(void* p)
        {
            if (p)
                EA::Jobs::GetAllocator()->Free(p, 0);
        }
        static void operator delete[](void* p)
        {
            if (p)
                EA::Jobs::GetAllocator()->Free(p, 0);
        }

        // @ 0x82BCAA18 -- copy the entry point, full submission timestamp and four
        // arguments, mark live, build the optional semaphore, reset phase lists.
        void Initialize(const EntryPoint* pParameters, const Param* pArguments);

        // @ 0x82BCA968 -- garbage-collect this slot: spin to take the GC reservation
        // word (CAS 1 -> 0), destruct the semaphore iff present, clear the played
        // flags, and reset both event lists.
        void Clear();

        // Run the submitted job: play the begin events, invoke the job code, play the
        // end events. (LocalBackend::RunSingleJob @ 0x82BCC490 calls it once a slot
        // is claimed; the body lives in the out-of-group JobInstance object TU --
        // declared here so RunSingleJob links.)
        void Run();

        // @ 0x82BCAAE8 -- if this slot owns a semaphore, wait one permit on it then
        // immediately post one back (a wait-for-then-release of the completion gate).
        void SleepOn();

        // @ 0x82BCBC00 -- run every event in one phase's event-list chain. Spins to
        // take the event-list try-lock, marks the phase's "played" flag, releases the
        // lock, then walks the bucket chain calling Event::Run on each entry.
        //   eWhen : which phase (begin/end) of THIS instance to play.
        void PlayEventList(Event::When eWhen);

        // DecFIGS 0xDA2B08, inlined at ARTIST 0x82BCB938.
        void GetMetrics(JobMetrics& rMetrics) const
        {
            rMetrics.threadId = mExecution.mProfile.mThreadId;
            rMetrics.ticksAtSubmission = mStartTimeStamp;
            rMetrics.ticksAtBegin = mExecution.mProfile.mBegin;
            rMetrics.ticksAtEnd = mExecution.mProfile.mEnd;
            rMetrics.entryPoint = mParameters;
        }

        u32                              mStatus;                // +0x000
        JobInstanceParameters            mParameters;            // +0x004 (0x2C)
        u64                              mStartTimeStamp;        // +0x030
        // ARTIST Run82BCC2F0 consumes four arguments, then overlays their
        // storage with thread/start/end profiling qwords. Native arguments
        // retain full pointers. Initialize starts the argument member lifetime.
        union ExecutionData {
            u32 mArgumentWords[4];
            struct ProfileData { u64 mThreadId, mBegin, mEnd; } mProfile;
        } mExecution;
        Detail::BucketListNode<Event, 16> mEventLists[KI_NUM_EVENT_LISTS]; // +0x050 (2 * 0x110)
        u32                              mGarbageCollectorLock;  // +0x270
        // The semaphore lives at +0x274 but is built only when mbHasSemaphore is set
        // (the X360 never default-constructs it). Raw, suitably aligned storage that
        // the methods placement-construct / -destruct under the flag -- matching the
        // binary, which adds no construction the parameters don't ask for.
        union
        {
            u8                           mSemaphoreStorage[sizeof(EA::Thread::Semaphore)]; // +0x274 (0x10)
            u32                          mSemaphoreAlign;
        };
        EA::Thread::AtomicUint32          mEventListLock;         // +0x284
        bool                             mbHasEventListPlayed[KI_NUM_EVENT_LISTS]; // +0x288, indexed by Event::When (0x82BCBC48)

        // Reach the conditionally-built semaphore by name (no raw cast off `this`).
        EA::Thread::Semaphore* Semaphore()
        {
            return reinterpret_cast<EA::Thread::Semaphore*>(mSemaphoreStorage);
        }

        // The +0x270 word doubles as a Detail::ReferenceCount: SleepOn / RunSingleJob /
        // the garbage collector take a live-reference on the slot (Increment/Decrement)
        // around running it, exactly as the X360 dispatches ReferenceCount on &this+0x270.
        // Reached by name (same storage as mGarbageCollectorLock; no raw cast off `this`).
        Detail::ReferenceCount* RefCount()
        {
            return reinterpret_cast<Detail::ReferenceCount*>(&mGarbageCollectorLock);
        }

        // EA::Jobs::LocalBackend::JobInstance::AutoTryLockEventList -- RAII try-lock
        // guard over the enclosing JobInstance's mEventListLock. X360 layout
        // (ctor store offsets @ 0x82BCA658):
        //   +0x0 mpJobInstance (JobInstance*) -- stw r4,0(r3)
        //   +0x4 mbLocked      (bool)         -- stb r10,4(r3)
        class AutoTryLockEventList
        {
        public:
            // @ 0x82BCA658 -- try to take pJobInstance's event-list lock. If the
            // lock word is already non-zero, give up immediately (mbLocked stays
            // false); otherwise CAS it 0 -> 1 and record success in mbLocked.
            AutoTryLockEventList(JobInstance* pJobInstance)
                : mpJobInstance(pJobInstance)
                , mbLocked(false)
            {
                EA::Thread::AtomicUint32& rLock = pJobInstance->mEventListLock;

                // No reservation while the lock already reads taken (0x82BCA668).
                if (rLock.GetValue() != 0u)
                    return;

                if (rLock.SetValueConditional(1, 0))
                    mbLocked = true;
            }

            // @ 0x82BC9C68 -- release the lock (CAS 1 -> 0) only if we took it.
            ~AutoTryLockEventList()
            {
                if (!mbLocked)
                    return;

                mpJobInstance->mEventListLock.SetValueConditional(0, 1);
            }

            // PlayEventList breaks its spin once the lock was actually won.
            bool Locked() const { return mbLocked; }

        private:
            JobInstance* mpJobInstance; // +0x0
            bool         mbLocked;      // +0x4

            AutoTryLockEventList(const AutoTryLockEventList&);
            AutoTryLockEventList& operator=(const AutoTryLockEventList&);
        };

    private:
        JobInstance(const JobInstance&);
        JobInstance& operator=(const JobInstance&);
    };

    CGS_STATIC_ASSERT((sizeof(Param) == 4), "ARTIST job argument word");
    CGS_STATIC_ASSERT((sizeof(JobInstance::ExecutionData) == 0x18), "ARTIST argument/profile overlay");
    CGS_STATIC_ASSERT((offsetof(JobInstance, mExecution) == 0x38), "ARTIST saved arguments");
    CGS_STATIC_ASSERT((offsetof(JobInstance, mEventLists) == 0x50), "ARTIST job event lists");
    CGS_STATIC_ASSERT((offsetof(JobInstance, mGarbageCollectorLock) == 0x270), "ARTIST job reference count");
    CGS_STATIC_ASSERT((offsetof(JobInstance, mSemaphoreStorage) == 0x274), "ARTIST completion semaphore");
    CGS_STATIC_ASSERT((offsetof(JobInstance, mEventListLock) == 0x284), "ARTIST event lock");
    CGS_STATIC_ASSERT((sizeof(JobInstance) == 0x290), "ARTIST job instance stride");

    // ========================================================================
    // EA::Jobs::LocalBackend::LocalBackend -- the local (single-process) scheduler
    // backend. It owns a fixed pool of 32 worker JobThreads, a heap-allocated table
    // of JobInstance slots and a parallel priority-queue of 64-bit slot words, and
    // it implements the abstract Detail::SchedulerBackend the JobScheduler / handles
    // dispatch into (create-not-ready / is-complete / submit-event / barrier /
    // sleep-on) plus the JobThread worker entry points (execute-ready / sleep-timeout).
    //
    // X360 LAYOUT (ctor store offsets @ 0x82BCBCB8; dtor restores SchedulerBackend
    // vtable off_82182408 at +0x0 on the way out):
    //   +0x000 vtable                       (off_82182500 -- combined LocalBackend vtable)
    //   +0x004 mpJobInstances               (JobInstance*, mNumSlots elements, 0x290 stride)
    //   +0x008 mpPriorityQueue              (mNumSlots packed slot entries)
    //   +0x00C mNextSlot                    (s32 round-robin allocation cursor)
    //   +0x010 mNumSlots                    (s32 capacity; ctor arg a2)
    //   +0x014 mThreads[32]                 (JobThread, 0x2C stride; +0x14..+0x594)
    //   +0x598 mSubmissionCounter           (u64 monotonically-rising submission-id source)
    //   +0x5A0 mpProfilingCallback          (profiling metrics sink; 0 == disabled)
    //   +0x5A4 mpProfilingContext           (user context handed to the callback)
    //   +0x5A8 mGarbageCollectorCursor      (s32 round-robin GC scan cursor)
    //   +0x5AC mpEnableProfiling        (ctor arg a3; scheduler profiling-enable flag)
    //   +0x5B0 mJobThreadSleepTimeoutMS     (u32; ctor default 1)
    //
    // The packed priority-queue word (u64 per slot):
    //   low  47 bits : the submission id            (& 0x7FFFFFFFFFFF)
    //   bits 47..    : state tag in the top 3 bits of the HIGH word (0x60000000 == free/done)
    //   plus the priority/affinity/index bitfields AddNotReady builds in.
    // -1 (all ones) marks a never-used / reclaimed slot.
    //
    // VTABLE: the X360 stamps a SINGLE combined vtable (off_82182500) at +0x0 -- the
    // Detail::SchedulerBackend vtable (slots +0x28 AddNotReady / +0x30
    // IsDone / +0x34 AddEvent / +0x38 AddBarrier / +0x3C SleepOn), including
    // the worker slots (+0x50 RunSingleJob / +0x54 GetSleepTimeoutMs)
    // and wake hook (+0x1C WakeThreads). The dtor restores the base vtable
    // off_82182408 on the way out, proving LocalBackend IS a concrete SchedulerBackend
    // -- so it overrides every pure virtual (no second base, ONE vptr at +0x0). The
    // worker entry points override the same SchedulerBackend interface.
    //
    // Vendor EA code reconstructed in its canonical home.
    class LocalBackend : public Detail::SchedulerBackend
    {
    public:
        enum { KI_NUM_THREADS = 32 };

        // The "free / completed" state tag (top 3 bits of the slot word's HIGH word).
        // X360: `lis r8,0x6000` compared against `clrrwi r9,r9,29` (top-3-bits mask).
        static const u64 KU_SLOT_STATE_MASK = 0xE000000000000000ull;
        static const u64 KU_SLOT_STATE_FREE = 0x6000000000000000ull;

        // @ 0x82BCBCB8 -- bring the backend up: stamp the vtable, default the cursors,
        // construct the 32 idle worker threads, release the submission counter, default
        // the profiling/sleep fields (profiling flag pointer kept), then allocate + construct the
        // JobInstance table (uMaxJobs slots) and the parallel priority-queue (all -1).
        LocalBackend(u32 uMaxJobs, bool* pEnableProfiling);

        // @ 0x82BCBF38 -- tear the backend down: tell every worker to quit + wake it,
        // join them all, run a final garbage-collection pass, free the instance table
        // and the priority queue, destruct the worker threads, restore the base vtable.
        virtual ~LocalBackend();

        // The deleting destructor 0x82BCC420 frees through the Jobs allocator, null-testing the
        // pointer after the delete-flag test (0x82BCC448): the EA::Jobs class operator delete,
        // as JobScheduler and Job declare it (DWARF job_scheduler.h:40 / job.h:38).
        static void* operator new(size_t size) throw()
        {
            return EA::Jobs::GetAllocator()->Alloc(size, "EA::Jobs::LocalBackend::LocalBackend", 1, 16, 0);
        }
        static void operator delete(void* p)
        {
            if (p)
                EA::Jobs::GetAllocator()->Free(p, 0);
        }

        // -- Detail::SchedulerBackend overrides (vtable +0x28/+0x30/+0x34/+0x38/+0x3C) --

        // @ 0x82BCC010 (vtable +0x28) AddNotReady: claim a free queue slot for
        // a freshly-submitted job, Initialize its JobInstance, and write the new
        // JobInstanceHandle (submission id / backend / index) into pOutHandle. If no slot
        // frees within the ~12s watchdog budget and the global abort predicate fires,
        // writes a null handle instead.
        virtual JobInstanceHandle AddNotReady(const EntryPoint* pEntryPoint, const Param* pParams);

        // @ 0x82BC9D88 (vtable +0x30) IsDone: nonzero if the slot hInstance names
        // is free/done, reclaimed (-1), or no longer holds this submission.
        //
        // bool: Job::IsDone 0x82BCA33C tail-calls it; WaitOn tests r3 with `clrlwi.`.
        virtual bool IsDone(JobInstanceHandle hInstance) const;

        // @ 0x82BCC1D8 (vtable +0x34) AddEvent: register rEvent on phase eWhen of the
        // slot hInstance names. If the slot is still live and the phase has NOT played,
        // append the event to that phase's list (under the slot's event-list try-lock);
        // otherwise run the event immediately.
        virtual void AddEvent(JobInstanceHandle hInstance, const Event& rEvent,
                              Event::When eWhen);

        // ARTIST82BCA7B8, vtable+38: return an enabling Event by value.
        virtual Event AddBarrier(JobInstanceHandle hInstance);
        // ARTIST82BC9CB8: expose the ready-word address and value.
        void GetEnabler(JobInstanceHandle hInstance, u32*& pLocation, u32& uValue) const;
        // ARTIST82BCA878 is the distinct vtable+40 sleepability query.
        int GetAllowSleepOn(JobInstanceHandle hInstance) const;

        // @ 0x82BCBA80 (vtable +0x3C) SleepOn: BLOCKING wait on the slot hInstance names.
        // Takes a live-reference on the slot, re-checks completion, and if still pending
        // waits on (then re-posts) its semaphore.
        virtual void SleepOn(JobInstanceHandle hInstance);

        // -- JobThread worker entry points (LocalBackend vtable +0x50 / +0x54) --

        // @ 0x82BCC490 (vtable +0x50) RunSingleJob: pick the highest-priority ready
        // slot whose affinity matches iAffinity, atomically claim it, run its
        // JobInstance, then publish completion (post its semaphore / decrement its ref)
        // and wake the workers. Returns 1 if a job ran, 0 if there was nothing to do.
        // (X360 takes the affinity as an u8 mask.)
        virtual bool RunSingleJob(int iAffinity);

        // @ 0x82BCBE60 (vtable +0x54) GetSleepTimeoutMs: the ms a worker waits on its
        // wake event before the next execute pass.
        virtual u32 GetSleepTimeoutMs();

        // @ 0x82BCA910 (vtable +0x1C) WakeThreads: SetEvent every started worker's wake
        // event so they pick up newly-ready / completed work.
        virtual void WakeThreads();

        // -- Non-virtual scheduler facade helpers (called directly, not through vtable) --

        // @ 0x82BCA6C0 -- start the next idle worker thread with rParameters and write a
        // JobThreadHandle (backend, index) into pOutHandle. No-op handle (0,0) when all
        // 32 slots are in use.
        JobThreadHandle AddThread(const JobThreadParameters& rParameters);

        // @ 0x82BC9D58 -- number of started worker threads.
        int GetNumThreads() const;

        // @ 0x82BC9CF8 -- number of slots currently holding a live (not free, not
        // reclaimed) job instance.
        int GetNumJobsInFlight() const;

        // @ 0x82BCA738 -- join worker thread iIndex.
        void RequestEnd(JobThreadHandle hThread);
        void WaitForEnd(JobThreadHandle hThread);

        // @ 0x82BC9E20 -- pack (pBackend, uHandle) into the JobThreadHandle out-struct.
        JobThreadHandle GetThreadHandle(u32 uHandle) const;

        // @ 0x82BC9E30 -- the OS thread id of worker iIndex.
        u64 GetThreadId(JobThreadHandle hThread) const;

        // @ 0x82BCA770 -- copy worker iIndex's 24-byte JobThreadParameters into pOut.
        JobThreadParameters GetThreadParameters(JobThreadHandle hThread) const;

        // @ 0x82BC9CB8 -- read the slot keyed by uHandleQword: write its packed
        // priority-queue entry pointer to *ppEntry and the masked (low-61-bit) state word
        // (>>32) to *puState. (X360 internal name: GetEnabler.)

        // @ 0x82BC9E68 / 0x82BC9E70 -- install the profiling sink + its user context.
        void SetProfilingCallback(ProfilerCallback* pCallback);
        void SetProfilingContext(void* pContext);

        // @ 0x82BCBB48 -- force one full garbage-collection sweep (FlushProfile == GC
        // with the "force/flush" flag set).
        void FlushProfile();

        // @ 0x82BCBE68 -- set the worker wake-event timeout (ms).
        void SetJobThreadSleepTimeoutMS(u32 uTimeoutMS);

        // @ 0x82BCB718 -- garbage-collect completed slots: walk a budgeted window of the
        // instance table, reclaim every free/done slot (Clear + republish the queue word
        // as -1), harvest profiling metrics into the callback if installed, and advance
        // the GC cursor. bForce (== 1) collects unconditionally without the rolling
        // window. One parameter: both ARTIST callers pass only r4 (~LocalBackend
        // 0x82BCBF94, AddNotReady 0x82BCC140) and the prologue keeps only r4 (0x82BCB728).
        void TryToRunJobInstanceGarbageCollector(int bForce);

        // +0x000 inherited Detail::SchedulerBackend vtable
        // DecFIGS 0xDA3EAC: the instance a handle names, or null once its slot holds another submission.
        JobInstance* ToJobInstance(const JobInstanceHandle& hInstance) const
        {
            if (hInstance.mSubmissionId == mpPriorityQueue[hInstance.mIndex].SubmissionId())
                return &mpJobInstances[hInstance.mIndex];
            return 0;
        }

        JobInstance*              mpJobInstances;            // +0x004
        PriorityQueueEntry*       mpPriorityQueue;           // +0x008
        s32                       mNextSlot;                 // +0x00C
        s32                       mNumSlots;                 // +0x010
        JobThread                 mThreads[KI_NUM_THREADS];  // +0x014 (32 * 0x2C)
        EA::Thread::AtomicUint64  mSubmissionCounter;        // +0x598
        ProfilerCallback*         mpProfilingCallback;       // +0x5A0
        void*                     mpProfilingContext;        // +0x5A4
        s32                       mGarbageCollectorCursor;   // +0x5A8
        bool*                     mpEnableProfiling;     // +0x5AC (ctor arg a3)
        u32                       mJobThreadSleepTimeoutMS;  // +0x5B0

    private:
        LocalBackend(const LocalBackend&);
        LocalBackend& operator=(const LocalBackend&);
    };

}
}
}

#endif // EA_JOBS_LOCAL_BACKEND_H
