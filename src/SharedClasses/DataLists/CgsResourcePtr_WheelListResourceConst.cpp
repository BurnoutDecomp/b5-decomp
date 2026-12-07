// ARTIST 0x822C9B74 uses the absolute ResourcePtr path at line 563.
#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS

namespace BrnResource
{
    class WheelListResource;
}

template const BrnResource::WheelListResource*
    CgsResource::ResourcePtr<BrnResource::WheelListResource>::operator->() const;
