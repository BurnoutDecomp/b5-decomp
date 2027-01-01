#include "SDKs/EATech/eajobs/jobs.h"

#include <xtl.h> // native atomic intrinsics

// ARTIST calls this real XDK conversion helper even for the cold frequency.
extern "C" f64 __u64tod(u64 value);

// ============================================================================
// SDKs/EATech/eajobs/jobs.cpp
//
// EA::Jobs namespace-level facade helpers, reconstructed store-for-store from the
// X360 .XEX (BURNOUT_X360_ARTIST.XEX):
//   EA::Jobs::AtomicIncrement @ 0x82BCC6C0
//   EA::Jobs::AtomicStore     @ 0x82BCC6E8
//   EA::Jobs::SetAllocator    @ 0x82BC9830
//   EA::Jobs::TicksToSeconds  @ 0x82BC9988
//
// Vendor EA code reconstructed in its canonical home.
// ============================================================================

namespace EA
{
namespace Jobs
{
    // Both stand in the unnamed namespace: the PS3's symbols are EA::Jobs::`anonymous namespace'::gAllocator and
    // ::gTimeOutCallback (read at 0xDA26EC). It is not the same as `static`: the compiler then loads the allocator's
    // vtable after the arguments of Alloc (ARTIST 0x82BCC3CC, 0x82BCBD88, 0x82BCBE04).
    namespace
    {
        // off_8327F280 -- the process-wide Jobs allocator, installed by SetAllocator
        // and consumed by the rest of the job_manager SDK.
        Allocator* gAllocator = 0;

        // 0x8327F284 (DecFIGS gTimeOutCallback), null until a host installs one.
        TimeOutCallback* gTimeOutCallback = 0;
    }

    // @ 0x82BCC6C0 -- atomic increment of *puLocation; returns the new value (EA::Jobs::AtomicIncrement, PS3 thunk 0x82253C).
    u32 AtomicIncrement(u32* puLocation)
    {
        return static_cast<u32>(_InterlockedIncrement(reinterpret_cast<volatile long*>(puLocation)));
    }

    // @ 0x82BCC6E8 -- atomic store of uValue into *puLocation; returns puLocation.
    u32* AtomicStore(u32* puLocation, u32 uValue)
    {
        _InterlockedExchange(reinterpret_cast<volatile long*>(puLocation),
                             static_cast<long>(uValue));
        return puLocation;
    }

    // @ 0x82BC9830 -- store the supplied allocator into the file static.
    void SetAllocator(Allocator& allocator)
    {
        gAllocator = &allocator;
    }

    // Typed view of the installed allocator (off_8327F280) for the SDK's
    // scalar-deleting destructors. The stored object is the polymorphic Jobs
    // allocator; the host installs it via SetAllocator.
    Allocator& GetAllocator()
    {
        return *gAllocator;
    }

    TimeOutCallback* GetTimeOutCallback()
    {
        return gTimeOutCallback;
    }

    // @ 0x82BC9988 -- native 49,875,000-Hz ticks; cache the reciprocal on first use.
    f32 TicksToSeconds(u64 uTicks)
    {
        static f64 ldSecondsPerTick = 0.0;
        if (ldSecondsPerTick == 0.0)
            ldSecondsPerTick = 1.0 / __u64tod(static_cast<u64>(0x02F90838u));
        return static_cast<f32>(static_cast<f64>(uTicks) * ldSecondsPerTick);
    }
}
}
