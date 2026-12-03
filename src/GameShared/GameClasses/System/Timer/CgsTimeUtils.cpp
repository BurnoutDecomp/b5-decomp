#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"

#include <xtl.h>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsSystem::GetSystemTimeMS         @ 0x828D75F0
//   CgsSystem::GetSystemTimerBaseTime  @ 0x828D75A0
//   CgsSystem::GetSystemTimerFrequency @ 0x828D75C8
//
// GetSystemTimerBaseTime / GetSystemTimerFrequency return the complete high-resolution
// counter and frequency, matching the eight-byte loads at the console entry points.
// GetSystemTimeMS lazily latches the base counter and frequency on first use (guarded
// by the two bits of a shared flags word) and returns elapsed milliseconds since that
// base. The X360 export rendered the final scale as a 128-bit divide; reconstructed as
// the standard (delta * 1000) / frequency.

namespace CgsSystem
{
    // ARTIST 0x828D75A0 calls QueryPerformanceCounter then loads its complete qword with
    // `ld r3, var_10(r1)`. The return type is therefore u64 despite IDA's DWORD prototype.
    u64 GetSystemTimerBaseTime()
    {
        LARGE_INTEGER liCounter;
        QueryPerformanceCounter(&liCounter);
        return static_cast<u64>(liCounter.QuadPart);
    }

    // ARTIST 0x828D75C8 has the same qword return shape for QueryPerformanceFrequency.
    u64 GetSystemTimerFrequency()
    {
        LARGE_INTEGER liFreq;
        QueryPerformanceFrequency(&liFreq);
        return static_cast<u64>(liFreq.QuadPart);
    }

    // ARTIST 0x828D75F0: two function-local statics latched on the first call (the two bits of one
    // guard word at 0x830EA8B0, bit 1 = base counter, bit 2 = frequency; the values at 0x830EA8A8 /
    // 0x830EA8A0), each initialised by the helper above inlined; then elapsed milliseconds as an
    // unsigned 64-bit multiply and divide (`mulli 1000 ; tdi ; divdu`).
    u32 GetSystemTimeMS()
    {
        static u64 lu64BaseTime = GetSystemTimerBaseTime();
        static u64 lu64Frequency = GetSystemTimerFrequency();

        const u64 lu64Now = GetSystemTimerBaseTime();
        return static_cast<u32>((lu64Now - lu64BaseTime) * 1000 / lu64Frequency);
    }

    // Available physical memory in bytes - the debug RenderMemory readout. The X360 RenderMemory calls
    // GlobalMemoryStatus and formats dwAvailPhys as MB/KB/B; mirrored here (GlobalMemoryStatus saturates
    // near 4GB on large systems, which the MB/KB/B split tolerates - it is a debug number).
    u32 GetAvailablePhysicalMemoryBytes()
    {
        MEMORYSTATUS lStatus;
        lStatus.dwLength = sizeof(lStatus);
        GlobalMemoryStatus(&lStatus);
        return static_cast<u32>(lStatus.dwAvailPhys);
    }
}
