// ===========================================================================
// EATech Apt -- AptValueGC_PoolManager method bodies.
//
// Reconstructed store-for-store from the X360 ARTIST.XEX pseudocode/asm:
//     ctor                       @ 0x82ADBEF8
//     StaticInitialize           @ 0x82ADB7E0
//     DeallocateAptValueGC       @ 0x82AE57D8
//     GetFirstAptValue           @ 0x82AE0DF8
//     GetNextAptValue            @ 0x82AE0BE0
//     `scalar deleting destructor'@ 0x82AE3858  (synthesized by the compiler
//                                                from ~base + operator delete;
//                                                not hand-written here)
// See AptValueGCPoolManager.h for the layout / statics derivation.
// ===========================================================================

#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"

// ---- the reconstructed AptValue class set (per-VFT size-table generation:
//      GC code uses the shared Apt value declarations) ----
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"
#include "SDKs/EATech/include/Apt/AptValue/AptNone.h"
#include "SDKs/EATech/include/Apt/AptValue/AptRegister.h"
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"
#include "SDKs/EATech/include/Apt/AptValue/AptLookup.h"
#include "SDKs/EATech/include/Apt/AptValue/AptExtern.h"
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"
#include "SDKs/EATech/include/Apt/AptFrameStack.h"
#include "SDKs/EATech/include/Apt/AptCIH.h"
#include "SDKs/EATech/include/Apt/AptCIHNone.h"
#include "SDKs/EATech/include/Apt/AptSound.h"
#include "SDKs/EATech/include/Apt/AptArray.h"
#include "SDKs/EATech/include/Apt/AptMathObj.h"
#include "SDKs/EATech/include/Apt/AptKey.h"
#include "SDKs/EATech/include/Apt/AptGlobal.h"
#include "SDKs/EATech/include/Apt/AptScriptColour.h"
#include "SDKs/EATech/include/Apt/AptObject.h"
#include "SDKs/EATech/include/Apt/AptPrototype.h"
#include "SDKs/EATech/include/Apt/AptDate.h"
#include "SDKs/EATech/include/Apt/AptMovieClip.h"
#include "SDKs/EATech/include/Apt/AptXmlNode.h"
#include "SDKs/EATech/include/Apt/AptXml.h"
#include "SDKs/EATech/include/Apt/AptTextFormat.h"
#include "SDKs/EATech/include/Apt/AptGlobalExtensionObject.h"
#include "SDKs/EATech/include/Apt/AptStage.h"
#include "SDKs/EATech/include/Apt/AptError.h"
#include "SDKs/EATech/include/Apt/AptScriptFunction1.h"
#include "SDKs/EATech/include/Apt/AptScriptFunction2.h"
#include "SDKs/EATech/include/Apt/AptScriptFunctionByteCodeBlock.h"

// ---------------------------------------------------------------------------
// Allocator tuning statics (X360 .data). Zero-init; StaticInitialize() sets
// the live values. byte_8324D804 ends up 4 (== sizeof(void*) on X360), which
// selects the AptValueGC_MemItem "Type1" layout (size word at offset +4).
// ---------------------------------------------------------------------------
uint8_t  gAptValueGCSizeOffset    = 0;   // byte_8324D804
uint8_t  gAptValueGCMinItemSize   = 0;   // byte_8324D805
uint8_t  gAptValueGCStoreSizeFlag = 0;   // byte_8324D806
uint32_t gAptValueGCMaxItemSize   = 0;   // dword_8324E2A4

// ---------------------------------------------------------------------------
// ctor @ 0x82ADBEF8
//
// Forwards to DOGMA_PoolManager(mainPool, overflowPool, minSize=D805,
// maxSize=E2A4, nOffNext=D806, bStoreFreeBlockSize=1, nOffSize=D804,
// bTrackOutside=1). The literal `1`s are the asm's li r3,1 (var_19 store) and
// li r9,1.
// ---------------------------------------------------------------------------
AptValueGC_PoolManager::AptValueGC_PoolManager(size_t mainPoolSizeBytes,
                                               size_t overflowPoolSizeBytes)
    : DOGMA_PoolManager(mainPoolSizeBytes,
                        overflowPoolSizeBytes,
                        gAptValueGCMinItemSize,    // byte_8324D805
                        gAptValueGCMaxItemSize,    // dword_8324E2A4
                        gAptValueGCStoreSizeFlag,  // byte_8324D806 (nOffNext)
                        true,                      // bStoreFreeBlockSize = 1
                        gAptValueGCSizeOffset,     // byte_8324D804 (nOffSize)
                        true)                      // bTrackOutside = 1
{
}

// ---------------------------------------------------------------------------
// StaticInitialize @ 0x82ADB7E0: configure the native size-word offset and
// scan the original 38-entry value-size table for pool limits.
// ---------------------------------------------------------------------------
// The XDK size path reproduces the compact min/max scan at 0x82ADB7E0.
#if defined(_XBOX) && defined(_MSC_VER)
#endif
void AptValueGC_PoolManager::StaticInitialize()
{
    gAptValueGCStoreSizeFlag = 0;
    gAptValueGCSizeOffset = 4;   // ARTIST byte_8324D804

    uint32_t nMax = 0;
    uint32_t nMin = 1000000;
    for (int i = 1; i < AptVFT_NumVFTs; ++i)
    {
        uint32_t nSize = AptValueSizesByVType[i];
        if (nSize > nMax)
            nMax = nSize;
        if (nSize < nMin)
            nMin = nSize;
    }

    gAptValueGCMaxItemSize = nMax;
    gAptValueGCMinItemSize = (uint8_t)nMin;
}

#if defined(_XBOX) && defined(_MSC_VER)
#endif

// ---------------------------------------------------------------------------
// DeallocateAptValueGC @ 0x82AE57D8
//
// r31 = pItem. DOGMA Deallocate; on success clear the MemItem allocated flag.
// ---------------------------------------------------------------------------
// ARTIST 0x82AE57F0 uses a record-form test of the native free result.
#if defined(_XBOX) && defined(_MSC_VER)
#endif
void AptValueGC_PoolManager::DeallocateAptValueGC(void* pItem, size_t nAllocatedSize)
{
    if (Deallocate(pItem, nAllocatedSize))
    {
        static_cast<AptValueGC_MemItem*>(pItem)->SetIsAllocated(gAptValueGCSizeOffset, false);
    }
}

#if defined(_XBOX) && defined(_MSC_VER)
#endif

// ---------------------------------------------------------------------------
// GetFirstAptValue @ 0x82AE0DF8
//
// Walk pools (mpFirstPool -> next ...). Within a pool, step item-by-item from
// GetFirstItem(): the first item whose allocated flag is set is returned (as
// an AptValue*). The step distance is the current item's size; an unallocated
// item with size 0 is impossible here because the loop only advances inside a
// pool's used range. Returns null when no live item exists.
// ---------------------------------------------------------------------------
// The native size path emits the original inline item checks at 0x82AE0DF8.
#if defined(_XBOX) && defined(_MSC_VER)
#endif
AptValue* AptValueGC_PoolManager::GetFirstAptValue()
{
    DOGMA_MemPool* pPool = mpFirstPool;
    do
    {
        AptValueGC_MemItem* pItem = static_cast<AptValueGC_MemItem*>(pPool->GetFirstItem());
        while (pPool->PtrIsInThisPool(pItem))
        {
            if (pItem->IsAllocated(gAptValueGCSizeOffset))
                return reinterpret_cast<AptValue*>(pItem);

            const size_t nItemSize = pItem->GetSize(gAptValueGCSizeOffset);
            pItem = reinterpret_cast<AptValueGC_MemItem*>(reinterpret_cast<uint8_t*>(pItem) + nItemSize);
        }
    }
    while ((pPool = pPool->GetNextPool()) != 0);

    return 0;
}

#if defined(_XBOX) && defined(_MSC_VER)
#endif

// ---------------------------------------------------------------------------
// GetNextAptValue @ 0x82AE0BE0
//
// Find the pool containing pCurrent, step forward to the next allocated item
// (crossing into following pools as needed). When the pool walk is exhausted,
// fall back to the first tracked outside-allocation (if outside tracking is on
// and one exists), returning its user pointer (+8 past the two list links).
// Returns null when nothing follows.
// ---------------------------------------------------------------------------
AptValue* AptValueGC_PoolManager::GetNextAptValue(AptValue* pCurrent)
{
    DOGMA_MemPool* pPool = mpFirstPool;
    do
    {
        if (pPool->PtrIsInThisPool(pCurrent))
            break;
    }
    while ((pPool = pPool->GetNextPool()) != 0);

    if (pPool == 0)
        return static_cast<AptValue*>(GetNextOutsideAllocation(pCurrent));

    // An allocated item's size word is the live AptValue bitfield, so its step comes from the size table;
    // an extension carries its own size at +0x0C (0x82AE0C88).
    AptValueGC_MemItem* pItem = reinterpret_cast<AptValueGC_MemItem*>(pCurrent);
    size_t nItemSize;
    if (pItem->IsAllocated(gAptValueGCSizeOffset))
    {
        if (pCurrent->getVtblIndex() == AptVFT_Extension)
            nItemSize = reinterpret_cast<const uint32_t*>(pCurrent)[3];
        else
            nItemSize = AptValueSizesByVType[pCurrent->getVtblIndex()];
    }
    else
    {
        nItemSize = pItem->GetSize(gAptValueGCSizeOffset);
    }
    pItem = reinterpret_cast<AptValueGC_MemItem*>(reinterpret_cast<uint8_t*>(pItem) + nItemSize);

    if (!pPool->PtrIsInThisPool(pItem))
    {
        pPool = pPool->GetNextPool();
        if (pPool)
            pItem = static_cast<AptValueGC_MemItem*>(pPool->GetFirstItem());
    }

    while (pPool)
    {
        while (pPool->PtrIsInThisPool(pItem))
        {
            if (pItem->IsAllocated(gAptValueGCSizeOffset))
                return reinterpret_cast<AptValue*>(pItem);

            pItem = reinterpret_cast<AptValueGC_MemItem*>(
                reinterpret_cast<uint8_t*>(pItem) + pItem->GetSize(gAptValueGCSizeOffset));
        }
        pPool = pPool->GetNextPool();
        pItem = static_cast<AptValueGC_MemItem*>(pPool->GetFirstItem());
    }

    if (!mbTrackOutsideAllocations)
        return 0;

    return static_cast<AptValue*>(GetFirstOutsideAllocation());
}

// GetAllAllocatedAptValues @ 0x82AE0EB8 -- the walk of GetFirstAptValue / GetNextAptValue in one pass.
AptValue** AptValueGC_PoolManager::GetAllAllocatedAptValues()
{
    AptValue** ppValues = static_cast<AptValue**>(DOGMA_Malloc(sizeof(AptValue*) * mnItemsAllocated));
    memset(ppValues, 0, sizeof(AptValue*) * mnItemsAllocated);

    int nValues = 0;
    DOGMA_MemPool* pPool = mpFirstPool;
    do
    {
        AptValueGC_MemItem* pItem = static_cast<AptValueGC_MemItem*>(pPool->GetFirstItem());
        while (pPool->PtrIsInThisPool(pItem))
        {
            size_t nItemSize;
            if (pItem->IsAllocated(gAptValueGCSizeOffset))
            {
                AptValue* pValue = reinterpret_cast<AptValue*>(pItem);
                ppValues[nValues++] = pValue;
                if (pValue->getVtblIndex() == AptVFT_Extension)
                    nItemSize = reinterpret_cast<const uint32_t*>(pValue)[3];
                else
                    nItemSize = AptValueSizesByVType[pValue->getVtblIndex()];
            }
            else
            {
                nItemSize = pItem->GetSize(gAptValueGCSizeOffset);
            }
            pItem = reinterpret_cast<AptValueGC_MemItem*>(reinterpret_cast<uint8_t*>(pItem) + nItemSize);
        }
    }
    while ((pPool = pPool->GetNextPool()) != 0);

    for (void* pValue = GetFirstOutsideAllocation(); pValue != 0; pValue = GetNextOutsideAllocation(pValue))
        ppValues[nValues++] = static_cast<AptValue*>(pValue);

    return ppValues;
}
