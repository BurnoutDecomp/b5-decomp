#include "GameShared/GameClasses/System/Resource/CgsResourceIdList.h"
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr

// DWARF member resource/CgsResourceIdList.cpp (Construct :44, Destruct :63, FixUp :81, FixDown :113, ConstructIds :144).
// ARTIST expands FixDown and FixUp into IdListResourceType's bodies (0x828F75D8, 0x828F75F8). The counted loops over
// the ids are in the PS3 line table (:88 / :117 / :146, local luCount); their bodies are empty there.

namespace CgsResource
{
    void ResourceIdList::Construct()
    {
        mpaIds   = 0;
        muNumIds = 0;
    }

    void ResourceIdList::Destruct()
    {
    }

    void ResourceIdList::FixUp(void* lpBaseAddress)
    {
        if (mpaIds)
        {
            mpaIds = rw::RwPtrAddBasePtr(mpaIds, lpBaseAddress);
            for (u32 luCount = 0; luCount < muNumIds; ++luCount)
            {
            }
        }
    }

    void ResourceIdList::FixDown(void* lpBaseAddress)
    {
        if (mpaIds)
        {
            for (u32 luCount = 0; luCount < muNumIds; ++luCount)
            {
            }
            mpaIds = rw::RwPtrSubtractBasePtr(mpaIds, lpBaseAddress);
        }
    }

    void ResourceIdList::ConstructIds()
    {
        for (u32 luCount = 0; luCount < muNumIds; ++luCount)
        {
        }
    }
}
