#pragma once

// BrnWorld::ENearMissType, the category of a fired near-miss chain event (DWARF BrnNearMissEnum.h:30, names and values).
// A header of its own: BrnBoostStrategy.h needs the enum, and ARTIST's .rdata has that header's constants before
// BrnNearMissData.h's.

namespace BrnWorld
{
    enum ENearMissType
    {
        E_NEAR_MISS_TYPE_NORMAL_TRAFFIC           = 0,
        E_NEAR_MISS_TYPE_NORMAL_OTHERRACECAR      = 1,
        E_NEAR_MISS_TYPE_CRASHESCAPE_TRAFFIC      = 2,
        E_NEAR_MISS_TYPE_CRASHESCAPE_OTHERRACECAR = 3
    };
}
