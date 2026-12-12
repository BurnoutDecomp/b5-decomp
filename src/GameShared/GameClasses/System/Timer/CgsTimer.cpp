#include "types.hpp"
#include "GameShared/GameClasses/System/Timer/CgsTimer.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsSystem::Timer::Prepare @ 0x828D72E0
//   CgsSystem::Timer::Update  @ 0x828D7320
//   CgsSystem::Timer::Reset   @ 0x828D73A0
//
// A fractional tick accumulator: Update advances the fraction by the base time step times the
// multiplier each frame, bumping the frame count and carrying whole seconds out of the fraction
// once it reaches 1. The class is declared in CgsTimer.h (the canonical Timer home); the bodies
// live here.

namespace CgsSystem
{
    bool Timer::Prepare(float lfBaseTimeStep)
    {
        mfFraction                    = 0.0f;
        mfBaseTimeStep                = lfBaseTimeStep;
        miFrameCount                  = 0;
        miSecondCount                 = 0;
        mbRunning                     = false;
        mfTimeStepMultiplier          = 1.0f;
        mfRequestedTimeStepMultiplier = 1.0f;
        return true;
    }

    Timer* Timer::Reset()
    {
        mfFraction    = 0.0f;
        miFrameCount  = 0;
        miSecondCount = 0;
        return this;
    }

    Timer* Timer::Update()
    {
        if (mbRunning)
        {
            // PS3 line table (CgsTimer.cpp:112..:122): multiplier, frame count, fraction, then the carry.
            mfTimeStepMultiplier = mfRequestedTimeStepMultiplier;
            ++miFrameCount;
            mfFraction += mfBaseTimeStep * mfTimeStepMultiplier;

            if (mfFraction >= 1.0f)
            {
                int liSecondOverflow = static_cast<int>(mfFraction);
                mfFraction -= static_cast<float>(liSecondOverflow);
                miSecondCount += liSecondOverflow;
            }
        }
        return this;
    }
}
