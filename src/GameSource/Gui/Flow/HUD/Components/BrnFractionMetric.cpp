// BrnFractionMetric.cpp (DWARF BrnFractionMetric.cpp), a member of ARTIST's GUI component unit.
//
// Nothing in ARTIST uses a FractionMetric and the linker removed every function of this file, but it keeps the file's constants:
// 0x8204B8D4..0x8204B917 in the unit's block, between BrnSingleMetric.cpp's and BrnBoostMessageItem.cpp's.
// The PS3 build still holds the functions (0x39BBE0, 0x39BC84, 0x39BD24, 0x3BA43C, 0x3BA558, 0x3BA6C4); they are declared in the header and not written here.
#include "GameSource/Gui/Flow/HUD/Components/BrnFractionMetric.h"

namespace BrnGui
{
    const char FractionMetric::KAC_NUMERATOR_COMPONENT[20]   = "value_numerator_cpt";     // :26, 0x8204B8D4
    const char FractionMetric::KAC_DENOMINATOR_COMPONENT[22] = "value_denominator_cpt";   // :27, 0x8204B8E8
    const char FractionMetric::KAC_LABEL_COMPONENT[10]       = "units_cpt";               // :28, 0x8204B900
    const char FractionMetric::KAC_VISIBILITY[12]            = "apt_visible";             // :30, 0x8204B90C
}
