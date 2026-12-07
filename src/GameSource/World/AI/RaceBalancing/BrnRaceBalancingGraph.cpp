#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingGraph.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include "rw/math/fpu/scalar_operation.h"                   // rw::math::fpu::Clamp / Lerp (ComputeSpeedRatio)
#define CGS_ARTIST_FILE_BRNRACEBALANCINGGRAPH_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\racebalancing\\BrnRaceBalancingGraph.h"

namespace BrnAI
{
// BrnAI::RaceBalancingGraph::Construct -- no standalone console symbol; the console inlines it at its
// caller. AIModule::SetupRaceBalancingManager is that caller and carries
// the whole body: a nested pair of loops over the stack graph writing flt_82001CC0 (0.0) to all
// KI_GRAPH_POINT_COUNT * E_GRAPH_TYPE_COUNT slots -- outer 8 iterations stepping the cursor by 4
// bytes (the point), inner 2 stepping by 0x20 (the row stride, 8 floats), i.e. the table is walked
// point-major but every slot is covered exactly once. Rendered row-major here: same stores, same
// values, no ordering dependency (every write is the same constant).
void RaceBalancingGraph::Construct()
{
    for (s32 liGraphType = 0; liGraphType < E_GRAPH_TYPE_COUNT; ++liGraphType)
    {
        for (s32 liPoint = 0; liPoint < KI_GRAPH_POINT_COUNT; ++liPoint)
        {
            mafSpeedRatios[liGraphType][liPoint] = 0.0f;
        }
    }
}

// BrnAI::RaceBalancingGraph::SetPoint -- likewise inlined, and likewise fully attested by
// SetupRaceBalancingManager: the two `stfsx` stores land
// graph + (graphType * 0x20) + (point * 4) with no bounds assert of their own (the two asserts
// bracketing them are the SOURCE side's, BrnRaceBalance.h in OpponentBalanceData's
// getters). A bare indexed store is therefore the whole body.
void RaceBalancingGraph::SetPoint(GraphType leGraphType, s32 liPoint, f32 lfSpeedRatio)
{
    mafSpeedRatios[leGraphType][liPoint] = lfSpeedRatio;
}

// BrnAI::RaceBalancingGraph::ComputeSpeedRatio @0x8277B748 (DWARF BrnRaceBalancingGraph.h:59; header-inline in the
// original: its asserts name the header's lines 109 / 116 / 117 and the locals are the header's :111..:121).
//
// Samples the per-GraphType speed-ratio curve at race-progress fraction lfT (expected 0..1) by linear
// interpolation between the two bracketing sample points: KI_GRAPH_POINT_COUNT points evenly spaced, so the
// interval count is KI_GRAPH_POINT_COUNT - 1 and the interval length its reciprocal (0x82013AB4 = 1/7). DWARF's
// call lists name fpu::Clamp<int> twice, fpu::Clamp<float> and the lerp (BrnRaceBalancingManager.cpp's inlined
// copies), and the locals liIntervalCount / lfIntervalLength / liPrevPoint / liNextPoint / lfPrevValue /
// lfNextValue / lfLocalT.
// Called by RaceBalancingRoute::Prepare/Recalculate, RaceBalancingManager::ComputeParSpeed,
// RaceBalancingDebugComponent::RenderHUD.
f32 RaceBalancingGraph::ComputeSpeedRatio(GraphType leGraphType, f32 lfT) const
{
    CGS_ASSERT_AT(leGraphType >= 0 && leGraphType < E_GRAPH_TYPE_COUNT,
               "leGraphType >= 0 && leGraphType < E_GRAPH_TYPE_COUNT", CGS_ARTIST_FILE_BRNRACEBALANCINGGRAPH_H, 109);

    const s32 liIntervalCount = KI_GRAPH_POINT_COUNT - 1;
    const f32 lfIntervalLength = 1.0f / static_cast<f32>(liIntervalCount);

    const s32 liPrevPoint = rw::math::fpu::Clamp<s32>(static_cast<s32>(lfT * static_cast<f32>(liIntervalCount)), 0, liIntervalCount);
    const s32 liNextPoint = rw::math::fpu::Clamp<s32>(liPrevPoint + 1, 0, liIntervalCount);

    CGS_ASSERT_AT(liPrevPoint >= 0 && liPrevPoint < KI_GRAPH_POINT_COUNT,
               "liPrevPoint >= 0 && liPrevPoint < KI_GRAPH_POINT_COUNT", CGS_ARTIST_FILE_BRNRACEBALANCINGGRAPH_H, 116);
    CGS_ASSERT_AT(liNextPoint >= 0 && liNextPoint < KI_GRAPH_POINT_COUNT,
               "liNextPoint >= 0 && liNextPoint < KI_GRAPH_POINT_COUNT", CGS_ARTIST_FILE_BRNRACEBALANCINGGRAPH_H, 117);

    const f32 lfPrevValue = mafSpeedRatios[leGraphType][liPrevPoint];
    const f32 lfNextValue = mafSpeedRatios[leGraphType][liNextPoint];

    // ARTIST 0x8277B894 `fnmsubs f13, f12, f13, f30` = lfT - prev * (1/7), then `fmuls` by 7.0 (0x820054D0), then the
    // Clamp<float> ladder (0x8277B8A4..0x8277B8B4) and `fmadds f1, f11, f13, f0` for the lerp.
    const f32 lfLocalT = rw::math::fpu::Clamp<f32>((lfT - static_cast<f32>(liPrevPoint) * lfIntervalLength) * static_cast<f32>(liIntervalCount), 0.0f, 1.0f);
    return rw::math::fpu::Lerp<f32>(lfPrevValue, lfNextValue, lfLocalT);
}
}

#undef CGS_ARTIST_FILE_BRNRACEBALANCINGGRAPH_H
