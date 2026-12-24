#include "SharedClasses/Graphics/PlayerCarColoursResourceType.h"
#include "SharedClasses/Graphics/BrnGlobalColourPalette.h"   // BrnWorld::GlobalColourPalette (single home)
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "types.hpp"

#include <cstring>   // memcpy

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::PlayerCarColoursResourceType::GetSerialisedResourceDescriptor   @ 0x8267C568
//   CgsResource::PlayerCarColoursResourceType::Serialise                         @ 0x8267DF80
//   CgsResource::PlayerCarColoursResourceType::FixUp                             @ 0x8267E058
//   CgsResource::PlayerCarColoursResourceType::FixDown                           @ 0x8267E090
//
// The serialised payload is a BrnWorld::GlobalColourPalette followed by its colour arrays; the palette's own FixUp /
// FixDown (PlayerCarColours.cpp) rebase the two columns of its four entries. Names and call order: DWARF
// PlayerCarColoursResourceType.cpp:41-149.

namespace CgsResource
{
    // The registry id of a serialised PlayerCarColours payload.
    //
    // FLAG: the X360's own GetTypeID body is NOT in the .ida-exports set for this class
    // (the export set has GetSerialisedResourceDescriptor/Serialise/FixUp/FixDown only) --
    // every handler's GetTypeID is a two-instruction `li r3, imm ; blr` and the linker
    // ICF-folds them, so there is no distinct body to recover. The value is taken from
    // GROUND TRUTH instead: the shipped build/game/Vehicles/VehicleList.bundle carries this
    // resource with type id 0x1001E, and 0x1001E is the one id in that bundle's
    // {0x10005, 0x1001E} set that had no registered handler ("[bundle] UNREGISTERED
    // resource type id 65566 in 'Vehicles/VehicleList.bundle'").
    static const u32 KU_PLAYER_CAR_COLOURS_RESOURCE_TYPE_ID = 65566;   // 0x1001E

    uint32_t PlayerCarColoursResourceType::GetTypeID() const
    {
        return KU_PLAYER_CAR_COLOURS_RESOURCE_TYPE_ID;
    }

    // DWARF cpp:136. The colour arrays end the resource: its extent is the end of the last palette's pearl column.
    uint32_t PlayerCarColoursResourceType::CalculateSizeOfResource(const void* lpResource) const
    {
        const BrnWorld::GlobalColourPalette* lpGlobalColourPalette = static_cast<const BrnWorld::GlobalColourPalette*>(lpResource);
        const BrnWorld::PlayerCarColourPalette* lpPalette = &lpGlobalColourPalette->maPalettes[BrnWorld::E_NUM_PALETTES - 1];
        Vector4* lpColours = lpPalette->mpPearlColours + lpPalette->miNumColours;

        uint32_t luSize = static_cast<uint32_t>(reinterpret_cast<const u8*>(lpColours) - static_cast<const u8*>(lpResource));
        return luSize;
    }

    // DWARF cpp:67.
    ResourceDescriptor PlayerCarColoursResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // ARTIST 0x8267C56C and 0x8267C57C read the final palette's pearl column and count.
        u32 luSize = sizeof(Vector4) *
            static_cast<const BrnWorld::GlobalColourPalette*>(lpResource)->maPalettes[BrnWorld::E_NUM_PALETTES - 1].miNumColours +
            reinterpret_cast<uintptr_t>(static_cast<const BrnWorld::GlobalColourPalette*>(lpResource)->maPalettes[BrnWorld::E_NUM_PALETTES - 1].mpPearlColours) -
            reinterpret_cast<uintptr_t>(lpResource);
        ResourceDescriptor lResourceDescriptor(luSize, 16);
        return lResourceDescriptor;
    }

    // DWARF cpp:119.
    void PlayerCarColoursResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        BrnWorld::GlobalColourPalette* lpGlobalColourPalette = static_cast<BrnWorld::GlobalColourPalette*>(lpResource);
        lpGlobalColourPalette->FixDown(lBaseResource.GetMemoryResource());
    }

    // DWARF cpp:101.
    void PlayerCarColoursResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        BrnWorld::GlobalColourPalette* lpGlobalColourPalette = static_cast<BrnWorld::GlobalColourPalette*>(lpResource);
        lpGlobalColourPalette->FixUp(lBaseResource.GetMemoryResource());
    }

    // DWARF cpp:41. The input is turned back into offsets for the copy, then restored.
    void* PlayerCarColoursResourceType::Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                                  const ResourceDescriptor& /*lSerialisedResourceDescriptor*/) const
    {
        BrnWorld::GlobalColourPalette* lpGlobalColourPaletteIn =
            static_cast<BrnWorld::GlobalColourPalette*>(const_cast<void*>(lpResource));
        BrnWorld::GlobalColourPalette* lpGlobalColourPaletteOut =
            static_cast<BrnWorld::GlobalColourPalette*>(lSerialisedResource.GetMemoryResource());
        uint32_t luSize = CalculateSizeOfResource(lpResource);

        lpGlobalColourPaletteIn->FixDown(lpGlobalColourPaletteIn);
        std::memcpy(lpGlobalColourPaletteOut, lpGlobalColourPaletteIn, luSize);
        lpGlobalColourPaletteOut->FixUp(lSerialisedResource.GetMemoryResource());
        lpGlobalColourPaletteIn->FixUp(lpGlobalColourPaletteIn);

        return lSerialisedResource.GetMemoryResource();
    }
}
