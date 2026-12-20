#include "GameShared/GameClasses/SceneManager/Zones/Resources/ZoneListResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete
#include <cstring>
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/SceneManager/Zones/ZoneList.h"   // the REAL CgsSceneManager::ZoneList

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::ZoneListResourceType::FixDown                       @ 0x828D1E80
//   CgsResource::ZoneListResourceType::FixUp                         @ 0x828D1E70
//   CgsResource::ZoneListResourceType::GetSerialisedResourceDescriptor @ 0x828C34E0
//   CgsResource::ZoneListResourceType::GetTypeID                     @ 0x828AC420
//   CgsResource::ZoneListResourceType::Serialise                     @ 0x828D1E08
//
// FixDown/FixUp forward to the ZoneList's own (un)relocation, passing the load base
// (the leading word of the rw::Resource) as the delta. Serialise relocates the
// source to file-relative pointers, copies the blob to the destination resource's
// buffer, then re-relocates both. GetSerialisedResourceDescriptor returns the
// five-entry descriptor whose first entry's size spans the blob.

// SEAM (platform-4 widened data): the local __debugbreak trap stubs for
// ZoneList::FixUp/FixDown are gone -- the REAL members are committed in
// GameShared/GameClasses/SceneManager/Zones/ZoneList.cpp (@0x828D05B8/0x828D0640)
// and are called on the resource blob itself. The serialised header is the natural
// x64 widening of CgsSceneManager::ZoneList (pointers @0/8/0x10/0x18 u64,
// muTotalZones @0x20, muTotalPoints @0x24), so the count/blockEnd reads use the
// NAMED accessors instead of the X360 +16/+12 byte offsets.

namespace CgsResource
{
    static const uint32_t KU_ZONE_LIST_RESOURCE_TYPE_ID = 45056;

    uint32_t ZoneListResourceType::GetTypeID() const
    {
        return KU_ZONE_LIST_RESOURCE_TYPE_ID;
    }

    // DWARF ZoneListResourceType.cpp:105 (FixUp's one local, `ZoneList* lpZoneList`): forward to the real
    // member with the resource's load base (rw::Resource::GetBaseResource(0), the first word ARTIST
    // reads from the resource argument).
    void ZoneListResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        CgsSceneManager::ZoneList* lpZoneList = static_cast<CgsSceneManager::ZoneList*>(lpResource);
        lpZoneList->FixDown(lBaseResource.GetBaseResource(0));
    }

    void ZoneListResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        CgsSceneManager::ZoneList* lpZoneList = static_cast<CgsSceneManager::ZoneList*>(lpResource);
        lpZoneList->FixUp(lBaseResource.GetBaseResource(0));
    }

    ResourceDescriptor ZoneListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // DWARF (CgsSceneManagerUnity, ZoneListResourceType.cpp:70 / :72) names a `luSize` and a
        // ResourceDescriptor local built with the (size, alignment) constructor.
        uint32_t luSize = CalculateSizeOfResource(lpResource);

        ResourceDescriptor lResourceDescriptor(luSize, 16);
        return lResourceDescriptor;
    }

    // DWARF ZoneListResourceType.cpp:41 (locals :43 lpZoneListIn, :44 lpZoneListOut, :46 luSize). ARTIST
    // 0x828D1E08: the source is rebased by its own address (FixDown(in, in)), copied to the serialised
    // resource's base, the copy is relocated with that base, which ARTIST re-reads from the resource
    // argument at each use (0x828D1E4C, 0x828D1E60), and the source is relocated by its own address again.
    void* ZoneListResourceType::Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                          const ResourceDescriptor& lSerialisedResourceDescriptor) const
    {
        // Evidence for the cast: DWARF ZoneListResourceType.cpp:43 types lpZoneListIn as a non-const ZoneList*
        // while the parameter is `const void*`; ARTIST rebases the source in place (0x828D1E34 FixDown(in, in)).
        CgsSceneManager::ZoneList* lpZoneListIn = static_cast<CgsSceneManager::ZoneList*>(const_cast<void*>(lpResource));
        CgsSceneManager::ZoneList* lpZoneListOut = static_cast<CgsSceneManager::ZoneList*>(lSerialisedResource.GetBaseResource(0));
        uint32_t luSize = CalculateSizeOfResource(lpResource);

        lpZoneListIn->FixDown(lpZoneListIn);
        std::memcpy(lpZoneListOut, lpZoneListIn, luSize);
        lpZoneListOut->FixUp(lSerialisedResource.GetBaseResource(0));
        lpZoneListIn->FixUp(lpZoneListIn);
        return lSerialisedResource.GetBaseResource(0);
    }

    // DWARF ZoneListResourceType.cpp:140: the end of the s16-per-zone counts table (2 * zones + the table
    // pointer, ARTIST 0x828C34E4 / 0x828C34E8: muTotalZones @+0x10, mpiZonePointCounts @+0xC) less the
    // resource base.
    uint32_t ZoneListResourceType::CalculateSizeOfResource(const void* lpResource) const
    {
        // Evidence for the pointer-to-byte cast: the counts table is s16 per zone and the size is a byte
        // distance from the resource base (ARTIST 0x828C34E4..0x828C3518: slwi 1, add, subf).
        const CgsSceneManager::ZoneList* lpZoneList = static_cast<const CgsSceneManager::ZoneList*>(lpResource);
        const int16_t* lpiPointCountStarts = lpZoneList->GetZonePointCounts();
        uint32_t luNumZones = lpZoneList->GetTotalZones();
        // The end of the table first, then the base is taken off it: ARTIST 0x828D1E28 / 0x828D1E30 / 0x828D1E38.
        lpiPointCountStarts += luNumZones;
        uint32_t luSize = reinterpret_cast<uint32_t>(lpiPointCountStarts) - reinterpret_cast<uint32_t>(lpResource);
        return luSize;
    }
}
