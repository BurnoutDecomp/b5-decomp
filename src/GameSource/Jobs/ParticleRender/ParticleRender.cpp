#include "GameSource/Jobs/ParticleRender/ParticleRender.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C71B28 (slot 0x82CD3B70)
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

namespace
{
    ParticleRenderJob gaParticleRenderJobs[6];
}
CGS_STATIC_ASSERT(sizeof(ParticleRenderJob) == 1, "ARTIST particle worker stride");

// ARTIST 8291DD58. The local job's second Param holds the submitted record.
void ParticleRenderEntry(EA::Jobs::Param, EA::Jobs::Param param, EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 id = static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId()));
    const u64 index = (id - 0xF8000088ull) >> 2;
    if (index >= 6)
    {
        CgsDev::StrStream message(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        message << "SPU Id out of range: " << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        const char* const file = "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\ParticleRender\\ParticleRender.cpp";
        CgsDev::Assert::PrintStringed(file, 0, 54, message.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CgsDev::Assert::PrintStringed(file, 0, 54, message.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    gaParticleRenderJobs[static_cast<u32>(index)].Execute(static_cast<ParticleRenderJobData*>(param.mpValue));
}
