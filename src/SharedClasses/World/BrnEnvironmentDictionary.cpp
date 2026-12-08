#include "SharedClasses/World/BrnEnvironmentDictionary.h"
#include "SharedClasses/World/BrnEnvironmentTimeLine.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include <cstring>   // memcpy

// =============================================================================================
// SharedClasses/World/BrnEnvironmentDictionary.cpp
//
// Dictionary::BuildResourceName lives inline in BrnEnvironmentDictionary.h.
// =============================================================================================

namespace BrnWorld
{
namespace EnvironmentSettings
{

// ---------------------------------------------------------------------------------------------
// [FLAG BLOCKED: no attested body -- TimeLine::BuildResourceName is not reachable in the ARTIST
// image and has no export.]
//
// DWARF declares `bool TimeLine::BuildResourceName(char*, const char*)`
// (SharedClasses/World/BrnEnvironmentTimeLine.h:83) and the second argument is, by the wave
// note, the "HH_MM" time-of-day stamp of a keyframe. But:
//   * there is no .ida-exports JSON for it (the exporter emits every NAMED function), and
//   * NOTHING in the whole export references it or any "ENV_..." keyframe-name literal -- see
//     the grep + output pasted in the report's BLOCKED section. StreamIn @0x827D31E8, which the
//     wave note suspected of inlining it, does not: it builds no keyframe names at all, it only
//     acquires the season TimeLine resource by the dictionary's own macResourceName string.
// So the format string that would turn (timeline, "HH_MM") into a keyframe resource id is NOT
// recoverable from this image, and inventing one (e.g. "ENV_KF_%s_%s" from the shipped keyframe
// name ENV_KF_Paradise_ingame_junk_city_1200) would be fabrication.
//
// This body therefore does the safe thing -- it produces an EMPTY name and reports failure, so a
// future caller cannot silently acquire a wrong resource -- and the missing item is listed under
// BLOCKED with a CONDUCTOR DUMP REQUEST for the function's address/body.
// ---------------------------------------------------------------------------------------------
bool TimeLine::BuildResourceName( char* lpacName, const char* lpcTime )
{
    (void)lpcTime;

    if ( lpacName != 0 )
    {
        lpacName[ 0 ] = '\0';
    }
    return false;
}

}
}
