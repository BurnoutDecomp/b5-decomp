#define CGS_ARTIST_ABS_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\crashmodule\\SharedIO/BrnCrashModuleNetworkIOInterfaces.h"
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::IsValid (per-row matrix validity)

// BrnWorld::CrashIO::NetworkOutputInterface
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AddOwnedTrafficUpdate @ 0x827C3528). Network
// OUTPUT view of locally-owned crashing traffic: a single fixed-capacity (24) crashing-traffic
// update queue (the lone member at offset 0). Construct / Clear / GetCrashingTrafficUpdateQueue
// follow the queue-forwarding convention the X360 build uses for these one-member interfaces.

namespace BrnWorld
{
namespace CrashIO
{

// Total traffic-vehicle index bound. The X360 AddOwnedTrafficUpdate asserts
// "luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC" (the immediate is 0x258 == 600).
// Modelled as a file-visible constant rather than pulling in a shared BrnTraffic header for a
// single bound (the sibling KI_MAX_ACTIVE_RACE_CARS precedent in the network IO header).
const u32 KU_MAX_TOTAL_TRAFFIC = 600;

// Build a CrashingTrafficUpdateEvent{ (u16)luVehicleIndex, lTransform } and append it to the
// queue. The X360 body (1) asserts luVehicleIndex < KU_MAX_TOTAL_TRAFFIC, (2) asserts the
// transform is finite via the inlined per-row rw::math::IsValid( lTransform ) (each of the 4
// rows is NaN-checked lane-by-lane and AND-combined -- modelled here as the per-row IsValid
// AND-chain, the same construction CgsMicrophone uses), then (3) stores the u16 vehicle id and
// the 4 matrix rows into a stack CrashingTrafficUpdateEvent and forwards to the queue's AddEvent
// (the queue is at offset 0, so the asm passes `this` straight through). Both asserts are
// non-gating tripwires.
void NetworkOutputInterface::AddOwnedTrafficUpdate(u32 luVehicleIndex, Matrix44Affine lTransform)
{
    CGS_ASSERT_AT(luVehicleIndex < KU_MAX_TOTAL_TRAFFIC,
               "luVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_ABS_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 308);

    const bool lbValid = rw::math::vpu::IsValid(lTransform.xAxis)
                      && rw::math::vpu::IsValid(lTransform.yAxis)
                      && rw::math::vpu::IsValid(lTransform.zAxis)
                      && rw::math::vpu::IsValid(lTransform.wAxis);
    CGS_ASSERT_AT(lbValid, "rw::math::IsValid( lTransform )", CGS_ARTIST_ABS_BRNCRASHMODULENETWORKIOINTERFACES_H_FILE, 309);

    CrashingTrafficUpdateEvent lEvent;
    lEvent.muVehicleId = static_cast<u16>(luVehicleIndex);
    lEvent.mTransform  = lTransform;

    mCrashingTrafficUpdateQueue.AddEvent(lEvent);
}

}
}
