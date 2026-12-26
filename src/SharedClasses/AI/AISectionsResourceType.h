#ifndef AI_SECTIONS_RESOURCE_TYPE_H
#define AI_SECTIONS_RESOURCE_TYPE_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "BrnCommonTypes.h"   // Vector3 (rw::math::vpu alias)
#include "GameSource/World/AI/BrnAIBoundaryLine.h"   // BoundaryLine (GetHNGLine indexes the array)
#include "GameSource/World/AI/BrnAIPortal.h"         // Portal (AISection::GetPortal indexes the array)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT (GetAISection's header-inline assert)
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // GetMiddle's streamed range assert

// ARTIST's own spelling of this header's path, as the asserts it carries record it. A unit that reached the header
// through a nested include defines its own spelling first (AISectionsData.cpp: ARTIST 0x8267A5D8 / 0x8267A7B0).
#ifndef CGS_ARTIST_AISECTIONSDATA_H_FILE
#define CGS_ARTIST_AISECTIONSDATA_H_FILE "..\\..\\..\\SharedClasses\\AI/AISectionsData.h"
#endif
#include "GameSource/World/AI/BrnAIBoundaryLine.h"   // BoundaryLine (GetHNGLine)
#include <cstddef>            // offsetof (native layout checks)

namespace CgsMemory { class LinearMalloc; }

namespace BrnAI
{
// Forward decls (separate TUs); only pointer members reference them.
struct Portal;
struct BoundaryLine;
struct SectionResetPair;
// AISectionPointMap -- uniform-grid spatial index over the sections. DWARF home
// AISectionsData.h:540; the full (X360-offset-authoritative) layout lives in
// AISectionsData.cpp, which owns BuildAISectionPointMap/FindNearestAISection. Only
// pointer/return references appear here, so a forward decl suffices.
struct AISectionPointMap;

// BrnAI::SectionSpeed (DWARF AISectionsData.h:87). AISection::muSpeed (+0x15) indexes the
// parallel mafSectionMinSpeeds[5] / mafSectionMaxSpeeds[5] bands below. The X360
// bounds it with "muSpeed < E_SECTION_SPEED_COUNT" (cmplwi ..,5) at
// AISectionsData.h:907 (e.g. RaceBalancingRoute::GetAISectionSpeed @0x827697A0).
enum SectionSpeed
{
    E_SECTION_SPEED_VERY_SLOW = 0,
    E_SECTION_SPEED_SLOW      = 1,
    E_SECTION_SPEED_NORMAL    = 2,
    E_SECTION_SPEED_FAST      = 3,
    E_SECTION_SPEED_VERY_FAST = 4,
    E_SECTION_SPEED_COUNT     = 5
};

// Number of corners / edges of an AISection's convex footprint polygon. The X360
// IsInside @0x82677058 / PassesThrough @0x826772A8 walk mpaCorners with an 8-byte
// (Vector2) stride, seed the wrap-around edge from corner[3] (lfs 0x18/0x1C off the
// corner base) and terminate the loop at offset 0x20 == 4 * 8 -- i.e. exactly 4
// corners. The inlined GetCorner bounds-assert string is
// "liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES", which names this
// constant directly. Value attested by the asm loop bound (cmpwi ..,4 / cmpwi r,0x20).
const s32 KI_AI_SECTION_EDGES = 4;

// BrnAI::AISection -- DWARF AISectionsData.h:339 (members :462-473); X360 24-byte stride.
struct AISection
{
    // -------------------------------------------------------------------------
    // AISection::Vector2 -- the PACKED 2D point type of the section footprint.
    //
    // ⚠️ NOT rw::math::vpu::Vector2, and deliberately NESTED. The DWARF declares it inside
    // this struct (`typedef Vector2Template<float> Vector2;`, AISectionsData.h; the
    // FontChar::/SmoothStep:: prefixes elsewhere in the dump are namespace-merge artifacts),
    // i.e. a plain {x, y} pair -- 8 bytes. The X360 agrees three times over: IsInside
    // @0x82677058 / PassesThrough @0x826772A8 walk mpaCorners with an 8-byte stride and
    // terminate at offset 0x20 == 4 * 8; GetMiddle @0x826771D0 reads the four X lanes at
    // +0/+8/+0x10/+0x18 and the four Z lanes at +4/+0xC/+0x14/+0x1C; and every section's
    // corner block in the shipped AI.DAT is exactly 32 bytes of eight consecutive floats.
    //
    // The unqualified `Vector2` (BrnCommonTypes.h) is the 16-byte SIMD register alias, which
    // the REST of namespace BrnAI really does use (RouteMapModuleIO's ExtrapolatedRouteRequest
    // pins mCarPosition/mCarDirection at +0x10/+0x20 on 16-byte lanes). Keeping this one
    // nested is what lets both be right -- hoisting it to namespace scope would silently
    // re-stride those request records.
    // -------------------------------------------------------------------------
    struct Vector2
    {
        f32 x;
        f32 y;
    };
    CGS_STATIC_ASSERT((sizeof(Vector2) == 8), "AISection::Vector2 is the packed 2-float corner type");

    // Native pointer and scalar offsets, checked below.
    Portal*       mpaPortals;       // X360 +0   :462
    BoundaryLine* mpaNoGoLines;     // X360 +4   :463
    Vector2*      mpaCorners;       // X360 +8   :464 (KI_AI_SECTION_EDGES packed 2-float corners)
    u32           mId;              // X360 +12  :465 (AISection::AISectionId == u32)
    s16           miSpanIndex;      // X360 +16  :467 (Road::SpanIndex == int16_t)
    u16           muNumNoGoLines;   // X360 +18  :468
    u8            mu8NumPortals;    // X360 +20  :470
    u8            muSpeed;          // X360 +21  :471
    u8            mu8eDistrict;     // X360 +22  :472
    u8            mx8Flags;         // X360 +23  :473
    Vector3 GetMiddle() const;      // :343 (defined in the AISection TU)

    // Load-time pointer relocation. X360 @0x8267D8C8 / @0x8267D978: rebases mpaPortals
    // (then each Portal's mpaBoundaryLines) and mpaNoGoLines UNDER A NULL GUARD, and
    // mpaCorners UNCONDITIONALLY. Bodied in AISectionsData.cpp.
    void FixUp(const rw::Resource& lBaseResource);
    void FixDown(void* lpBaseData);

    // True when this section must not be used as a reset-on-track link target (DWARF
    // AISectionsData.h:374): reads mx8Flags @+23 and returns true if either bit 0x01 or bit 0x40
    // is set. Header-inline: DecFIGS has no out-of-line body in AISectionsData.cpp (it is emitted
    // in BrnWorldAIUnity's CU), ARTIST inlines it in BuildAISectionPointMap (0x8267A7E4) and in
    // the first call of UpdateResetOnTrackSectionUsingCurrentSection (0x82786540), and keeps one
    // out-of-line copy in the world AI unity's range, @0x8276AC18, for the second call (0x82786574).
    bool IsUnsuitableForResetOnTrackLink() const { return IsShortcut() || IsAIShortcut(); }   // :374

    // Return the luPortalIndex'th portal of this section. X360 @0x8230F5D0: bounds-checks
    // luPortalIndex against mu8NumPortals (+20) firing a streamed dev-assert on overrun,
    // then returns &mpaPortals[luPortalIndex] (Portal is a 20-byte struct).
    const Portal* GetPortal(u8 luPortalIndex) const;

    // DWARF AISectionsData.h:362 / :365, header-inline (:894/:895): ARTIST inlines both in
    // BrnAIDebugUtils::DrawSectionHNGGeometry (0x82774684..0x827746B8 and 0x827745DC).
    const BoundaryLine* GetHNGLine(u16 luHNGLineIndex) const
    {
        CGS_ASSERT_AT(luHNGLineIndex < muNumNoGoLines, "luHNGLineIndex < muNumNoGoLines",
                      "..\\..\\..\\SharedClasses\\AI/AISectionsData.h", 894);

        return &mpaNoGoLines[luHNGLineIndex];
    }
    s32 GetHNGLineCount() const { return muNumNoGoLines; }
    // DWARF AISectionsData.h:368 (assert :907): ARTIST 0x827697C4..0x827697F0 tests the byte and loads it again for the value.
    SectionSpeed GetSectionSpeed() const
    {
        CGS_ASSERT_AT(muSpeed < E_SECTION_SPEED_COUNT, "muSpeed < E_SECTION_SPEED_COUNT", CGS_ARTIST_AISECTIONSDATA_H_FILE, 907);
        return static_cast<SectionSpeed>(muSpeed);
    }
    u8  GetPortalCount() const { return mu8NumPortals; }     // DWARF AISectionsData.h dump line 251

    // DWARF AISectionsData.h:308 (body :1094), header-inline without an assert: ResetOnTrackManager::ComputeAISectionWidth 0x82778250 expands it.
    ::Vector2 GetCorner(s32 liCornerIndex) const
    {
        CGS_ASSERT_AT(liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES, "liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES",
                      CGS_ARTIST_AISECTIONSDATA_H_FILE, 1093);

        return ::Vector2(mpaCorners[liCornerIndex].x, mpaCorners[liCornerIndex].y);
    }

    // DWARF AISectionsData.h:311 / :314 (bodies :1109/:1110 and :1125/:1126), header-inline: ARTIST inlines both in
    // AIDebugComponent::DrawAISectionEdge (0x8277F48C..0x8277F508). The packed corner's second word is the ground Z.
    f32 GetCornerX(s32 liCornerIndex) const
    {
        CGS_ASSERT_AT(liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES, "liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES",
                      CGS_ARTIST_AISECTIONSDATA_H_FILE, 1109);

        return mpaCorners[liCornerIndex].x;
    }
    f32 GetCornerZ(s32 liCornerIndex) const
    {
        CGS_ASSERT_AT(liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES, "liCornerIndex >= 0 && liCornerIndex < KI_AI_SECTION_EDGES",
                      CGS_ARTIST_AISECTIONSDATA_H_FILE, 1125);

        return mpaCorners[liCornerIndex].y;
    }

    // Convex point-in-polygon test of (lfX, lfY) against the section's KI_AI_SECTION_EDGES
    // corner footprint (the world (x, z) ground plane). X360 @0x82677058.
    bool IsInside(f32 lfX, f32 lfY) const;

    // True if the 2D segment lStart->lEnd enters this section (either endpoint inside, or it
    // crosses a polygon edge with the query parameter in [0,1] and the edge parameter >= 0).
    // X360 @0x826772A8.
    bool PassesThrough(rw::math::vpu::Vector2 lStartPos, rw::math::vpu::Vector2 lEndPos) const;

    // ---- ADDITIVE (aiwave A6, 2026-09-03; DWARF AISectionsData.h:377 / :380) --------------
    // The two mx8Flags tests every inlined caller emits in the DWARF order IsShortcut,
    // IsAIShortcut: `clrlwi r11,r11,31` (bit 0x01) then `extrwi r11,r10,1,25` (bit 0x40) --
    // RacingLineGenerator::ExtrapolateRouteBackwards @0x827825F4..0x8278262C (DWARF locals
    // lbUseShortcuts / lbUseAIShortcuts, BrnRacingLineGenerator.cpp:3092/:3093), Forwards
    // @0x82781B48..0x82781B64, and IsUnsuitableForResetOnTrackLink @0x8276AC18 above, which is
    // exactly IsShortcut() || IsAIShortcut(). Inline so no other TU has to grow.
    bool IsShortcut() const   { return (mx8Flags & 0x01) != 0; }   // :377
    bool IsAIShortcut() const { return (mx8Flags & 0x40) != 0; }   // :380
    // DWARF AISectionsData.h:383 / :386 over KX_SECTION_FLAG_NO_RESET = 2 (:60) / KX_SECTION_FLAG_IN_AIR = 4 (:61),
    // header-inline. ResetOnTrackManager::UpdateResetOnTrackSectionUsingRoute calls IsInAir (0x82786100: `rlwinm r9,r10,0,29,29`
    // bit 0x4) and then tests bit 0x2 without IsNoReset (DWARF call list); RouteMapDebugComponent::DrawDeadEndsInMap calls IsNoReset.
    bool IsNoReset() const    { return (mx8Flags & 0x02) != 0; }   // :383
    bool IsInAir() const      { return (mx8Flags & 0x04) != 0; }   // :386
    // ADDITIVE (crash parity G07-D2, 2026-09-22): DWARF AISectionsData.h:290 over
    // KX_SECTION_FLAG_JUNCTION = 16 (:69). ResetOnTrackManager::ScanForwardsAndAlongJunction
    // tests it inline at 0x82785488..0x82785494 (`lbz 0x17 ; rlwinm r11,r11,0,27,27`).
    bool IsJunction() const   { return (mx8Flags & 0x10) != 0; }   // :290
    // DWARF AISectionsData.h:392 (flag 32, h:72) / :395 (flag 128, h:78) / :371, header-inline: StreetManager::WalkAISection
    // tests bits 0x01, 0x40, 0x04 and 0x20 in place, UpdateUpcomingStreets bit 0x80 (0x82350D10..0x82350D20).
    bool IsTerminator() const { return (mx8Flags & 0x20) != 0; }
    bool IsInterstateExit() const { return (mx8Flags & 0x80) != 0; }
    bool IsUnsuitableForRoadSigns() const { return IsShortcut() || IsAIShortcut() || IsInAir() || IsTerminator(); }
    // DWARF AISectionsData.h:389 / :392 over KX_SECTION_FLAG_SPLIT = 8 / KX_SECTION_FLAG_TERMINATOR = 32 (GetSectionTypeColour 0x82768120).
    bool IsSplit() const      { return (mx8Flags & 0x08) != 0; }   // :389
    // DWARF AISectionsData.h:395 over KX_SECTION_FLAG_AI_INTERSTATE_EXIT = 128, and :401 (Road::SpanIndex): DrawAISectionMap
    // 0x8278CAD0 / 0x8278CA90.
    s16  GetSpanIndex() const { return miSpanIndex; }                  // :401
    // DWARF AISectionsData.h:404, header-inline: AStar::Compute reads it (ARTIST 0x82774ECC lwz 0xC).
    u32  GetId() const        { return mId; }                      // AISection::AISectionId == u32
};

// KU_AI_SECTIONS_DATA_VERSION (DWARF AISectionsData.h). NOTE the console's
// AISectionsData::FixUp does NOT check it (unlike TrafficData::FixUp) -- kept for the
// consumers that do.
const u32 KU_AI_SECTIONS_DATA_VERSION = 12;

// BrnAI::AISectionsData -- DWARF AISectionsData.h:568 (members :637-650); X360 64 bytes.
struct AISectionsData
{
    AISection*        mpaSections;            // X360 +0   :637
    SectionResetPair* mpaSectionResetPairs;   // X360 +4   :638
    f32               mafSectionMinSpeeds[5]; // X360 +8   :640
    f32               mafSectionMaxSpeeds[5]; // X360 +28  :641
    u32               muNumSections;          // X360 +48  :643
    u32               muNumSectionResetPairs; // X360 +52  :644
    u32               muVersion;              // X360 +56  :646
private:
    u32               muSizeInBytes;          // X360 +60  :650 (private)
public:
    // Load-time pointer relocation. X360 @0x8267DA28 / @0x8267DAA0, reached through
    // AISectionsResourceType::FixUp @0x8267DB28 (`mr r3,r4; mr r4,r5; b ...`), which forwards
    // the rw::Resource so the body can read the block base out of it.
    void FixUp(const rw::Resource& lBaseResource);
    void FixDown(void* lpBaseData);

    u32              GetSizeInBytes() const { return muSizeInBytes; }   // :590 -- replaces the raw +60 read
    const AISection* GetAISection(u32 luSectionIndex) const;           // :594 (DWARF const drift)
    // :597. The u16 return truncates the u32 member: ARTIST's `lwz +0x30 ; clrlwi 16` in every
    // `luDestinationSectionIndex < lpAISectionData->GetAISectionCount()` assert (RouteRequestManager
    // :290 / :436, ARTIST 0x82788FB0 / 0x82791500).
    u16              GetAISectionCount() const { return static_cast<u16>(muNumSections); }
    // DWARF AISectionsData.h:601 / :604. The u16 return truncates the u32 member, as GetAISectionCount
    // does (ResetOnTrackManager::UpdateResetOnTrackSectionUsingCurrentSection ARTIST 0x82786398:
    // `lwz +0x34 ; clrlwi 16`); the indexed getter's assert is inlined at 0x827863CC (AISectionsData.h:1215).
    const SectionResetPair* GetSectionResetPair(u32 luSectionResetPair) const;   // :601
    const Portal*    GetPortal(u32 luSectionIndex, u8 luPortalIndex) const;      // header-inline, body below
    u16              GetSectionResetPairCount() const { return static_cast<u16>(muNumSectionResetPairs); }   // :604
    Vector3          GetMiddle(u16 luSectionIndex) const;              // :613
    f32              GetMinSectionSpeed(SectionSpeed leSectionSpeed) const { return mafSectionMinSpeeds[leSectionSpeed]; }   // :631
    f32              GetMaxSectionSpeed(SectionSpeed leSectionSpeed) const { return mafSectionMaxSpeeds[leSectionSpeed]; }   // :635

    // Spatial-lookup pair (bodied in AISectionsData.cpp). BuildAISectionPointMap @0x8267A688
    // allocates the grid index out of the supplied LinearMalloc; FindNearestAISection
    // @0x82676CC0 (the point-map overload, :623) returns the original index of the section
    // whose middle is closest to the query position.
    AISectionPointMap* BuildAISectionPointMap(CgsMemory::LinearMalloc* lpMalloc) const;  // :626
    u16                FindNearestAISection(Vector3 lPosition, AISectionPointMap* lpMap) const; // :623
    // :447, the linear search without a point map (ARTIST 0x8267A588; bodied in AISectionsData.cpp:582).
    u16                FindNearestAISection(const Vector3 lPosition) const;
};

// BrnAI::EResetSpeedType -- DWARF AISectionsData.h:14 (values verbatim). The reset speed a
// SectionResetPair / an AICar's reset-on-track section carries (AICar::meResetSpeedType
// @+0x14D0; AICar::Reset stores E_RESET_SPEED_TYPE_COUNT there). Added additively by the
// AICar::Update wave (2026-09-03); SectionResetPair::meResetSpeed below is left as u32.
enum EResetSpeedType
{
    E_RESET_SPEED_TYPE_CUSTOM                = 0,
    E_RESET_SPEED_TYPE_NONE                  = 1,
    E_RESET_SPEED_TYPE_SLOW                  = 2,
    E_RESET_SPEED_TYPE_FAST                  = 3,
    E_RESET_SPEED_TYPE_SLOW_NORTH_FACE       = 4,
    E_RESET_SPEED_TYPE_SLOW_SOUTH_FACE       = 5,
    E_RESET_SPEED_TYPE_SLOW_EAST_FACE        = 6,
    E_RESET_SPEED_TYPE_SLOW_WEST_FACE        = 7,
    E_RESET_SPEED_TYPE_SLOW_REVERSE          = 8,
    E_RESET_SPEED_TYPE_STOP_REVERSE          = 9,
    E_RESET_SPEED_TYPE_STOP_NORTH_FACE       = 10,
    E_RESET_SPEED_TYPE_STOP_SOUTH_FACE       = 11,
    E_RESET_SPEED_TYPE_STOP_EAST_FACE        = 12,
    E_RESET_SPEED_TYPE_STOP_WEST_FACE        = 13,
    E_RESET_SPEED_TYPE_STOP_NORTH_EAST_FACE  = 14,
    E_RESET_SPEED_TYPE_STOP_SOUTH_WEST_FACE  = 15,
    E_RESET_SPEED_TYPE_NONE_AND_IGNORE       = 16,
    E_RESET_SPEED_TYPE_WEST_AND_IGNORE       = 17,
    E_RESET_SPEED_TYPE_REVERSE_AND_IGNORE    = 18,
    E_RESET_SPEED_TYPE_REVERSE_AND_IGNORE_SLOW = 19,
    E_RESET_SPEED_TYPE_COUNT                 = 20,
};

// BrnAI::SectionResetPair -- a start section plus the section a reset sends you to
// (DWARF AISectionsData.h). No pointers; stride 8 on both target and host. This header
// is its only home.
struct SectionResetPair
{
    u32 meResetSpeed;          // BrnAI::EResetSpeedType
    u16 muStartSectionIndex;
    u16 muResetSectionIndex;

    // DWARF AISectionsData.h:510 / :513. IgnoreForSubsequentPairs is the four-way test
    // UpdateResetOnTrackSectionUsingCurrentSection runs at ARTIST 0x82786428..0x82786454
    // (cmplwi 0x10 / 0x11 / 0x12 / 0x13, in that order, materialised as a bool).
    EResetSpeedType GetResetSpeed() const { return static_cast<EResetSpeedType>(meResetSpeed); }   // :510
    bool IgnoreForSubsequentPairs() const                                                          // :513
    {
        return meResetSpeed == E_RESET_SPEED_TYPE_NONE_AND_IGNORE
            || meResetSpeed == E_RESET_SPEED_TYPE_WEST_AND_IGNORE
            || meResetSpeed == E_RESET_SPEED_TYPE_REVERSE_AND_IGNORE
            || meResetSpeed == E_RESET_SPEED_TYPE_REVERSE_AND_IGNORE_SLOW;
    }
};

// GetAISection is header-inline (its assert's file is AISectionsData.h, line 1201 at ARTIST
// 0x8230F700): the XDK inlines it into most callers and keeps one out-of-line copy, 0x8230F6D0.
inline const AISection* AISectionsData::GetAISection(u32 luSectionIndex) const
{
    CGS_ASSERT_AT(luSectionIndex < muNumSections, "luSectionIndex < muNumSections",
                  CGS_ARTIST_AISECTIONSDATA_H_FILE, 1201);

    return &mpaSections[luSectionIndex];
}

// GetPortal is header-inline (DWARF lists it in RouteMapModule::ProcessExtrapolatedRoute; PS3 lines AISectionsData.h:1230 / :1231
// with GetAISection's :1201 inside; ARTIST 0x8278C59C..0x8278C5F8).
inline const Portal* AISectionsData::GetPortal(u32 luSectionIndex, u8 luPortalIndex) const
{
    CGS_ASSERT_AT(luSectionIndex < muNumSections, "luSectionIndex < muNumSections",
                  CGS_ARTIST_AISECTIONSDATA_H_FILE, 1230);

    return GetAISection(luSectionIndex)->GetPortal(luPortalIndex);
}

// GetSectionResetPair is header-inline (its assert's file is AISectionsData.h, line 1215 at ARTIST
// 0x827863CC, inlined in UpdateResetOnTrackSectionUsingCurrentSection).
inline const SectionResetPair* AISectionsData::GetSectionResetPair(u32 luSectionResetPair) const
{
    CGS_ASSERT_AT(luSectionResetPair < muNumSectionResetPairs, "luSectionResetPair < muNumSectionResetPairs",
                  CGS_ARTIST_AISECTIONSDATA_H_FILE, 1215);

    return &mpaSectionResetPairs[luSectionResetPair];
}

// GetMiddle is header-inline too (assert at AISectionsData.h:683, ARTIST 0x82764450); the one
// out-of-line copy, 0x82764370, forwards to AISection::GetMiddle on the indexed section.
inline Vector3 AISectionsData::GetMiddle(u16 luSectionIndex) const
{
    CGS_ASSERT_STREAM_AT(luSectionIndex < muNumSections,
                         "Can't access section " << luSectionIndex << ", only got " << muNumSections << ".",
                         CGS_ARTIST_AISECTIONSDATA_H_FILE, 683);

    return mpaSections[luSectionIndex].GetMiddle();
}

// ---- ARTIST resource layouts -----------------------------------------------------
// (Portal / BoundaryLine are pinned in their own owning headers,
//  GameSource/World/AI/BrnAIPortal.h and BrnAIBoundaryLine.h.)
CGS_STATIC_ASSERT((offsetof(AISection, mpaCorners)  == 0x08), "AISection::mpaCorners");
CGS_STATIC_ASSERT((offsetof(AISection, mId)         == 0x0C), "AISection::mId");
CGS_STATIC_ASSERT((offsetof(AISection, mx8Flags)    == 0x17), "AISection::mx8Flags");
CGS_STATIC_ASSERT((sizeof(AISection) == 0x18), "X360 AISection stride");
CGS_STATIC_ASSERT((sizeof(SectionResetPair) == 8), "SectionResetPair stride");
CGS_STATIC_ASSERT((offsetof(AISectionsData, mafSectionMinSpeeds) == 0x08), "AISectionsData::mafSectionMinSpeeds");
CGS_STATIC_ASSERT((offsetof(AISectionsData, muNumSections)       == 0x30), "AISectionsData::muNumSections");
CGS_STATIC_ASSERT((sizeof(AISectionsData) == 0x40), "X360 AISectionsData size");

class AISectionsResourceType : public CgsResource::Type
{
public:
    uint32_t                        GetTypeID() const ;
    void                            FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void                            FixUp(void* lpResource, const rw::Resource& lrResource) const ;
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
};
}

namespace BrnAI {
    // 0x8230F5D0 -- return the luPortalIndex'th portal of this section.
    //
    // asm: lbz r11, 0x14(r27) reads mu8NumPortals (@+20); if luPortalIndex >= that it
    // fires the dev-assert, building the diagnostic with the StrStream operator<<(int)
    // overloads ("Trying to access portal " << index << " when only " << count <<
    // " available."). The hit path computes 20*index + *this == &mpaPortals[index]
    // (Portal is a 20-byte struct: slwi r11,r28,2 + add r28 + slwi 2 == *20). The
    // X360-baked d:\p4 path/line (AISectionsData.h:880, li r5,0x370) is kept on the
    // FireAssert call, matching the committed AISectionsResourceType::GetMiddle precedent.
    inline const Portal* AISection::GetPortal(u8 luPortalIndex) const
    {
        if (luPortalIndex >= mu8NumPortals)
        {
            // ARTIST holds the assert mutex while streaming into the shared message buffer.
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStream << "Trying to access portal " << static_cast<s32>(luPortalIndex)
                    << " when only " << static_cast<s32>(mu8NumPortals) << " available.";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION("..\\..\\..\\SharedClasses\\AI/AISectionsData.h", 880)); // ARTIST 0x8230F6AC
            CgsDev::Assert::EndAssert();
        }

        return &mpaPortals[luPortalIndex];
    }
}

#endif
