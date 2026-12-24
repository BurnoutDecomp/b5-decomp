#pragma once

// DWARF GameSource/GameState/Progression/BrnInterestManager.h: the record InterestInterface holds by value. The manager class itself
// is not recovered here.

#include "types.hpp"
#include "BrnCommonTypes.h"             // CgsID
#include "GameSource/BurnoutConstants.h" // EActiveRaceCarIndex

namespace BrnProgression
{
    // BrnInterestManager.h:36
    enum InterestTrigger
    {
        E_IT_VERY_CLOSE_TO_PURSUIT = 0,
        E_IT_CLOSE_TO_PURSUIT = 1,
        E_IT_NO_EVENTS_AGAINST = 2,
        E_IT_TAKEDOWNS_TO_IN_LAST_EVENT = 3,
        E_IT_MANY_TAKEDOWNS_TO_IN_LAST_EVENT = 4,
        E_IT_NO_TAKEDOWNS_TO = 5,
        E_IT_DONT_HAVE_HIS_CAR = 6,
        E_IT_DONT_HAVE_HIS_CAR_AND_IS_FASTEST = 7,
        E_IT_DONT_HAVE_HIS_CAR_AND_IS_HEAVIEST = 8,
        E_IT_LOWEST_SPEED = 9,
        E_IT_LOWEST_AGGRESSION = 10,
        E_IT_HIGHEST_SPEED = 11,
        E_IT_HIGHEST_AGGRESSION = 12,
        E_IT_HIGHEST_SKILL = 13,
        E_IT_HAVENT_SEEN_HIM_FOR_A_WHILE_AND_HAVE_HIS_CAR = 14,
        E_IT_HAVENT_SEEN_HIM_FOR_A_WHILE_AND_DONT_HAVE_HIS_CAR = 15,
        E_IT_YOU_ARE_IN_HIS_CAR = 16,
        E_IT_YOU_ARE_IN_HIS_CAR_AND_GOT_IT_RECENTLY = 17,
        E_IT_MANY_TAKEDOWNS_FROM = 18,
        E_IT_MANY_TAKEDOWNS_TO = 19,
        E_IT_HIGH_TAKEDOWN_FROM_RATIO = 20,
        E_IT_HIGH_TAKEDOWN_TO_RATIO = 21,
        E_IT_MANY_VERTICAL_TAKEDOWNS_FROM = 22,
        E_IT_MANY_VERTICAL_TAKEDOWNS_TO = 23,
        E_IT_RACED_MANY_TIMES = 24,
        E_IT_COUNT = 25,
    };

    // BrnInterestManager.h:89
    struct InterestData
    {
    private:
        CgsID               miCarId;                // :113
        EActiveRaceCarIndex meActiveRaceCarIndex;   // :114
        s32                 miInterestRating;       // :115
        InterestTrigger     meHighestTrigger;       // :116
    };
}
