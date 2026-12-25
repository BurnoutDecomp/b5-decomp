#ifndef STREAMED_DEFORMATION_SPEC_RESOURCE_TYPE_H
#define STREAMED_DEFORMATION_SPEC_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace BrnResource
{
class StreamedDeformationSpecResourceType : public CgsResource::Type
{
public:
    uint32_t                        GetTypeID() const ;
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    void                            FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void                            FixUp(void* lpResource, const rw::Resource& lrResource) const ;
    virtual void*                   Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                              const rw::ResourceDescriptor& lSerialisedResourceDescriptor) const;

private:
    // DWARF StreamedDeformationSpecResourceType.h: a private const member (ARTIST has no out-of-line copy).
    uint32_t                        CalculateSizeOfResource(const void* lpResource) const;
};
}

#endif
