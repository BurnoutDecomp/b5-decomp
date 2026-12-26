#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON: ARTIST runs it first (0x82CD3168)
#include "GameShared/Jobs/PolygonSoupTester/PolygonSoupTesterJob.h"
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eajobs/job_types.h"
#include "SDKs/EATech/eajobs/job_thread_id.h"


CGS_STATIC_ASSERT(sizeof(PolygonSoupTesterJob) == 0x19040, "ARTIST worker array stride");

// ARTIST 829157B8: native worker handle selects one of six contexts.
void PolygonSoupTesterEntry(EA::Jobs::Param, EA::Jobs::Param lParam1,
             EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 luJobThreadIndex = (EA::Jobs::GetJobThreadId() - 0xF8000088ull) / 4;
    if (luJobThreadIndex >= KI_NUM_POLYGON_SOUP_TESTER_JOBS)
    {
        CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        lMessage << "SPU Id out of range: " << EA::Jobs::GetJobThreadId() << "\n";
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\PolygonSoupTester\\PolygonSoupTester.cpp", 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\PolygonSoupTester\\PolygonSoupTester.cpp", 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    void* lpvJobData = lParam1.mpValue;
    gaPolygonSoupTesterJobs[luJobThreadIndex].Execute(lpvJobData);
}
