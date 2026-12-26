#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Containers/CgsFlagSet.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// The spelling of this header in Destruct's assert: the world unit reads the absolute path (0x82010F90, UpdateInputBuffer::Destruct
// 0x827C4868), the director unit the relative one (the out-of-line copy 0x82216E60).
#ifdef CGS_IO_BUFFER_MATCH_RELATIVE_ASSERTS
#define CGS_ARTIST_CGSIOBUFFER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsIOBuffer.h"
#else
#define CGS_ARTIST_CGSIOBUFFER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsIOBuffer.h"
#endif

// CgsModule::IOBuffer - the base for the per-frame IO payload buffers modules exchange. It
// guards access with a status flag set: a buffer must be Construct()ed before use, and a
// reader/writer takes a non-exclusive read lock or an exclusive write lock (read and write
// are mutually exclusive). The producing module LockForWrite()s its output buffer while
// filling it; consumers LockForRead() it. Layout + flag semantics recovered from the DecFIGS
// DWARF + the X360 LockForWrite/Read bodies (status bits: 0=constructed, 3=write-locked,
// 4=read-locked). Recovered from Module/CgsIOBuffer.h.
namespace CgsModule
{
    struct IOBuffer
    {
        typedef CgsContainers::FlagSet<s8> FlagSet8;

        // Status flag masks (the X360 build tests bits 0/3/4; bits 1-2 are reserved status).
        enum EStatus
        {
            eStatusConstructed    = 0x01,
            eStatusReserved1      = 0x02,
            eStatusReserved2      = 0x04,
            eStatusLockedForWrite = 0x08,
            eStatusLockedForRead  = 0x10,
        };

        // ARTIST inlines this byte initialization into the derived buffers.
        void Construct()
        {
            mxStatusFlags.Clear();
            mxStatusFlags.SetBit(eStatusConstructed);
        }
        // CgsIOBuffer.h:65; ARTIST expands it in BrnWorldIO::UpdateInputBuffer::Destruct 0x827C4868 and calls the copy 0x82216E60 elsewhere.
        void Destruct()
        {
            CGS_ASSERT_AT(!IsBufferLocked(), "!IsBufferLocked()", CGS_ARTIST_CGSIOBUFFER_H_FILE, 157);
            mxStatusFlags.Clear();
        }
        void LockForWrite();
        void UnlockForWrite();
        void LockForRead() const;
        void UnlockForRead() const;

        void* operator new(size_t luSize)            { return ::operator new(luSize); }
        void  operator delete(void* lpMem)           { ::operator delete(lpMem); }
        void* operator new(size_t, void* lpMem)      { return lpMem; }
        void  operator delete(void*, void*)          {}

    protected:
        bool IsBufferLockedForReading() const { return mxStatusFlags.IsBitSet(eStatusLockedForRead); }
        bool IsBufferLockedForWriting() const { return mxStatusFlags.IsBitSet(eStatusLockedForWrite); }
        bool IsBufferLocked() const
        {
            return IsBufferLockedForReading() || IsBufferLockedForWriting();
        }

    private:
        // LockForRead/UnlockForRead are const but toggle the read-lock bit -> mutable.
        mutable FlagSet8 mxStatusFlags;
    };

    // The read/write lock state machine: each Lock asserts the legal preconditions, then sets its bit; each Unlock clears it.
    // The asserts name this header (CgsIOBuffer.h:217..264), so the bodies stand here; ARTIST keeps one copy of each, with the relative spelling.
#define CGS_ARTIST_CGSIOBUFFER_LOCK_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsIOBuffer.h"
    // @ 0x82204A18 - take the exclusive write lock (must be constructed + not read/write locked).
    inline void IOBuffer::LockForWrite()
    {
        CGS_ASSERT_AT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 217);
        // ARTIST 0x82204AEC and 0x82204B7C use the signed insertion's
        // returned stream as the receiver for the final newline.
        CGS_ASSERT_STREAM_AT(!mxStatusFlags.IsBitSet(eStatusLockedForRead),
                             "Already locked for read, flags: " << CgsDev::E_PRINTMODE_HEXONCE
                             << static_cast<s32>(mxStatusFlags.GetFlags()) << "\n",
                             CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 218);
        CGS_ASSERT_STREAM_AT(!mxStatusFlags.IsBitSet(eStatusLockedForWrite),
                             "Already locked for write, flags: " << CgsDev::E_PRINTMODE_HEXONCE
                             << static_cast<s32>(mxStatusFlags.GetFlags()) << "\n",
                             CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 219);
        mxStatusFlags.SetBit(eStatusLockedForWrite);
    }

    // @ 0x82204BB8 - release the write lock.
    inline void IOBuffer::UnlockForWrite()
    {
        CGS_ASSERT_AT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 232);
        CGS_ASSERT_AT(!mxStatusFlags.IsBitSet(eStatusLockedForRead), "!mxStatusFlags.IsBitSet( eStatusLockedForRead )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 233);
        CGS_ASSERT_AT(mxStatusFlags.IsBitSet(eStatusLockedForWrite), "mxStatusFlags.IsBitSet( eStatusLockedForWrite )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 234);
        mxStatusFlags.UnSetBit(eStatusLockedForWrite);
    }

    // @ CgsIOBuffer.h:77 - take a (shared) read lock (must be constructed + not write locked).
    inline void IOBuffer::LockForRead() const
    {
        CGS_ASSERT_AT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 247);
        CGS_ASSERT_AT(!mxStatusFlags.IsBitSet(eStatusLockedForRead), "!mxStatusFlags.IsBitSet( eStatusLockedForRead )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 248);
        CGS_ASSERT_AT(!mxStatusFlags.IsBitSet(eStatusLockedForWrite), "!mxStatusFlags.IsBitSet( eStatusLockedForWrite )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 249);
        mxStatusFlags.SetBit(eStatusLockedForRead);
    }

    // @ CgsIOBuffer.h:81 - release the read lock.
    inline void IOBuffer::UnlockForRead() const
    {
        CGS_ASSERT_AT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 262);
        CGS_ASSERT_AT(mxStatusFlags.IsBitSet(eStatusLockedForRead), "mxStatusFlags.IsBitSet( eStatusLockedForRead )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 263);
        CGS_ASSERT_AT(!mxStatusFlags.IsBitSet(eStatusLockedForWrite), "!mxStatusFlags.IsBitSet( eStatusLockedForWrite )", CGS_ARTIST_CGSIOBUFFER_LOCK_FILE, 264);
        mxStatusFlags.UnSetBit(eStatusLockedForRead);
    }
#undef CGS_ARTIST_CGSIOBUFFER_LOCK_FILE
}
