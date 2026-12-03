#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h" // BrnTraffic::KU_MAX_TOTAL_TRAFFIC
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::IsValid (per-row matrix validity)

// BrnWorld::CrashIO::NetworkInputInterface
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Construct @ 0x82592798,
// MarkRaceCarForUpdate @ 0x8254E6F8, operator= @ 0x823C8A78). Per-player network input
// view of crashing traffic: an active-race-car bitset plus one fixed-capacity (24) update
// queue per race car. AddTrafficUpdate and IsRaceCarMarkedForUpdate have out-of-line console
// copies and are bodied here; Clear is header-inline.

namespace BrnWorld
{
namespace CrashIO
{

// Reset the active-car bitset, then construct every per-car queue against its inline
// storage (each EventQueue<T,24>::Construct points the base queue at its maEvents buffer,
// sets miMaxLength = 24, miLength = 0). The X360 body inlines both the per-queue construct
// (writing mpEvents/miMaxLength) and a follow-up miLength clear; modelled as the per-queue
// Construct plus the bitset clear.
void NetworkInputInterface::Construct()
{
    // DWARF h:166 liRaceCar; ARTIST constructs the queues first, then runs the inlined Clear()
    // (the bitset store and the miLength loop, 0x82592804..0x82592820).
    for (s32 liRaceCar = 0; liRaceCar < KI_MAX_ACTIVE_RACE_CARS; ++liRaceCar)
    {
        maCrashingTrafficUpdateQueues[liRaceCar].Construct();
    }

    Clear();
}

// Per-instance copy assignment. The X360 body copies the 8-byte active-car bitset, then for
// each of the 8 per-car queues resets the destination length to 0 and Appends every live
// event from the matching source queue (no buffer re-pointing -- the destination is assumed
// already Constructed). Returns *this.
NetworkInputInterface& NetworkInputInterface::operator=(const NetworkInputInterface& lOther)
{
    mActiveRaceCars = lOther.mActiveRaceCars;

    for (s32 liRaceCar = 0; liRaceCar < KI_MAX_ACTIVE_RACE_CARS; ++liRaceCar)
    {
        maCrashingTrafficUpdateQueues[liRaceCar].Clear();
        maCrashingTrafficUpdateQueues[liRaceCar].Append(lOther.maCrashingTrafficUpdateQueues[liRaceCar]);
    }

    return *this;
}

}
}
