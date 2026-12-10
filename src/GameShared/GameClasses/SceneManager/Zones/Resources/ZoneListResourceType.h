#ifndef ZONE_LIST_RESOURCE_TYPE_H
#define ZONE_LIST_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace CgsResource
{
// Resource-type handler for a serialised CgsSceneManager::ZoneList blob. Derives
// from CgsResource::Type; GetTypeID/FixDown/FixUp/GetSerialisedResourceDescriptor
// are virtual overrides. Serialise is the type's own virtual. Base/signatures
// recovered from the DecFIGS DWARF (ZoneListResourceType.h).
class ZoneListResourceType : public Type
{
public:
    uint32_t           GetTypeID() const ;
    void               FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void               FixUp(void* lpResource, const rw::Resource& lrResource) const ;
    ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    virtual void*      Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                 const ResourceDescriptor& lSerialisedResourceDescriptor) const;

private:
    // DWARF ZoneListResourceType.cpp:140 (private; no out-of-line copy in ARTIST: Serialise and
    // GetSerialisedResourceDescriptor expand it).
    uint32_t           CalculateSizeOfResource(const void* lpResource) const;
};
}

#endif
