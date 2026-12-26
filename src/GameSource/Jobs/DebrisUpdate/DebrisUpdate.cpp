#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON: ARTIST runs it first (CRT slot 0x82CD3D00)
#include "GameSource/SceneManagerConstants.h"                // CgsSceneManager::K_DEFAULT_PADDING (0x82CD3D04)
#include "GameSource/Effects/Particles/Native/BrnDebrisArrayLite.h"   // DebrisUpdateJob, DebrisUpdateJobData
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

// Home: the path DebrisUpdateEntry passes to PrintStringed (ARTIST 0x82188A30,
// "...\GameSource\Jobs\DebrisUpdate\DebrisUpdate.cpp").

namespace
{
    DebrisUpdateJob gaDebrisUpdateJobs[6];   // ARTIST 0x832BACE8, one byte for each hardware thread
}
CGS_STATIC_ASSERT(sizeof(DebrisUpdateJob) == 1, "ARTIST debris worker stride");

// ARTIST 0x82C08168. The local job's second Param holds the submitted record. The twin of ParticleRenderEntry 0x8291DD58.
void DebrisUpdateEntry(EA::Jobs::Param, EA::Jobs::Param param, EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 id = static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId()));
    const u64 index = (id - 0xF8000088ull) >> 2;
    if (index >= 6)
    {
        CgsDev::StrStream message(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        message << "SPU Id out of range: " << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        const char* const file = "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\DebrisUpdate\\DebrisUpdate.cpp";
        CgsDev::Assert::PrintStringed(file, 0, 54, message.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CgsDev::Assert::PrintStringed(file, 0, 54, message.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    gaDebrisUpdateJobs[static_cast<u32>(index)].Execute(static_cast<DebrisUpdateJobData*>(param.mpValue));
}
