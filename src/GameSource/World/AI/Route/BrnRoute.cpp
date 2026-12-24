
#define CGS_ARTIST_UNITY_BRNROUTE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/Route/BrnRoute.cpp"
#include "BrnRoute.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT + Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (default-node miss message)

#include <cmath>     // sqrtf
#include <cstddef>   // offsetof (layout pinning)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnAI::Route::Construct  @ 0x82767B28  (copy-construct overload)
//   BrnAI::Route::Prepare    @ 0x82767B98
//


namespace BrnAI
{


// ARTIST8230F4D0: report an invalid index, then return the indexed node.
const RouteNode* Route::GetNode(s32 liNodeIndex) const
{
    if (liNodeIndex < 0 || liNodeIndex >= miNodeCount)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lStream << "Error accesing route node: index = " << liNodeIndex
                << ", node count = " << miNodeCount << "\n";
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\World/AI/Route/BrnRoute.h", 325));
        CgsDev::Assert::EndAssert();
    }
    return &maNodes[liNodeIndex];
}

// Never called: pins the offsets the Construct/Prepare/AddNode asm touches.
void Route::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(Route, miNodeCount)        == 0x1400), "miNodeCount must be at guest 0x1400");
    CGS_STATIC_ASSERT((offsetof(Route, miDefaultStartNode) == 0x1404), "miDefaultStartNode must be at guest 0x1404");
    CGS_STATIC_ASSERT((offsetof(Route, meStatus)           == 0x1408), "meStatus must be at guest 0x1408");
    // GetDistance()/Prepare mirror the total into Route+8 == maNodes[0].mfDistanceLeft.
    CGS_STATIC_ASSERT((offsetof(Route, maNodes) == 0), "maNodes must start the object");
    CGS_STATIC_ASSERT((sizeof(RouteNode) == 16), "original scalar node stride");
    CGS_STATIC_ASSERT((__alignof(RouteNode) == 4), "scalar node alignment");
    CGS_STATIC_ASSERT((offsetof(RouteNode, mfPositionX) == 0), "position X @0");
    CGS_STATIC_ASSERT((offsetof(RouteNode, mfPositionZ) == 4), "position Z @4");
    CGS_STATIC_ASSERT((offsetof(RouteNode, mfDistanceLeft) == 8), "distance @8");
    CGS_STATIC_ASSERT((offsetof(RouteNode, muSectionIndex) == 12), "section @12");
    CGS_STATIC_ASSERT((offsetof(RouteNode, muPortalIndex) == 14), "portal @14");
    CGS_STATIC_ASSERT((sizeof(Route) == 0x140C && __alignof(Route) == 4), "original route extent and alignment");
}

// @0x82767B28  Copy-construct this route from lpSource. The X360 asm copies, in
// order: miNodeCount (0x1400), miDefaultStartNode (0x1404) -- stored BEFORE the
// node loop -- then if miNodeCount > 0 the populated node prefix (all four 32-bit
// words per node, 0x10 stride), and finally meStatus (0x1408). It is a faithful
// field+node-prefix copy: no de-dup and no distance recompute.
// DWARF BrnRoute.cpp:43 loop index liIndex; the bound is re-read from this route on every pass
// (lwz 0x1400(r3) at 0x82767B38 and 0x82767B80), each node a RouteNode assignment (four words).
void Route::Construct(const Route* lpRoute)
{
    miNodeCount        = lpRoute->miNodeCount;          // 0x1400
    miDefaultStartNode = lpRoute->miDefaultStartNode;   // 0x1404 (stored pre-loop in the asm)

    for (s32 liIndex = 0; liIndex < miNodeCount; ++liIndex)
    {
        maNodes[liIndex] = lpRoute->maNodes[liIndex];
    }

    meStatus = lpRoute->meStatus;                       // 0x1408
}

// @0x82767B98  Finalise the route after the nodes have been AddNode-ed.
//
// Distance pass: walking the nodes backwards from the second-to-last, each
// node[i+1].mfDistanceLeft is set to the cumulative planar (x,y) distance
// already accumulated, then the segment node[i]->node[i+1] is added. Net result:
// node[k].mfDistanceLeft = sum of segment lengths from node[k] forward to
// the last node (the last node keeps 0); node[0] therefore holds the whole-route
// length, which is mirrored into Route+8 (== maNodes[0].mfDistanceLeft) so GetDistance() reads
// it. The X360 computes each segment length with a vrsqrtefp + 2-step
// Newton-Raphson refinement and a vcmpeqfp/vsel guard forcing 0 on an exactly-
// zero squared length -- semantically sqrtf with a zero-input guard, which
// sqrtf(0)==0 already satisfies (matches BrnAStar.h / BrnRaceBalancingRoute.cpp).
bool Route::Prepare(s32 liDefaultStartNode)
{
    // Top guard (lwz 0x1408; bne skips the assert).
    CGS_ASSERT_AT(meStatus != E_STATUS_UNINITIALISED, "meStatus != E_STATUS_UNINITIALISED", CGS_ARTIST_UNITY_BRNROUTE_CPP_FILE, 68);

    f32 lfDistance = 0.0f;
    for (s32 liNodeIndex = miNodeCount - 1; liNodeIndex > 0; --liNodeIndex)
    {
        RouteNode* lpNode = &maNodes[liNodeIndex];
        const RouteNode* lpPrevNode = &maNodes[liNodeIndex - 1];

        lpNode->SetDistanceLeft(lfDistance);
        lfDistance += rw::math::vpu::Magnitude(lpNode->GetPositionWithZeroY() - lpPrevNode->GetPositionWithZeroY());
    }

    if (miNodeCount > 0)
    {
        maNodes[0].SetDistanceLeft(lfDistance);

        // The diagnostic is streamed into the shared assert buffer (ARTIST 0x82767B98 inlines the
        // StrStream and its operator<< calls); BrnRoute.cpp:89.
        CGS_ASSERT_STREAM_AT(liDefaultStartNode < miNodeCount,
            "Can't default to node " << liDefaultStartNode << " in a route with " << miNodeCount
            << " sections\n",
            CGS_ARTIST_UNITY_BRNROUTE_CPP_FILE, 89);
    }

    miDefaultStartNode = liDefaultStartNode;   // stw r26, 0x1404(r27)
    return true;                               // li r3, 1
}

}
