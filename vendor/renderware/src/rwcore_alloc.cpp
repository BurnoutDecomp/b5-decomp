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

    // Base default: a concrete allocator (the game's root allocator, or Linear/General) overrides this.
    Resource IResourceAllocator::DoAllocate(const ResourceDescriptor& /*lrDescriptor*/, const char* /*lpcName*/)
    {
        Resource lEmpty;
        for (uint32_t lu = 0; lu < KU_RESOURCE_LANE_COUNT; ++lu)
            lEmpty.m_baseResources[lu] = 0;
        return lEmpty;
    }

    // ARTIST @0x82BBCA38 / 0x82BBCAE8. Every populated resource lane is
    // independently allocated and freed. Lane two uses XMem physical memory.
    Resource Xbox2NativeSystemAllocator::DoAllocate(
        const ResourceDescriptor& lrDescriptor, const char* /*lpcName*/)
    {
        Resource lResult;
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            // ARTIST 0x82BBCA78 copies the lane's descriptor to the stack and reads both words from the copy.
            const BaseResourceDescriptor lLane = lrDescriptor.GetBaseResourceDescriptor(luLane);
            if (lLane.GetSize() > 0)
            {
                if (luLane == 2)
                {
                    const uint32_t luAlignmentAttribute =
                        KAU_XMEM_ALIGNMENT_ATTRIBUTES[_CountLeadingZeros(static_cast<long>(lLane.GetAlignment()))];
                    // ARTIST 0x82BBCA98 / 0x82BBCAA8: the alignment field is inserted into 0x80C00000.
                    lResult.GetBaseResource(luLane) = XMemAlloc(lLane.GetSize(),
                        MAKE_XALLOC_ATTRIBUTES(0, FALSE, FALSE, FALSE, eXALLOCAllocatorId_MiddlewareReservedMin,
                                               luAlignmentAttribute, XALLOC_MEMPROTECT_WRITECOMBINE_LARGE_PAGES, FALSE,
                                               XALLOC_MEMTYPE_PHYSICAL));
                }
                else
                    lResult.GetBaseResource(luLane) = rwAlignedMemoryFunctions.rwmalloc(lLane.GetSize(), lLane.GetAlignment());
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

    // ARTIST 0x82BBCF10 (PS3 symbol, DecFIGS 0xDC134C): the descriptor of the allocator object itself, both
    // arguments unused; the result is built as a returned (size, alignment) temporary.
    ResourceDescriptor LinearResourceAllocator::GetResourceDescriptor(const Resource&, const ResourceDescriptor&)
    {
        return ResourceDescriptor(sizeof(LinearResourceAllocator), 4);
    }

    // ARTIST 0x82BBCE30 adjusts only lane zero; r5 retains the original capacity.
    LinearResourceAllocator* LinearResourceAllocator::Initialize(
        const Resource& lrResource, const ResourceDescriptor& lrCapacity)
    {
        void* const lpAllocator = lrResource.GetMemoryResource();
        const ResourceDescriptor lAllocatorDescriptor(
            SizeAlign(sizeof(LinearResourceAllocator), lrCapacity.GetAlignment()), lrCapacity.GetAlignment());
        const Resource lHeapResource = lrResource + lAllocatorDescriptor;
        return new (lpAllocator) LinearResourceAllocator(lHeapResource, lrCapacity);
    }

    // ARTIST 0x82BBCC70 receives already-adjusted heap bases.
    LinearResourceAllocator::LinearResourceAllocator(
        const Resource& lrResource, const ResourceDescriptor& lrCapacity)
        : m_heapResource(lrResource), m_heapCapacity(lrCapacity), m_currentUsage(MemoryResourceDescriptor(0, 1)),
          m_paddingUsed(MemoryResourceDescriptor(0, 1)), m_numAllocations(0)
    {
    }

    // ARTIST 0x82BBCF50: advance the heap bases over the current usage, align them to the request, and take the
    // difference of the two (0x82B63FF8) as padding. The request is granted when usage + padding + request fits the
    // capacity (0x82BBD038..0x82BBD0A8); otherwise the result is cleared and no allocator state changes.
    // FLAG (kept from ARTIST 0x82BBD144..0x82BBD150): on failure the lane test after the clearing loop reads and may
    // write the lane past the last one.
    Resource LinearResourceAllocator::DoAllocate(const ResourceDescriptor& lrDescriptor, const char* /*lpcName*/)
    {
        const Resource lPreAlignedResource = m_heapResource + m_currentUsage;
        Resource lResult = lPreAlignedResource;
        lResult.Align(lrDescriptor);
        const ResourceDescriptor lPaddingRequired = lResult - lPreAlignedResource;

        if (m_currentUsage + lPaddingRequired + lrDescriptor <= m_heapCapacity)
        {
            for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
            {
                if (lrDescriptor.GetBaseResourceDescriptor(luLane).GetSize() == 0)
                    lResult.GetBaseResource(luLane) = 0;
            }

            m_currentUsage += lPaddingRequired;
            m_currentUsage += lrDescriptor;
            for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
                m_currentUsage.GetBaseResourceDescriptor(luLane).SetAlignment(1);
            m_paddingUsed += lPaddingRequired;
            ++m_numAllocations;
        }
        else
        {
            uint32_t luLane;
            for (luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
                lResult.GetBaseResource(luLane) = 0;
            if (lrDescriptor.GetBaseResourceDescriptor(luLane).GetSize() == 0)
                lResult.GetBaseResource(luLane) = 0;
        }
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

namespace core
{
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

    EA::Allocator::GeneralAllocator& GeneralResourceAllocator::GetGeneralAllocator()
    {
        return m_mainAllocator;
    }

    // ARTIST 0x82BC0AA0, called by AllocatorList::DebugDumpStats at 0x8266A5F0.
    EA::Allocator::GeneralAllocator& GeneralResourceAllocator::GetPhysicalGeneralAllocator()
    {
        return m_physicalAllocator;
    }

    // X360 dtor @0x82BC0A50: destroys m_physicalAllocator then m_mainAllocator (reverse declaration
    // order) and restores the IResourceAllocator vtable -- both fall out of ordinary C++ teardown.
    GeneralResourceAllocator::~GeneralResourceAllocator()
    {
    }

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

    // The virtual carve (X360 GeneralResourceAllocator::DoAllocate @0x82BC0C08):
    // Allocate main lanes first, then lane two. Failure in either phase rolls back
    // all partial allocations through DoFree and returns an empty resource.
    ::rw::Resource GeneralResourceAllocator::DoAllocate(
        const ::rw::ResourceDescriptor& lrDescriptor, const char* /*lpcName*/)
    {
        ::rw::Resource lResult;
        bool lbFailed = false;
        for (uint32_t luPool = 0; luPool <= 4; ++luPool)
        {
            if (luPool != 2)
            {
                const BaseResourceDescriptor lLane = lrDescriptor.GetBaseResourceDescriptor(luPool);
                if (lLane.GetSize() > 0)
                {
                    void* const lpMemory = m_mainAllocator.MallocAligned(lLane.GetSize(), lLane.GetAlignment(), 0,
                        ::rw::Resource::IsBaseResourceTypeDisposable(luPool) ? 1 : 0);
                    if (lpMemory)
                    {
                        lResult.GetBaseResource(luPool) = lpMemory;
                    }
                    else
                    {
                        lbFailed = true;
                        break;
                    }
                }
            }
        }

        const BaseResourceDescriptor lPhysical = lrDescriptor.GetBaseResourceDescriptor(2);
        if (lPhysical.GetSize() > 0)
        {
            void* lpMemory = 0;
            if (m_hasPhysical)
                lpMemory = m_physicalAllocator.MallocAligned(lPhysical.GetSize(), lPhysical.GetAlignment(), 0, 0);
            if (lpMemory)
                lResult.GetPhysicalMemoryResource() = lpMemory;
            else
                lbFailed = true;
        }

        if (lbFailed)
        {
            DoFree(lResult);
            lResult = Resource();
            return lResult;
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
            // ARTIST 0x82BC0DD0 compares the lane unsigned and 0x82BC0DD8 reads the physical lane again by its own accessor.
            if (lrResource.GetBaseResource(liLane))
            {
                if (static_cast<uint32_t>(liLane) == 2u)
                    m_physicalAllocator.Free(lrResource.GetPhysicalMemoryResource());
                else
                    m_mainAllocator.Free(lrResource.GetBaseResource(liLane));
            }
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
