#include "SharedClasses/Trigger/BrnGenericRegion.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

namespace BrnTrigger
{

// The X360 pointer table begins at 0x820A3A18 and contains 32 big-endian pointers. Each string
// below was read from the corresponding raw image pointer; capitalization, spaces, and the
// original "LargeOverheadobject" spelling are preserved. GenericRegion::GetTypeName @0x82354760
// indexes this table by meType.
const char* GenericRegion::KAPC_GENERIC_REGION_TYPE_STRINGS[GenericRegion::E_TYPE_COUNT] =
{
    "Junkyard",                  // 0  E_TYPE_JUNK_YARD
    "GasStation",                // 1  E_TYPE_GAS_STATION
    "BodyShop",                  // 2  E_TYPE_BODY_SHOP
    "PaintShop",                 // 3  E_TYPE_PAINT_SHOP
    "CarPark",                   // 4  E_TYPE_CAR_PARK
    "SignatureTakedown",         // 5  E_TYPE_SIGNATURE_TAKEDOWN
    "KillzoneTrigger",            // 6  E_TYPE_KILLZONE
    "Stunt",                     // 7  E_TYPE_JUMP
    "StuntProp",                 // 8  E_TYPE_SMASH
    "SignatureCrash",            // 9  E_TYPE_SIGNATURE_CRASH
    "SignatureCrashCamera",      // 10 E_TYPE_SIGNATURE_CRASH_CAMERA
    "RoadLimit",                 // 11 E_TYPE_ROAD_LIMIT
    "OverDriveBoost",            // 12 E_TYPE_OVERDRIVE_BOOST
    "OverDriveStrength",         // 13 E_TYPE_OVERDRIVE_STRENGTH
    "OverDriveSpeed",            // 14 E_TYPE_OVERDRIVE_SPEED
    "OverDriveControl",          // 15 E_TYPE_OVERDRIVE_CONTROL
    "TireShop",                  // 16 E_TYPE_TIRE_SHOP
    "TuningShop",                // 17 E_TYPE_TUNING_SHOP
    "PictureParadise",           // 18 E_TYPE_PICTURE_PARADISE
    "Tunnel",                    // 19 E_TYPE_TUNNEL
    "Overpass",                  // 20 E_TYPE_OVERPASS
    "Bridge",                    // 21 E_TYPE_BRIDGE
    "Warehouse",                 // 22 E_TYPE_WAREHOUSE
    "LargeOverheadobject",       // 23 E_TYPE_LARGE_OVERHEAD_OBJECT
    "NarrowAlley",               // 24 E_TYPE_NARROW_ALLEY
    "Pass Tunnel",               // 25 E_TYPE_PASS_TUNNEL
    "Pass Overpass",             // 26 E_TYPE_PASS_OVERPASS
    "Pass Bridge",               // 27 E_TYPE_PASS_BRIDGE
    "Pass Warehouse",            // 28 E_TYPE_PASS_WAREHOUSE
    "Pass LargeOverheadobject",  // 29 E_TYPE_PASS_LARGEOVERHEADOBJECT
    "Pass NarrowAlley",          // 30 E_TYPE_PASS_NARROWALLEY
    "Ramp",                      // 31 E_TYPE_RAMP
};

// X360 0x82354760. Maps the region's type enum to its human-readable name via
// the static KAPC_GENERIC_REGION_TYPE_STRINGS table. Asserts the type index is in
// range first (BrnGenericRegion.h:231: meType < E_TYPE_COUNT).
const char*
GenericRegion::GetTypeName() const
{
    CGS_ASSERT_AT( meType < E_TYPE_COUNT,
        "meType < E_TYPE_COUNT",
            "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\trigger\\BrnGenericRegion.h", 231 /* ARTIST 0x82354788 */);

    return KAPC_GENERIC_REGION_TYPE_STRINGS[meType];
}

} // namespace BrnTrigger
