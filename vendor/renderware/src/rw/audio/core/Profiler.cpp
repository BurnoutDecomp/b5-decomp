#include "rw/audio/core/Profiler.h"

#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

#if defined(_XBOX) && defined(_MSC_VER)
// The separate Xbox 360 SDK image and ARTIST use the same shared exits.
#pragma optimize("s", on)
#endif
void Profiler::Release()
{
    this->~Profiler();
}

Profiler::~Profiler()
{
}

f32 Profiler::GetCpuLastSecond()
{
    return mCurrentCpu;
}

void Profiler::End()
{
    const u32 cycle = GetCpuCycle();
    const f64 now = mpSystem->mfSystemTime;

    if (cycle < mLastCycle)
        ++mWrapCount;

    const u32 ticks = (cycle - mStartCycle) >> WRAP_BITS;
    mLastCycle = cycle;
    const u32 accumulated = mCyclesPerSecond + ticks;
    mCyclesPerSecond = accumulated;
    if (ticks > mPeakCycles)
        mPeakCycles = ticks;

    if (mNextTick - now > 10.0)
        mNextTick = now;
    const f64 reportTime = mNextTick;
    if (!(now < reportTime))
    {
        const u32 lowerCycle = cycle >> WRAP_BITS;
        const u32 cycleWithWrap = (static_cast<u32>(mWrapCount) << (INT_BITS - WRAP_BITS)) + lowerCycle;
        const f32 interval = static_cast<f32>(cycleWithWrap) - static_cast<f32>(mStartCycleSecond);
        const f32 average = static_cast<f32>(accumulated) / (interval * 0.01f);
        if (!(average < 0.0f) && mFirstVal)
            mCurrentCpu = average;

        mStartCycleSecond = lowerCycle;
        mFirstVal = 1;
        mNextTick = reportTime + 1.0;
        mCyclesPerSecond = 0;
        mWrapCount = 0;
    }
}
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

} // namespace core
} // namespace audio
} // namespace rw
