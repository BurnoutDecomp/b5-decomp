// BrnAI::RaceBalancingRoute -- the per-racer rubber-band timing model.
//
// Bodied here:
//   ComputeRaceCompletionRatio (@0x8277AD98) -- within-segment distance -> 0..1
//                                               global race-completion fraction.
//   GetTime                    (@0x827658F0) -- mafTimes[gt][idx] + takedown bias.
//   GetAISectionSpeed          (@0x827697A0) -- lerp(min,max,ratio) by speed class.
//   Prepare                    (@0x82789368) -- forward pass: build the cumulative
//                                               ahead/behind par-time tables.
//   Recalculate                (@0x82789708) -- reverse pass: rebuild the tables as
//                                               time-remaining from the live totals.

#define CGS_ARTIST_UNITY_BRNRACEBALANCINGROUTE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/RaceBalancing/BrnRaceBalancingRoute.cpp"
#define CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\racebalancing\\BrnRaceBalancingRoute.h"
#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingRoute.h"

#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingGraph.h" // ComputeSpeedRatio
#include "GameSource/World/AI/Route/BrnRoute.h"                      // Route / RouteNode
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                   // CGS_ASSERT
#include "GameSource/Math/BrnMathUtils.h"                            // BrnMath::Flatten (Prepare's first segment)

#include <cmath>   // sqrtf
#include <cstddef> // offsetof

#define CGS_ARTIST_AISECTIONSDATA_H_FILE "..\\..\\..\\SharedClasses\\AI/AISectionsData.h"
// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\racebalancing\\BrnRaceBalancingRoute.h".

namespace BrnAI
{
namespace
{
    // Euclidean length of a route segment in the (x,y) plane. The X360 form uses a
    // VMX vrsqrtefp + 2-step Newton refinement on (dx*dx + dy*dy) and a vcmpeqfp/
    // vsel guard that forces a 0 result when the squared length is exactly 0;
    // semantically this is sqrt with a zero-input guard.
}

// @0x8277AD98
// The X360 form uses fsel-based branchless clamps (the rwmath Clamp<float>/
// Max<float> helpers inlined): the segment fraction is clamped to [0,1], the
// per-checkpoint start/end fractions are computed from the checkpoint index and
// count, and the lerped result is clamped to [0,1].
f32 RaceBalancingRoute::ComputeRaceCompletionRatio(f32 lfDistanceToNextCheckpoint,
                                                   s32 liCheckpointCount) const
{
    if (mfDistance != 0.0f)
    {
        // ARTIST 0x8277ADDC..0x8277ADF8 converts the checkpoint index once
        // and adds 1.0 to that float for the end of the segment.
        const f32 lfCheckpointRatio = rw::math::fpu::Clamp(
            (mfDistance - lfDistanceToNextCheckpoint) / mfDistance, 0.0f, 1.0f);
        const f32 lfCheckpointStartRatio =
            static_cast<f32>(miCurrentCheckpointIndex) / static_cast<f32>(liCheckpointCount);
        const f32 lfCheckpointEndRatio =
            (static_cast<f32>(miCurrentCheckpointIndex) + 1.0f) / static_cast<f32>(liCheckpointCount);

        return rw::math::fpu::Clamp(
            rw::math::fpu::Lerp(lfCheckpointStartRatio, lfCheckpointEndRatio, lfCheckpointRatio),
            0.0f, 1.0f);
    }

    return 0.0f;
}

// @0x827658F0
// Returns the par time for the (graph,index) cell, biased by the racer's
// take-down count: a take-down adds mfTakenDownTimePenalty seconds to every par
// time (asm: result = mafTimes[gt][idx] + (f32)miTakenDownCount * (*+0xA10)).
// The four ordered asserts fire when the table is invalid or the indices are out
// of range; their messages are taken verbatim from the X360 FireAssert calls.
f32 RaceBalancingRoute::GetTime(GraphType leGraphType, s32 liTimeIndex) const
{
    CGS_ASSERT_AT(mbValid,
        "mbValid", CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H, 203 /* ARTIST 0x82765924 */);
    CGS_ASSERT_AT(liTimeIndex >= 0,
        "liTimeIndex >= 0", CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H, 204 /* ARTIST 0x82765948 */);
    CGS_ASSERT_AT(liTimeIndex < miTimeCount,
        "liTimeIndex < miTimeCount", CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H, 205 /* ARTIST 0x82765970 */);
    CGS_ASSERT_AT(leGraphType >= 0,
        "leGraphType >= 0", CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H, 206 /* ARTIST 0x82765994 */);
    CGS_ASSERT_AT(leGraphType < E_GRAPH_TYPE_COUNT,
        "leGraphType < E_GRAPH_TYPE_COUNT", CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H, 207 /* ARTIST 0x827659B8 */);


    return mafTimes[leGraphType][liTimeIndex]
           + static_cast<f32>(miTakenDownCount) * mfTakenDownTimePenalty;
}

// DecFIGS BrnRaceBalancingRoute.h declares OnTakenDown. The body is inlined at
// ARTIST 0x8278A788..0x8278A790, incrementing the route tally at +0xA04.
void RaceBalancingRoute::OnTakenDown()
{
    ++miTakenDownCount;
}

// @0x827697A0
// The section's speed for a given speed-class, interpolated within its
// min..max speed band by lfSpeedRatio: lerp(min, max, ratio). The speed class is
// AISection::muSpeed (+0x15); the band comes from AISectionsData's parallel
// mafSectionMinSpeeds / mafSectionMaxSpeeds arrays.
f32 RaceBalancingRoute::GetAISectionSpeed(const AISection* lpAISection,
                                          const AISectionsData* lpAISectionsData,
                                          f32 lfSpeedRatio)
{
    CGS_ASSERT_AT(lpAISection->muSpeed < E_SECTION_SPEED_COUNT, "muSpeed < E_SECTION_SPEED_COUNT", CGS_ARTIST_AISECTIONSDATA_H_FILE, 907);

    // ROUNDING_RULE rule 3 (L6 AIDRIVE, owner list 2026-09-27): `fsubs f13, max, min ; fmadds f1, f13,
    // f31 (ratio), f0 (min)` @0x8276980C/0x82769810 -- the rubber band's par-speed lerp is ONE rounding
    // of (max - min) * ratio + min. The PC spelling rounded the product first.
    // ARTIST reloads muSpeed after the diagnostic at 0x827697F0, then loads minimum before maximum.
    const f32 lfMinSpeed = lpAISectionsData->mafSectionMinSpeeds[lpAISection->muSpeed];
    const f32 lfMaxSpeed = lpAISectionsData->mafSectionMaxSpeeds[lpAISection->muSpeed];
    return (lfMaxSpeed - lfMinSpeed) * lfSpeedRatio + lfMinSpeed;
}

// @0x82789368
// Forward pass. Walks the route nodes from the racer's current position,
// accumulating the par time to cover each node-to-node segment for both the
// AHEAD and BEHIND graphs. Each segment's time is its planar length divided by
// the section's interpolated speed (the interpolation fraction is the graph's
// speed ratio sampled at the node's global race-completion fraction). The
// cumulative totals are written into mafTimes[AHEAD][i] / mafTimes[BEHIND][i],
// continuing from the previous tables' last value when miTimeCount > 0.
bool RaceBalancingRoute::Prepare(Vector3 lPosition, const AISectionsData* lpAISectionsData,
                                 const RaceBalancingGraph* lpRaceBalancingGraph,
                                 const Route* lpRoute, s32 liCheckpointCount)
{
    CGS_ASSERT_AT(lpRoute->GetDistance() != 0.0f, "lpRoute->GetDistance() != 0.0f", CGS_ARTIST_UNITY_BRNRACEBALANCINGROUTE_CPP_FILE, 58);

    s32 liNodeIndex;
    f32 lfAheadTotalTime = 0.0f;
    f32 lfBehindTotalTime = 0.0f;
    Vector2 lPrevPosition(lPosition.X(), lPosition.Z());

    if (miTimeCount > 0)
    {
        lfAheadTotalTime = mafTimes[E_GRAPH_TYPE_AHEAD][miTimeCount - 1];
        lfBehindTotalTime = mafTimes[E_GRAPH_TYPE_BEHIND][miTimeCount - 1];
    }

    mfDistance = lpRoute->GetDistance();
    miTimeCount = lpRoute->GetNodeCount();

    for (liNodeIndex = 0; liNodeIndex < lpRoute->GetNodeCount(); ++liNodeIndex)
    {
        const RouteNode* lpNode = lpRoute->GetNode(liNodeIndex);
        const AISection* lpAISection = lpAISectionsData->GetAISection(lpNode->GetSectionIndex());
        const f32 lfSectionLength = rw::math::vpu::Magnitude(lPrevPosition - lpNode->GetPosition());
        const f32 lfRaceCompletionRatio = ComputeRaceCompletionRatio(lpNode->GetDistanceLeft(), liCheckpointCount);
        const f32 lfAheadRatio = lpRaceBalancingGraph->ComputeSpeedRatio(E_GRAPH_TYPE_AHEAD, lfRaceCompletionRatio);
        const f32 lfBehindRatio = lpRaceBalancingGraph->ComputeSpeedRatio(E_GRAPH_TYPE_BEHIND, lfRaceCompletionRatio);
        const f32 lfAheadSpeed = GetAISectionSpeed(lpAISection, lpAISectionsData, lfAheadRatio);
        const f32 lfBehindSpeed = GetAISectionSpeed(lpAISection, lpAISectionsData, lfBehindRatio);

        lfAheadTotalTime += lfSectionLength / lfAheadSpeed;
        lfBehindTotalTime += lfSectionLength / lfBehindSpeed;

        mafTimes[E_GRAPH_TYPE_AHEAD][liNodeIndex] = lfAheadTotalTime;
        mafTimes[E_GRAPH_TYPE_BEHIND][liNodeIndex] = lfBehindTotalTime;

        lPrevPosition = lpNode->GetPosition();
    }

    mbValid = true;

    return true;
}

// @0x82789708
// Reverse pass. Re-derives the par-time tables as "time remaining to the route
// end" instead of "time elapsed": it seeds the final entry from the current live
// totals (GetTime of the last index, which folds in the take-down penalty), then
// walks the nodes backward subtracting each segment's per-graph time. mfDistance
// must already be valid (it is read, never written here).
bool RaceBalancingRoute::Recalculate(const AISectionsData* lpAISectionsData, const RaceBalancingGraph* lpRaceBalancingGraph,
                                     const Route* lpRoute, s32 liCheckpointCount)
{
    CGS_ASSERT_AT(mfDistance != 0.0f, "mfDistance != 0.0f", CGS_ARTIST_UNITY_BRNRACEBALANCINGROUTE_CPP_FILE, 117);
    CGS_ASSERT_AT(lpRoute->GetNodeCount() > 0, "lpRoute->GetNodeCount() > 0", CGS_ARTIST_UNITY_BRNRACEBALANCINGROUTE_CPP_FILE, 118);

    s32 liNodeIndex;
    f32 lfAheadTotalTime = (miTimeCount > 0) ? GetTime(E_GRAPH_TYPE_AHEAD, miTimeCount - 1) : 0.0f;
    f32 lfBehindTotalTime = (miTimeCount > 0) ? GetTime(E_GRAPH_TYPE_BEHIND, miTimeCount - 1) : 0.0f;

    miTimeCount = lpRoute->GetNodeCount();
    mafTimes[E_GRAPH_TYPE_AHEAD][miTimeCount - 1] = lfAheadTotalTime;
    mafTimes[E_GRAPH_TYPE_BEHIND][miTimeCount - 1] = lfBehindTotalTime;

    // The totals stay; the times of the earlier nodes are worked back from the end.
    for (liNodeIndex = lpRoute->GetNodeCount() - 2; liNodeIndex >= 0; --liNodeIndex)
    {
        const RouteNode* lpNode = lpRoute->GetNode(liNodeIndex + 1);
        const RouteNode* lpPrevNode = lpRoute->GetNode(liNodeIndex);
        const AISection* lpAISection = lpAISectionsData->GetAISection(lpNode->GetSectionIndex());
        const f32 lfSectionLength = rw::math::vpu::Magnitude(lpPrevNode->GetPosition() - lpNode->GetPosition());
        const f32 lfRaceCompletionRatio = ComputeRaceCompletionRatio(lpNode->GetDistanceLeft(), liCheckpointCount);
        const f32 lfAheadRatio = lpRaceBalancingGraph->ComputeSpeedRatio(E_GRAPH_TYPE_AHEAD, lfRaceCompletionRatio);
        const f32 lfBehindRatio = lpRaceBalancingGraph->ComputeSpeedRatio(E_GRAPH_TYPE_BEHIND, lfRaceCompletionRatio);
        const f32 lfAheadSpeed = GetAISectionSpeed(lpAISection, lpAISectionsData, lfAheadRatio);
        const f32 lfBehindSpeed = GetAISectionSpeed(lpAISection, lpAISectionsData, lfBehindRatio);

        lfAheadTotalTime -= lfSectionLength / lfAheadSpeed;
        lfBehindTotalTime -= lfSectionLength / lfBehindSpeed;

        mafTimes[E_GRAPH_TYPE_AHEAD][liNodeIndex] = lfAheadTotalTime;
        mafTimes[E_GRAPH_TYPE_BEHIND][liNodeIndex] = lfBehindTotalTime;
    }

    mbValid = true;

    return true;
}

// Never called; exists so offsetof can pin the private member offsets the X360
// asm reads/writes and the compile gate enforces them.
void RaceBalancingRoute::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, mafTimes) == 0), "mafTimes at +0");
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, miTimeCount) == 0xA00), "miTimeCount @+0xA00");
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, miTakenDownCount) == 0xA04), "miTakenDownCount @+0xA04");
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, miCurrentCheckpointIndex) == 0xA08),
                  "miCurrentCheckpointIndex @+0xA08");
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, mfDistance) == 0xA0C), "mfDistance @+0xA0C");
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, mfTakenDownTimePenalty) == 0xA10),
                  "mfTakenDownTimePenalty @+0xA10");
    CGS_STATIC_ASSERT((offsetof(RaceBalancingRoute, mbValid) == 0xA14), "mbValid @+0xA14");
    CGS_STATIC_ASSERT((sizeof(RaceBalancingRoute) == 0xA18), "sizeof RaceBalancingRoute == 0xA18");
}
}

#undef CGS_ARTIST_FILE_BRNRACEBALANCINGROUTE_H
