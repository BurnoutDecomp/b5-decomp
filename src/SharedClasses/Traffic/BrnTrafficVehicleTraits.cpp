// =============================================================================
// BrnTrafficVehicleTraits.cpp -- owning .cpp for BrnTraffic::VehicleTraits. The two
// getters (:49 / :50) are inline in the header, as the console inlines them too.
// What lands here is the never-called layout pin, a member function because every
// data member is private. EndianSwap (:55) is defined empty below (a BrnTrafficUnity2 member).
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficVehicleTraits.h"
#include <cstddef>   // offsetof

namespace BrnTraffic
{
    // BrnTrafficVehicleTraits.cpp:43 -- empty on the console (DWARF lists no statement, ARTIST has no symbol).
    void VehicleTraits::EndianSwap()
    {
    }

    void VehicleTraits::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, mfSwervingAmountModifier) == 0x00), "mfSwervingAmountModifier");
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, mfAcceleration)           == 0x04), "mfAcceleration");
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, muCuttingUpChance)        == 0x08), "muCuttingUpChance");
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, muTailgatingChance)       == 0x09), "muTailgatingChance");
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, muPatience)               == 0x0A), "muPatience");
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, muTantrumAttackCumProb)   == 0x0B), "muTantrumAttackCumProb");
        CGS_STATIC_ASSERT((offsetof(VehicleTraits, muTantrumStopCumProb)     == 0x0C), "muTantrumStopCumProb");

        // GetVehicleTraitsForVehicleType @0x82705DF0 addresses the table as
        // `mpaVehicleTraits + traitsId*16` (`slwi r11,r24,4`). Pointer-free record, so
        // the same 16 bytes on the host.
        CGS_STATIC_ASSERT((sizeof(VehicleTraits) == 16), "VehicleTraits stride");
    }
}
