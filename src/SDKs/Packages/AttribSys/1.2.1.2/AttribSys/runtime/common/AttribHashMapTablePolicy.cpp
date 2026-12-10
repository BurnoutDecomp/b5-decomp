#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h"

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"   // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // AttribSysPackageAllocator::Free

namespace Attrib
{
// The census counters are DWARF's file-scope gPeakMemory / gCurrMemory of attribsupport.cpp:9 / :10 (see there).

// HashMapTablePolicy::Alloc / Free (0x82804690) are header-inline: see AttribHashMapTablePolicy.h.

}
