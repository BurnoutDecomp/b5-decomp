#include "GameShared/Jobs/ContactGenerator/ContactGeneratorJob.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"             // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C71B88 (slot 0x82CD3B7C)
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // CgsGeometric::K_TRIANGLE_NORMAL_TOLERANCE, filled by 0x82C71BA8 (slot 0x82CD3B80)
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eajobs/job_types.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"


CGS_STATIC_ASSERT(sizeof(ContactGeneratorJob) == 0x10300, "ARTIST worker array stride");

// ARTIST 82920F10: native worker handle selects one of six contexts.
void ContactGeneratorEntry(EA::Jobs::Param, EA::Jobs::Param lParam1,
             EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 luThreadId = static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId()));
    const u64 luJobThreadIndex = (luThreadId - 0xF8000088ull) >> 2;
    if (luJobThreadIndex >= KI_NUM_CONTACT_GENERATOR_JOBS)
    {
        CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        lMessage << "SPU Id out of range: " << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        const char* lpcSource = "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\ContactGenerator\\ContactGenerator.cpp";
        CGS_JOB_ASSERT_LOG(lpcSource, 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(lpcSource, 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    gaContactGeneratorJobs[static_cast<u32>(luJobThreadIndex)].Execute(lParam1.mpValue);
}
