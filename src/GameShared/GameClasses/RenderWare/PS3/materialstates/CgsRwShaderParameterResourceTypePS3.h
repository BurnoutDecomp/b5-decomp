#ifndef CGS_RW_SHADER_PARAMETER_RESOURCE_TYPE_PS3_H
#define CGS_RW_SHADER_PARAMETER_RESOURCE_TYPE_PS3_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace CgsResource
{
// Resource-type handler for a serialised shader-parameter resource. Derives from
// CgsResource::Type; GetTypeID/FixDown/FixUp are virtual overrides. From DecFIGS DWARF.
class RwShaderParameterResourceType : public Type
{
public:
    uint32_t GetTypeID() const ;
    ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;   // cpp:132, ARTIST 0x828A8AE8
    void     FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void     FixUp(void* lpResource, const rw::Resource& lrResource) const ;
};
}

#endif
