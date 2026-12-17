#include "SharedClasses/Massive/Resources/MassiveLookupTableResourceType.h"
#include "SharedClasses/Massive/MassiveLookupTable.h"
#include "rw/rwcore_structs.h"   // complete rw::Resource for the bodies
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::MassiveLookupTableResourceType::FixDown   @ 0x8267F210
//   CgsResource::MassiveLookupTableResourceType::FixUp     @ 0x8267F200
//   CgsResource::MassiveLookupTableResourceType::GetTypeID @ 0x826767A8
//   CgsResource::MassiveLookupTableResourceType::Serialise @ 0x8267F198
//
// FixDown/FixUp forward to the table's own relocation against the resource's segment-0
// load base. Serialise relocates the source to file-relative offsets, copies the whole
// blob to the destination resource's buffer, then re-relocates both.

namespace CgsResource
{
    static const uint32_t KU_MASSIVE_LOOKUP_TABLE_RESOURCE_TYPE_ID = 65562;

    uint32_t MassiveLookupTableResourceType::GetTypeID() const
    {
        return KU_MASSIVE_LOOKUP_TABLE_RESOURCE_TYPE_ID;
    }

    // DecFIGS MassiveLookupTableResourceType.cpp:140-144 and 0x807D64. ARTIST inlines
    // the same typed item-array extent in the descriptor and at 0x8267F1B0-0x8267F1C8.
    u32 MassiveLookupTableResourceType::CalculateSizeOfResource(const void* lpResource) const
    {
        // DecFIGS MassiveLookupTableResourceType.cpp:142-148 names these four locals; ARTIST 0x8267F1B0-0x8267F1C8
        // loads the count and the item base, then forms (count * 64 + items) - resource.
        const BrnMassive::MassiveLookupTable* lpMassiveLookupTable =
            static_cast<const BrnMassive::MassiveLookupTable*>(lpResource);
        const BrnMassive::MassiveLookupTableItem* liTableItems = lpMassiveLookupTable->GetItems();
        u32 luNumItems = lpMassiveLookupTable->GetNumItems();
        u32 luSize = static_cast<u32>(reinterpret_cast<uintptr_t>(liTableItems + luNumItems) -   // byte extent, ARTIST 0x8267F1B0-0x8267F1C8
            reinterpret_cast<uintptr_t>(lpResource));   // minus the resource base, same range
        return luSize;
    }

    // The fixed-up table spans from its header to the end of its item
    // array: count*64 + items - base is the whole-resource byte size (the same span
    // Serialise copies). Slot 0 = {size, alignment 16}; the other four entries are the
    // empty {0, 1} default.
    ResourceDescriptor MassiveLookupTableResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // DecFIGS MassiveLookupTableResourceType.cpp:70 and :72 name luSize
        // and lResourceDescriptor. ARTIST 0x8267D824 supplies alignment 16.
        const u32 luSize = CalculateSizeOfResource(lpResource);

        ResourceDescriptor lResourceDescriptor(luSize, 16);
        return lResourceDescriptor;
    }

    void MassiveLookupTableResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<BrnMassive::MassiveLookupTable*>(lpResource)->FixDown(lrResource.m_baseResources[0]);
    }

    void MassiveLookupTableResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<BrnMassive::MassiveLookupTable*>(lpResource)->FixUp(lrResource.m_baseResources[0]);
    }

    void* MassiveLookupTableResourceType::Serialise(const void* lpResource, const rw::Resource& lrDest) const
    {
        BrnMassive::MassiveLookupTable* lpMassiveLookupTableIn =
            static_cast<BrnMassive::MassiveLookupTable*>(const_cast<void*>(lpResource));
        BrnMassive::MassiveLookupTable* lpMassiveLookupTableOut =
            static_cast<BrnMassive::MassiveLookupTable*>(lrDest.GetMemoryResource());
        const u32 luSize = CalculateSizeOfResource(lpResource);

        // ARTIST 0x8267F1B0-0x8267F1C8 retains the end address across FixDown.
        // The XDK retains the count and item base separately for this source expression.
        lpMassiveLookupTableIn->FixDown(lpMassiveLookupTableIn);
        std::memcpy(lpMassiveLookupTableOut, lpMassiveLookupTableIn, luSize);
        lpMassiveLookupTableOut->FixUp(lrDest.GetMemoryResource());
        lpMassiveLookupTableIn->FixUp(lpMassiveLookupTableIn);
        // ARTIST reloads the destination lane for the return after both FixUp calls.
        return lrDest.GetMemoryResource();
    }
}
