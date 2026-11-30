#include "GameShared/GameClasses/Module/CgsIOBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsIOBuffer.h"
// IO_ASSERT: an assert located in CgsIOBuffer.h, the shared if-form CGS_ASSERT_AT (D12: a
// do { } while (0) wrapper makes the XDK treat each site as a loop and changes its inlining).
#define IO_ASSERT(condition, message, line) \
    CGS_ASSERT_AT(condition, message, CGS_ARTIST_FILE, line)


// CgsModule::IOBuffer - read/write lock state machine over the status flags. Each Lock asserts
// the legal preconditions (constructed; not already locked the conflicting way) then sets its
// lock bit; each Unlock clears it. Bodies recovered from the X360
// LockForWrite/UnlockForWrite/LockForRead/UnlockForRead (CgsIOBuffer.h:217-219 et al).
namespace CgsModule
{
    // @ CgsIOBuffer.h:65
    void IOBuffer::Destruct()
    {
        IO_ASSERT(!IsBufferLocked(), "!IsBufferLocked()", 157);
        mxStatusFlags.Clear();
    }

    // @ 0x82204A18 - take the exclusive write lock (must be constructed + not read/write locked).
    void IOBuffer::LockForWrite()
    {
        IO_ASSERT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", 217);
        // ARTIST 0x82204AEC and 0x82204B7C use the signed insertion's
        // returned stream as the receiver for the final newline.
        CGS_ASSERT_STREAM_AT(!mxStatusFlags.IsBitSet(eStatusLockedForRead),
                             "Already locked for read, flags: " << CgsDev::E_PRINTMODE_HEXONCE
                             << static_cast<s32>(mxStatusFlags.GetFlags()) << "\n",
                             CGS_ARTIST_FILE, 218);
        CGS_ASSERT_STREAM_AT(!mxStatusFlags.IsBitSet(eStatusLockedForWrite),
                             "Already locked for write, flags: " << CgsDev::E_PRINTMODE_HEXONCE
                             << static_cast<s32>(mxStatusFlags.GetFlags()) << "\n",
                             CGS_ARTIST_FILE, 219);
        mxStatusFlags.SetBit(eStatusLockedForWrite);
    }

    // @ 0x82204BB8 - release the write lock.
    void IOBuffer::UnlockForWrite()
    {
        IO_ASSERT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", 232);
        IO_ASSERT(!mxStatusFlags.IsBitSet(eStatusLockedForRead), "!mxStatusFlags.IsBitSet( eStatusLockedForRead )", 233);
        IO_ASSERT(mxStatusFlags.IsBitSet(eStatusLockedForWrite), "mxStatusFlags.IsBitSet( eStatusLockedForWrite )", 234);
        mxStatusFlags.UnSetBit(eStatusLockedForWrite);
    }

    // @ CgsIOBuffer.h:77 - take a (shared) read lock (must be constructed + not write locked).
    void IOBuffer::LockForRead() const
    {
        IO_ASSERT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", 247);
        IO_ASSERT(!mxStatusFlags.IsBitSet(eStatusLockedForRead), "!mxStatusFlags.IsBitSet( eStatusLockedForRead )", 248);
        IO_ASSERT(!mxStatusFlags.IsBitSet(eStatusLockedForWrite), "!mxStatusFlags.IsBitSet( eStatusLockedForWrite )", 249);
        mxStatusFlags.SetBit(eStatusLockedForRead);
    }

    // @ CgsIOBuffer.h:81 - release the read lock.
    void IOBuffer::UnlockForRead() const
    {
        IO_ASSERT(mxStatusFlags.IsBitSet(eStatusConstructed), "mxStatusFlags.IsBitSet( eStatusConstructed )", 262);
        IO_ASSERT(mxStatusFlags.IsBitSet(eStatusLockedForRead), "mxStatusFlags.IsBitSet( eStatusLockedForRead )", 263);
        IO_ASSERT(!mxStatusFlags.IsBitSet(eStatusLockedForWrite), "!mxStatusFlags.IsBitSet( eStatusLockedForWrite )", 264);
        mxStatusFlags.UnSetBit(eStatusLockedForRead);
    }
}

#undef CGS_ARTIST_FILE
