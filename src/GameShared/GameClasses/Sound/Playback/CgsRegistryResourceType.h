#pragma once

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace CgsResource
{
// Resource-type handler for a serialised registry. Derives from CgsResource::Type;
// GetTypeID/GetSerialisedResourceDescriptor are virtual overrides. From DecFIGS DWARF.
class RegistryResourceType : public Type
{
public:
    uint32_t           GetTypeID() const ;
    ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    // h:100, ARTIST 0x82665918: only the assert of h:107.
    void               FixDown(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
        CGS_FAIL_AT("This should never get called at runtime, Registries aren't supposed to be defragged.",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsRegistryResourceType.h", 107);
    }
};
}
