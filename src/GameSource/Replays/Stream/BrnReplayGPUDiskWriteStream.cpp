#include "GameSource/Replays/Stream/BrnReplayGPUDiskWriteStream.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Stream/BrnReplayGPUDiskWriteStream.cpp"
#include <cstring> // memcpy / memset
#include <xtl.h> // native ntdll critical-section storage contract
#define CGS_ARTIST_BRNREPLAYGPUDISKWRITESTREAM_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\stream\\BrnReplayGPUDiskWriteStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLogChannelOutput.h"
#include "GameShared/GameClasses/System/FileSystem/CgsDeviceManager.h" // DeviceManager, GetDeviceManager

// The class layout, control flow, status constants and ring arithmetic are recovered from the
// console build; no original header or source exists for this TU. See the header for the
// offset map.

// ARTIST 8265C38C passes the embedded critical section at +0x3180.

namespace BrnReplays
{
    GPUDiskWriteStream::GPUDiskWriteStream()
    {
        CGS_STATIC_ASSERT((sizeof(FutexPlatformStorage) == 0x20), "native futex storage");
        CGS_STATIC_ASSERT((offsetof(GPUDiskWriteStream, mRelocatorParams) == 0x2130), "native relocator parameter offset");
        CGS_STATIC_ASSERT((offsetof(GPUDiskWriteStream, mLock) == 0x3180), "native stream lock offset");
        CGS_STATIC_ASSERT((offsetof(GPUDiskWriteStream, macFileName) == 0x31A0), "native stream filename offset");
        CGS_STATIC_ASSERT((offsetof(GPUDiskWriteStream, miState) == 0x35D0), "native stream state offset");
        RtlInitializeCriticalSection(&mLock.mCriticalSection);
    }

    // ---- file-scope debug toggles. ----
    // The three byte toggles gate the write/transfer pipeline. ARTIST initializes
    // 0x82F2A598..0x82F2A59A to 1, 1, 1 in the image.
    // External linkage, not `static`: ARTIST re-materialises each byte's address (Dispatch 0x8265C8DC / 0x8265CAA8:
    // `lis r11,-0x7d0d ; lbz r11,-0x5a67(r11)` per use) where the XDK reaches TU-owned statics through one anchor
    // register. PROVISIONAL NAMES: no DWARF/PS3/SDK name found; ARTIST bytes 0x82F2A598 / 599 / 59A.
    bool gbEnablePrimaryTransfer   = true;
    bool gbEnableSecondaryTransfer = true;
    bool gbEnableWriteRequests     = true;
    // ARTIST initializer 0x82C5F4B8 constructs the object at 0x82F2A62C with
    // the LogChannelOutput vtable 0x82014B8C and the default channel at +8.
    static CgsDev::Log::LogChannelOutput gGpuDiskWriteLog;

    // =====================================================================================
    // Construct -- seed the rings and clear the handle/state.
    // =====================================================================================
    void GPUDiskWriteStream::Construct()
    {
        mHandle.Clear(); // +0x35E0
        miState   = 0;   // +0x35D0

        // Seed every ring slot's / global block's owner back-pointer to `this`.
        for (s32 li = 0; li < KI_NUM_GLOBAL_BLOCKS; ++li)
            maGlobalBlocks[li].mpStream = this;
        for (s32 li = 0; li < KI_PRIMARY_BLOCKS; ++li)
            maPrimaryBlocks[li].mpStream = this;
        for (s32 li = 0; li < KI_SECONDARY_BLOCKS; ++li)
            maSecondaryBlocks[li].mpStream = this;
        for (s32 li = 0; li < KI_TERTIARY_BLOCKS; ++li)
            maTertiaryBlocks[li].mpStream = this;

        mRelocator.Construct();
        gGpuDiskWriteLog.SetChannel(CgsDev::Log::LogChannelOutput::CHANNEL0);
    }

    // =====================================================================================
    // AllocateGlobalBlock -- pop a free global-block index off the free-list.
    // =====================================================================================
    s32 GPUDiskWriteStream::AllocateGlobalBlock()
    {
        CGS_ASSERT_AT(miGlobalBlocksFree > 0, "miGlobalBlocksFree > 0", CGS_ARTIST_BRNREPLAYGPUDISKWRITESTREAM_FILE, 252);
        --miGlobalBlocksFree;
        ++miGlobalBlocksUsed;
        return maGlobalBlockFreeList[miGlobalBlocksFree];
    }

    // =====================================================================================
    // FreeGlobalBlock -- push a global-block index back onto the free-list.
    // =====================================================================================
    void GPUDiskWriteStream::FreeGlobalBlock(s32 liGlobalBlock)
    {
        CGS_ASSERT_AT(miGlobalBlocksUsed > 0, "miGlobalBlocksUsed > 0", CGS_ARTIST_BRNREPLAYGPUDISKWRITESTREAM_FILE, 270);
        maGlobalBlockFreeList[miGlobalBlocksFree] = liGlobalBlock;
        ++miGlobalBlocksFree;
        --miGlobalBlocksUsed;
    }

    // =====================================================================================
    // AddBlock -- queue liDataSize bytes (a multiple of 64 KiB) of frunk data from
    // lpData at on-disk offset liFilePosition into the primary ring. Returns false if the pool is
    // full. Called by BrnReplays::WriteStream::AddFrunk. The parameter and the two block-count locals
    // carry the names DWARF gives the sibling DiskWriteStream::AddBlock (BrnReplayDiskWriteStream.h:123,
    // .cpp:325 / :326).
    // =====================================================================================
    bool GPUDiskWriteStream::AddBlock(s32 liFilePosition, const u8* lpData, s32 liDataSize)
    {
        RtlEnterCriticalSection(&mLock.mCriticalSection);

        CGS_ASSERT_STREAM_AT((liDataSize % KI_BLOCK_SIZE) == 0, "Data size must be a multiple of " << KI_BLOCK_SIZE << "\n",
                             CGS_ARTIST_FILE, 207);

        // The frunk must start with the "frk" magic (ARTIST 0x8265C440: the inlined byte compare of memcmp over 3 bytes).
        CGS_ASSERT_STREAM_AT(std::memcmp(lpData, "frk", 3) == 0, "Attempting to add invalid frunk\n", CGS_ARTIST_FILE, 208);

        s32 liBlocksNeeded = liDataSize / KI_BLOCK_SIZE;
        s32 liBlocksAvailable = miNumGlobalBlocks - miBlocksInPrimary;

        // Reject if it would overflow the pool or the free budget. ARTIST lays the two rejections out as
        // separate statements: the first one's unlock-and-return sits right after its test and the
        // second jumps back to it (0x8265C4FC / 0x8265C500 / 0x8265C51C), as with two `if (...) return`s.
        if (liBlocksNeeded > liBlocksAvailable)
        {
            RtlLeaveCriticalSection(&mLock.mCriticalSection);
            return false;
        }
        if (liBlocksNeeded > miGlobalBlocksFree)
        {
            RtlLeaveCriticalSection(&mLock.mCriticalSection);
            return false;
        }

        const u8* lpcBuffer = lpData;   // DWARF cpp:333 (the sibling AddBlock's char* cursor)
        for (s32 li = 0; li < liBlocksNeeded; ++li)
        {
            s32          liGlobalBlock = AllocateGlobalBlock();
            GlobalBlock& lGlobal       = maGlobalBlocks[liGlobalBlock];
            LocalBlock&  lLocalBlock   = maPrimaryBlocks[miPrimaryWriteIndex];

            CGS_ASSERT_AT(lLocalBlock.miGlobalBlockIndex == KI_INVALID_BLOCK,
                       "lLocalBlock.miGlobalBlockIndex == -1", CGS_ARTIST_FILE, 235);

            lGlobal.miOffset            = liFilePosition;
            lGlobal.miStatus            = KI_STATUS_PRIMARY;
            lGlobal.miPrimaryLocalIndex = miPrimaryWriteIndex;
            lLocalBlock.miGlobalBlockIndex = liGlobalBlock;

            std::memcpy(mpPrimaryData + lLocalBlock.miOffset, lpcBuffer, KI_BLOCK_SIZE);

            // The 4-byte frunk tag is a memcpy: ARTIST expands it after the block copy's call from a copy of the
            // pre-increment data pointer (`mr r11, r29` 0x8265C5B4, then four lbz/stb pairs 0x8265C5C8..0x8265C5E4).
            // Four byte assignments read the pointer before the increment and come out 4 bytes shorter.
            std::memcpy(lGlobal.maFrunk, lpcBuffer, sizeof(lGlobal.maFrunk));
            lpcBuffer += KI_BLOCK_SIZE;
            liFilePosition += KI_BLOCK_SIZE;

            miPrimaryWriteIndex = (miPrimaryWriteIndex + 1) % miNumGlobalBlocks;
            ++miBlocksInPrimary;
        }

        Service();
        RtlLeaveCriticalSection(&mLock.mCriticalSection);
        return true;
    }

    // =====================================================================================
    // Service -- drive the next disk op: a close once everything has drained,
    // otherwise the next write while the stream is open.
    // =====================================================================================
    void GPUDiskWriteStream::Service()
    {
        if (mbClosePending && miGlobalBlocksUsed == 0)
        {
            SubmitCloseRequest();
            mbClosePending = false;
            return;
        }

        if (miPendingOps < miBlocksInTertiary && miState == KI_STATE_OPEN)
        {
            if (gbEnableWriteRequests)
                SubmitWriteRequest();
        }
    }

    // =====================================================================================
    // SubmitCloseRequest -- issue the async disk Close on the file handle.
    // =====================================================================================
    bool GPUDiskWriteStream::SubmitCloseRequest()
    {
        CGS_ASSERT_STREAM_AT(!mHandle.IsNull(), "No handle\n", CGS_ARTIST_FILE, 646);   // ARTIST 0x8265391C

        CgsFileSystem::GetDeviceManager()->Close(mHandle,
                                                 &GPUDiskWriteStream::CloseCallback, this, KI_OP_PRIORITY);
        ++miPendingOps;
        return true;
    }

    // =====================================================================================
    // SubmitWriteRequest -- if a tertiary block is ready, stream it to disk.
    // =====================================================================================
    bool GPUDiskWriteStream::SubmitWriteRequest()
    {
        if (miBlocksInTertiary == 0)
            return false;

        LocalBlock& lLocalBlock = maTertiaryBlocks[miWriteSubmitIndex];
        CGS_ASSERT_AT(lLocalBlock.miGlobalBlockIndex >= 0, "lLocalBlock.miGlobalBlockIndex >= 0", CGS_ARTIST_FILE, 597);

        GlobalBlock& lGlobal = maGlobalBlocks[lLocalBlock.miGlobalBlockIndex];
        CGS_ASSERT_STREAM_AT(miState == KI_STATE_OPEN, "Attempting to service a none-open stream\n", CGS_ARTIST_FILE, 601);
        CGS_ASSERT_STREAM_AT((lGlobal.miStatus & 1) != 0, "Should never be writing from an empty block\n", CGS_ARTIST_FILE, 602);

        if (lGlobal.miStatus != KI_STATUS_TER_DONE)
            return false;

        // Validate the frunk magic still present in the tertiary copy: ARTIST copies the four bytes into the
        // 4-byte .bss scratch 0x82FFA770 (lwz / stw) and compares them with the global block's copy (an inlined
        // byte loop, the memcmp the loop's `*a - *b` result shows).
        static char sacFrunk[4];   // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82FFA770
        std::memcpy(sacFrunk, mpTertiaryData + lLocalBlock.miOffset, 4);
        CGS_ASSERT_STREAM_AT(std::memcmp(sacFrunk, lGlobal.maFrunk, 4) == 0,
                             "Invalid frunk has been written: LocalBlock=" << miWriteSubmitIndex
                             << ", GlobalBlock=" << lLocalBlock.miGlobalBlockIndex << "\n",
                             CGS_ARTIST_FILE, 614);

        lGlobal.miStatus = KI_STATUS_WRITING;
        CGS_ASSERT_STREAM_AT(!mHandle.IsNull(), "No handle\n", CGS_ARTIST_FILE, 623);

        CgsFileSystem::GetDeviceManager()->Write(mHandle,
                                                 static_cast<u64>(lGlobal.miOffset),
                                                 mpTertiaryData + lLocalBlock.miOffset,
                                                 KI_BLOCK_SIZE,
                                                 &GPUDiskWriteStream::WriteCallback, &lLocalBlock, KI_OP_PRIORITY);

        miWriteSubmitIndex = (miWriteSubmitIndex + 1) % miTertiaryRingSize;
        ++miPendingOps;
        return true;
    }

    // =====================================================================================
    // Dispatch -- per-frame pump. Run the relocator, reclaim drained blocks, and
    // build the relocator ops that copy primary->secondary then secondary->tertiary.
    // =====================================================================================
    void GPUDiskWriteStream::Dispatch()
    {
        RtlEnterCriticalSection(&mLock.mCriticalSection);

        if (mRelocator.Update(true, true))
        {
            // --- reclaim blocks whose secondary copy has completed (status bit (s&7)==7). ---
            if (miPrimaryInFlight > 0)   // the console reads +0x35D4 here
            {
                for (s32 li = 0; li < KI_NUM_GLOBAL_BLOCKS; ++li)
                {
                    GlobalBlock& lGlobal = maGlobalBlocks[li];
                    if ((lGlobal.miStatus & 7) == 7)
                    {
                        if (lGlobal.miSecondPass > 0)
                        {
                            --lGlobal.miSecondPass;
                        }
                        else
                        {
                            // ARTIST 0x8265C6E8..: the inlined byte compare of memcmp (4 bytes) against the global block's copy.
                            CGS_ASSERT_STREAM_AT(std::memcmp(mpPrimaryData + maPrimaryBlocks[lGlobal.miPrimaryLocalIndex].miOffset,
                                                             lGlobal.maFrunk, 4) == 0,
                                                 "Invalid frunk has been transferred: LocalBlock=" << lGlobal.miPrimaryLocalIndex
                                                 << ", GlobalBlock=" << li << "\n",
                                                 CGS_ARTIST_FILE, 299);

                            std::memset(mpPrimaryData
                                + maPrimaryBlocks[lGlobal.miPrimaryLocalIndex].miOffset,
                                0xCD, KI_BLOCK_SIZE);
                            maPrimaryBlocks[lGlobal.miPrimaryLocalIndex].miGlobalBlockIndex
                                = KI_INVALID_BLOCK;
                            --miBlocksInPrimary;
                            lGlobal.miPrimaryLocalIndex = KI_INVALID_BLOCK;
                            lGlobal.miStatus            = KI_STATUS_SEC_DONE;
                            --miPrimaryInFlight;   // +0x35D4 (keep --miBlocksInPrimary above)
                        }
                    }
                }
            }

            // --- reclaim blocks whose tertiary copy has completed (status (s&0xD)==0xD). ---
            if (miSecondaryInFlight > 0)   // the console reads +0x35D8 here
            {
                for (s32 li = 0; li < KI_NUM_GLOBAL_BLOCKS; ++li)
                {
                    GlobalBlock& lGlobal = maGlobalBlocks[li];
                    if ((lGlobal.miStatus & 0xD) == 0xD)
                    {
                        if (lGlobal.miSecondPass > 0)
                        {
                            --lGlobal.miSecondPass;
                        }
                        else
                        {
                            maSecondaryBlocks[lGlobal.miSecondaryLocalIndex].miGlobalBlockIndex
                                = KI_INVALID_BLOCK;
                            --miBlocksInSecondary;
                            lGlobal.miSecondaryLocalIndex = KI_INVALID_BLOCK;
                            lGlobal.miStatus              = KI_STATUS_TER_DONE;
                            --miSecondaryInFlight;   // +0x35D8 (keep --miBlocksInSecondary above)
                        }
                    }
                }
            }

            Service();

            // Reset the relocator op list for this frame.
            mRelocatorParams.miNumOps = 0;
            mRelocatorParams.mpOps    = maRelocatorOps;

            // --- build secondary->tertiary copy ops (status 5 -> 13). ---
            if (gbEnableSecondaryTransfer && miBlocksInSecondary > miSecondaryInFlight)
            {
                do
                {
                    if (maTertiaryBlocks[miTertiaryWriteIndex].miGlobalBlockIndex != KI_INVALID_BLOCK)
                        break;

                    LocalBlock& lSecondary = maSecondaryBlocks[miTertiaryReadIndex];
                    CGS_ASSERT_AT(lSecondary.miGlobalBlockIndex >= 0,
                               "lSecondary.miGlobalBlockIndex >= 0", CGS_ARTIST_FILE, 381);

                    GlobalBlock& lGlobal = maGlobalBlocks[lSecondary.miGlobalBlockIndex];
                    if (lGlobal.miStatus != KI_STATUS_SEC_DONE)
                        break;

                    LocalBlock& lTertiary = maTertiaryBlocks[miTertiaryWriteIndex];
                    CGS_ASSERT_AT(lTertiary.miGlobalBlockIndex == KI_INVALID_BLOCK,
                               "lTertiary.miGlobalBlockIndex == -1", CGS_ARTIST_FILE, 392);

                    CgsMemory::RelocateOp& lOp = mRelocatorParams.mpOps[mRelocatorParams.miNumOps];
                    lOp.mpSource      = mpSecondaryData + lSecondary.miOffset;
                    lOp.mpDest        = mpTertiaryData + lTertiary.miOffset;
                    lOp.muSize        = KI_BLOCK_SIZE;
                    lOp.muMemorySpace = 1;   // the tag the console stores for this leg
                    ++mRelocatorParams.miNumOps;

                    lTertiary.miGlobalBlockIndex = lSecondary.miGlobalBlockIndex;
                    lGlobal.miTertiaryLocalIndex = miTertiaryWriteIndex;
                    lGlobal.miStatus             = KI_STATUS_TERTIARY;
                    lGlobal.miSecondPass         = 1;

                    miTertiaryReadIndex  = (miTertiaryReadIndex + 1) % miSecondaryRingSize;
                    miTertiaryWriteIndex = (miTertiaryWriteIndex + 1) % miTertiaryRingSize;
                    ++miBlocksInTertiary;  // +0x35A8
                    ++miSecondaryInFlight; // +0x35D8
                } while (miBlocksInSecondary > miSecondaryInFlight);
            }

            // --- build primary->secondary copy ops (status 3 -> 7). ---
            if (gbEnablePrimaryTransfer && miBlocksInPrimary > miPrimaryInFlight)
            {
                do
                {
                    if (maSecondaryBlocks[miSecondaryWriteIndex].miGlobalBlockIndex != KI_INVALID_BLOCK)
                        break;

                    LocalBlock& lPrimary = maPrimaryBlocks[miSecondaryReadIndex];
                    CGS_ASSERT_AT(lPrimary.miGlobalBlockIndex >= 0,
                               "lPrimary.miGlobalBlockIndex >= 0", CGS_ARTIST_FILE, 435);

                    GlobalBlock& lGlobal = maGlobalBlocks[lPrimary.miGlobalBlockIndex];
                    if (lGlobal.miStatus != KI_STATUS_PRIMARY)
                        break;

                    CGS_ASSERT_STREAM_AT(std::memcmp(mpPrimaryData + lPrimary.miOffset, lGlobal.maFrunk, 4) == 0,
                                         "Invalid frunk is beginning transfer: LocalBlock=" << miSecondaryReadIndex
                                         << ", GlobalBlock=" << lPrimary.miGlobalBlockIndex << "\n",
                                         CGS_ARTIST_FILE, 445);

                    LocalBlock& lSecondary = maSecondaryBlocks[miSecondaryWriteIndex];
                    CGS_ASSERT_AT(lSecondary.miGlobalBlockIndex == KI_INVALID_BLOCK,
                               "lSecondary.miGlobalBlockIndex == -1", CGS_ARTIST_FILE, 450);

                    CgsMemory::RelocateOp& lOp = mRelocatorParams.mpOps[mRelocatorParams.miNumOps];
                    lOp.mpSource      = mpPrimaryData + lPrimary.miOffset;
                    lOp.mpDest        = mpSecondaryData + lSecondary.miOffset;
                    lOp.muSize        = KI_BLOCK_SIZE;
                    lOp.muMemorySpace = 2;   // the tag the console stores for this leg
                    ++mRelocatorParams.miNumOps;

                    lSecondary.miGlobalBlockIndex = lPrimary.miGlobalBlockIndex;
                    lGlobal.miSecondaryLocalIndex = miSecondaryWriteIndex;
                    lGlobal.miStatus              = KI_STATUS_SECONDARY;
                    lGlobal.miSecondPass          = 0;

                    miSecondaryReadIndex  = (miSecondaryReadIndex + 1) % miNumGlobalBlocks;
                    miSecondaryWriteIndex = (miSecondaryWriteIndex + 1) % miSecondaryRingSize;
                    ++miBlocksInSecondary;
                    ++miPrimaryInFlight;
                } while (miBlocksInPrimary > miPrimaryInFlight);
            }

            mRelocator.Execute(&mRelocatorParams);
        }

        RtlLeaveCriticalSection(&mLock.mCriticalSection);
    }

    // =====================================================================================
    // Close -- flag a clean close; Service issues it once all blocks have drained.
    // Called by BrnReplays::ReplayModule::CloseReplayFiles.
    // =====================================================================================
    void GPUDiskWriteStream::Close()
    {
        RtlEnterCriticalSection(&mLock.mCriticalSection);
        CGS_ASSERT_STREAM_AT(miState != 0, "Invalid state to perform operation\n", CGS_ARTIST_FILE, 181);
        mbClosePending = true;
        Service();
        RtlLeaveCriticalSection(&mLock.mCriticalSection);
    }

    // =====================================================================================
    // GetBufferUsage (ARTIST 0x82650BC0, unnamed export) -- the fill of the three block rings
    // as a percentage of their pool / ring sizes, read under the stream lock. The PS3 twin is
    // DiskWriteStream::GetBufferUsage (DWARF BrnReplayDiskWriteStream.h:111, locals liUsed and
    // liIndex, one float returned); the X360 stream reports its primary, secondary and tertiary
    // rings through three out pointers (DebugComponent::PostUpdateRecord pushes each into its graph).
    // 100.0f is 0x820049E0.
    // =====================================================================================
    void GPUDiskWriteStream::GetBufferUsage(f32* lpfPrimaryUsage, f32* lpfSecondaryUsage, f32* lpfTertiaryUsage)
    {
        RtlEnterCriticalSection(&mLock.mCriticalSection);
        *lpfPrimaryUsage   = static_cast<f32>(miBlocksInPrimary) / static_cast<f32>(miNumGlobalBlocks) * 100.0f;   // 0x820049E0
        *lpfSecondaryUsage = static_cast<f32>(miBlocksInSecondary) / static_cast<f32>(miSecondaryRingSize) * 100.0f;   // 0x820049E0
        *lpfTertiaryUsage  = static_cast<f32>(miBlocksInTertiary) / static_cast<f32>(miTertiaryRingSize) * 100.0f;   // 0x820049E0
        RtlLeaveCriticalSection(&mLock.mCriticalSection);
    }

    // =====================================================================================
    // WriteCallback -- async write completion. The context is the tertiary
    // LocalBlock; its mpStream back-pointer is the stream.
    // =====================================================================================
    void GPUDiskWriteStream::WriteCallback(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext)
    {
        LocalBlock* lpBlock = static_cast<LocalBlock*>(lpContext);
        CGS_ASSERT_STREAM_AT(lpBlock != 0, "Invalid stream block\n", CGS_ARTIST_FILE, 874);
        CGS_ASSERT_STREAM_AT(lpBlock->mpStream != 0, "Invalid stream\n", CGS_ARTIST_FILE, 875);
        lpBlock->mpStream->OnWrite(liResult, lHandle, luSize, lpContext);
    }

    // =====================================================================================
    // CloseCallback -- async close completion. The context is the stream.
    // =====================================================================================
    void GPUDiskWriteStream::CloseCallback(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext)
    {
        CGS_ASSERT_STREAM_AT(lpContext != 0, "Invalid stream\n", CGS_ARTIST_FILE, 891);
        static_cast<GPUDiskWriteStream*>(lpContext)->OnClose(liResult, lHandle, luSize, lpContext);
    }

    // =====================================================================================
    // OnWrite -- a write op finished: clear the tertiary block and free its
    // global block. ARTIST 0x826597E0.
    // =====================================================================================
    void GPUDiskWriteStream::OnWrite(s32 liResult, CgsFileSystem::Handle /*lHandle*/, u64 /*luSize*/, void* lpBlock)
    {
        RtlEnterCriticalSection(&mLock.mCriticalSection);

        CGS_ASSERT_STREAM_AT(miState != 0, "Incorrect stream state\n", CGS_ARTIST_FILE, 732);
        CGS_ASSERT_STREAM_AT(miPendingOps > 0, "Received file event with 0 pending operations\n", CGS_ARTIST_FILE, 733);

        LocalBlock* lpLocal = static_cast<LocalBlock*>(lpBlock);

        switch (liResult)
        {
        case -2:
            miState = KI_STATE_FAILED;
            CGS_FAIL_STREAM_AT("Read failed on: " << macFileName << "\n", CGS_ARTIST_FILE, 775);
            break;
        case -1:
            miState = KI_STATE_FAILED;
            CGS_FAIL_STREAM_AT("Read cancelled on: " << macFileName << "\n", CGS_ARTIST_FILE, 768);
            break;
        case 0:
        {
            GlobalBlock& lGlobal = maGlobalBlocks[lpLocal->miGlobalBlockIndex];
            CGS_ASSERT_STREAM_AT(lGlobal.miStatus == KI_STATUS_WRITING,
                                 "Invalid block status when writing: LocalBlock=" << static_cast<s32>(lpLocal - maTertiaryBlocks)
                                 << ", GlobalBlock=" << static_cast<s32>(&lGlobal - maGlobalBlocks) << "" /* 0x82001CC4, both messages */,
                                 CGS_ARTIST_FILE, 743);

            // The same 4-byte .bss scratch + inlined byte compare as SubmitWriteRequest (ARTIST 0x82FFA7DC).
            static char sacFrunk[4];   // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82FFA7DC
            std::memcpy(sacFrunk, mpTertiaryData + lpLocal->miOffset, 4);
            CGS_ASSERT_STREAM_AT(std::memcmp(sacFrunk, lGlobal.maFrunk, 4) == 0,
                                 "Invalid frunk has been written: LocalBlock=" << static_cast<s32>(lpLocal - maTertiaryBlocks)
                                 << ", GlobalBlock=" << static_cast<s32>(&lGlobal - maGlobalBlocks) << "" /* 0x82001CC4, both messages */,
                                 CGS_ARTIST_FILE, 746);

            std::memset(mpTertiaryData + lpLocal->miOffset, 0xCD, KI_BLOCK_SIZE);
            lGlobal.miStatus            = KI_STATUS_EMPTY;
            lGlobal.miOffset            = 0;
            lGlobal.miTertiaryLocalIndex = KI_INVALID_BLOCK;
            FreeGlobalBlock(lpLocal->miGlobalBlockIndex);
            lpLocal->miGlobalBlockIndex = KI_INVALID_BLOCK;
            --miBlocksInTertiary;
            break;
        }
        default:
            CGS_FAIL_STREAM_AT("Unhandled response: " << liResult << "\n", CGS_ARTIST_FILE, 781);
            break;
        }

        --miPendingOps;
        Service();
        RtlLeaveCriticalSection(&mLock.mCriticalSection);
    }

    // =====================================================================================
    // OnClose -- a close op finished: settle the close state. ARTIST 0x82650848.
    // =====================================================================================
    void GPUDiskWriteStream::OnClose(s32 liResult, CgsFileSystem::Handle /*lHandle*/, u64 /*luSize*/, void* /*lpContext*/)
    {
        RtlEnterCriticalSection(&mLock.mCriticalSection);

        CGS_ASSERT_STREAM_AT(miState != 0, "Incorrect stream state\n", CGS_ARTIST_FILE, 808);
        CGS_ASSERT_STREAM_AT(miPendingOps > 0, "Received stream event with 0 pending operations\n", CGS_ARTIST_FILE, 809);

        switch (liResult)
        {
        case -2:
            CGS_FAIL_STREAM_AT("Close failed on: " << macFileName << "\n", CGS_ARTIST_FILE, 830);
            miState = KI_STATE_FAILED;
            break;
        case -1:
            CGS_FAIL_STREAM_AT("Close cancelled on: " << macFileName << "\n", CGS_ARTIST_FILE, 823);
            miState = KI_STATE_CANCELLED;
            break;
        case 0:
            // The console zeroes both handle words and the state here.
            mHandle.Clear();
            miState = 0;
            break;
        default:
            CGS_FAIL_STREAM_AT("Unhandled response: " << liResult << "\n", CGS_ARTIST_FILE, 837);
            break;
        }

        --miPendingOps;
        RtlLeaveCriticalSection(&mLock.mCriticalSection);
    }

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYGPUDISKWRITESTREAM_FILE
