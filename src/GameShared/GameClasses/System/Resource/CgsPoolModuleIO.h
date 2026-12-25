// ============================================================================
// b5-decomp/src/GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h
//
// Canonical (DWARF) home for CgsResource::PoolIO::OutputBuffer (CgsPoolModuleIO.h).
// MINIMAL-COMPLETE slice covering ONLY the OutputBuffer's X360-emitted accessors owned
// by the IO-OutputBuffers group:
//   GetPoolOutputQueue() const          @ 0x828E1AA8  read-lock  (bit 4) -> +4    (DWARF :262)
//   GetPoolResourceRequestQueue() const @ 0x828E1B50  read-lock  (bit 4) -> +8212 (DWARF :263)
//   GetPoolOutputQueue()                @ 0x828E1BF8  write-lock (bit 3) -> +4    (DWARF :264)
//   GetPoolResourceRequestQueue()       @ 0x828E1CA0  write-lock (bit 3) -> +8212 (DWARF :265)
//
// LAYOUT (DWARF CgsPoolModuleIO.h:220 + X360 getter return-offsets, authoritative):
//   base  CgsModule::IOBuffer                       (1-byte FlagSet status; +1..+3 pad)
//   +4    PoolOutputQueue        mPoolOutputQueue          (PoolQueueTemplate<8192>)
//   +8212 PoolResourceRequestQueue mPoolResourceRequestQueue (ResourceRequestQueue<8192>)
// PoolQueueTemplate<8192> derives from CgsModule::VariableEventQueue<8192,16> (DWARF
// CgsPoolModuleIO.h:128) -- modelled here by the committed generic by name.
//
// FLAG (foreign type): PoolResourceRequestQueue (== ResourceRequestQueue<8192>, DWARF
// CgsPoolModuleIO.h:67/230) has its own owning home elsewhere and is NOT reconstructed
// here; it is modelled as correctly-sized, correctly-placed opaque byte storage so the
// X360 member offset (+8212) is exact. Adopt the named type additively when its home lands.
#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue

#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceRequestQueue.h"   // ResourceRequestQueue<N>

namespace CgsResource
{
namespace PoolIO
{
    // DWARF CgsPoolModuleIO.h:78 PoolQueueTemplate<N> : VariableEventQueue<N,16>: one typed AddEvent per
    // pool event (h:82..:202), each posting the record with its event tag and sizeof. The tags are the ones the
    // pool module's receive switches use (PoolModule::ProcessInputBuffer 0x82904E00: requests 0 create, 2 delete,
    // 4 acquire, 5 acquire-list, 8 unacquire, 11 invalidate, 12 validate, 16 allocate, 18 fix-up, 20 unload) and
    // its response posts (1 create, 6 acquire, 7 acquire-list, 9 unacquire, 13 invalidate, 14 validate, 17
    // allocate, 19 fix-up, 21 unload). ARTIST keeps no out-of-line copy: DoInvalidatePoolRequest 0x828FD448
    // builds the three arguments after GetPoolOutputQueue returns, which only this inline wrapper explains.
    // The two record types DWARF adds (AddEvent(const GetLoadedResourceListRequest&) h:112 and
    // AddEvent(const DeletePoolResponse&) h:166) take the two tags the list leaves free: 10, which ARTIST's
    // PoolModule::ProcessInputBuffer switch holds as a case that only advances to the next event (the request
    // no handler runs), and 3, the one id of 0..9 no other record uses (create 0 / 1, delete 2 / 3, acquire
    // 4 / 6, acquire-list 5 / 7, unacquire 8 / 9).
    // INFERRED: no DWARF enumerator list or ARTIST site names the id of DeletePoolResponse (the DecFIGS dump
    // declares no event-id enum, and no ARTIST function builds the record: DoDeletePoolRequest 0x828D81D0 only
    // asserts). The only corroboration is the receiver table ResourceModule's output pass indexes by pool event
    // id (0x820F7194, 15 words): entry 3 is 1, a delivered receiver tag as entry 1 (create response) is 0,
    // where the request ids 2 / 4 / 5 / 8 hold 26 (no receiver). Nothing in the tree posts this record, so no
    // code depends on the value.
    template <s32 N> struct PoolQueueTemplate : public CgsModule::VariableEventQueue<N, 16>
    {
        typedef CgsModule::VariableEventQueue<N, 16> Base;
        using Base::AddEvent;

        bool AddEvent(const Events::GetLoadedResourceListRequest& lEvent)   // h:112, tag 10
        {
            return Base::AddEvent(&lEvent, 10, sizeof(lEvent));
        }
        bool AddEvent(const Events::DeletePoolResponse& lEvent)   // h:166, tag 3
        {
            return Base::AddEvent(&lEvent, 3, sizeof(lEvent));
        }
        bool AddEvent(const Events::AllocateResourceListRequest& lEvent)   // h:82, tag 16
        {
            return Base::AddEvent(&lEvent, 16, sizeof(lEvent));
        }
        bool AddEvent(const Events::FixUpAndResolveResourceListRequest& lEvent)   // h:88, tag 18
        {
            return Base::AddEvent(&lEvent, 18, sizeof(lEvent));
        }
        bool AddEvent(const Events::UnloadResourceListRequest& lEvent)   // h:94, tag 20
        {
            return Base::AddEvent(&lEvent, 20, sizeof(lEvent));
        }
        bool AddEvent(const Events::AcquireResourceRequest& lEvent)   // h:100, tag 4
        {
            return Base::AddEvent(&lEvent, 4, sizeof(lEvent));
        }
        bool AddEvent(const Events::AcquireResourceListRequest& lEvent)   // h:106, tag 5
        {
            return Base::AddEvent(&lEvent, 5, sizeof(lEvent));
        }
        bool AddEvent(const Events::UnacquireResourceRequest& lEvent)   // h:118, tag 8
        {
            return Base::AddEvent(&lEvent, 8, sizeof(lEvent));
        }
        bool AddEvent(const Events::AllocateResourceListResponse& lEvent)   // h:124, tag 17
        {
            return Base::AddEvent(&lEvent, 17, sizeof(lEvent));
        }
        bool AddEvent(const Events::FixUpAndResolveResourceListResponse& lEvent)   // h:130, tag 19
        {
            return Base::AddEvent(&lEvent, 19, sizeof(lEvent));
        }
        bool AddEvent(const Events::UnloadResourceListResponse& lEvent)   // h:136, tag 21
        {
            return Base::AddEvent(&lEvent, 21, sizeof(lEvent));
        }
        bool AddEvent(const Events::AcquireResourceResponse& lEvent)   // h:142, tag 6
        {
            return Base::AddEvent(&lEvent, 6, sizeof(lEvent));
        }
        bool AddEvent(const Events::AcquireResourceListResponse& lEvent)   // h:148, tag 7
        {
            return Base::AddEvent(&lEvent, 7, sizeof(lEvent));
        }
        bool AddEvent(const Events::UnacquireResourceResponse& lEvent)   // h:154, tag 9
        {
            return Base::AddEvent(&lEvent, 9, sizeof(lEvent));
        }
        bool AddEvent(const Events::CreatePoolResponse& lEvent)   // h:160, tag 1
        {
            return Base::AddEvent(&lEvent, 1, sizeof(lEvent));
        }
        bool AddEvent(const Events::CreatePoolRequest& lEvent)   // h:172, tag 0
        {
            return Base::AddEvent(&lEvent, 0, sizeof(lEvent));
        }
        bool AddEvent(const Events::DeletePoolRequest& lEvent)   // h:178, tag 2
        {
            return Base::AddEvent(&lEvent, 2, sizeof(lEvent));
        }
        bool AddEvent(const Events::InvalidatePoolRequest& lEvent)   // h:184, tag 11
        {
            return Base::AddEvent(&lEvent, 11, sizeof(lEvent));
        }
        bool AddEvent(const Events::ValidatePoolRequest& lEvent)   // h:190, tag 12
        {
            return Base::AddEvent(&lEvent, 12, sizeof(lEvent));
        }
        bool AddEvent(const Events::InvalidatePoolResponse& lEvent)   // h:196, tag 13
        {
            return Base::AddEvent(&lEvent, 13, sizeof(lEvent));
        }
        bool AddEvent(const Events::ValidatePoolResponse& lEvent)   // h:202, tag 14
        {
            return Base::AddEvent(&lEvent, 14, sizeof(lEvent));
        }
    };

    // Inbound pool-request buffer: carries the create/destroy/acquire/etc. requests the ResourceModule
    // shuttle (ProcessResourceRequests) routes from the resource input to the pool module. PoolModule::
    // Update read-locks it and ProcessInputBuffer drains it. Single embedded request queue (VEQ<8192,16>).
    // [merge: kept the pool-streaming branch's form -- Construct + const getter are used by the shuttle;
    // the wave-side write-only/_AssertLayoutInput variant is unreferenced.]
    struct InputBuffer : public CgsModule::IOBuffer
    {
        typedef PoolQueueTemplate<8192> PoolInputQueue;

        void Construct();
        void Destruct();

        const PoolInputQueue* GetPoolInputQueue() const;   // read-locked
        PoolInputQueue*       GetPoolInputQueue();          // write-locked

    private:
        u8             maStatusPad[3];     // +1..+3 (force +4 placement)
        PoolInputQueue mPoolInputQueue;    // +4
        static void _AssertLayoutInput();
    };

    struct OutputBuffer : public CgsModule::IOBuffer
    {
        // PoolQueueTemplate<8192> : VariableEventQueue<8192,16> (DWARF CgsPoolModuleIO.h:222/128).
        typedef PoolQueueTemplate<8192> PoolOutputQueue;

        // ResourceRequestQueue<8192> : VariableEventQueue<8192,16> (DWARF CgsPoolModuleIO.h:67/230). The
        // X360 SendCreatePoolMemoryRequest AddEvents to it as VariableEventQueue<8192,16>; sizeof == 8208,
        // identical to the previous opaque byte storage, so the +8212 member offset is preserved.
        typedef ResourceIO::ResourceRequestQueue<8192> PoolResourceRequestQueue;   // DWARF h:67
        typedef PoolResourceRequestQueue                PoolResourceRequestQueueStorage;  // back-compat alias

        // ---- lifecycle -----------------------------------------------------------------
        void Construct();    // construct the IOBuffer base + both embedded queues
        void Destruct();

        // ---- accessors owned/bodied by this group --------------------------------------
        const PoolOutputQueue*           GetPoolOutputQueue() const;          // +4,    read
        const PoolResourceRequestQueue*  GetPoolResourceRequestQueue() const; // +8212, read
        PoolOutputQueue*                 GetPoolOutputQueue();                // +4,    write
        PoolResourceRequestQueue*        GetPoolResourceRequestQueue();       // +8212, write

        static void _AssertLayout();

    private:
        u8                       maStatusPad[3];            // +1..+3 (force +4 placement)
        PoolOutputQueue          mPoolOutputQueue;          // +4    (DWARF :268)
        PoolResourceRequestQueue mPoolResourceRequestQueue; // +8212 (DWARF :269)
    };
}
}

#ifndef CGS_ARTIST_CGSPOOLMODULEIO_H_FILE
#define CGS_ARTIST_CGSPOOLMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsPoolModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsResource { namespace PoolIO {
    inline const InputBuffer::PoolInputQueue* InputBuffer::GetPoolInputQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSPOOLMODULEIO_H_FILE, 233);
        return &mPoolInputQueue;
    }

    // X360 0x828E1AA8: read-lock; return this + 4.
    inline const OutputBuffer::PoolOutputQueue* OutputBuffer::GetPoolOutputQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_CGSPOOLMODULEIO_H_FILE, 262);
        return &mPoolOutputQueue;
    }

    // X360 0x828E1B50: read-lock; return this + 8212.
    inline const OutputBuffer::PoolResourceRequestQueueStorage* OutputBuffer::GetPoolResourceRequestQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSPOOLMODULEIO_H_FILE, 263);
        return &mPoolResourceRequestQueue;
    }

    // X360 0x828E1BF8: write-lock; return this + 4.
    inline OutputBuffer::PoolOutputQueue* OutputBuffer::GetPoolOutputQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSPOOLMODULEIO_H_FILE, 264);
        return &mPoolOutputQueue;
    }

    // X360 0x828E1CA0: write-lock; return this + 8212.
    inline OutputBuffer::PoolResourceRequestQueueStorage* OutputBuffer::GetPoolResourceRequestQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSPOOLMODULEIO_H_FILE, 265);
        return &mPoolResourceRequestQueue;
    }
}}
