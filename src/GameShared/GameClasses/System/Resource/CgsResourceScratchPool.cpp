#include "GameShared/GameClasses/System/Resource/CgsResourceScratchPool.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <cstdlib>
#include "types.hpp"

#define CGS_ARTIST_SCRATCH_POOL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceScratchPool.cpp"

namespace CgsResource
{
    namespace
    {
        // ARTIST 828F6BE4..828F6C28: next power of two >= 3 * maxEntries.
        s32 ScratchHashLength(s32 liMaxEntries)
        {
            u64 luLength = 3 * static_cast<s64>(liMaxEntries) - 1;
            luLength |= luLength >> 1;
            luLength |= luLength >> 2;
            luLength |= luLength >> 4;
            luLength |= luLength >> 8;
            luLength |= luLength >> 16;
            return static_cast<s32>(luLength + 1);
        }
    }

    // Inlined in PoolModule::Construct, ARTIST 828FC0B8 (0x828FC4D8..0x828FC530). PS3 DecFIGS statement order
    // (CgsResourceScratchPool.cpp:36..:60): the four entry fields :38..:41, the prepare / release stages :43 / :44,
    // the bank id :46, the allocator :48, the two streams :50 / :51 (their SetMaxToMove expansions,
    // CgsDistributionStream.h:120, store 0xA00000 at ARTIST 0x828FC514 / 0x828FC518) and the per-type allocators
    // :56..:58 (DWARF local liIndex :55). ARTIST's inlined body stores nothing else: meUpdateStage, miCurrentMemType,
    // mpDistributionEntries and mImportHashTable are never written here.
    void ScratchPool::Construct()
    {
        s32 liIndex;                                       // :55

        mpEntries = 0;                                     // :38
        mpEntryIds = 0;                                    // :39
        muNumEntries = 0;                                  // :40
        muMaxEntries = 0;                                  // :41
        mePrepareStage = E_PREPARESTAGE_START;             // :43
        meReleaseStage = E_RELEASESTAGE_DONE;              // :44
        miBankId = -1;                                     // :46
        mAllocator.Construct();                            // :48
        mGatherStream.Construct();                         // :50
        mScatterStream.Construct();                        // :51
        mGatherStream.SetMaxToMove(10485760);
        mScatterStream.SetMaxToMove(10485760);
        for (liIndex = 0; liIndex < KI_NUM_TYPES; ++liIndex)   // :56
            maResourceAllocators[liIndex].Construct();     // :58
    }

    // Inlined in ARTIST PoolModule::Construct before ScratchPool::InitPool: 0x828FC534..0x828FC570 is a switch on the
    // prepare stage whose START case stores its own value and falls into DONE (the PoolModule::Prepare pattern); the
    // default arm is the plain "Should never get here!" assert at CgsResourceScratchPool.cpp:92 (ARTIST 0x828FC544).
    bool ScratchPool::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mePrepareStage = E_PREPARESTAGE_START;
            // fall through
        case E_PREPARESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_DONE;
            meReleaseStage = E_RELEASESTAGE_START;
            return true;
        default:
            CGS_FAIL_AT("Should never get here!\n", CGS_ARTIST_SCRATCH_POOL_FILE, 92);
            return false;
        }
    }

    // DWARF CgsResourceScratchPool.h:222 / :228 names `luTotal` and `lLinearAllocatorHeaderDesc`. ARTIST computes the
    // per-entry tables first (0x828E2BE4 `mulli r30,r11,0x2c`), then asks the linear allocator for its own header's
    // descriptor (0x828E2BE8 -> 0x82BBCF10, r4 = &lpInitOptions->mResource, r5 = &lpInitOptions->mDescriptor) and adds
    // its size (0x828E2C30 `lwz r10,0x50(r1)`) to the hash tables' bytes.
    u32 ScratchPool::GetOverheadMemoryRequired(const InitOptions* lpInitOptions)
    {
        u32 luTotal = static_cast<u32>((sizeof(ScratchEntry) + sizeof(CgsMemory::DistributionStreamEntry) + sizeof(ID))
            * (lpInitOptions->muMaxEntries + 1u));
        ResourceDescriptor lLinearAllocatorHeaderDesc = rw::LinearResourceAllocator::GetResourceDescriptor(
            lpInitOptions->mResource, lpInitOptions->mDescriptor);
        luTotal += static_cast<u32>((sizeof(u64) + sizeof(ImportHashTableValue))
            * (ScratchHashLength(lpInitOptions->muMaxEntries) + 64u))
            + lLinearAllocatorHeaderDesc.m_baseResourceDescriptors[0].m_size;
        return luTotal;
    }

    // ARTIST 828F6B60..828F6E20. Overhead and resource staging buffers have
    // independent owners; carve only the tables from the overhead allocator.
    void ScratchPool::InitPool(const InitOptions* lpOptions)
    {
        mAllocator.Create(lpOptions->mpOverhead, lpOptions->muOverheadMemorySize);
        mAllocator.SetAlignment(KU_SCRATCH_MEMORY_ALIGNMENT);
        mpEntries = static_cast<ScratchEntry*>(mAllocator.Malloc(sizeof(ScratchEntry) * lpOptions->muMaxEntries));
        mpDistributionEntries = static_cast<CgsMemory::DistributionStreamEntry*>(
            mAllocator.Malloc(sizeof(CgsMemory::DistributionStreamEntry) * lpOptions->muMaxEntries));
        mpEntryIds = static_cast<ID*>(mAllocator.Malloc(sizeof(ID) * (lpOptions->muMaxEntries + 1u)));
        const s32 liHashLength = ScratchHashLength(lpOptions->muMaxEntries);
        u64* lpuImportHashKeys = static_cast<u64*>(mAllocator.Malloc(sizeof(u64) * liHashLength));
        ImportHashTableValue* lpImportHashValues = static_cast<ImportHashTableValue*>(
            mAllocator.Malloc(sizeof(ImportHashTableValue) * liHashLength));
        mImportHashTable.Initialize(lpuImportHashKeys, lpImportHashValues, liHashLength);
        CGS_ASSERT_STREAM_AT(mpEntries != 0 && mpDistributionEntries != 0 && mpEntryIds != 0,
                             "Failiure to allocate\n", CGS_ARTIST_SCRATCH_POOL_FILE, 187);
        muNumEntries = 0;
        muMaxEntries = lpOptions->muMaxEntries;
        miBankId = lpOptions->miBankId;

        // ARTIST initializes the memory lane to a null address and a default descriptor
        // before converting the external RW records.
        SmallResource lResource;
        const SmallResourceDescriptor::SmallMemoryDescriptor lMemoryDescriptor;
        lResource.GetMemoryResource() = 0;
        Entry::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0] = lMemoryDescriptor;
        lResource.CreateFromRWResource(lpOptions->mResource);
        lDescriptor.CreateFromRWDescriptor(lpOptions->mDescriptor);
        for (s32 li = 0; li < KI_NUM_TYPES; ++li)
        {
            const u32 luSize = lDescriptor.m_baseResourceDescriptors[li].m_size;
            if (luSize != 0)
            {
                void* const lpResource = lResource.m_baseResources[li];
                CGS_ASSERT_STREAM_AT(lpResource != 0, "Allocator has NULL pointer\n", CGS_ARTIST_SCRATCH_POOL_FILE, 212);
                maResourceAllocators[li].Create(lpResource, luSize);
            }
        }
    }

    // ARTIST 828EDE08: rewind each resource allocator and clear all 64-bit keys.
    void ScratchPool::Clear()
    {
        muNumEntries = 0;
        for (s32 li = 0; li < KI_NUM_TYPES; ++li)
            maResourceAllocators[li].FreeAll();
        mImportHashTable.Clear();
    }

    // ARTIST 828D7E50; native ScratchEntry widens its three pointers.
    ScratchEntry* ScratchPool::GetEntry(u32 luIndex)
    {
        CGS_ASSERT_STREAM_AT(luIndex < muNumEntries, "Entry out of range\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceScratchPool.h", 254);
        return &mpEntries[luIndex];
    }

    // ARTIST 828EDE80: r4=resource entry, r5=pool slot, r6=memory type,
    // r7=destination pointer. Failed staging consumes no entry or hash slot.
    void* ScratchPool::AddEntry(Entry* lpEntry, s32 liEntryId, s32 liMemType, void* lpDestLocation)
    {
        if (muNumEntries >= muMaxEntries)
            return 0;

        ScratchEntry& lrScratch = mpEntries[muNumEntries];
        mpEntryIds[muNumEntries] = lpEntry->mID;
        const u32 luSize = lpEntry->mResourceDescriptor.m_baseResourceDescriptors[liMemType].m_size;
        const u32 luAlignment = lpEntry->mResourceDescriptor.m_baseResourceDescriptors[liMemType].m_alignment;
        CgsMemory::LinearMalloc& lrAllocator = maResourceAllocators[liMemType];
        lrAllocator.SetAlignment(luAlignment);
        void* lpTempLocation = lrAllocator.Malloc(luSize);
        if (!lpTempLocation)
            return 0;

        lrScratch.miEntryId = liEntryId;
        void* const lpSourceLocation = lpEntry->GetResourceMemory().m_baseResources[liMemType];
        lrScratch.mpTempLocation = lpTempLocation;
        lrScratch.mpDestLocation = lpDestLocation;
        lrScratch.muSize = luSize;
        lrScratch.mpSrcLocation = lpSourceLocation;
        mImportHashTable.AddEntry(lpEntry->mID, lpTempLocation, lpDestLocation);
        ++muNumEntries;
        return lrScratch.mpTempLocation;
    }

    // ARTIST 828E3398. Build the gather list first, then arm the stream.
    void ScratchPool::BeginDistribution(s32 liMemType)
    {
        CGS_ASSERT_STREAM_AT(meUpdateStage == E_UPDATESTAGE_IDLE, "Can not begin distribution during none-idle stage\n",
                             CGS_ARTIST_SCRATCH_POOL_FILE, 316);
        miCurrentMemType = liMemType;
        BuildGatherDistributionList();
        CGS_ASSERT_STREAM_AT(mpDistributionEntries != 0, "Distribution entries are NULL\n",
                             CGS_ARTIST_SCRATCH_POOL_FILE, 322);
        CGS_ASSERT_STREAM_AT(maResourceAllocators[miCurrentMemType].GetStartAddress() != 0,
            "Linear allocator is NULL for memtype " << miCurrentMemType << "\n", CGS_ARTIST_SCRATCH_POOL_FILE, 323);
        mGatherStream.Execute(mpDistributionEntries, muNumEntries,
            static_cast<u8*>(maResourceAllocators[miCurrentMemType].GetStartAddress()), miCurrentMemType);
        meUpdateStage = E_UPDATESTAGE_GATHERING;
    }

    // ARTIST 828E3568. Scatter is armed once the entire gather completes.
    bool ScratchPool::UpdateGather()
    {
        CGS_ASSERT_STREAM_AT(meUpdateStage == E_UPDATESTAGE_GATHERING, "Can not call UpdateGather unless in gather stage\n",
                             CGS_ARTIST_SCRATCH_POOL_FILE, 342);
        if (mGatherStream.Update())
        {
            BuildScatterDistributionList();
            mScatterStream.Execute(mpDistributionEntries, muNumEntries,
                static_cast<u8*>(maResourceAllocators[miCurrentMemType].GetStartAddress()), miCurrentMemType);
            meUpdateStage = E_UPDATESTAGE_SCATTERING;
            return true;
        }
        return false;
    }

    // ARTIST 828D8DE0.
    bool ScratchPool::UpdateScatter()
    {
        CGS_ASSERT_STREAM_AT(meUpdateStage == E_UPDATESTAGE_SCATTERING, "Can not call UpdateScatter unless in scatter stage\n",
                             CGS_ARTIST_SCRATCH_POOL_FILE, 370);
        if (mScatterStream.Update())
        {
            meUpdateStage = E_UPDATESTAGE_IDLE;
            return true;
        }
        return false;
    }

    // ARTIST 828D8EA8. The list uses byte offsets into this memory type's
    // packed allocator; alignment gaps must not be collapsed between entries.
    void ScratchPool::BuildGatherDistributionList()
    {
        const uintptr_t luBase = reinterpret_cast<uintptr_t>(maResourceAllocators[miCurrentMemType].GetStartAddress());
        for (u32 luIndex = 0; luIndex < muNumEntries; ++luIndex)
        {
            mpDistributionEntries[luIndex].mpScatteredAddress = static_cast<u8*>(mpEntries[luIndex].mpSrcLocation);
            mpDistributionEntries[luIndex].muLength = mpEntries[luIndex].muSize;
            mpDistributionEntries[luIndex].muPackedOffset = static_cast<u32>(reinterpret_cast<uintptr_t>(mpEntries[luIndex].mpTempLocation) - luBase);

            CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpDistributionEntries[luIndex].mpScatteredAddress) & 15u) == 0,
                                 "Source address for entry " << luIndex << " is "
                                     << static_cast<u32>(reinterpret_cast<uintptr_t>(mpDistributionEntries[luIndex].mpScatteredAddress))
                                     << " - not multiple of 16 bytes\n",
                                 CGS_ARTIST_SCRATCH_POOL_FILE, 407);
            CGS_ASSERT_STREAM_AT((mpDistributionEntries[luIndex].muPackedOffset & 15u) == 0,
                                 "Dest offset for entry " << luIndex << " is "
                                     << mpDistributionEntries[luIndex].muPackedOffset << " - not multiple of 16 bytes\n",
                                 CGS_ARTIST_SCRATCH_POOL_FILE, 408);
            CGS_ASSERT_STREAM_AT((mpDistributionEntries[luIndex].muLength & 15u) == 0,
                                 "Size for entry " << luIndex << " is "
                                     << mpDistributionEntries[luIndex].muLength << " - not multiple of 16 bytes\n",
                                 CGS_ARTIST_SCRATCH_POOL_FILE, 409);
        }
    }

    // ARTIST 828D9330: retain length/packed offset; only replace source by dest.
    void ScratchPool::BuildScatterDistributionList()
    {
        for (u32 lu = 0; lu < muNumEntries; ++lu)
            mpDistributionEntries[lu].mpScatteredAddress = static_cast<u8*>(mpEntries[lu].mpDestLocation);
    }

    // ARTIST 828D9378 compares complete unsigned 64-bit IDs, not their low words.
    s32 ScratchPool::SortIdsQSortCallback(const void* lpLeft, const void* lpRight)
    {
        const u64 luRight = static_cast<const ID*>(lpRight)->GetHash();
        const u64 luLeft = static_cast<const ID*>(lpLeft)->GetHash();
        if (luLeft < luRight)
            return -1;
        if (luLeft > luRight)
            return 1;
        return 0;
    }
}

#undef CGS_ARTIST_SCRATCH_POOL_FILE
