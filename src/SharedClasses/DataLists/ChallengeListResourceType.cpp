#include "SharedClasses/DataLists/ChallengeListResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "rw/core/base/endianswap.h"
#include "rw/core/base/rwptr/ptrnative.h"

#include <cstddef>
#include "SharedClasses/DataLists/ChallengeListEntry.h"   // FixUp / FixDown

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::ChallengeListResourceType::GetSerialisedResourceDescriptor @ 0x8267BCC0
//   BrnResource::ChallengeListResourceType::FixDown  @ 0x8267DDE8
//   BrnResource::ChallengeListResourceType::FixUp    @ 0x8267DE80
//   BrnResource::ChallengeListResourceType::GetTypeID@ 0x826757A8
//
namespace BrnResource
{
    CGS_STATIC_ASSERT(offsetof(ChallengeListResource, mpEntries) == 0x04, "ARTIST entry array slot");
    CGS_STATIC_ASSERT(sizeof(ChallengeListResource) == 0x10, "ARTIST challenge-list header");

    static const uint32_t KU_CHALLENGE_LIST_RESOURCE_TYPE_ID = 65567;
    static const u32      KU_CHALLENGE_LIST_ENTRY_SIZE        = 216;  // 0xD8 == sizeof(ChallengeListEntry)
    static const u32      KU_CHALLENGE_LIST_HEADER_SIZE       = 16;   // 16-byte-aligned ChallengeListResource header

    uint32_t ChallengeListResourceType::GetTypeID() const
    {
        return KU_CHALLENGE_LIST_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267BCC0. The serialised payload is a
    // ChallengeListResource ({ muNumChallenges; mpEntries; mu16BytePad }) followed
    // by muNumChallenges ChallengeListEntry records of 216 (0xD8) bytes each. The X360:
    //   r9 = *a3 (muNumChallenges); r9 = 216 * r9; r9 += 16   -> entry0 size = 216*count + 16
    // then writes all five alignments (1) and the four trailing sizes (0), and a single 64-bit store
    // of { m_size = 216*count+16, m_alignment = 16 } overwrites entry0. The 16 is the
    // 16-byte-aligned ChallengeListResource header that precedes the record array.
    CgsResource::ResourceDescriptor
    ChallengeListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // DecFIGS ChallengeListResourceType.cpp:59-60 names these inputs.
        const ChallengeListResource* lpListResource = static_cast<const ChallengeListResource*>(lpResource);
        const u32 luSize = KU_CHALLENGE_LIST_ENTRY_SIZE * lpListResource->muNumChallenges + KU_CHALLENGE_LIST_HEADER_SIZE;

        return CgsResource::ResourceDescriptor(luSize, 16); // ARTIST 0x8267BD0C.
    }

    // ARTIST FixDown 0x8267DDE8 and FixUp 0x8267DE80 store a 32-bit offset
    // and a rebased pointer, respectively, in the same word at +0x04.
    void ChallengeListResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        ChallengeListResource* lpListResource = static_cast<ChallengeListResource*>(lpResource);

        for (u32 liIndex = 0; liIndex < lpListResource->muNumChallenges; ++liIndex)
        {
            lpListResource->mpEntries[liIndex].FixDown(lrResource.GetMemoryResource());
        }

        lpListResource->mpEntries = rw::RwPtrSubtractBasePtr(lpListResource->mpEntries, lrResource.GetMemoryResource());
    }

    void ChallengeListResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        ChallengeListResource* lpListResource = static_cast<ChallengeListResource*>(lpResource);
        rw::EndianSwap(lpListResource->muNumChallenges);
        rw::EndianSwap(lpListResource->mpEntries);
        lpListResource->mpEntries = rw::RwPtrAddBasePtr(lpListResource->mpEntries, lrResource.GetMemoryResource());

        for (u32 liIndex = 0; liIndex < lpListResource->muNumChallenges; ++liIndex)
        {
            lpListResource->mpEntries[liIndex].FixUp(lrResource.GetMemoryResource());
        }
    }
}
