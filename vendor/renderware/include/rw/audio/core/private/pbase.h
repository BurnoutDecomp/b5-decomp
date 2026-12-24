#pragma once

// rw::audio::core's private shared constants. Names, types and values: the X360 audio PDB's file-scope data.
// ARTIST keeps the three next to each other at the head of the common object's constants (0x8214AED0..0x8214AED8)
// and CpuLoadBalancer::Balance reads two of them from one base (0x82B6EFA0).

#include "types.hpp" // f32

namespace rw
{
namespace audio
{
namespace core
{

static const f32 PRIORITY_PERMANENT = 100.0f;    // ARTIST 0x8214AED0
static const f32 PI = 3.1415927f;                // ARTIST 0x8214AED4
static const f32 CPU_CLOCK_MULTIPLIER = 64.0f;   // ARTIST 0x8214AED8

} // namespace core
} // namespace audio
} // namespace rw
