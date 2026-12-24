// ===================================================================================
// SharedClasses/Trigger/BrnTriggerBase.cpp
// ===================================================================================
#include "SharedClasses/Trigger/BrnTriggerBase.h"

namespace BrnTrigger
{

// ARTIST 0x82F2C8EC, four pointers (DWARF BrnTriggerBase.h:61). TriggerQueryManagerDebugComponent::Construct reads them
// @0x8236E98C..0x8236E9CC.
const char* TriggerRegion::KPAC_TRIGGER_TYPE_STRINGS[TriggerRegion::E_TYPE_COUNT] =
{
    "Landmark",        // 0x820A3640
    "Blackspot",       // 0x8202DD20
    "GenericRegion",   // 0x820A3630
    "VFXBoxRegion",    // 0x8202DD2C
};

} // namespace BrnTrigger
