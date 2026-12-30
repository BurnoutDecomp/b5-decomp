#ifndef EA_JOBS_DETAIL_H
#define EA_JOBS_DETAIL_H

#include "SDKs/EATech/eajobs/job_types.h"

// SDKs/EATech/eajobs/detail.h
//
// EA::Jobs::Detail namespace-scope helpers. This header homes:
//   WaitOnYieldHelper @ 0x82BC9B60
// the shared "should I keep spinning?" decision used by JobInstanceHandle::WaitOn:
// optionally run a user callback, optionally sleep, then decide whether to yield
// again based on an elapsed-time budget and an optional global watchdog predicate.
//
// Vendor EA code reconstructed in its canonical home.

namespace EA
{
namespace Jobs
{
namespace Detail
{
    // A user wait callback: returns nonzero to keep waiting, 0 to stop. (X360 calls
    // it through ctr with the single arg in r3.)
    typedef WaitOnCallback* WaitOnYieldCallback;

    // @ 0x82BC9B60 -- one iteration of WaitOn's yield loop.
    //   waitOnCallback           : optional predicate; if present and it returns 0, stop (false).
    //   callbackContext          : argument passed to waitOnCallback.
    //   sleepInMs                : if >= 0, sleep this many ms (via EA::Thread::ThreadSleep).
    //   ticksAtStartOfWait       : the QPC tick stamp the wait started at (elapsed budget base).
    //   displayedDeadlockWarning : once set, the timeout callback is not asked again. Signature and names of the X360 audio debug data.
    // Returns true to continue yielding, false to give up (a bool: JobInstanceHandle::WaitOn
    // 0x82BCA510 tests the result with `clrlwi. r11,r3,24`).
    bool WaitOnYieldHelper(WaitOnYieldCallback waitOnCallback,
                          void*               callbackContext,
                          s32                 sleepInMs,
                          u64                 ticksAtStartOfWait,
                          bool&               displayedDeadlockWarning);
}
}
}

#endif // EA_JOBS_DETAIL_H
