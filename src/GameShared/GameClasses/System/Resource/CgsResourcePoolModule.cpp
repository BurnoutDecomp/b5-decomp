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
    const Type* PoolModule::FindResourceType(u32 lId)
    {
        PoolPerfMonHelper lPerfVar(Pool::_miPoolFindTypePerfMon);   // DWARF CgsPoolModule.cpp:1661
        s32 liIndex;                                                // :1663
        for (liIndex = 0; liIndex < miNumTypes; ++liIndex)
        {
            if (maTypes[liIndex].mID == lId)
                return maTypes[liIndex].mpType;
        }
        return 0;
    }

    // ARTIST 0x82904B20. The original API returns void; a created Pool* is not part of the
    // caller contract. Assertions continue into the same slot search and filtered diagnostic.
    void PoolModule::CreatePool(const Pool::InitOptions* lpOptions)
    {
        CGS_ASSERT_STREAM_AT(lpOptions->miId >= 0, "Pool id " << lpOptions->miId << " is invalid\n",
                             CGS_ARTIST_POOL_MODULE_FILE, 916);
        for (s32 li = 0; li < KI_MAX_POOLS; ++li)
        {
            CGS_ASSERT_STREAM_AT(maPools[li].GetId() != lpOptions->miId,
                                 "Pool id " << lpOptions->miId << "is already in use\n",
                                 CGS_ARTIST_POOL_MODULE_FILE, 922);
        }

        s32 liPoolIndex;
        for (liPoolIndex = 0; liPoolIndex < KI_MAX_POOLS; ++liPoolIndex)
        {
            if (maPools[liPoolIndex].GetId() == -1)
            {
                maPools[liPoolIndex].InitPool(lpOptions);
                break;
            }
        }
        CGS_ASSERT_STREAM_AT(liPoolIndex < KI_MAX_POOLS,
                             "Failed to find free pool - increase max pools or get rid of some other ones!\n",
                             CGS_ARTIST_POOL_MODULE_FILE, 937);

        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "Created pool " << lpOptions->mpcName << "\n";
    }

    // @ 0x828E2C60 - resumable prepare stage machine: bring up the base module, then Prepare
    // all 128 pools (retrying next frame until all report ready), then clear the receiver
    // queue. Falls through the stages within a call; re-enters at the current stage if a
    // sub-step is not yet ready.
    bool PoolModule::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mePrepareStage = E_PREPARESTAGE_START;
            // fall through
        case E_PREPARESTAGE_MANAGER:
            mePrepareStage = E_PREPARESTAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                return false;
            // fall through
        case E_PREPARESTAGE_POOLS:
        {
            mePrepareStage = E_PREPARESTAGE_POOLS;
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
        case E_PREPARESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_START;
            mePrepareStage = E_PREPARESTAGE_DONE;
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
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
            meReleaseStage = E_RELEASESTAGE_START;
            // fall through
        case E_RELEASESTAGE_POOLS:
        {
            meReleaseStage = E_RELEASESTAGE_POOLS;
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
        case E_RELEASESTAGE_MANAGER:
            meReleaseStage = E_RELEASESTAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            // fall through
        case E_RELEASESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_START;
            meReleaseStage = E_RELEASESTAGE_DONE;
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

    // ARTIST 0x828FC0B8 (3,216 B). DWARF CgsPoolModule.cpp:53..:184 declares luType :55, liIndex :56, lpIDListType :94,
    // liGameSpecificType :102, lScratchInit :112 and lpDistributionMem :141; the eight StrStreams are the streamed
    // "Out of memory" asserts' own (:119, :130, :131, :164..:168: ARTIST loads each at 0x828FC474, 0x828FC654, 0x828FC6B4
    // and 0x828FC990..0x828FCB10 with the message at 0x820FBA54). The statement order is the PS3 line table's.
    void PoolModule::Construct(const InitOptions* lpInitOptions, rw::IResourceAllocator* lpAllocator,
                               rw::IResourceAllocator* lpDebugAllocator)
    {
        u32 luType;                                                                 // :55
        s32 liIndex;                                                                // :56

        CgsModule::ModuleSingleBuffered::Construct();                               // :59
        mePrepareStage = E_PREPARESTAGE_START;                                   // :62
        meReleaseStage = E_RELEASESTAGE_DONE;                                    // :63
        for (liIndex = 0; liIndex < KI_MAX_POOLS; ++liIndex)                        // :78
            maPools[liIndex].Construct();                                           // :80
        mReceiverQueue.Construct();                                                 // :88

        // Register the built-in ID-list handler before the game-specific types.
        miNumTypes = 0;                                                              // :91
        Type* lpIDListType;                                                         // :94
        lpIDListType = new (lpAllocator) IdListResourceType;                        // :94
        lpIDListType->InitCachedValues();                                           // :95
        maTypes[miNumTypes].mpcName = "IDList";                                      // :96
        maTypes[miNumTypes].mpType = lpIDListType;                                   // :97
        maTypes[miNumTypes].mID = lpIDListType->GetCachedId();                  // :98
        ++miNumTypes;                                                                // :99

        s32 liGameSpecificType;                                                     // :102
        for (liGameSpecificType = 0; liGameSpecificType < lpInitOptions->miNumGameSpecificTypes; ++liGameSpecificType)   // :103
        {
            maTypes[miNumTypes].mpcName = lpInitOptions->mpGameSpecificTypes[liGameSpecificType].mpcName;   // :105
            maTypes[miNumTypes].mpType = lpInitOptions->mpGameSpecificTypes[liGameSpecificType].mpType;     // :106
            maTypes[miNumTypes].mID = maTypes[miNumTypes].mpType->GetCachedId();                        // :107
            ++miNumTypes;                                                                                   // :108
        }

        // The staging pool borrows the caller's defrag buffer and owns tables carved from a separately
        // allocated overhead block.
        ScratchPool::InitOptions lScratchInit;                                      // :112
        lScratchInit.miBankId = 999;                                                // :113
        lScratchInit.muMaxEntries = lpInitOptions->miMaxResourceToDefrag;           // :114
        lScratchInit.mDescriptor = lpInitOptions->mDefragBufferDescriptor;          // :115
        lScratchInit.mResource = lpInitOptions->mDefragBufferResource;              // :116
        lScratchInit.muOverheadMemorySize = ScratchPool::GetOverheadMemoryRequired(&lScratchInit);   // :117
        lScratchInit.mpOverhead = lpAllocator->AllocateMemoryResource(lScratchInit.muOverheadMemorySize, 16, 0);   // :118
        CGS_ASSERT_STREAM_AT(lScratchInit.mpOverhead != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 119);
        mScratchPool.Construct();                                                   // :120
        mScratchPool.Prepare();                                                     // :121
        mScratchPool.InitPool(&lScratchInit);                                       // :122

        // One request array and one result array for each of the three memory types.
        for (luType = 0; luType < 3; ++luType)                                      // :125
        {
            mAllocList.manAllocRequestCounts[luType] = 0;                        // :127
            mAllocList.mapAllocRequests[luType] = static_cast<AllocRequest*>(lpAllocator->AllocateMemoryResource(
                sizeof(AllocRequest) * KI_MAX_ALLOCATION_REQUESTS, 4, 0));          // :128
            mAllocList.mapAllocResults[luType] = static_cast<AllocResult*>(lpAllocator->AllocateMemoryResource(
                sizeof(AllocResult) * KI_MAX_ALLOCATION_REQUESTS, 4, 0));           // :129
            CGS_ASSERT_STREAM_AT(mAllocList.mapAllocRequests[luType] != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 130);
            CGS_ASSERT_STREAM_AT(mAllocList.mapAllocResults[luType] != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 131);
        }

        mpAddressedAllocRequests = static_cast<AllocRequestAddressed*>(lpAllocator->AllocateMemoryResource(
            sizeof(AllocRequestAddressed) * KI_MAX_ALLOCATION_REQUESTS, 4, 0));     // :138
        mpRelocateRequests = static_cast<RelocateRequest*>(lpAllocator->AllocateMemoryResource(
            sizeof(RelocateRequest) * KU_MAX_POOL_ENTRIES, 128, 0));                // :139
        mpLinearHeapNodes = static_cast<LinearHeapNode*>(lpAllocator->AllocateMemoryResource(
            sizeof(LinearHeapNode) * (KU_MAX_LINEAR_HEAP_LENGTH + 8), 128, 0));     // :140
        void* lpDistributionMem;                                                    // :141
        lpDistributionMem = lpAllocator->AllocateMemoryResource(
            sizeof(DistributionEntry) * KU_MAX_POOL_ENTRIES, 128, 0);               // :141
        mpDistributionEntries = static_cast<DistributionEntry*>(lpDistributionMem); // :142
        mpRelocationEntries = static_cast<RelocationEntry*>(lpDistributionMem);     // :143
        mpRelocateSources = static_cast<RelocateSource*>(lpAllocator->AllocateMemoryResource(
            sizeof(RelocateSource) * KU_MAX_POOL_ENTRIES, 128, 0));                 // :144

        mRelocator.Construct();                                                     // :147
        mRelocationParams.mpOps = mpRelocationEntries;                              // :150
        mRelocationParams.miNumOps = 0;                                             // :151
        mRelocationParams.mpBounceBuffer = lScratchInit.mResource.m_baseResources[0];   // :155
        mRelocationParams.miBounceBufferSize = lScratchInit.mDescriptor.m_baseResourceDescriptors[0].m_size;   // :156

        CGS_ASSERT_STREAM_AT(mpAddressedAllocRequests != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 164);
        CGS_ASSERT_STREAM_AT(mpRelocateRequests != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 165);
        CGS_ASSERT_STREAM_AT(mpLinearHeapNodes != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 166);
        CGS_ASSERT_STREAM_AT(mpDistributionEntries != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 167);
        CGS_ASSERT_STREAM_AT(mpRelocateSources != 0, "Out of memory\n", CGS_ARTIST_POOL_MODULE_FILE, 168);

        meCurrentState = E_UPDATESTATE_IDLE;                                         // :171
        mAllocateState.Construct(this);                                             // :172
        mDeAllocateState.Construct(this);                                           // :173
        mIntelliFragState.Construct(this);                                          // :174
        mLiveUpdateState.Construct(this);                                           // :175
        mEmergencyFragState.Construct(this);                                        // :176
        mPendingCreateRequests.Construct();                                         // :179
        mPendingAllocationRequests.Construct();                                     // :180
        mbIsNewModule = true;                                                       // :182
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

        if (meCurrentState == E_UPDATESTATE_IDLE)
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleIdle);
            Events::AllocateResourceListRequest lRequest;
            if (mPendingAllocationRequests.Pop(&lRequest))
                DoAllocateResourceListRequest(&lRequest, lpOut);
        }

        switch (meCurrentState)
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
        if (meCurrentState == E_UPDATESTATE_INTELLIFRAG)
        {
            PoolPerfMonHelper lHelper(Pool::_miPoolModuleIntellifrag);
            UpdateIntelliFrag(lpOut);
        }
        if (meCurrentState == E_UPDATESTATE_EMERGENCYFRAG)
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
        return meCurrentState == E_UPDATESTATE_EMERGENCYFRAG ? E_RESULT_REQUIRE_STALL : E_RESULT_OK;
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
        // DWARF CgsPoolModule.cpp:1329..:1336 (locals lpOutputBuffer, lResponse, lHandle, lpEntry).
        PoolIO::OutputBuffer* lpOutputBuffer;
        Events::AcquireResourceResponse lResponse;
        ResourceHandle lHandle;
        Entry* lpEntry;

        lpOutputBuffer = lpOutput;
        CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_POOL_MODULE_FILE, 1331);

        lpEntry = maPools[GetPoolIndex(lpRequest->GetPoolId())].FindResource(lpRequest->GetResourceId(), false, 2, 0);
        if (lpEntry == 0)
        {
            lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lpRequest->GetPoolId(),
                                lpRequest->GetResourceId(), NULLResourceHandle);
        }
        else
        {
            lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lpRequest->GetPoolId(),
                                lpRequest->GetResourceId(), lpEntry->mPtr.GetResourceHandle());
        }

        lpOutputBuffer->GetPoolOutputQueue()->AddEvent(lResponse);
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
        // DWARF CgsPoolModule.cpp:1369..:1394 (locals lpOutputBuffer, lResponse, lpListEntry, lpList, lpOutList,
        // luCount, luIndex, lpEntry; the StrStreams are the streamed asserts' own), each declared at its own line:
        // ARTIST builds lpList (0x828FCF68) after the list-entry assert.
        PoolIO::OutputBuffer* lpOutputBuffer;                                     // :1369
        lpOutputBuffer = lpOutput;
        CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_POOL_MODULE_FILE, 1371);

        Events::AcquireResourceListResponse lResponse;                            // :1373
        Entry* lpListEntry;                                                       // :1376
        lpListEntry = maPools[GetPoolIndex(lpRequest->GetPoolId())].FindResource(lpRequest->GetListResourceId(), false, 2, 0);
        CGS_ASSERT_STREAM_AT(lpListEntry != 0, "Failed to find list resouce " << lpRequest->GetListResourceId() << "\n",
                             CGS_ARTIST_POOL_MODULE_FILE, 1377);   // [sic] the console's own spelling

        ResourcePtr<ResourceIdList> lpList;                                       // :1380
        lpList = lpListEntry->mPtr;
        ResourceHandle* lpOutList;                                                // :1384
        lpOutList = lpRequest->GetHandles();
        u32 luCount;                                                              // :1387
        luCount = lpList->GetNumIds();
        CGS_ASSERT_STREAM_AT(luCount <= lpRequest->GetMaxHandles(), "Too many handles in list\n",
                             CGS_ARTIST_POOL_MODULE_FILE, 1388);

        u32 luIndex;                                                              // :1391
        for (luIndex = 0; luIndex < luCount; ++luIndex)
        {
            Entry* lpEntry = maPools[GetPoolIndex(lpRequest->GetPoolId())].FindResource(lpList->GetId(luIndex), false, 2, 0);   // :1394
            CGS_ASSERT_STREAM_AT(lpEntry != 0, "Failed to find resouce " << lpList->GetId(luIndex) << " from list\n",
                                 CGS_ARTIST_POOL_MODULE_FILE, 1395);   // [sic]
            lpOutList[luIndex] = lpEntry->mPtr.GetResourceHandle();
        }

        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lpRequest->GetPoolId(),
                            lpRequest->GetListResourceId(), lpRequest->GetHandles(), luCount);
        lpOutputBuffer->GetPoolOutputQueue()->AddEvent(lResponse);
    }

    // ARTIST 0x82906FD0. Dispatch each response with the output buffer that the completion
    // handlers use, then clear the queue after draining it. Invalid ids assert and continue.
    void PoolModule::ProcessReceiverQueue(PoolIO::OutputBuffer* lpOutputBuffer)
    {
        // DWARF CgsPoolModule.cpp:858 lpEvent, :859 liEventSize, :860 liEventId. No count guard of its own:
        // GetFirstEvent carries the empty-queue test (ARTIST 0x82906FEC), and the queue is cleared either way.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId;
        liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            default:
                CGS_FAIL_AT("Invalid Event Id.\n", CGS_ARTIST_POOL_MODULE_FILE, 886);
                break;
            case 13:
                DoDeletePoolRequest(
                    reinterpret_cast<const CgsMemory::MemoryIO::DestroyBankResponse*>(lpEvent),
                    lpOutputBuffer);
                break;
            case 10:
                DoCreatePoolRequest(
                    reinterpret_cast<const CgsMemory::MemoryIO::CreateResourceResponse*>(lpEvent),
                    lpOutputBuffer);
                break;
            }
            liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize);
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
        CGS_ASSERT_AT(lpPoolOutput != 0, "lpOutputBuffer", CGS_ARTIST_POOL_MODULE_FILE, 1183);

        CgsMemory::MemoryIO::CreateResourceRequest lRequest;
        rw::ResourceDescriptor lDescriptor(0, 1);
        GetRequiredResourceDescriptor(lpRequest, &lDescriptor);
        lRequest.Construct(&mReceiverQueue, lpRequest->miPoolId);
        lRequest.SetBankId(lpRequest->miBankId);
        lRequest.SetParentBankId(lpRequest->miParentBankId);
        lRequest.SetBankName(lpRequest->mpcName);
        lRequest.SetDescriptor(&lDescriptor);
        lpPoolOutput->GetPoolResourceRequestQueue()->CreateResource(lRequest);
    }

    // ARTIST 0x82905000. Locals follow DWARF CgsPoolModule.cpp:1251..:1259 (lInitOptions, liDependency,
    // liPoolIndex, lRwResource, lRwResourceDescriptor, lResource, lResourceDescriptor, lCreatePoolRequest,
    // lbReturnFromPop) and :1293 / :1294 (lpOutputBuffer, lResponse); the three streamed asserts are at
    // :1270 / :1280 / :1281 and the output-buffer assert at :1297 (decoded from 0x829051D0, 0x82905288,
    // 0x82905340 and 0x829053D8). The original conversion has no bank-id store.
    void PoolModule::DoCreatePoolRequest(const CgsMemory::MemoryIO::CreateResourceResponse* lpCreateResourceResponse,
                                         PoolIO::OutputBuffer* lpOutput)
    {
        Pool::InitOptions lInitOptions;
        s32 liDependency;
        s32 liPoolIndex;
        rw::Resource lRwResource;
        rw::ResourceDescriptor lRwResourceDescriptor;
        Events::CreatePoolRequest lCreatePoolRequest;
        bool lbReturnFromPop;

        lpCreateResourceResponse->GetResource(&lRwResource, &lRwResourceDescriptor);
        // DWARF's call list (_compile/CgsSystemUnity.cpp:9588..:9594) names the converting constructors
        // SmallResource(const rw::Resource&) and SmallResourceDescriptor(const rw::ResourceDescriptor&)
        // (CgsSmallResourcePS3.h:226 / :96); ARTIST zeroes lResource at 0x50 and builds lResourceDescriptor at
        // 0x90 right before the out-of-line CreateFromRWResource 0x828EB6E8 / CreateFromRWDescriptor 0x826661F8
        // calls (0x82905114..0x8290514C), reusing lRwResource's slot, so each is constructed from its rw source
        // here and not built by default first (the default-then-CreateFrom* form scored 63.5; this one 75.5).
        SmallResource lResource(lRwResource);
        SmallResourceDescriptor lResourceDescriptor(lRwResourceDescriptor);

        lbReturnFromPop = mPendingCreateRequests.Pop(&lCreatePoolRequest);
        CGS_ASSERT_STREAM_AT(lbReturnFromPop, "Failed to pop from pending create request queue\n",
                             CGS_ARTIST_POOL_MODULE_FILE, 1270);

        ConvertPoolRequestOptions(&lCreatePoolRequest, &lInitOptions);
        for (liDependency = 0; liDependency < lInitOptions.miNumDependencies; ++liDependency)
        {
            liPoolIndex = GetPoolIndex(lCreatePoolRequest.maiDependencyIds[liDependency]);
            CGS_ASSERT_STREAM_AT(lCreatePoolRequest.maiDependencyIds[liDependency] != lCreatePoolRequest.miPoolId,
                                 "Pool can not be dependent on itself!\n", CGS_ARTIST_POOL_MODULE_FILE, 1280);
            CGS_ASSERT_STREAM_AT(liPoolIndex >= 0,
                                 "Failed to find dependency pool with id "
                                     << lCreatePoolRequest.maiDependencyIds[liDependency] << "\n",
                                 CGS_ARTIST_POOL_MODULE_FILE, 1281);
            lInitOptions.mapDependencies[liDependency] = &maPools[liPoolIndex];
        }
        lInitOptions.mResource = lResource;
        lInitOptions.mDescriptor = lResourceDescriptor;

        CreatePool(&lInitOptions);

        PoolIO::OutputBuffer* lpOutputBuffer = lpOutput;
        CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer", CGS_ARTIST_POOL_MODULE_FILE, 1297);

        Events::CreatePoolResponse lResponse;
        lResponse.Construct(lCreatePoolRequest.GetUser(), lCreatePoolRequest.GetEventId(),
                            lCreatePoolRequest.GetPoolId());
        lpOutputBuffer->GetPoolOutputQueue()->AddEvent(lResponse);
    }

}

#undef CGS_ARTIST_POOL_MODULE_HEADER
#undef CGS_ARTIST_POOL_MODULE_FILE
