#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"    // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // AttribSysPackageAllocator::Malloc
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy::FreeWithCensusIf

// AttribSys generic allocation hooks -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//   Attrib::Alloc @ 0x821F0478
//   Attrib::Free  @ 0x82804270

namespace Attrib
{
    // The tagged hook accounts for each request before the package allocation.
    // ARTIST 0x821F0478 does not forward the diagnostic tag to Malloc.
    void* Alloc(size_t lnSize, const char* /*lpcTag*/)
    {
        Attrib::AllocationAccounting(lnSize, true);

        if (lnSize != 0)
            return CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Malloc(lnSize, 0);
        return NULL;
    }

    // ARTIST calls the checked package-allocator accessor out of line here.
#pragma auto_inline(off)
    void Free(void* lpBlock, size_t lnSize, const char* lpcTag)
    {
        const u32 luPreviousCurrent = HashMapTablePolicy::smCensus.muCurrentMemory;
        const u32 luPreviousPeak = HashMapTablePolicy::smCensus.muPeakMemory;
        const u32 luNewCurrent = luPreviousCurrent - static_cast<u32>(lnSize);
        if (luNewCurrent > luPreviousPeak)
        {
            HashMapTablePolicy::smCensus.muCurrentMemory = luNewCurrent;
            HashMapTablePolicy::smCensus.muPeakMemory = luNewCurrent;
        }
        else
            HashMapTablePolicy::smCensus.muCurrentMemory = luNewCurrent;

        if (lpBlock != NULL && lnSize != 0)
            CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(lpBlock, static_cast<s32>(lnSize), lpcTag);
    }
#pragma auto_inline(on)
}
