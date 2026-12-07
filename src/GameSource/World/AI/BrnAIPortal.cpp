#include "GameSource/World/AI/BrnAIPortal.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "types.hpp"
#include "rw/core/base/rwptr/ptrnative.h"              // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (FixUp / FixDown)
#include "rw/rwcore_structs.h"                         // rw::Resource::GetMemoryResource (FixUp)

// BrnAI::Portal::GetBoundaryLine @0x82764480.
//
// The X360 build:
//   - reads mu8NumBoundaryLines (this+0x12, lbz) and asserts the requested index is
//     below it ("lu8BoundryIndex < mu8NumBoundaryLines"; the baked d:\p4 file/line is
//     dropped in favour of __FILE__/__LINE__ by CGS_ASSERT);
//   - reads mpaBoundaryLines (this+0xC, lwz) and returns the element at the index:
//     r3 = mpaBoundaryLines + 16 * index. BoundaryLine is a 16-byte line, so this is
//     plain &mpaBoundaryLines[lu8BoundryIndex] (no raw pointer math needed).
namespace BrnAI
{
    const BoundaryLine* Portal::GetBoundaryLine(u8 lu8BoundryIndex) const
    {
        CGS_ASSERT_AT(lu8BoundryIndex < mu8NumBoundaryLines,
            "lu8BoundryIndex < mu8NumBoundaryLines",
                "..\\..\\..\\SharedClasses\\AI/AISectionsData.h", 811 /* ARTIST 0x827644B0 */);

        return &mpaBoundaryLines[lu8BoundryIndex];
    }

    // Trivial position accessors (:256 / :259 / :262). AISection::GetMiddle @0x826771D0 uses
    // GetPositionY to lift the corner mean to the portal's height; the X360 inlines the
    // `lfs f0, 4(portal)` read, so these have no standalone symbol -- de-inlined here to the
    // named members because Portal keeps them private.

    // DecFIGS AISectionsData.h:243; ARTIST DrawPortalGeometry @0x827744C0
    // inlines the unsigned byte read at portal+0x12 for its boundary loop.

    // ------------------------------------------------------------------------------
    // Portal::FixUp / FixDown -- load-time relocation of the one pointer slot.
    //
    // Inlined into AISection::FixUp @0x8267D8C8 / FixDown @0x8267D978 on the console:
    //
    //     if (portal->mpaBoundaryLines) {
    //         portal->mpaBoundaryLines += base;             // (-= on the FixDown leg)
    //         for (k = 0; k < portal->mu8NumBoundaryLines; ++k) { /* empty */ }
    //     }
    //
    // The inner loop body really is empty -- BoundaryLine::FixUp holds no pointers to
    // rebase (it is four packed floats), so it compiled away. The NULL GUARD is real and
    // is kept: unlike the Traffic graph, the AI graph does serialise null slots.
    // ------------------------------------------------------------------------------
    // The rebase is DWARF's rw::RwPtrAddBasePtr<BoundaryLine> / rw::RwPtrSubtractBasePtr<BoundaryLine>
    // (_compile/BrnSharedClassesUnity.cpp:4628 / :1363; vendor rw/core/base/rwptr/ptrnative.h).
    //
    // DWARF's signatures: FixUp(const Resource& lBaseResource) (cpp:74) reads the memory lane itself
    // (local lpBaseData :76 from rw::Resource::GetMemoryResource), so AISection::FixUp's inlined copy
    // loads the lane inside the guarded per-portal operation (ARTIST 0x8267D910); FixDown takes the
    // MemoryResource (cpp:186). The inner per-line walk (uint8_t i, :84 / :191) calls BoundaryLine's
    // empty FixUp / FixDown (cpp:43 / :59).
    void Portal::FixUp(const rw::Resource& lBaseResource)
    {
        void* lpBaseData = lBaseResource.GetMemoryResource();
        if (mpaBoundaryLines != 0)
        {
            mpaBoundaryLines = rw::RwPtrAddBasePtr(mpaBoundaryLines, lpBaseData);
            for (u8 i = 0; i < mu8NumBoundaryLines; ++i)
            {
                mpaBoundaryLines[i].FixUp();
            }
        }
    }

    void Portal::FixDown(void* lpBaseData)
    {
        if (mpaBoundaryLines != 0)
        {
            for (u8 i = 0; i < mu8NumBoundaryLines; ++i)
            {
                mpaBoundaryLines[i].FixDown();
            }
            mpaBoundaryLines = rw::RwPtrSubtractBasePtr(mpaBoundaryLines, lpBaseData);
        }
    }
    // GetLinkSectionIndex (DWARF BrnAIPortal.h:273): the console inlines the `lhz 0x10(portal)` read
    // (AStar::Compute / RouteRequestManager); no out-of-line export. Conductor, 2026-09-03.

}
