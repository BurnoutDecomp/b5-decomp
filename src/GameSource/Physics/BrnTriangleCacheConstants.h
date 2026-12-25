#pragma once

#include "types.hpp"

// DWARF BrnTriangleCacheConstants.h:34..:39: where each kind of object starts in the shared triangle cache.
namespace BrnPhysics
{
    const s32 KI_RACE_CAR_CACHE_START_INDEX       = 0;
    const s32 KI_TRAFFIC_CACHE_START_INDEX        = 8;
    const s32 KI_PROP_CACHE_START_INDEX           = 28;
    const s32 KI_PROP_PART_CACHE_START_INDEX      = 43;
    const s32 KI_DETACHED_PART_CACHE_START_INDEX  = 73;
    const s32 KI_DETACHED_WHEEL_CACHE_START_INDEX = 123;
}
