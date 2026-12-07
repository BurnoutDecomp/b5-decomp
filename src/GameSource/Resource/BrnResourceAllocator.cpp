// ARTIST reached BrnResourceAllocator.h through a nested include here (see the header).
#define CGS_ARTIST_BRNRESOURCEALLOCATOR_NESTED_INCLUDE
#include "GameSource/Resource/BrnResourceAllocator.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include <cstring>
#include "GameSource/Resource/BrnMemoryMapData.h"  // MemoryMapImageInitializer
#include "ppmalloc/EAGeneralAllocator.h"   // the backing EA general allocator
#include "rw/rwcore_general_alloc.h"       // native embedded-heap allocator
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include <xtl.h>   // GlobalMemoryStatus (PrintConsoleMemory / GetAvailableMemory)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Resource/BrnResourceAllocator.cpp"
namespace BrnResource
{
#define CGS_ARTIST_BRNRESOURCEALLOCATOR_FILE "..\\..\\..\\GameSource\\Resource/BrnResourceAllocator.h"
    // Native startup wrappers. ARTIST mRuntimeAllocator is 82F2C854 and
    // mEmbeddedTextureAllocator is 82F2C870; ConstructChildAllocators supplies
    // their backing allocators. Static zero initialization is not backing memory.
    HeapResourceAllocator Allocators::mRuntimeAllocator;
    LinearResourceAllocator Allocators::mEmbeddedTextureAllocator;
    LinearResourceAllocator Allocators::mGlobalResourceAllocator;

    LinearResourceAllocator* GetGlobalResourceAllocator()
    {
        return &Allocators::mGlobalResourceAllocator;
    }

    // ARTIST82666E48/50/68: Runtime backing allocator, name and print level.
    void HeapResourceAllocator::Construct(rw::core::GeneralResourceAllocator* lpAllocator,
                                          const char* lpcName, s32 liPrintLevel)
    {
        mpGeneralAllocator = lpAllocator;
        mpcName = lpcName;
        miPrintLevel = liPrintLevel;
    }

    // DWARF BrnResourceAllocator.cpp:1025 (_compile/BrnResourceUnity.cpp lists lExtendedDescriptor :1028 and lMemory
    // :1031, with IResourceAllocator::Allocate and the descriptor's destructor as its inlined calls). The parent
    // allocator carves the memory, ClearResource clears it and the general allocator is built over it.
    void HeapResourceAllocator::Construct(rw::IResourceAllocator* lpParentAllocator,
                                          const rw::ResourceDescriptor& lDescriptor,
                                          const char* lpcName, s32 liPrintLevel)
    {
        rw::ResourceDescriptor lExtendedDescriptor =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(lDescriptor);
        rw::Resource lMemory = lpParentAllocator->Allocate(lExtendedDescriptor, 0);
        ClearResource(lMemory, lExtendedDescriptor);
        Construct(rw::core::GeneralResourceAllocator::Initialize(lMemory, lDescriptor), lpcName, liPrintLevel);
    }

    HeapResourceAllocator* GetRuntimeAllocator()
    {
        return &Allocators::mRuntimeAllocator;
    }

    LinearResourceAllocator* GetEmbeddedTextureAllocator()
    {
        return &Allocators::mEmbeddedTextureAllocator;
    }

    rw::core::GeneralResourceAllocator* Allocators::mpInternalDebugAllocator = 0;
    rw::core::GeneralResourceAllocator* Allocators::mpInternalGlobalSystemAllocator = 0;
    rw::LinearResourceAllocator* Allocators::mpInternalResourceAllocator = 0;
    DefaultLinearAllocator Allocators::mInitialDefaultAllocator;
    HeapResourceAllocator Allocators::mGlobalSystemAllocator;
    HeapResourceAllocator Allocators::mGlobalDebugAllocator;
    rw::Resource Allocators::mGlobalSystemMemory;
    rw::ResourceDescriptor Allocators::mGlobalSystemMemoryDescriptor;
    rw::Resource Allocators::mGlobalDebugMemory;
    rw::ResourceDescriptor Allocators::mGlobalDebugMemoryDescriptor;
    rw::Resource Allocators::mGlobalResourceMemory;
    rw::ResourceDescriptor Allocators::mGlobalResourceMemoryDescriptor;

    // Never written by the game (the flag sits in initialised data with readers only), so a
    // failed memory check logs but does not assert.
    bool Allocators::mbAssertOnMemoryChange = false;

    // One line per memory figure, each behind its own message-filter test. The field values are
    // shifted down to MB before they are streamed.
    void PrintConsoleMemory(const char* lpcMessage)
    {
        if (lpcMessage != NULL)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
            {
                *CgsDev::Log::gpDebugPrint << lpcMessage << " ";
            }
        }

        MEMORYSTATUS lMemoryStatus;
        GlobalMemoryStatus(&lMemoryStatus);

        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "XBox 360 memory status: \n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwTotalVirtual >> 20)
                                       << " total MB of virtual memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwAvailVirtual >> 20)
                                       << " free MB of virtual memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwTotalPhys >> 20)
                                       << " total MB of physical memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwAvailPhys >> 20)
                                       << " free MB of physical memory.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwTotalPageFile >> 20)
                                       << " total MB of paging file.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwAvailPageFile >> 20)
                                       << " free MB of paging file.\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    " << static_cast<u32>(lMemoryStatus.dwMemoryLoad)
                                       << " percent of memory is in use.\n";
        }
    }

    // ARTIST 0x82664728. Relocate the generated typed image once, then install the original
    // initial default allocator before GameDataModule construction and its map consumers.
    void Allocators::InitMemoryMap()
    {
        PrintConsoleMemory("Pre-memory map initialisation");

        CgsMemory::MemoryMap& lrMap = MemoryMapImageInitializer::GetMemoryMap();
        rw::Resource lMapResource;  // its native ctor nulls all five slots as main does explicitly on X360
        lMapResource.m_baseResources[0] = &lrMap;
        lrMap.FixUp(lMapResource);

        mInitialDefaultAllocator.Construct(0);
        rw::ResourceAllocatorRegistry::SetDefaultAllocator(&mInitialDefaultAllocator);

        PrintConsoleMemory("Post-memory map initialisation");
    }

    u32 GetAvailableMemory()
    {
        MEMORYSTATUS lMemoryStatus;
        GlobalMemoryStatus(&lMemoryStatus);
        return static_cast<u32>(lMemoryStatus.dwAvailPhys);
    }

    namespace
    {
        const char* const KAC_DEFAULT_LINEAR_RESOURCE_NAMES[5] =
        {
            "main memory",
            "disposable",
            "physical",
            "uninitialized",
            "disposable uninitialized"
        };
    }

    // ARTIST 0x82661A60. The argument is unused; construct five typed X360 allocator lanes,
    // then create lanes 0 and 2 over the original fixed-size allocations.
    void DefaultLinearAllocator::Construct(u32 luPreAllocatedSize)
    {
        (void)luPreAllocatedSize;
        for (s32 liType = 0; liType < 5; ++liType)
            maAllocators[liType].Construct();

        maAllocators[0].Create(XPhysicalAlloc(0x800u, MAXULONG_PTR, 0x10000u, PAGE_READWRITE), 0x800u);
        maAllocators[2].Create(XPhysicalAlloc(0x400000u, MAXULONG_PTR, 0x10000u,
                                            PAGE_READWRITE | PAGE_WRITECOMBINE), 0x400000u);
    }

    // ARTIST 0x82664800, DWARF BrnResourceAllocator.cpp:908..961. One liIndex (h:908) for the four
    // loops; each of the three reports declares luMB / luKB / luB / lacOutput[256] (:915/:930/:957) and
    // prints them through SPrintf, the second and third from GetFreeMemory() read afresh for every piece
    // (ARTIST 0x82664954..0x82664988 / 0x82664B18..0x82664B4C); the third loop's Malloc failure is the
    // streamed assert at :948.
    rw::Resource DefaultLinearAllocator::DoAllocate(
        const rw::ResourceDescriptor& lResourceDescriptor, const char* /*lpcName*/)
    {
        s32 liIndex;
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "-----------------------------------------\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Allocating into default linear allocator:\n";

        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                u32 luMB = lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                u32 luKB = (lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                u32 luB = lResourceDescriptor.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Remaining pre-allocation\n";
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (maAllocators[liIndex].GetFreeMemory() != 0)
            {
                u32 luMB = maAllocators[liIndex].GetFreeMemory() / (1024 * 1024);
                u32 luKB = (maAllocators[liIndex].GetFreeMemory() - luMB * 1024 * 1024) / 1024;
                u32 luB = maAllocators[liIndex].GetFreeMemory() - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }

        rw::Resource lResource;
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            const rw::BaseResourceDescriptor& lBaseDescriptor =
                lResourceDescriptor.m_baseResourceDescriptors[liIndex];
            if (lBaseDescriptor.m_size > 0)
            {
                maAllocators[liIndex].SetAlignment(lBaseDescriptor.m_alignment);
                lResource.m_baseResources[liIndex] = maAllocators[liIndex].Malloc(lBaseDescriptor.m_size);
                CGS_ASSERT_STREAM_AT(lResource.m_baseResources[liIndex] != 0,
                    "Failed to allocate memory\n", CGS_ARTIST_FILE, 948);
            }
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Remaining post-allocation\n";
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (maAllocators[liIndex].GetFreeMemory() != 0)
            {
                u32 luMB = maAllocators[liIndex].GetFreeMemory() / (1024 * 1024);
                u32 luKB = (maAllocators[liIndex].GetFreeMemory() - luMB * 1024 * 1024) / 1024;
                u32 luB = maAllocators[liIndex].GetFreeMemory() - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "-----------------------------------------\n";
        return lResource;
    }

    // ARTIST 0x82661CF8: this initial global allocator is monotonic and cannot free a block.
    void DefaultLinearAllocator::DoFree(const rw::Resource& /*lrResource*/)
    {
        CGS_FAIL_STREAM_AT("Should never be freeing memory from the global allocator\n", CGS_ARTIST_FILE, 984);
    }

    // ARTIST 0x82661D88: disposable allocation/free is not supported on this allocator.
    void DefaultLinearAllocator::DoFreeDisposable(rw::Resource& /*lrResource*/)
    {
        CGS_FAIL_STREAM_AT("Should never be allocating or freeing disposable memory!!!\n", CGS_ARTIST_FILE, 999);
    }

    // Out-of-line defaulted destructor: anchors the DefaultLinearAllocator vtable in this TU so
    // the compiler emits its polymorphic-delete thunk (the X360 `scalar deleting destructor'
    // @0x82666948). The underlying object teardown is trivial (only the rw::IResourceAllocator
    // base) -- the X360 thunk just rewrites the vptr and conditionally operator-deletes.
    DefaultLinearAllocator::~DefaultLinearAllocator() {}

    rw::IResourceAllocator* Allocators::GetGlobalGraphicsAllocator()
    {
        return &mGlobalGraphicsAllocator;
    }

    rw::Resource Allocators::mGlobalGraphicsMemory;
    rw::ResourceDescriptor Allocators::mGlobalGraphicsMemoryDescriptor;
    rw::LinearResourceAllocator* Allocators::mpInternalGraphicsAllocator = 0;
    LinearResourceAllocator Allocators::mGlobalGraphicsAllocator;

    void LinearResourceAllocator::Construct(rw::LinearResourceAllocator* lpAllocator,
                                            const char* lpcName)
    {
        mpLinearAllocator = lpAllocator;
        mpcName = lpcName;
    }

    // ARTIST826647B0: fill every present resource lane with the original0xCD pattern.
    void ClearResource(rw::Resource& lrResource, const rw::ResourceDescriptor& lrDescriptor)
    {
        for (u32 luLane = 0; luLane < rw::KU_RESOURCE_LANE_COUNT; ++luLane)
            if (lrResource.m_baseResources[luLane])
                std::memset(lrResource.m_baseResources[luLane], 0xCD,
                            lrDescriptor.m_baseResourceDescriptors[luLane].m_size);
    }

    // ARTIST82666B70: the native graphics heap and wrapper.
    void Allocators::ConstructGlobalGraphicsMemory()
    {
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[0].m_size = 0x640000;
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 4096;
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[2].m_size = 0x1D00000;
        mGlobalGraphicsMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 4096;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(mGlobalGraphicsMemoryDescriptor);
        mGlobalGraphicsMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, 0xFFFFFFFFUL, 4096, 0x20000004UL);
        mGlobalGraphicsMemory.m_baseResources[2] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[2].m_size, 0xFFFFFFFFUL, 4096, 0x20000404UL);
        ClearResource(mGlobalGraphicsMemory, lDescriptor);
        mpInternalGraphicsAllocator = rw::LinearResourceAllocator::Initialize(
            mGlobalGraphicsMemory, mGlobalGraphicsMemoryDescriptor);
        mGlobalGraphicsAllocator.Construct(mpInternalGraphicsAllocator, "GlobalGraphics");
    }


    // ARTIST 0x82661AF0: report all five lanes and enforce the two fixed boot budgets. DWARF
    // BrnResourceAllocator.cpp:808..818: liIndex, then luMB / luKB / luB / lacOutput[256] per lane;
    // ARTIST calls GetUsage() once for the test and once for each of the three pieces (0x82661B54..0x82661B88),
    // so the pieces are computed from the allocator, not from one stored value.
    void DefaultLinearAllocator::CheckRenderwareBudget()
    {
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "Render budget used:\n";
        for (s32 liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (maAllocators[liIndex].GetUsage() != 0)
            {
                u32 luMB = maAllocators[liIndex].GetUsage() / (1024 * 1024);
                u32 luKB = (maAllocators[liIndex].GetUsage() - luMB * 1024 * 1024) / 1024;
                u32 luB = maAllocators[liIndex].GetUsage() - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }
        CGS_ASSERT_STREAM_AT(maAllocators[0].GetUsage() <= 0x800u,
            "Renderware over budget in main memory\n", CGS_ARTIST_FILE, 825);
        CGS_ASSERT_STREAM_AT(maAllocators[2].GetUsage() <= 0x400000u,
            "Renderware over budget in physical memory\n", CGS_ARTIST_FILE, 826);
    }

    // ARTIST82664BF0: preserve unsupported-lane checks, print-level gates and
    // the backing allocator's virtual dispatch. Each requested lane is checked.
    rw::Resource HeapResourceAllocator::DoAllocate(
        const rw::ResourceDescriptor& lrDescriptor, const char* lpcName)
    {
        s32 liIndex;
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[3].m_size == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1101);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[4].m_size == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1102);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[1].m_size == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1103);
        CGS_ASSERT_STREAM_AT(mpGeneralAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1113);
        if (miPrintLevel > 0 && miPrintLevel <= 2)
        {
            // ARTIST 0x82664DE4..0x82664E44 tests the name first, the print flag inside each arm.
            if (mpcName)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Executing allocations into " << mpcName << "\n";
            }
            else
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Executing allocations: \n";
            }
            for (liIndex = 0; liIndex < 5; ++liIndex)
            {
                if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
                {
                    u32 luMB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                    u32 luKB = (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                    u32 luB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                    char lacOutput[256];
                    CgsCore::SPrintf(lacOutput, 256, "  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                        KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << lacOutput;
                }
            }
        }
        rw::Resource lRetVal = mpGeneralAllocator->DoAllocate(lrDescriptor, lpcName);
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                CGS_ASSERT_STREAM_AT(lRetVal.m_baseResources[liIndex] != 0,
                    "Failed to allocate memory type " << KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex] << "\n",
                    CGS_ARTIST_FILE, 1153);
            }
        }
        return lRetVal;
    }

    // ARTIST82664FD8 and82661E18, including the assertion-only disposable path.
    void HeapResourceAllocator::DoFree(const rw::Resource& lrResource)
    {
        CGS_ASSERT_STREAM_AT(lrResource.m_baseResources[3] == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1180);
        CGS_ASSERT_STREAM_AT(lrResource.m_baseResources[4] == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1181);
        CGS_ASSERT_STREAM_AT(lrResource.m_baseResources[1] == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1182);
        CGS_ASSERT_STREAM_AT(mpGeneralAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1192);
        mpGeneralAllocator->DoFree(lrResource);
    }

    void HeapResourceAllocator::DoFreeDisposable(rw::Resource& /*lrResource*/)
    {
        CGS_ASSERT_STREAM_AT(mpGeneralAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1209);
        CGS_FAIL_STREAM_AT(
            "Should never be allocating or freeing disposable memory!!!\n", CGS_ARTIST_FILE, 1210);
    }

    // ARTIST82666990/82666A80: independently backed native heaps.
    void Allocators::ConstructGlobalSystemMemory()
    {
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[0].m_size = 0x1B04000;
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[2].m_size = 0;
        mGlobalSystemMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(mGlobalSystemMemoryDescriptor);
        mGlobalSystemMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
        ClearResource(mGlobalSystemMemory, lDescriptor);
        mpInternalGlobalSystemAllocator = rw::core::GeneralResourceAllocator::Initialize(
            mGlobalSystemMemory, mGlobalSystemMemoryDescriptor);
        mGlobalSystemAllocator.Construct(mpInternalGlobalSystemAllocator, "GlobalSystem", 1);
    }

    void Allocators::ConstructGlobalDebugMemory()
    {
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[0].m_size = 0x1240000;
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[2].m_size = 0x100000;
        mGlobalDebugMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(mGlobalDebugMemoryDescriptor);
        mGlobalDebugMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
        mGlobalDebugMemory.m_baseResources[2] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[2].m_size, MAXULONG_PTR, 0x10000, 0x20000404);
        ClearResource(mGlobalDebugMemory, lDescriptor);
        mpInternalDebugAllocator = rw::core::GeneralResourceAllocator::Initialize(
            mGlobalDebugMemory, mGlobalDebugMemoryDescriptor);
        mGlobalDebugAllocator.Construct(mpInternalDebugAllocator, "GlobalDebug", 2);
    }

    // ARTIST82666C58: root bank sizes are at Params+28/+30; both physical
    // allocations use128KiB alignment while the descriptors retain64KiB.
    void Allocators::ConstructGlobalResourceMemory(const CgsMemory::MemoryBank::Params* lpRootBankParams)
    {
        const u32 luPhysicalSize = lpRootBankParams->mauBankSize[2] + 0x200000;
        const u32 luSystemSize = lpRootBankParams->mauBankSize[0] + 0xFC0000;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[0].m_size = luSystemSize;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
        mGlobalResourceMemoryDescriptor.m_baseResourceDescriptors[2].m_size = luPhysicalSize;
        rw::ResourceDescriptor lDescriptor;
        lDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(mGlobalResourceMemoryDescriptor);
        mGlobalResourceMemory.m_baseResources[0] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x20000, 0x20000004);
        mGlobalResourceMemory.m_baseResources[2] = XPhysicalAlloc(
            lDescriptor.m_baseResourceDescriptors[2].m_size, MAXULONG_PTR, 0x20000, 0x20000004);
        ClearResource(mGlobalResourceMemory, lDescriptor);
        mpInternalResourceAllocator = rw::LinearResourceAllocator::Initialize(
            mGlobalResourceMemory, mGlobalResourceMemoryDescriptor);
        mGlobalResourceAllocator.Construct(mpInternalResourceAllocator, "GlobalResource");
    }

    // ARTIST82666D48 raw assembly: Runtime is carved through GlobalSystem;
    // EmbeddedTexture owns two separate physical allocations and is not cleared.
    void Allocators::ConstructChildAllocators()
    {
        rw::ResourceDescriptor lRunTimeDescriptor;
        lRunTimeDescriptor.m_baseResourceDescriptors[0].m_size = 0x1B00000;
        lRunTimeDescriptor.m_baseResourceDescriptors[0].m_alignment = 16;
        // DWARF BrnResourceAllocator.cpp:564..:580 lists lRunTimeDescriptor and the header-inline GetSystemAllocator
        // (BrnResourceAllocator.h:360); the PS3 body passes both to HeapResourceAllocator::Construct(parent, descriptor,
        // name, level) (cpp:1025), which the XDK expands here (ARTIST has no out-of-line copy).
        mRuntimeAllocator.Construct(GetSystemAllocator(), lRunTimeDescriptor, "Runtime", 1);

        {
            // DWARF :574 scope (lEmbeddedTextureDescriptor). The PS3 body hands it to LinearResourceAllocator::Construct(
            // parent, descriptor, name) (cpp:1235); the X360 body (ARTIST 0x82666EE0 / 0x82666EFC) takes the two
            // lanes straight from XPhysicalAlloc instead, so lExtendedDescriptor / lMemory (that member's DWARF locals,
            // :1238 / :1241) are named after their roles there. No DWARF covers the X360 variant.
            rw::ResourceDescriptor lEmbeddedTextureDescriptor;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[0].m_size = 0x20000;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[0].m_alignment = 0x10000;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[2].m_size = 0x300000;
            lEmbeddedTextureDescriptor.m_baseResourceDescriptors[2].m_alignment = 0x10000;
            rw::ResourceDescriptor lExtendedDescriptor;
            lExtendedDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(lEmbeddedTextureDescriptor);
            rw::Resource lMemory;
            lMemory.m_baseResources[0] = XPhysicalAlloc(
                lExtendedDescriptor.m_baseResourceDescriptors[0].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
            lMemory.m_baseResources[2] = XPhysicalAlloc(
                lExtendedDescriptor.m_baseResourceDescriptors[2].m_size, MAXULONG_PTR, 0x10000, 0x20000004);
            mEmbeddedTextureAllocator.Construct(rw::LinearResourceAllocator::Initialize(
                lMemory, lEmbeddedTextureDescriptor), 0);
        }
    }

    void Allocators::Construct()
    {
        PrintConsoleMemory("Pre-allocators construction");
        mInitialDefaultAllocator.CheckRenderwareBudget();
        const CgsMemory::MemoryBank::Params* lpRootBankParams =
            MemoryMapImageInitializer::GetImage().maBanks[0].GetParams();
        ConstructGlobalSystemMemory();
        ConstructGlobalDebugMemory();
        ConstructGlobalGraphicsMemory();
        ConstructGlobalResourceMemory(lpRootBankParams);
        ConstructChildAllocators();
        rw::ResourceAllocatorRegistry::SetDefaultAllocator(&mGlobalSystemAllocator);
        PrintConsoleMemory("Post-allocators construction");
    }

    // ARTIST826651C0: real descriptor validation, diagnostics, allocation and
    // per-requested-lane pointer/alignment validation. No native arena fallback.
    rw::Resource LinearResourceAllocator::DoAllocate(
        const rw::ResourceDescriptor& lrDescriptor, const char* lpcName)
    {
        s32 liIndex;
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[3].m_size == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1293);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[4].m_size == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1294);
        CGS_ASSERT_STREAM_AT(lrDescriptor.m_baseResourceDescriptors[1].m_size == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1295);
        CGS_ASSERT_STREAM_AT(mpLinearAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1305);

        const rw::ResourceDescriptor lAvailable = mpLinearAllocator->GetAvailable();
        // ARTIST 0x826653F8..0x82665410: the name is tested first, the print flag inside each arm.
        if (mpcName)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Executing allocations into " << mpcName << "\n";
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Executing allocations: \n";
        }
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                u32 luMB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                u32 luKB = (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                u32 luB = lrDescriptor.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                char lacOutput[256];
                CgsCore::SPrintf(lacOutput, 256, "Size:  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
                luMB = lAvailable.m_baseResourceDescriptors[liIndex].m_size / (1024 * 1024);
                luKB = (lAvailable.m_baseResourceDescriptors[liIndex].m_size - luMB * 1024 * 1024) / 1024;
                luB = lAvailable.m_baseResourceDescriptors[liIndex].m_size - (luMB * 1024 + luKB) * 1024;
                CgsCore::SPrintf(lacOutput, 256, "Free:  %umb %ukb %ub of %s\n", luMB, luKB, luB,
                    KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex]);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << lacOutput;
            }
        }
        rw::Resource lRetVal = mpLinearAllocator->DoAllocate(lrDescriptor, lpcName);
        for (liIndex = 0; liIndex < 5; ++liIndex)
        {
            if (lrDescriptor.m_baseResourceDescriptors[liIndex].m_size > 0)
            {
                void* lpMemory = lRetVal.m_baseResources[liIndex];
                CGS_ASSERT_STREAM_AT(lpMemory != 0,
                    "Failed to allocate memory type " << KAC_DEFAULT_LINEAR_RESOURCE_NAMES[liIndex] << "\n",
                    CGS_ARTIST_FILE, 1355);
                u32 luAlignment = lrDescriptor.m_baseResourceDescriptors[liIndex].m_alignment;
                CGS_ASSERT_STREAM_AT(reinterpret_cast<u32>(lpMemory) % luAlignment == 0,
                    "Allocated memory is not aligned to " << luAlignment << "bytes\n",
                    CGS_ARTIST_FILE, 1358);
            }
        }
        return lRetVal;
    }

    void LinearResourceAllocator::DoFree(const rw::Resource& lrResource)
    {
        CGS_ASSERT_STREAM_AT(lrResource.m_baseResources[3] == 0,
            "We don't support unitialized memory\n", CGS_ARTIST_FILE, 1385);
        CGS_ASSERT_STREAM_AT(lrResource.m_baseResources[4] == 0,
            "We don't support disposable unitialized memory\n", CGS_ARTIST_FILE, 1386);
        CGS_ASSERT_STREAM_AT(lrResource.m_baseResources[1] == 0,
            "We don't support disposable memory\n", CGS_ARTIST_FILE, 1387);
        CGS_ASSERT_STREAM_AT(mpLinearAllocator != 0,
            "General allocator not set\n", CGS_ARTIST_FILE, 1397);
        mpLinearAllocator->DoFree(lrResource);
    }

    void LinearResourceAllocator::DoFreeDisposable(rw::Resource& /*lrResource*/)
    {
        CGS_ASSERT_STREAM_AT(mpLinearAllocator != 0, "General allocator not set\n", CGS_ARTIST_FILE, 1414);
        CGS_FAIL_STREAM_AT("Should never be allocating or freeing disposable memory!!!\n",
            CGS_ARTIST_FILE, 1415);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNRESOURCEALLOCATOR_FILE
