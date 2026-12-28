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

// The X360 audio PDB: rw::audio::core::Min(int, int).
inline int Min(int a, int b)
{
    return a < b ? a : b;
}

// DWARF pbase.h:347.
struct CpuCycleAverager
{
    // ARTIST System::New2<Voice> 0x82B6E140 and CpuLoadBalancer's constructor carry it inline.
    CpuCycleAverager() : mSlotSwitcher(0) {}

    // The X360 audio PDB's lines (pbase.h:359, then 361..363) scale the cycles before the three stores.
    void OverRide(f32 cycles)
    {
        const f32 normalized = cycles * (1.0f / CPU_CLOCK_MULTIPLIER);

        mAverage = normalized;
        mHistory[0] = normalized;
        mHistory[1] = normalized;
    }

    void Average(f32 value)
    {
        mAverage = (mHistory[0] + mHistory[1] + value) * 0.33333334f; // ARTIST 0x820065E0
        mHistory[mSlotSwitcher] = value;
        mSlotSwitcher = (mSlotSwitcher == 0) ? 1 : 0;
    }

    // pbase.h:380. No code of ARTIST calls it; it is the header's reader of CPU_CLOCK_MULTIPLIER, which every unit that
    // includes this header holds (0x8208F894).
    f32 GetAverage()
    {
        return mAverage * CPU_CLOCK_MULTIPLIER;
    }

    f32 mAverage;
    f32 mHistory[2];
    s32 mSlotSwitcher;
};

} // namespace core
} // namespace audio
} // namespace rw
