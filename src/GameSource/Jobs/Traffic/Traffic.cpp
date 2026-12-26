// GameSource/Jobs/Traffic/Traffic.cpp -- the worker's entry point. Its assert names this file (0x829173A4), and ARTIST runs six
// header constants for it (CRT slots 0x82CD3A98..0x82CD3AAC) before the six of TrafficJob.cpp.
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "GameSource/Jobs/Traffic/TrafficJob.h"
#include "GameSource/Jobs/Traffic/Traffic.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

namespace BrnTraffic
{

// The entry point asserts the worker id is < 6 ("SPU Id out of range: ", line 57) and indexes a table of that many TrafficJobs.
static const u32 KU_MAX_TRAFFIC_JOB_WORKERS = 6;

// X360 unk_831B9C80 -- the worker-indexed TrafficJob table.
TrafficJob gaTrafficJobs[KU_MAX_TRAFFIC_JOB_WORKERS];

} // namespace BrnTraffic

// ARTIST 0x829172E0. Global scope: the export name carries no namespace (see Traffic.h).
void TrafficJobEntry(EA::Jobs::Param, EA::Jobs::Param lJobData,
                     EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 luThreadId = static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId()));
    const u64 luWorkerIndex = (luThreadId - 0xF8000088ull) >> 2;
    if (luWorkerIndex >= BrnTraffic::KU_MAX_TRAFFIC_JOB_WORKERS)
    {
        CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        lMessage << "SPU Id out of range: " << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        const char* lpcSource =
            "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\Traffic\\Traffic.cpp";
        CgsDev::Assert::PrintStringed(lpcSource, 0, 57, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CgsDev::Assert::PrintStringed(lpcSource, 0, 57, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    BrnTraffic::gaTrafficJobs[static_cast<u32>(luWorkerIndex)].Execute(
        static_cast<BrnTraffic::JobParams*>(lJobData.mpValue));
}
