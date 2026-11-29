#include "rw/rwcore_structs.h"
#include "rw/rwcore_general_alloc.h"
#include "rw/RwHash32String.h"
#include "rw/core/memory/memoryfunctions.h"
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <new>
#include <xtl.h>

// ARTIST 0x82F91A10: one global object, initially pointing at the lazy CRT entries.
RwMemoryFunctions rwMemoryFunctions = {
    RwMallocMemStub, RwReallocMemStub, RwFreeMemStub
};

RwAlignedMemoryFunctions rwAlignedMemoryFunctions = {
    RwMallocMemAlignedStub, RwReallocMemAlignedStub, RwFreeMemAlignedStub
};

// ARTIST82BBC680/6B8/6F0: each entry lazily installs all three genuine
// native CRT functions, then forwards its original arguments unchanged.
void* RwMallocMemAlignedStub(std::size_t lnSize, std::size_t lnAlignment)
{
    rwAlignedMemoryFunctions.rwmalloc = _aligned_malloc;
    rwAlignedMemoryFunctions.rwrealloc = _aligned_realloc;
    rwAlignedMemoryFunctions.rwfree = _aligned_free;
    return rwAlignedMemoryFunctions.rwmalloc(lnSize, lnAlignment);
}

void* RwReallocMemAlignedStub(void* lpMemory, std::size_t lnSize, std::size_t lnAlignment)
{
    rwAlignedMemoryFunctions.rwmalloc = _aligned_malloc;
    rwAlignedMemoryFunctions.rwrealloc = _aligned_realloc;
    rwAlignedMemoryFunctions.rwfree = _aligned_free;
    return rwAlignedMemoryFunctions.rwrealloc(lpMemory, lnSize, lnAlignment);
}

void RwFreeMemAlignedStub(void* lpMemory)
{
    rwAlignedMemoryFunctions.rwmalloc = _aligned_malloc;
    rwAlignedMemoryFunctions.rwrealloc = _aligned_realloc;
    rwAlignedMemoryFunctions.rwfree = _aligned_free;
    rwAlignedMemoryFunctions.rwfree(lpMemory);
}

// ARTIST 0x82BBC728. Every lazy entry installs the complete three-slot CRT table.
void* RwMallocMemStub(std::size_t lnSize)
{
    rwMemoryFunctions.rwmalloc = std::malloc;
    rwMemoryFunctions.rwrealloc = std::realloc;
    rwMemoryFunctions.rwfree = std::free;
    return rwMemoryFunctions.rwmalloc(lnSize);
}

// ARTIST 0x82BBC760. The pointer and size are both preserved for realloc.
void* RwReallocMemStub(void* lpMemory, std::size_t lnSize)
{
    rwMemoryFunctions.rwmalloc = std::malloc;
    rwMemoryFunctions.rwrealloc = std::realloc;
    rwMemoryFunctions.rwfree = std::free;
    return rwMemoryFunctions.rwrealloc(lpMemory, lnSize);
}

// ARTIST 0x82BBC798. Release forwards through the installed unaligned callback.
void RwFreeMemStub(void* lpMemory)
{
    rwMemoryFunctions.rwmalloc = std::malloc;
    rwMemoryFunctions.rwrealloc = std::realloc;
    rwMemoryFunctions.rwfree = std::free;
    rwMemoryFunctions.rwfree(lpMemory);
}

// rw::LinearResourceAllocator - the resource-memory linear (bump) allocator the game-data
// faithful Paradise structure and bump semantics over the same fixed pools.
namespace rw
{
    namespace
    {
        // ARTIST 0x82181088: 32 word-sized XMem alignment attributes.
        const uint32_t KAU_XMEM_ALIGNMENT_ATTRIBUTES[32] = {
            15, 15, 15, 15, 15, 15, 15, 15,
            15, 15, 15, 15, 15, 15, 15, 15,
            15, 14, 13, 12, 11, 10, 9, 8,
            7, 6, 5, 4, 3, 2, 2, 2
        };
    }

    // ARTIST @0x8266AC50. The extended helper builds a lane-zero descriptor from
    // size/alignment, dispatches the allocator's DoAllocate slot, and returns lane zero.
    // The flags and resource-type arguments are present in the ABI but unused by this body.
    void* IResourceAllocator::Alloc(size_t luSize, const char* lpcName,
                                    uint32_t /*luFlags*/, uint32_t luAlignment,
                                    uint32_t /*luAlignmentOffset*/)
    {
        const ResourceDescriptor lDescriptor(static_cast<uint32_t>(luSize), luAlignment);
        return DoAllocate(lDescriptor, lpcName).m_baseResources[0];
    }

    // ARTIST @0x8266ABD8. The short helper is the same lane-zero carve with the
    // descriptor's identity alignment (one); its flags argument is unused.
    void* IResourceAllocator::Alloc(size_t luSize, const char* lpcName,
                                    uint32_t /*luFlags*/)
    {
        const ResourceDescriptor lDescriptor(static_cast<uint32_t>(luSize), 1u);
        return DoAllocate(lDescriptor, lpcName).m_baseResources[0];
    }

    // Base default: a concrete allocator (the game's root allocator, or Linear/General) overrides this.
    Resource IResourceAllocator::DoAllocate(const ResourceDescriptor& /*lrDescriptor*/, const char* /*lpcName*/)
    {
        Resource lEmpty;
        for (uint32_t lu = 0; lu < KU_RESOURCE_LANE_COUNT; ++lu)
            lEmpty.m_baseResources[lu] = 0;
        return lEmpty;
    }

    // DecFIGS resourceallocator.h:129 and :151 distinguish the virtual
    // Free(pointer, size) at 0x82666128 and the direct Free(pointer) at
    // 0x8227D048. Both pass the pointer in lane zero to virtual DoFree.
    void IResourceAllocator::Free(void* lpBlock, size_t /*luSizeOrFlags*/)
    {
        Free(lpBlock);
    }

    void IResourceAllocator::Free(void* lpBlock)
    {
        Resource lResource(lpBlock);
        DoFree(lResource);
    }

    // ARTIST @0x826645F8. Disposable lanes one and four are transferred into a
    // temporary Resource, cleared in the caller's Resource, then released through DoFree.
    void IResourceAllocator::DoFreeDisposable(Resource& lrResource)
    {
        Resource lDisposable(0);
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            const bool lbDisposable = luLane == 1u || luLane == 4u;
            if (lbDisposable)
            {
                lDisposable.m_baseResources[luLane] = lrResource.m_baseResources[luLane];
                lrResource.m_baseResources[luLane] = 0;
            }
        }
        DoFree(lDisposable);
    }

    // ARTIST @0x82BBCA38 / 0x82BBCAE8. Every populated resource lane is
    // independently allocated and freed. Lane two uses XMem physical memory.
    Resource Xbox2NativeSystemAllocator::DoAllocate(
        const ResourceDescriptor& lrDescriptor, const char* /*lpcName*/)
    {
        Resource lResult;
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            const BaseResourceDescriptor& lrLane =
                lrDescriptor.m_baseResourceDescriptors[luLane];
            if (lrLane.m_size != 0)
            {
                const uint32_t luAlignment = lrLane.m_alignment != 0 ? lrLane.m_alignment : 1u;
                if (luLane == 2)
                {
                    const uint32_t luAlignmentAttribute =
                        KAU_XMEM_ALIGNMENT_ATTRIBUTES[_CountLeadingZeros(static_cast<long>(luAlignment))];
                    const uint32_t luAttributes =
                        0x80C00000u | ((luAlignmentAttribute << 24) & 0x7F000000u);
                    lResult.m_baseResources[luLane] = XMemAlloc(lrLane.m_size, luAttributes);
                }
                else
                    lResult.m_baseResources[luLane] = rwAlignedMemoryFunctions.rwmalloc(lrLane.m_size, luAlignment);
            }
        }
        return lResult;
    }

    void Xbox2NativeSystemAllocator::DoFree(const Resource& lrResource)
    {
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            if (luLane == 2)
            {
                if (lrResource.m_baseResources[luLane])
                    XMemFree(lrResource.m_baseResources[luLane], 0x80C00002u);
            }
            else
                rwAlignedMemoryFunctions.rwfree(lrResource.m_baseResources[luLane]);
        }
    }

    // ARTIST 0x82BBCD90 reserves the 0x94-byte placement object in lane zero.
    // Alignment zero/one preserves that size; other alignments round it upward.
    // ARTIST uses size optimization for the descriptor builders: a 40-byte
    // memcpy and a compact loop to initialize the five lanes.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
    ResourceDescriptor LinearResourceAllocator::GetResourceDescriptor(const ResourceDescriptor& lrCapacity)
    {
        ResourceDescriptor lRequired(lrCapacity);
        const uint32_t luAlignment = lrCapacity.m_baseResourceDescriptors[0].m_alignment;
        uint32_t luReserve;
        if (luAlignment <= 1u)
            luReserve = sizeof(LinearResourceAllocator);
        else
        {
            const uint32_t luAlignmentMask = luAlignment - 1u;
            luReserve = (sizeof(LinearResourceAllocator) + luAlignmentMask) & ~luAlignmentMask;
        }
        const ResourceDescriptor lStorage(luReserve, luAlignment);
        lRequired += lStorage;
        return lRequired;
    }

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif
    // ARTIST 0x82BBCE30 adjusts only lane zero; r5 retains the original capacity.
    LinearResourceAllocator* LinearResourceAllocator::Initialize(
        const Resource& lrResource, const ResourceDescriptor& lrCapacity)
    {
        void* const lpStorage = lrResource.m_baseResources[0];
        if (lpStorage == 0)
            return 0;
        Resource lHeapResource = lrResource;
        const uint32_t luAlignment = lrCapacity.m_baseResourceDescriptors[0].m_alignment;
        const uint32_t luStorageSize = luAlignment > 1
            ? (sizeof(LinearResourceAllocator) + luAlignment - 1u) & ~(luAlignment - 1u)
            : sizeof(LinearResourceAllocator);
        lHeapResource.m_baseResources[0] = reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(lpStorage) + luStorageSize);
        return new (lpStorage) LinearResourceAllocator(lHeapResource, lrCapacity);
    }

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
    // ARTIST 0x82BBCC70 receives already-adjusted heap bases.
    LinearResourceAllocator::LinearResourceAllocator(
        const Resource& lrResource, const ResourceDescriptor& lrCapacity)
        : m_heapResource(lrResource), m_heapCapacity(lrCapacity), m_currentUsage(MemoryResourceDescriptor(0, 1)),
          m_paddingUsed(MemoryResourceDescriptor(0, 1)), m_numAllocations(0)
    {
    }
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

    // ARTIST 0x82BBCF50, with five-lane padding differences from 0x82B63FF8 and
    // descriptor accumulation from 0x8268D9F8. Align absolute cursors, validate the
    // complete proposed usage, then commit once. Failure changes no allocator state.
    Resource LinearResourceAllocator::DoAllocate(const ResourceDescriptor& lrDescriptor, const char* /*lpcName*/)
    {
        Resource lResult;
        ResourceDescriptor lPadding;
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            const uintptr_t luCursor = reinterpret_cast<uintptr_t>(m_heapResource.m_baseResources[luLane])
                + m_currentUsage.m_baseResourceDescriptors[luLane].m_size;
            const uint32_t luAlignment = lrDescriptor.m_baseResourceDescriptors[luLane].m_alignment;
            uintptr_t luAlignedCursor = luCursor;
            if (luAlignment > 1)
            {
                const uintptr_t luMask = luAlignment - 1u;
                luAlignedCursor = (luCursor + luMask) & ~luMask;
            }
            lResult.m_baseResources[luLane] = reinterpret_cast<void*>(luAlignedCursor);
            lPadding.m_baseResourceDescriptors[luLane].m_size =
                static_cast<uint32_t>(luAlignedCursor - luCursor);
        }

        ResourceDescriptor lProposedUsage = m_currentUsage;
        lProposedUsage += lPadding;
        lProposedUsage += lrDescriptor;
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
            if (lProposedUsage.m_baseResourceDescriptors[luLane].m_size
                > m_heapCapacity.m_baseResourceDescriptors[luLane].m_size)
                return Resource();

        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
            if (lrDescriptor.m_baseResourceDescriptors[luLane].m_size == 0)
                lResult.m_baseResources[luLane] = 0;
        m_currentUsage += lPadding;
        m_currentUsage += lrDescriptor;
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
            m_currentUsage.m_baseResourceDescriptors[luLane].m_alignment = 1;
        m_paddingUsed += lPadding;
        ++m_numAllocations;
        return lResult;
    }

    void LinearResourceAllocator::DoFree(const Resource& /*lrResource*/)
    {
        // Individual Resources have no release operation on this linear allocator.
    }

    // The adopted heap: the base of each of the five pools.
    const Resource& LinearResourceAllocator::GetLinearHeapBase() const
    {
        return m_heapResource;
    }

    // ARTIST copies each 40-byte descriptor with memcpy.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
    // The per-pool sizes the allocator was initialised over (returned by value).
    ResourceDescriptor LinearResourceAllocator::GetCapacity() const
    {
        return m_heapCapacity;
    }

    // The per-pool bump cursors: bytes carved so far, padding included.
    ResourceDescriptor LinearResourceAllocator::GetCurrentUsage() const
    {
        return m_currentUsage;
    }
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

namespace core
{
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
    // ARTIST 0x82BC0AA8. The two heaps are constructed before main memory is
    // adopted. The physical heap is shut down when the capacity has no lane two.
    // Size-optimised like the rest of the rwcore library: both arms join at one
    // `stb r11,0xa34(r31)` (0x82BC0BA4) instead of duplicating the tail, which only /Os
    // gives here; the lane-two test is a greater-than (`ble` 0x82BC0B64).
    GeneralResourceAllocator::GeneralResourceAllocator(
        const Resource& lrResource, const ResourceDescriptor& lrCapacity)
        : m_mainAllocator(0, 0, true, false, 0, 0),
          m_physicalAllocator(0, 0, true, false, 0, 0)
    {
        m_mainAllocator.SetOption(EA::Allocator::GeneralAllocator::kOptionEnableSystemAlloc, 0);
        const uint32_t luAlignmentMask = lrCapacity.m_baseResourceDescriptors[0].m_alignment - 1u;
        const uint32_t luStorageSize = (sizeof(GeneralResourceAllocator) + luAlignmentMask)
            & ~luAlignmentMask;
        m_mainAllocator.Init(reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(lrResource.m_baseResources[0]) + luStorageSize),
            lrCapacity.m_baseResourceDescriptors[0].m_size, false, false, 0, 0);
        if (lrCapacity.m_baseResourceDescriptors[2].m_size > 0)
        {
            m_physicalAllocator.SetOption(EA::Allocator::GeneralAllocator::kOptionEnableSystemAlloc, 0);
            m_physicalAllocator.Init(lrResource.m_baseResources[2],
                lrCapacity.m_baseResourceDescriptors[2].m_size, false, false, 0, 0);
            m_hasPhysical = true;
        }
        else
        {
            m_physicalAllocator.Shutdown();
            m_hasPhysical = false;
        }
    }
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

    // X360 dtor @0x82BC0A50: destroys m_physicalAllocator then m_mainAllocator (reverse declaration
    // order) and restores the IResourceAllocator vtable -- both fall out of ordinary C++ teardown.
    GeneralResourceAllocator::~GeneralResourceAllocator()
    {
    }

    // ARTIST 0x82BC0E28 uses the same size optimization for the general reserve.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
    ::rw::ResourceDescriptor GeneralResourceAllocator::GetResourceDescriptor(const ::rw::ResourceDescriptor& lrCapacity)
    {
        ::rw::ResourceDescriptor lRequired(lrCapacity);
        const uint32_t luAlignment = lrCapacity.m_baseResourceDescriptors[0].m_alignment;
        const uint32_t luAlignmentMask = luAlignment - 1u;
        const uint32_t luReserve = (sizeof(GeneralResourceAllocator) + luAlignmentMask) & ~luAlignmentMask;
        const ::rw::ResourceDescriptor lOverhead(luReserve, luAlignment);
        lRequired += lOverhead;
        return lRequired;
    }

    // ARTIST 0x82BC0E00 tail-calls the constructor on the main-memory lane.
    GeneralResourceAllocator* GeneralResourceAllocator::Initialize(
        const Resource& lrResource, const ResourceDescriptor& lrCapacity)
    {
        void* const lpStorage = lrResource.m_baseResources[0];
        return lpStorage != 0
            ? new (lpStorage) GeneralResourceAllocator(lrResource, lrCapacity) : 0;
    }

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif
    // The virtual carve (X360 GeneralResourceAllocator::DoAllocate @0x82BC0C08):
    // Allocate main lanes first, then lane two. Failure in either phase rolls back
    // all partial allocations through DoFree and returns an empty resource.
    ::rw::Resource GeneralResourceAllocator::DoAllocate(
        const ::rw::ResourceDescriptor& lrDescriptor, const char* /*lpcName*/)
    {
        ::rw::Resource lResult;
        bool lbFailed = false;
        for (uint32_t luPool = 0; luPool < KU_RESOURCE_LANE_COUNT; ++luPool)
        {
            if (luPool == 2)
                continue;
            const uint32_t luSize = lrDescriptor.m_baseResourceDescriptors[luPool].m_size;
            if (luSize == 0)
                continue;
            const uint32_t luAlignment = lrDescriptor.m_baseResourceDescriptors[luPool].m_alignment;
            const int liAllocationFlags = (luPool == 1 || luPool == 4) ? 1 : 0;
            lResult.m_baseResources[luPool] =
                m_mainAllocator.MallocAligned(luSize, luAlignment, 0, liAllocationFlags);
            if (lResult.m_baseResources[luPool] == 0)
            {
                lbFailed = true;
                break;
            }
        }
        const BaseResourceDescriptor& lrPhysical = lrDescriptor.m_baseResourceDescriptors[2];
        if (lrPhysical.m_size != 0)
        {
            lResult.m_baseResources[2] = m_hasPhysical
                ? m_physicalAllocator.MallocAligned(lrPhysical.m_size, lrPhysical.m_alignment, 0, 0)
                : 0;
            if (lResult.m_baseResources[2] == 0)
                lbFailed = true;
        }
        if (lbFailed)
        {
            DoFree(lResult);
            return Resource();
        }
        return lResult;
    }

    // ARTIST @ 0x82BC0DA8. Walk the serialised resource lanes in reverse;
    // lane two belongs to the physical allocator and every other lane belongs
    // to the main allocator.
    void GeneralResourceAllocator::DoFree(
        const ::rw::Resource& lrResource)
    {
        for (int liLane = static_cast<int>(KU_RESOURCE_LANE_COUNT) - 1; liLane >= 0; --liLane)
        {
            void* lpBlock = lrResource.m_baseResources[liLane];
            if (!lpBlock)
                continue;

            if (liLane == 2)
                m_physicalAllocator.Free(lpBlock);
            else
                m_mainAllocator.Free(lpBlock);
        }
    }
}
}

namespace rw
{
    // ARTIST82BBC840 calls descriptor subtraction82B63E50: copy capacity,
    // subtract the five unsigned size words, and preserve each alignment.
    ResourceDescriptor LinearResourceAllocator::GetAvailable() const
    {
        return m_heapCapacity - m_currentUsage;
    }
}
