// XDK size optimization: ARTIST compiled the EA job manager for size (record-form cr0
// tests), as job_thread.cpp and job_instance_handle.cpp already note.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "SDKs/EATech/eajobs/event.h"
#include "SDKs/EATech/eajobs/jobs.h"
#include "SDKs/EATech/eajobs/job.h" // EA::Jobs::Job::Dependency (BucketListNode payload)

// EA::Jobs::Detail::BucketListNode<T,N> generic, reconstructed once and explicitly
// instantiated for the (T,N) the X360 .XEX actually emits in this group:
//   BucketListNode<Event,10> -- Job::mEvents element (mNext@0xA0, mSize@0xA4)
//        scalar deleting destructor @ 0x82BCAFC0
//   BucketListNode<Event,16> -- LocalBackend::JobInstance event list (mNext@0x100,
//        mSize@0x104, sizeof 0x110). Add @ 0x82BCADD0, scalar deleting dtor @ 0x82BCB040
//   BucketListNode<Job::Dependency,10> -- Job::mDependencies. Element stride 0x20
//        (slwi r11,r11,5), mNext@0x140, mSize@0x144, sizeof 0x150 (the li r4,0x150
//        allocation request). Add @ 0x82BCAC20, ListSize @ 0x82BCA030.
//
// The X360 emits a fresh template instance per using-TU; this one .cpp covers all.
// All member bodies are reconstructed store-for-store from the matching X360 asm.

namespace EA
{
namespace Jobs
{
namespace Detail
{
    // Each element runs its own constructor. Only the node link and count start at zero.
    template <typename T, int N>
    BucketListNode<T, N>::BucketListNode() : mNext(0), mSize(0)
    {
    }

    template <typename T, int N>
    void* BucketListNode<T, N>::operator new(size_t size) throw()
    {
        return EA::Jobs::GetAllocator()->Alloc(size, "EA::Jobs::Detail::BucketListNode", 0, 16, 0);
    }

    // ARTIST 82BCAFC0 / 82BCB040 pair scalar destruction with the Jobs allocator.
    template <typename T, int N>
    void BucketListNode<T, N>::operator delete(void* p)
    {
        if (p)
            EA::Jobs::GetAllocator()->Free(p, 0);
    }

    // ARTIST 82BCADD0 uses the typed allocation and default construction for overflow.
    template <typename T, int N>
    void BucketListNode<T, N>::Add(const T& rElement)
    {
        BucketListNode* lpNode = this;
        for (; lpNode->mSize >= (u32)N; lpNode = lpNode->mNext)
        {
            if (!lpNode->mNext)
            {
                lpNode->mNext = new BucketListNode;
            }
        }

        T* lpSlot = &lpNode->mBucket[lpNode->mSize];
        *lpSlot = rElement;
        ++lpNode->mSize;
    }

    // operator[] @ 0x82BCA078 (<Dependency,10>) / 0x82BCA0E8 (<Job*,6>): the tail call on
    // the next node with the index less N becomes ARTIST's loop (`addi r4,r4,-N`, no null
    // test); the first level is inlined into Job::GetDependency / GetDependent.
    template <typename T, int N>
    const T& BucketListNode<T, N>::operator[](int iIndex) const
    {
        if (iIndex < (int)mSize)
            return mBucket[iIndex];
        return (*mNext)[iIndex - N];
    }

    // Explicit instantiations -- the (T,N) the X360 .XEX emits for this group.
    template struct BucketListNode<EA::Jobs::Event, 10>;
    template struct BucketListNode<EA::Jobs::Event, 16>;
    // Job::mDependencies: Add @ 0x82BCAC20 (sizeof 0x150 == 10*0x20 + 0x10),
    // ListSize @ 0x82BCA030.
    template struct BucketListNode<EA::Jobs::Job::Dependency, 10>;
    // Job::mDependents (the IDA `*,6>` TU): a bucket list of Job* back-pointers,
    // 6 per node. Add @ 0x82BCAD18 (EA::Jobs::Job::DependsOn; X360 alloc size 0x30
    // == 6*4 + 8-byte trailer, 4-byte Job* stride slwi r11,r11,2), ListSize @
    // 0x82BCA0A0 (GetNumDependents), operator[] @ 0x82BCA0E8 (GetDependent). On the
    // 64-bit host the Job* element is 8 bytes wide; the request size is
    // sizeof(BucketListNode) for whichever pointer width is in effect.
    template struct BucketListNode<EA::Jobs::Job*, 6>;
}
}
}
