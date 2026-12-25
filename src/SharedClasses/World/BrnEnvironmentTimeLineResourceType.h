#ifndef BRN_ENVIRONMENT_TIMELINE_RESOURCE_TYPE_H
#define BRN_ENVIRONMENT_TIMELINE_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace BrnWorld
{
namespace EnvironmentSettings
{
// Resource-type handler for the environment-settings TimeLine resource (0x10013).
// GetSerialisedResourceDescriptor / DeSerialise / etc. are inherited from the
// non-pure CgsResource::Type base (deferred — not part of this TU's recovered
// slice: only GetTypeID/FixUp/FixDown executed/were recovered). The base virtuals
// are concrete, so overriding just these three keeps the type concrete.
struct TimeLineResourceType : public CgsResource::Type
{
    uint32_t GetTypeID() const ;
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    void     FixUp(void* lpResource, const rw::Resource& lrResource) const ;
    void     FixDown(void* lpResource, const rw::Resource& lrResource) const ;
};
}
}

#endif
