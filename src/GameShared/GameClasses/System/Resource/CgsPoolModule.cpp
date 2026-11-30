#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h" // canonical PoolModule home
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"           // gpDebugPrint / gxMessageFilterFlags (filtered prints)
#include "GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h" // PoolIO::OutputBuffer / PoolOutputQueue (event posts)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // Events::AllocateResourceListResponse (live-update reply)
#include "GameShared/GameClasses/System/Resource/CgsEntryListResource.h"
#include "GameShared/GameClasses/Memory/CgsMemoryModuleIO.h"
#define CGS_ARTIST_CGSPOOLMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsPoolModule.cpp"
// ======================================================================================
// CgsResource::PoolModule -- reconstructed from BURNOUT_X360_ARTIST.XEX (source CgsPoolModule.cpp).
//
// This is the CgsPoolModule.cpp ledger TU (keyed on the real X360 source path). It reconstructs the
// per-frame DEFRAG-STATE DRIVERS + request handlers of CgsResource::PoolModule. The class itself has a
// single canonical home in the sibling CgsResourcePoolModule.h (which also owns ctor / Construct /
// Prepare / Release / Destruct / the dispatch + CreatePool slice in CgsResourcePoolModule.cpp). The
// defrag-state cluster these drivers poll (mAllocateState/.../mEmergencyFragState + the scratch-buffer
// ptrs + mProcessState) was folded into that canonical header, so this TU compiles against ONE class
// definition -- the earlier dual-header ODR is resolved. The functions below DEFINE additional
// PoolModule methods; they do NOT redeclare the class.
//
// THIS TU's functions (X360 addresses):
//   ConvertPoolRequestOptions       0x828E2ED0   (pure copy -- fully reconstructed)
//   DebugReport                     0x828F3CD0   (pure sweep -- fully reconstructed)
//   DoAllocateResourceListRequest   0x828EC590   (forwarder -- fully reconstructed)
//   DoDeletePoolRequest             0x828D81D0   (assert-on-failure -- fully reconstructed)
//   DoInvalidatePoolRequest / DoValidatePoolRequest / SendDeletePoolMemoryRequest
//   UpdateAllocating                0x82904860   (defrag-state driver -- fully reconstructed)
//   UpdateDeAllocating              0x828F38E8   (defrag-state driver -- fully reconstructed)
//   UpdateIntelliFrag               0x829013F8   (defrag-state driver -- fully reconstructed)
//   UpdateLiveUpdate                0x82906E70   (defrag-state driver -- fully reconstructed)
//   AllocateResourceList            0x82900690   (own TU -- trap-stub here)
//
// Allocation request/response bodies use native typed records. Other legacy conversion paths
// below still contain console-width record views and need completion before full async activation.
// ======================================================================================
namespace CgsResource
{
    // ----------------------------------------------------------------------------------------------
    // ARTIST 828E2ED0: project the request's scalar sizing fields into the
    // native pool options. The name borrows the request's inline buffer; its
    // caller must retain that request through pool creation. Dependency pointers,
    // bank backing and resource descriptors are filled by DoCreatePoolRequest.
    void PoolModule::ConvertPoolRequestOptions(const Events::CreatePoolRequest* lpRequest,
                                               Pool::InitOptions* lpOutOptions)
    {
        const Events::CreatePoolRequest& lrRequest = *lpRequest;
        Pool::InitOptions& lrOptions = *lpOutOptions;
        lrOptions.miId = lrRequest.miPoolId;
        lrOptions.mpcName = lrRequest.mpcName;
        lrOptions.miRefCountThreshold = lrRequest.miDeletionDelayFrames;
        lrOptions.muMaxResources = lrRequest.muMaxResources;
        lrOptions.muMaxImports = lrRequest.muMaxImports;
        lrOptions.miNumDependencies = lrRequest.miNumDependencies;
        lrOptions.mbAllowDefragmentation = lrRequest.mbAllowDefragmentation;
        for (s32 li = 0; li < 3; ++li)
        {
            const rw::BaseResourceDescriptor lDescriptor = lrRequest.mDescriptor.m_baseResourceDescriptors[li];
            lrOptions.maHeapInfo[li].muMaxNodes = 2u * lrRequest.mauMaxResources[li] + 1u;
            lrOptions.maHeapInfo[li].muHeapAlignment = lDescriptor.m_alignment;
            lrOptions.maHeapInfo[li].muHeapMemorySize = lDescriptor.m_size;
        }
    }

    // ARTIST 0x828EC458. Convert the three console heaps to the original five-lane RW
    // descriptor. Arithmetic intentionally wraps in 32 bits at the stores/products; hash
    // length uses the signed-extended max-resource word and the original 64-bit logical spreads.
    void PoolModule::GetRequiredResourceDescriptor(const Events::CreatePoolRequest* lpRequest,
                                                   rw::ResourceDescriptor* lpOutDescriptor)
    {
        Pool::InitOptions lOptions;
        ConvertPoolRequestOptions(lpRequest, &lOptions);

        const u32 luRawMaxResources = lpRequest->muMaxResources;
        const s64 liSignedMaxResources = (luRawMaxResources & 0x80000000u) != 0
            ? static_cast<s64>(luRawMaxResources) - 0x100000000ll
            : static_cast<s64>(luRawMaxResources);
        u64 luSpread = static_cast<u64>(liSignedMaxResources * 3 - 1);
        luSpread |= luSpread >> 1;
        luSpread |= luSpread >> 2;
        luSpread |= luSpread >> 4;
        luSpread |= luSpread >> 8;
        const u32 luLow = static_cast<u32>(luSpread);
        const u32 luHigh = static_cast<u32>(luSpread >> 16);
        const u32 luHashLength = (luLow | luHigh) + 1u;

        const u32 luNodeCount = lOptions.maHeapInfo[0].muMaxNodes
                              + lOptions.maHeapInfo[1].muMaxNodes
                              + lOptions.maHeapInfo[2].muMaxNodes;
        const u32 luMainSize = lOptions.maHeapInfo[0].muHeapMemorySize
                             + 16u * luNodeCount
                             + 16u * luHashLength
                             + 100u * lOptions.muMaxResources
                             + 16u;

        for (s32 li = 0; li < static_cast<s32>(rw::KU_RESOURCE_LANE_COUNT); ++li)
        {
            lpOutDescriptor->m_baseResourceDescriptors[li].m_size = 0;
            lpOutDescriptor->m_baseResourceDescriptors[li].m_alignment = 1;
        }
        lpOutDescriptor->m_baseResourceDescriptors[0].m_size = luMainSize;
        lpOutDescriptor->m_baseResourceDescriptors[0].m_alignment = lOptions.maHeapInfo[0].muHeapAlignment;
        lpOutDescriptor->m_baseResourceDescriptors[2].m_size = lOptions.maHeapInfo[1].muHeapMemorySize;
        lpOutDescriptor->m_baseResourceDescriptors[2].m_alignment = lOptions.maHeapInfo[1].muHeapAlignment;
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x828F3CD0 -- DebugReport: visit every live pool. The X360 walks the 128 pools (stride 464),
    // calling Pool::DebugReport on each whose id != -1 and whose mbIsValid byte is set. (X360 reads the
    // id at pool+40 and the valid byte at pool+0; here via GetId()/IsValid().)
    // ----------------------------------------------------------------------------------------------
    void PoolModule::DebugReport(FPoolReportCallback lpfnCallback, void* lpUserData)
    {
        for (s32 li = 0; li < KI_MAX_POOLS; ++li)
        {
            if (maPools[li].GetId() != -1 && maPools[li].IsValid())
                maPools[li].DebugReport(lpfnCallback, lpUserData);
        }
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x828EC590 -- DoAllocateResourceListRequest: unpack an AllocateResourceListRequest (lpRequest)
    // and forward its fields to AllocateResourceList, then latch the request's event id into
    // miAllocateRequestEventId (X360 *(a1+105268) = *(req+4)).
    //
        // Register->field map read
    // off the asm prologue (AllocateResourceList(this, r4..r11)):
    //   r4 = ld   req+0x10  (8-byte ID)               r5 = lwz  req+0x08  (s32 event id)
    //   r6 = lwz  req+0x18  (ResourceEntry* lo)        r7 = lwz  req+0x20  (s32 numEntries)
    //   r8 = lwz  req+0x24  (bool* out)                r9 = lwz  req+0x28  (ResourceHandle* )
    //   r10= lbz  req+0x2C  (bool)                     r11= lbz  req+0x2D  (bool)
    //   +0x04 -> miAllocateRequestEventId
    // (Hex-Rays mislabels these offsets; the asm loads are authoritative.)
    // ----------------------------------------------------------------------------------------------
    void PoolModule::DoAllocateResourceListRequest(const Events::AllocateResourceListRequest* lpRequest,
                                                     PoolIO::OutputBuffer* /*lpOutputBuffer*/)
    {
        const Events::AllocateResourceListRequest& lrRequest = *lpRequest;
        AllocateResourceList(lrRequest.mListId.GetHash(), lrRequest.miPoolId,
            lrRequest.mpEntries, lrRequest.miNumEntries, lrRequest.mpNeeds,
            lrRequest.mpResources, lrRequest.mbLiveUpdateReplace, lrRequest.mbAllowFailiure);
        miAllocateRequestEventId = lrRequest.miEventId;
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x828D81D0 -- DoDeletePoolRequest: the X360 only acts when the response carries a failure: if
    // *(response+0x0C) != 0 it fires the "Destroy Bank Failed" assert (CgsPoolModule.cpp:1309). On the
    // success path it does nothing. (response is a serialised DestroyBankResponse payload.)
    // ----------------------------------------------------------------------------------------------


    // ARTIST 0x828D81D0. The output argument is passed through the receiver route but unused here.
    void PoolModule::DoDeletePoolRequest(const CgsMemory::MemoryIO::DestroyBankResponse* lpResponse,
                                         PoolIO::OutputBuffer* /*lpOutput*/)
    {
        if (lpResponse->GetResult() != CgsMemory::MemoryIO::E_RESULT_OK)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Destroy Bank Failed", CGS_ASSERT_LOCATION(CGS_ARTIST_CGSPOOLMODULE_FILE, 1309));
            CgsDev::Assert::EndAssert();
        }
    }

    // ARTIST 0x828FD278. This is an echo-only response; it does not decrement the pool's refcount.
    void PoolModule::DoUnacquireResourceRequest(const Events::UnacquireResourceRequest* lpRequest,
                                                PoolIO::OutputBuffer* lpOutput)
    {
        if (lpOutput == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpOutputBuffer", CGS_ASSERT_LOCATION(CGS_ARTIST_CGSPOOLMODULE_FILE, 1427));
            CgsDev::Assert::EndAssert();
        }

        Events::UnacquireResourceResponse lResponse;
        static_cast<Events::PoolEvent&>(lResponse) = static_cast<const Events::PoolEvent&>(*lpRequest);
        lResponse.mResourceId = lpRequest->mResourceId;
        lpOutput->GetPoolOutputQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 9,
            static_cast<s32>(sizeof(lResponse)));
    }

    // ARTIST 82901748. The list itself becomes available before fixing up its
    // range. The returned handle owns the entry, not the entry's main-memory data.
    void PoolModule::DoFixUpAndResolveResourceListRequest(
        const Events::FixUpAndResolveResourceListRequest* lpRequest, PoolIO::OutputBuffer* lpOutput)
    {
        const s32 liPoolIndex = GetPoolIndex(lpRequest->miPoolId);
        CGS_ASSERT_AT(liPoolIndex != -1, "liPoolIndex != -1", CGS_ARTIST_CGSPOOLMODULE_FILE, 1494);
        Pool& lrPool = maPools[liPoolIndex];
        s32 liListIndex;
        Entry* lpEntry = lrPool.FindResource(lpRequest->mListId, false, 3, &liListIndex);
        CGS_ASSERT_AT(lpEntry != 0, "lpResource", CGS_ARTIST_CGSPOOLMODULE_FILE, 1498);
        lrPool.SetEntryStatus(liListIndex, 2);
        const EntryListResource* lpList = static_cast<const EntryListResource*>(lpEntry->GetResourceMemory().m_baseResources[0]);
        lrPool.FixUpAndResolveResourceList(lpList->mIds, lpList->muNumEntries,
            lpRequest->miFirstIndex, lpRequest->miCount, lpRequest->mbFinalFixup, lpRequest->mbFixUpDependencies);

        Events::FixUpAndResolveResourceListResponse lResponse = Events::FixUpAndResolveResourceListResponse();
        lResponse.miEventId = lpRequest->miEventId;
        lResponse.miPoolId = lpRequest->miPoolId;
        lResponse.mListHandle.mpResourceMemory = &lpEntry->GetResourceMemory().m_baseResources[0];
        lResponse.mListHandle.mpSourceEntry = lpEntry;
        lResponse.mpIds = lpList->mIds;
        lResponse.miNumEntries = lpList->muNumEntries;
        lpOutput->GetPoolOutputQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 19, sizeof(lResponse));
    }

    // ARTIST 828FD310: acknowledge the request after arming deallocation. Pool
    // updates retire each resource only once its original countdown expires.
    void PoolModule::DoUnloadResourceListRequest(
        const Events::UnloadResourceListRequest* lpRequest, PoolIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT_AT(mProcessState == E_UPDATESTATE_IDLE || mProcessState == E_UPDATESTATE_DEALLOCATING_LIST,
                   "Can only unload when idle or already unloading\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 1546);
        const s32 liPoolIndex = GetPoolIndex(lpRequest->miPoolId);
        CGS_ASSERT_AT(liPoolIndex != -1, "liPoolIndex != -1", CGS_ARTIST_CGSPOOLMODULE_FILE, 1554);
        mDeAllocateState.Begin(&maPools[liPoolIndex], lpRequest->mListId);
        mProcessState = E_UPDATESTATE_DEALLOCATING_LIST;

        Events::UnloadResourceListResponse lResponse = Events::UnloadResourceListResponse();
        lResponse.miEventId = lpRequest->miEventId;
        lResponse.miPoolId = lpRequest->miPoolId;
        lResponse.mListId = lpRequest->mListId;
        lpOutput->GetPoolOutputQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 21, sizeof(lResponse));
    }

    // ----------------------------------------------------------------------------------------------
    // DoInvalidatePoolRequest (asserts). Invalidate the addressed pool into a zeroed resource
    // and an identity descriptor ({0, 1} per lane) and reply (pool output, event 13) with what the
    // pool handed back: SUCCESS when it was free to invalidate, IN_USE when a slot was still live.
    // As on the console the index is used even when the assert fires.
    // ----------------------------------------------------------------------------------------------
    void PoolModule::DoInvalidatePoolRequest(const Events::InvalidatePoolRequest* lpRequest, PoolIO::OutputBuffer* lpOutput)
    {
        SmallResource lResource;
        for (s32 liLane = 0; liLane < static_cast<s32>(E_MEMTYPE_NUMTYPES); ++liLane)
            lResource.m_baseResources[liLane] = 0;
        SmallResourceDescriptor lDescriptor;

        const s32 liPoolIndex = GetPoolIndex(lpRequest->miPoolId);
        CGS_ASSERT_AT(liPoolIndex != -1, "liPoolIndex != -1", CGS_ARTIST_CGSPOOLMODULE_FILE, 1592);

        const bool lbInvalidated = maPools[liPoolIndex].Invalidate(&lResource, &lDescriptor);

        Events::InvalidatePoolResponse lResponse;
        lResponse.Construct(lpRequest->mpUser, lpRequest->miEventId, lpRequest->miPoolId,
                            lbInvalidated ? Events::InvalidatePoolResponse::E_RESULT_SUCCESS
                                          : Events::InvalidatePoolResponse::E_RESULT_IN_USE,
                            lResource, lDescriptor);
        lpOutput->GetPoolOutputQueue()->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse), 13,
                                                 static_cast<s32>(sizeof(lResponse)));
    }

    // ----------------------------------------------------------------------------------------------
    // DoValidatePoolRequest (asserts). Only legal while no allocate/defrag
    // pass is running; re-validates the addressed pool and echoes the request back (pool output,
    // event 14).
    // ----------------------------------------------------------------------------------------------
    void PoolModule::DoValidatePoolRequest(const Events::ValidatePoolRequest* lpRequest, PoolIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT_STREAM_AT(mProcessState == E_UPDATESTATE_IDLE, "Can only validate when idle\n",
                             CGS_ARTIST_CGSPOOLMODULE_FILE, 1626);

        const s32 liPoolIndex = GetPoolIndex(lpRequest->miPoolId);
        CGS_ASSERT_AT(liPoolIndex != -1, "liPoolIndex != -1", CGS_ARTIST_CGSPOOLMODULE_FILE, 1634);

        const bool lbValidated = maPools[liPoolIndex].Validate();
        CGS_ASSERT_STREAM_AT(lbValidated, "Failed to invalidate pool\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 1638);

        Events::ValidatePoolResponse lResponse;
        lResponse.mpUser    = lpRequest->mpUser;
        lResponse.miEventId = lpRequest->miEventId;
        lResponse.miPoolId  = lpRequest->miPoolId;
        PoolIO::OutputBuffer::PoolOutputQueue* lpQueue = lpOutput->GetPoolOutputQueue();
        lpQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse), 14, sizeof(lResponse));
    }

    // ----------------------------------------------------------------------------------------------
    // SendDeletePoolMemoryRequest (asserts). Reset the addressed pool, then post a
    // DestroyBank memory request for its bank onto the pool resource-request queue (tag 13), with
    // this module's receiver queue as the reply target and the pool id as the event id.
    // ----------------------------------------------------------------------------------------------
    void PoolModule::SendDeletePoolMemoryRequest(const Events::DeletePoolRequest* lpRequest, PoolIO::OutputBuffer* lpOutput)
    {
        CGS_ASSERT_AT(lpOutput != 0, "lpOutputBuffer", CGS_ARTIST_CGSPOOLMODULE_FILE, 1217);

        CgsMemory::MemoryIO::DestroyBankRequest lRequest;
        lRequest.Construct(&mReceiverQueue, lpRequest->miPoolId);

        const s32 liPoolIndex = GetPoolIndex(lpRequest->miPoolId);
        CGS_ASSERT_AT(liPoolIndex >= 0, "Attempt to delete pool that doesn't exist!\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 1226);

        Pool& lrPool = maPools[liPoolIndex];
        lrPool.ResetPool();
        lRequest.SetBankId(lrPool.GetBankId());

        lpOutput->GetPoolResourceRequestQueue()->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lRequest), 13,
                                                          static_cast<s32>(sizeof(lRequest)));
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x82904860 -- UpdateAllocating: poll the allocate step (mAllocateState.Update()) and dispatch:
    //   SUCCESS(0)/FAILED_SAFELY(4): finalise -- build the allocate-response event from the
    //       allocate-state working set + the request's event id, post it to the pool output queue
    //       (event id 17, native sizeof), and drop back to IDLE.
    //   ERROR(1):  assert "Allocation state returned error during load - out of memory loading bundle!"
    //   PEND(2):   nothing (stay allocating).
    //   INTELLIFRAG(3): hand off to the intelligent defrag pass (mIntelliFragState.Begin) and switch to
    //       INTELLIFRAG.
    //   default:   assert "Allocation state returned invalid result code <n>".
    // ----------------------------------------------------------------------------------------------
    void PoolModule::UpdateAllocating(void* lpOutputBuffer)
    {
        const u32 luResult = mAllocateState.Update();
        switch (luResult)
        {
        case AllocatePoolModuleState::E_RESULT_SUCCESS:
        case AllocatePoolModuleState::E_RESULT_FAILED_SAFELY:
        {
            CGS_ASSERT(lpOutputBuffer != 0, "lpOutputBuffer");   // CgsPoolModule.cpp:534 (asm li r5,0x216)

            // Build the native allocate-response event (console size 48; queue event id 17).
            // The X360 marshals the body
            // from the allocate state's working set (the lwz/ld off r31=&mAllocateState across
            // 0x829048E4..0x8290494C: the owner field *(state+4)+0x10C, the 8-byte id at +8, and the
            // +0x10/0x14/0x1C/0x20/0x24 counters) -- delegate that copy to GenerateResponse (the state
            // owns its layout), then stamp the three DRIVER-controlled fields the asm writes directly:
            //   [+0x00] = 0                          (stw r29, r29=0)
            //   [+0x04] = miAllocateRequestEventId   (lwzx *(this+0x19B34))
            //   [+0x2C] = (result==SUCCESS) ? 0 : 1  (mbFailed; asm cntlzw/result/extrwi/xori)
            Events::AllocateResourceListResponse lEvent = Events::AllocateResourceListResponse();
            mAllocateState.GenerateResponse(&lEvent);
            lEvent.miEventId = miAllocateRequestEventId;
            lEvent.mbFailed = luResult != AllocatePoolModuleState::E_RESULT_SUCCESS;

            PoolIO::OutputBuffer* lpOut = static_cast<PoolIO::OutputBuffer*>(lpOutputBuffer);
            lpOut->GetPoolOutputQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lEvent), 17, sizeof(lEvent));

            mProcessState = E_UPDATESTATE_IDLE;   // X360 *(this+0x19B30) = 0
            break;
        }
        case AllocatePoolModuleState::E_RESULT_ERROR:
            CGS_FAIL("Allocation state returned error during load - out of memory loading bundle!\n");   // :551
            break;
        case AllocatePoolModuleState::E_RESULT_PEND:
            break;
        case AllocatePoolModuleState::E_RESULT_DEFRAGMENT:
        {
            // Hand off to the intelligent defrag pass. The X360 fills an IntelliFragParams from the
            // allocate state's working set + this module's defrag scratch buffers, then Begins it.
            IntelliFragParams lParams;
            lParams.mpPool                      = mAllocateState.GetPool();
            lParams.mpAllocListSet              = mAllocateState.GetAllocSet();
            lParams.mpAddressedAllocRequests    = mpAddressedAllocRequests;
            lParams.mpRelocateRequests          = mpRelocateRequests;
            lParams.mpDistributionEntries       = mpDistributionEntries;
            lParams.mpLinearHeapNodes           = mpLinearHeapNodes;
            lParams.mpRelocateSources           = mpRelocateSources;
            lParams.muMaxAddressedAllocRequests = KI_MAX_ALLOCATION_REQUESTS;   // X360 v30 = 4096
            lParams.muMaxRelocateRequests       = KU_MAX_POOL_ENTRIES;          // X360 v32 = 36863
            lParams.muMaxDistributionRequests   = KU_MAX_POOL_ENTRIES;          // ARTIST parameter word 9
            lParams.muMaxLinearHeapNodes        = KU_MAX_LINEAR_HEAP_LENGTH;    // ARTIST parameter word 10 = 0xFFFF
            lParams.muMaxRelocateSources        = KU_MAX_POOL_ENTRIES;          // X360 v34 = 36863
            lParams.mpScratchPool               = &mScratchPool;

            mIntelliFragState.Begin(&lParams);
            mProcessState = E_UPDATESTATE_INTELLIFRAG;   // X360 a1[26316] = 3
            break;
        }
        default:
            CGS_FAIL("Allocation state returned invalid result code \n");   // :589
            break;
        }
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x828F38E8 -- UpdateDeAllocating: poll the deallocate step and dispatch:
    //   IDLE(0):    clear mProcessState back to IDLE.
    //   INVALID(1): assert "Deallocation state returned error during load".
    //   BUSY(2):    nothing.
    //   case 3:     finished -- back to IDLE, then forward the pending allocate request (the deallocate
    //               state's stashed request, or null if its flag is clear) to DoAllocateResourceListRequest,
    //               and clear the live-update flag.
    //   default:    assert "DeAllocation state returned invalid result code".
    //
    // X360 reads the deallocate state's "have request" byte at +12 and its request block at +16.
    // ----------------------------------------------------------------------------------------------
    void PoolModule::UpdateDeAllocating(PoolIO::OutputBuffer* lpOutputBuffer)
    {
        const DeAllocatePoolModuleState::EDeAllocateResult leResult = mDeAllocateState.Update();
        switch (leResult)
        {
        case DeAllocatePoolModuleState::E_RESULT_SUCCESS:
            mProcessState = E_UPDATESTATE_IDLE;   // X360 *(a1+105264) = 0
            break;
        case DeAllocatePoolModuleState::E_RESULT_ERROR:
            CGS_FAIL_STREAM_AT("Deallocation state returned error during load\n",
                               CGS_ARTIST_CGSPOOLMODULE_FILE, 622);
            break;
        case DeAllocatePoolModuleState::E_RESULT_PEND:
            break;
        case DeAllocatePoolModuleState::E_RESULT_GOTO_ALLOCATE:
        {
            mProcessState = E_UPDATESTATE_IDLE;   // X360 *(this+0x19B30) = 0
            // The deallocate state stashed the originating allocate request; forward it (or null when
            // its have-request flag is clear) to the allocate handler. The X360 makes this call
            // UNCONDITIONALLY -- the null case is reached only defensively. (Asm: lbz +0xC -> r4 =
            // (flag ? &state+0x10 : 0); bl DoAllocateResourceListRequest.)
            DoAllocateResourceListRequest(mDeAllocateState.GetPendingAllocation(), lpOutputBuffer);
            // 828F394C: clear this deallocation state's pending-request latch.
            mDeAllocateState.CancelPendingAllocation();
            break;
        }
        default:
            CGS_FAIL_STREAM_AT("DeAllocation state returned invalid result code\n",
                               CGS_ARTIST_CGSPOOLMODULE_FILE, 643);
            break;
        }
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x829013F8 -- UpdateIntelliFrag: poll the intellifrag step (mIntelliFragState.Update()) and
    // dispatch:
    //   SUCCESS(0): done -- switch to ALLOCATING_LIST (re-drive the allocate step next frame).
    //   ERROR(1):   assert "Error during intellifrag".
    //   PEND(2):    nothing.
    //   EMERGENCY(3): escalate to the emergency defrag pass (mEmergencyFragState.Begin) -> EMERGENCYFRAG.
    //   default:    assert "Intellifrag state returned invalid result code".
    // ----------------------------------------------------------------------------------------------
    void PoolModule::UpdateIntelliFrag(void* /*lpOutputBuffer*/)
    {
        const u32 luResult = mIntelliFragState.Update();
        switch (luResult)
        {
        case IntelliFragPoolModuleState::E_RESULT_SUCCESS:
            mProcessState = E_UPDATESTATE_ALLOCATING_LIST;   // X360 a1[26316] = 1
            break;
        case IntelliFragPoolModuleState::E_RESULT_ERROR:
            CGS_FAIL("Error during intellifrag\n");   // :676
            break;
        case IntelliFragPoolModuleState::E_RESULT_PEND:
            break;
        case IntelliFragPoolModuleState::E_RESULT_EMERGENCY:
        {
            // Escalate to the emergency defrag pass: it uses the pool Relocator + per-pass params
            // instead of the scratch pool. The X360 fills an EmergencyFragParams from the intellifrag
            // working set + this module's defrag buffers + the embedded Relocator/RelocationParams.
            EmergencyFragParams lParams;
            lParams.mpPool                      = mAllocateState.GetPool();
            lParams.mpAllocListSet              = mAllocateState.GetAllocSet();
            lParams.mpAddressedAllocRequests    = mpAddressedAllocRequests;
            lParams.mpRelocateRequests          = mpRelocateRequests;
            lParams.mpDistributionEntries       = mpDistributionEntries;
            lParams.mpLinearHeapNodes           = mpLinearHeapNodes;
            lParams.mpRelocateSources           = mpRelocateSources;
            lParams.muMaxAddressedAllocRequests = KI_MAX_ALLOCATION_REQUESTS;   // 4096
            lParams.muMaxRelocateRequests       = KU_MAX_POOL_ENTRIES;          // 36863
            lParams.muMaxDistributionRequests   = KU_MAX_POOL_ENTRIES;          // 36863
            lParams.muMaxLinearHeapNodes        = KU_MAX_LINEAR_HEAP_LENGTH;    // 0xFFFF
            lParams.muMaxRelocateSources        = KU_MAX_POOL_ENTRIES;          // 36863
            lParams.mpRelocator        = &mRelocator;
            lParams.mpRelocationParams = &mRelocationParams;

            mEmergencyFragState.Begin(&lParams);
            mProcessState = E_UPDATESTATE_EMERGENCYFRAG;   // X360 a1[26316] = 6
            break;
        }
        default:
            CGS_FAIL_AT("Intellifrag state returned invalid result code\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 714);   // :714
            break;
        }
    }

    // ARTIST 829015F0: finish the emergency pass or retain its stall request.
    void PoolModule::UpdateEmergencyFrag(PoolIO::OutputBuffer* /*lpOutputBuffer*/)
    {
        switch (mEmergencyFragState.Update())
        {
        case EmergencyFragPoolModuleState::E_RESULT_SUCCESS:
            mProcessState = E_UPDATESTATE_ALLOCATING_LIST;
            break;
        case EmergencyFragPoolModuleState::E_RESULT_ERROR:
            CGS_FAIL_STREAM_AT("Error during intellifrag\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 821);
            break;
        case EmergencyFragPoolModuleState::E_RESULT_PEND:
            break;
        case EmergencyFragPoolModuleState::E_RESULT_EMERGENCY:
            CGS_FAIL_STREAM_AT("Emergency defragment failed - time to commit suicide :(\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 833);
            break;
        default:
            CGS_FAIL_STREAM_AT("Emergency defragment state returned invalid result code\n", CGS_ARTIST_CGSPOOLMODULE_FILE, 839);
            break;
        }
    }

    // ----------------------------------------------------------------------------------------------
    // @ 0x82906E70 -- UpdateLiveUpdate: poll the live-update step (mLiveUpdateState.Update()) and dispatch:
    //   DONE(0):  GenerateResponse into a stack record, stamp it (flag byte 0 + the request event id),
    //             post it to the pool output queue (event id 17, 48 bytes), and drop back to IDLE.
    //   ERROR(1): assert "Live update state returned error during load - out of memory loading bundle!".
    //   2/3:      nothing (still working).
    //   default:  assert "Live update state returned invalid result code".
    // ----------------------------------------------------------------------------------------------
    void PoolModule::UpdateLiveUpdate(PoolIO::OutputBuffer* lpOutputBuffer)
    {
        const LiveUpdatePoolModuleState::EAllocateResult leResult = mLiveUpdateState.Update();
        switch (leResult)
        {
        case LiveUpdatePoolModuleState::E_RESULT_SUCCESS:
        {
            // The X360 records a 48-byte response: GenerateResponse fills the body (the state owns its
            // layout), then the driver clears the trailing flag byte ([+0x2C]=0) and stamps the request
            // event id ([+0x04] = *(this+0x19B34) == miAllocateRequestEventId) before posting (queue
            // event id 17). Modelled with the typed response record (x64-widened; see CgsResourceIOEvents.h).
            Events::AllocateResourceListResponse lEvent;
            mLiveUpdateState.GenerateResponse(&lEvent);
            lEvent.mbFailed = false;                        // X360 stb r30(0) into [+0x2C]
            lEvent.miEventId    = miAllocateRequestEventId; // X360 stw *(this+0x19B34) into [+0x04]

            PoolIO::OutputBuffer::PoolOutputQueue* lpQueue = lpOutputBuffer->GetPoolOutputQueue();
            lpQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lEvent), 17, sizeof(lEvent));

            mProcessState = E_UPDATESTATE_IDLE;   // X360 *(this+0x19B30) = 0
            break;
        }
        case LiveUpdatePoolModuleState::E_RESULT_ERROR:
            CGS_FAIL_STREAM_AT("Live update state returned error during load - out of memory loading bundle!\n",
                               CGS_ARTIST_CGSPOOLMODULE_FILE, 772);
            break;
        case LiveUpdatePoolModuleState::E_RESULT_PEND:
        case LiveUpdatePoolModuleState::E_RESULT_DEFRAGMENT:
            break;
        default:
            CGS_FAIL_STREAM_AT("Live update state returned invalid result code\n",
                               CGS_ARTIST_CGSPOOLMODULE_FILE, 791);
            break;
        }
    }

    // ----------------------------------------------------------------------------------------------
    // AllocateResourceList -- select the target pool and arm ordinary or live-update allocation.
    // The actual allocation is performed by the corresponding update state.
    // ----------------------------------------------------------------------------------------------
    bool PoolModule::AllocateResourceList(u64 luId, s32 liPoolId, const void* lpEntries, s32 liNumEntries,
                                          bool* lpNeeds, void* lpResources, bool lbLiveUpdateReplace, bool lbAllowFailiure)
    {
        // ARTIST 828E2F88 (the old 82900690 citation was incorrect). r4 carries
        // the whole ID; r5 is the pool ID, and r11 carries allow-failure.
        CGS_ASSERT(mProcessState == E_UPDATESTATE_IDLE || mProcessState == E_UPDATESTATE_DEALLOCATING_LIST,
                   "Can only entry allocate list state from idle state\n");
        ID lId;
        lId.SetHash(luId);
        Pool* lpPool = 0;
        if (!lbLiveUpdateReplace || liPoolId >= 0)
        {
            const s32 liPoolIndex = GetPoolIndex(liPoolId);
            CGS_ASSERT(liPoolIndex >= 0, "Pool not found\n");
            lpPool = &maPools[liPoolIndex];
        }
        if (lbLiveUpdateReplace)
        {
            mLiveUpdateState.BeginAllocation(lpPool, lId,
                static_cast<const BundleV2::ResourceEntry*>(lpEntries), liNumEntries,
                lpNeeds, static_cast<SmallResource*>(lpResources));
            mProcessState = E_UPDATESTATE_LIVEUPDATE;
        }
        else
        {
            mAllocateState.BeginAllocation(lpPool, lId,
                static_cast<const BundleV2::ResourceEntry*>(lpEntries), liNumEntries,
                &mAllocListSet, lpNeeds, static_cast<SmallResource*>(lpResources), lbAllowFailiure);
            mProcessState = E_UPDATESTATE_ALLOCATING_LIST;
        }
        return true;
    }
}
