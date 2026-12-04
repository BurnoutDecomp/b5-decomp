// ⭐ THIS TU MOUNTS as of 2026-08-10 (ground wave). It was held off the link since 2026-08-06 by a
// single unresolved edge -- its Construct calls DataStreamCommandPoster::Construct @0x82869E08,
// which is an export-set hole -- and that edge is now carried by the loud dead trap in
// CgsDataStreamCommandPoster_LinkStub.cpp, exactly as CgsCollisionGenerator_StreamStubs.cpp carries
// the collide-stream family's. Nothing here is reachable yet; the mount is for LINK CLOSURE.
// GetCurrent/GetNext live in the sibling slice CgsSimpleDataStreamProducer_ResultIterator.cpp.

#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE "..\\..\\..\\GameShared\\GameClasses\\Memory/DataStream/CgsSimpleDataStreamProducer.h"

namespace CgsMemory
{
    // ARTIST 8286A3B0. r7 (liMaxResults) is unused. The native body stores
    // r4 at +0x28 (the DWARF-named result capacity), and leaves +0x20 untouched.
    // Retain that exact contract, including the untouched private/shared bytes.
    void SimpleDataStreamProducer::Construct(s32 liMaxCommands, s32 liCommandSize,
                                             void* lpCommandBuffer, s32 liMaxResults,
                                             s32 liResultSize, void* lpResultBuffer)
    {
        (void)liMaxResults;
        const s32 liCommandBufferSize = (liMaxCommands * liCommandSize + 127) & ~127;
        mCommandPoster.Construct(lpCommandBuffer, liCommandBufferSize, liCommandSize,
                                 0, 0, 0, 0);
        miResultSize = liResultSize;
        mpResultBuffer = lpResultBuffer;
        mResultIterator.mpParent = this;
        miMaxResults = liMaxCommands;
        miCommandSize = liCommandSize;
        miAlignedResultSize = (liResultSize + 127) & ~127;
        mbIsStreaming = false;
        mResultIterator.miResultIndex = 0;
        miNumAddedCommands = 0;
    }

    // X360 0x8280FFF0.
    // Computes the two backing-buffer sizes a producer needs for the requested
    // geometry, both rounded up to a 128-byte boundary:
    //   *lpuOutCommandBufferSize = round128(liMaxCommands * liCommandSize)
    //   *lpuOutResultBufferSize  = round128(round128(liResultSize) * liMaxResults)
    // The command size must be a positive multiple of 16; otherwise the assert
    // tripwire fires ("Invalid command size:" + the offending value).
    //
    // Asm: r29=liCommandSize validated as (liCommandSize % 16 == 0 && liCommandSize > 0);
    // command size = ((liMaxCommands*liCommandSize)+0x7F) & ~0x7F stored to r24;
    // result size = (((liResultSize+0x7F)&~0x7F)*liMaxResults + 0x7F) & ~0x7F stored to r23.
    void SimpleDataStreamProducer::GetRequiredBufferSizes(
            s32 liMaxCommands, s32 liCommandSize,
            s32 liMaxResults, s32 liResultSize,
            u32* lpuOutCommandBufferSize, u32* lpuOutResultBufferSize)
    {
        CGS_ASSERT_STREAM_AT(liCommandSize % 16 == 0 && liCommandSize > 0,
                             "Invalid command size: " << liCommandSize << "\n",
                             CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE, 182);

        const u32 luAlignedResultSize =
            (static_cast<u32>(liResultSize) + 0x7Fu) & ~0x7Fu;

        *lpuOutCommandBufferSize =
            (static_cast<u32>(liMaxCommands * liCommandSize) + 0x7Fu) & ~0x7Fu;
        *lpuOutResultBufferSize =
            (luAlignedResultSize * static_cast<u32>(liMaxResults) + 0x7Fu) & ~0x7Fu;
    }
}

// FOLDED FROM CgsSimpleDataStreamProducer_ResultIterator.cpp
// ============================================================================
// GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer_ResultIterator.cpp
//
// ⭐ SLICE TU (ground wave, 2026-08-10): the SimpleDataStreamResultIterator read cursor.
// The traction-line harvest (VehicleManager::ReadRaceCarTractionLineTestResults @0x82618058)
// needs the cursor.
//
//   SimpleDataStreamResultIterator::GetCurrent  @ X360 0x825B29A0 (out-of-line, exported)
//   SimpleDataStreamResultIterator::GetNext     -- header-inline (CgsSimpleDataStreamProducer.h)
// ============================================================================

#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT

namespace CgsMemory
{
    // X360 0x825B29A0.
    // Returns a pointer to the result record the iterator currently points at.
    // The record address is mpResultBuffer + miAlignedResultSize * miResultIndex
    // (results are stored at the aligned stride). If the cursor has reached the
    // end (miResultIndex >= parent->miNumAddedCommands) the cursor is clamped to
    // the count and a null pointer is returned.
    //
    // Asm: a1[1]=mpParent checked non-null ('No parent'); mpParent+0x100=mbIsStreaming
    // checked false ('Parent is streaming'); then compares miResultIndex (a1[0]) with
    // mpParent[0x104]=miNumAddedCommands; else-branch computes
    // miAlignedResultSize(0x30)*miResultIndex + mpResultBuffer(0x34).
    const void* SimpleDataStreamResultIterator::GetCurrent()
    {
        CGS_ASSERT_STREAM_AT(mpParent != 0, "No parent\n", CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE, 287);
        CGS_ASSERT_STREAM_AT(!mpParent->mbIsStreaming, "Parent is streaming\n",
                             CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE, 288);

        SimpleDataStreamProducer* const lpParent = mpParent;
        const s32 liNumAddedCommands = lpParent->miNumAddedCommands;

        if (miResultIndex < liNumAddedCommands)
            return reinterpret_cast<const char*>(lpParent->mpResultBuffer)
                 + lpParent->miAlignedResultSize * miResultIndex;

        miResultIndex = liNumAddedCommands;
        return 0;
    }
}

#undef CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE
