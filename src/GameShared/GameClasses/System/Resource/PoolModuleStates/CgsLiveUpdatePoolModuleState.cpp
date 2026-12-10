#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsLiveUpdatePoolModuleState.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"        // Pool / NewResource / Entry / SmallResource
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"  // PoolModule::FindResourceType / GetPoolByIndex / KI_MAX_POOLS
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"        // Type::GetCachedId (type-id compare)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"    // Events::AllocateResourceListResponse
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                         // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // gpDebugPrint / gxMessageFilterFlags

#include <cstddef>   // offsetof (layout pin for the entry-list resource-memory view)
#include <cstring>   // memset (clear caller's "needs" flags when no pool holds the list)
#define CGS_ARTIST_CGSLIVEUPDATEPOOLMODULESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsLiveUpdatePoolModuleState.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// THIS TU (GameShared/.../PoolModuleStates/CgsLiveUpdatePoolModuleState.cpp) -- the working steps of the
// PoolModule's "live update" (in-place bundle hot-reload) state machine:
//   CgsResource::LiveUpdatePoolModuleState::BeginAllocation        @ 0x828DAAF0
//   CgsResource::LiveUpdatePoolModuleState::GenerateResponse       @ 0x828E4200
//   CgsResource::LiveUpdatePoolModuleState::CheckListDependencies  @ 0x828F8108
//   CgsResource::LiveUpdatePoolModuleState::FindPoolToUpdate       @ 0x828F8198
//   CgsResource::LiveUpdatePoolModuleState::DeleteOriginalResources@ 0x828FFAF0
//   CgsResource::LiveUpdatePoolModuleState::AllocateNewResources   @ 0x82902AD0
//   CgsResource::LiveUpdatePoolModuleState::CreateEntryListResource@ 0x82902FD8
// Each is bodied against the X360 asm; the pool/bundle/entry collaborators are reached through their
// owning types' named members and accessors, not raw offsets. The X360 asserts that stream a formatted
// message into the debug buffer are expressed through CGS_ASSERT (the streamed id, like the file/line, is
// dropped -- the same convention the sibling AllocatePoolModuleState uses). Debug prints go through the
// gpDebugPrint stream, gated on the message filter, exactly as the asm does.

namespace CgsResource
{
    // Inlined ARTIST PoolModule::Construct 828FC0B8. The remaining working
    // fields are set by BeginAllocation and the creation step before use.
    // PS3 DecFIGS line order (CgsLiveUpdatePoolModuleState.cpp:45..:55): the list id, mpPoolModule :48,
    // mpPool :49, mpEntries :50, miNumEntries :51, mpOutNeeds :52, mpOutResources :53, meState :54.
    void LiveUpdatePoolModuleState::Construct(PoolModule* lpPoolModule)
    {
        mListId.Construct("");
        mpPoolModule = lpPoolModule;
        mpPool = 0;
        mpEntries = 0;
        miNumEntries = 0;
        mpOutNeeds = 0;
        mpOutResources = 0;
        meState = E_STATE_IDLE;
    }

namespace
{
    // The entry-list resource's in-memory payload. CreateEntryListResource sizes the pool allocation as
    // alignUp(8 * miNumEntries + 263, poolAlign): a small header, the member count at +0x100, then the
    // packed array of member resource ids at +0x108. This is resource memory -- an allocated data blob
    // whose layout is fixed by the format, not a managed C++ object -- so it is addressed as a single
    // data view (the AGENTS.md serialised/resource-blob exception), not a chain of offset casts.
    struct EntryListResourceData
    {
        u8   muHeaderFlag;      // +0x000  cleared on (re)build
        u8   maPad0[0xFF];      // +0x001
        u32  muNumEntries;      // +0x100
        u8   maPad1[4];         // +0x104
        ID   maEntryIds[1];     // +0x108  (flexible: miNumEntries ids follow)

        static void AssertLayout()
        {
            CGS_STATIC_ASSERT((offsetof(EntryListResourceData, muNumEntries) == 0x100), "count @ +0x100");
            CGS_STATIC_ASSERT((offsetof(EntryListResourceData, maEntryIds)   == 0x108), "ids @ +0x108");
        }
    };
}

    // -------- BeginAllocation @ 0x828DAAF0 --------
    // Latch the request working set and move the machine out of idle. The X360 asserts the machine was
    // idle (streamed message) before overwriting the working set; the elapsed-wait counter is reset and
    // the step token is set to its start value (3).
    void LiveUpdatePoolModuleState::BeginAllocation(Pool* lpPool, ID lListId,
                                                    const BundleV2::ResourceEntry* lpEntries, s32 liNumEntries,
                                                    bool* lpOutNeeds, SmallResource* lpOutResources)
    {
        CGS_ASSERT_STREAM_AT(meState == E_STATE_IDLE, "Can not begin allocation during none-idle state\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsLiveUpdatePoolModuleState.cpp", 75);   // :75

        miElapsedWaitFrames = 0;              // stw 0, 0x38
        mpPool              = lpPool;          // stw r4, 0x04
        mListId             = lListId;         // std r5, 0x08
        mpEntries           = lpEntries;       // stw r6, 0x10
        miNumEntries        = liNumEntries;    // stw r7, 0x14
        meState             = E_STATE_WAIT;    // stw 3, 0x00
        mpOutNeeds          = lpOutNeeds;      // stw r8, 0x18
        mpOutResources      = lpOutResources;  // stw r9, 0x1C
    }

    // -------- Update @ 0x829066E0 (IDA export "Up") --------
    // Run one step of the live-update state machine and return an EAllocateResult. The machine walks
    // WAIT -> FREE_SOURCE_ENTRIES -> ALLOCATE -> IDLE, each state falling straight into the next within a
    // single call once its precondition is met (the X360 goto-chains the cases in exactly this order):
    //   WAIT: spin for 10 frames (returning BUSY) to let outstanding work settle, then advance.
    //   FREE_SOURCE_ENTRIES: pick the pool to update (if not already latched); if nothing holds any of the
    //     list's resources, clear the caller's "needs" flags and finish. Otherwise resolve dependencies
    //     (latching miNeedCount) and delete the original resource memory.
    //   ALLOCATE: allocate the new resource memory and (re)create the entry-list resource; on success
    //     latch mpOutListEntry and finish.
    // Any allocation failure drops the machine back to IDLE and returns ERROR.
    LiveUpdatePoolModuleState::EAllocateResult LiveUpdatePoolModuleState::Update()
    {
        switch (meState)
        {
        case E_STATE_IDLE:
            return E_RESULT_SUCCESS;

        case E_STATE_WAIT:
            if (++miElapsedWaitFrames < 10)
            {
                return E_RESULT_PEND;
            }
            meState = E_STATE_FREE_SOURCE_ENTRIES;
            // fall through

        case E_STATE_FREE_SOURCE_ENTRIES:
            meState = E_STATE_FREE_SOURCE_ENTRIES;

            if (mpPool == 0)
            {
                FindPoolToUpdate();
                if (mpPool == 0)
                {
                    // No resident copy of any list resource -> nothing to live-update.
                    memset(mpOutNeeds, 0, miNumEntries);
                    meState = E_STATE_IDLE;
                    return E_RESULT_SUCCESS;
                }
            }

            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                const char* lpcPoolName = mpPool->GetName();
                *CgsDev::Log::gpDebugPrint << "Live updating Pool [" << lpcPoolName << "]\n";
            }

            miNeedCount = static_cast<s16>(CheckListDependencies());
            if (miNeedCount == 0)
            {
                meState = E_STATE_IDLE;
                return E_RESULT_SUCCESS;
            }

            if (!DeleteOriginalResources())
            {
                meState = E_STATE_IDLE;
                return E_RESULT_ERROR;
            }
            // fall through

        case E_STATE_ALLOCATE:
        {
            meState = E_STATE_ALLOCATE;

            if (!AllocateNewResources())
            {
                meState = E_STATE_IDLE;
                return E_RESULT_ERROR;
            }

            Entry* lpListEntry = CreateEntryListResource();
            if (lpListEntry == 0)
            {
                CGS_FAIL_STREAM_AT("Could not create resource to hold entry list with " << miNumEntries << " entries\n",
                                   CGS_ARTIST_CGSLIVEUPDATEPOOLMODULESTATE_FILE, 179);
                meState = E_STATE_IDLE;
                return E_RESULT_ERROR;
            }

            mpOutListEntry = lpListEntry;
            meState = E_STATE_IDLE;
            return E_RESULT_SUCCESS;
        }

        default:
            CGS_FAIL_STREAM_AT("Live update state is invalid\n", CGS_ARTIST_CGSLIVEUPDATEPOOLMODULESTATE_FILE, 193);
            return E_RESULT_ERROR;
        }
    }

    // -------- GenerateResponse @ 0x828E4200 --------
    // Fill the caller's allocation response from this step's working set.
    void LiveUpdatePoolModuleState::GenerateResponse(Events::AllocateResourceListResponse* lpResponse)
    {
        lpResponse->SetPoolId(mpPool ? mpPool->GetId() : -1);
        lpResponse->SetUser(0);
        lpResponse->SetEventId(0);
        lpResponse->mListId      = mListId;
        lpResponse->miNumEntries = miNumEntries;
        lpResponse->mpEntries    = mpEntries;
        lpResponse->mpNeeds      = mpOutNeeds;
        lpResponse->mpResources  = mpOutResources;
        lpResponse->mpListEntry  = mpOutListEntry;
    }

    // -------- CheckListDependencies @ 0x828F8108 --------
    // For each bundle entry, resolve it (following dependency pools) and flag whether it needs creating
    // (mpOutNeeds[i] = not-found). Returns the number of entries processed.
    s32 LiveUpdatePoolModuleState::CheckListDependencies()
    {
        s32 liCount = 0;

        for (s32 i = 0; i < miNumEntries; ++i)
        {
            Pool*  lpContainingPool;
            s32    liResourceIndex;
            Entry* lpResource = mpPool->FindResourceWithDependencies(mpEntries[i].mResourceId, &lpContainingPool,
                                                                     false, 2, &liResourceIndex);
            if (!lpResource)
                mpOutNeeds[i] = true;
            else
                mpOutNeeds[i] = false;
            ++liCount;
        }

        return liCount;
    }

    // -------- FindPoolToUpdate @ 0x828F8198 --------
    // Poll every valid pool for how many of the list's resources it currently holds, and latch mpPool to
    // the pool with the most matches (null if none of the list's resources are resident anywhere).
    void LiveUpdatePoolModuleState::FindPoolToUpdate()
    {
        // ARTIST 0x828F81A8..0x828F81C4 clears the poll counts with a counted store loop (no memset), and reads each
        // pool's id / valid flag straight off the pool table (0x828F81F4 / 0x828F8200: the member offsets folded into
        // the table index) before passing the pool to FindResource.
        s32  laiPoolPoll[PoolModule::KI_MAX_POOLS];
        bool lbResourceFound = false;
        s32  liPoolIndex;
        s32  liEntryIndex;

        for (liPoolIndex = 0; liPoolIndex < PoolModule::KI_MAX_POOLS; ++liPoolIndex)
            laiPoolPoll[liPoolIndex] = 0;

        for (liEntryIndex = 0; liEntryIndex < miNumEntries; ++liEntryIndex)
        {
            for (liPoolIndex = 0; liPoolIndex < PoolModule::KI_MAX_POOLS; ++liPoolIndex)
            {
                if (mpPoolModule->GetPoolByIndex(liPoolIndex).GetId() >= 0 && mpPoolModule->GetPoolByIndex(liPoolIndex).IsValid())
                {
                    s32 liResourceIndex;
                    if (mpPoolModule->GetPoolByIndex(liPoolIndex).FindResource(mpEntries[liEntryIndex].mResourceId, false, 2, &liResourceIndex))
                    {
                        lbResourceFound = true;
                        ++laiPoolPoll[liPoolIndex];
                    }
                }
            }
        }

        s32 liHighestPoolIndex = 0;
        for (s32 liPoolIndex = 1; liPoolIndex < PoolModule::KI_MAX_POOLS; ++liPoolIndex)
        {
            if (laiPoolPoll[liPoolIndex] > laiPoolPoll[liHighestPoolIndex])
            {
                liHighestPoolIndex = liPoolIndex;
            }
        }

        if (lbResourceFound == true)
            mpPool = &mpPoolModule->GetPoolByIndex(liHighestPoolIndex);
        else
            mpPool = 0;
    }

    // -------- DeleteOriginalResources @ 0x828FFAF0 --------
    // For every entry that was already present (mpOutNeeds[i] == false), re-resolve it and delete its
    // resource memory in the pool that owns it (freeing the old allocation before the new one is built).
    // Always returns true.
    bool LiveUpdatePoolModuleState::DeleteOriginalResources()
    {
        for (s32 i = 0; i < miNumEntries; ++i)
        {
            if (mpOutNeeds[i])
            {
                continue;
            }

            Pool* lpContainingPool;
            s32   liResourceIndex;
            mpPool->FindResourceWithDependencies(mpEntries[i].mResourceId, &lpContainingPool,
                                                 false, 2, &liResourceIndex);
            lpContainingPool->DeleteMemoryForEntry(mpEntries[i].mResourceId);
        }

        return true;
    }

    // -------- AllocateNewResources @ 0x82902AD0 --------
    // Give every entry fresh memory: create brand-new entries (mpOutNeeds[i] == true) in mpPool, or
    // reallocate the memory of existing ones in their containing pool, writing the resulting resource
    // handle into the caller's output array. Then re-resolve mpPool and every pool that lists it as a
    // dependency so their cross-pool imports pick up the moved memory. Returns false on any pool
    // create/realloc failure.
    bool LiveUpdatePoolModuleState::AllocateNewResources()
    {
        bool lbSuccess = true;

        for (s32 i = 0; i < miNumEntries; ++i)
        {
            const BundleV2::ResourceEntry& lrEntry = mpEntries[i];

            // Fill the in-memory descriptor from the bundle entry. (The X360 reaches these same
            // per-pool uncompressed size/alignment values through the out-of-line
            // ResourceEntry::GetUncompresssedResourceDescriptor; expressed field-by-field here.)
            SmallResourceDescriptor lEntryDescriptor;
            for (u32 luMemType = 0; luMemType < BundleV2::E_MEMTYPE_NUMTYPES; ++luMemType)
            {
                lEntryDescriptor.m_baseResourceDescriptors[luMemType].m_size      = lrEntry.GetUncompressedSize(luMemType);
                lEntryDescriptor.m_baseResourceDescriptors[luMemType].m_alignment = lrEntry.GetUncompresssedAlignment(luMemType);
            }

            const u16 luImportCount = lrEntry.muImportCount;

            SmallResource lOutResource;
            bool          lbHaveResult = false;

            if (mpOutNeeds[i])
            {
                // Brand-new resource -> create it in mpPool (allocating its memory immediately).
                NewResource lNewResource;
                lNewResource.mID                 = lrEntry.mResourceId;
                lNewResource.mResourceDescriptor = lEntryDescriptor;
                lNewResource.miNumImports        = luImportCount;
                lNewResource.mpResourceType      = mpPoolModule->FindResourceType(lrEntry.muResourceTypeId);
                lNewResource.muImportTableOffset = lrEntry.muImportOffset;

                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "Creating new entry for Resource [";
                    *CgsDev::Log::gpDebugPrint << lrEntry.mResourceId;
                    *CgsDev::Log::gpDebugPrint << "] in Pool [";
                    *CgsDev::Log::gpDebugPrint << mpPool->GetName();
                    *CgsDev::Log::gpDebugPrint << "].\n";
                }

                Entry* lpNewEntry;
                s32    liNewIndex;
                if (mpPool->CreateEntry(&lNewResource, &lpNewEntry, &liNewIndex, true) == Pool::CREATERESULT_OK)
                {
                    lOutResource = lpNewEntry->GetResourceMemory();
                    lbHaveResult = true;
                }
                else
                {
                    lbSuccess = false;
                }
            }
            else
            {
                // Already present -> reallocate its memory in the pool that owns it.
                Pool*  lpContainingPool;
                s32    liResourceIndex;
                Entry* lpFound = mpPool->FindResourceWithDependencies(lrEntry.mResourceId, &lpContainingPool,
                                                                      false, 2, &liResourceIndex);
                CGS_ASSERT_STREAM_AT(lpFound != 0, "Failed to find entry to delete memory for\n", CGS_ARTIST_CGSLIVEUPDATEPOOLMODULESTATE_FILE, 423);                        // :423
                CGS_ASSERT_STREAM_AT(lpFound->mpResourceType->GetCachedId() == lrEntry.muResourceTypeId, "Type mismatch during live upate\n", CGS_ARTIST_CGSLIVEUPDATEPOOLMODULESTATE_FILE, 425);   // :425

                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "Reallocating memory for Resource [";
                    *CgsDev::Log::gpDebugPrint << lrEntry.mResourceId;
                    *CgsDev::Log::gpDebugPrint << "] in Pool [";
                    *CgsDev::Log::gpDebugPrint << lpContainingPool->GetName();
                    *CgsDev::Log::gpDebugPrint << "].\n";
                }

                if (lpContainingPool->ReAllocateMemoryForEntry(lrEntry.mResourceId, &lEntryDescriptor,
                                                               luImportCount, &lOutResource))
                {
                    mpOutNeeds[i] = true;
                    lbHaveResult  = true;
                }
                else
                {
                    lbSuccess = false;
                }
            }

            if (lbHaveResult)
            {
                mpOutResources[i] = lOutResource;
            }
        }

        mpPool->ResolveAllResources();

        // Re-resolve every pool that lists mpPool as a dependency, so their cross-pool imports refer to
        // the relocated/new memory.
        for (s32 liPoolIndex = 0; liPoolIndex < PoolModule::KI_MAX_POOLS; ++liPoolIndex)
        {
            Pool& lrPool = mpPoolModule->GetPoolByIndex(liPoolIndex);
            if (lrPool.GetId() == -1)
            {
                continue;
            }

            s32 liNumDependencies = lrPool.GetNumDependencies();
            if (liNumDependencies <= 0)
            {
                continue;
            }

            for (s32 liDependency = 0; liDependency < liNumDependencies; ++liDependency)
            {
                if (lrPool.GetDependency(liDependency) == mpPool)
                {
                    lrPool.GetDependency(liDependency)->ResolveAllResources();
                    break;
                }
            }
        }

        return lbSuccess;
    }

    // -------- CreateEntryListResource @ 0x82902FD8 --------
    // (Re)create the list's own entry-list resource: delete any stale one, create a fresh entry sized for
    // the member id table (alignUp(8 * miNumEntries + 263, poolAlign)), and write the member ids into its
    // resource memory. Returns the created entry (null on create failure).
    Entry* LiveUpdatePoolModuleState::CreateEntryListResource()
    {
        s32    liIndex;
        Entry* lpExisting = mpPool->FindResource(mListId, false, 2, &liIndex);
        if (lpExisting)
        {
            mpPool->DeleteEntry(static_cast<s16>(liIndex));
        }

        NewResource lNewResource;
        lNewResource.mID = mListId;

        const u32 luAlignment = mpPool->GetHeapAlignment(E_MEMTYPE_MAINMEMORY);
        const u32 luSize      = (8u * static_cast<u32>(miNumEntries) + luAlignment + 263u) & ~(luAlignment - 1u);
        lNewResource.mResourceDescriptor.m_baseResourceDescriptors[0].m_size      = luSize;
        lNewResource.mResourceDescriptor.m_baseResourceDescriptors[0].m_alignment = luAlignment;
        lNewResource.mResourceDescriptor.m_baseResourceDescriptors[1].m_size      = 0;
        lNewResource.mResourceDescriptor.m_baseResourceDescriptors[1].m_alignment = 1;
        lNewResource.mResourceDescriptor.m_baseResourceDescriptors[2].m_size      = 0;
        lNewResource.mResourceDescriptor.m_baseResourceDescriptors[2].m_alignment = 1;

        lNewResource.miNumImports        = 0;
        lNewResource.mpResourceType      = &mEntryListResourceType;
        lNewResource.muImportTableOffset = 0;

        Entry* lpOutEntry;
        s32    liOutIndex;
        if (mpPool->CreateEntry(&lNewResource, &lpOutEntry, &liOutIndex, true) != Pool::CREATERESULT_OK)
        {
            return 0;
        }

        EntryListResourceData* lpData =
            static_cast<EntryListResourceData*>(lpOutEntry->GetResourceMemory().GetMemoryResource());
        lpData->muNumEntries = static_cast<u32>(miNumEntries);
        lpData->muHeaderFlag = 0;
        for (s32 i = 0; i < miNumEntries; ++i)
        {
            lpData->maEntryIds[i] = mpEntries[i].mResourceId;
        }

        return lpOutEntry;
    }
}
