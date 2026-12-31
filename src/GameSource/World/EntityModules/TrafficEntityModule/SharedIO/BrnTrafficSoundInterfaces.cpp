// =============================================================================
// BrnTrafficSoundInterfaces.cpp  (owning .cpp for TrafficSoundOutputInterface)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Bodies the out-of-line members of the
// traffic->sound output buffer (GetTrafficEntityCount and GetTrafficEntity are header-inline):
//   BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface::AddTrafficEntity     @ 0x827107A8
// Layout in BrnTrafficSoundInterfaces.h.
// =============================================================================

#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnTraffic
{
namespace BrnTrafficIO
{

// X360 @ 0x823A7F18. TrafficSoundOutputInterface copy-assignment. Copies the live count
// (mu16EntityCount @0) then whole-copies all KU_MAX_ENTITIES (32) TrafficSoundEntity records
// of maActiveEntityList (X360 unrolls 8 entities/loop x 4, element stride 0x50 == 80).
// Returns *this. Callers: BrnSound::Module::Io::RootInputBuffer::SetTrafficOutputInterface,
// BrnWorldIO::UpdateOutputBuffer::SetTrafficSoundOutputInterface.
TrafficSoundOutputInterface& TrafficSoundOutputInterface::operator=(
    const TrafficSoundOutputInterface& lrSource)
{
    mu16EntityCount = lrSource.mu16EntityCount;                     // @0x00
    for (u32 luIndex = 0; luIndex < KU_MAX_ENTITIES; ++luIndex)     // 32 entities x 80B
        maActiveEntityList[luIndex] = lrSource.maActiveEntityList[luIndex];
    return *this;
}

}
}
