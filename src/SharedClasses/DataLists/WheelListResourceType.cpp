#include "SharedClasses/DataLists/WheelListResourceType.h"
#include "SharedClasses/DataLists/WheelList.h"   // BrnResource::WheelListResource (single home)
#include "rw/rwcore_structs.h"   // rw::Resource complete for the body
#include "rw/core/base/rwptr/ptrnative.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::WheelListResourceType::FixUp     @ 0x8267DF28
//   BrnResource::WheelListResourceType::GetTypeID @ 0x826757B8
//
// FixUp rebases the serialised entry-array slot at +0x04 by the rw::Resource's load base.
//
namespace BrnResource
{
    static const uint32_t KU_WHEEL_LIST_RESOURCE_TYPE_ID = 65545;

    uint32_t WheelListResourceType::GetTypeID() const
    {
        return KU_WHEEL_LIST_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267C168 (vtable slot 0x820A1614; DWARF .cpp:57): the 16-byte header and the entries.
    CgsResource::ResourceDescriptor WheelListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const WheelListResource* lpListResource = static_cast<const WheelListResource*>(lpResource);   // :59
        u32 luSize = sizeof(WheelListResource) + lpListResource->muNumWheels * sizeof(WheelListEntry);   // :60

        return CgsResource::ResourceDescriptor(luSize, 16);
    }

    void WheelListResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        // ARTIST 0x8267DF28 converts the serialized pointer offset in place with lane zero.
        WheelListResource* lpListResource = static_cast<WheelListResource*>(lpResource);
        // DecFIGS BrnSharedClassesUnity.cpp:2039 instantiates this helper.
        lpListResource->mpEntries = rw::RwPtrAddBasePtr(lpListResource->mpEntries, lrResource.GetMemoryResource());
    }
}
