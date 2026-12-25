#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"  // BrnTraffic::MakeTrafficEntityId
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include <cstddef>   // offsetof
#define CGS_ARTIST_ABS_BRNTRAFFICTORACECARINTERFACE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\SharedIO/BrnTrafficToRaceCarInterface.h"

// BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene member bodies, reconstructed from
// BURNOUT_X360_ARTIST.XEX. Two producers on the traffic module's pre-scene race-car interface:
// AddPotentialStompee (the stomp-candidate buffer) and SetSympatheticCrasher (the sympathetic-
// crash bit set).

namespace BrnTraffic
{
namespace BrnTrafficIO
{
    // Local mirror of BrnTraffic::TrafficEntityModule::KU_MAX_STANDARD_TRAFFIC (asm immediate 0x190).
    // Avoids pulling the heavy BrnTrafficEntityModule.h just for the bound.
    static const u32 KU_MAX_STANDARD_TRAFFIC = 0x190; // 400

    // BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene::Construct
    //   -- NO out-of-line console body: it is header-inline (BrnTrafficToRaceCarInterface.h, DWARF
    // :82), inlined by OutputBuffer_PreScene::Construct @0x82761790 and by InputBuffer_PostScene::
    // Construct @0x822EA5E8.

}
}
