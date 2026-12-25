#pragma once

#include <ppcintrinsics.h>   // __emit (CGS_JOB_ASSERT_BREAK)

// The job assertion formatting buffer: CgsCore::gacDebugPrintStringBuffer, DWARF
// GameShared/GameClasses/Core/CgsCore.cpp:57 `char gacDebugPrintStringBuffer[8192]`
// (8192 == CgsCore::KI_DEBUGMAXVARGSSTRINGLENGTH, CgsCore.h:105). ARTIST 0x83015F20 (IDA
// byte_83015F20). The job code keeps the older assert expansion LegacySrc shows in full
// (e.g. CgsArray.h:211): `CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer,
// CgsCore::KI_DEBUGMAXVARGSSTRINGLENGTH)`, then PrintStringed. ARTIST's job-TU
// CgsArray<PhysicalRequestInfo,25>::Append 0x82918B98 streams "Array container out of
// space" into 0x83015F20 with size 0x2000, the same CgsArray.h assert.
namespace CgsCore
{
    extern char gacDebugPrintStringBuffer[8192];
}

// Worker assertions use the PrintStringed argument order and omit the function name.
#if defined(CGS_MATCH_ASSERT_LOCATIONS) && CGS_MATCH_ASSERT_LOCATIONS
#define CGS_JOB_ASSERT_LOG(artistFile, artistLine, message) CgsDev::Assert::PrintStringed(artistFile, 0, artistLine, message)
#else
#define CGS_JOB_ASSERT_LOG(artistFile, artistLine, message) CgsDev::Assert::PrintStringed(__FILE__, 0, __LINE__, message)
#endif

// The job-side assertion break: set MSR[SE] (0x400, single-step) so the debugger stops right
// after PrintStringed, saving r12 below the stack pointer by hand around it. Every job-side
// assertion in ARTIST ends this way, in optimised and /Od TUs alike: RadixSortEntry
// 0x82AD20F4 / 0x82AD211C, PolygonSoupTesterEntry 0x82915868, PolygonSoupTesterJob::AllocateMemory
// 0x82916C2C / 0x82916C5C (439 sites in the image, all inline, every one with the r12 save).
// mfmsr/mtmsr have no XDK intrinsic and no XDK or EA SDK library holds the sequence, and the XDK
// compiler never adds the std/ld r12 pair by itself, so the five instructions are written here.
// They are words for __emit (ppcintrinsics.h, the XDK's own way for an instruction without an
// intrinsic: __sync, YieldProcessor) and not __asm blocks: the XDK compiles every function that
// holds an __asm block without optimisation, and ARTIST's job entry points are optimised.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found for this macro; ARTIST 0x82AD20F4.
#define CGS_JOB_ASSERT_BREAK()                                                                  \
    __emit(0xF981FFF8);   /* std   r12, -8(r1) */                                               \
    __emit(0x7D8000A6);   /* mfmsr r12 */                                                       \
    __emit(0x618C0400);   /* ori   r12, r12, 0x400 */                                           \
    __emit(0x7D800124);   /* mtmsr r12 */                                                       \
    __emit(0xE981FFF8);   /* ld    r12, -8(r1) */
