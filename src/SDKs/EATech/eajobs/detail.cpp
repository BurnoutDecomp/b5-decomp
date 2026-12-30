#include "SDKs/EATech/eajobs/detail.h"

#include "SDKs/EATech/eajobs/jobs.h"             // EA::Jobs::TicksToSeconds
#include "eathread/eathread.h"

#include <xtl.h> // QueryPerformanceCounter, LARGE_INTEGER

namespace EA
{
namespace Jobs
{
namespace Detail
{
    // @ 0x82BC9B60
    bool WaitOnYieldHelper(WaitOnYieldCallback waitOnCallback,
                          void*               callbackContext,
                          s32                 sleepInMs,
                          u64                 ticksAtStartOfWait,
                          bool&               displayedDeadlockWarning)
    {
        WaitOnControl control = WAIT_ON_YIELD_THEN_CONTINUE;

        if (waitOnCallback)
        {
            control = waitOnCallback(callbackContext);
            if (control == WAIT_ON_CANCEL)
                return false;
        }

        if (sleepInMs >= 0)
        {
            const EA::Thread::ThreadTime sleepTime = sleepInMs;
            EA::Thread::ThreadSleep(&sleepTime);
        }

        // ARTIST 0x82BC9BC0-0x82BC9BFC: sixteen processor yields.
        if (control == WAIT_ON_YIELD_THEN_CONTINUE)
        {
            YieldProcessor(); YieldProcessor(); YieldProcessor(); YieldProcessor();
            YieldProcessor(); YieldProcessor(); YieldProcessor(); YieldProcessor();
            YieldProcessor(); YieldProcessor(); YieldProcessor(); YieldProcessor();
            YieldProcessor(); YieldProcessor(); YieldProcessor(); YieldProcessor();
        }

        if (!displayedDeadlockWarning)
        {
            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);

            // The wait goes on for eight seconds (0x82004C88) before the callback is asked.
            if (TicksToSeconds(static_cast<u64>(counter.QuadPart) - ticksAtStartOfWait) > 8.0f &&
                GetTimeOutCallback() && !GetTimeOutCallback()())
            {
                return false;
            }
        }

        return true;
    }
}
}
}
