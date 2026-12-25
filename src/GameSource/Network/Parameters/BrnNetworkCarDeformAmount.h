#pragma once

#include "types.hpp"

namespace BrnNetwork
{
    // The deformation a deformed car is shown with; BrnNetworkPlayerParams.h's accessors read it. ARTIST loads it from the constant
    // block of the network unit (0x82087030), and more than twenty units hold it, some before the text tables (0x820C3B84),
    // where BrnNetworkPlayerParams.h and its includes cannot stand yet: it comes from a small header.
    // PROVISIONAL NAME AND HOME: later than the DWARF build.
    static const f32 KF_CAR_DEFORMED_AMOUNT = 0.85f;
}
