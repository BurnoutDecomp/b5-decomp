// BrnAIModuleBridges.cpp (DWARF): the two copies between the AI module's buffers and the route map module's.
#include "GameSource/World/AI/BrnAIModule.h"
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"
#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"

namespace BrnAI
{
// DWARF :48, local :50. The queue the requests go to is fetched first (ARTIST 0x8279A3E0, then the source at 0x8279A3EC).
void AIModule::BridgeInputToRouteMapModule(RouteMapModuleIO::InputBuffer* lpRouteInputBuffer, const AIModuleIO::InputBuffer* lpInputBuffer)
{
    RouteMapModuleIO::RaceRouteRequestQueue* lpRaceRouteRequestQueue = lpRouteInputBuffer->GetRaceRouteRequestQueue();
    lpRaceRouteRequestQueue->Append(*lpInputBuffer->GetRaceRouteRequestQueue());
}

// DWARF :66.
void AIModule::BridgeRouteMapModuleToOutput(AIModuleIO::OutputBuffer* lpOutputBuffer, const RouteMapModuleIO::OutputBuffer* lpRouteOutputBuffer)
{
    lpOutputBuffer->GetRouteMapResponseQueue()->Append(*lpRouteOutputBuffer->GetRouteResponseQueue());
}
}
