#include "GameSource/Replays/Stream/BrnReplayDiskReadStream.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Stream/BrnReplayDiskReadStream.cpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/System/FileSystem/CgsDeviceManager.h" // DeviceManager, GetDeviceManager
#include <cstddef>

// Reconstructed from BURNOUT_X360_ARTIST.XEX. Control flow, the ring/loop arithmetic,
// the status flags and every assert message are taken from the X360 asm; the DecFIGS
// BrnReplayDiskReadStream.h DWARF supplies the member/enum names. See the header for the
// field-order/offset map. Raw-image holes are cited at their recovered bodies.

// SDK declarations come from the stream header. The byte-storage mutex layout
// remains unresolved; these casts identify its native critical-section prefix.

namespace BrnReplays
{
    // Inlined in ARTIST ReplayModule::Construct @0x82656E20. Keep the
    // unidentified dword because the original stores -1 at stream+0x13C.
    void DiskReadStream::Construct()
    {
        mUnidentified13C = -1;
        meStatus = E_STATUS_CLOSED;
        for (s32 liIndex = 0; liIndex < KI_MAX_STREAM_BLOCKS; ++liIndex)
            maBlocks[liIndex].mpOwner = this;
        miLoopStart = 0;
        miLoopEnd = 0;
    }

    // ARTIST 82659E20..82659EB0 (raw image). Close is idempotent at the
    // request boundary: the original emits a channel-one warning for repeats.
    void DiskReadStream::Close()
    {
        RtlEnterCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
        if (meStatus != E_STATUS_CLOSED && !mbWaitingToClose)
        {
            mbWaitingToClose = true;
            Service();
        }
        else if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "WARNING: Attempt to close a stream that is already closed or closing - ignoring request\n";
        }
        RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
    }

    // ARTIST 82653968..826539B4 (raw image). Closing uses the urgent file
    // priority, not the current read priority; submission does not clear state.
    bool DiskReadStream::SubmitCloseRequest()
    {
        CgsFileSystem::GetDeviceManager()->Close(mHandle, &DiskReadStream::CloseCallback,
                                                this, miUrgentPriority);
        ++miPendingOperationCount;
        return true;
    }

    // ARTIST 8265A340. The handle is unused. Completion size stays 64-bit
    // in the stream and is narrowed only when stored in the block's end cursor.
    void DiskReadStream::OnRead(s32 liResult, CgsFileSystem::Handle /*lHandle*/,
                                u64 luSize, void* lpContext)
    {
        RtlEnterCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
        CGS_ASSERT_STREAM_AT(meStatus != E_STATUS_CLOSED, "Incorrect stream state\n", CGS_ARTIST_FILE, 807);
        CGS_ASSERT_STREAM_AT(miPendingOperationCount > 0,
                             "Received file event with 0 pending operations\n", CGS_ARTIST_FILE, 808);
        ReadStreamBlock* lpBlock = static_cast<ReadStreamBlock*>(lpContext);
        CGS_ASSERT_STREAM_AT((lpBlock - maBlocks) >= 0 && (lpBlock - maBlocks) < KI_MAX_STREAM_BLOCKS,
                             "Stream block " << static_cast<s32>(lpBlock - maBlocks) << " is out of range\n",
                             CGS_ARTIST_FILE, 809);
        switch (liResult)
        {
        case -2:
            meStatus = E_STATUS_ERROR;
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                *CgsDev::Log::gpDebugPrint << "Warning: read failed on: " << macFileName << "\n";
            break;
        case -1:
            meStatus = E_STATUS_OPEN;
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                *CgsDev::Log::gpDebugPrint << "Warning: read cancelled on: " << macFileName << "\n";
            break;
        case 0:
            muLastReadSize = luSize;
            lpBlock->miDataEnd = static_cast<s32>(muLastReadSize);
            lpBlock->muFlags = KU_RSBFLAG_FULL;
            if (muLastReadSize != static_cast<u64>(static_cast<s64>(miBlockSize)))
            {
                CGS_ASSERT_STREAM_AT(muLastReadSize == 0, "Expected file to be multiple of block size\n",
                                     CGS_ARTIST_FILE, 825);
                lpBlock->muFlags |= KU_RSBFLAG_EOF;
                miNextInputPosition = 0;
            }
            break;
        default:
            CGS_FAIL_STREAM_AT("Unhandled response: " << liResult << "\n", CGS_ARTIST_FILE, 848);
            break;
        }
        --miPendingOperationCount;
        --miInputRequestCount;
        Service();
        RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
    }

    // ARTIST 82650D70. Failure still closes the stream; cancellation returns
    // it to OPEN. An unhandled result asserts and retains the previous state.
    void DiskReadStream::OnClose(s32 liResult, CgsFileSystem::Handle /*lHandle*/,
                                 u64 /*luSize*/, void* /*lpContext*/)
    {
        RtlEnterCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
        CGS_ASSERT_STREAM_AT(meStatus != E_STATUS_CLOSED, "Incorrect stream state\n", CGS_ARTIST_FILE, 878);
        CGS_ASSERT_STREAM_AT(miPendingOperationCount > 0,
                             "Received stream event with 0 pending operations\n", CGS_ARTIST_FILE, 879);
        switch (liResult)
        {
        case -2:
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                *CgsDev::Log::gpDebugPrint << "WARNING: Close failed on: " << macFileName << "\n";
            meStatus = E_STATUS_CLOSED;
            break;
        case -1:
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                *CgsDev::Log::gpDebugPrint << "WARNING: Close cancelled on: " << macFileName << "\n";
            meStatus = E_STATUS_OPEN;
            break;
        case 0:
            meStatus = E_STATUS_CLOSED;
            break;
        default:
            CGS_FAIL_STREAM_AT("Unhandled response: " << liResult << "\n", CGS_ARTIST_FILE, 908);
            break;
        }
        --miPendingOperationCount;
        RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
    }

    // =====================================================================================
    // ResetStreamBlocks @ 0x8264D8C0 -- clear the ring and reset its cursors/counters.
    // =====================================================================================
    void DiskReadStream::ResetStreamBlocks()
    {
        CGS_ASSERT_STREAM_AT(!mbLockedForRead,
                             "Can not reset stream while locked for read\n", CGS_ARTIST_FILE, 237);
        CGS_ASSERT_STREAM_AT(miInputRequestCount == 0,
                             "Can not reset while input requests are occuring\n", CGS_ARTIST_FILE, 238);
        CGS_ASSERT_STREAM_AT(miPendingOperationCount == 0,
                             "Can not reset while pending operations are occuring\n", CGS_ARTIST_FILE, 239);

        for (s32 liIndex = 0; liIndex < miNumBlocks; ++liIndex)
        {
            maBlocks[liIndex].miFilePos   = 0;
            maBlocks[liIndex].muFlags     = KU_RSBFLAG_EMPTY;
            maBlocks[liIndex].miDataStart = 0;
            maBlocks[liIndex].miDataEnd   = 0;
            maBlocks[liIndex].miStreamPos = liIndex * miBlockSize;
        }

        miBlocksUsed     = 0;
        mbServiced       = false;
        miOutputBlock    = 0;
        miInputBlock     = 0;
        mbAdjustingRange = false;
    }

    // =====================================================================================
    // Service @ 0x82659D40 -- refresh the priority, then (once idle) close / rebuild the
    // range / submit the next read as the current state demands.
    // =====================================================================================
    void DiskReadStream::Service()
    {
        if (!mbAdjustingRange && !mbWaitingToClose && mbServiced)
            return;

        miCurrentPriority = GetCurrentFilePriority();

        if (miPendingOperationCount > 0)
            return;

        if (mbWaitingToClose)
        {
            if (SubmitCloseRequest())
                mbWaitingToClose = false;
            return;
        }

        if (mbAdjustingRange)
        {
            ResetStreamBlocks();
            mbAdjustingRange = false;
        }

        if (meStatus != E_STATUS_CLOSED && meStatus != E_STATUS_ERROR)
            SubmitReadRequest();
    }

    // =====================================================================================
    // SetRange @ 0x82659EB8 -- set the looping read window and flag a ring rebuild.
    // =====================================================================================
    void DiskReadStream::SetRange(s32 liStartFilePos, s32 liEndFilePos)
    {
        RtlEnterCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));

        CGS_ASSERT_STREAM_AT(meStatus == E_STATUS_OPEN,
                             "Invalid state to do set range\n", CGS_ARTIST_FILE, 460);
        CGS_ASSERT_STREAM_AT(!mbLockedForRead,
                             "Can not set range while locked for read\n", CGS_ARTIST_FILE, 461);

        miLoopStart         = liStartFilePos;
        miLoopEnd           = liEndFilePos;
        mbAdjustingRange    = true;
        miNextInputPosition = miLoopStart;
        miReadPosition      = miLoopStart;

        Service();
        RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
    }

    // =====================================================================================
    // SubmitReadRequest @ 0x8264DA80 -- issue the next async disk Read into the current
    // input slot; advance the ring and the wrapped next-input position.
    // =====================================================================================
    bool DiskReadStream::SubmitReadRequest()
    {
        if (miBlocksUsed >= miNumBlocks)
            return false;

        CGS_ASSERT_STREAM_AT(meStatus == E_STATUS_OPEN,
                             "Attempting to service a none-open stream\n", CGS_ARTIST_FILE, 351);
        CGS_ASSERT_STREAM_AT(maBlocks[miInputBlock].muFlags == KU_RSBFLAG_EMPTY,
                             "Should never be loading into a none-empty block\n", CGS_ARTIST_FILE, 354);

        maBlocks[miInputBlock].miFilePos   = miNextInputPosition;
        maBlocks[miInputBlock].miDataEnd   = 0;
        maBlocks[miInputBlock].miDataStart = 0;
        maBlocks[miInputBlock].muFlags     = KU_RSBFLAG_READING;

        // ARTIST 0x8264DBDC..0x8264DC34 evaluates every argument (priority first) before it calls
        // GetDeviceManager().
        CgsFileSystem::GetDeviceManager()->Read(mHandle,
                                                static_cast<u64>(miNextInputPosition),
                                                mpBuffer + maBlocks[miInputBlock].miStreamPos,
                                                static_cast<u32>(miBlockSize),
                                                &DiskReadStream::ReadCallback,
                                                &maBlocks[miInputBlock],
                                                miCurrentPriority);

        miInputBlock = (miInputBlock + 1) % miNumBlocks;
        ++miBlocksUsed;
        ++miPendingOperationCount;
        ++miInputRequestCount;

        miNextInputPosition += miBlockSize;
        if (miNextInputPosition == miLoopEnd)
            miNextInputPosition = miLoopStart;

        return true;
    }

    // =====================================================================================
    // ReadBlock @ 0x8265CE08 -- deliver liDataSize bytes from file position
    // liFilePosition out of the buffered ring, or kick Service and report "not yet".
    // =====================================================================================
    bool DiskReadStream::ReadBlock(s32 liFilePosition, void* lpData, s32 liDataSize)
    {
        RtlEnterCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));

        CGS_ASSERT_STREAM_AT((liFilePosition % miBlockSize) == 0,
                             "Must specify file pos that is multiple of stream block size\n", CGS_ARTIST_FILE, 131);
        CGS_ASSERT_STREAM_AT((liDataSize % miBlockSize) == 0,
                             "Must specify read blocks size that is multiple of stream block size\n",
                             CGS_ARTIST_FILE, 132);

        // Drop leading buffered slots that no longer hold the requested position; a slot not yet
        // loaded means the data is not ready (ARTIST 0x8265CF70 jumps straight to the Service tail).
        if (miBlocksUsed > 0)
        {
            do
            {
                if ((maBlocks[miOutputBlock].muFlags & KU_RSBFLAG_FULL) == 0)
                {
                    Service();
                    RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
                    return false;
                }
                if (maBlocks[miOutputBlock].miFilePos == liFilePosition)
                    break;

                maBlocks[miOutputBlock].muFlags = KU_RSBFLAG_EMPTY;
                --miBlocksUsed;
                miOutputBlock = (miOutputBlock + 1) % miNumBlocks;
            }
            while (miBlocksUsed > 0);
        }

        // Enough whole blocks buffered, and enough readable bytes within them?
        s32 liNumBlocksRequired = liDataSize / miBlockSize;   // DWARF cpp:396
        if (miBlocksUsed < liNumBlocksRequired)
        {
            Service();
            RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
            return false;
        }

        s32 liAvailable = 0;
        s32 liIndex = 0;
        while (liIndex < miBlocksUsed)
        {
            s32 liBlockIndex = (miOutputBlock + liIndex) % miNumBlocks;
            if ((maBlocks[liBlockIndex].muFlags & KU_RSBFLAG_FULL) == 0)
                break;
            ++liIndex;
            liAvailable += maBlocks[liBlockIndex].miDataEnd - maBlocks[liBlockIndex].miDataStart;
        }

        if (liAvailable < liDataSize)
        {
            Service();
            RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
            return false;
        }

        if (lpData != 0)
        {
            char* lpcBuffer = static_cast<char*>(lpData);
            liIndex = 0;
            while (liIndex < liDataSize)
            {
                void* lpBlockData;
                s32   liBlockSize;
                CGS_ASSERT_AT(StartAsyncReadInternal(&lpBlockData, &liBlockSize),
                              "Failed to read data\n", CGS_ARTIST_FILE, 209);
                CGS_ASSERT_STREAM_AT(liBlockSize >= miBlockSize, "Data too small\n", CGS_ARTIST_FILE, 211);

                XMemCpy(lpcBuffer, lpBlockData, static_cast<size_t>(miBlockSize));
                lpcBuffer += miBlockSize;
                StopAsyncReadInternal(miBlockSize);
                liIndex += miBlockSize;
            }
        }

        RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
        return true;
    }

    // =====================================================================================
    // ReadCallback @ 0x8265A670 -- async read completion. The context is the ring slot;
    // its owner back-pointer is the stream that OnRead runs on.
    // =====================================================================================
    void DiskReadStream::ReadCallback(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext)
    {
        ReadStreamBlock* lpBlock = static_cast<ReadStreamBlock*>(lpContext);
        CGS_ASSERT_STREAM_AT(lpBlock != 0,
                             "Invalid stream block\n", CGS_ARTIST_FILE, 945);
        CGS_ASSERT_STREAM_AT(lpBlock->mpOwner != 0,
                             "Invalid stream\n", CGS_ARTIST_FILE, 946);
        lpBlock->mpOwner->OnRead(liResult, lHandle, luSize, lpContext);
    }

    // =====================================================================================
    // CloseCallback @ 0x82650F98 -- async close completion. The context is the stream.
    // =====================================================================================
    void DiskReadStream::CloseCallback(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext)
    {
        CGS_ASSERT_STREAM_AT(lpContext != 0, "Invalid stream\n", CGS_ARTIST_FILE, 962);
        static_cast<DiskReadStream*>(lpContext)->OnClose(liResult, lHandle, luSize, lpContext);
    }

    // =====================================================================================
    // ChopEOFBlocks @ 0x8264DCD0 -- retire fully-consumed FULL slots at the ring front.
    // =====================================================================================
    void DiskReadStream::ChopEOFBlocks()
    {
        while (miBlocksUsed > 0)
        {
            if ((maBlocks[miOutputBlock].muFlags & KU_RSBFLAG_FULL) == 0)
                break;
            if (maBlocks[miOutputBlock].miDataEnd != maBlocks[miOutputBlock].miDataStart)
                break;

            maBlocks[miOutputBlock].muFlags = KU_RSBFLAG_EMPTY;
            --miBlocksUsed;
            miOutputBlock = (miOutputBlock + 1) % miNumBlocks;
        }
    }

    // =====================================================================================
    // GetAmountOfDataInBuffer @ 0x82650CB8 -- readable bytes held across the contiguous run
    // of FULL slots from the output cursor.
    // =====================================================================================
    u32 DiskReadStream::GetAmountOfDataInBuffer()
    {
        RtlEnterCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));

        s32 liAmount = 0;
        s32 li = 0;
        while (li < miBlocksUsed)
        {
            s32 liBlockIndex = (miOutputBlock + li) % miNumBlocks;
            if ((maBlocks[liBlockIndex].muFlags & KU_RSBFLAG_FULL) == 0)
                break;
            ++li;
            liAmount += maBlocks[liBlockIndex].miDataEnd - maBlocks[liBlockIndex].miDataStart;
        }

        RtlLeaveCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex));
        return liAmount;
    }

    // =====================================================================================
    // GetCurrentFilePriority @ 0x826526E0 -- pick the relaxed priority while the buffer is
    // serviced or at least a quarter full, otherwise the urgent priority.
    // =====================================================================================
    s32 DiskReadStream::GetCurrentFilePriority()
    {
        // Same shape as the sibling CgsFileSystem::StreamDeviceDiskRead::GetCurrentFilePriority 0x828E0F70 (exact), whose DWARF
        // lists the two double locals lfBufferSize / lfAmountInBuffer (CgsStreamDeviceDiskRead.h:336 / :337): ARTIST converts
        // miBufferSize BEFORE it calls GetAmountOfDataInBuffer (0x82652704..0x82652718) and has one exit, the normal priority.
        if (!mbServiced)
        {
            f64 lfBufferSize = static_cast<f64>(miBufferSize);
            f64 lfAmountInBuffer = static_cast<f64>(GetAmountOfDataInBuffer());
            if (lfAmountInBuffer / lfBufferSize < 0.25)
                return miUrgentPriority;
        }
        return miNormalPriority;
    }

    // =====================================================================================
    // StartAsyncReadInternal @ 0x8264DD80 -- lock the contiguous run of loaded blocks at the
    // output cursor for direct reading, handing back a pointer/size, or report "not ready".
    // =====================================================================================
    bool DiskReadStream::StartAsyncReadInternal(void** lppData, s32* lpiSize)
    {
        CGS_ASSERT_STREAM_AT(meStatus == E_STATUS_OPEN,
                             "Can only start a read if open\n", CGS_ARTIST_FILE, 550);
        CGS_ASSERT_STREAM_AT(!mbLockedForRead,
                             "Already reading data\n", CGS_ARTIST_FILE, 551);

        *lppData = 0;
        *lpiSize = 0;

        if (miBlocksUsed == 0)
            return false;
        if (mbAdjustingRange)
            return false;

        ChopEOFBlocks();

        // Scan forward (no wrap) over the run of FULL slots starting at the output cursor.
        s32 li;
        for (li = miOutputBlock; li < miNumBlocks; ++li)
        {
            if ((maBlocks[li].muFlags & KU_RSBFLAG_FULL) == 0)
                break;
        }

        if (li == miOutputBlock)
            return false;

        const s32 liLastBlock = li - 1;
        s32 liAvailable = 0;
        for (li = miOutputBlock; li <= liLastBlock; ++li)
            liAvailable += maBlocks[li].miDataEnd - maBlocks[li].miDataStart;

        if (liAvailable == 0)
            return false;

        *lppData = mpBuffer + maBlocks[miOutputBlock].miDataStart + maBlocks[miOutputBlock].miStreamPos;
        *lpiSize = liAvailable;
        mbLockedForRead = true;
        return true;
    }

    // =====================================================================================
    // StopAsyncReadInternal @ 0x8265A000 -- release liBlockSize bytes previously locked by
    // StartAsyncReadInternal, retiring whole slots and partially advancing the last, then
    // advance the read position and re-service.
    // =====================================================================================
    void DiskReadStream::StopAsyncReadInternal(s32 liBlockSize)
    {
        CGS_ASSERT_STREAM_AT(meStatus == E_STATUS_OPEN,
                             "Can only start a read if open\n", CGS_ARTIST_FILE, 637);
        CGS_ASSERT_STREAM_AT(mbLockedForRead,
                             "Already reading data\n", CGS_ARTIST_FILE, 638);
        CGS_ASSERT_STREAM_AT(miBlocksUsed > 0,
                             "No blocks used but somehow started a read operation?\n", CGS_ARTIST_FILE, 639);

        s32 liRemaining = liBlockSize;
        if (liRemaining > 0)
        {
            do
            {
                CGS_ASSERT_STREAM_AT(miOutputBlock < miNumBlocks,
                                     "Gone past end of buffer\n", CGS_ARTIST_FILE, 648);
                CGS_ASSERT_STREAM_AT((maBlocks[miOutputBlock].muFlags & KU_RSBFLAG_FULL) != 0,
                                     "Block not loaded\n", CGS_ARTIST_FILE, 649);

                s32 liBlockRemaining = maBlocks[miOutputBlock].miDataEnd - maBlocks[miOutputBlock].miDataStart;
                if (liBlockRemaining > liRemaining)
                {
                    maBlocks[miOutputBlock].miDataStart += liRemaining;
                    break;
                }

                liRemaining -= liBlockRemaining;
                maBlocks[miOutputBlock].miDataStart = maBlocks[miOutputBlock].miDataEnd;
                maBlocks[miOutputBlock].muFlags     = KU_RSBFLAG_EMPTY;
                ++miOutputBlock;
                --miBlocksUsed;
            }
            while (liRemaining > 0);
        }

        miOutputBlock   = miOutputBlock % miNumBlocks;
        mbLockedForRead = false;
        miReadPosition += static_cast<u32>(liBlockSize);

        Service();
    }
}

#undef CGS_ARTIST_FILE
