#pragma once

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

class System;

u32 GetCpuCycle();

class Profiler
{
public:
    f32 GetCpuLastSecond();
    void Start()
    {
        mStartCycle = GetCpuCycle();
    }

    void End();

private:
    friend class System;
    static Profiler *CreateInstance(System *system);
    virtual void Release();

    enum { WRAP_BITS = 6, INT_BITS = sizeof(int) * 8 };

    f64 mNextTick;
    f32 mCurrentCpu;
    u32 mCyclesPerSecond;
    u32 mStartCycleSecond;
    u32 mStartCycle;
    u32 mLastCycle;
    u32 mPeakCycles;
    s32 mFirstVal;
    s32 mWrapCount;
    System *mpSystem;

    virtual ~Profiler();
};

} // namespace core
} // namespace audio
} // namespace rw
