#ifndef BRN_STREET_DATA_RESOURCE_TYPE_H
#define BRN_STREET_DATA_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

#include "types.hpp"   // uintptr_t (the full-width x64 load-base delta)
#include "SharedClasses/StreetData/BrnStreetData.h"   // BrnStreetData::StreetData (its home: a local slice of it collided with this header the moment another header reached it)

namespace BrnStreetData
{
class StreetDataResourceType : public CgsResource::Type
{
public:
    uint32_t GetTypeID() const ;
    void     FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void     FixUp(void* lpResource, const rw::Resource& lrResource) const ;
};
}

#endif
