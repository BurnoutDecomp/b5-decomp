#ifndef EA_JOBS_EVENT_H
#define EA_JOBS_EVENT_H

#include "types.hpp"
#include "coreallocator/icoreallocator_interface.h" // EA::Allocator::ICoreAllocator

// EA::Jobs::Event + EA::Jobs::Detail::BucketListNode<Event,N>
//
// EA Tech "job_manager" SDK vendor code, reconstructed from the X360 .XEX and the
// DWARF surface in references/DecFIGS/dwarfdump/SDKs/EATech/include/job_manager/
// (event.h + detail/bucket_list_node.h). Members/types follow EA's canonical SDK
// convention (mBucket/mNext/mSize, EVENT_* enumerators), NOT the Brn/Cgs project
// convention -- this is vendor code reconstructed in its canonical home.
//
// EA::Jobs::Event @ 0x82BC98B8 (Event::Run).
// BucketListNode<Event,10> @ 0x82BCAFC0 (scalar deleting destructor).
// BucketListNode<Event,16> @ 0x82BCADD0 (Add), 0x82BCB040 (scalar deleting destructor).

namespace EA
{
namespace Jobs
{
    // EA::Jobs::Event -- a one-shot side effect run when a job phase fires. On Run
    // it optionally decrements a shared counter (atomically) and, once that counter
    // hits zero (or if there is no counter), performs its action: invoke a callback,
    // or write a 32-bit value to a location.
    //
    // X360 layout (event.h DWARF + Event::Run @ 0x82BC98B8 asm, store order EXACT):
    //   +0x0  mType                  (Type)
    //   +0x4  union { mWriteValue / mWritePtrValue / mCallback }
    //   +0x8  union { mWriteLocation / mWritePtrLocation / mContext }
    //   +0xC  mDecrementerLocation   (uint32_t*)
    // sizeof == 16 bytes (matches the 16-byte stride in BucketListNode<Event,N>).
    struct Event
    {
        // event.h:28 -- which phase of a job this event fires on.
        enum When
        {
            EVENT_WHEN_JOB_BEGIN = 0,
            EVENT_WHEN_JOB_END   = 1,
            EVENT_WHEN_NUM       = 2
        };

        // event.h:35 -- the action Run performs once the (optional) counter reaches 0.
        enum Type
        {
            EVENT_TYPE_NONE      = 0,
            EVENT_TYPE_WRITE     = 1,
            EVENT_TYPE_CALLBACK  = 2,
            EVENT_TYPE_WRITE_PTR = 3
        };

        Event();
        Event(Type eType, u32 uWriteValue, u32* puWriteLocation, u32* puDecrementerLocation);
        Event(Type eType, void (&fnCallback)(void*), void* pContext, u32* puDecrementerLocation);
        Event(Type eType, void* pWritePtrValue, void** ppWritePtrLocation, u32* puDecrementerLocation);

        // Event::Run @ 0x82BC98B8.
        void Run() const;

        Type mType;                       // +0x0
        union
        {
            struct
            {
                u32  mWriteValue;         // +0x4
                u32* mWriteLocation;      // +0x8
            };
            struct
            {
                void*  mWritePtrValue;    // +0x4
                void** mWritePtrLocation; // +0x8
            };
            struct
            {
                void (*mCallback)(void*); // +0x4
                void* mContext;           // +0x8
            };
        };
        u32* mDecrementerLocation;        // +0xC
    };

namespace Detail
{
    // EA::Jobs::Detail::BucketListNode<T,N> -- a fixed-capacity append-only bucket
    // that chains to an overflow node once full. Used by Job to hold its events,
    // dependencies and dependents. The Event (N=10/16), Job::Dependency (N=10)
    // and Job* dependents (N=6) instantiations are emitted in bucket_list_node.cpp
    // (the X360 .XEX TUs in this group).
    //
    // X360 layout (bucket_list_node.h DWARF + Add @ 0x82BCADD0 asm):
    //   +0              mBucket[N]              (N * sizeof(T) bytes)
    //   +N*sizeof(T)    mNext                   (BucketListNode*)
    //   +N*sizeof(T)+4  mSize                   (uint32_t, count in this node)
    //   +N*sizeof(T)+8  mPad0                   (uint32_t)
    //   +N*sizeof(T)+12 mPad1                   (uint32_t)
    // For N=16, T=Event(16B): mNext@0x100, mSize@0x104, sizeof==0x110 (272) -- the
    // exact size requested from the allocator in Add.
    //
    // The node is 16-byte aligned: every Add allocates its overflow node with alignment 16,
    // and the <Job*,6> node is allocated as 0x30 bytes (0x28 of members rounded up to 16).
    // The same alignment places Job's mDependencies at +0x60 and mEvents at +0x1E0, which
    // makes sizeof(Job) 0x350.
    template <typename T, int N>
    struct CGS_ALIGN(16) BucketListNode
    {
        BucketListNode();
        ~BucketListNode() { Clear(); }
        static void* operator new(size_t size) throw();
        static void operator delete(void* p);

        // ARTIST 82BCB040 destroys the successor before resetting this node.
        void Clear()
        {
            delete mNext;
            mNext = 0;
            mSize = 0;
        }
        // DWARF bucket_list_node.h:65. Next starts before the first element and moves on to the overflow
        // node (0x82BCBC60-0x82BCBC88).
        struct Iterator
        {
            explicit Iterator(BucketListNode* pNode) : mNode(pNode), mIndex(-1) {}

            bool Next()
            {
                ++mIndex;
                if (mIndex >= (int)mNode->mSize)
                {
                    if (!mNode->mNext)
                        return false;
                    mNode = mNode->mNext;
                    mIndex = 0;
                }
                return true;
            }

            T* operator->() const { return &mNode->mBucket[mIndex]; }

            BucketListNode* mNode;
            int             mIndex;
        };

        Iterator GetIterator() { return Iterator(this); }

        // ARTIST 0x82BCA348/390 expands the first node and calls ListSize for overflow.
        u32 ListSize() const { return mSize + (mNext ? mNext->ListSize() : 0); }

        // Append to the first node with space, allocating an overflow node when needed.
        void Add(const T& rElement);

        const T& operator[](int iIndex) const;

        T                mBucket[N];
        BucketListNode*  mNext;
        u32              mSize;
        u32              mPad0;
        u32              mPad1;

    private:
        BucketListNode(const BucketListNode&);
        BucketListNode& operator=(const BucketListNode&);
    };
}
}
}

#endif // EA_JOBS_EVENT_H
