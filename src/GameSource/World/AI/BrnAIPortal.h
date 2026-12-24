#pragma once

// BrnAI::Portal -- an AI-section portal: a 3D position plus the set of boundary
// lines (the section's drivable gaps) the racing-line / reset-on-track code walks
// across. DWARF home: SharedClasses/AI/AISectionsData.h (struct BrnAI::Portal,
// AISectionsData.h:140 in the DecFIGS dump; declared lines :276-285). Forward-
// declared by AISectionsResourceType.h (AISection::mpaPortals); this header owns the
// full Portal layout.
//
// LAYOUT (DecFIGS DWARF, AISectionsData.h:276-285; offsets confirmed against the
// X360 asm of GetBoundaryLine @0x82764480 -- mu8NumBoundaryLines read at this+0x12,
// mpaBoundaryLines read at this+0xC). 20 bytes total. The DWARF spells the position
// fields float32_t; the project scalar is f32 (same width). Access is by name.
//
// Only GetBoundaryLine (@0x82764480) is bodied in this TU; the remaining members
// (FixUp/FixDown, the position getters/setters, SetNumBoundaryLines, ...) are
// declared here and bodied in their own TUs.

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"                       // Vector2 / Vector3
#include "GameSource/World/AI/BrnAIBoundaryLine.h" // BrnAI::BoundaryLine (16-byte line)

namespace rw { class Resource; }

namespace BrnAI
{
    // DWARF AISectionsData.h:140. 20-byte stride.
    struct Portal
    {
        friend class AIDebugComponent; // ARTIST8278BDCC reads boundary count inline.
        // @0x82764480 -- return the lu8BoundryIndex'th boundary line of this portal.
        // Asserts the index is in range (CGS_ASSERT folds the original dev-assert),
        // then returns &mpaBoundaryLines[lu8BoundryIndex]. Called by
        // AIDebugComponent::DrawChevrons and
        // ResetOnTrackManager::ConvertNodesToPositionAndDirection.
        // DWARF AISectionsData.h:811/:812, header-inline: ARTIST inlines it in DrawPortalGeometry (0x82774534).
        const BoundaryLine* GetBoundaryLine(u8 lu8BoundryIndex) const
        {
            CGS_ASSERT_AT(lu8BoundryIndex < mu8NumBoundaryLines, "lu8BoundryIndex < mu8NumBoundaryLines",
                          "..\\..\\..\\SharedClasses\\AI/AISectionsData.h", 811 /* ARTIST 0x827644B0 */);

            return &mpaBoundaryLines[lu8BoundryIndex];
        }

        // Load-time pointer relocation of mpaBoundaryLines. On the console this is INLINED
        // into AISection::FixUp @0x8267D8C8 / FixDown @0x8267D978 (under a null guard, and
        // with an empty per-line inner loop because BoundaryLine holds no pointers); the
        // DWARF still declares the pair (:236 / :240), so it is de-inlined here and bodied
        // in BrnAIPortal.cpp.
        // DWARF's signatures (AISectionsData.h:240 / :236, cpp:74 / :186): FixUp takes the resource
        // reference and reads its memory lane itself (rw::Resource::GetMemoryResource, cpp:76), FixDown
        // the memory base (MemoryResource == void*).
        void          FixUp(const rw::Resource& lBaseResource);        // :240
        void          FixDown(void* lpBaseData);                       // :236
        // The plain accessors are header-inline (DWARF AISectionsData.h:171..198; ARTIST has no
        // out-of-line copy and loads the member at each site, e.g. lhz 0x10(portal) for the link).
        u8            GetNumBoundryLines() const { return mu8NumBoundaryLines; }   // :243
        // Inlined at ARTIST 82783E68 / 82783E98 (three floats, zero fourth lane).
        Vector3       GetPosition() const { return Vector3(mPositionX, mPositionY, mPositionZ); }   // :177
        Vector2       GetPosition2D() const { return Vector2(mPositionX, mPositionZ); }   // :253
        f32           GetPositionX() const { return mPositionX; }      // :256
        f32           GetPositionY() const { return mPositionY; }      // :259
        f32           GetPositionZ() const { return mPositionZ; }      // :262
        void          SetPosition(Vector3 lPosition);                  // :266
        void          SetNumBoundaryLines(u8 lu8NumBoundaryLines);     // :270
        u16           GetLinkSectionIndex() const { return mu16LinkSection; }   // :273

    private:
        f32           mPositionX;          // +0x00  :276
        f32           mPositionY;          // +0x04  :277
        f32           mPositionZ;          // +0x08  :278
        BoundaryLine* mpaBoundaryLines;    // +0x0C  :280
        u16           mu16LinkSection;     // +0x10  :282
        u8            mu8NumBoundaryLines; // +0x12  :284
        u8            mau8Pad[1];          // +0x13  :285 (tail pad to 20 bytes)
    };

    // Host layout contract with tools/assets/bundles/lane_transcode.py's emitter: the one
    // pointer widens 4->8, so the console's 20-byte record becomes 32 bytes on the host and
    // the two trailing scalars shift with it. (X360: mpaBoundaryLines +0x0C,
    // mu8NumBoundaryLines +0x12, sizeof 20 -- confirmed by GetBoundaryLine @0x82764480 and
    // AISection::GetPortal @0x8230F5D0's *20 index maths.)
}
