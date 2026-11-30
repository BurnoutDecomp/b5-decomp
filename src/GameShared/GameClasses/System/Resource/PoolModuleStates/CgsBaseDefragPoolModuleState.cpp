#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsBaseDefragPoolModuleState.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"   // Pool, AllocListSet (GetAllocationResult)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

// includes folded in from the CgsBaseDefragPoolModuleState_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"   // Type::GetCachedCanDefrag
#include "GameShared/GameClasses/Development/Log/CgsLog.h"            // gpDebugPrint / gxMessageFilterFlags

// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// THIS TU (GameShared/.../PoolModuleStates/CgsBaseDefragPoolModuleState.cpp) -- the pure-logic
// spine functions of the shared defrag base state:
//   CgsResource::BaseDefragPoolModuleState::Begin                   @ 0x828DA090
//   CgsResource::BaseDefragPoolModuleState::FindNextFreeNode        @ 0x828DA248
//   CgsResource::BaseDefragPoolModuleState::BuildFinalRelocationData@ 0x828DA2E8
//   CgsResource::BaseDefragPoolModuleState::AddRelocateRequest      @ 0x828D8010
// Each is bodied store-for-store against the X360 asm; members are referenced by name
// (offsets verified in the owning header). The X360 asserts that stream a formatted message
// into the debug buffer (BasePriorityQueue::Clear + StrStream machinery) are expressed through
// CGS_ASSERT, which forwards the message via the same Begin/Fire/End assert sequence.

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsBaseDefragPoolModuleState.cpp".

#define CGS_ARTIST_BASE_DEFRAG_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsBaseDefragPoolModuleState.cpp"
#define CGS_ARTIST_BASE_DEFRAG_HEADER \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\poolmodulestates\\CgsBaseDefragPoolModuleState.h"

namespace CgsResource
{
    // Inlined ARTIST PoolModule::Construct 828FC0B8 for both strategies.
    void BaseDefragPoolModuleState::Construct(PoolModule* lpPoolModule)
    {
        mpPoolModule = lpPoolModule;
        miCurrentMemType = -1;
        mpPool = 0;
        mpAllocListSet = 0;
        mpAddressedAllocRequests = 0;
        mpRelocateRequests = 0;
        mpDistributionEntries = 0;
        mpLinearHeapNodes = 0;
        mpRelocateSources = 0;
        muMaxAddressedAllocRequests = 0;
        muMaxRelocateRequests = 0;
        muMaxDistributionRequests = 0;
        muMaxLinearHeapNodes = 0;
        muMaxRelocateSources = 0;
        miMaxToMove = 0x20000000;
    }

    // -------- Begin @ 0x828DA090 --------
    // Reset the current mem-type to -1, then copy the caller's BaseDefragParams working set
    // into our members (mpPool .. muMaxRelocateSources -- 12 fields, in declaration order),
    // asserting that each of the seven pointers the algorithm needs is non-null.
    void BaseDefragPoolModuleState::Begin(BaseDefragParams* lpParams)
    {
        miCurrentMemType = -1;

        mpPool                      = lpParams->mpPool;                      // result[3] = *a2
        mpAllocListSet              = lpParams->mpAllocListSet;              // result[4] = a2[1]
        mpAddressedAllocRequests    = lpParams->mpAddressedAllocRequests;   // result[5] = a2[2]
        mpRelocateRequests          = lpParams->mpRelocateRequests;         // result[6] = a2[3]
        mpDistributionEntries       = lpParams->mpDistributionEntries;      // result[7] = a2[4]
        mpLinearHeapNodes           = lpParams->mpLinearHeapNodes;          // result[8] = a2[5]
        mpRelocateSources           = lpParams->mpRelocateSources;          // result[9] = a2[6]
        muMaxAddressedAllocRequests = lpParams->muMaxAddressedAllocRequests;// result[10] = a2[7]
        muMaxRelocateRequests       = lpParams->muMaxRelocateRequests;      // result[11] = a2[8]
        muMaxDistributionRequests   = lpParams->muMaxDistributionRequests;  // result[12] = a2[9]
        muMaxLinearHeapNodes        = lpParams->muMaxLinearHeapNodes;       // result[13] = a2[10]
        muMaxRelocateSources        = lpParams->muMaxRelocateSources;       // result[14] = a2[11]

        CGS_ASSERT_AT(mpPool,
            "mpPool", __FILE__, 87 /* ARTIST 0x828DA12C */);                    // :87
        CGS_ASSERT_AT(mpAllocListSet,
            "mpAllocListSet", __FILE__, 88 /* ARTIST 0x828DA154 */);            // :88
        CGS_ASSERT_AT(mpAddressedAllocRequests,
            "mpAddressedAllocRequests", __FILE__, 89 /* ARTIST 0x828DA17C */);  // :89

        CGS_ASSERT_AT(mpRelocateRequests,
            "mpRelocateRequests", __FILE__, 90 /* ARTIST 0x828DA1A4 */);        // :90
        CGS_ASSERT_AT(mpDistributionEntries,
            "mpDistributionEntries", __FILE__, 91 /* ARTIST 0x828DA1CC */);     // :91
        CGS_ASSERT_AT(mpLinearHeapNodes,
            "mpLinearHeapNodes", __FILE__, 92 /* ARTIST 0x828DA1F4 */);         // :92
        CGS_ASSERT_AT(mpRelocateSources,
            "mpRelocateSources", __FILE__, 93 /* ARTIST 0x828DA21C */);         // :93
    }

    // -------- FindNextFreeNode @ 0x828DA248 --------
    // From liStartNode, scan the flattened linear-heap node list for the next FREE node
    // (muStatus == KU_STATUS_FREE, i.e. node+8 == 0). Returns its index, or -1 if the scan
    // reaches the end of the list (muNumLinearHeapNodes entries). The X360 walks the list with
    // a raw 16-byte stride from &node.muStatus; we index by node.
    s32 BaseDefragPoolModuleState::FindNextFreeNode(s32 liStartNode)
    {
        CGS_ASSERT_AT(mpLinearHeapNodes, "mpLinearHeapNodes", CGS_ARTIST_BASE_DEFRAG_FILE, 307);

        // DWARF local liIndex (cpp:309).
        for (s32 liIndex = liStartNode; liIndex < muNumLinearHeapNodes; ++liIndex)
        {
            if (mpLinearHeapNodes[liIndex].muStatus == LinearHeapNode::KU_STATUS_FREE)
            {
                return liIndex;
            }
        }
        return -1;
    }

    // -------- BuildFinalRelocationData @ 0x828DA2E8 --------
    // Walk the muRelocationCount relocate requests; for each, look up the linear-heap node it
    // names, copy that node's (offset,size,owner) into the parallel relocate-source entry and
    // rewrite the request's node field to the node's destination node. Returns the total number
    // of bytes being relocated. Asserts guard the three required arrays, the relocate-source
    // capacity, the node index range, and that each named node is actually USED.
    s32 BaseDefragPoolModuleState::BuildFinalRelocationData()
    {
        CGS_ASSERT_AT(mpRelocateRequests, "mpRelocateRequests", CGS_ARTIST_BASE_DEFRAG_FILE, 337);   // :337
        CGS_ASSERT_AT(mpRelocateSources,  "mpRelocateSources", CGS_ARTIST_BASE_DEFRAG_FILE, 338);    // :338
        CGS_ASSERT_AT(mpLinearHeapNodes,  "mpLinearHeapNodes", CGS_ARTIST_BASE_DEFRAG_FILE, 339);    // :339
        CGS_ASSERT_AT(muRelocationCount < muMaxRelocateSources,
                   "Too many relocation entries to fill out relocate sources array\n", CGS_ARTIST_BASE_DEFRAG_FILE, 340);  // :340

        s32 liTotalSize = 0;                       // v4
        RelocateRequest* lpRequest = mpRelocateRequests;   // v5
        RelocateSource*  lpSource  = mpRelocateSources;    // v7 = mpRelocateSources (+4 -> .muSize)

        for (u32 luIndex = 0; luIndex < muRelocationCount; ++luIndex)
        {
            u32 luNode = lpRequest->muNode;        // v8 = *v5 (u16 node index)
            CGS_ASSERT_AT(luNode < muNumLinearHeapNodes, "Linear node out of range\n", CGS_ARTIST_BASE_DEFRAG_FILE, 357);   // :357

            const LinearHeapNode& lNode = mpLinearHeapNodes[luNode];   // 16 * v8 + mpLinearHeapNodes
            CGS_ASSERT_AT(lNode.muStatus == LinearHeapNode::KU_STATUS_USED,
                       "Can't relocate unused node\n", CGS_ARTIST_BASE_DEFRAG_FILE, 358);                // :358

            lpRequest->muNode      = lNode.muNode;     // *v5 = node+10
            lpSource->mpOwner      = lNode.mpOwner;    // v7[1] = node+12
            lpSource->muSize       = lNode.muSize;     // *v7  = node+4
            liTotalSize           += lNode.muSize;     // v4 += v14
            lpSource->muSourceOffset = lNode.muOffset; // *(v7-1) = node+0

            ++lpRequest;   // v5 += 4 words == one RelocateRequest (8 bytes)
            ++lpSource;    // v7 += 3 words == one RelocateSource (12 bytes)
        }

        return liTotalSize;
    }

    // -------- AddRelocateRequest @ 0x828D8010 --------
    // Append one relocate request (a linear-heap node index + its destination offset) to the
    // mpRelocateRequests array, returning the index it was written at and advancing the count.
    // Asserts the array is not already full (muRelocationCount < muMaxRelocateRequests). The X360
    // walks to the slot with an 8-byte stride (slwi r11,r11,3) from mpRelocateRequests; we index
    // by element. The u16 node is stored at +0 (sthx) and the u32 dest offset at +4 (stw).
    u32 BaseDefragPoolModuleState::AddRelocateRequest(u16 luNode, u32 luDestOffset)
    {
        CGS_ASSERT_STREAM_AT(muRelocationCount < muMaxRelocateRequests, "Out of relocation space\n",
                             CGS_ARTIST_BASE_DEFRAG_HEADER, 205);

        mpRelocateRequests[muRelocationCount].muNode = luNode;
        mpRelocateRequests[muRelocationCount].muDestOffset = luDestOffset;

        u32 luIndex = muRelocationCount;       // result = *(a1+0x40)
        muRelocationCount = luIndex + 1;       // *(a1+0x40) = result + 1
        return luIndex;
    }

    // -------- trivial accessors --------
    // Header-inline on the console; given out-of-line homes here.
    Pool* BaseDefragPoolModuleState::GetPool()
    {
        return mpPool;
    }

    void BaseDefragPoolModuleState::SetMaxToMove(s32 liMaxToMove)
    {
        miMaxToMove = liMaxToMove;
    }

    EBatchAllocResult BaseDefragPoolModuleState::GetAllocationResult(s32 liIndex)
    {
        CGS_ASSERT(mpAllocListSet, "mpAllocListSet");
        return mpAllocListSet->maeAllocRequestResults[liIndex];
    }

    // FLAG (link stub): the base RunDefragAlgorithm / RunPoolDefragmentation are declared
    // virtual but have no X360 base body -- the IntelliFrag / EmergencyFrag subclass
    // overrides carry the real strategy. Stubbed so the base vtable links; the base
    // implementations are never selected at runtime (the concrete states always override).
    bool BaseDefragPoolModuleState::RunDefragAlgorithm(AllocListSet*, LinearHeapNode*, s32, s32)
    {
        return false;
    }

    void BaseDefragPoolModuleState::RunPoolDefragmentation(RelocateRequest*, RelocateSource*, u32, s32)
    {
    }
}

// ============================================================================
// FOLDED FROM CgsBaseDefragPoolModuleState_wG_11.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ===========================================================================
// Partfile: the remaining out-of-line members of CgsResource::BaseDefragPoolModuleState
// -- BeginDefragment, DoFinalAllocations and AddAddressedAllocRequest.
// ===========================================================================

namespace CgsResource
{
    // -------- AddAddressedAllocRequest --------
    // ARTIST 828D7F08: r4=size, r5=offset, r6=owner; assert capacity, append,
    // and return the old count. The original diagnostic is at 820F81C0.
    u32 BaseDefragPoolModuleState::AddAddressedAllocRequest(u32 luSize, u32 luOffset, void* lpOwner)
    {
        CGS_ASSERT_STREAM_AT(muAddressedAllocCount < muMaxAddressedAllocRequests,
                             "Out of addressed alloc space\n", CGS_ARTIST_BASE_DEFRAG_HEADER, 183);

        mpAddressedAllocRequests[muAddressedAllocCount].muSize = luSize;
        mpAddressedAllocRequests[muAddressedAllocCount].muOffset = luOffset;
        mpAddressedAllocRequests[muAddressedAllocCount].mpOwner = lpOwner;

        const u32 luIndex = muAddressedAllocCount;
        muAddressedAllocCount = luIndex + 1;
        return luIndex;
    }

    // -------- BeginDefragment --------
    // Kick off a defragmentation pass for one memory type: flatten the heap into the linear-node
    // list, validate the used nodes, let the concrete strategy build the plan, then refuse
    // (false) if the plan costs more than miMaxToMove -- that refusal escalates IntelliFrag to
    // EmergencyFrag.
    bool BaseDefragPoolModuleState::BeginDefragment(s32 liMemType)
    {
        CGS_ASSERT_AT(mpPool, "mpPool", CGS_ARTIST_BASE_DEFRAG_FILE, 125);
        CGS_ASSERT_AT(mpAllocListSet, "mpAllocListSet", CGS_ARTIST_BASE_DEFRAG_FILE, 126);
        CGS_ASSERT_AT(mpAddressedAllocRequests, "mpAddressedAllocRequests", CGS_ARTIST_BASE_DEFRAG_FILE, 127);
        CGS_ASSERT_AT(mpRelocateRequests, "mpRelocateRequests", CGS_ARTIST_BASE_DEFRAG_FILE, 128);
        CGS_ASSERT_AT(mpDistributionEntries, "mpDistributionEntries", CGS_ARTIST_BASE_DEFRAG_FILE, 129);
        CGS_ASSERT_AT(mpLinearHeapNodes, "mpLinearHeapNodes", CGS_ARTIST_BASE_DEFRAG_FILE, 130);
        CGS_ASSERT_AT(mpRelocateSources, "mpRelocateSources", CGS_ARTIST_BASE_DEFRAG_FILE, 131);

        miCurrentMemType = liMemType;

        if (!mpPool->GetAllowDefragmentation())   // pool +0x1C4 -- defrag not enabled for this pool
        {
            return true;
        }

        muAddressedAllocCount = 0;
        muRelocationCount     = 0;
        muNumLinearHeapNodes  = mpPool->GenerateLinearHeap(miCurrentMemType, mpLinearHeapNodes,
                                                           static_cast<u16>(muMaxLinearHeapNodes));
        if (muNumLinearHeapNodes <= 1)
        {
            return true;   // a single node is either an empty or an unfragmented heap
        }

        // Validate the live blocks the plan is allowed to move.
        for (s32 liNode = 0; liNode < muNumLinearHeapNodes; ++liNode)
        {
            const LinearHeapNode& lNode = mpLinearHeapNodes[liNode];
            if (lNode.muStatus != LinearHeapNode::KU_STATUS_USED)
            {
                continue;
            }

            // The heap node's owner word is the pool slot index, stored as an opaque owner by
            // Pool::AllocateMemoryForResource.
            const s32 liEntryIndex = static_cast<s32>(reinterpret_cast<uintptr_t>(lNode.mpOwner));
            Entry* lpEntry = mpPool->GetResource(liEntryIndex, false, 2);
            CGS_ASSERT_STREAM_AT(lpEntry, "Entry index " << liEntryIndex << " for node "
                                 << liNode << " not found\n",
                                 CGS_ARTIST_BASE_DEFRAG_FILE, 202);
            CGS_ASSERT_STREAM_AT(lpEntry->mpResourceType->GetCachedCanDefrag(),
                                 "Entry " << liEntryIndex << " can not be defragmented\n",
                                 CGS_ARTIST_BASE_DEFRAG_FILE, 203);
        }

        CGS_ASSERT_STREAM_AT(mpAllocListSet->manAllocRequestCounts[miCurrentMemType] <= muMaxAddressedAllocRequests,
                             "Too many allocation requests\n", CGS_ARTIST_BASE_DEFRAG_FILE, 209);

        // Virtual: the concrete strategy builds the relocate/addressed-alloc plan.
        if (!RunDefragAlgorithm(mpAllocListSet, mpLinearHeapNodes,
                                static_cast<s32>(muNumLinearHeapNodes), miCurrentMemType))
        {
            return true;
        }

        if (BuildFinalRelocationData() > miMaxToMove)
        {
            return false;   // too much data to shift in one pass -- caller escalates
        }

        const u32 luRelocationCount = muRelocationCount;
        if (luRelocationCount != 0)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "Begin defragmentation of memory type " << liMemType
                                           << " with relocation count of " << luRelocationCount << "\n";
            }
            RunPoolDefragmentation(mpRelocateRequests, mpRelocateSources, muRelocationCount, miCurrentMemType);
        }
        else if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "No relocations required so not doing defragment of memory type "
                                      << liMemType << "\n";
        }
        return true;
    }

    // -------- DoFinalAllocations --------
    // Re-run the batch allocation for the current memory type on the compacted heap (at the
    // planned offsets if the pass staged addressed requests) and record the result back into
    // the caller's AllocListSet.
    bool BaseDefragPoolModuleState::DoFinalAllocations()
    {
        if (muAddressedAllocCount > 0)
        {
            mpAllocListSet->maeAllocRequestResults[miCurrentMemType] =
                mpPool->ExecuteBatchAddressedAllocation(miCurrentMemType,
                                                        mpAddressedAllocRequests,
                                                        mpAllocListSet->mapAllocResults[miCurrentMemType],
                                                        mpAllocListSet->manAllocRequestCounts[miCurrentMemType],
                                                        false);
            CGS_ASSERT_STREAM_AT(mpAllocListSet->maeAllocRequestResults[miCurrentMemType] == E_BATCHALLOCRESULT_SUCCESS,
                                 "Failed to allocate even after defragmentation (MemType=" << miCurrentMemType << ")!\n",
                                 CGS_ARTIST_BASE_DEFRAG_FILE, 263);
        }
        else
        {
            mpAllocListSet->maeAllocRequestResults[miCurrentMemType] =
                mpPool->ExecuteBatchAllocation(mpAllocListSet, miCurrentMemType);
            CGS_ASSERT_STREAM_AT(mpAllocListSet->maeAllocRequestResults[miCurrentMemType] == E_BATCHALLOCRESULT_SUCCESS,
                                 "Failed to allocate even after defragmentation (MemType=" << miCurrentMemType << ")!\n",
                                 CGS_ARTIST_BASE_DEFRAG_FILE, 273);
        }
        return true;
    }

}
