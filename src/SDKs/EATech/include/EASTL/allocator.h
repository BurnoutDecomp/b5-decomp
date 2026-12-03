#pragma once

// SDKs/EATech/include/EASTL/allocator.h
//
// Burnout's EASTL 0.99.00 routes every container allocation through the AttribSys EASTL
// allocator. DecFIGS EASTL/allocator.h:115 declares the entry point as
// allocate_memory<CgsAttribSys::AttribSysPackageAllocator>(AttribSysPackageAllocator&,
// unsigned int, unsigned int, unsigned int): a template on the allocator type taking the
// size, alignment and alignment offset at run time (the reference EASTL 0.99 allocator.h:115
// has the same form; its containers pass their kAlignment / kAlignmentOffset constants).

#include <stddef.h>
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"

namespace eastl
{
    template <typename Allocator>
    void* allocate_memory(Allocator& lrAllocator, size_t lnSize, size_t lnAlignment, size_t lnAlignmentOffset)
    {
        if (lnAlignment <= 8)
            return CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->Malloc(lnSize, 0);
        return CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->MallocAligned(
            lnSize, lnAlignment, lnAlignmentOffset, 0);
    }
}
