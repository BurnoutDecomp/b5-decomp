#ifndef CHALLENGE_LIST_RESOURCE_TYPE_H
#define CHALLENGE_LIST_RESOURCE_TYPE_H

#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"

namespace BrnResource
{
struct ChallengeListEntry;

// DecFIGS ChallengeListResourceType.h:43-48 and ARTIST 0x82326144 identify
// the entry pointer at +0x04. FixUp/FixDown rebase its serialized offset.
struct ChallengeListResource
{
    u32 GetNumChallenges() const;

    u32 muNumChallenges;
    ChallengeListEntry* mpEntries;
    u64 mu16BytePad;
};

class ChallengeListResourceType : public CgsResource::Type
{
public:
    uint32_t                        GetTypeID() const ;
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    void                            FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void                            FixUp(void* lpResource, const rw::Resource& lrResource) const ;
};
}

#endif
