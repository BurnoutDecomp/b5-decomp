#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsAllocatePoolModuleState.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"        // Pool / AllocListSet / NewResource / Entry / SmallResource
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"  // PoolModule::FindResourceType / KI_MAX_ALLOCATION_REQUESTS
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePerformanceUtils.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                         // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // gpDebugPrint / gxMessageFilterFlags
#define CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsAllocatePoolModuleState.cpp"
#define CGS_ARTIST_FILE_CGSRESOURCEBUNDLE2_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceBundle2.h"
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// THIS TU (GameShared/.../PoolModuleStates/CgsAllocatePoolModuleState.cpp) -- the working steps of the
// PoolModule's "allocate a resource list" state machine:
//   CgsResource::AllocatePoolModuleState::BeginAllocation          @ 0x828DA568
//   CgsResource::AllocatePoolModuleState::CheckListDependencies    @ 0x828FF228
//   CgsResource::AllocatePoolModuleState::CheckEntryListDependency @ 0x828F7AE8
//   CgsResource::AllocatePoolModuleState::CreateResourceList       @ 0x828FF480
//   CgsResource::AllocatePoolModuleState::CreateEntryListResource  @ 0x828F7BA0
//   CgsResource::AllocatePoolModuleState::UndoEntryCreations       @ 0x828F7CB0
// Each is bodied against the X360 asm; the pool/bundle/entry collaborators are reached through their
// owning types' named members and accessors (Pool ref-count / import-count / batch-slot / create /
// alloc-request API, BundleV2::ResourceEntry size/type getters, Entry::mResource), not raw offsets.
// The X360 asserts that stream a formatted message into the debug buffer are expressed through
// CGS_ASSERT (the streamed id, like the file/line, is dropped -- the same convention the sibling
// De-/IntelliFrag states use). Debug prints go through the gpDebugPrint stream, gated on the message
// filter, exactly as the asm does.

namespace CgsResource
{
    // Inlined into ARTIST PoolModule::Construct 828FC0B8. The generated list type
    // caches its virtual type ID and defragmentation policy just like registered types.
    // PS3 DecFIGS line order (CgsAllocatePoolModuleState.cpp:50..:66): the list id first (its
    // HashString call is the only call before the stores), then mpPoolModule :53, mpPool :54,
    // the working set :55..:59, meState :60 and the three flags :61..:63.
    void AllocatePoolModuleState::Construct(PoolModule* lpPoolModule)
    {
        mListId.Construct("");
        mpPoolModule = lpPoolModule;
        mpPool = 0;
        mpEntries = 0;
        miNumEntries = 0;
        mpAllocListSet = 0;
        mpOutNeeds = 0;
        mpOutResources = 0;
        meState = E_STATE_IDLE;
        mbAllowFailiure = false;
        mbCreateEntryListResource = false;
        mbWaitingForPurgatory = false;
        mEntryListResourceType.InitCachedValues();
    }

    // Inlined at 829048FC..8290494C. The driver fills miEventId and mbFailed.
    void AllocatePoolModuleState::GenerateResponse(Events::AllocateResourceListResponse* lpResponse)
    {
        lpResponse->mpUser = 0;
        lpResponse->miEventId = 0;
        lpResponse->miPoolId = mpPool->GetId();   // ARTIST 0x82904918..0x82904924 reads the id with no null test
        lpResponse->mListId = mListId;
        lpResponse->miNumEntries = miNumEntries;
        lpResponse->mpEntries = mpEntries;
        lpResponse->mpNeeds = mpOutNeeds;
        lpResponse->mpResources = mpOutResources;
        lpResponse->mpListEntry = mpOutListEntry;
    }

    // 82902640. Creation and successful allocation/merge fall through within one
    // update. Pending purgatory and defragmentation retain the working set across frames.
    AllocatePoolModuleState::EAllocateResult AllocatePoolModuleState::Update()
    {
        switch (meState)
        {
        case E_STATE_IDLE:
            return E_RESULT_SUCCESS;
        case E_STATE_CHECK_CREATE_ENTRIES:
        {
            PoolPerfMonHelper lAllocListPerfHelper(Pool::_miPoolAllocateResourceListPerfMon);
            NewResource lNewResource; // DecFIGS line 131, ARTIST initializes its three descriptor lanes.
            mpAllocListSet->ClearCountsAndResults();
            miNeedCount = static_cast<s16>(CheckListDependencies());
            if (Pool::_miPoolCreateEntriesPerfMon > -1)
                CgsDev::PerfMonCpu::StartMonitor(Pool::_miPoolCreateEntriesPerfMon);
            if (!CreateResourceList())
            {
                meState = E_STATE_IDLE;
                if (mbAllowFailiure)
                    return E_RESULT_FAILED_SAFELY;
                return E_RESULT_ERROR;
            }
            if (Pool::_miPoolCreateEntriesPerfMon > -1)
                CgsDev::PerfMonCpu::StopMonitor(Pool::_miPoolCreateEntriesPerfMon);
        }
            // fall through
        case E_STATE_ALLOCATE:
        {
            meState = E_STATE_ALLOCATE;
            PoolPerfMonHelper lPerfVar(Pool::_miPoolAllocatePerfMon);
            const Pool::ECreateResult leResult = mpPool->ExecuteBatchAllocations(mpAllocListSet, mbWaitingForPurgatory);
            if (leResult != Pool::CREATERESULT_OK && mpPool->GetNumEntriesInPurgatory() > 0)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Failed to allocate into pool " << mpPool->GetName()
                        << " - pending until there are no more resources in purgatory:\n";
                mbWaitingForPurgatory = true;
                DebugPrintAllocListSet();
                return E_RESULT_PEND;
            }
            if (leResult == Pool::CREATERESULT_OUTOFMEMORY)
            {
                UndoEntryCreations();
                if (mbAllowFailiure)
                {
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "Failed to allocate into pool " << mpPool->GetName()
                            << " - failing safely:\n";
                    DebugPrintAllocListSet();
                    return E_RESULT_FAILED_SAFELY;
                }
                else
                {
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "Failed to allocate into pool " << mpPool->GetName()
                            << " - error:\n";
                    DebugPrintAllocListSet();
                    return E_RESULT_ERROR;
                }
            }
            if (leResult == Pool::CREATERESULT_NEEDDEFRAGGING)
            {
                meState = E_STATE_DEFRAG_WAITING;
                return E_RESULT_DEFRAGMENT;
            }
        }
            // fall through
        case E_STATE_MERGE_ALLOCATIONS:
        case E_STATE_DEFRAG_WAITING:
        {
            meState = E_STATE_MERGE_ALLOCATIONS;
            if (Pool::_miPoolMergeAllocatePerfMon > -1)
                CgsDev::PerfMonCpu::StartMonitor(Pool::_miPoolMergeAllocatePerfMon);
            mpPool->MergeBatchAllocations(mpAllocListSet, mpEntries, mpOutResources);
            if (Pool::_miPoolMergeAllocatePerfMon > -1)
                CgsDev::PerfMonCpu::StopMonitor(Pool::_miPoolMergeAllocatePerfMon);
            Entry* lpList = CreateEntryListResource();
            if (!lpList)
            {
                CGS_FAIL_STREAM_AT("Could not create resource to hold entry list with " << miNumEntries << " entries\n",
                                   CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE, 238);
                meState = E_STATE_IDLE;
                return E_RESULT_ERROR;
            }
            mpOutListEntry = lpList;
            meState = E_STATE_IDLE;
            --miCountDown;
            return E_RESULT_SUCCESS;
        }
        default:
            CGS_FAIL_STREAM_AT("Allocate internal state is invalid\n", CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE, 256);
            return E_RESULT_ERROR;
        }
    }

    // 828DA658; tables at ARTIST 820F7018 (results) and 820F702C (memory types).
    void AllocatePoolModuleState::DebugPrintAllocListSet()
    {
        s32 liMemType;   // DWARF CgsAllocatePoolModuleState.cpp:608
        // ARTIST 0x828DA6B4..0x828DA820 tests the filter flag four times (0x828DA6C4, 0x828DA718, 0x828DA790, 0x828DA7F0),
        // each guarding one chained statement on a single gpDebugPrint load: "Memory type " << type name (0x828DA6D8..0x828DA714,
        // null name -> "<NULLSTRING>"), ", attempted allocations: " << count (0x828DA72C..0x828DA78C), ", result: " << result name
        // (0x828DA7A4..0x828DA7EC) and "\n" (0x828DA804..0x828DA814). The two name tables are the header constants DecFIGS names
        // (CgsSmallResourcePS3.h:60, CgsResourceHeap.h:153), addressed from one base (r23 = 0x820F7018, the type names at +0x14).
        for (liMemType = 0; liMemType < 3; ++liMemType)
        {
            if (mpAllocListSet->manAllocRequestCounts[liMemType] > 0)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Memory type " << SMALL_RESOURCE_TYPE_NAMES[liMemType];
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << ", attempted allocations: " << mpAllocListSet->manAllocRequestCounts[liMemType];
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << ", result: " << KAC_BATCH_ALLOC_RESULT_TEXT[mpAllocListSet->maeAllocRequestResults[liMemType]];
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "\n";
            }
        }
    }

    // -------- BeginAllocation @ 0x828DA568 --------
    // Latch the request working set and move the machine out of idle. The X360 asserts the machine was
    // idle (streamed message) before overwriting the working set; miCountDown is armed to 1 and the two
    // create/purgatory flags are cleared.
    void AllocatePoolModuleState::BeginAllocation(Pool* lpPool, ID lListId,
                                                  const BundleV2::ResourceEntry* lpEntries, s32 liNumEntries,
                                                  AllocListSet* lpAllocListSet, bool* lpOutNeeds,
                                                  SmallResource* lpOutResources, bool lbAllowFailiure)
    {
        CGS_ASSERT_STREAM_AT(meState == E_STATE_IDLE, "Can not begin allocation during none-idle state\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsAllocatePoolModuleState.cpp", 88);   // :88

        mpPool         = lpPool;
        mListId        = lListId;
        mpEntries      = lpEntries;
        miNumEntries   = liNumEntries;
        meState        = E_STATE_CHECK_CREATE_ENTRIES;   // stw 1, 0(this)
        mpAllocListSet = lpAllocListSet;
        mpOutNeeds     = lpOutNeeds;
        mpOutResources = lpOutResources;
        miCountDown    = 1;                               // stw 1, 0x3C
        mbAllowFailiure           = lbAllowFailiure;
        mbCreateEntryListResource = false;
        mbWaitingForPurgatory     = false;
    }

    // -------- CheckListDependencies @ 0x828FF228 --------
    // For each bundle entry: resolve it (following dependency pools). If present, bump the containing
    // pool's ref-count (and, when logging is enabled, warn about a size mismatch between the resident
    // resource and the one the bundle asks for -- a hash collision). If absent, count it and mark it as
    // needing creation. Finally latch whether the entry-list resource itself must be created.
    s32 AllocatePoolModuleState::CheckListDependencies()
    {
        s32    liIndex;
        Pool*  lpContainingPool;
        Entry* lpResource;
        s32    liResourceIndex;
        s32    liNeedCount = 0;

        for (liIndex = 0; liIndex < miNumEntries; ++liIndex)
        {
            lpResource = mpPool->FindResourceWithDependencies(mpEntries[liIndex].mResourceId, &lpContainingPool, true, 3, &liResourceIndex);
            if (lpResource == 0)
            {
                ++liNeedCount;
                mpOutNeeds[liIndex] = true;
            }
            else
            {
                s16 liRefCount;
                s32 liMemTypeIndex;

                // Hash-collision check: the resident resource's size per memory type must match the bundle's.
                for (liMemTypeIndex = 0; liMemTypeIndex < static_cast<s32>(BundleV2::E_MEMTYPE_NUMTYPES); ++liMemTypeIndex)
                {
                    if (lpResource->mResourceDescriptor.GetBaseResourceDescriptor(liMemTypeIndex).GetSize() != mpEntries[liIndex].GetUncompressedSize(liMemTypeIndex))
                    {
                        // 0x828FF3BC..0x828FF3E8: the resident resource's pointer, streamed through its own formatter.
                        if (CgsDev::Message::gxMessageFilterFlags & 1)
                            *CgsDev::Log::gpDebugPrint << "Hash conflict - resource " << mpEntries[liIndex].mResourceId << ", " << lpResource->mPtr << " conlicts\n";   // sic (0x820FBD64)
                    }
                }

                liRefCount = lpContainingPool->GetEntryRefCount(liResourceIndex);
                lpContainingPool->SetEntryRefCount(liResourceIndex, liRefCount > 0 ? liRefCount + 1 : 1);
                mpOutNeeds[liIndex] = false;
            }
        }

        mbCreateEntryListResource = CheckEntryListDependency();
        return liNeedCount;
    }

    // -------- CheckEntryListDependency @ 0x828F7AE8 --------
    // True if the list's own entry-list resource is absent (needs creating). When present, bump its
    // ref-count (start it at 1 if it had lapsed to <= 0).
    bool AllocatePoolModuleState::CheckEntryListDependency()
    {
        // DWARF CgsAllocatePoolModuleState.cpp:482 / :483: `Entry* lpResource` and `int32_t liIndex`; its call lists name
        // Pool::GetEntryRefCount / IncEntryRefCount / SetEntryRefCount (header-inline accessors). ARTIST 0x828F7B34
        // tests the count `> 0` for the increment and sets 1 otherwise; both arms return false (0x828F7B40 / 0x828F7B68).
        Entry* lpResource;
        s32 liIndex;
        lpResource = mpPool->FindResource(mListId, true, 3, &liIndex);
        if (lpResource != 0)
        {
            if (mpPool->GetEntryRefCount(liIndex) > 0)
            {
                mpPool->IncEntryRefCount(liIndex);
            }
            else
            {
                mpPool->SetEntryRefCount(liIndex, 1);
            }
            return false;
        }
        return true;
    }

    // -------- CreateResourceList @ 0x828FF480 --------
    // Reserve a batch of pool slots (one per entry needing creation, plus one for the entry-list
    // resource if it too must be created). For every entry flagged as needing creation, build a
    // NewResource from the bundle entry and create it in its reserved slot, staging its allocation
    // request. Finally, if required, create the entry-list resource itself with a computed
    // size (its id table). Returns false on any pool create failure.
    bool AllocatePoolModuleState::CreateResourceList()
    {
        s32         liIndex;
        NewResource lNewResource;
        Entry*      lpResource;
        s32         liNeedCount;

        liNeedCount = miNeedCount;
        if (mbCreateEntryListResource)
            ++liNeedCount;

        const s16* lpiSlotIndices = mpPool->CreateBatchEntrySlots(liNeedCount);
        if (!lpiSlotIndices)
            return false;

        CGS_ASSERT_STREAM_AT(miNeedCount <= PoolModule::KI_MAX_ALLOCATION_REQUESTS,
            "There are more entries in this bundle than there are allocation requests - increment KI_MAX_ALLOCATION_REQUESTS\n", CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE, 390);

        miNeedCount = 0;
        for (liIndex = 0; liIndex < miNumEntries; ++liIndex)
        {
            if (mpOutNeeds[liIndex])
            {
                const BundleV2::ResourceEntry& lEntry = mpEntries[liIndex];

                lNewResource.mID = lEntry.mResourceId;
                lEntry.GetUncompresssedResourceDescriptor(&lNewResource.mResourceDescriptor);
                lNewResource.mpResourceType = mpPoolModule->FindResourceType(lEntry.muResourceTypeId);
                CGS_ASSERT_STREAM_AT(lNewResource.mpResourceType != 0, "Invalid resource type on resource " << lNewResource.mID,
                                     CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE, 407);
                lNewResource.miNumImports        = lEntry.muImportCount;
                lNewResource.muImportTableOffset = lEntry.muImportOffset;

                if (mpPool->CreateEntryInSlot(&lNewResource, &lpResource, lpiSlotIndices[miNeedCount], false) != Pool::CREATERESULT_OK)
                    return false;

                mpPool->BuildAllocRequestForEntry(mpAllocListSet, lpiSlotIndices[miNeedCount], lpResource);
                mpPool->SetEntryImportCount(lpiSlotIndices[miNeedCount], liIndex);   // slot -> bundle-entry index reverse map
                ++miNeedCount;
            }
        }

        if (mbCreateEntryListResource)
        {
            lNewResource.mID                 = mListId;
            lNewResource.miNumImports        = 0;
            lNewResource.muImportTableOffset = 0;
            lNewResource.mpResourceType      = &mEntryListResourceType;
            // 0x828FF730..0x828FF73C: three double-word zero stores over the descriptor.
            memset(&lNewResource.mResourceDescriptor, 0, sizeof(lNewResource.mResourceDescriptor));

            s32 liRequiredSize = miNumEntries * 8 + EntryListResource::KI_HEADERSIZE;
            s32 liPoolAlign    = mpPool->GetHeapAlignment(E_MEMTYPE_MAINMEMORY);
            lNewResource.mResourceDescriptor.m_baseResourceDescriptors[0].m_size      = (liRequiredSize + liPoolAlign - 1) & ~(liPoolAlign - 1);
            lNewResource.mResourceDescriptor.m_baseResourceDescriptors[0].m_alignment = liPoolAlign;

            if (mpPool->CreateEntryInSlot(&lNewResource, &lpResource, lpiSlotIndices[miNeedCount], false) != Pool::CREATERESULT_OK)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Failed to create entry list resource\n";
                return false;
            }

            mpPool->BuildAllocRequestForEntry(mpAllocListSet, lpiSlotIndices[miNeedCount], lpResource);
            mpPool->SetEntryImportCount(lpiSlotIndices[miNeedCount], -1);
        }

        return true;
    }

    // -------- CreateEntryListResource @ 0x828F7BA0 --------
    // Find the (now created) entry-list resource. If we created it this pass, write the member id table
    // into its resource memory (count + packed ids). Returns the resolved entry.
    Entry* AllocatePoolModuleState::CreateEntryListResource()
    {
        s32    liIndex;
        Entry* lpResource = mpPool->FindResource(mListId, true, 3, &liIndex);
        CGS_ASSERT_STREAM_AT(lpResource, "Could not find entry list resource\n", CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE, 527);

        if (mbCreateEntryListResource)
        {
            EntryListResource* lpData =
                static_cast<EntryListResource*>(lpResource->GetResourceMemory().GetMemoryResource());

            lpData->muNumEntries = static_cast<u32>(miNumEntries);
            lpData->macOwnerName[0] = 0;
            for (s32 i = 0; i < miNumEntries; ++i)
            {
                lpData->mIds[i] = mpEntries[i].mResourceId;
            }
        }

        return lpResource;
    }

    // -------- UndoEntryCreations @ 0x828F7CB0 --------
    // Roll back the ref-count increments CheckListDependencies made: for every entry that was already
    // present (mpOutNeeds[i] == false), re-resolve it and decrement its ref-count on the pool.
    void AllocatePoolModuleState::UndoEntryCreations()
    {
        for (s32 i = 0; i < miNumEntries; ++i)
        {
            if (mpOutNeeds[i])
            {
                continue;
            }

            Pool* lpContainingPool;
            s32   liResourceIndex;
            Entry* lpResource = mpPool->FindResourceWithDependencies(mpEntries[i].mResourceId, &lpContainingPool,
                                                                     true, 3, &liResourceIndex);
            CGS_ASSERT_STREAM_AT(lpResource, "Could not find resourc even though it was there last frame\n", CGS_ARTIST_CGSALLOCATEPOOLMODULESTATE_FILE, 573);

            mpPool->DecEntryRefCount(liResourceIndex);
        }
    }
}

#undef CGS_ARTIST_FILE_CGSRESOURCEBUNDLE2_H
