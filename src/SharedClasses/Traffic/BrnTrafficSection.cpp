#include "SharedClasses/Traffic/BrnTrafficSection.h"

#include <cmath>                                          // std::floor (CalcPositionAtParameter)

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"      // CGS_ASSERT
#include "rw/math/fpu/scalar_operation.h"                   // fpu::Floor<float>
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include "SharedClasses/Traffic/BrnTrafficHull.h"     // Hull::GetNeighbours (FindNeighbourForRung)
#include "rw/math/vpu/vector3_operation.h"               // operator-, IsZero, Normalize, MultAdd
#define CGS_ARTIST_FILE_BRNTRAFFICSECTION_H "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h"

namespace BrnTraffic
{
    namespace
    {
        // CalcParamFromStartParamAndDistanceAlongSection's ship-only fraction clamp,
        // flt_82013F90 / flt_82008984 (0x827102EC / 0x827102FC).
        const f32 KF_LOCAL_PARAM_MIN = 0.001f;
        const f32 KF_LOCAL_PARAM_MAX = 0.99900001f;

        // FindNeighbourForRung's "no neighbour" return (0x82752C98 `li r3, -1` truncated to
        // the u16 return). Distinct from the module's KU_UNKNOWN_NEIGHBOUR (0xFFFE) cache
        // sentinel, which lives in another directory's BrnTrafficConstants.h.
        const u16 KU_NO_NEIGHBOUR = 0xFFFFu;
    }

    // -------------------------------------------------------------------------
    // BrnTraffic::Section accessor family (@0x821F4B78 / 0x821F4BD8 / 0x821F5068 /
    // 0x82705BC0). Section is homed in BrnTrafficSection.h.
    // -------------------------------------------------------------------------

    // BrnTraffic::Section::GetNumSegments @ 0x821F4B78 is a header-inline member now (BrnTrafficSection.h).

    // BrnTraffic::Section::CalcSignedDistanceAlongSection  @ 0x82705BC0  -> float32_t
    // Signed arc-length from (A) to (B) along this section: the distance of B from the section
    // start minus the distance of A from the section start, so B ahead of A is positive. Both
    // legs share the cumulative rung-length table lpafRungLengths.
    f32 Section::CalcSignedDistanceAlongSection(f32 lfParamA, u32 luSegmentA,
                                                f32 lfParamB, u32 luSegmentB,
                                                const f32* lpafRungLengths) const
    {
        const f32 lfDistB = CalcDistanceAlongSection(lfParamB, luSegmentB, lpafRungLengths);
        const f32 lfDistA = CalcDistanceAlongSection(lfParamA, luSegmentA, lpafRungLengths);
        return lfDistB - lfDistA;
    }

    // BrnTraffic::Section::CalcDistanceAlongSection  @ 0x82705900  -> float32_t
    // Arc-length from the section start to (lfParam, luSegment). The table is SECTION-LOCAL:
    // 0x82705B5C indexes it with luSegment alone, where the LegacySrc body (BrnTrafficSection.h)
    // adds muRungOffset. Its inline caller CalcSignedDistanceAlongSection @0x82705BC0 passes
    // the pointer straight through, so both take Hull::GetRungLengthsForSection's slice.
    f32 Section::CalcDistanceAlongSection(f32 lfParam, u32 luSegment,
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

    // BrnTraffic::Section::CalcParamFromStartParamAndDistanceAlongSection  @ 0x8270FF58
    //   -> float32_t (f1), args f1 = lfStartParam, f2 = lfDistanceForward, r6 = the table.
    // LegacySrc counterpart: BrnTrafficSection.h. THREE SHIP DIVERGENCES from it:
    //   * the table is section-local, so the console indexes it with no muRungOffset;
    //   * the forward walk stops one rung earlier (`luRung + 1 < GetNumSegments()`, 0x82710174);
    //   * the local fraction is CLAMPED to [0.001, 0.999] (flt_82013F90 / flt_82008984,
    //     0x827102EC..0x82710304) instead of only asserted about.
    // The asserts' [-0.001, 1.001] window is flt_820BBDD0 / flt_820BBDCC.
    f32 Section::CalcParamFromStartParamAndDistanceAlongSection(
            f32 lfStartParam, f32 lfDistanceForward, const f32* lpafCumulativeLengths) const
    {
        // Locals are DWARF BrnTrafficSection.h:430..445 / :483. Every failure path streams its values, as ARTIST
        // does at 0x82710000 (434), 0x82710204 (459), 0x8271032C (472), 0x8271042C (478), 0x82710528 (498) and
        // 0x82710650 (511); the muNumRungs > 0 asserts (:368) belong to the header-inline GetNumSegments().
        CGS_ASSERT_STREAM_AT(lfStartParam >= 0.0f && lfStartParam < static_cast<f32>(GetNumSegments()),
                             "Out-of-range param: " << lfStartParam << ". Num rungs: " << muNumRungs,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 434);
        CGS_ASSERT_AT(lpafCumulativeLengths != NULL, "lpafCumulativeLengths != NULL",
                      CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 435);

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
                                 CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 459);
            CGS_ASSERT_AT(lfReturnParam >= 0.0f, "lfReturnParam >= 0.0f", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 460);

            if (lfLength > lfDistanceForward)
            {
                lfLocalParam = (lfLength - lfDistanceForward) / lfSegmentLength;
                // -0.001f = 0x820BBDD0, 1.001f = 0x820BBDCC (the window ARTIST compares at 0x827102AC / 0x827102BC).
                CGS_ASSERT_AT(lfLocalParam >= -0.001f && lfLocalParam <= 1.001f,
                              "lfLocalParam >= -0.001f && lfLocalParam <= 1.001f",
                              CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 466);

                lfLocalParam = rw::math::fpu::Clamp(lfLocalParam, KF_LOCAL_PARAM_MIN, KF_LOCAL_PARAM_MAX);

                lfReturnParam -= lfLocalParam;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (FNL): " << lfReturnParam << " vs " << GetNumSegments()
                                         << ", luStartRung=" << luStartRung << ", lfDistanceForward=" << lfDistanceForward
                                         << ", lfLength=" << lfLength << ", lfLocalParam=" << lfLocalParam,
                                     CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 472);
            }
            else
            {
                lfReturnParam -= KF_LOCAL_PARAM_MIN;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (FL): " << lfReturnParam << " vs " << GetNumSegments(),
                                     CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 478);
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
                                 CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 498);
            CGS_ASSERT_AT(lfReturnParam >= 0.0f, "lfReturnParam >= 0.0f", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 499);

            if (lfLength > lfBack)
            {
                lfLocalParam = (lfLength + lfDistanceForward) / lfSegmentLength;
                // -0.001f = 0x820BBDD0, 1.001f = 0x820BBDCC (the window ARTIST compares at 0x827102AC / 0x827102BC).
                CGS_ASSERT_AT(lfLocalParam >= -0.001f && lfLocalParam <= 1.001f,
                              "lfLocalParam >= -0.001f && lfLocalParam <= 1.001f",
                              CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 505);

                lfLocalParam = rw::math::fpu::Clamp(lfLocalParam, KF_LOCAL_PARAM_MIN, KF_LOCAL_PARAM_MAX);

                lfReturnParam += lfLocalParam;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (BL): " << lfReturnParam << " vs " << GetNumSegments(),
                                     CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 511);
            }
        }

        return lfReturnParam;
    }

    // BrnTraffic::Section::FindNeighbourForRung  @ 0x82752B70  -> uint16_t
    // The first neighbour record whose shared rung span covers luRung on the given side, as an
    // index into the hull's neighbour array, or 0xFFFF when the side has none. Callers:
    // WorldMap::WalkLaneLeft, UpdateParams_UpdateNeighbours, UpdateParams_UpdatePlan.
    //
    // SHIP DIVERGENCE from the LegacySrc twin: that version starts
    // the E_RIGHT scan at muNeighbourOffset + muLeftNeighbourCount. The console does not --
    // 0x82752C4C loads muNeighbourOffset once and 0x82752C54 adds only the per-side COUNT, so
    // both sides scan from the same base. Kept as the console has it.
    u16 Section::FindNeighbourForRung(u32 luRung, Side leSide, const Hull* lpHull) const
    {
        static const char KAC_ARTIST_SOURCE_FILE[] = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficSection.cpp";
        CGS_ASSERT_AT(static_cast<u32>(leSide) < E_SIDE_COUNT, "(uint32_t)leSide < E_SIDE_COUNT",
                      KAC_ARTIST_SOURCE_FILE, 170);
        CGS_ASSERT_AT(luRung <= muNumRungs, "luRung <= muNumRungs", KAC_ARTIST_SOURCE_FILE, 172);
        CGS_ASSERT_AT(lpHull != NULL, "lpHull", KAC_ARTIST_SOURCE_FILE, 173);

        u32 luNeighbourCount;
        if (leSide == E_RIGHT)
            luNeighbourCount = muRightNeighbourCount;
        else
            luNeighbourCount = muLeftNeighbourCount;

        if (luNeighbourCount == 0)
        {
            return KU_NO_NEIGHBOUR;
        }

        const Neighbour* lpaNeighbours = lpHull->GetNeighbours();
        const u32 luMaxNeighbour = muNeighbourOffset + luNeighbourCount;

        for (u32 luNeighbour = muNeighbourOffset; luNeighbour < luMaxNeighbour; ++luNeighbour)
        {
            const Neighbour& lrNeighbour = lpaNeighbours[luNeighbour];

            if (luRung >= lrNeighbour.muOurStartRung &&
                luRung < static_cast<u32>(lrNeighbour.muOurStartRung + lrNeighbour.muSharedLength))
            {
                return static_cast<u16>(luNeighbour);
            }
        }

        return KU_NO_NEIGHBOUR;
    }

    // -------------------------------------------------------------------------
    // BrnTraffic::Section::FindNextStopLineIndex  @ 0x82752A38   (DWARF :118)
    //
    // Two passes over this section's slice of the hull stop-line table. Pass one just
    // asks "is there one at all ahead of us"; pass two picks the NEAREST one ahead.
    // Returns the HULL-WIDE index (muStopLineOffset + local), so it feeds
    // Hull::GetStopLine and HullRuntime::IsStoplineRed unchanged.
    // -------------------------------------------------------------------------
    const u32 Section::FindNextStopLineIndex(f32 lfParamAlong, const Hull* lpOwningHull) const
    {
        const u16 luParamFixed = StopLine::ConvertToFixed(lfParamAlong);   // 0x82752A4C

        // 0x82752A74..0x82752AC0 -- any stop line at all ahead of us?
        for (u32 luStopLine = 0; luStopLine < muNumStopLines; ++luStopLine)
        {
            const StopLine* lpStopLine = lpOwningHull->GetStopLine(muStopLineOffset + luStopLine);
            if (lpStopLine->GetParameterAlongSection() <= luParamFixed)
            {
                continue;
            }
            // 0x82752AD0 -- 255 is the sentinel, so a stop line that lands on it is unusable.
            if (muStopLineOffset + luStopLine == KU_INVALID_STOPLINE)
            {
                break;
            }

            // 0x82752AF8..0x82752B60 -- nearest one ahead (smallest param strictly greater).
            u32 luOutStopline = KU_INVALID_STOPLINE;
            u16 luNearestLine = 0xFFFFu;
            for (u32 luTestStopline = 0; luTestStopline < muNumStopLines; ++luTestStopline)
            {
                const StopLine* lpStopLine = lpOwningHull->GetStopLine(muStopLineOffset + luTestStopline);
                if (lpStopLine->GetParameterAlongSection() > luParamFixed
                    && lpStopLine->GetParameterAlongSection() < luNearestLine)
                {
                    luNearestLine = lpStopLine->GetParameterAlongSection();
                    luOutStopline = muStopLineOffset + luTestStopline;
                }
            }
            return luOutStopline;
        }

        return KU_INVALID_STOPLINE;
    }
}

#undef CGS_ARTIST_FILE_BRNTRAFFICSECTION_H
