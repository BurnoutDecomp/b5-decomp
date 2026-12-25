// The DXT decode job's entry point.

#include "GameShared/Jobs/DXTDecode/DXTDecode.h"
#include "GameShared/Jobs/DXTDecode/DXTDecodeJob.h"   // DXTDecodeJob, gaDXTDecodeJobs

#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

// ARTIST 0x82C07460: the native thread id picks one of the six contexts; the job data is the second param.
void DXTDecodeEntry(EA::Jobs::Param, EA::Jobs::Param lParam1, EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 luJobThreadIndex =
        (static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId())) - 0xF8000088ull) >> 2;
    if (luJobThreadIndex >= KI_NUM_DXT_DECODE_JOBS)
    {
        CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        lMessage << "SPU Id out of range: "
                 << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\DXTDecode\\DXTDecode.cpp", 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\DXTDecode\\DXTDecode.cpp", 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    gaDXTDecodeJobs[luJobThreadIndex].Execute(static_cast<DXTDecodeData*>(lParam1.mpValue));
}
