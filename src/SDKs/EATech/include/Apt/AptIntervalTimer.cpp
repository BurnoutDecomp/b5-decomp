// XDK size optimization matches ARTIST at 0x82AE25A0.

#include "SDKs/EATech/include/Apt/AptIntervalTimer.h"
#include "eathread/eathread_atomic.h"

#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"   // AptValueVector + gpNonGCPoolManager
#include "SDKs/EATech/Apt/DogmaAllocator.h"                    // DOGMA_PoolManager::Deallocate

// AptIntervalTimer member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.

#include "types.hpp"   // intptr_t for the array-cookie byte arithmetic

// The shared Apt fixed-size pool (X360 off_8324D808) the timer array is allocated
// from / freed back to (the same single pool gpNonGCPoolManager aliases). The
// array deleting destructor frees its pool block through this handle.
extern DOGMA_PoolManager* gpNonGCPoolManager;   // off_8324D808

// ---- ctor @ 0x82AE2548 ---------------------------------------------------
AptIntervalTimer::AptIntervalTimer()
    : mpActiveValue(0), mpCBFunction(0), mfInterval(0.0f), mfElapsed(0.0f), mParams(6)
{
    // mpContext(+0x10) and miId(+0x20) stay unset: the setInterval path fills them.
}

// ---- CleanParams @ 0x82ADF120 --------------------------------------------
// Pop (and Release) every value currently on the param stack. The X360 snapshots
// the live count once and pops exactly that many times (pop() also decrements the
// count), leaving the stack empty.
void AptIntervalTimer::CleanParams()
{
    s32 liRemaining = mParams.mnTop;
    if (liRemaining > 0)
    {
        do
        {
            mParams.pop();
        }
        while (--liRemaining != 0);
    }
}

// ---- ~AptIntervalTimer @ 0x82AE25A0 --------------------------------------
// Empty the param stack, then free its backing slot array (the inlined free half
// of AptValueVector::Shutdown -- the X360 dtor does not bother re-zeroing the
// members of an object that is being destroyed).
AptIntervalTimer::~AptIntervalTimer()
{
    CleanParams();

    if (mParams.mppItems != 0)
    {
        gpNonGCPoolManager->Deallocate(mParams.mppItems, 4 * mParams.mnCapacity);
    }
}

// ---- GenerateId @ 0x82ADF170 ---------------------------------------------
// Next process-unique interval id. The X360 lazily zero-initialises a module
// counter (function-local-static init guard) and returns an atomic pre-increment.
s32 AptIntervalTimer::GenerateId()
{
    static EA::Thread::AtomicInt32 snId(0);   // PS3 names it; 0x8324E8F0, its guard 0x8324E8F4
    ++snId;
    const s32 nId = snId;   // the name is ours: 0x82ADF174 keeps the guard in r9, which needs the value in a local
    return nId;
}
