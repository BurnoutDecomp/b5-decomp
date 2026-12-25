#pragma once

// The assertion macros of a job-side unit. ARTIST compiles the shared headers' inline functions a second time for the
// job code, and there every assertion is the job form instead of FireAssert: PrintStringed(file, 0, line, message) and the
// MSR[SE] break, twice. BrnTraffic::Vehicle::GetSwerveTime has both copies: 0x829193F8 (this form, BrnTrafficVehicle.h:803)
// beside the module's own. A job unit includes this file first, ahead of every header whose inline functions it uses.
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/Jobs/CgsJobAssertBuffer.h"

#undef CGS_ASSERT_AT
#define CGS_ASSERT_AT(condition, msg, artistFile, artistLine)       \
    if (!(condition))                                              \
    {                                                              \
        CGS_JOB_ASSERT_LOG(artistFile, artistLine, msg);           \
        CGS_JOB_ASSERT_BREAK();                                    \
        CGS_JOB_ASSERT_LOG(artistFile, artistLine, msg);           \
        CGS_JOB_ASSERT_BREAK();                                    \
    }

// The streamed form: Array<PhysicalRequestInfo,25>::Append 0x82918B98 builds the message in gacDebugPrintStringBuffer.
#undef CGS_ASSERT_STREAM_AT
#define CGS_ASSERT_STREAM_AT(condition, stream, artistFile, artistLine)                                              \
    if (!(condition))                                                                                               \
    {                                                                                                               \
        CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer)); \
        lStrStream << stream;                                                                                       \
        CGS_JOB_ASSERT_LOG(artistFile, artistLine, lStrStream.GetBuffer());                                         \
        CGS_JOB_ASSERT_BREAK();                                                                                     \
        CGS_JOB_ASSERT_LOG(artistFile, artistLine, lStrStream.GetBuffer());                                         \
        CGS_JOB_ASSERT_BREAK();                                                                                     \
    }
