#pragma once

// The bodies of TrafficPhysicsInfo's two stuck tests (:221 / :224). Only ARTIST's two traffic units hold their threshold
// (0x820BA62C, 0x820C0E5C). The physics unit, which also includes BrnTrafficEntityModule.h, goes from the ICE constants straight to the
// menu styles (0x8208F8CC, 0x8208F8D0), so they do not name it there.
// (The race car and AI units include this file for another reason, given at their include lines.)

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo.h"

namespace BrnTraffic
{
    inline bool TrafficPhysicsInfo::IsStuckFront() const
    {
        return mfStuckTimeFront > KF_VEHICLE_IS_STUCK_TIME;
    }

    inline bool TrafficPhysicsInfo::IsStuckBack() const
    {
        return mfStuckTimeBack > KF_VEHICLE_IS_STUCK_TIME;
    }
}
