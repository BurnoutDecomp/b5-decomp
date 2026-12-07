#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"    // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // AttribSysPackageAllocator::Malloc
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy::FreeWithCensusIf

// AttribSys generic allocation hooks -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//   Attrib::Alloc @ 0x821F0478
//   Attrib::Free  @ 0x82804270 (defined in common/attribsupport.cpp, a member of ARTIST's AttribSys unity with AllocationAccounting)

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
}
