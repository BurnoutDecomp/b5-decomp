#include "SharedClasses/Physics/Props/BrnPropInstanceDataResourceType.h"
#include "SharedClasses/Physics/Props/BrnPhysicsPropZoneData.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the body
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrSubtractBasePtr
#include "types.hpp"

#include <cstddef>   // offsetof (native layout asserts)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnPhysics::Props::PropInstanceDataResourceType::GetSerialisedResourceDescriptor @ 0x8267B0C8
//   BrnPhysics::Props::PropInstanceDataResourceType::FixUp     @ 0x8267F7C8
//   BrnPhysics::Props::PropInstanceDataResourceType::GetTypeID @ 0x82675638
//
// The serialised payload is a native BrnPhysics::Props::PropZoneData (see the
// layout asserts in FixUp below). FixUp relocates its two table pointers
// (maInstances then maCells, null-preserving) and the descriptor sizes the resource from muSizeInBytes plus the
// header -- both by NAMED member access (this handler is a friend of PropZoneData), replacing
// the earlier raw-offset pokes.

namespace BrnPhysics
{
namespace Props
{
    static const uint32_t KU_PROP_INSTANCE_DATA_RESOURCE_TYPE_ID = 65553;

    uint32_t PropInstanceDataResourceType::GetTypeID() const
    {
        return KU_PROP_INSTANCE_DATA_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267B0C8 (store-for-store). The X360 reads
    // PropZoneData::muSizeInBytes (the byte size of everything after the header) and adds the
    // header size:  r9 = *(a3 + 0xC); r11 = r9 + 0x1C  -> entry0 size = muSizeInBytes + 0x1C.
    // entry0 align = 16; entry1..4 = {0,1}.
    CgsResource::ResourceDescriptor
    PropInstanceDataResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const PropZoneData* lpPropZoneData = static_cast<const PropZoneData*>(lpResource);
        const u32 luSizeInBytes = lpPropZoneData->muSizeInBytes;

        CgsResource::ResourceDescriptor lDescriptor(luSizeInBytes + static_cast<u32>(sizeof(PropZoneData)), 16u);   // entry0 {size, 16}; entry1..4 {0,1}
        return lDescriptor;
    }

    // FixDown @ 0x8267F790 (vtable slot 0x820A1904; DWARF .cpp:110, local lpData :112): the inverse of FixUp, in the same order.
    void PropInstanceDataResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        PropZoneData* lpData = static_cast<PropZoneData*>(lpResource);

        if (lpData->maInstances != 0)
            lpData->maInstances = rw::RwPtrSubtractBasePtr(lpData->maInstances, lrResource.GetMemoryResource());

        if (lpData->maCells != 0)
            lpData->maCells = rw::RwPtrSubtractBasePtr(lpData->maCells, lrResource.GetMemoryResource());
    }

    // FixUp @ 0x8267F7C8. Relocate the serialised table offsets by the resource's load base,
    // null-preserving, in the X360 store order (maInstances -- the X360 +8 slot -- first, then
    // maCells at +0). Pointer-sized arithmetic retains the native 32-bit delta.
    void PropInstanceDataResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        // ARTIST FixUp @0x8267F7C8 and descriptor @0x8267B0C8 use the
        // native pointer slots and 0x1C-byte header.
        CGS_STATIC_ASSERT((offsetof(PropZoneData, maCells) == 0x0), "PropZoneData::maCells @0x0");
        CGS_STATIC_ASSERT((offsetof(PropZoneData, muNumCells) == 0x4), "PropZoneData::muNumCells @0x4");
        CGS_STATIC_ASSERT((offsetof(PropZoneData, maInstances) == 0x8), "PropZoneData::maInstances @0x8");
        CGS_STATIC_ASSERT((offsetof(PropZoneData, muSizeInBytes) == 0xC), "PropZoneData::muSizeInBytes @0xC");
        CGS_STATIC_ASSERT((offsetof(PropZoneData, muNumberOfInstances) == 0x10), "PropZoneData::muNumberOfInstances @0x10");
        CGS_STATIC_ASSERT((offsetof(PropZoneData, muNumberOfProps) == 0x14), "PropZoneData::muNumberOfProps @0x14");
        CGS_STATIC_ASSERT((offsetof(PropZoneData, muZoneId) == 0x18), "PropZoneData::muZoneId @0x18");
        CGS_STATIC_ASSERT((sizeof(PropZoneData) == 0x1C), "native prop zone header size");
        CGS_STATIC_ASSERT((__alignof(PropZoneData) == 4), "native prop zone header alignment");

        PropZoneData* lpData = static_cast<PropZoneData*>(lpResource);

        // ARTIST 0x8267F7CC-0x8267F7F4 reads lane zero separately for each present table.
        if (lpData->maInstances != 0)
            lpData->maInstances = reinterpret_cast<PropInstanceData*>(
                reinterpret_cast<uintptr_t>(lrResource.GetMemoryResource()) + reinterpret_cast<uintptr_t>(lpData->maInstances));

        if (lpData->maCells != 0)
            lpData->maCells = reinterpret_cast<PropCellData*>(
                reinterpret_cast<uintptr_t>(lrResource.GetMemoryResource()) + reinterpret_cast<uintptr_t>(lpData->maCells));
    }
}
}
