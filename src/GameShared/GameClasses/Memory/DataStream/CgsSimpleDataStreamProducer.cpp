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
}

#undef CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE
