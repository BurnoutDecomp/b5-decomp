// =============================================================================
// BrnTrafficKillZone.cpp -- DWARF home of KillZoneRegion::EndianSwap (cpp:82) and KillZone::EndianSwap (cpp:132), a
// member of ARTIST's BrnTrafficUnity2 (it holds no assert, so the unity map's __FILE__ scan could not see it).
// Both are empty on the console: DWARF's cpp dump holds no statement for either and ARTIST has no symbol for any;
// TrafficData::FixUp / FixDown walk the two tables and the calls compile to nothing.
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficKillZone.h"

namespace BrnTraffic
{
    // BrnTrafficKillZone.cpp:82
    void KillZoneRegion::EndianSwap()
    {
    }

    // BrnTrafficKillZone.cpp:132
    void KillZone::EndianSwap()
    {
    }
}
