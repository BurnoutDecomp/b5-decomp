#include "GameShared/GameClasses/System/Resource/CgsEntryListResource.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x828D8430
//   (CgsResource::EntryListResourceType::GetTypeID)  ->  return 29;
// Virtual override of CgsResource::Type::GetTypeID.

namespace CgsResource
{
    static const uint32_t KU_ENTRY_LIST_RESOURCE_TYPE_ID = 29;

    uint32_t EntryListResourceType::GetTypeID() const
    {
        return KU_ENTRY_LIST_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x828EC9E8 (vtable slot 0x820CF1F0; PS3 line table CgsEntryListResource.cpp:72).
    ResourceDescriptor EntryListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        return ResourceDescriptor(EntryListResource::KI_HEADERSIZE +
                                  static_cast<const EntryListResource*>(lpResource)->muNumEntries * sizeof(ID), 16);
    }
}
