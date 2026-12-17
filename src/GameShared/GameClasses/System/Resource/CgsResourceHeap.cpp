#include "GameShared/GameClasses/System/Resource/CgsResourceHeap.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"   // overhead allocator
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"           // CGS_ASSERT

#include <ppcintrinsics.h>
#include <string.h>
#include "types.hpp"   // uintptr_t (heap-memory alignment check)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // the node-exhaustion boot gate

#define CGS_ARTIST_RESOURCE_HEAP_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceHeap.cpp"

// CgsResource::Heap method bodies, decompiled from the X360 ARTIST IDA (addresses noted).
// Built up incrementally: Prepare (setup) first; the live allocator (Reprepare/GetNewNode/
// Malloc/Free + FindFreeNode* + the HeapEntry size/status packing) follows. Methods not yet
// bodied are declared-only in the header (the per-TU gate is cl /c).

namespace CgsResource
{


































    // Reset to an unprepared, empty state (the X360 Construct Init's both index-lists).
    void Heap::Construct()
    {
        // ARTIST inlines this into Pool::Construct's three-heap loop (0x828ED0AC..0x828ED10C): every field of the
        // 0x40-byte heap is stored, the two lists' head/tail slots as 0xFFFF.
        mUnusedNodes.Init(0, 0);
        mUsedNodes.Init(0, 0);
        mpNodes = 0;
        mbPrepared = false;
        miNumNodes = 0;
        mpcDebugName = 0;
        muTotalSize = 0;
        mbTracingEnabled = false;
        miAllocationNumber = 0;
        mbUpdated = false;
        muAmountFree = 0;
        muLargestFree = 0;
        mbNeedToRecalcLargestFree = false;
        muHeapAlignment = 0;
        mpcAddress = 0;
    }


























    // 0x82901AB0 - one-time setup: validate alignment + node count, allocate the node-struct
    // array from the overhead allocator, record the managed region, then Reprepare() (which
    // builds the free-node chain and the initial whole-heap free block).
    bool Heap::Prepare(u32 luMaxNodes, CgsMemory::LinearMalloc* lpOverheadAllocator, void* lpHeapMemory,
                       u32 luHeapMemorySize, u32 luHeapAlignment, const char* lpcDebugName)
    {
        if (mbPrepared)
            return true;

        mbPrepared = true;


        CGS_ASSERT_AT((luHeapMemorySize % luHeapAlignment) == 0,
                      "(luHeapMemorySize % luHeapAlignment) == 0", CGS_ARTIST_RESOURCE_HEAP_FILE, 94);
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpHeapMemory) % luHeapAlignment) == 0,
                      "(reinterpret_cast<int>(lpHeapMemory) % luHeapAlignment) == 0",
                      CGS_ARTIST_RESOURCE_HEAP_FILE, 95);
        CGS_ASSERT_AT(luMaxNodes < 0xFFFF, "luMaxNodes < 0xFFFF", CGS_ARTIST_RESOURCE_HEAP_FILE, 96);

        // X360 hardcodes 16 bytes/node; the x64 HeapEntryNode is wider, so size by sizeof.
        mpNodes            = static_cast<HeapEntryNode*>(lpOverheadAllocator->Malloc(sizeof(HeapEntryNode) * luMaxNodes));
        miNumNodes         = static_cast<s32>(luMaxNodes);
        mpcDebugName       = lpcDebugName;
        muTotalSize        = luHeapMemorySize;
        mbTracingEnabled   = true;    // stb 1,0x3E @0x82901B9C (PS3 0xCCA510 agrees)
        miAllocationNumber = 0;
        mbUpdated          = false;   // stb 0,0x3F @0x82901BA4
        muHeapAlignment    = luHeapAlignment;
        mpcAddress         = static_cast<char*>(lpHeapMemory);

        Reprepare();
        return true;
    }













    // 0x828FD6A8 - (re)build the lists: mUnusedNodes becomes the whole node array as a free
    // chain; mUsedNodes starts holding a single free block that spans the entire heap.
    bool Heap::Reprepare()
    {
        if (!mbPrepared)
            return true;

        mUnusedNodes.Init(mpNodes, static_cast<u16>(miNumNodes));
        mUsedNodes.Init(mpNodes, 0);

        muAmountFree              = muTotalSize;
        muLargestFree             = muTotalSize;
        mbNeedToRecalcLargestFree = false;

        HeapEntryNode* lpNode = GetNewNode(mpcAddress, static_cast<s32>(muTotalSize), false, 0, 0);
        mUsedNodes.AddTail(lpNode);
        return true;
    }



















    // Assert. Undo Prepare: once prepared, every allocation must have been returned (the
    // used list is back to the single whole-heap free block); both lists are emptied over the
    // node array, which stays owned by the overhead allocator.
    bool Heap::Release()
    {
        if (mbPrepared)
        {
            mbPrepared = false;
            CGS_ASSERT_AT(mUsedNodes.CountElements() == 1, "mUsedNodes.CountElements() == 1",
                          CGS_ARTIST_RESOURCE_HEAP_FILE, 174);
            mUsedNodes.Init(mpNodes, 0);
            mUnusedNodes.Init(mpNodes, 0);
        }
        return true;
    }
























    // 0x828F4568 - recycle a node struct from the free-node pool (mUnusedNodes) and fill its
    // HeapEntry. The debug name limit is checked after the unused node is removed.
    Heap::HeapEntryNode* Heap::GetNewNode(void* lpAddress, s32 liSize, bool lbAllocated, const char* lpcDebugName, void* lpOwner)
    {


        CGS_ASSERT_AT(!mUnusedNodes.IsEmpty(), "!mUnusedNodes.IsEmpty()", CGS_ARTIST_RESOURCE_HEAP_FILE, 211);

        HeapEntryNode* lpNode = mUnusedNodes.RemoveHead();
        CGS_ASSERT_AT(!lpcDebugName || strlen(lpcDebugName) < 31,
                      "!lpcDebugName || (strlen(lpcDebugName) < 31)", CGS_ARTIST_RESOURCE_HEAP_FILE, 215);

        HeapEntry* lpEntry = lpNode->GetData();
        lpEntry->SetAddress(static_cast<char*>(lpAddress));
        lpEntry->SetSize(static_cast<u32>(liSize));
        lpEntry->SetAllocated(lbAllocated);
        lpEntry->SetOwner(lpOwner);
        return lpNode;
    }















    // ---- node recycling & the free-list search ------------------------------------

    // 0x828F46D8 - return a node struct to the free-node pool (the caller has already
    // unlinked it from mUsedNodes). Despite the name it ADDS to mUnusedNodes.
    void Heap::RemoveNode(HeapEntryNode* lpNode)
    {
        mUnusedNodes.AddTail(lpNode);
    }
















    // ---- allocate / free ----------------------------------------------------------

    // 0x828F4808 - carve luSize from a free block. Pick the block via the find-node policy
    // (fixed address / best-fit / top / bottom), place the allocation at the top or bottom of
    // it, then fix the address-ordered list: insert the new allocated node, shrink (or drop)
    // the chosen free block, and add a free node for any remainder.
    void* Heap::Malloc(u32 luSize, const char* lpcDebugName, void* lpOwner, u16 luStartIndex,
                       u16* lpuFoundIndex, bool lbBestFit, bool lbAllocateFromTop, void* lpAddress)
    {




        CGS_ASSERT_AT(reinterpret_cast<uintptr_t>(lpOwner) != 0xFFFFFFFFu, "reinterpret_cast<uintptr_t>(lpOwner) != 0xFFFFFFFF", CGS_ARTIST_RESOURCE_HEAP_FILE, 274);

        if (luSize == 0)
            luSize = 1;
        const u32 luAlignedSize = (muHeapAlignment + luSize - 1) & ~(muHeapAlignment - 1);

        // FromBottom searches backward from the tail; the rest search forward from the head.
        const bool lbFromBottom = (lpAddress == 0 && !lbBestFit && !lbAllocateFromTop);
        HeapEntryNode* lpStartNode;
        if (luStartIndex == 0xFFFF)
            lpStartNode = lbFromBottom ? mUsedNodes.GetTail() : mUsedNodes.GetHead();
        else
            lpStartNode = &mpNodes[luStartIndex];

        HeapEntryNode* lpFreeNode;
        if (lpAddress)               lpFreeNode = FindFreeNodeContainingAddress(lpStartNode, luAlignedSize, lpAddress);
        else if (lbBestFit)          lpFreeNode = FindFreeNodeBestFit(lpStartNode, luAlignedSize);
        else if (!lbAllocateFromTop) lpFreeNode = FindFreeNodeFromBottom(lpStartNode, luAlignedSize);
        else                         lpFreeNode = FindFreeNodeFromTop(lpStartNode, luAlignedSize);

        if (lpFreeNode == 0)
            return 0;

        HeapEntry*  lpFreeEntry = lpFreeNode->GetData();
        char* const lpcFreeAddr = lpFreeEntry->GetAddress();
        const u32   luFreeSize  = lpFreeEntry->GetSize();

        char* lpcAllocAddr;
        if (lpAddress)            lpcAllocAddr = static_cast<char*>(lpAddress);
        else if (lbAllocateFromTop) lpcAllocAddr = lpcFreeAddr;
        else                        lpcAllocAddr = lpcFreeAddr + luFreeSize - luAlignedSize;

        muAmountFree -= luAlignedSize;
        if (luFreeSize == muLargestFree)
            mbNeedToRecalcLargestFree = true;

        // The allocated node, inserted into the address-ordered list right after the block.
        HeapEntryNode* lpAllocNode = GetNewNode(lpcAllocAddr, static_cast<s32>(luAlignedSize), true, lpcDebugName, lpOwner);
        if (lpuFoundIndex)
            *lpuFoundIndex = mUsedNodes.GetNodeOffset(lpAllocNode);
        mUsedNodes.AddAfter(lpFreeNode, lpAllocNode);

        // Shrink the chosen block to the space before the allocation; drop it if nothing left.
        const u32 luBeforeSize = static_cast<u32>(lpcAllocAddr - lpcFreeAddr);
        const u32 luAfterSize  = luFreeSize - luBeforeSize - luAlignedSize;
        lpFreeEntry->SetSize(luBeforeSize);
        if (luBeforeSize == 0)
        {
            mUsedNodes.RemoveNode(lpFreeNode);
            RemoveNode(lpFreeNode);
        }

        // A free node for the space after the allocation, if any.
        if (luAfterSize != 0)
        {
            HeapEntryNode* lpAfterNode = GetNewNode(lpcAllocAddr + luAlignedSize, static_cast<s32>(luAfterSize), false, 0, 0);
            mUsedNodes.AddAfter(lpAllocNode, lpAfterNode);
        }

        ++miAllocationNumber;
        mbUpdated = true;
        CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpcAllocAddr) % muHeapAlignment) == 0, "((int)lpcAddress % muHeapAlignment) == 0", CGS_ARTIST_RESOURCE_HEAP_FILE, 471);
        return lpcAllocAddr;
    }













































































































































































































































































































    // ARTIST828ECAE8. Only a dirty cache walks the used-node list; empty
    // heaps still clear the dirty bit and cache a largest-free size of zero.
    int Heap::GetLargestFreeBlock()
    {
        if (mbNeedToRecalcLargestFree)
        {
            int32_t liLargestFree = 0;   // DWARF cpp:645; GetSize() is u32, so the compare is unsigned (cmplw)
            for (HeapEntryNode* lpNode = mUsedNodes.GetHead(); lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
            {
                if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() > liLargestFree)
                    liLargestFree = lpNode->GetData()->GetSize();
            }
            muLargestFree = liLargestFree;
            mbNeedToRecalcLargestFree = false;
        }
        return static_cast<int>(muLargestFree);
    }
















































































































































































































































































    // ARTIST828ECB78. This is free-node count / allocated-node count,
    // with no division when there are at most one free nodes. The original
    // permits an infinite result when multiple free nodes have no allocated node.
    float Heap::GetFragmentationLevel()
    {
        u32 luFreeNodes = 0;
        u32 luAllocatedNodes = 0;
        HeapEntryNode* lpNode = mUsedNodes.GetHead();
        while (lpNode)
        {
            if (lpNode->GetData()->IsAllocated())
                ++luAllocatedNodes;
            else
                ++luFreeNodes;
            lpNode = mUsedNodes.GetNext(lpNode);
        }
        if (luFreeNodes <= 1u)
            return 0.0f;
        return static_cast<f32>(luFreeNodes) / static_cast<f32>(luAllocatedNodes);
    }




















    // Carve one block per request in order. Top- and bottom-allocated requests keep
    // SEPARATE running start-node indices, so each policy resumes its search where it left off
    // instead of walking the list from the head every time. The first failed Malloc stops the
    // batch; on failure the already-carved blocks are handed back when lbFreeOnFailure, and the
    // return distinguishes "the bytes exist but are fragmented" (the defragmenter's cue) from
    // "the heap is simply too small".
    EBatchAllocResult Heap::ExecuteBatchAllocation(AllocRequest* lpRequests, AllocResult* lpResults,
                                                   u32 luNumRequests, bool lbFreeOnFailure)
    {
        // DWARF locals: luRequest (cpp:979), luBottomIndex / luTopIndex (980/981), each the start
        // index of its side's search and the found index Malloc writes back (ARTIST passes r25 and
        // &0x60(r1) for the top side, r26 and &0x62(r1) for the bottom, @0x828F5418/0x828F5444).
        u32 luRequest;
        u16 luBottomIndex = HeapEntryList::KI_LIST_INVALID;
        u16 luTopIndex    = HeapEntryList::KI_LIST_INVALID;

        for (luRequest = 0; luRequest < luNumRequests; luRequest++)
        {
            if (lpRequests[luRequest].mbAllocateTop)
            {
                lpResults[luRequest].mpData = Malloc(lpRequests[luRequest].muSize, "", lpRequests[luRequest].mpOwner,
                                                     luTopIndex, &luTopIndex, false, true, 0);
                if (lpResults[luRequest].mpData == 0)
                    break;
                lpResults[luRequest].muIndex = luTopIndex;
            }
            else
            {
                lpResults[luRequest].mpData = Malloc(lpRequests[luRequest].muSize, "", lpRequests[luRequest].mpOwner,
                                                     luBottomIndex, &luBottomIndex, false, false, 0);
                if (lpResults[luRequest].mpData == 0)
                    break;
                lpResults[luRequest].muIndex = luBottomIndex;
            }
        }

        if (luRequest == luNumRequests)
            return E_BATCHALLOCRESULT_SUCCESS;

        if (lbFreeOnFailure)
        {
            for (u16 luFreeIndex = 0; luFreeIndex < luRequest; luFreeIndex++)   // DWARF cpp:1072
                Free(lpResults[luFreeIndex].muIndex);
        }

        // Would the whole batch have fitted in the free bytes? If so the heap is fragmented.
        u32 luSizeNeeded = CalculateRequiredSizeForAllocList(lpRequests, luNumRequests);   // DWARF cpp:1080
        return (muAmountFree >= luSizeNeeded) ? E_BATCHALLOCRESULT_FAIL_NEED_DEFRAG
                                              : E_BATCHALLOCRESULT_FAIL_NO_ROOM;
    }







































































    // The addressed sibling: every request names the byte offset it must land at, so
    // each Malloc is handed a fixed address (and no running start index -- the search always
    // begins at the list head). Same failure accounting as the free-placement batch above.
    EBatchAllocResult Heap::ExecuteBatchAddressedAllocation(AllocRequestAddressed* lpRequests, AllocResult* lpResults,
                                                            u32 luNumRequests, bool lbFreeOnFailure)
    {
        // DWARF locals: luRequest (cpp:1104), luBottomIndex / luTopIndex (1105/1106). Every request
        // allocates from the top at its own address; the top index is the next search's start and
        // the found index Malloc writes back (ARTIST li r7,-1 / &0x60(r1) @0x828F5538, lhz r7 after).
        u32 luRequest;
        u16 luBottomIndex = HeapEntryList::KI_LIST_INVALID;
        u16 luTopIndex    = HeapEntryList::KI_LIST_INVALID;

        for (luRequest = 0; luRequest < luNumRequests; luRequest++)
        {
            lpResults[luRequest].mpData = Malloc(lpRequests[luRequest].muSize, "", lpRequests[luRequest].mpOwner,
                                                 luTopIndex, &luTopIndex, false, true,
                                                 mpcAddress + lpRequests[luRequest].muOffset);
            if (lpResults[luRequest].mpData == 0)
                break;
            lpResults[luRequest].muIndex = luTopIndex;
        }

        if (luRequest == luNumRequests)
            return E_BATCHALLOCRESULT_SUCCESS;

        if (lbFreeOnFailure)
        {
            for (u16 luFreeIndex = 0; luFreeIndex < luRequest; luFreeIndex++)   // DWARF cpp:1166
                Free(lpResults[luFreeIndex].muIndex);
        }

        u32 luSizeNeeded = CalculateRequiredSizeForAllocList(lpRequests, luNumRequests);   // DWARF cpp:1174
        return (muAmountFree >= luSizeNeeded) ? E_BATCHALLOCRESULT_FAIL_NEED_DEFRAG
                                              : E_BATCHALLOCRESULT_FAIL_NO_ROOM;
    }





























































































    // Flatten the live address-ordered node list into the caller's array: one
    // (offset, size, status, node index, owner) record per node in mUsedNodes, in list order.
    // The console does NOT clamp to luMaxLength -- the caller sizes the array from its own
    // muMaxLinearHeapNodes -- so the parameter is unused here too.
    u16 Heap::GenerateLinearHeap(LinearHeapNode* lpInputLinearHeap, u16 /*luMaxLength*/)
    {
        CGS_ASSERT_STREAM_AT(lpInputLinearHeap != 0, "No linear heap passed in\n", CGS_ARTIST_RESOURCE_HEAP_FILE, 1235);

        const s32 liTotalUsedNodes = mUsedNodes.CountElements();
        LinearHeapNode* lpLinearHeap = lpInputLinearHeap;
        const s32 liNum4Batches = liTotalUsedNodes >> 2;
        s32 liNumRemaining = liTotalUsedNodes - liNum4Batches * 4;
        HeapEntryNode* lpNode = mUsedNodes.GetHead();
        for (s32 liIndex = 0; liIndex < liNum4Batches; ++liIndex)
        {
            // The pool module provides 128-byte-aligned storage with a padded tail.
            __dcbz128(128, lpLinearHeap);
            HeapEntryNode* lpNode0 = lpNode;
            HeapEntryNode* lpNode1 = mUsedNodes.GetNext(lpNode0);
            HeapEntryNode* lpNode2 = mUsedNodes.GetNext(lpNode1);
            HeapEntryNode* lpNode3 = mUsedNodes.GetNext(lpNode2);
            const HeapEntry* lpEntry0 = lpNode0->GetData();
            const HeapEntry* lpEntry1 = lpNode1->GetData();
            const HeapEntry* lpEntry2 = lpNode2->GetData();
            const HeapEntry* lpEntry3 = lpNode3->GetData();

            lpLinearHeap[0].mpOwner = lpEntry0->GetOwner();
            lpLinearHeap[0].muSize = lpEntry0->GetSize();
            lpLinearHeap[0].muOffset = static_cast<u32>(lpEntry0->GetAddress() - mpcAddress);
            lpLinearHeap[0].muNode = static_cast<u16>(lpNode0 - mpNodes);
            lpLinearHeap[0].muStatus = static_cast<u16>(lpEntry0->IsAllocated() ? LinearHeapNode::KU_STATUS_USED
                                                                  : LinearHeapNode::KU_STATUS_FREE);

            lpLinearHeap[1].mpOwner = lpEntry1->GetOwner();
            lpLinearHeap[1].muSize = lpEntry1->GetSize();
            lpLinearHeap[1].muOffset = static_cast<u32>(lpEntry1->GetAddress() - mpcAddress);
            lpLinearHeap[1].muNode = static_cast<u16>(lpNode1 - mpNodes);
            lpLinearHeap[1].muStatus = static_cast<u16>(lpEntry1->IsAllocated() ? LinearHeapNode::KU_STATUS_USED
                                                                  : LinearHeapNode::KU_STATUS_FREE);

            lpLinearHeap[2].mpOwner = lpEntry2->GetOwner();
            lpLinearHeap[2].muSize = lpEntry2->GetSize();
            lpLinearHeap[2].muOffset = static_cast<u32>(lpEntry2->GetAddress() - mpcAddress);
            lpLinearHeap[2].muNode = static_cast<u16>(lpNode2 - mpNodes);
            lpLinearHeap[2].muStatus = static_cast<u16>(lpEntry2->IsAllocated() ? LinearHeapNode::KU_STATUS_USED
                                                                  : LinearHeapNode::KU_STATUS_FREE);

            lpLinearHeap[3].mpOwner = lpEntry3->GetOwner();
            lpLinearHeap[3].muSize = lpEntry3->GetSize();
            lpLinearHeap[3].muOffset = static_cast<u32>(lpEntry3->GetAddress() - mpcAddress);
            lpLinearHeap[3].muNode = static_cast<u16>(lpNode3 - mpNodes);
            lpLinearHeap[3].muStatus = static_cast<u16>(lpEntry3->IsAllocated() ? LinearHeapNode::KU_STATUS_USED
                                                                  : LinearHeapNode::KU_STATUS_FREE);

            lpNode = mUsedNodes.GetNext(lpNode3);
            lpLinearHeap += 4;
        }

        if (liNumRemaining > 0)
        {
            u32 luRemaining = static_cast<u32>(liNumRemaining);
            do
            {
                const HeapEntry* lpEntry = lpNode->GetData();
                lpLinearHeap[0].mpOwner = lpEntry->GetOwner();
                lpLinearHeap[0].muSize = lpEntry->GetSize();
                lpLinearHeap[0].muOffset = static_cast<u32>(lpEntry->GetAddress() - mpcAddress);
                lpLinearHeap[0].muNode = static_cast<u16>(lpNode - mpNodes);
                lpLinearHeap[0].muStatus = static_cast<u16>(lpEntry->IsAllocated() ? LinearHeapNode::KU_STATUS_USED
                                                                      : LinearHeapNode::KU_STATUS_FREE);
                lpNode = mUsedNodes.GetNext(lpNode);
                ++lpLinearHeap;
            } while (--luRemaining);
        }
        return static_cast<u16>(liTotalUsedNodes);
    }





























































































    // Re-seat every relocated block in the heap's own bookkeeping. The bytes are NOT copied here
    // -- the pool's ScratchPool / Relocator pass moves those; this only rewires nodes, and it does
    // so in two passes so that a block's destination may overlap a block that has not moved yet:
    //   pass 1: lift each request's entry into a spare node taken from the unused pool, held on a
    //           temporary chain, and free the block it came from (which coalesces into the hole);
    //   pass 2: pop that chain in order and re-allocate each entry at its destination address,
    //           then hand the temporary node back to the unused pool.
    // Each request is rewritten in place with the node index its block now lives in.
    void Heap::ExecuteBatchRelocation(RelocateRequest* lpRelocateRequests, u32 luNumRequests)
    {
        // The temporary chain links nodes of the SAME node array, and starts empty.
        HeapEntryList lTempNodes;
        lTempNodes.Init(mpNodes, 0);

        for (u32 luRequest = 0; luRequest < luNumRequests; ++luRequest)
        {
            HeapEntryNode* lpTemp = mUnusedNodes.RemoveHead();
            CGS_ASSERT_STREAM_AT(lpTemp != 0, "Unable to get a free node to use for temporary storage - maybe need more?\n", CGS_ARTIST_RESOURCE_HEAP_FILE, 1373);

            const u16 luNode = lpRelocateRequests[luRequest].muNode;
            lpTemp->SetData(mpNodes[luNode].GetData());
            Free(luNode);
            lTempNodes.AddTail(lpTemp);
        }

        u16 luFoundIndex = 0xFFFF;
        for (u32 luRequest = 0; luRequest < luNumRequests; ++luRequest)
        {
            HeapEntryNode* lpTemp = lTempNodes.RemoveHead();
            CGS_ASSERT_STREAM_AT(lpTemp != 0, "Ran out of temp nodes before finishing request processing\n", CGS_ARTIST_RESOURCE_HEAP_FILE, 1393);

            RelocateRequest& lRequest     = lpRelocateRequests[luRequest];
            char*            lpcDestination = mpcAddress + lRequest.muDestOffset;

            void* lpMoved = Malloc(lpTemp->GetData()->GetSize(), "", lpTemp->GetData()->GetOwner(),
                                   0xFFFF, &luFoundIndex, false, true, lpcDestination);
            CGS_ASSERT_STREAM_AT(static_cast<char*>(lpMoved) == lpcDestination, "Failed to allocate to fixed address\n", CGS_ARTIST_RESOURCE_HEAP_FILE, 1409);
            (void)lpMoved;

            lRequest.muNode = luFoundIndex;
            RemoveNode(lpTemp);
        }
    }










































    // 828ECF90: include both allocated and free blocks in the used-node count.
    void Heap::GetNodeUsageStatistics(s32* lpUsedNodes, s32* lpUnusedNodes,
        s32* lpAllocatedNodes, s32* lpFreeNodes, s32* lpAllocatedBytes,
        s32* lpFreeBytes, s32* lpLargestFree)
    {
        s32 liNumUsed = 0;
        s32 liNumAllocated = 0;
        s32 liNumFree = 0;
        s32 liTotalAllocated = 0;
        s32 liTotalFree = 0;
        *lpUnusedNodes = mUnusedNodes.CountElements();
        s32 liLargest = 0;
        for (HeapEntryNode* lpNode = mUsedNodes.GetHead(); lpNode; lpNode = mUsedNodes.GetNext(lpNode))
        {
            ++liNumUsed;
            const HeapEntry* lpEntry = lpNode->GetData();
            if (lpEntry->IsAllocated())
            {
                ++liNumAllocated;
                liTotalAllocated += static_cast<s32>(lpEntry->GetSize());
            }
            else
            {
                ++liNumFree;
                liTotalFree += static_cast<s32>(lpEntry->GetSize());
                const s32 liSize = static_cast<s32>(lpEntry->GetSize());
                liLargest = liLargest > liSize ? liLargest : liSize;
            }
        }
        *lpUsedNodes = liNumUsed;
        *lpAllocatedNodes = liNumAllocated;
        *lpFreeNodes = liNumFree;
        *lpAllocatedBytes = liTotalAllocated;
        *lpFreeBytes = liTotalFree;
        *lpLargestFree = liLargest;
    }


    // ---- HeapEntry: muSize packs the allocation status in bits 28-30 (mask 0x70000000) and
    // the block size in the rest (mask 0x8FFFFFFF == KU_MAX_SIZE). ---------------------------

    bool HeapEntry::Contains(char* lpcAddress) const
    {
        return lpcAddress >= mpAddress && lpcAddress < mpAddress + GetSize();
    }


    bool HeapEntry::IsFree() const      { return (muSize & 0x70000000u) == 0; }

    bool HeapEntry::IsAllocated() const { return (muSize & 0x70000000u) != 0; }


    // Top-allocated blocks start at mpAddress; bottom-allocated blocks place their luSize-byte
    // payload at the end of the block (matching Heap::Malloc's address computation).
    char* HeapEntry::GetAddress(bool lbAllocatedFromTop, u32 luSize) const
    {
        return lbAllocatedFromTop ? mpAddress : (mpAddress + GetSize() - luSize);
    }


    void* HeapEntry::GetOwner() const { return mpOwner; }

    u32   HeapEntry::GetSize() const  { return muSize & KU_MAX_SIZE; }


    void HeapEntry::SetAllocated(bool lbAllocated)
    {
        if (lbAllocated) muSize |= 0x70000000u;
        else             muSize &= KU_MAX_SIZE;   // clear the status bits, keep the size
    }


    void HeapEntry::SetAddress(char* lpcAddress) { mpAddress = lpcAddress; }

    void HeapEntry::SetOwner(void* lpOwner)      { mpOwner = lpOwner; }


    void HeapEntry::SetSize(u32 luSize)
    {
        CGS_ASSERT_STREAM_AT(luSize <= KU_MAX_SIZE, "Size can not be larger than 0x8FFFFFFF - last bit is used as flag!\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceHeap.h", 621);   // CgsResourceHeap.h:621
        muSize = (muSize & 0x70000000u) | luSize;   // preserve status, replace size
    }


    char* HeapEntry::GetAddress() const { return mpAddress; }


    // 0x828EB548 - first free block (>= luSize) walking forward (ascending address) from
    // lpStartNode, wrapping once through the head.
    Heap::HeapEntryNode* Heap::FindFreeNodeFromTop(HeapEntryNode* lpStartNode, u32 luSize)
    {
        for (HeapEntryNode* lpNode = lpStartNode; lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
            if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() >= luSize)
                return lpNode;
        for (HeapEntryNode* lpNode = mUsedNodes.GetHead(); lpNode != lpStartNode && lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
            if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() >= luSize)
                return lpNode;
        return 0;
    }


    // 0x828EB618 - first free block (>= luSize) walking backward (descending address) from
    // lpStartNode, wrapping once through the tail.
    Heap::HeapEntryNode* Heap::FindFreeNodeFromBottom(HeapEntryNode* lpStartNode, u32 luSize)
    {
        for (HeapEntryNode* lpNode = lpStartNode; lpNode != 0; lpNode = mUsedNodes.GetPrev(lpNode))
            if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() >= luSize)
                return lpNode;
        for (HeapEntryNode* lpNode = mUsedNodes.GetTail(); lpNode != lpStartNode && lpNode != 0; lpNode = mUsedNodes.GetPrev(lpNode))
            if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() >= luSize)
                return lpNode;
        return 0;
    }


    // 0x828EB430 - the free block (>= luSize) with the least leftover, scanning the whole
    // list circularly from lpStartNode.
    Heap::HeapEntryNode* Heap::FindFreeNodeBestFit(HeapEntryNode* lpStartNode, u32 luSize)
    {
        HeapEntryNode* lpBest = 0;
        for (HeapEntryNode* lpNode = lpStartNode; lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
        {
            HeapEntry* lpEntry = lpNode->GetData();
            if (lpEntry->IsFree() && lpEntry->GetSize() >= luSize &&
                (lpBest == 0 || (lpBest->GetData()->GetSize() - luSize) > (lpEntry->GetSize() - luSize)))
                lpBest = lpNode;
        }
        for (HeapEntryNode* lpNode = mUsedNodes.GetHead(); lpNode != lpStartNode && lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
        {
            HeapEntry* lpEntry = lpNode->GetData();
            if (lpEntry->IsFree() && lpEntry->GetSize() >= luSize &&
                (lpBest == 0 || (lpBest->GetData()->GetSize() - luSize) > (lpEntry->GetSize() - luSize)))
                lpBest = lpNode;
        }
        return lpBest;
    }


    // The free block (>= luSize) that CONTAINS lpAddress, walking forward from lpStartNode and
    // wrapping once through the head -- the FindFreeNodeFromTop walk with an extra containment
    // test. This is the policy an addressed allocation uses: the caller has already decided which
    // byte offset the block must land at.
    Heap::HeapEntryNode* Heap::FindFreeNodeContainingAddress(HeapEntryNode* lpStartNode, u32 luSize, void* lpAddress)
    {
        char* lpcAddress = static_cast<char*>(lpAddress);

        for (HeapEntryNode* lpNode = lpStartNode; lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
            if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() >= luSize
                && lpNode->GetData()->Contains(lpcAddress))
                return lpNode;
        for (HeapEntryNode* lpNode = mUsedNodes.GetHead(); lpNode != lpStartNode && lpNode != 0; lpNode = mUsedNodes.GetNext(lpNode))
            if (lpNode->GetData()->IsFree() && lpNode->GetData()->GetSize() >= luSize
                && lpNode->GetData()->Contains(lpcAddress))
                return lpNode;
        return 0;
    }


    // 0x828F4F80 - free the block at node luNodeIndex, coalescing with a free lower-address
    // neighbour (extend backward) and/or a free higher-address neighbour (extend forward).
    void Heap::Free(u16 luNodeIndex)
    {
        HeapEntryNode* lpNode  = &mpNodes[luNodeIndex];
        HeapEntry*     lpEntry = lpNode->GetData();
        CGS_ASSERT_AT(lpEntry->IsAllocated(), "lpNode->GetData()->IsAllocated()", CGS_ARTIST_RESOURCE_HEAP_FILE, 531);                                       // :531
        CGS_ASSERT_AT(reinterpret_cast<uintptr_t>(lpEntry->GetOwner()) != 0xFFFFFFFFu, "reinterpret_cast<uintptr_t>(lpNode->GetData()->GetOwner()) != 0xFFFFFFFF", CGS_ARTIST_RESOURCE_HEAP_FILE, 532);   // :532

        const u32 luFreedSize = lpEntry->GetSize();
        lpEntry->SetAllocated(false);

        HeapEntryNode* lpPrev = mUsedNodes.GetPrev(lpNode);
        if (lpPrev != 0 && lpPrev->GetData()->IsFree())
        {
            lpEntry->SetAddress(lpEntry->GetAddress() - lpPrev->GetData()->GetSize());
            lpEntry->SetSize(lpPrev->GetData()->GetSize() + lpEntry->GetSize());
            mUsedNodes.RemoveNode(lpPrev);
            RemoveNode(lpPrev);
        }

        HeapEntryNode* lpNext = mUsedNodes.GetNext(lpNode);
        if (lpNext != 0 && lpNext->GetData()->IsFree())
        {
            lpEntry->SetSize(lpNext->GetData()->GetSize() + lpEntry->GetSize());
            mUsedNodes.RemoveNode(lpNext);
            RemoveNode(lpNext);
        }

        muAmountFree += luFreedSize;
        if (lpEntry->GetSize() > muLargestFree)
            muLargestFree = lpEntry->GetSize();
    }


    // ARTIST 828FD918 (export hole): resolve the exact block address and free its node.
    // Used by partial-allocation cleanup and by the live-update replacement path.
    void Heap::Free(void* lpPtr)
    {
        mbUpdated = true;
        CGS_ASSERT_AT(reinterpret_cast<uintptr_t>(lpPtr) % muHeapAlignment == 0,
                      "((int)lpcAddress % muHeapAlignment) == 0",
                      CGS_ARTIST_RESOURCE_HEAP_FILE, 497);
        for (HeapEntryNode* lpNode = mUsedNodes.GetHead(); lpNode; lpNode = mUsedNodes.GetNext(lpNode))
        {
            if (lpNode->GetData()->GetAddress() == lpPtr)
            {
                Free(static_cast<u16>(lpNode - mpNodes));
                break;
            }
        }
    }


    s32 Heap::GetMaxNodes() const { return miNumNodes; }


    u32 Heap::GetHeapAlignment() const { return muHeapAlignment; }
}

#undef CGS_ARTIST_RESOURCE_HEAP_FILE

