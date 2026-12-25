#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h" // BrnTraffic::KU_INVALID_HULL
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                           // CGS_ASSERT + MessageAt

// BrnTraffic::BrnTrafficIO::TrafficNetworkInputInterface::ActivateHull @ 0x82558AB8
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Validates the incoming hull-activation request
// (three non-gating asserts, verbatim X360 strings), packs an ActivateHullEvent on the stack and
// AddEventSafe's it onto the embedded queue. The X360 builds the 12-byte event store-for-store:
//   v9  = leActiveRaceCarIndex  (s32 @ +0)
//   v10 = (u16)luNewActiveHull  (sth   @ +4)
//   v11 = luUpdateFrame         (s32 @ +8)
// then calls AddEventSafe(&mActivateHullQueue, &event). The interface's `this` IS the embedded
// queue (mActivateHullQueue at offset 0), so passing `&mActivateHullQueue` matches the X360.

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"

namespace BrnTraffic
{
namespace BrnTrafficIO
{

    // Construct / GetActivateHullQueue / SetDiverged / HasDiverged (DWARF h:76/:88/:92/:95) are
    // header inline: ARTIST has no out-of-line copy of any of them.
}
}

#undef CGS_ARTIST_FILE
