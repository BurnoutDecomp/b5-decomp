#include "SDKs/Packages/ICE/ICEMemory.hpp"
#include "GameSource/Resource/BrnResourceAllocator.h"   // BrnResource debug allocator (ICE debug-memory block)
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ICE::ICEMemory -- the ICE memory manager. It IS-A CgsMemory::HeapMalloc (the ICE
// general heap, at offset 0) and embeds a second HeapMalloc (mEditHeap, at +0x520)
// dedicated to the editable take-data buffers. Reconstructed from the X360 asm
// (Construct @0x82533468, GetMemory @0x8252CC80).

namespace ICE
{

// The ICE debug-memory pool: 0x1C0000 bytes (1.75 MB), 4-byte aligned, carved from
// the global debug allocator and handed to the embedded edit heap. X360: the
// descriptor built on Construct's stack (size 0x1C0000, alignment 4).
static const s32 KI_ICE_DEBUG_MEMORY_SIZE      = 1835008;   // ICEMemory.cpp:31 (0x1C0000)
static const s32 KI_ICE_DEBUG_MEMORY_ALIGNMENT = 4;

// ---------------------------------------------------------------------------
// ICE::spICEMemory -- the ICE memory-manager singleton (X360 dword_82FB62C0, a
// zero-initialised .data/.bss slot). Declared extern in ICEMemory.hpp; this is its
// definition, homed with the manager it points at.
//
// Its one writer is BrnDirector::ICEWrapper::Prepare
// (GameSource/Director/BrnDirectorICEWrapperPrepare.cpp), which assigns it exactly
// once, immediately after ICEMemory::Construct + HeapMalloc::Prepare over the same
// object. Until then it is null, so every EDIT-buffer path (ICETake::NewEditBuffer /
// FreeEditBuffer / PushUndo / DiscardUndo / FlushUndo's free, ICEAuthor's take editor)
// needs Prepare to have run.
// ---------------------------------------------------------------------------
ICEMemory* spICEMemory = 0;

// ---------------------------------------------------------------------------
// ICEMemory::Construct(void* lpBuffer, s32 lnBufferSize)  @0x82533468
//
// Build the base ICE heap over the caller-supplied block, then allocate a 1.75 MB
// "ICE Debug Memory" block from the global debug allocator and build the embedded
// edit heap (mEditHeap, +0x520) over it.
// ---------------------------------------------------------------------------
void ICEMemory::Construct(void* lpBuffer, s32 lnBufferSize)
{
    // Base CgsMemory::HeapMalloc (offset 0) over the caller block.
    CgsMemory::HeapMalloc::Construct(lpBuffer, lnBufferSize);

    // ARTIST 0x82533484 creates a single memory-lane descriptor.
    const rw::ResourceDescriptor lDescriptor(KI_ICE_DEBUG_MEMORY_SIZE, KI_ICE_DEBUG_MEMORY_ALIGNMENT);
    rw::IResourceAllocator* const lpAllocator = BrnResource::GetDebugAllocator();
    const rw::Resource lResource = lpAllocator->Allocate(lDescriptor, "ICE Debug Memory");
    void* const lpDebugMemory = lResource.GetMemoryResource();

    CGS_ASSERT_AT(lpDebugMemory != 0, "lpResourcePtr != NULL", "..\\..\\..\\SDKs\\Packages\\ICE\\ICEMemory.cpp", 60);

    // Embedded edit heap (mEditHeap, +0x520) over the debug pool.
    mEditHeap.Construct(lpDebugMemory, KI_ICE_DEBUG_MEMORY_SIZE);
}

// ---------------------------------------------------------------------------
// ICEMemory::GetMemory(u32 luSize)  @0x8252CC80
//
// Allocate luSize bytes (4-byte aligned) from the embedded edit heap. On
// exhaustion, dump the base heap's allocations and assert "ICE out of memory".
// ---------------------------------------------------------------------------
void* ICEMemory::GetMemory(u32 luSize)
{
    void* lpMemory = mEditHeap.Malloc((s32)luSize, KI_ICE_DEBUG_MEMORY_ALIGNMENT);
    if (lpMemory == 0)
    {
        // Diagnostics: report the (base) ICE heap's live allocations, then assert.
        CgsMemory::HeapMalloc::PrintAllocations();
        CGS_FAIL_STREAM_AT("\nICE out of memory\n", "..\\..\\..\\SDKs\\Packages\\ICE\\ICEMemory.cpp", 94);
        return 0;
    }
    return lpMemory;
}

// ---------------------------------------------------------------------------
// ICEMemory::FreeMemory(void* lpMemory)
//
// Return a block previously handed out by GetMemory to the embedded edit heap.
// No symbol of its own: every recorded caller inlines it to a HeapMalloc::Free
// against the manager's +0x520 heap (e.g. ICEController::DestructMenus frees both
// of its blocks that way).
// ---------------------------------------------------------------------------
void ICEMemory::FreeMemory(void* lpMemory)
{
    mEditHeap.Free(lpMemory);
}

} // namespace ICE
