// BrnSingleMetric.cpp (DWARF BrnSingleMetric.cpp), a member of ARTIST's GUI component unit.
//
// Nothing in ARTIST uses a SingleMetric and the linker removed every function of this file, but it keeps the file's constants:
// 0x8204B8B0..0x8204B8D3 in the unit's block, between BrnPaybackComponent.cpp's and BrnFractionMetric.cpp's.
// The PS3 build still holds the functions (0x39B9EC, 0x39BA74, 0x39BAE0, 0x39BB80, 0x3A096C); they are declared in the header and not written here.
#include "GameSource/Gui/Flow/HUD/Components/BrnSingleMetric.h"

namespace BrnGui
{
    const char SingleMetric::KAC_VALUE_COMPONENT[10] = "value_cpt";     // :26, 0x8204B8B0
    const char SingleMetric::KAC_LABEL_COMPONENT[10] = "units_cpt";     // :27, 0x8204B8BC
    const char SingleMetric::KAC_VISIBILITY[12]      = "apt_visible";   // :29, 0x8204B8C8
}
