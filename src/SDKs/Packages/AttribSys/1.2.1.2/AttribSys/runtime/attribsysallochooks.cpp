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

    // @ 0x82804270 -- the AttribSys library's generic deallocation hook. Decrement the
    // shared live-byte census (dword_83011BFC == HashMapTablePolicy::smCurrentMemory) by
    // lnSize, refresh the high-water mark (dword_83011BF8 == smPeakMemory) against the
    // post-decrement total, then -- only when both the block and the size are non-zero --
    // hand the block back to the AttribSys package allocator. This is byte-for-byte the
    // census-and-free sequence of HashMapTablePolicy::FreeWithCensusIf, so it is delegated
    // there to keep the census statics defined exactly once.
    void* Free(void* lpBlock, size_t lnSize, const char* lpcTag)
    {
        return Attrib::HashMapTablePolicy::FreeWithCensusIf(lpBlock, lnSize, lpcTag);
    }
}
