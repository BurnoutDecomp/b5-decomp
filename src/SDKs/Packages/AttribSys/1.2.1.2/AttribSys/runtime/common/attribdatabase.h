#pragma once

// SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h
//
// AttribSys database container storage and the EASTL package allocator bridge.
// DecFIGS EASTL/list.h:185 and :259 attest the list's typed owner and layout.

#include "types.hpp"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"
#include "SDKs/EATech/include/EASTL/list.h"

namespace Attrib
{
class Class;
struct Collection;

typedef eastl::list<const Collection*, CgsAttribSys::AttribSysPackageAllocator> CollectionList;
typedef eastl::list<const Class*, CgsAttribSys::AttribSysPackageAllocator> ClassList;

CGS_STATIC_ASSERT(sizeof(eastl::ListNode<const Class*>) == 12, "ARTIST list node size");
CGS_STATIC_ASSERT(offsetof(eastl::ListNode<const Class*>, mValue) == 8, "ARTIST list node value offset");
CGS_STATIC_ASSERT(sizeof(CollectionList) == 32, "ARTIST collection list size");
CGS_STATIC_ASSERT(sizeof(ClassList) == 32, "ARTIST class list size");

} // namespace Attrib
