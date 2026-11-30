#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x828EA4C0 references 0x8201AE48.
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h" // original formatted pool assertions
#include "GameShared/GameClasses/System/Resource/CgsResourcePerformanceUtils.h"
#include "rw/rwcore_structs.h"                        // rw::IResourceAllocator / Resource (CreatePool test driver)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // [5b TEST] trace
#include "GameShared/GameClasses/Memory/CgsMemoryModuleIO.h"  // CreateResourceRequest/Response + MemoryIO buffers (async dispatch)
#include "GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h"  // PoolIO::OutputBuffer (request target)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"  // AcquireResourceRequest/Response
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"    // ResourceHandle (acquire-list output array)
#include "GameShared/GameClasses/System/Resource/CgsResourceIdList.h"    // ResourceIdList (acquire-list payload)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"       // ResourcePtr<ResourceIdList>
#include "GameShared/GameClasses/System/Resource/CgsResourceIdListResourceType.h"
#include <new>
// Original pool manager lifecycle and native storage. The resource-list
// dispatch is integrated separately from construction of its working state.
#define CGS_ARTIST_POOL_MODULE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsPoolModule.cpp"
#define CGS_ARTIST_POOL_MODULE_HEADER \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsPoolModule.h"
namespace CgsResource
{
    s32 PoolModule::_miAllocateListTraceId = -1;
    s32 PoolModule::_miFixupListTraceId = -1;
    s32 PoolModule::_miAllocateStateTraceId = -1;
    s32 PoolModule::_miIntellifragStateTraceId = -1;

    namespace
    {
        // ARTIST828FC0B8 uses the caller's five-lane allocator for each work array.
        void* AllocateWorkingMemory(rw::IResourceAllocator* lpAllocator,
                                    size_t luSize, u32 luAlignment)
        {
            rw::ResourceDescriptor lDescriptor;
            lDescriptor.m_baseResourceDescriptors[0].m_size = static_cast<u32>(luSize);
            lDescriptor.m_baseResourceDescriptors[0].m_alignment = luAlignment;
            return lpAllocator->DoAllocate(lDescriptor, 0).m_baseResources[0];
        }

        void FirePoolCreateAssert(const char* lpcMessage, int liLine)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lpcMessage, CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_MODULE_FILE, liLine));
            CgsDev::Assert::EndAssert();
        }

        void FireInvalidPoolIdAssert(s32 liPoolId)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStream << "Pool id " << liPoolId << " is invalid\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_MODULE_FILE, 916));
            CgsDev::Assert::EndAssert();
        }

        void FireDuplicatePoolIdAssert(s32 liPoolId)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStream << "Pool id " << liPoolId << "is already in use\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_MODULE_FILE, 922));
            CgsDev::Assert::EndAssert();
        }

        void FireMissingDependencyAssert(s32 liDependencyId)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStream << "Failed to find dependency pool with id " << liDependencyId << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_MODULE_FILE, 1281));
            CgsDev::Assert::EndAssert();
        }
    }

    // @ 0x828D80E8 - linear search of the 128 pools for the one with this id; -1 if absent.
    s32 PoolModule::GetPoolIndex(s32 liPoolId)
    {
        CGS_ASSERT_STREAM_AT(liPoolId >= 0, "Invalid pool id: " << liPoolId << "\n",
            CGS_ARTIST_POOL_MODULE_HEADER, 409);
        for (s32 li = 0; li < KI_MAX_POOLS; ++li)
        {
            if (maPools[li].GetId() == liPoolId)
                return li;
        }
        return -1;
    }

    // @ 0x828D8268 - linear search of the registered types for this id; null if absent.
    const Type* PoolModule::FindResourceType(u32 luTypeId)
    {
        const s32 liMonitor = Pool::_miPoolFindTypePerfMon;
        if (liMonitor > -1)
            CgsDev::PerfMonCpu::StartMonitor(liMonitor);

        for (s32 li = 0; li < mNumTypes; ++li)
        {
            if (maTypes[li].muTypeId == luTypeId)
            {
                const Type* lpType = maTypes[li].mpType;
                if (liMonitor > -1)
                    CgsDev::PerfMonCpu::StopMonitor(liMonitor);
                return lpType;
            }
        }

        if (liMonitor > -1)
            CgsDev::PerfMonCpu::StopMonitor(liMonitor);
        return 0;
    }

    // ARTIST 0x82904B20. The original API returns void; a created Pool* is not part of the
    // caller contract. Assertions continue into the same slot search and filtered diagnostic.
    void PoolModule::CreatePool(const Pool::InitOptions* lpOptions)
    {
        if (lpOptions->miId < 0)
            FireInvalidPoolIdAssert(lpOptions->miId);

        for (s32 li = 0; li < KI_MAX_POOLS; ++li)
        {
            if (maPools[li].GetId() == lpOptions->miId)
                FireDuplicatePoolIdAssert(lpOptions->miId);
        }

        bool lbFoundFreePool = false;
        for (s32 li = 0; li < KI_MAX_POOLS; ++li)
        {
            if (maPools[li].GetId() == -1)
            {
                maPools[li].InitPool(lpOptions);
                lbFoundFreePool = true;
                break;
            }
        }
        if (!lbFoundFreePool)
            FirePoolCreateAssert("Failed to find free pool - increase max pools or get rid of some other ones!\n", 937);

        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
        {
            const char* lpcName = lpOptions->mpcName ? lpOptions->mpcName : "<NULLSTRING>";
            *CgsDev::Log::gpDebugPrint << "Created pool " << lpcName << "\n";
        }
    }

    // @ 0x828E2C60 - resumable prepare stage machine: bring up the base module, then Prepare
    // all 128 pools (retrying next frame until all report ready), then clear the receiver
    // queue. Falls through the stages within a call; re-enters at the current stage if a
    // sub-step is not yet ready.
    bool PoolModule::Prepare()
    {
        switch (mePoolPrepareStage)
        {
        case E_POOLPREPARE_START:
            mePoolPrepareStage = E_POOLPREPARE_START;
            // fall through
        case E_POOLPREPARE_BASE:
            mePoolPrepareStage = E_POOLPREPARE_BASE;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                return false;
            // fall through
        case E_POOLPREPARE_POOLS:
        {
            mePoolPrepareStage = E_POOLPREPARE_POOLS;
            bool lbAllReady = true;
            for (s32 li = 0; li < KI_MAX_POOLS; ++li)
            {
                lbAllReady = maPools[li].Prepare() && lbAllReady;
            }
            if (!lbAllReady)
                return false;
            mReceiverQueue.Clear();
            // fall through
        }
        case E_POOLPREPARE_DONE:
            mePoolReleaseStage = E_POOLRELEASE_START;
            mePoolPrepareStage = E_POOLPREPARE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Invalid prepare stage\n", CGS_ARTIST_POOL_MODULE_FILE, 247);
            return false;
        }
    }

    // @ 0x828E2D78 - resumable release stage machine: Release all 128 pools, clear the
    // receiver queue, then tear down the base module.
    bool PoolModule::Release()
    {
        switch (mePoolReleaseStage)
        {
        case E_POOLRELEASE_START:
            mePoolReleaseStage = E_POOLRELEASE_START;
            // fall through
        case E_POOLRELEASE_POOLS:
        {
            mePoolReleaseStage = E_POOLRELEASE_POOLS;
            bool lbAllReleased = true;
            for (s32 li = 0; li < KI_MAX_POOLS; ++li)
            {
                lbAllReleased = maPools[li].Release() && lbAllReleased;
            }
            if (!lbAllReleased)
                return false;
            mReceiverQueue.Clear();
            // fall through
        }
        case E_POOLRELEASE_BASE:
            mePoolReleaseStage = E_POOLRELEASE_BASE;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            // fall through
        case E_POOLRELEASE_DONE:
            mePoolPrepareStage = E_POOLPREPARE_START;
            mePoolReleaseStage = E_POOLRELEASE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Invalid release stage\n", CGS_ARTIST_POOL_MODULE_FILE, 315);
            return false;
        }
    }

    // @ 0x828E2E90 - clear the receiver queue and tear down the base module.
    void PoolModule::Destruct()
    {
        mReceiverQueue.Clear();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    // ARTIST 828FC0B8: construct the pool bank, type registry, scratch staging,
    // allocation/relocation storage and the five request-processing states.
    void PoolModule::Construct(const InitOptions* lpInitOptions, rw::IResourceAllocator* lpAllocator,
                               rw::IResourceAllocator*)
    {
        CgsModule::ModuleSingleBuffered::Construct();          // X360: ModuleSingleBuffered::Construct(a1)
        mePoolPrepareStage = E_POOLPREPARE_START;              // X360 *(a1+6700)=0
        mePoolReleaseStage = E_POOLRELEASE_DONE;               // X360 *(a1+6704)=3
        for (s32 li = 0; li < KI_MAX_POOLS; ++li)              // X360: Pool::Construct loop (stride 464)
            maPools[li].Construct();

        rw::IResourceAllocator* lpResourceAllocator = static_cast<rw::IResourceAllocator*>(lpAllocator);
        CGS_ASSERT(lpResourceAllocator != 0, "lpAllocator");

        // Register the original built-in ID-list handler before game-specific
        // types. Its cache is initialized through the same virtuals as the game types.
        mNumTypes = 0;
        rw::ResourceDescriptor lIdListDescriptor;
        lIdListDescriptor.m_baseResourceDescriptors[0].m_size = sizeof(IdListResourceType);
        lIdListDescriptor.m_baseResourceDescriptors[0].m_alignment = __alignof(IdListResourceType);
        void* lpIdListMemory = lpResourceAllocator->DoAllocate(lIdListDescriptor, 0).m_baseResources[0];
        CGS_ASSERT(lpIdListMemory != 0, "Out of memory\n");
        IdListResourceType* lpIdListType = ::new (lpIdListMemory) IdListResourceType;
        lpIdListType->InitCachedValues();
        maTypes[mNumTypes].mpType = lpIdListType;
        maTypes[mNumTypes].muTypeId = lpIdListType->GetCachedId();
        maTypes[mNumTypes].mpcName = "IDList";
        ++mNumTypes;
        const InitOptions* lpOptions = static_cast<const InitOptions*>(lpInitOptions);
        if (lpOptions != 0 && lpOptions->mpGameSpecificTypes != 0)
        {
            for (s32 li = 0; li < lpOptions->miNumGameSpecificTypes && mNumTypes < KI_MAX_TYPES; ++li)
            {
                const Type* lpType = lpOptions->mpGameSpecificTypes[li].mpType;
                if (lpType == 0)
                    continue;
                maTypes[mNumTypes].mpType   = lpType;
                // X360 keys on the cached id (*(type+8) == GetCachedId()); TypeRegistry::Register
                // runs InitCachedValues on every handler, so the cached id is live here.
                maTypes[mNumTypes].muTypeId = lpType->GetCachedId();
                maTypes[mNumTypes].mpcName  = lpOptions->mpGameSpecificTypes[li].mpcName;
                ++mNumTypes;
            }
        }

        // The original staging pool borrows the caller's resource buffers and
        // owns tables carved from its separately allocated overhead block below.
        mScratchPool.Construct();

        // Bind the receiver queue's backing buffer (create/delete-pool events land here via
        // ProcessMemoryResponse, drained by ProcessReceiverQueue).
        mPendingCreateRequests.Construct();
        mReceiverQueue.Construct();

        // Clear the copy engine's busy latches before binding its operation
        // storage and bounce buffer below.
        mRelocator.Construct();

        // (The real pool set is created by GameDataModule::CreatePools, which drives CreatePool over the
        // extracted memory-map table -- not here. The earlier single [5b TEST] pool was retired once that
        // data-driven loader landed.)
        // ARTIST 828FC0B8 allocates 4096 request/result records for each memory
        // type. Native records contain 64-bit pointers, so retain the count and
        // use their host sizeof/alignment when carving the parent allocator.
        CGS_ASSERT(lpOptions != 0, "lpInitOptions");
        ScratchPool::InitOptions lScratchOptions = ScratchPool::InitOptions();
        lScratchOptions.muMaxEntries = static_cast<u32>(lpOptions->miMaxResourceToDefrag);
        lScratchOptions.miBankId = 999;
        lScratchOptions.mDescriptor = lpOptions->mDefragBufferDescriptor;
        lScratchOptions.mResource = lpOptions->mDefragBufferResource;
        lScratchOptions.muOverheadMemorySize = ScratchPool::GetOverheadMemoryRequired(&lScratchOptions);
        rw::ResourceDescriptor lScratchDescriptor;
        lScratchDescriptor.m_baseResourceDescriptors[0].m_size = lScratchOptions.muOverheadMemorySize;
        lScratchDescriptor.m_baseResourceDescriptors[0].m_alignment = 16;
        lScratchOptions.mpOverhead = lpResourceAllocator->DoAllocate(lScratchDescriptor, 0).m_baseResources[0];
        CGS_ASSERT(lScratchOptions.mpOverhead != 0, "Out of memory\n");
        mScratchPool.Prepare();
        mScratchPool.InitPool(&lScratchOptions);
        for (s32 t = 0; t < 3; ++t)
        {
            rw::ResourceDescriptor lDescriptor = rw::ResourceDescriptor();
            lDescriptor.m_baseResourceDescriptors[0].m_size = sizeof(AllocRequest) * KI_MAX_ALLOCATION_REQUESTS;
            lDescriptor.m_baseResourceDescriptors[0].m_alignment = __alignof(AllocRequest);
            mAllocListSet.mapAllocRequests[t] = static_cast<AllocRequest*>(
                lpResourceAllocator->DoAllocate(lDescriptor, 0).m_baseResources[0]);
            lDescriptor.m_baseResourceDescriptors[0].m_size = sizeof(AllocResult) * KI_MAX_ALLOCATION_REQUESTS;
            lDescriptor.m_baseResourceDescriptors[0].m_alignment = __alignof(AllocResult);
            mAllocListSet.mapAllocResults[t] = static_cast<AllocResult*>(
                lpResourceAllocator->DoAllocate(lDescriptor, 0).m_baseResources[0]);
            CGS_ASSERT(mAllocListSet.mapAllocRequests[t] != 0, "Out of memory\n");
            CGS_ASSERT(mAllocListSet.mapAllocResults[t] != 0, "Out of memory\n");
        }
        mAllocListSet.ClearCountsAndResults();

        mpAddressedAllocRequests = static_cast<AllocRequestAddressed*>(AllocateWorkingMemory(lpResourceAllocator,
            sizeof(AllocRequestAddressed) * KI_MAX_ALLOCATION_REQUESTS, __alignof(AllocRequestAddressed)));
        mpRelocateRequests = static_cast<RelocateRequest*>(AllocateWorkingMemory(lpResourceAllocator,
            sizeof(RelocateRequest) * KU_MAX_POOL_ENTRIES, 128));
        const size_t luLinearHeapAlignment = 128;
        const size_t luLinearHeapBytes = sizeof(LinearHeapNode) * (KU_MAX_LINEAR_HEAP_LENGTH + 8u);
        // GenerateLinearHeap zeroes a complete cache line 128 bytes ahead of each batch.
        const size_t luLinearHeapStorage = (luLinearHeapBytes + luLinearHeapAlignment - 1u) & ~(luLinearHeapAlignment - 1u);
        mpLinearHeapNodes = static_cast<LinearHeapNode*>(AllocateWorkingMemory(lpResourceAllocator,
            luLinearHeapStorage, static_cast<u32>(luLinearHeapAlignment)));
        const size_t luSharedStride = sizeof(DistributionEntry) > sizeof(RelocationEntry)
            ? sizeof(DistributionEntry) : sizeof(RelocationEntry);
        mpDistributionEntries = static_cast<DistributionEntry*>(AllocateWorkingMemory(lpResourceAllocator,
            luSharedStride * KU_MAX_POOL_ENTRIES, 128));
        mpRelocationEntries = reinterpret_cast<RelocationEntry*>(mpDistributionEntries);
        mpRelocateSources = static_cast<RelocateSource*>(AllocateWorkingMemory(lpResourceAllocator,
            sizeof(RelocateSource) * KU_MAX_POOL_ENTRIES, 128));
        mRelocationParams.mpOps = mpRelocationEntries;
        mRelocationParams.miNumOps = 0;
        mRelocationParams.mpBounceBuffer = lScratchOptions.mResource.m_baseResources[0];
        mRelocationParams.miBounceBufferSize = lScratchOptions.mDescriptor.m_baseResourceDescriptors[0].m_size;
        mProcessState = E_UPDATESTATE_IDLE;
        mAllocateState.Construct(this);
        mDeAllocateState.Construct(this);
        mIntelliFragState.Construct(this);
        mLiveUpdateState.Construct(this);
        mEmergencyFragState.Construct(this);
        mPendingAllocationRequests.Construct();
        mbIsNewModule = true; // ARTIST828FC0B8 stores this after all subobjects.
    }
    // The existing host update transport now drives the original typed request and
    // receiver processors, then the same state machines and owned maPools sweep.
    PoolModule::EUpdateResult PoolModule::Update(CgsModule::IOBufferStack*, CgsModule::IOBufferStack*,
        const PoolIO::InputBuffer* lpIn, PoolIO::OutputBuffer* lpOut)
    {
        lpOut->LockForWrite();
        lpIn->LockForRead();
        ProcessInputBuffer(lpIn, lpOut);
        lpIn->UnlockForRead();
        ProcessReceiverQueue(lpOut);
        if (Pool::_miPoolModuleStatePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(Pool::_miPoolModuleStatePerfMon);

        if (mProcessState == E_UPDATESTATE_IDLE)
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleIdle);
            Events::AllocateResourceListRequest lRequest;
            if (mPendingAllocationRequests.Pop(&lRequest))
                DoAllocateResourceListRequest(&lRequest, lpOut);
        }

        switch (mProcessState)
        {
        case E_UPDATESTATE_ALLOCATING_LIST:
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleAllocating);
            UpdateAllocating(lpOut);
            break;
        }
        case E_UPDATESTATE_DEALLOCATING_LIST:
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleDeallocating);
            UpdateDeAllocating(lpOut);
            break;
        }
        case E_UPDATESTATE_LIVEUPDATE:
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleLiveupdate);
            UpdateLiveUpdate(lpOut);
            break;
        }
        }
        if (mProcessState == E_UPDATESTATE_INTELLIFRAG)
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleIntellifrag);
            UpdateIntelliFrag(lpOut);
        }
        if (mProcessState == E_UPDATESTATE_EMERGENCYFRAG)
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleEmergencyFrag);
            UpdateEmergencyFrag(lpOut);
        }
        if (Pool::_miPoolModuleStatePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(Pool::_miPoolModuleStatePerfMon);
        lpOut->UnlockForWrite();

        if (Pool::_miPoolUpdatePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(Pool::_miPoolUpdatePerfMon);
        for (s32 li = 0; li < KI_MAX_POOLS; ++li)
        {
            if (maPools[li].GetId() != -1)
                maPools[li].Update();
        }
        if (Pool::_miPoolUpdatePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(Pool::_miPoolUpdatePerfMon);
        return mProcessState == E_UPDATESTATE_EMERGENCYFRAG ? E_RESULT_REQUIRE_STALL : E_RESULT_OK;
    }

    // Look up a created pool by id (null if absent).
    Pool* PoolModule::GetPool(s32 liPoolId)
    {
        const s32 li = GetPoolIndex(liPoolId);
        return (li >= 0) ? &maPools[li] : 0;
    }

    // @ 0x828FCD48 - acquire a single resource by id from its pool and reply with its handle. Find the pool
    // (GetPoolIndex), look up the resource (Pool::FindResource with status mask 2 = loaded), build the
    // resolved ResourceHandle pair (mpResourceMemory -> the entry's main-memory slot; mpSourceEntry -> the
    // entry) -- or both null if absent -- echo the request's reply target/ids, and post the response on the
    // pool output queue (tag 6). The X360 routes that response back to the requester via the shuttle.
    void PoolModule::DoAcquireResourceRequest(const Events::AcquireResourceRequest* lpRequest, PoolIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT(lpOutput != 0, "lpOutputBuffer");

        Events::AcquireResourceResponse lResponse;
        static_cast<Events::PoolEvent&>(lResponse) = static_cast<const Events::PoolEvent&>(*lpRequest);   // echo user/id/pool
        lResponse.mResourceId      = lpRequest->mResourceId;
        lResponse.mpResourceMemory = 0;
        lResponse.mpSourceEntry    = 0;

        Pool* lpPool = GetPool(lpRequest->miPoolId);
        if (lpPool != 0)
        {
            // ARTIST828FCD88..C0 passes literal false and null; neither is request data.
            Entry* lpEntry = lpPool->FindResource(lpRequest->mResourceId, false, 2, 0);
            if (lpEntry != 0)
            {
                lResponse.mpResourceMemory = &lpEntry->GetResourceMemory().m_baseResources[E_MEMTYPE_MAINMEMORY];
                lResponse.mpSourceEntry    = lpEntry;
            }
        }

        lpOutput->GetPoolOutputQueue()->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse), 6,
                                                 static_cast<s32>(sizeof(lResponse)));
    }

    // @ 0x828FCE40 - acquire EVERY resource named by a resource-ID-LIST resource into the caller's handle
    // array, then echo the request back with the count it filled. This is the protocol the world's
    // per-zone collision uses: WorldEntityModule::PrepareZoneCollision @0x82302C38 posts one
    // AcquireResourceListRequest per zone naming "TRK_CLIL<n>", and the reply's handles are what
    // AddCollisionZoneToSceneManager turns into InEventAddPolySoupList events.
    //
    // Faithful to the X360 spine, read from the ASM (the pseudocode fuses the 64-bit id across the
    // register pair and mis-attributes it as a status-mask argument -- both FindResource calls in fact
    // take r5=0 / r6=2 / r7=0, r6 being loaded ONCE at 0x828FCE98 and reused by the loop):
    //     listEntry = maPools[GetPoolIndex(req->miPoolId)].FindResource(req->mListResourceId, 0, 2, 0)
    //     ResourcePtr<ResourceIdList> ptr(listEntry's handle)
    //     count = ptr->GetNumIds();  assert(count <= req->miMaxHandles)
    //     for i: e = pool.FindResource(ptr->GetId(i), 0, 2, 0); req->mpHandles[i] = e's handle
    //     reply {req echoed, miNumHandles = count} on the pool output queue, tag 7, 32 bytes
    // The X360 re-runs GetPoolIndex inside the loop (0x828FD0A0); kept, since the pool table is
    // mutable across the call in principle and the cost is a 128-entry scan the console also pays.
    void PoolModule::DoAcquireResourceListRequest(const Events::AcquireResourceListRequest* lpRequest,
                                                  PoolIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT(lpOutput != 0, "lpOutputBuffer");   // X360 CgsPoolModule.cpp:1371
        if (lpOutput == 0)
            return;

        // -- resolve the LIST resource itself -------------------------------------------------
        const s32 liListPoolIndex = GetPoolIndex(lpRequest->miPoolId);
        Entry* lpListEntry = (liListPoolIndex >= 0)
            ? maPools[liListPoolIndex].FindResource(lpRequest->mListResourceId, false, 2, 0)
            : 0;
        // X360 line 1377, message "Failed to find list resouce " << id [sic -- the console's own
        // spelling; the streamed id is dropped from the stringized condition per house convention].
        CGS_ASSERT(lpListEntry != 0, "Failed to find list resouce ");
        if (lpListEntry == 0)
            return;

        ResourceHandle lListHandle;
        lListHandle.mpResourceMemory = &lpListEntry->GetResourceMemory().m_baseResources[E_MEMTYPE_MAINMEMORY];
        lListHandle.mpSourceEntry    = lpListEntry;
        ResourcePtr<ResourceIdList> lList(lListHandle);

        ResourceHandle* const lpaHandles = lpRequest->mpHandles;
        const u32 luNumIds = lList->GetNumIds();
        CGS_ASSERT(static_cast<s32>(luNumIds) <= lpRequest->miMaxHandles,
                   "Too many handles in list\n");      // X360 line 1388

        // -- resolve every listed resource into the caller's array ----------------------------
        for (u32 lu = 0; lu < luNumIds; ++lu)
        {
            const ID lId = lList->GetId(lu);           // bounds assert CgsResourceIdList.h:145

            const s32 liPoolIndex = GetPoolIndex(lpRequest->miPoolId);
            Entry* lpEntry = (liPoolIndex >= 0)
                ? maPools[liPoolIndex].FindResource(lId, false, 2, 0)
                : 0;
            // X360 line 1395, "Failed to find resouce <16 hex digits> from list\n" [sic].
            CGS_ASSERT(lpEntry != 0, "Failed to find resouce  from list\n");

            if (lpaHandles != 0 && lpEntry != 0)
            {
                lpaHandles[lu].mpResourceMemory = &lpEntry->GetResourceMemory().m_baseResources[E_MEMTYPE_MAINMEMORY];
                lpaHandles[lu].mpSourceEntry    = lpEntry;
            }
        }

        // -- echo the request back, with the count it filled ----------------------------------
        Events::AcquireResourceListResponse lResponse;
        static_cast<Events::PoolEvent&>(lResponse) = static_cast<const Events::PoolEvent&>(*lpRequest);
        lResponse.mListResourceId = lpRequest->mListResourceId;
        lResponse.mpHandles       = lpaHandles;
        lResponse.miNumHandles    = static_cast<s32>(luNumIds);

        lpOutput->GetPoolOutputQueue()->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse), 7,
                                                 static_cast<s32>(sizeof(lResponse)));
    }

    // ARTIST 0x82906FD0. Dispatch each response with the output buffer that the completion
    // handlers use, then clear the queue after draining it. Invalid ids assert and continue.
    void PoolModule::ProcessReceiverQueue(PoolIO::OutputBuffer* lpOutputBuffer)
    {
        if (mReceiverQueue.GetCount() > 0)
        {
            const CgsModule::Event* lpEvent = 0;
            s32 liSize = 0;
            s32 liId = mReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
            while (lpEvent != 0)
            {
                if (liId == 10)
                    DoCreatePoolRequest(
                        reinterpret_cast<const CgsMemory::MemoryIO::CreateResourceResponse*>(lpEvent),
                        lpOutputBuffer);
                else if (liId == 13)
                    DoDeletePoolRequest(
                        reinterpret_cast<const CgsMemory::MemoryIO::DestroyBankResponse*>(lpEvent),
                        lpOutputBuffer);
                else
                    FirePoolCreateAssert("Invalid Event Id.\n", 886);

                const CgsModule::Event* lpNext = 0;
                liId = mReceiverQueue.GetNextEvent(lpEvent, &lpNext, &liSize);
                lpEvent = lpNext;
            }
        }
        mReceiverQueue.Clear();
    }

    // ARTIST 0x82904E00. One canonical raw-request dispatcher, including the
    // original invalidate/validate pool tags11/12 and event-zero CreatePoolRequest.
    void PoolModule::ProcessInputBuffer(const PoolIO::InputBuffer* lpInputBuffer,
                                       PoolIO::OutputBuffer* lpOutputBuffer)
    {
        CGS_ASSERT_AT(lpInputBuffer, "lpBuffer", CGS_ARTIST_POOL_MODULE_FILE, 1069);
        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 liId = lpInputBuffer->GetPoolInputQueue()->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent)
        {
            switch (liId)
            {
            case 0:
                SendCreatePoolMemoryRequest(reinterpret_cast<const Events::CreatePoolRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 2:
                SendDeletePoolMemoryRequest(reinterpret_cast<const Events::DeletePoolRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 4:
                DoAcquireResourceRequest(reinterpret_cast<const Events::AcquireResourceRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 5:
                DoAcquireResourceListRequest(reinterpret_cast<const Events::AcquireResourceListRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 8:
                DoUnacquireResourceRequest(reinterpret_cast<const Events::UnacquireResourceRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 16:
                mPendingAllocationRequests.Push(reinterpret_cast<const Events::AllocateResourceListRequest*>(lpEvent));
                break;
            case 18:
                DoFixUpAndResolveResourceListRequest(reinterpret_cast<const Events::FixUpAndResolveResourceListRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 20:
                DoUnloadResourceListRequest(reinterpret_cast<const Events::UnloadResourceListRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 11:
                DoInvalidatePoolRequest(reinterpret_cast<const Events::InvalidatePoolRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 12:
                DoValidatePoolRequest(reinterpret_cast<const Events::ValidatePoolRequest*>(lpEvent), lpOutputBuffer);
                break;
            case 10:
                // This slot advances to the next event in ARTIST.
                break;
            default:
                CGS_FAIL_AT("Invalid Event Id.\n", CGS_ARTIST_POOL_MODULE_FILE, 1155);
                break;
            }
            liId = lpInputBuffer->GetPoolInputQueue()->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }

    // ARTIST 0x828F3A50. The raw request is queued before the output assertion; Push's full result
    // is intentionally ignored. The conversion/name-bank ownership limits remain explicit at callers.
    void PoolModule::SendCreatePoolMemoryRequest(const Events::CreatePoolRequest* lpRequest,
                                                 PoolIO::OutputBuffer* lpPoolOutput)
    {
        mPendingCreateRequests.Push(lpRequest);
        if (lpPoolOutput == 0)
            FirePoolCreateAssert("lpOutputBuffer", 1183);

        rw::ResourceDescriptor lDescriptor;
        GetRequiredResourceDescriptor(lpRequest, &lDescriptor);
        // Value initialization preserves the original strncpy32 zero-padded bank-name tail.
        CgsMemory::MemoryIO::CreateResourceRequest lRequest = CgsMemory::MemoryIO::CreateResourceRequest();
        lRequest.Construct(&mReceiverQueue, lpRequest->miPoolId);
        lRequest.SetBankName(lpRequest->mpcName);
        lRequest.SetBankId(lpRequest->miBankId);
        lRequest.SetParentBankId(lpRequest->miParentBankId);
        lRequest.SetDescriptor(&lDescriptor);
        lpPoolOutput->GetPoolResourceRequestQueue()->AddEvent(
            &lRequest, 10, static_cast<s32>(sizeof(lRequest)));
    }

    // ARTIST 0x82905000. The original conversion has no bank-id store. The current
    // host InitPool consumes an explicit bank owner, supplied below from the same
    // raw request whose memory allocation is completing; this is a PC adaptation.
    void PoolModule::DoCreatePoolRequest(const CgsMemory::MemoryIO::CreateResourceResponse* lpResponse,
                                         PoolIO::OutputBuffer* lpPoolOutput)
    {
        SmallResource lResource = SmallResource();
        lResource.CreateFromRWResource(lpResponse->GetResource());

        SmallResourceDescriptor lDescriptor = SmallResourceDescriptor();
        for (s32 li = 0; li < 3; ++li)
        {
            lDescriptor.m_baseResourceDescriptors[li].m_size = 0;
            lDescriptor.m_baseResourceDescriptors[li].m_alignment = 1;
        }
        lDescriptor.CreateFromRWDescriptor(lpResponse->GetDescriptor());

        Events::CreatePoolRequest lPendingRequest;
        if (!mPendingCreateRequests.Pop(&lPendingRequest))
            FirePoolCreateAssert("Failed to pop from pending create request queue\n", 1270);

        Pool::InitOptions lOptions;
        ConvertPoolRequestOptions(&lPendingRequest, &lOptions);
        for (s32 li = 0; li < lOptions.miNumDependencies; ++li)
        {
            const s32 liDependencyId = lPendingRequest.maiDependencyIds[li];
            const s32 liPoolIndex = GetPoolIndex(liDependencyId);
            if (liDependencyId == lPendingRequest.miPoolId)
                FirePoolCreateAssert("Pool can not be dependent on itself!\n", 1280);
            if (liPoolIndex < 0)
                FireMissingDependencyAssert(liDependencyId);
            lOptions.mapDependencies[li] = &maPools[liPoolIndex];
        }
        lOptions.mResource = lResource;
        lOptions.mDescriptor = lDescriptor;

        CreatePool(&lOptions);
        if (lpPoolOutput == 0)
            FirePoolCreateAssert("lpOutputBuffer", 1297);

        Events::CreatePoolResponse lResponse;
        static_cast<Events::PoolEvent&>(lResponse) =
            static_cast<const Events::PoolEvent&>(lPendingRequest);
        lpPoolOutput->GetPoolOutputQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 1,
            static_cast<s32>(sizeof(lResponse)));
    }

}

#undef CGS_ARTIST_POOL_MODULE_HEADER
#undef CGS_ARTIST_POOL_MODULE_FILE
