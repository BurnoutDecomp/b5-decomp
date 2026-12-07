#include "SharedClasses/DataLists/WheelListResourceType.h"
#include "SharedClasses/DataLists/WheelList.h"   // BrnResource::WheelListResource (single home)
#include "rw/rwcore_structs.h"   // rw::Resource complete for the body
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"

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

    void WheelListResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        // ARTIST 0x8267DF28 converts the serialized pointer offset in place with lane zero.
        WheelListResource* lpListResource = static_cast<WheelListResource*>(lpResource);
        lpListResource->mpEntries = reinterpret_cast<WheelListEntry*>(
            reinterpret_cast<u32>(lpListResource->mpEntries) + CgsResource::GetLoadBase(lrResource));
    }
}
