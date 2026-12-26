#include "SharedClasses/Gui/SatNav/Resources/BrnSatNavTileResourceType.h"
#include "rw/core/base/endianswap.h"   // rw::EndianSwap
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrSubtractBasePtr / RwPtrAddOffset
#include "rw/rwcore_structs.h"   // rw::Resource + rw::BaseResourceDescriptors<5> complete for the bodies
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "SharedClasses/Gui/SatNav/BrnSatNavTile.h"   // BrnGui::SatNavTile, SatNavTileDirectory

// The file name the assert strings carry (ARTIST 0x820579F8).
#define CGS_ARTIST_BRNSATNAVTILERESOURCETYPE_FILE "..\\..\\..\\SharedClasses\\Gui/SatNav/Resources/BrnSatNavTileResourceType.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::SatNavTileDirectoryResourceType::FixDown/FixUp/GetTypeID  @ 0x8245F4A8 / 0x8245F4C0 / 0x824481A0
//   CgsResource::SatNavTileDirectoryResourceType::GetSerialisedResourceDescriptor @ 0x824584E0
//   CgsResource::SatNavTileResourceType::FixDown/FixUp                     @ 0x8244F550 / 0x8244F590
//   CgsResource::SatNavTileResourceType::GetSerialisedResourceDescriptor   @ 0x82458440
//   CgsResource::SatNavTileResourceType::GetImportCount/GetImportPointer   @ 0x82448160 / 0x82448168
//   CgsResource::SatNavTileResourceType::GetTypeID                         @ 0x82448158
//
// The directory relocates a single pointer at +20. The tile holds an import table:
// count at +104, `count` pointers packed from +108 (4*27). FixUp/FixDown rebase each
// by the delta (the rw::Resource's load base); GetImportPointer returns one entry.

namespace CgsResource
{

    static const uint32_t KU_SAT_NAV_TILE_DIRECTORY_RESOURCE_TYPE_ID = 41;
    static const uint32_t KU_SAT_NAV_TILE_RESOURCE_TYPE_ID = 40;
}

namespace CgsResource
{

    uint32_t SatNavTileResourceType::GetTypeID() const
    {
        return KU_SAT_NAV_TILE_RESOURCE_TYPE_ID;
    }

    // X360 0x82458440 (DWARF BrnSatNavTileResourceType.cpp:60, local luSize :64): the per-tile resource is one
    // SatNavTile block (0x9C bytes), 16-byte aligned; the returned (size, 16) temporary keeps the entry-0 seed
    // stores ARTIST has (0x82458494..0x824584C0 seeds all five entries, then stores the temporary over entry 0).
    ResourceDescriptor SatNavTileResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        CGS_ASSERT_AT(lpResource != 0, "NULL resource passed to GetSerialisedResourceDescriptor",
                      CGS_ARTIST_BRNSATNAVTILERESOURCETYPE_FILE, 62);

        uint32_t luSize = sizeof(BrnGui::SatNavTile);
        return ResourceDescriptor(luSize, 16);
    }

    void SatNavTileResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        BrnGui::SatNavTile* lpTileResource = static_cast<BrnGui::SatNavTile*>(lpResource);
        const u32 luBaseValue = CgsResource::GetLoadBase(lBaseResource);
        for (u32 luIndex = 0; luIndex < lpTileResource->muTextureCount; ++luIndex)
        {
            // ARTIST 0x8244F568–0x8244F584 unbases each 32-bit texture pointer.
            lpTileResource->mpapTextures[luIndex] = reinterpret_cast<CgsGraphics::Texture2D*>(
                reinterpret_cast<uintptr_t>(lpTileResource->mpapTextures[luIndex]) - luBaseValue);
        }
    }

    void SatNavTileResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        BrnGui::SatNavTile* lpTileResource = static_cast<BrnGui::SatNavTile*>(lpResource);
        const u32 luBaseValue = CgsResource::GetLoadBase(lBaseResource);
        // PS3 line table :189 / :197: two walks over the table with the one luIndex DWARF declares at :188. The first swaps
        // the entries' byte order, which is nothing on a big-endian target; ARTIST keeps the second only.
        u32 luIndex;
        for (luIndex = 0; luIndex < lpTileResource->muTextureCount; ++luIndex)
        {
            rw::EndianSwap(lpTileResource->mpapTextures[luIndex]);
        }
        for (luIndex = 0; luIndex < lpTileResource->muTextureCount; ++luIndex)
        {
            // ARTIST 0x8244F5A8–0x8244F5C4 rebases each 32-bit texture pointer.
            lpTileResource->mpapTextures[luIndex] = rw::RwPtrAddOffset(lpTileResource->mpapTextures[luIndex], luBaseValue);
        }
    }

    uint32_t SatNavTileResourceType::GetImportCount(const void* lpResource) const
    {
        return *reinterpret_cast<const u32*>(reinterpret_cast<uintptr_t>(lpResource) + 104);
    }

    void SatNavTileResourceType::GetImportPointer(const void* lpResource, uint32_t luImportIndex,
                                                  uint32_t* lpuOutOffset, const void** lppOutResource) const
    {
        const BrnGui::SatNavTile* lpTile = static_cast<const BrnGui::SatNavTile*>(lpResource);
        if (luImportIndex < lpTile->muTextureCount)
        {
            *lppOutResource = lpTile->mpapTextures[luImportIndex];
            *lpuOutOffset = offsetof(BrnGui::SatNavTile, mpapTextures)
                            + luImportIndex * sizeof(lpTile->mpapTextures[0]);
        }
        else
        {
            *lppOutResource = 0;
            *lpuOutOffset = 0;
        }
    }

    uint32_t SatNavTileDirectoryResourceType::GetTypeID() const
    {
        return KU_SAT_NAV_TILE_DIRECTORY_RESOURCE_TYPE_ID;
    }

    // X360 0x824584E0 (DWARF BrnSatNavTileResourceType.cpp:285, locals lpDirectoryResource :289 and luSize :290):
    // the resource is a SatNavTileDirectory whose muItemCount tile records (sTileItem, 0x58 bytes each) follow
    // the 0x38-byte header. The descriptor is the returned (size, 1) temporary, which keeps the entry-0 seed
    // stores ARTIST has (0x82458534..0x8245856C seeds all five entries, then stores the temporary over entry 0).
    ResourceDescriptor SatNavTileDirectoryResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        CGS_ASSERT_AT(lpResource != 0, "NULL resource passed to GetSerialisedResourceDescriptor",
                      CGS_ARTIST_BRNSATNAVTILERESOURCETYPE_FILE, 287);

        const BrnGui::SatNavTileDirectory* lpDirectoryResource =
            static_cast<const BrnGui::SatNavTileDirectory*>(lpResource);
        uint32_t luSize = lpDirectoryResource->muItemCount * sizeof(BrnGui::SatNavTileDirectory::sTileItem)
                        + sizeof(BrnGui::SatNavTileDirectory);
        return ResourceDescriptor(luSize, 1);
    }

    void SatNavTileDirectoryResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        BrnGui::SatNavTileDirectory* lpSatNavResource = static_cast<BrnGui::SatNavTileDirectory*>(lpResource);
        void* lpBaseData = lBaseResource.GetMemoryResource();
        for (uint32_t luIndex = 0; luIndex < lpSatNavResource->muItemCount; ++luIndex)
        {
            lpSatNavResource->mpaItems[luIndex].FixDown(lBaseResource);
        }
        // ARTIST 0x8245F4A8–0x8245F4B4 unbases the directory's 32-bit item pointer.
        lpSatNavResource->mpaItems = rw::RwPtrSubtractBasePtr(lpSatNavResource->mpaItems, lpBaseData);
    }

    void SatNavTileDirectoryResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        BrnGui::SatNavTileDirectory* lpSatNavResource = static_cast<BrnGui::SatNavTileDirectory*>(lpResource);
        // ARTIST 0x8245F4C0–0x8245F4CC rebases the directory's 32-bit item pointer.
        lpSatNavResource->mpaItems = rw::RwPtrAddBasePtr(lpSatNavResource->mpaItems, lBaseResource.GetMemoryResource());
        for (uint32_t luIndex = 0; luIndex < lpSatNavResource->muItemCount; ++luIndex)
        {
            lpSatNavResource->mpaItems[luIndex].FixUp(lBaseResource);
        }
    }
}
