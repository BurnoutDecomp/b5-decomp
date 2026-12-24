// ===========================================================================
// EATech Apt -- AptDefine.cpp: the global value pools + the non-GC array alloc
// helpers.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptDefine.h"
#include "SDKs/EATech/Apt/DogmaAllocator.h"          // DOGMA_PoolManager (Allocate/Deallocate)
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"   // AptValueGC_PoolManager (gpGCPoolManager type)

// The Apt value pools. They are wired to their backing DOGMA pools by the Apt
// runtime startup: AptInit.cpp's AptAllocatorInitialize @0x82ADD118 constructs
// both pool objects (via the host base-alloc hook) and WireAllocatorGlobals
// stores them here. They stay null only across the pre-init window, which the
// allocation-path null guards cover.
DOGMA_PoolManager*      gpNonGCPoolManager = 0;
AptValueGC_PoolManager* gpGCPoolManager    = 0;

// AptNonGCAllocSaveSize / AptNonGCFreeSavedSize -- the non-GC operator new[] path: the size is stored in front of the block,
// because operator delete[] receives only the pointer. ARTIST inlines both and tests neither the pool nor the block
// (0x82AFF6EC..0x82AFF6FC, 0x82AEAABC..0x82AEAACC).
void* AptNonGCAllocSaveSize(size_t nSize)
{
    size_t* pBlock = static_cast<size_t*>(gpNonGCPoolManager->Allocate(nSize + sizeof(size_t)));
    *pBlock = nSize;
    return pBlock + 1;
}

void AptNonGCFreeSavedSize(void* p)
{
    gpNonGCPoolManager->Deallocate(static_cast<size_t*>(p) - 1, static_cast<size_t*>(p)[-1] + sizeof(size_t));
}
