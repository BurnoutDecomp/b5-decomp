#pragma once

// SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h
//
// AttribSys database container storage and the EASTL package allocator bridge.
// DecFIGS EASTL/list.h:185 and :259 attest the list's typed owner and layout.

#include "types.hpp"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"
namespace eastl
{
    // ARTIST 0x828091A8 and 0x82809228 allocate 12-byte pointer nodes through Malloc.
    // Keep node geometry constant so the XDK only emits the selected allocation path.
    template <size_t Alignment, size_t Offset>
    inline void* allocate_memory(CgsAttribSys::AttribSysPackageAllocator&, size_t lnSize)
    {
        CgsAttribSys::AttribSysPackageAllocator* lpAllocator =
            CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator();
        if (Alignment <= CgsAttribSys::AttribSysPackageAllocator::KI_DEFAULT_ALIGNMENT)
        {
            return lpAllocator->Malloc(lnSize, 0);
        }
        return lpAllocator->MallocAligned(lnSize, Alignment, Offset, 0);
    }
}

#include "SDKs/EATech/include/EASTL/list.h"

namespace eastl
{
    // ARTIST 0x82803F18 and 0x82803FC8 inline both allocator guards and
    // byte accounting in the owning DoFreeNode methods.
    template <>
    __forceinline void free_memory(CgsAttribSys::AttribSysPackageAllocator&, void* lpMemory, size_t lnSize)
    {
        CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(lpMemory, lnSize);
    }
}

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

// eastl::vector control block: mpBegin @ +0, mpEnd @ +4, mpCapacityEnd @ +8 (three 4-byte
// pointers), attested by the reserve lwz/stw at 0(r31)/4(r31)/8(r31).
struct AttribVectorBase
{
    void** mpBegin;        // +0x00
    void** mpEnd;          // +0x04
    void** mpCapacityEnd;  // +0x08
};

AttribVectorBase* AttribVectorReserve(AttribVectorBase* lpVector,     // reserve    @ 0x8280C258
                                      unsigned int luCapacity);

// --- cross-TU vector helpers (bodied in their own AttribSys vector TUs; declared-only) ---
void*             AttribVectorAllocate(AttribVectorBase* lpVector, unsigned int luCount); // DoAllocate @ 0x8280C288
AttribVectorBase* AttribVectorFree(AttribVectorBase* lpVector, s32 liOldCapacityElems);   // DoFree     @ 0x82805348
} // namespace Attrib
