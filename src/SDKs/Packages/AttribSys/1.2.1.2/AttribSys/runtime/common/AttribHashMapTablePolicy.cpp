#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h"

#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"   // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // AttribSysPackageAllocator::Free

namespace Attrib
{
// ---- static census ---------------------------------------------------------
// The two file-scope byte counters the X360 keeps beside the AttribSys database
// pointer (dword_83011BFC / dword_83011BF8). Zero-initialised at load.
HashMapTablePolicy::Census HashMapTablePolicy::smCensus = { 0, 0 };

// HashMapTablePolicy::Alloc / Free (0x82804690) are header-inline: see AttribHashMapTablePolicy.h.

}
