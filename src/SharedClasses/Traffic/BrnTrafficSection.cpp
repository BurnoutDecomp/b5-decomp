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
