#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert message
#include "rw/rwcore_structs.h"   // rw::Resource (m_baseResources[])
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr

#include <cstddef>

// =============================================================================
// BrnPhysics::Props::PropGraphicsList -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   PropGraphicsList::FixUp           @ 0x8267DB38
//   PropGraphicsList::FixDown         @ 0x8267DCD0
//   PropGraphicsList::GetPartGraphics @ 0x826756C0
//   PropGraphicsList::GetPropGraphics @ 0x82675648
//
// Both fix-ups walk the native serialised records at their declared strides.
// =============================================================================

// Assertion file loaded by ARTIST 0x82675648, 0x826756C0 and 0x8267DB38.
#define CGS_ARTIST_PROP_GRAPHICS_LIST_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Physics/Props/BrnPropGraphicsList.cpp"

namespace BrnPhysics
{
namespace Props
{
    // FixUp @ 0x8267DB38. Load fix-up: rebase the two table pointers, then each
    // PropGraphics element's mpParts, by the resource's base data address (v3 = *a2,
    // the first base-resource word). NO null guards -- the X360 adds the base
    // unconditionally (a null-tabled empty list ends up pointing at the blob base,
    // and consumers gate on the counts, never on the pointers). The Model slots are
    // bundle IMPORT slots (resolved by the pool import pass), not touched here.
    // Tail: a non-gating size-sanity tripwire assert (the X360 builds a StrStream
    // diagnostic with the size and address; the message content is debug-only).
    void PropGraphicsList::FixUp(const rw::Resource& lrBaseResource)
    {
        // PS3 BrnPropGraphicsList.cpp:120..:144: the base is read once (resourcetarget.h:316), the two tables are
        // rebased through the RwPtr helper (:130 / :131), then each element's parts pointer (:134..).
        void* lpBaseData = lrBaseResource.GetMemoryResource();

        mpaPropGraphics = rw::RwPtrAddBasePtr(mpaPropGraphics, lpBaseData);
        mpaPropPartGraphics = rw::RwPtrAddBasePtr(mpaPropPartGraphics, lpBaseData);

        for (u32 luIndex = 0; luIndex < muNumberOfPropModels; ++luIndex)
        {
            PropPartGraphics*& lrpParts = mpaPropGraphics[luIndex].mpParts;
            lrpParts = rw::RwPtrAddBasePtr(lrpParts, lpBaseData);
        }

        // :143 (ARTIST 0x8267DBA8, line 143): the streamed size-sanity tripwire against 0x2800.
        CGS_ASSERT_STREAM_AT(muSizeInBytes < 0x2800u,
                             " Size in bytes: " << muSizeInBytes << " Address: " << CgsDev::E_PRINTMODE_HEX
                                 << reinterpret_cast<u32>(this) << CgsDev::E_PRINTMODE_HEXONCE << "\n",
                             CGS_ARTIST_PROP_GRAPHICS_LIST_CPP, 143);
    }

    // FixDown @ 0x8267DCD0 (store-for-store). Serialise-out fix-up: rebase every embedded
    // pointer from an absolute address to a base-relative offset by subtracting the resource's
    // base data address. The base word is the first field of the passed rw::Resource
    // (lwz r8,0(r4) => resource offset 0; on the X360 GetMemoryResource was inlined to this word).
    // Every subtract is null-preserving exactly as the asm (beq guards). The X360 walks each
    // PropGraphics element rebasing its two embedded pointers (mpPropModel, mpParts), then
    // rebases the two top-level table pointers.
    void PropGraphicsList::FixDown(const rw::Resource& lrBaseResource)
    {
        void* lpBaseData = lrBaseResource.GetMemoryResource();
        // DecFIGS BrnPropGraphicsList.cpp:155/:158 lists the base and index. ARTIST
        // 0x8267DCE8 and 0x8267DD04 reload the table around the first pointer write.
        for (u32 luIndex = 0; luIndex < muNumberOfPropModels; ++luIndex)
        {
            if (mpaPropGraphics[luIndex].mpPropModel != 0)
                mpaPropGraphics[luIndex].mpPropModel =
                    rw::RwPtrSubtractBasePtr(mpaPropGraphics[luIndex].mpPropModel, lpBaseData);
            if (mpaPropGraphics[luIndex].mpParts != 0)
                mpaPropGraphics[luIndex].mpParts =
                    rw::RwPtrSubtractBasePtr(mpaPropGraphics[luIndex].mpParts, lpBaseData);
        }

        if (mpaPropGraphics != 0)
            mpaPropGraphics = rw::RwPtrSubtractBasePtr(mpaPropGraphics, lpBaseData);
        if (mpaPropPartGraphics != 0)
            mpaPropPartGraphics = rw::RwPtrSubtractBasePtr(mpaPropPartGraphics, lpBaseData);
    }

    // DWARF BrnPropGraphicsList.h:133; ARTIST folds the body at 0x821F0E48.
    u32 PropGraphicsList::GetNumberOfPropModels() const
    {
        return muNumberOfPropModels;
    }

    // ARTIST folds the body at 0x8295F4A0 (called by PropEntityModule::PreSceneUpdate 0x8230B25C / 0x8230B368).
    u32 PropGraphicsList::GetZoneNumber() const
    {
        return muZoneNumber;
    }

    // The const overload at DecFIGS 0x805D30 asserts on line 314, as does ARTIST
    // 0x826756C0. Both GetImportPointer callers use this accessor.
    const PropPartGraphics* PropGraphicsList::GetPartGraphics(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muNumberOfPropPartModels,
            "luIndex < muNumberOfPropPartModels", CGS_ARTIST_PROP_GRAPHICS_LIST_CPP, 314 /* ARTIST 0x826756F0 */);

        return &mpaPropPartGraphics[luIndex];
    }

    // GetPropGraphics @ 0x82675648 (store-for-store). Non-const overload: bounds-assert then
    // return &mpaPropGraphics[luIndex] (X360 stride 12). Non-gating tripwire assert (no early-out).
    PropGraphics* PropGraphicsList::GetPropGraphics(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < muNumberOfPropModels,
            "luIndex < muNumberOfPropModels", CGS_ARTIST_PROP_GRAPHICS_LIST_CPP, 303 /* ARTIST 0x82675678 */);

        return &mpaPropGraphics[luIndex];
    }

} // namespace Props
} // namespace BrnPhysics
