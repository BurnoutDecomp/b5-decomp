#ifndef BRN_RACE_BALANCING_GRAPH_H
#define BRN_RACE_BALANCING_GRAPH_H

// BrnAI::RaceBalancingGraph -- a small lookup curve mapping a 0..1 race-progress
// fraction to a target speed ratio, kept per GraphType (AHEAD / BEHIND). The
// rubber-band balancer samples this graph to decide how much faster/slower than par
// a racer should run. DWARF home: GameSource/World/AI/RaceBalancing/
// BrnRaceBalancingGraph.h (struct BrnAI::RaceBalancingGraph, :43 in the DecFIGS dump).
// Forward-declared by BrnRaceBalancingRoute.h / BrnAStar.h; this header owns the
// RaceBalancingGraph layout.
//
// LAYOUT (DecFIGS DWARF, BrnRaceBalancingGraph.h:62): a single f32 mafSpeedRatios[2][8]
// table -- one row per GraphType, KI_GRAPH_POINT_COUNT (8) sample points per row, the
// points evenly spaced across the [0,1] progress fraction (point i at i/7). Confirmed
// against the X360 asm of ComputeSpeedRatio @0x8277B748 (element address
// = this + ((graphType * 8) + point) * 4). Access is by name.
//
// Only ComputeSpeedRatio (@0x8277B748) is bodied in this TU; Construct and SetPoint
// are declared here and bodied in their own TUs.

#include "types.hpp"
#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingRoute.h" // BrnAI::GraphType
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT_AT (ComputeSpeedRatio)
#include "rw/math/fpu/scalar_operation.h"                   // rw::math::fpu::Clamp / Lerp (ComputeSpeedRatio)

#define CGS_ARTIST_FILE_BRNRACEBALANCINGGRAPH_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\racebalancing\\BrnRaceBalancingGraph.h"

namespace BrnAI
{
// DWARF BrnRaceBalancingGraph.h:43.
struct RaceBalancingGraph
{
    // BrnRaceBalancingGraph.h:45 -- number of sample points per graph row.
    static const s32 KI_GRAPH_POINT_COUNT = 8;

    void Construct();                                          // :48
    void SetPoint(GraphType leGraphType, s32 liPoint, f32 lfSpeedRatio); // :54

    // @0x8277B748
    f32  ComputeSpeedRatio(GraphType leGraphType, f32 lfFraction) const; // :59

private:
    f32 mafSpeedRatios[E_GRAPH_TYPE_COUNT][KI_GRAPH_POINT_COUNT]; // :62
};

// DWARF BrnRaceBalancingGraph.h:48 and :54 (PS3 h:86..:90 and h:141); no ARTIST copies, inlined in
// AIModule::SetupRaceBalancingManager (0x8278A518..0x8278A54C, the stfsx pair 0x8278A598 / 0x8278A5C8).
inline void RaceBalancingGraph::Construct()
{
    for (s32 liPoint = 0; liPoint < KI_GRAPH_POINT_COUNT; ++liPoint)
    {
        for (s32 liGraphType = 0; liGraphType < E_GRAPH_TYPE_COUNT; ++liGraphType)
        {
            mafSpeedRatios[liGraphType][liPoint] = 0.0f;
        }
    }
}

inline void RaceBalancingGraph::SetPoint(GraphType leGraphType, s32 liPoint, f32 lfSpeedRatio)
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
inline f32 RaceBalancingGraph::ComputeSpeedRatio(GraphType leGraphType, f32 lfT) const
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

#endif
