#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Containers/CgsFlagSet.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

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
}
