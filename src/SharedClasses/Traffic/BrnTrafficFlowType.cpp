// =============================================================================
// BrnTrafficFlowType.cpp -- DWARF home of BrnTraffic::FlowType::FixUp (cpp:40) and FixDown (cpp:65), a member of
// ARTIST's BrnTrafficUnity2 (the unit's DWARF cpp dumps list the file; it holds no assert, so the unity map's
// __FILE__ scan could not see it). ARTIST has no standalone symbol for either: TrafficData::FixUp 0x827637D8 /
// FixDown 0x82763CB8 inline them (`p[0] += base; p[4] += base`).
//
// PS3 bodies (DecFIGS ELF 0x98B170 / 0x989AD8, lines :47 / :48 then the loop :50, and :69 the loop then :74 / :75):
// the two slot rebases through rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr and a counted loop over the
// vehicle types whose body is empty on the console (DWARF's variable hint lists luVehicleType at :42 / :67 and
// the dump holds no statement), the same shape as Hull::FixUp's element walks.
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficFlowType.h"
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (DWARF ptrnative.h)

namespace BrnTraffic
{
    // BrnTrafficFlowType.cpp:40
    void FlowType::FixUp(const void* lpBaseData)
    {
        uint32_t luVehicleType;

        mpauVehicleTypeIds = rw::RwPtrAddBasePtr(mpauVehicleTypeIds, lpBaseData);
        mpauCumulativeProb = rw::RwPtrAddBasePtr(mpauCumulativeProb, lpBaseData);

        for (luVehicleType = 0; luVehicleType < muNumVehicleTypes; luVehicleType++)
        {
        }
    }

    // BrnTrafficFlowType.cpp:65
    void FlowType::FixDown(const void* lpBaseData)
    {
        uint32_t luVehicleType;

        for (luVehicleType = 0; luVehicleType < muNumVehicleTypes; luVehicleType++)
        {
        }

        mpauVehicleTypeIds = rw::RwPtrSubtractBasePtr(mpauVehicleTypeIds, lpBaseData);
        mpauCumulativeProb = rw::RwPtrSubtractBasePtr(mpauCumulativeProb, lpBaseData);
    }
}
