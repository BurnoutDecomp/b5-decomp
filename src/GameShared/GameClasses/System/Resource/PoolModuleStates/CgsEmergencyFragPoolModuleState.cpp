#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsEmergencyFragPoolModuleState.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"  // Pool::BeginEmergencyDefragmentation / GetHeapAlignment, AllocListSet
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"           // gpDebugPrint / gxMessageFilterFlags
#define CGS_ARTIST_CGSEMERGENCYFRAGPOOLMODULESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsEmergencyFragPoolModuleState.cpp"
// The emergency defragmentation strategy: Begin / RunDefragAlgorithm / RunPoolDefragmentation /
// Update. Members are referenced by name (offsets in the owning header). Base private state
// (mpPool) is reached through the base's public GetPool() / GetHeapAlignment accessor rather than
// a raw cross-object offset.

namespace CgsResource
{
    // Inlined ARTIST PoolModule::Construct 828FC0B8. Begin sets the countdown.
    void EmergencyFragPoolModuleState::Construct(PoolModule* lpPoolModule)
    {
        BaseDefragPoolModuleState::Construct(lpPoolModule);
        meState = E_STATE_IDLE;
        mpRelocator = 0;
        mpRelocationParams = 0;
    }

    // -------- Begin --------
    // Run the base Begin first (it copies the working set + null-asserts the pointers), then assert
    // we are currently idle, arm the step machine and latch the Relocator plus its parameter block
    // for the pass. A filtered debug print announces it.
    void EmergencyFragPoolModuleState::Begin(EmergencyFragParams* lpParams)
    {
        BaseDefragPoolModuleState::Begin(lpParams);

        CGS_ASSERT_STREAM_AT(meState == E_STATE_IDLE, "Can not defrag unless in idle state\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsEmergencyFragPoolModuleState.cpp", 64);

        meState            = E_STATE_START_DEFRAGMENTING;
        miCountdown        = 2;                             // the arm-up countdown, a literal
        mpRelocator        = lpParams->mpRelocator;
        mpRelocationParams = lpParams->mpRelocationParams;

        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "Running emergency defragment\n";   // (*gpDebugPrint)[1]("...")
        }
    }

    // -------- RunDefragAlgorithm --------
    // Pack every live block down toward the first free node. Find the first free node; if there is
    // none, bail (false). Otherwise walk the nodes after it (up to liLastNode): each USED node gets a
    // relocate request to the running destination offset, which then advances by that node's size.
    // Finally, for the addressed-alloc requests of memory pool liMemType, emit one
    // AddAddressedAllocRequest per request at the (alignment-rounded) running offset. Returns true.
    bool EmergencyFragPoolModuleState::RunDefragAlgorithm(AllocListSet* lpAllocListSet,
                                                          LinearHeapNode* lpLinearHeapNodes,
                                                          s32 liNumLinearHeapNodes, s32 liMemType)
    {
        // DWARF CgsEmergencyFragPoolModuleState.cpp:187..:194 (locals liIndex, luNextAddress, liFirstFreeNode,
        // luNumAllocRequests, luCurrentAllocRequest, luHeapAlignment, luSize, lpRequests), in that order.
        s32 liIndex;
        u32 luNextAddress;
        s32 liFirstFreeNode;
        u32 luNumAllocRequests;
        u32 luCurrentAllocRequest;
        u32 luHeapAlignment;
        u32 luSize;
        AllocRequest* lpRequests;

        CGS_ASSERT_AT(GetPool(), "GetPool()", CGS_ARTIST_CGSEMERGENCYFRAGPOOLMODULESTATE_FILE, 185);

        liFirstFreeNode = FindNextFreeNode(0);
        if (liFirstFreeNode == -1)
        {
            return false;
        }

        // Pack the USED nodes after the free node down into it.
        luNextAddress = lpLinearHeapNodes[liFirstFreeNode].muOffset;
        for (liIndex = liFirstFreeNode + 1; liIndex <= liNumLinearHeapNodes; ++liIndex)
        {
            if (lpLinearHeapNodes[liIndex].muStatus == LinearHeapNode::KU_STATUS_USED)
            {
                AddRelocateRequest(static_cast<u16>(liIndex), luNextAddress);
                luNextAddress += lpLinearHeapNodes[liIndex].muSize;
            }
        }

        // Stage the freed-up addressed allocations for this memory pool at the packed tail.
        luNumAllocRequests = lpAllocListSet->manAllocRequestCounts[liMemType];
        lpRequests = lpAllocListSet->mapAllocRequests[liMemType];
        luHeapAlignment = GetPool()->GetHeapAlignment(liMemType);

        for (luCurrentAllocRequest = 0; luCurrentAllocRequest < luNumAllocRequests; ++luCurrentAllocRequest)
        {
            luSize = (lpRequests[luCurrentAllocRequest].muSize + luHeapAlignment - 1) & ~(luHeapAlignment - 1);
            AddAddressedAllocRequest(luSize, luNextAddress, lpRequests[luCurrentAllocRequest].mpOwner);
            luNextAddress += luSize;
        }

        return true;
    }

    // -------- RunPoolDefragmentation --------
    // Hand the staged relocation plan to the pool, executing it through the latched Relocator.
    void EmergencyFragPoolModuleState::RunPoolDefragmentation(RelocateRequest* lpRequests,
                                                              RelocateSource* lpSources,
                                                              u32 luNum, s32 liMemType)
    {
        GetPool()->BeginEmergencyDefragmentation(mpRelocator, mpRelocationParams,
                                                 lpRequests, lpSources, luNum, liMemType);
    }

    // Wait for the prepare countdown and empty purgatory before starting a heap pass.
    EmergencyFragPoolModuleState::EEmergencyFragResult EmergencyFragPoolModuleState::Update()
    {
        switch (meState)
        {
        case E_STATE_IDLE:
            return E_RESULT_SUCCESS;
        case E_STATE_START_DEFRAGMENTING:
            if (miCountdown > 0)
            {
                --miCountdown;
                return E_RESULT_PEND;
            }
            if (GetPool()->GetNumEntriesInPurgatory() != 0)
                return E_RESULT_PEND;
            for (s32 liMemType = 0; liMemType < 3; ++liMemType)
            {
                // ARTIST tests each allocation result twice before advancing the memory type.
                for (s32 liCheck = 0; liCheck < 2; ++liCheck)
                {
                    if (GetAllocationResult(liMemType) == E_BATCHALLOCRESULT_FAIL_NEED_DEFRAG)
                    {
                        meState = E_STATE_DEFRAGMENTING_HEAP;
                        return BeginDefragment(liMemType) ? E_RESULT_PEND : E_RESULT_EMERGENCY;
                    }
                }
            }
            meState = E_STATE_IDLE;
            return E_RESULT_SUCCESS;
        case E_STATE_DEFRAGMENTING_HEAP:
            if (!GetPool()->IsDefragmenting())
            {
                meState = E_STATE_START_DEFRAGMENTING;
                DoFinalAllocations();
            }
            return E_RESULT_PEND;
        default:
            CGS_FAIL_STREAM_AT("Defrag state is invalid\n", CGS_ARTIST_CGSEMERGENCYFRAGPOOLMODULESTATE_FILE, 158);
            return E_RESULT_ERROR;
        }
    }
}
