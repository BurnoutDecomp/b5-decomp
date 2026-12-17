#include "GameSource/Replays/Stream/BrnReplayReadStream.h"

#include "GameSource/Replays/BrnReplayShared.h"
#include "GameSource/Replays/Stream/BrnReplayDiskReadStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <cstring>

// ARTIST bakes this spelling of the file's path into its asserts (0x8265E7F0, :149 / :158 / :159).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Stream/BrnReplayReadStream.cpp"

namespace BrnReplays
{
    char ReadStream::mpcIntermediateBuffer[ReadStream::KI_INTERMEDIATEBUFFERSIZE];

    // Inlined in UpdatePlaying_PreSim 82660A3C..70. Result time/flags and
    // header magic are retained; only these header fields and arrays are reset.
    FrunkReadResult::FrunkReadResult()
    {
        mHeader.mfFrameTime = 0.0f;
        mHeader.miFrameNumber = 0;
        mHeader.miNumSerialisers = 0;
        mHeader.mxFlags = 0;
        for (s32 liSerialiser = 0; liSerialiser < E_ID_COUNT; ++liSerialiser)
        {
            maiSizes[liSerialiser] = 0;
            mapBuffers[liSerialiser] = 0;
        }
    }

    // Inlined by ARTIST ReplayModule::Construct 82656E20: stores at module
    // +8E0/+8E4/+8F0. The other cursor/counter fields are not reset here.
    void ReadStream::Construct()
    {
        mpStreamHeader = 0;
        miCurrentFrunk = 0;
        mpStream = 0;
    }

    // ARTIST 8264CFF8. The original capacity branch leaves destination/cursor
    // untouched when the requested bytes do not fit; no extra read guard added.
    void ReadStream::Read(void* lpDest, s32 liSize)
    {
        // Original shared intermediate bytes: 0x82FBA380.
        if (KI_INTERMEDIATEBUFFERSIZE - miCurrentFrunkPos >= liSize)
        {
            std::memcpy(lpDest, mpcIntermediateBuffer + miCurrentFrunkPos, liSize);
            miCurrentFrunkPos += liSize;
        }
    }

    // ARTIST 8265C1F0. The header-buffer-size argument is not read. Preserve
    // the exact end-index expression, including the original first+count slot.
    s64 ReadStream::StartNewStream(void* lpHeaderBuffer, s32 /*liHeaderBufferSize*/,
                                   DiskReadStream* lpReadStream)
    {
        mpStreamHeader = static_cast<StreamHeader*>(lpHeaderBuffer);
        miFilePosition = 0;
        mpStream = lpReadStream;
        miCurrentFrunk = mpStreamHeader->miFirstFrunk;
        // DWARF BrnReplayReadStream.cpp:109 / :110 liStartPos, liEndPos.
        const s32 liStartPos = mpStreamHeader->mpFrameOffsets[miCurrentFrunk].miFileOffset;
        const s32 liEndPos = mpStreamHeader->mpFrameOffsets[
            (miCurrentFrunk + mpStreamHeader->miNumFrunks) % KI_MAX_FRUNKS].miFileOffset
            + mpStreamHeader->mpFrameOffsets[
            (miCurrentFrunk + mpStreamHeader->miNumFrunks) % KI_MAX_FRUNKS].miFrunkSize;
        mpStream->SetRange(liStartPos, liEndPos);
        // ARTIST 0x8265C284..0x8265C29C re-derives the first record from mpStreamHeader / miCurrentFrunk after
        // SetRange (lwz 0(r31), lwz 4(r31), ldx): the callee may write the header, so no reference is held.
        return mpStreamHeader->mpFrameOffsets[miCurrentFrunk].miFrameNumber;
    }

    // ARTIST 8265E7F0. The result's sizes enter as caller capacities and leave
    // as actual payload sizes. VOID/not-ready paths preserve their old contents.
    bool ReadStream::ReadCurrentFrunk(FrunkReadResult* lpInOutResult)
    {
        // 0x82FBA380 is the shared read buffer. ARTIST re-derives the frunk's offset record from
        // mpStreamHeader / miCurrentFrunk for every field it reads (0x8265E804.., 0x8265E85C..): the
        // result's stores can alias the header, so no reference to the record is held.
        lpInOutResult->mxFlags = mpStreamHeader->mpFrameOffsets[miCurrentFrunk].mxFlags;
        lpInOutResult->mfTime = mpStreamHeader->mpFrameOffsets[miCurrentFrunk].mfFrameTime;
        if ((lpInOutResult->mxFlags & KU_FLAG_VOID) != 0)
            return true;
        if (!mpStream->ReadBlock(mpStreamHeader->mpFrameOffsets[miCurrentFrunk].miFileOffset, mpcIntermediateBuffer,
                                (mpStreamHeader->mpFrameOffsets[miCurrentFrunk].miFrunkSize + 0xFFFF) & ~0xFFFF))
            return false;

        miCurrentFrunkPos = 0;
        Read(&lpInOutResult->mHeader, sizeof(FrunkHeader));
        CGS_ASSERT_STREAM_AT(lpInOutResult->mHeader.miNumSerialisers < E_ID_COUNT,
                             "Too many serialisers in header\n", CGS_ARTIST_FILE, 149);
        FrunkSerialiserEntry laEntries[E_ID_COUNT];
        Read(laEntries, sizeof(FrunkSerialiserEntry) * lpInOutResult->mHeader.miNumSerialisers);
        for (s32 liEntry = 0; liEntry < lpInOutResult->mHeader.miNumSerialisers; ++liEntry)
        {
            const s32 liId = laEntries[liEntry].miId;
            CGS_ASSERT_STREAM_AT(lpInOutResult->mapBuffers[liId] != 0,
                                 "No buffer to store data for serialiser " << liId << " into\n",
                                 CGS_ARTIST_FILE, 158);
            const s32 liSize = laEntries[liEntry].miSize;
            CGS_ASSERT_STREAM_AT(lpInOutResult->maiSizes[liId] >= liSize,
                                 "Buffer is not large enough for serialiser " << liId
                                 << " - needs " << liSize << ", is " << lpInOutResult->maiSizes[liId] << "\n",
                                 CGS_ARTIST_FILE, 159);
            lpInOutResult->maiSizes[liId] = liSize;
            Read(lpInOutResult->mapBuffers[liId], liSize);
        }
        return true;
    }

    // ARTIST 8264D060: advance within the live ring, wrap to its first frunk,
    // and clear the stall count only when that first frunk is reached.
    bool ReadStream::MoveToNextFrunk()
    {
        miCurrentFrunk = (miCurrentFrunk + 1) % KI_MAX_FRUNKS;
        if (!mpStreamHeader->IsFrunkInStream(miCurrentFrunk))   // DWARF BrnReplayReadStream.cpp:212 calls StreamHeader::IsFrunkInStream
            miCurrentFrunk = mpStreamHeader->miFirstFrunk;
        if (miCurrentFrunk == mpStreamHeader->miFirstFrunk)
        {
            miStallCount = 0;
            return true;
        }
        return false;
    }
}
