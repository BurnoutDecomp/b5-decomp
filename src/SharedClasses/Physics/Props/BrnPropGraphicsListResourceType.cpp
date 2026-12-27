#include "SharedClasses/Physics/Props/BrnPropGraphicsListResourceType.h"
#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (the out-of-range import message)
#include "rw/rwcore_structs.h"   // rw::BaseResourceDescriptors<5> complete for the descriptor fill
#include "types.hpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnPhysics::Props::PropGraphicsListResourceType::GetTypeID          @ 0x82675628
//   BrnPhysics::Props::PropGraphicsListResourceType::GetSerialisedResourceDescriptor @ 0x82846698
//   BrnPhysics::Props::PropGraphicsListResourceType::FixUp              @ 0x8267F780
//   BrnPhysics::Props::PropGraphicsListResourceType::FixDown            @ 0x8267F770
//   BrnPhysics::Props::PropGraphicsListResourceType::GetImportCount     @ 0x82677710
//   BrnPhysics::Props::PropGraphicsListResourceType::GetImportPointer   @ 0x82677720
//
// The serialised payload is a BrnPhysics::Props::PropGraphicsList whose first word is
// muSizeInBytes (the precomputed total byte size of the streamed resource; DWARF
// BrnPropGraphicsList.h:163). The fix-ups forward to the data type's own FixUp/FixDown; the
// import surface exposes one import per Model slot (whole-prop models first, then part models),
// exactly the X360 arithmetic at the x64-widened member offsets (the porter contract pinned in
// BrnPropGraphicsList.h).

static const char KAC_ARTIST_PROPGRAPHICSLISTRESOURCETYPE_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
    "../../SharedClasses/Physics/Props/BrnPropGraphicsListResourceType.cpp";

namespace BrnPhysics
{
namespace Props
{
    static const uint32_t KU_PROP_GRAPHICS_LIST_RESOURCE_TYPE_ID = 65552;  // 0x10010

    // GetTypeID @ 0x82675628 -- `return 65552;`.
    uint32_t PropGraphicsListResourceType::GetTypeID() const
    {
        return KU_PROP_GRAPHICS_LIST_RESOURCE_TYPE_ID;
    }

    // FixUp @ 0x8267F780 -- forwards to PropGraphicsList::FixUp (0x8267DB38).
    void PropGraphicsListResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<PropGraphicsList*>(lpResource)->FixUp(lrResource);
    }

    // FixDown @ 0x8267F770 -- forwards to PropGraphicsList::FixDown (0x8267DCD0).
    void PropGraphicsListResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        static_cast<PropGraphicsList*>(lpResource)->FixDown(lrResource);
    }

    // GetImportCount @ 0x82677710 -- one Model import per whole prop plus one per part:
    // `return *(a2 + 12) + *(a2 + 8)` (muNumberOfPropPartModels + muNumberOfPropModels).
    uint32_t PropGraphicsListResourceType::GetImportCount(const void* lpResource) const
    {
        const PropGraphicsList* lpList = static_cast<const PropGraphicsList*>(lpResource);
        return lpList->muNumberOfPropPartModels + lpList->muNumberOfPropModels;
    }

    // GetImportPointer @ 0x82677720. Import index space: [0, numModels) = the whole-prop
    // Model slots (PropGraphics::mpPropModel), [numModels, numModels+numParts) = the part
    // Model slots (PropPartGraphics::mpPropModel, resolved through GetPartGraphics exactly
    // as the X360). Reports the slot's current value and its byte offset within the blob.
    // The out-of-range assert is a non-gating tripwire (the X360 builds a StrStream
    // diagnostic with the index; execution continues into the range split). DWARF
    // BrnPropGraphicsListResourceType.cpp:176-192 lists lpList, lpPropGraphics, lpPartGraphics and the
    // assert's StrStream (:180). Remaining difference (97.4): ARTIST copies `this` into r3 before the
    // index subtraction of the part path's GetPartGraphics call, ours after it.
    void PropGraphicsListResourceType::GetImportPointer(const void* lpResource, uint32_t luImportIndex,
                                                        uint32_t* lpuOutOffset, const void** lppOutResource) const
    {
        const PropGraphicsList* lpList = static_cast<const PropGraphicsList*>(lpResource);

        CGS_ASSERT_STREAM_AT(luImportIndex < lpList->muNumberOfPropPartModels + lpList->muNumberOfPropModels,
                             "Tried to access out-of-range import " << luImportIndex << " on PropGraphicsList resource",
                             KAC_ARTIST_PROPGRAPHICSLISTRESOURCETYPE_FILE, 180);

        // PS3 :183 and :192 both call the getter; a direct read moves the second argument of GetPartGraphics (ARTIST 0x82677828).
        if (luImportIndex < lpList->GetNumberOfPropModels())
        {
            const PropGraphics* lpPropGraphics = &lpList->mpaPropGraphics[luImportIndex];
            *lppOutResource = lpPropGraphics->mpPropModel;
            *lpuOutOffset = static_cast<uint32_t>(
                reinterpret_cast<const u8*>(&lpPropGraphics->mpPropModel) - reinterpret_cast<const u8*>(lpList));
        }
        else
        {
            const PropPartGraphics* lpPartGraphics = lpList->GetPartGraphics(
                luImportIndex - lpList->GetNumberOfPropModels());
            *lppOutResource = lpPartGraphics->mpPropModel;
            *lpuOutOffset = static_cast<uint32_t>(
                reinterpret_cast<const u8*>(&lpPartGraphics->mpPropModel) - reinterpret_cast<const u8*>(lpList));
        }
    }
    // GetSerialisedResourceDescriptor @ 0x82846698: DWARF's locals lpPropGraphicsList / luSizeInBytes (:60-61) and
    // lDescriptor (:66, the returned slot): entry 0 is { PropGraphicsList::muSizeInBytes, 16 }, the others the seeded
    // identity { 0, 1 }. The named local (rw::ResourceDescriptor(size, alignment), resourcetarget.h:105) lets ARTIST
    // drop entry 0's dead seed stores.
    CgsResource::ResourceDescriptor
    PropGraphicsListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const PropGraphicsList* lpPropGraphicsList = static_cast<const PropGraphicsList*>(lpResource);
        u32 luSizeInBytes = lpPropGraphicsList->muSizeInBytes;

        CgsResource::ResourceDescriptor lDescriptor(luSizeInBytes, 16);
        return lDescriptor;
    }
}
}
