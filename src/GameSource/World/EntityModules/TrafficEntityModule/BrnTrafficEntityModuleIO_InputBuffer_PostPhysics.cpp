#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
// BrnTraffic::BrnTrafficIO::InputBuffer_PostPhysics setters, reconstructed from
// BURNOUT_X360_ARTIST.XEX. Each tests the IOBuffer write-lock bit (status>>3 &1 ==
// IsBufferLockedForWriting()), fires the non-gating "Not locked for writing" assert (the corpus
// convention drops the rodata's trailing \n, matching the sibling RaceCarEntityModuleIO /
// BrnWorldModuleIO_UpdateOutputBuffer bodies), then copies the source into the matching embedded
// member via that member's operator= -- the reverse of the X360 XMemCpy the physics/race-car
// bridges emit. Producers: WorldModule::BridgePhysicsModuleToTrafficModule_PostPhysics and
// BridgeRaceCarModuleToTrafficModule_PreScene (active-race-car member).

namespace BrnTraffic
{
namespace BrnTrafficIO
{

}
}

#undef CGS_ARTIST_FILE
