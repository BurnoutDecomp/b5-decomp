#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsIntelliFragPoolModuleState.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"  // Pool::BeginDefragmentation / GetHeapAlignment, AllocListSet
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"           // gpDebugPrint / gxMessageFilterFlags
#define CGS_ARTIST_CGSINTELLIFRAGPOOLMODULESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsIntelliFragPoolModuleState.cpp"
// The intelligent (linear-merge) defragmentation strategy: Begin, RunDefragAlgorithm,
// RunPoolDefragmentation and Update. Base private state (mpPool / miMaxToMove) is reached through
// the base's public GetPool()/GetHeapAlignment/SetMaxToMove accessors rather than raw offsets.

namespace CgsResource
{
    // Inlined ARTIST PoolModule::Construct 828FC0B8.
    void IntelliFragPoolModuleState::Construct(PoolModule* lpPoolModule)
    {
        BaseDefragPoolModuleState::Construct(lpPoolModule);
        meState = E_STATE_IDLE;
        mpScratchPool = 0;
    }

    // -------- Begin --------
    // Run the base Begin first (working-set copy + null asserts), assert we are idle, then arm the
    // step machine: cap a single pass at 2MB (the base's miMaxToMove, written at +0x48), set
    // meState = START_DEFRAGMENTING (+0x4C) and latch the ScratchPool from the params (+0x50). A
    // filtered debug print announces the pass.
    void IntelliFragPoolModuleState::Begin(IntelliFragParams* lpParams)
    {
        BaseDefragPoolModuleState::Begin(lpParams);

        CGS_ASSERT_STREAM_AT(meState == E_STATE_IDLE, "Can not defrag unless in idle state\n", CGS_ARTIST_CGSINTELLIFRAGPOOLMODULESTATE_FILE, 63);

        meState       = E_STATE_START_DEFRAGMENTING;
        ScratchPool* lpScratchPool = lpParams->mpScratchPool;
        SetMaxToMove(0x200000);                  // cap one pass at 2MB
        mpScratchPool = lpScratchPool;

        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Running intelligent defragment\n";
        }
    }

    // -------- RunDefragAlgorithm --------
    // The linear-merge planner. Find the first free node; if there is none, bail (false). Otherwise
    // walk the addressed-alloc requests of memory pool liMemType. The running free region starts as
    // the first free node's (offset,size). For each request, round its size up to the heap alignment:
    //   - if the free region is large enough, stage an addressed allocation at the running offset and
    //     shrink the free region by the aligned size;
    //   - otherwise merge the NEXT contiguous USED node(s) down (a relocate request each, advancing
    //     the running offset and growing the free region by the merged node's size) until the region
    //     is large enough. An assert tripwire fires if the merge walks past the last node.
    // Returns true.
    bool IntelliFragPoolModuleState::RunDefragAlgorithm(AllocListSet* lpAllocListSet,
                                                        LinearHeapNode* lpLinearHeapNodes,
                                                        s32 liNumLinearHeapNodes, s32 liMemType)
    {
        // DWARF CgsIntelliFragPoolModuleState.cpp:183..:191 (locals liIndex, luNextAddress, liCurrentNode,
        // luNumAllocRequests, luCurrentAllocRequest, luHeapAlignment, luSize, lpRequests, luRemainingFreeSpace).
        s32 liIndex;
        u32 luNextAddress;
        s32 liCurrentNode;
        u32 luNumAllocRequests;
        u32 luCurrentAllocRequest;
        u32 luHeapAlignment;
        u32 luSize;
        AllocRequest* lpRequests;
        u32 luRemainingFreeSpace;

        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Running linear merge defrag algorithm\n";
        }

        liCurrentNode = FindNextFreeNode(0);
        if (liCurrentNode == -1)
        {
            return false;
        }

        luNumAllocRequests = lpAllocListSet->manAllocRequestCounts[liMemType];
        lpRequests = lpAllocListSet->mapAllocRequests[liMemType];
        luHeapAlignment = GetPool()->GetHeapAlignment(liMemType);

        luNextAddress = lpLinearHeapNodes[liCurrentNode].muOffset;
        luRemainingFreeSpace = lpLinearHeapNodes[liCurrentNode].muSize;
        luCurrentAllocRequest = 0;

        while (luCurrentAllocRequest < luNumAllocRequests)
        {
            // Tripwire: a merge must never run off the end of the node list.
            CGS_ASSERT_STREAM_AT(liCurrentNode <= liNumLinearHeapNodes, "Gone past end of heap\n", CGS_ARTIST_CGSINTELLIFRAGPOOLMODULESTATE_FILE, 222);

            luSize = (lpRequests[luCurrentAllocRequest].muSize + luHeapAlignment - 1) & ~(luHeapAlignment - 1);

            if (luRemainingFreeSpace >= luSize)
            {
                // Enough room: stage the addressed allocation and shrink the free region.
                AddAddressedAllocRequest(luSize, luNextAddress, lpRequests[luCurrentAllocRequest].mpOwner);
                luNextAddress += luSize;
                luRemainingFreeSpace -= luSize;
                ++luCurrentAllocRequest;
            }
            else
            {
                // Not enough room: merge the next contiguous USED node(s) down (ARTIST 0x828E404C..0x828E40AC),
                // then take the first node that is not USED as the new free region.
                liIndex = liCurrentNode + 1;
                while (liIndex <= liNumLinearHeapNodes)
                {
                    if (lpLinearHeapNodes[liIndex].muStatus == LinearHeapNode::KU_STATUS_USED)
                    {
                        AddRelocateRequest(static_cast<u16>(liIndex), luNextAddress);
                        luNextAddress += lpLinearHeapNodes[liIndex].muSize;
                        ++liIndex;
                    }
                    else
                    {
                        liCurrentNode = liIndex;
                        luRemainingFreeSpace += lpLinearHeapNodes[liIndex].muSize;
                        break;
                    }
                }
            }
        }

        return true;
    }

    // -------- RunPoolDefragmentation --------
    // Hand the staged relocation plan to the pool, executing it through the latched ScratchPool. Tail
    // call to Pool::BeginDefragmentation(mpScratchPool, requests, sources, num, memType) on mpPool.
    void IntelliFragPoolModuleState::RunPoolDefragmentation(RelocateRequest* lpRequests,
                                                            RelocateSource* lpSources,
                                                            u32 luNum, s32 liMemType)
    {
        GetPool()->BeginDefragmentation(mpScratchPool, lpRequests, lpSources, luNum, liMemType);
    }

    // -------- Update --------
    // Poll the intellifrag step machine once (driven by PoolModule::UpdateIntelliFrag). Dispatch on
    // meState by NUMERIC value exactly as the console does:
    //   IDLE(0):                nothing to do -> SUCCESS.
    //   START_DEFRAGMENTING(1): while the pool still holds a resource in purgatory (a defrag pass
    //                           may not start until purgatory is empty) stay PEND; once clear, scan
    //                           the three per-memtype batch-alloc results -- the first that reports
    //                           NEED_DEFRAG kicks off BeginDefragment for that memtype (PEND on
    //                           success; on failure fall back to IDLE and escalate to EMERGENCY). If
    //                           none need defrag, return to IDLE and report SUCCESS.
    //   DEFRAGMENTING_HEAP(2):  once the pool's frame latch has cleared (!IsDefragmenting()),
    //                           re-latch and arm the final addressed allocations; return PEND.
    //   >=3 (invalid):          assert tripwire, return ERROR.
    IntelliFragPoolModuleState::EIntelliFragResult IntelliFragPoolModuleState::Update()
    {
        switch (meState)
        {
        default:
            CGS_FAIL_STREAM_AT("Defrag state is invalid\n", CGS_ARTIST_CGSINTELLIFRAGPOOLMODULESTATE_FILE, 152);
            return E_RESULT_ERROR;

        case E_STATE_DEFRAGMENTING_HEAP:
            if (!GetPool()->IsDefragmenting())
            {
                meState = E_STATE_START_DEFRAGMENTING;
                DoFinalAllocations();
            }
            return E_RESULT_PEND;

        case E_STATE_START_DEFRAGMENTING:
            if (GetPool()->GetNumEntriesInPurgatory() != 0)
                return E_RESULT_PEND;

            for (s32 liHeap = 0; liHeap < static_cast<s32>(BasePool::KI_NUM_TYPES); ++liHeap)
            {
                for (s32 liIndex = 0; liIndex < 2; ++liIndex)
                {
                    if (GetAllocationResult(liHeap) == E_BATCHALLOCRESULT_FAIL_NEED_DEFRAG)
                    {
                        meState = E_STATE_DEFRAGMENTING_HEAP;
                        if (BeginDefragment(liHeap))
                            return E_RESULT_PEND;

                        meState = E_STATE_IDLE;
                        if (CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL)
                            *CgsDev::Log::gpDebugPrint << "Intellifrag moving too much data - returning emergency\n";
                        return E_RESULT_EMERGENCY;
                    }
                }
            }
            meState = E_STATE_IDLE;
            // Fall through.

        case E_STATE_IDLE:
            return E_RESULT_SUCCESS;
        }
    }
}
