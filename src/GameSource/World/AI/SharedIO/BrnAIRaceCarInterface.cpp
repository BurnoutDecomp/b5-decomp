#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"
#include "GameSource/World/AI/BrnAICar.h"          // BrnAI::AICar / Route / RouteNode accessors
#include "GameSource/World/AI/Route/BrnRoute.h"    // BrnAI::Route / RouteNode
#define CGS_ARTIST_ABS_BRNRACECARAIINTERFACES_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\SharedIO/BrnRaceCarAIInterfaces.h"

// Out-of-line bodies of BrnAI::AIModuleIO::AIRaceCarInterface's 7-function TU: the
// inactive/out-of-range per-car snapshot published by the AI module each frame
// (position + facing + updated/pass-through bitsets) plus the two player route-node
// positions cached for extrapolation. Index math and bit-array reads are X360
// store-for-store against the grown layout in BrnRaceCarAIInterfaces.h.

namespace BrnAI
{
namespace AIModuleIO
{

    // @0x827650B8  ExportCarData caches the player's current + next route-node (x,y).
    void AIRaceCarInterface::SetPlayerRouteNodePositions(const AICar* lpAICar)
    {
        CGS_ASSERT_AT(lpAICar != NULL, "lpAICar != NULL", CGS_ARTIST_ABS_BRNRACECARAIINTERFACES_H_FILE, 943);
        const Route* lpPlayerRoute = lpAICar->GetRoute();
        CGS_ASSERT_AT(lpPlayerRoute != NULL, "lpPlayerRoute != NULL", CGS_ARTIST_ABS_BRNRACECARAIINTERFACES_H_FILE, 946);

        const s32 liNextNodeIndex = lpAICar->GetNextRouteNodeIndex();

        if (liNextNodeIndex < lpPlayerRoute->GetNodeCount() - 1)
        {
            const RouteNode* lpRouteNode     = lpPlayerRoute->GetNode(liNextNodeIndex);
            const RouteNode* lpNextRouteNode = lpPlayerRoute->GetNode(liNextNodeIndex + 1);

            CGS_ASSERT_AT(lpRouteNode != NULL, "lpRouteNode != NULL", CGS_ARTIST_ABS_BRNRACECARAIINTERFACES_H_FILE, 954);
            CGS_ASSERT_AT(lpNextRouteNode != NULL, "lpNextRouteNode != NULL", CGS_ARTIST_ABS_BRNRACECARAIINTERFACES_H_FILE, 955);

            // Only the planar (x,y) is carried; the z/w lanes are zeroed (std r9=0).
            mCurrentNodePosition = Vector2(lpRouteNode->GetX(), lpRouteNode->GetY());
            mNextNodePosition = Vector2(lpNextRouteNode->GetX(), lpNextRouteNode->GetY());
        }
    }

}
}
