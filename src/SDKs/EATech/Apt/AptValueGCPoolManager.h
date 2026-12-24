#pragma once

// ===========================================================================
// EATech Apt -- AptValueGC_PoolManager.
//
// The DOGMA pool allocator specialized for garbage-collected AptValue objects:
// it adds AptValueGC_MemItem allocate/free bookkeeping (the high-bit "is
// allocated" flag) and a live-object walk (GetFirst/GetNext) used by AptGC.
//
// SHAPE: derives from DOGMA_PoolManager (the IDA name + the ctor forwarding
// confirm the is-a relationship). No reference/DWARF body exists; everything is
// reconstructed store-for-store from the X360 ARTIST.XEX pseudocode:
//     AptValueGC_PoolManager::AptValueGC_PoolManager     @ 0x82ADBEF8
//     AptValueGC_PoolManager::StaticInitialize           @ 0x82ADB7E0
//     AptValueGC_PoolManager::DeallocateAptValueGC       @ 0x82AE57D8
//     AptValueGC_PoolManager::GetFirstAptValue           @ 0x82AE0DF8
//     AptValueGC_PoolManager::GetNextAptValue            @ 0x82AE0BE0
//     AptValueGC_PoolManager::`scalar deleting destructor'@ 0x82AE3858
//
// CONFIGURATION STATICS (X360 .data, set by StaticInitialize, read by the
// ctor / allocate path). These are this allocator's tuning, computed once from
// the per-VFT object-size table:
//   gAptValueGCSizeOffset   (byte_8324D804) -- AptValueGC_MemItem size-word
//                                              offset; 4 on X360 (== sizeof void*).
//   gAptValueGCMinItemSize  (byte_8324D805) -- min AptValue object size.
//   gAptValueGCStoreSizeFlag(byte_8324D806) -- bStoreFreeBlockSize seed (0).
//   gAptValueGCMaxItemSize  (dword_8324E2A4)-- max AptValue object size.
// The per-VFT object size table is initialized in AptGlobals.cpp from ARTIST.
//
// This is vendor/SDK code reconstructed beside its DOGMA base. Per
// CXX_NAMING_CONVENTIONS.md the EA SDK identifiers are kept verbatim.
// ===========================================================================

#include "types.hpp"

#include "SDKs/EATech/Apt/DogmaAllocator.h"        // DOGMA_PoolManager
#include "SDKs/EATech/Apt/AptValueGCAllocator.h"    // AptValueGC_MemItem
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"  // AptVFT_NumVFTs

// ---------------------------------------------------------------------------
// Allocator tuning statics (X360 .data globals). Defined in
// AptValueGCPoolManager.cpp; populated by StaticInitialize().
// ---------------------------------------------------------------------------
extern uint8_t  gAptValueGCSizeOffset;    // byte_8324D804
extern uint8_t  gAptValueGCMinItemSize;   // byte_8324D805
extern uint8_t  gAptValueGCStoreSizeFlag; // byte_8324D806
extern uint32_t gAptValueGCMaxItemSize;   // dword_8324E2A4

// ---------------------------------------------------------------------------
// ARTIST's one-byte allocation strides, starting at 0x82144A18.
// StaticInitialize scans entries [1, AptVFT_NumVFTs) for pool limits.
// The live-item cursor also uses this table to step over allocated values.
extern const uint8_t AptValueSizesByVType[AptVFT_NumVFTs];

class AptValueGC_PoolManager : public DOGMA_PoolManager
{
public:
    // ctor @ 0x82ADBEF8 -- forwards to DOGMA_PoolManager with the tuning
    // statics; mainPoolSize / overflowPoolSize are passed by the caller.
    AptValueGC_PoolManager(size_t mainPoolSizeBytes, size_t overflowPoolSizeBytes);

    // StaticInitialize @ 0x82ADB7E0 -- compute the tuning statics from the
    // per-VFT object-size table. Run once at Apt allocator init.
    static void StaticInitialize();

    // ARTIST 0x82AE6088 and the sibling class allocations use the same
    // sequence: allocate from DOGMA, then mark the item's allocation bit.
    void* AllocateAptValueGC(size_t nAllocatedSize)
    {
        void* pItem = Allocate(nAllocatedSize);
        static_cast<AptValueGC_MemItem*>(pItem)->SetIsAllocated(gAptValueGCSizeOffset, true);
        return pItem;
    }

    // DeallocateAptValueGC @ 0x82AE57D8 -- DOGMA free, then on success clear
    // the AptValueGC_MemItem allocated flag.
    void DeallocateAptValueGC(void* pItem, size_t nAllocatedSize);

    // GetFirstAptValue @ 0x82AE0DF8 -- first live (allocated) AptValue in the
    // pools, or null.
    AptValue* GetFirstAptValue();

    // GetNextAptValue @ 0x82AE0BE0 -- next live AptValue after pCurrent (steps
    // by the current item's size), or the first outside-allocation, or null.
    AptValue* GetNextAptValue(AptValue* pCurrent);

    // GetAllAllocatedAptValues @ 0x82AE0EB8 -- every live value, in a block from the host allocator
    // (mnItemsAllocated entries, the unused ones null); ReleaseAllocatedAptValuesArray gives it back.
    AptValue** GetAllAllocatedAptValues();
    void ReleaseAllocatedAptValuesArray(AptValue** ppValues, int32_t nCount)
    {
        if (ppValues)
            DOGMA_FreeSized(ppValues, sizeof(AptValue*) * nCount);
    }
};
