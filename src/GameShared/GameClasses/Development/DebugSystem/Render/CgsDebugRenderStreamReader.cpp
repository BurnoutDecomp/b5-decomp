#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRenderStreamReader.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"         // DebugManager::ThreadSafeAquire/Release
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // DebugInterface::GetRender
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"        // DebugRender queues
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRenderCommon.h"  // Internal::DebugStreamInput
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                               // gpDebugPrint (bad-id warning)

#define CGS_ARTIST_CGSDEBUGRENDERSTREAMREADER_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Render/CgsDebugRenderStreamReader.cpp"

// CgsDev::DebugRenderStreamReader. Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct(IResourceAllocator*, liMaxCommands, liDataBufferSize) @ 0x82820CE8
//   Begin                                                           @ 0x82817718
//   End

namespace CgsDev
{
    // 0x82820CE8 - size and allocate the command + data buffers through the allocator, then build the
    // underlying result reader. The command count rounds up to whole 256-byte pages (15 commands per
    // page): liPageCount = (liMaxCommands + 14) / 15, result buffer = liPageCount * 256 bytes. Both
    // buffers are 128-byte aligned (the alignment DataStreamResultReader requires). On allocation
    // failure the X360 asserts ("Failed to allocate buffers"); we keep that guard, then forward the
    // (possibly null) pointers to mInput.Construct, matching the X360's unconditional final call.
    void DebugRenderStreamReader::Construct(rw::IResourceAllocator* lpAllocator,
                                            s32 liMaxCommands, s32 liDataBufferSize)
    {
        // DWARF locals :67 / :70 / :71. liCommandBufferLength is the count of whole command pages (the command count
        // rounded up); the byte length KI_PAGE_SIZE * pages is formed at each use, after the descriptor loop
        // (ARTIST 0x82820D34: slwi r26,r9,8), not held in a named size local.
        s32 liCommandBufferLength = (liMaxCommands + (KI_COMMANDS_PER_PAGE - 1)) / KI_COMMANDS_PER_PAGE;

        // Both buffers come from the allocator's (size, alignment, name) helper (resourceallocator.h:181, header-inline
        // IResourceAllocator::AllocateMemoryResource; DWARF lists it): ARTIST 0x82820CF4..0x82820DC0 builds the
        // {size, 128} descriptor with the five-entry default loop and the lane-0 store, calls DoAllocate with a NULL
        // name (r6 = 0 at 0x82820D40 / 0x82820D94) and reads lane 0 straight from the returned resource
        // (`lwz r27,0(r3)` / `lwz r28,0(r3)`).
        Internal::DebugStreamInput* lpCommandBuffer = static_cast<Internal::DebugStreamInput*>(
            lpAllocator->AllocateMemoryResource(static_cast<u32>(liCommandBufferLength * KI_PAGE_SIZE), 128, NULL));

        // Variable-size data buffer: liDataBufferSize bytes, 128-aligned.
        void* lpDataBuffer = lpAllocator->AllocateMemoryResource(static_cast<u32>(liDataBufferSize), 128, NULL);

        CGS_ASSERT_STREAM_AT(lpCommandBuffer != NULL && lpDataBuffer != NULL,
                             "Failed to allocate buffers\n", CGS_ARTIST_CGSDEBUGRENDERSTREAMREADER_FILE, 72);

        mInput.Construct(lpCommandBuffer, liCommandBufferLength * KI_PAGE_SIZE, KI_PAGE_SIZE,
                         lpDataBuffer, liDataBufferSize);
    }

    // 0x82817718 - open a read pass over the underlying result reader.
    void DebugRenderStreamReader::Begin()
    {
        mInput.Begin();
    }

    // 0x822A9750 -- one tail branch into the result reader's empty Destruct (0x8284CB38).
    void DebugRenderStreamReader::Destruct()
    {
        mInput.Destruct();
    }

    // Take the debug manager, close the read pass, and drain every result: each entry whose id
    // is a debug-draw event (0..24) is re-queued, with its own size, onto the buffered renderer's
    // 2D queue (mbIs2D) or world queue; any other id is reported under message filter bit 0.
    // Releasing the manager last.
    void DebugRenderStreamReader::End()
    {
        const s32 KI_NUM_DEBUG_EVENT_IDS = 25;
        DebugInterface lDebugInterface;
        mInput.End();

        Internal::DebugStreamInput lInput;
        while (mInput.ReadResult(&lInput) == CgsMemory::DataStreamResultReader::E_READ_SUCCESS)
        {
            for (s32 liIndex = 0; liIndex < lInput.miNumEntries; ++liIndex)
            {
                const Internal::DebugStreamInputEntry& lrEntry = lInput.mEntries[liIndex];
                if (lrEntry.miEventId < KI_NUM_DEBUG_EVENT_IDS && lrEntry.miEventId >= 0)
                {
                    if (lrEntry.mbIs2D)
                    {
                        lDebugInterface.GetRender().m2DQueue.AddEventSafe(
                            static_cast<const CgsModule::Event*>(lrEntry.mpEventData),
                            lrEntry.miEventId, lrEntry.miEventSize);
                    }
                    else
                    {
                        lDebugInterface.GetRender().m3DQueue.AddEventSafe(
                            static_cast<const CgsModule::Event*>(lrEntry.mpEventData),
                            lrEntry.miEventId, lrEntry.miEventSize);
                    }
                }
                else if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *Log::gpDebugPrint << "Warning, invalid event id at index " << liIndex
                                       << ", id: " << lrEntry.miEventId << "\n";
                }
            }
        }
    }
}
