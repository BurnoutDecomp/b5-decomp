#ifndef EA_JOBS_JOBS_H
#define EA_JOBS_JOBS_H

#include "types.hpp"
#include <xtl.h> // _InterlockedCompareExchange
#include "coreallocator/icoreallocator_interface.h"

// SDKs/EATech/eajobs/jobs.h
//
// EA::Jobs namespace-level facade helpers for the EA Tech "job_manager" SDK,
// reconstructed from the X360 .XEX (BURNOUT_X360_ARTIST.XEX). Sibling to the
// committed EA::Jobs::Event (event.h) / EA::Jobs::EntryPoint (entrypoint.cpp)
// surfaces -- this header homes the loose namespace-scope functions:
//
//   AtomicIncrement(u32* puLocation)          @ 0x82BCC6C0
//   AtomicStore(u32* puLocation, u32 uValue)  @ 0x82BCC6E8
//   SetAllocator(Allocator& allocator)        @ 0x82BC9830
//   TicksToSeconds(u64 uTicks)                @ 0x82BC9988
//
// Vendor EA code reconstructed in its canonical home; members/names follow the EA
// SDK convention, not the Brn/Cgs project convention.

namespace EA
{
namespace Jobs
{
    // The process-wide Jobs allocator (the off_8327F280 object SetAllocator
    // installs). Only the Free virtual the SDK's scalar-deleting destructors
    // dispatch into is committed (the X360 asm proves the call site: allocator
    // vtable slot +0x0C, called as Free(this, ptr, 0)). The concrete allocator is
    // installed by the host and lives outside this group; this is the minimal
    // abstract surface the SDK calls BY NAME.
    typedef EA::Allocator::ICoreAllocator Allocator;

    // @ 0x82BC9830 sibling -- typed view of the installed allocator (off_8327F280),
    // for the SDK's class operator new and delete. A reference, as the X360 audio debug data declares it
    // (?GetAllocator@Jobs@EA@@YAAAVICoreAllocator@Allocator@2@XZ).
    Allocator& GetAllocator();

    // @ 0x82BCC6E8 -- atomically store uValue into *puLocation. On X360 this masks
    // interrupts (mfmsr/mtmsree) around a lwarx/stwcx. reservation pair, retrying
    // until the store-conditional succeeds. Returns puLocation (the X360 leaves the
    // target address in r3). The portable reconstruction expresses the same atomic
    // overwrite.
    u32* AtomicStore(u32* puLocation, u32 uValue);

    // @ 0x82BCC6C0 -- atomically increment *puLocation and return the NEW value (the X360 masks interrupts around an lwarx / stwcx.
    // pair, the same sequence as AtomicStore). Named by the PS3 export: its thunk (0x82253C) is EA::Jobs::AtomicIncrement and
    // DispatchBin::HandleMemoryOverflow's body (0xAD1684) claims the shared bin block through it, as ARTIST 0x827F7438 calls 0x82BCC6C0.
    u32 AtomicIncrement(u32* puLocation);

    // DecFIGS 0xF7AE04 / 0xF7AE80: store uValue when *puLocation still holds uCompare; true on success.
    // Every ARTIST use is inlined (0x82BCA528, 0x82BCC0E4).
    inline bool AtomicCompareAndSwap(u32* puLocation, u32 uCompare, u32 uValue)
    {
        return static_cast<u32>(_InterlockedCompareExchange(reinterpret_cast<volatile long*>(puLocation),
            static_cast<long>(uValue), static_cast<long>(uCompare))) == uCompare;
    }
    inline bool AtomicCompareAndSwap(u64* puLocation, u64 uCompare, u64 uValue)
    {
        return static_cast<u64>(_InterlockedCompareExchange64(reinterpret_cast<volatile __int64*>(puLocation),
            static_cast<__int64>(uValue), static_cast<__int64>(uCompare))) == uCompare;
    }

    // @ 0x82BC9830 -- install the process-wide Jobs allocator (stored in the
    // off_8327F280 file static read by the rest of the job_manager SDK).
    void SetAllocator(Allocator& allocator);

    // DecFIGS 0xDA26EC. The predicate at 0x8327F284 (the word after the allocator) decides whether an
    // overdue wait goes on; WaitOnYieldHelper and LocalBackend::AddNotReady consult it.
    typedef bool TimeOutCallback();
    TimeOutCallback* GetTimeOutCallback();

    // @ 0x82BC9988 -- convert a hardware tick count to seconds. The first call
    // lazily computes and caches the per-tick second value (1.0 / 49875000.0, the
    // X360 timebase frequency) in dbl_8327F288; subsequent calls reuse it. Returns a
    // single-precision-rounded result (the X360 frsp's f1 before returning).
    f32 TicksToSeconds(u64 uTicks);
}
}

#endif // EA_JOBS_JOBS_H
