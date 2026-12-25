#pragma once

// =============================================================================
// BrnTrafficSection.h  (OWNING HEADER for the BrnTraffic traffic-graph value types)
//
// DWARF home (references/DecFIGS/dwarfdump/SharedClasses/Traffic/BrnTrafficSection.h)
// of the BrnTraffic traffic-graph value types. This slice owns:
//
//   BrnTraffic::LaneRung   (struct @ BrnTrafficSection.h:50)  -- GetRightVector @ 0x821F4A88
//   BrnTraffic::Section    (struct @ BrnTrafficSection.h:106) -- the section accessor family:
//       GetNumSegments                  @ 0x821F4B78
//       CalcPositionAtParameter         @ 0x821F4BD8
//       GetGlobalRungForSegment         @ 0x821F5068
//       CalcSignedDistanceAlongSection  @ 0x82705BC0
//
// The X360 bakes this file's path into every assert in the accessor family
// ("...\\SharedClasses\\traffic\\BrnTrafficSection.h", the original line numbers
// shown per-method), confirming the home. Sibling value types (Neighbour / Side /
// SectionSpan / SectionFlow) and the not-yet-bodied Section methods are still owned
// elsewhere; only the members LaneRung and Section need for this batch are defined.
// GROW this header with those siblings/methods when they land -- never redefine
// LaneRung or Section.
//
// Section LAYOUT (DWARF-authoritative, BrnTrafficSection.h:106..130): the exact
// member list below (names/order verified against the DWARF dump). The X360 sizes
// the record to 48 bytes (proven by BrnTrafficHull::GetSection's index*48 stride),
// so a 4-byte tail pad follows mfLength (natural member sum reaches +44). The
// accessor asm reads *(this+0)=muRungOffset (lwz 0) and *(this+4)=muNumRungs (lbz 4),
// exactly the +0 / +4 offsets this layout produces.
//
// GUARD: this real definition sets BRNTRAFFIC_SECTION_DEFINED, so the 48-byte
// placeholder `struct Section` in BrnTrafficHull.h yields to it whenever this header
// is included first.
// =============================================================================

#include "BrnCommonTypes.h"               // Vector3, VecFloat (= rw::math::vpu::Vector3 / Vector4)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT (GetNumSegments)
#include "BrnTrafficSharedConstants.h"    // BrnTraffic::Side (FindNeighbourForRung arg)
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include "rw/math/fpu/constants.h"
#include "rw/math/vpu/vector3_operation.h"
#include <cstddef>                        // offsetof (host layout static_asserts)

#define CGS_ARTIST_FILE_BRNTRAFFICSECTION_H "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h"

namespace BrnTraffic
{
    struct Hull;   // fwd: FindNeighbourForRung takes a (const Hull*); real home BrnTrafficHull.h

    // BrnTrafficSection.h:81 -- a cross-hull lane join. Two adjacent hulls that share a
    // stretch of lane record, per neighbour, the target section plus how our rungs map onto
    // theirs (WorldMap::WalkLaneLeft converts our rung/parameter into the neighbour's frame:
    // theirStart + (ours - ourStart)). 4-byte record (X360 GetNeighbour stride == 4).
    struct Neighbour
    {
        u8 muSection;        // +0  (:83)  neighbour section index in the target hull
        u8 muSharedLength;   // +1  (:84)
        u8 muOurStartRung;   // +2  (:85)  first shared rung on our section
        u8 muTheirStartRung; // +3  (:86)  first shared rung on the neighbour section

        // BrnTrafficSection.h:92 -- own TU (not this slice); declaration only.
        f32 ConvertOurParameterToTheirs(f32 lfParameter) const;
    };

    // A run of sections sharing one vehicle budget (Section::
    // muSpanIndex selects it). 8-byte record: Hull::GetSectionSpan indexes the hull's span
    // table at an 8-byte stride and reads the u16 budget at +0.
    struct SectionSpan
    {
        u16 GetMaxVehicleCount() const           { return muMaxVehicles; }
        f32 GetMaxVehicleCountReciprocal() const { return mfMaxVehicleRecip; }

        // DWARF BrnTrafficSection.h:274 / :279: header-inline endian shims. The record holds no pointer
        // and ARTIST emits no code for them (Hull::FixUp 0x827620A0 walks the spans and emits nothing
        // for the walk), as for the other serialised element types' FixUp / FixDown / EndianSwap.
        void FixUp(const void*)                  {}
        void FixDown(const void*)                {}

    private:
        u16 muMaxVehicles;       // +0x00
        f32 mfMaxVehicleRecip;   // +0x04
    };

    // BrnTrafficSection.h:50 -- a lane "rung": the two cross-lane endpoints that span
    // one lane at one point along a section. maPoints[0]/[1] are the left/right (or
    // start/end) endpoints; their difference is the lateral "right" direction.
    struct LaneRung
    {
        // BrnTrafficSection.h:52 -- the two rung endpoints (16-byte SIMD lanes).
        Vector3 maPoints[2];

        // BrnTrafficSection.h:57 / :61 / :65 -- attested members.
        // EndianSwap is declared only.
        Vector3 GetCentrePos() const;    // :57
        Vector3 GetRightVector() const;  // :61  (@ 0x821F4A88)
        void    EndianSwap();            // :65
    };

    // DecFIGS BrnTrafficSection.h:314: the middle of the rung (ARTIST 0x82207BE4..0x82207BF8, inlined).
    inline Vector3 LaneRung::GetCentrePos() const
    {
        return rw::math::vpu::Lerp(maPoints[0], maPoints[1], rw::math::vpu::GetVecFloat_Half());
    }

    // DecFIGS BrnTrafficSection.h:327–328. ARTIST calls this body at 0x82207BFC.
    inline Vector3 LaneRung::GetRightVector() const
    {
        const Vector3 lDiff = rw::math::vpu::Subtract(maPoints[1], maPoints[0]);
        // ARTIST 0x82001770 holds the SDK's EPSILON (0x34000000) for the VecFloat tolerance.
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(lDiff, VecFloat(rw::math::fpu::EPSILON)), "!RwMath::IsZero( lDiff )",
            "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h", 328);
        return rw::math::vpu::Normalize(lDiff);
    }

    // BrnTrafficSection.h:106 -- one directed lane section of the traffic graph.
    // 48-byte record (DWARF members below; X360 GetSection stride == 48).
#ifndef BRNTRAFFIC_SECTION_DEFINED
#define BRNTRAFFIC_SECTION_DEFINED
    struct Section
    {
        u32 muRungOffset;            // +0x00  (:108)  first global rung of this section
        u8  muNumRungs;              // +0x04  (:109)  rung count (GetNumSegments = this-1)
        u8  muStopLineOffset;        // +0x05  (:111)
        u8  muNumStopLines;          // +0x06  (:112)
        u8  muSpanIndex;             // +0x07  (:113)
        u16 mauForwardHulls[3];      // +0x08  (:115)
        u16 mauBackwardHulls[3];     // +0x0E  (:116)
        u8  mauForwardSections[3];   // +0x14  (:117)
        u8  mauBackwardSections[3];  // +0x17  (:118)
        u8  muTurnLeftProb;          // +0x1A  (:120)
        u8  muTurnRightProb;         // +0x1B  (:121)
        u16 muNeighbourOffset;       // +0x1C  (:123)
        u8  muLeftNeighbourCount;    // +0x1E  (:124)
        u8  muRightNeighbourCount;   // +0x1F  (:125)
        u8  muChangeLeftProb;        // +0x20  (:126)
        u8  muChangeRightProb;       // +0x21  (:127)
        u8  maPad22[2];              // +0x22  (alignment hole before mfSpeed)
        f32 mfSpeed;                 // +0x24  (:129)
        f32 mfLength;                // +0x28  (:130)
        u8  maPad44[4];              // +0x2C  (tail pad to the X360's 48-byte footprint)

        // -- BrnTrafficSection.h:138 accessor family (this batch) --------------------
        // A "segment" is the span between two adjacent rungs; a section with muNumRungs
        // rungs therefore has muNumRungs-1 segments.
        u32   GetNumSegments() const;                                                     // :138  @ 0x821F4B78 (body below)

        // Position along the lane at fractional parameter lfParamAlong within luSegment,
        // interpolated from the global rung table lpaGlobalRungs.
        void  CalcPositionAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParamAlong,   // :146  @ 0x821F4BD8
                                      u32 luSegment, Vector3& lOutPosition) const;

        // Lane tangent (forward direction) at the parameter; same rung-table sampling as
        // CalcPositionAtParameter. Consumed by BrnDirector::WorldMap::GetSafePositionNearest.
        void  CalcDirectionAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParamAlong,  // :150 (DWARF)
                                       u32 luSegment, Vector3& lOutDirection) const;

        // Full lane frame (position + forward + up) at the parameter. WorldMap uses the
        // position and the up vector (drops the safe camera point 2.25 below the lane).
        void  CalcTransformAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParamAlong,  // :170  @ 0x82219030
                                       u32 luSegment, Vector3& lOutPosition,
                                       Vector3& lOutDirection, Vector3& lOutRight) const;
        void  CalcTransformAtParameter(const LaneRung& lRung0, const LaneRung& lRung1, VecFloat lfParamAlong,  // :181  @ 0x82207998
                                       u32 luSegment, Vector3& lOutPosition,
                                       Vector3& lOutDirection, Vector3& lOutRight) const;

        // First neighbouring section reachable from luRung on the given side, or 0xFFFF if
        // none. lpHull owns the neighbour table. Consumed by WorldMap::WalkLaneLeft.
        u16   FindNeighbourForRung(u32 luRung, Side leSide, const Hull* lpHull) const;    // :129 (DWARF)

        // Global (whole-graph) rung id of the given local segment index.
        s32   GetGlobalRungForSegment(VecFloat lfParamAlong, u32 luSegment) const;             // :160  @ 0x821F5068

        // Signed arc-length from (lfParamA, luSegmentA) to (lfParamB, luSegmentB) along
        // this section, using the shared cumulative rung-length table.
        f32   CalcSignedDistanceAlongSection(f32 lfParamA, u32 luSegmentA,                // :204  @ 0x82705BC0
                                             f32 lfParamB, u32 luSegmentB,
                                             const f32* lpafRungLengths) const;

        // Walk lfDistanceForward metres along the lane from lfStartParam and return the
        // parameter you land on. lpafCumulativeLengths is the SECTION-LOCAL slice
        // (Hull::GetRungLengthsForSection), so the console indexes it without muRungOffset.
        f32   CalcParamFromStartParamAndDistanceAlongSection(                             // @ 0x8270FF58
                  f32 lfStartParam, f32 lfDistanceForward,
                  const f32* lpafCumulativeLengths) const;

        // First stop-line of this section strictly ahead of lfParam, as a HULL-WIDE index
        // (muStopLineOffset + local), or KU_INVALID_STOPLINE. @ 0x82752A38 (DWARF :118).
        const u32 FindNextStopLineIndex(f32 lfParamAlong, const Hull* lpOwningHull) const;

        // -- BrnTrafficSection.h siblings this batch depends on (bodied elsewhere) ----
        // Arc-length from the section start to (lfParam, luSegment). Declared here so
        // CalcSignedDistanceAlongSection can call it; bodied in its own slice.
        f32   CalcDistanceAlongSection(f32 lfParam, u32 luSegment,                        // :188
                                       const f32* lpafRungLengths) const;

        // DWARF BrnTrafficSection.h:195 `float32_t CalcDistanceFromEndOfSection(float32_t, uint32_t, const float32_t *) const`:
        // header-inline (ARTIST holds no function of that name; DoesParamNeedToStopForStopline, FindFirstParamAfterPos and
        // FindNearestParamInFront read the length after CalcDistanceAlongSection returns: `bl 0x82705900 ; lfs f0,0x28(r28) ;
        // fsubs f0,f0,f1`, FindFirstParamAfterPos 0x82723CC4..0x82723CCC).
        f32   CalcDistanceFromEndOfSection(f32 lfParam, u32 luSegment, const f32* lpafRungLengths) const
        {
            return mfLength - CalcDistanceAlongSection(lfParam, luSegment, lpafRungLengths);
        }
    };

    // Host layout contract with tools/assets/bundles/lane_transcode.py's emitter. Section
    // holds NO pointers (muRungOffset / muNeighbourOffset / muStopLineOffset are indices
    // into the owning Hull's tables), so its stride is identical on target and host -- and
    // the 48-byte footprint is load-bearing for Hull::GetSection's `&mpaSections[i]`.
    CGS_STATIC_ASSERT((offsetof(Section, mfSpeed)  == 0x24), "Section::mfSpeed");
    CGS_STATIC_ASSERT((offsetof(Section, mfLength) == 0x28), "Section::mfLength");
    CGS_STATIC_ASSERT((sizeof(Section) == 48), "Section stride (Hull::GetSection @0x821F52E0 uses 48)");
    CGS_STATIC_ASSERT((sizeof(LaneRung) == 32), "LaneRung stride");
    CGS_STATIC_ASSERT((sizeof(Neighbour) == 4), "Neighbour stride (Hull::GetNeighbour @0x821F5358)");

    // DWARF declares GetNumSegments in the class (BrnTrafficSection.h:138) and ARTIST's assert bakes the header's own
    // path with line 368 (0x821F4BA0 `li r5,0x170`), so the body is an out-of-class inline near the end of the original
    // header; the DWARF dump of BrnTrafficSection.cpp holds no definition of it. ARTIST inlines it (assert included)
    // into the lane queries of BrnDirector::WorldMap and into Traffic code, and keeps one out-of-line copy
    // (0x821F4B78) that only TrafficLaneTruck::MoveAlongTrafficLaneForwards / Backwards,
    // Section::CalcParamFromStartParamAndDistanceAlongSection and TrafficEntityModule::UpdateParams_IncrementParam call.
    // A segment is the span between two adjacent rungs: muNumRungs rungs make muNumRungs - 1 segments.
    inline u32 Section::GetNumSegments() const
    {
        CGS_ASSERT_AT(muNumRungs > 0, "muNumRungs > 0",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h", 368);
        return static_cast<u32>(muNumRungs) - 1;
    }

    // The samplers below are header inlines too: DWARF homes their locals in this header (:599..:726), their asserts bake its
    // path, and ARTIST emits them in the Director unit (0x821F4BD8, 0x821F4DB8, 0x821F5068, 0x82207998, 0x82219030).

    // BrnTrafficSection.h:595 / ARTIST 0x821F4BD8: the lane centre at the parameter.
    inline void Section::CalcPositionAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParamAlong,
                                                 u32 luSegment, Vector3& lOutPosition) const
    {
        CGS_ASSERT_AT(lpaGlobalRungs != NULL, "lpaGlobalRungs != NULL", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 595);
        CGS_ASSERT_AT(luSegment < GetNumSegments(), "luSegment < GetNumSegments()", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 596);
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamAlong.GetFloat()),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamAlong.GetFloat(),
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 597);

        const u32      luRungId       = muRungOffset + luSegment;                              // :599
        const Vector3  lRung0Pt       = lpaGlobalRungs[luRungId].GetCentrePos();               // :601
        const Vector3  lRung1Pt       = lpaGlobalRungs[luRungId + 1].GetCentrePos();           // :602
        const VecFloat lfSegmentParam = lfParamAlong - rw::math::vpu::Floor(lfParamAlong);     // :603
        lOutPosition = rw::math::vpu::Lerp(lRung0Pt, lRung1Pt, lfSegmentParam);
    }

    // BrnTrafficSection.h:623 / ARTIST 0x821F4DB8: the unit direction from one rung centre to the next (no interpolation).
    inline void Section::CalcDirectionAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParamAlong,
                                                  u32 luSegment, Vector3& lOutDirection) const
    {
        CGS_ASSERT_AT(lpaGlobalRungs != NULL, "lpaGlobalRungs != NULL", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 623);
        CGS_ASSERT_AT(luSegment < GetNumSegments(), "luSegment < GetNumSegments()", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 624);
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamAlong.GetFloat()),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamAlong.GetFloat(),
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 625);

        const u32     luRungId = muRungOffset + luSegment;                      // :627
        const Vector3 lRung0Pt = lpaGlobalRungs[luRungId].GetCentrePos();       // :629
        const Vector3 lRung1Pt = lpaGlobalRungs[luRungId + 1].GetCentrePos();   // :630
        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsSimilar(lRung0Pt, lRung1Pt, VecFloat(rw::math::fpu::SMALL_FLOAT)), "Zero length rung " << luSegment,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 632);

        lOutDirection = rw::math::vpu::Normalize(lRung1Pt - lRung0Pt);
    }

    // BrnTrafficSection.h:648 / ARTIST 0x821F5068: the whole-graph rung id of a section segment.
    inline s32 Section::GetGlobalRungForSegment(VecFloat lfParamAlong, u32 luSegment) const
    {
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamAlong.GetFloat()),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamAlong.GetFloat(),
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 648);

        CGS_ASSERT_STREAM_AT(luSegment < GetNumSegments(),
                             "Out-of-range segment index: luSegment=" << luSegment << ", num segs=" << GetNumSegments()
                                 << ", param=" << lfParamAlong.GetFloat(),
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 649);

        const s32 liRungId = static_cast<s32>(muRungOffset + luSegment);   // :652

        CGS_ASSERT_AT(liRungId <= (static_cast<s32>(GetNumSegments() + muRungOffset) - 1),
                   "liRungId <= ( (int32_t)( GetNumSegments() + muRungOffset ) - 1 )",
                   CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 653);

        return liRungId;
    }

    // BrnTrafficSection.h:701 / ARTIST 0x82207998: the lane frame between two rungs. Linear, in spite of what the
    // assert texts say: the rung centres and right vectors are lerped by the fraction of the parameter.
    inline void Section::CalcTransformAtParameter(const LaneRung& lRung0, const LaneRung& lRung1, VecFloat lfParamAlong,
                                                  u32 luSegment, Vector3& lOutPosition,
                                                  Vector3& lOutDirection, Vector3& lOutRight) const
    {
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamAlong.GetFloat()),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamAlong.GetFloat(),
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 703);
        CGS_ASSERT_STREAM_AT(luSegment < GetNumSegments(),
                             "Out-of-range segment index: luSegment=" << luSegment << ", num segs=" << GetNumSegments()
                                 << ", param=" << lfParamAlong.GetFloat(),
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 704);

        const Vector3  lPoint0        = lRung0.GetCentrePos();                                   // :706
        const Vector3  lPoint1        = lRung1.GetCentrePos();                                   // :707
        const VecFloat lfSegmentParam = lfParamAlong - rw::math::vpu::Floor(lfParamAlong);       // :709
        const Vector3  lRight0        = lRung0.GetRightVector();                                 // :711
        const Vector3  lRight1        = lRung1.GetRightVector();                                 // :712
        const Vector3  lRight         = rw::math::vpu::Lerp(lRight0, lRight1, lfSegmentParam);   // :714
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(lRight), "!RwMath::IsZero( lRight )", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 715);

        lOutRight    = rw::math::vpu::Normalize(lRight);
        lOutPosition = rw::math::vpu::Lerp(lPoint0, lPoint1, lfSegmentParam);

        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsSimilar(lPoint0, lPoint1, VecFloat(rw::math::fpu::SMALL_FLOAT)), "Zero length rung " << luSegment,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 720);
        lOutDirection = rw::math::vpu::Normalize(lPoint1 - lPoint0);

        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lOutDirection), "DoSplineInterp gave us invalid vector: " << lOutDirection,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 723);
        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lOutDirection),
                             "DoSplineInterp gave us zero vector for param " << lfParamAlong.GetFloat() << ", muNumRungs = " << muNumRungs,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 724);
        lOutDirection = rw::math::vpu::Normalize(lOutDirection);
    }

    // BrnTrafficSection.h:672 / ARTIST 0x82219030: finds the rung pair of the segment, copies both and asks the form above.
    inline void Section::CalcTransformAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParamAlong,
                                                  u32 luSegment, Vector3& lOutPosition,
                                                  Vector3& lOutDirection, Vector3& lOutRight) const
    {
        CGS_ASSERT_AT(lpaGlobalRungs != NULL, "lpaGlobalRungs != NULL", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 675);

        const s32 liRungId = GetGlobalRungForSegment(lfParamAlong, luSegment);   // :678
        LaneRung  lRung0   = lpaGlobalRungs[liRungId];                           // :680
        LaneRung  lRung1   = lpaGlobalRungs[liRungId + 1];                       // :681

        CalcTransformAtParameter(lRung0, lRung1, lfParamAlong, luSegment, lOutPosition, lOutDirection, lOutRight);
    }
#endif
}

namespace BrnTraffic
{

// BrnTraffic::Section::CalcDistanceAlongSection  @ 0x82705900  -> float32_t
// Arc-length from the section start to (lfParam, luSegment). The table is SECTION-LOCAL:
// 0x82705B5C indexes it with luSegment alone, where the LegacySrc body (BrnTrafficSection.h)
// adds muRungOffset. Its inline caller CalcSignedDistanceAlongSection @0x82705BC0 passes
// the pointer straight through, so both take Hull::GetRungLengthsForSection's slice.
inline f32 Section::CalcDistanceAlongSection(f32 lfParam, u32 luSegment,
                                      const f32* lpafRungLengths) const
{
    // Locals are DWARF BrnTrafficSection.h:391..395 (luRung, lfLength, lfSegmentLength, lfLocalParam).
    // ARTIST 0x827059A4 / 0x82705A6C stream the failing values; the muNumRungs > 0 assert (:368) is the
    // header-inline GetNumSegments()'s own, hit at 0x82705968 and 0x82705B04.
    CGS_ASSERT_STREAM_AT(lfParam >= 0.0f && lfParam <= static_cast<f32>(GetNumSegments()),
                         "Out-of-range param: " << lfParam << ". Num rungs: " << muNumRungs,
                         CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 386);
    CGS_ASSERT_AT(lpafRungLengths != NULL, "lpafCumulativeLengths != NULL",
                  CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 387);
    CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParam),
                         "Mismatched segment & param: s=" << luSegment << ", p=" << lfParam,
                         CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 388);

    // 0x82705B1C..0x82705B34: the shipped table's last entry must be the section length.
    CGS_ASSERT_AT(lpafRungLengths[GetNumSegments()] == mfLength,
                  "lpafCumulativeLengths[GetNumSegments()] == mfLength", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 389);

    const f32 lfLength        = lpafRungLengths[luSegment];
    const f32 lfSegmentLength = lpafRungLengths[luSegment + 1] - lfLength;
    // DWARF calls rw::math::fpu::Floor<float> (the double-precision fsel floor, 0x82705B74..0x82705BA4).
    const f32 lfLocalParam    = lfParam - rw::math::fpu::Floor(lfParam);

    return lfLocalParam * lfSegmentLength + lfLength;   // 0x82705BAC fmadds
}

// BrnTraffic::Section::CalcSignedDistanceAlongSection  @ 0x82705BC0  -> float32_t
// Signed arc-length from (A) to (B) along this section: the distance of B from the section
// start minus the distance of A from the section start, so B ahead of A is positive. Both
// legs share the cumulative rung-length table lpafRungLengths.
inline f32 Section::CalcSignedDistanceAlongSection(f32 lfParamA, u32 luSegmentA,
                                            f32 lfParamB, u32 luSegmentB,
                                            const f32* lpafRungLengths) const
{
    const f32 lfDistB = CalcDistanceAlongSection(lfParamB, luSegmentB, lpafRungLengths);
    const f32 lfDistA = CalcDistanceAlongSection(lfParamA, luSegmentA, lpafRungLengths);
    return lfDistB - lfDistA;
}

} // namespace BrnTraffic

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNTRAFFICSECTION_H_BODY "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h"

namespace BrnTraffic
{
// ----------------------------------------------------------------------------
// BrnTraffic::Neighbour::ConvertOurParameterToTheirs  @0x82705710 (EXPORT HOLE: named bl
// sites in UpdateParams_UpdatePlan @0x82737CE8 and UpdateParams_HandleLaneChanges
// @0x82725880, no per-function JSON). Body as in LegacySrc
// (SharedClasses/Traffic/BrnTrafficSection.h:323), whose three asserts are kept.
// ----------------------------------------------------------------------------
inline f32 Neighbour::ConvertOurParameterToTheirs(f32 lfOurParam) const
{
    CGS_ASSERT_STREAM_AT(lfOurParam >= static_cast<f32>(muOurStartRung),
                         "Parameter has a bad param for lane change: " << lfOurParam, CGS_BRNTRAFFICSECTION_H_BODY, 345);
    CGS_ASSERT_STREAM_AT(lfOurParam < static_cast<f32>(muOurStartRung + muSharedLength),
                         "Parameter has a bad param for lane change: " << lfOurParam, CGS_BRNTRAFFICSECTION_H_BODY, 346);

    f32 lfTheirParam;
    s32 liDelta = muTheirStartRung - muOurStartRung;
    lfTheirParam = lfOurParam + static_cast<f32>(liDelta);

    CGS_ASSERT_STREAM_AT(lfTheirParam >= 0.0f, "Param has negative param after lane change: " << lfTheirParam, CGS_BRNTRAFFICSECTION_H_BODY, 352);
    return lfTheirParam;
}
}

#undef CGS_BRNTRAFFICSECTION_H_BODY

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNTRAFFICSECTION_H_BODY "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h"

namespace BrnTraffic
{
    // BrnTraffic::Section::CalcParamFromStartParamAndDistanceAlongSection  @ 0x8270FF58
    //   -> float32_t (f1), args f1 = lfStartParam, f2 = lfDistanceForward, r6 = the table.
    // LegacySrc counterpart: BrnTrafficSection.h. THREE SHIP DIVERGENCES from it:
    //   * the table is section-local, so the console indexes it with no muRungOffset;
    //   * the forward walk stops one rung earlier (`luRung + 1 < GetNumSegments()`, 0x82710174);
    //   * the local fraction is CLAMPED to [0.001, 0.999] (flt_82013F90 / flt_82008984,
    //     0x827102EC..0x82710304) instead of only asserted about.
    // The asserts' [-0.001, 1.001] window is flt_820BBDD0 / flt_820BBDCC.
    inline f32 Section::CalcParamFromStartParamAndDistanceAlongSection(
            f32 lfStartParam, f32 lfDistanceForward, const f32* lpafCumulativeLengths) const
    {
        // Locals are DWARF BrnTrafficSection.h:430..445 / :483. Every failure path streams its values, as ARTIST
        // does at 0x82710000 (434), 0x82710204 (459), 0x8271032C (472), 0x8271042C (478), 0x82710528 (498) and
        // 0x82710650 (511); the muNumRungs > 0 asserts (:368) belong to the header-inline GetNumSegments().
        CGS_ASSERT_STREAM_AT(lfStartParam >= 0.0f && lfStartParam < static_cast<f32>(GetNumSegments()),
                             "Out-of-range param: " << lfStartParam << ". Num rungs: " << muNumRungs,
                             CGS_BRNTRAFFICSECTION_H_BODY, 434);
        CGS_ASSERT_AT(lpafCumulativeLengths != NULL, "lpafCumulativeLengths != NULL",
                      CGS_BRNTRAFFICSECTION_H_BODY, 435);

        // 0x827100BC fctidz + the double-precision Floor idiom at 0x827100E0..0x82710118.
        const u32 luStartRung  = static_cast<u32>(lfStartParam);
        f32 lfLocalParam = lfStartParam - rw::math::fpu::Floor(lfStartParam);

        f32 lfSegmentLength = lpafCumulativeLengths[luStartRung + 1] - lpafCumulativeLengths[luStartRung];
        f32 lfReturnParam;

        if (lfDistanceForward > 0.0f)
        {
            u32 luRung   = luStartRung + 1;
            f32 lfLength = (1.0f - lfLocalParam) * lfSegmentLength;

            while (lfLength < lfDistanceForward)
            {
                if ((luRung + 1) >= GetNumSegments())
                {
                    break;
                }
                lfSegmentLength = lpafCumulativeLengths[luRung + 1] - lpafCumulativeLengths[luRung];
                lfLength += lfSegmentLength;
                ++luRung;
            }

            lfReturnParam = static_cast<f32>(luRung);
            CGS_ASSERT_STREAM_AT(lfReturnParam <= static_cast<f32>(GetNumSegments()),
                                 "Estimation off the end (F): " << lfReturnParam << " vs " << GetNumSegments(),
                                 CGS_BRNTRAFFICSECTION_H_BODY, 459);
            CGS_ASSERT_AT(lfReturnParam >= 0.0f, "lfReturnParam >= 0.0f", CGS_BRNTRAFFICSECTION_H_BODY, 460);

            if (lfLength > lfDistanceForward)
            {
                lfLocalParam = (lfLength - lfDistanceForward) / lfSegmentLength;
                // -0.001f = 0x820BBDD0, 1.001f = 0x820BBDCC (the window ARTIST compares at 0x827102AC / 0x827102BC).
                CGS_ASSERT_AT(lfLocalParam >= -0.001f && lfLocalParam <= 1.001f,
                              "lfLocalParam >= -0.001f && lfLocalParam <= 1.001f",
                              CGS_BRNTRAFFICSECTION_H_BODY, 466);

                lfLocalParam = rw::math::fpu::Clamp(lfLocalParam, 0.001f, 0.999f);

                lfReturnParam -= lfLocalParam;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (FNL): " << lfReturnParam << " vs " << GetNumSegments()
                                         << ", luStartRung=" << luStartRung << ", lfDistanceForward=" << lfDistanceForward
                                         << ", lfLength=" << lfLength << ", lfLocalParam=" << lfLocalParam,
                                     CGS_BRNTRAFFICSECTION_H_BODY, 472);
            }
            else
            {
                lfReturnParam -= 0.001f;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (FL): " << lfReturnParam << " vs " << GetNumSegments(),
                                     CGS_BRNTRAFFICSECTION_H_BODY, 478);
            }
        }
        else
        {
            s32 liRung        = static_cast<s32>(luStartRung) - 1;
            f32 lfLength      = lfLocalParam * lfSegmentLength;
            const f32 lfBack  = -lfDistanceForward;

            while (lfLength < lfBack)
            {
                if (liRung < 0)
                {
                    break;
                }
                lfSegmentLength = lpafCumulativeLengths[liRung + 1] - lpafCumulativeLengths[liRung];
                lfLength += lfSegmentLength;
                --liRung;
            }

            lfReturnParam = static_cast<f32>(static_cast<u32>(liRung + 1));
            CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                 "Estimation off the end (B): " << lfReturnParam << " vs " << GetNumSegments(),
                                 CGS_BRNTRAFFICSECTION_H_BODY, 498);
            CGS_ASSERT_AT(lfReturnParam >= 0.0f, "lfReturnParam >= 0.0f", CGS_BRNTRAFFICSECTION_H_BODY, 499);

            if (lfLength > lfBack)
            {
                lfLocalParam = (lfLength + lfDistanceForward) / lfSegmentLength;
                // -0.001f = 0x820BBDD0, 1.001f = 0x820BBDCC (the window ARTIST compares at 0x827102AC / 0x827102BC).
                CGS_ASSERT_AT(lfLocalParam >= -0.001f && lfLocalParam <= 1.001f,
                              "lfLocalParam >= -0.001f && lfLocalParam <= 1.001f",
                              CGS_BRNTRAFFICSECTION_H_BODY, 505);

                lfLocalParam = rw::math::fpu::Clamp(lfLocalParam, 0.001f, 0.999f);

                lfReturnParam += lfLocalParam;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (BL): " << lfReturnParam << " vs " << GetNumSegments(),
                                     CGS_BRNTRAFFICSECTION_H_BODY, 511);
            }
        }

        return lfReturnParam;
    }
}

#undef CGS_BRNTRAFFICSECTION_H_BODY
