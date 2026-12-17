#include "GameSource/Replays/Stream/BrnReplayWriteStream.h"

#include "GameSource/Replays/Stream/BrnReplayStreamHeader.h"
#include "GameSource/Replays/Stream/BrnReplayGPUDiskWriteStream.h"
#include <cstring>
#include "GameSource/Replays/BrnReplayShared.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

// ARTIST bakes this spelling of the file's path into its asserts (0x8264D2D0, :447).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Stream/BrnReplayWriteStream.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX (BrnReplays::WriteStream).
//
//   ResetStream            @ 0x8264D100
//   InvalidateFrunksAhead  @ 0x8264D190
//
// When a frunk is written at index liStartFrunk, later frunks whose disk bytes
// it overwrites are stale. This marks those overlapped frunks VOID, then trims
// the leading edge of the live ring up to
// the first surviving keyframe so playback resumes from a self-contained frame.

namespace BrnReplays
{
    char WriteStream::mpcIntermediateBuffer[KI_INTERMEDIATEBUFFERSIZE];

    // Inlined by ARTIST ReplayModule::Construct @0x82656E20. The original
    // initializer does not store miCurrentWriteIndex or miNumFrunksAllocated here.
    void WriteStream::Construct()
    {
        mHeaderMalloc.Construct();
        mpStreamHeader = 0;
        miStallCount = 0;
        miFilePosition = 0;
        mbEnded = true;
        mbPaused = false;
        mpStream = 0;
        miBufferPosition = 0;
    }

    // @ 0x8264D100
    // Reset the write stream to an empty, freshly-allocated header. Frees every
    // allocation the header allocator has made, carves a new StreamHeader out of it,
    // stamps the "REPLAY " magic (through the terminating NUL) and zeroes the header's
    // frunk index, then clears the per-recording bookkeeping (write cursor, stall/alloc
    // counters, ended/paused flags, file + intermediate-buffer positions). The
    // GPUDiskWriteStream link (mpStream @0x50) is intentionally left untouched --
    // StartNewStream owns it. Returns the freshly allocated StreamHeader (X360 r3).
    StreamHeader* WriteStream::ResetStream()
    {
        mHeaderMalloc.FreeAll();

        StreamHeader* lpHeader =
            static_cast<StreamHeader*>(mHeaderMalloc.Malloc(sizeof(StreamHeader)));
        mpStreamHeader = lpHeader;

        // Stamp the 8-byte magic ("REPLAY " + NUL). The X360 body is a byte copy that
        // runs through and including the terminating NUL of the rodata literal (ARTIST 0x8264D12C..0x8264D144:
        // one source pointer, destination as a fixed offset from it, `stbx`). A strcpy of a visible literal is
        // folded into one 8-byte move by the XDK, so the literal is held in a const pointer as ARTIST's loop needs.
        const char* const lpcMagic = "REPLAY ";
        std::strcpy(lpHeader->macMagicNumber, lpcMagic);

        lpHeader->miVersion      = 0;
        lpHeader->miNumFrunks    = 0;
        lpHeader->miFirstFrunk   = 0;
        lpHeader->mpFrameOffsets = 0;

        miCurrentWriteIndex  = 0; // @0x40
        miStallCount         = 0; // @0x44
        miFilePosition       = 0; // @0x54  (mpStream @0x50 deliberately untouched); ARTIST stores it third, 0x8264D164
        mbEnded              = false; // @0x48
        mbPaused             = false; // @0x49
        miNumFrunksAllocated = 0; // @0x4C
        miBufferPosition     = 0; // @0x58

        return lpHeader;
    }

    // @ 0x8264D190
    void WriteStream::InvalidateFrunksAhead(s32 liStartFrunk)
    {
        // ARTIST 0x8264D1B4..0x8264D22C re-reads mpStreamHeader and its offset table around every store into the
        // table (the flag write may alias the header), so every access goes through the member.
        s32 liIndex;

        // --- pass 1: void later frunks whose disk byte ranges are overwritten ---
        if (mpStreamHeader->mpFrameOffsets[liStartFrunk].miFrunkSize != 0)
        {
            const s32 liDataMin = mpStreamHeader->mpFrameOffsets[liStartFrunk].miFileOffset;
            const s32 liDataMax = mpStreamHeader->mpFrameOffsets[liStartFrunk].miFrunkSize + liDataMin - 1;

            for (liIndex = liStartFrunk + 1; liIndex < mpStreamHeader->miNumFrunks; ++liIndex)
            {
                if (mpStreamHeader->mpFrameOffsets[liIndex].miFileOffset > liDataMax)
                    break;

                mpStreamHeader->mpFrameOffsets[liIndex].mxFlags |= KU_FLAG_VOID;
            }
        }

        // --- pass 2: advance the ring start past leading voided non-keyframes ---
        // Walk the ring from the current first frunk, counting frunks that are either
        // voided or not a keyframe, and stop at the first live keyframe (a frame the
        // stream can be replayed from). Everything skipped is dropped from the count.
        for (liIndex = 0; liIndex < mpStreamHeader->miNumFrunks; ++liIndex)
        {
            const s32 liFrunkIndex = (mpStreamHeader->miFirstFrunk + liIndex) % KI_MAX_FRUNKS;
            const u16 luFlags = mpStreamHeader->mpFrameOffsets[liFrunkIndex].mxFlags;

            if ((luFlags & KU_FLAG_VOID) == 0 && (luFlags & KU_FLAG_KEYFRAME) != 0)
            {
                mpStreamHeader->miFirstFrunk = liFrunkIndex;
                mpStreamHeader->miNumFrunks -= liIndex;
                return;
            }
        }
    }

    // ARTIST 8264D2D0..8264D50C. The replay rate is 60.0f at 82004C6C.
    // 82F2A638 starts at one and prevents the original diagnostic recursion
    // from reporting the same invalid range twice.
    void WriteStream::ResetStartFrame(f32 lfNumSecondsInPast)
    {
        static bool sbReportOutOfRange = true;
        const s32 liFramesInPast = static_cast<s32>(lfNumSecondsInPast * 60.0f);   // 60.0f @0x82004C6C (ARTIST 0x8264D2EC)
        if (mpStreamHeader->miNumFrunks <= liFramesInPast)
            return;

        const s32 liFirst = mpStreamHeader->miFirstFrunk;
        s32 liNewStartFrunk = liFirst;
        for (s32 liIndex = 0; liIndex < mpStreamHeader->miNumFrunks - liFramesInPast; ++liIndex)
        {
            const s32 liFrunkIndex = (mpStreamHeader->miFirstFrunk + liIndex) % KI_MAX_FRUNKS;
            const StreamOffset& lOffset = mpStreamHeader->mpFrameOffsets[liFrunkIndex];
            if ((lOffset.mxFlags & KU_FLAG_KEYFRAME) != 0 && (lOffset.mxFlags & KU_FLAG_VOID) == 0)
                liNewStartFrunk = liFrunkIndex;
        }
        s32 liNewNumFrunks = mpStreamHeader->miFirstFrunk + mpStreamHeader->miNumFrunks;
        if (liNewStartFrunk >= liFirst)
            liNewNumFrunks = liNewNumFrunks - liNewStartFrunk;
        else
            liNewNumFrunks = liNewNumFrunks - liNewStartFrunk - KI_MAX_FRUNKS;
        if (liNewNumFrunks > KI_MAX_FRUNKS || liNewNumFrunks < 0)
        {
            if (!sbReportOutOfRange)
                return;
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                *CgsDev::Log::gpDebugPrint << "New num frunks gone out of range: "
                                         << liNewNumFrunks << " - re-calling function\n";
            sbReportOutOfRange = false;
            ResetStartFrame(lfNumSecondsInPast);
            sbReportOutOfRange = true;
            CGS_FAIL_STREAM_AT("New num frunks is out of range: " << liNewNumFrunks << "\n", CGS_ARTIST_FILE, 447);
        }
        mpStreamHeader->miNumFrunks = liNewNumFrunks;
        mpStreamHeader->miFirstFrunk = liNewStartFrunk;
    }
    // The original private Write is inlined in AddFrunk. Failure neither copies
    // partial bytes nor advances the cursor; the enclosing AddFrunk records the stall.
    s32 WriteStream::Write(void* lpData, s32 liSize)
    {
        if (KI_INTERMEDIATEBUFFERSIZE - miBufferPosition >= liSize)
        {
            std::memcpy(mpcIntermediateBuffer + miBufferPosition, lpData, liSize);
            miBufferPosition += liSize;
            return liSize;
        }
        return 0;
    }

    // ARTIST 8265EB70..F0F0. The GPU sink consumes 64 KiB-rounded byte spans; the
    // index stores the unrounded payload size. Padding bytes are not zero-filled.
    void WriteStream::AddFrunk(s64 liFrameIndex, f32 lfFrameTime,
                               FrunkSerialiserEntry* lpEntries, void** lppBlocks,
                               s32 liNumBlocks, bool lbIsKeyFrame)
    {
        // ARTIST 0x8265EBCC / 0x8265EC30 / 0x8265EC90 / 0x8265ECF0: streamed asserts, lines 137..140.
        CGS_ASSERT_STREAM_AT(!mbEnded, "Stream has ended - need to start it again!\n", CGS_ARTIST_FILE, 137);
        CGS_ASSERT_STREAM_AT(!mbPaused, "Stream is paused - must continue it first\n", CGS_ARTIST_FILE, 138);
        CGS_ASSERT_STREAM_AT(lppBlocks != 0, "No blocks passed in\n", CGS_ARTIST_FILE, 139);
        CGS_ASSERT_STREAM_AT(lpEntries != 0, "No block sizes in\n", CGS_ARTIST_FILE, 140);

        s32 liWritten;     // DWARF cpp:117
        s32 liRequired;    // DWARF cpp:118
        u16 luFlags = 0;   // DWARF cpp:119 (0x8265ED4C: zero from the register that holds 0)
        StreamOffset* lpNewEntry;
        if (miNumFrunksAllocated < KI_MAX_FRUNKS)
        {
            lpNewEntry = static_cast<StreamOffset*>(mHeaderMalloc.Malloc(sizeof(StreamOffset)));
            CGS_ASSERT_STREAM_AT(lpNewEntry != 0, "Failed to allocate memory for new offset entry\n", CGS_ARTIST_FILE, 151);   // 0x8265ED70
            if (mpStreamHeader->mpFrameOffsets == 0)
                mpStreamHeader->mpFrameOffsets = lpNewEntry;
            ++miNumFrunksAllocated;
        }
        else
        {
            CGS_ASSERT_STREAM_AT(mpStreamHeader->miNumFrunks <= KI_MAX_FRUNKS,
                                 "Should never go past max frames\n", CGS_ARTIST_FILE, 164);   // 0x8265EDF0
            lpNewEntry = &mpStreamHeader->mpFrameOffsets[miCurrentWriteIndex];
        }

        if (lbIsKeyFrame)
            luFlags = KU_FLAG_KEYFRAME;
        lpNewEntry->mfFrameTime = lfFrameTime;
        lpNewEntry->miFrameNumber = liFrameIndex;
        lpNewEntry->mxFlags = luFlags;
        lpNewEntry->miFileOffset = miFilePosition;

        // ARTIST 0x8265EE80..0x8265EE9C copies the rodata literal "frk" (0x8209F068) byte by byte through its NUL.
        // Reviewer bmFull17/AL: the const-pointer + strcpy form (96.9) needed a local AddFrunk's DWARF does not declare;
        // this pre-existing loop is kept until a form with only the DWARF locals reaches the same code.
        static const char KacFrunkMagic[4] = {'f','r','k','\0'};
        for (s32 liByte = 0; ; ++liByte)
        {
            mCurrentFrunk.macMagicNumber[liByte] = KacFrunkMagic[liByte];
            if (KacFrunkMagic[liByte] == '\0')
                break;
        }
        mCurrentFrunk.miFrameNumber = liFrameIndex;
        mCurrentFrunk.mfFrameTime = lfFrameTime;
        mCurrentFrunk.miNumSerialisers = liNumBlocks;
        mCurrentFrunk.mxFlags = luFlags;

        liWritten = Write(&mCurrentFrunk, static_cast<s32>(sizeof(FrunkHeader)));
        const s32 liEntriesSize = liNumBlocks * static_cast<s32>(sizeof(FrunkSerialiserEntry));
        liRequired = static_cast<s32>(sizeof(FrunkHeader)) + liEntriesSize;
        liWritten += Write(lpEntries, liEntriesSize);
        for (s32 liIndex = 0; liIndex < liNumBlocks; ++liIndex)
        {
            liRequired += lpEntries[liIndex].miSize;
            liWritten += Write(lppBlocks[liIndex], lpEntries[liIndex].miSize);
        }

        bool lbSuccess = liRequired == liWritten;
        if (lbSuccess)
            lbSuccess = mpStream->AddBlock(lpNewEntry->miFileOffset,
                reinterpret_cast<const u8*>(mpcIntermediateBuffer), (liWritten + 0xFFFF) & ~0xFFFF);
        if (lbSuccess)
        {
            lpNewEntry->miFrunkSize = liWritten;
            miFilePosition += (liWritten + 0xFFFF) & ~0xFFFF;
        }
        else
        {
            lpNewEntry->miFrunkSize = 0;
            lpNewEntry->mxFlags |= KU_FLAG_VOID;
            ++miStallCount;
        }

        if (mpStreamHeader->miNumFrunks < KI_MAX_FRUNKS)
            ++mpStreamHeader->miNumFrunks;
        else
            mpStreamHeader->miFirstFrunk = (miCurrentWriteIndex + 1) % KI_MAX_FRUNKS;
        InvalidateFrunksAhead(miCurrentWriteIndex);
        ++miCurrentWriteIndex;
        if (miCurrentWriteIndex >= KI_MAX_FRUNKS)
        {
            CGS_ASSERT_STREAM_AT(miCurrentWriteIndex == KI_MAX_FRUNKS,
                                 "Should never go past max frames for write index\n", CGS_ARTIST_FILE, 253);   // 0x8265F084
            miCurrentWriteIndex = 0;
            miFilePosition = 0;
        }
        miBufferPosition = 0;
    }

}
