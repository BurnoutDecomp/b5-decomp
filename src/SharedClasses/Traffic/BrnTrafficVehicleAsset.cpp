// =============================================================================
// BrnTrafficVehicleAsset.cpp -- owning .cpp for BrnTraffic::VehicleAsset. The two
// accessors (:49 / :50) are inline in the header, as the console inlines them too.
// EndianSwap (:55) is defined empty below (a BrnTrafficUnity2 member).
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficVehicleAsset.h"
#include <cstddef>   // offsetof

namespace BrnTraffic
{
    // BrnTrafficVehicleAsset.cpp:39 -- empty on the console (DWARF lists no statement, ARTIST has no symbol).
    void VehicleAsset::EndianSwap()
    {
    }

    // Never called. Pins the serialised asset record at 8 bytes: the shipped
    // B5TRAFFIC.BNDL asset block is 27 * 8 and tiles exactly between mpaVehicleAssets
    // and mpaKillZoneIds. Pointer-free, so console and host footprints are identical.
    void VehicleAsset::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(VehicleAsset, mVehicleId) == 0), "VehicleAsset::mVehicleId @+0");
        CGS_STATIC_ASSERT((sizeof(VehicleAsset) == 8), "VehicleAsset stride");
    }
}
