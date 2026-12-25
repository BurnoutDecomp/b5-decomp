#define CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\jobs\\traffic\\TrafficCommon.h"
#include "GameSource/Jobs/Traffic/TrafficCommon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

// X360: inlined into TrafficJobStub::Execute @0x82752CB0 (it asserts the incoming list pointer
// then stores it at the params' +0x90). DWARF body _compile/BrnTrafficUnity2.cpp:229.
void BrnTraffic::UpdateVehiclesJobParams::SetOutputs(
    BrnTraffic::PhysicalRequestInfoList* lpOutNewPhysicalRequests)
{
    CGS_ASSERT(lpOutNewPhysicalRequests, "lpOutNewPhysicalRequests");
    mpOutNewPhysicalRequests = lpOutNewPhysicalRequests;
}
