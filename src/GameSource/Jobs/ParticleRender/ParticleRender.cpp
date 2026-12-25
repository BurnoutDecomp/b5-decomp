#include "GameSource/Jobs/ParticleRender/ParticleRender.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C71B28 (slot 0x82CD3B70)
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

namespace
{
    ParticleRenderJob gaParticleRenderJobs[6];
    const u32 kPreLionTypes[10] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    const u32 kPostLionTypes[2] = { 1, 2 };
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
        const u64 reported = static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId()));
        message << "SPU Id out of range: " << reported << "\n";
        const char* const file = "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\ParticleRender\\ParticleRender.cpp";
        CgsDev::Assert::PrintStringed(file, 0, 54, message.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CgsDev::Assert::PrintStringed(file, 0, 54, message.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    gaParticleRenderJobs[static_cast<u32>(index)].Execute(static_cast<ParticleRenderJobData*>(param.mpValue));
}

// ARTIST 8291DE88: split the simple batches around the Lion draw.
void ParticleRenderJob::RenderSimpleParticles(ParticleRenderJobData* lpData)
{
    // ARTIST reads the crash flag, the particle arrays, the time and the white level once, before the first build
    // (0x8291DEB0..0x8291DEC0), and keeps them for both.
    const bool lbIsCrash = lpData->mbIsCrash;
    BrnParticle::Native::BrnSimpleParticleArray* const lpaSimpleParticleArrays =
        const_cast<BrnParticle::Native::BrnSimpleParticleArray*>(lpData->mpaSimpleParticleArrays);
    const f32 lfCurrentTime = lpData->mfCurrentTime;
    const f32 lfWhiteLevel  = lpData->mfWhiteLevel;

    lpData->mSimpleParticleBatchArray.Clear();
    BrnParticle::Native::SimpleParticleVertexBufferBuilder::BuildDispatchData(
        &lpData->mDestinationVertexBuffer, lpData->mSimpleParticleBatchArray, lpaSimpleParticleArrays, kPreLionTypes, 10,
        lfCurrentTime, lpData->mCamera, lfWhiteLevel, lbIsCrash);
    lpData->mSimpleParticleBatchArray.SetPreLionCount();
    BrnParticle::Native::SimpleParticleVertexBufferBuilder::BuildDispatchData(
        &lpData->mDestinationVertexBuffer, lpData->mSimpleParticleBatchArray, lpaSimpleParticleArrays, kPostLionTypes, 2,
        lfCurrentTime, lpData->mCamera, lfWhiteLevel, lbIsCrash);
}

// ARTIST 8291DF38: the two flags independently select the worker arms.
void ParticleRenderJob::Execute(ParticleRenderJobData* data)
{
    if (data->mbRenderParticles)
        RenderSimpleParticles(data);
    if (data->mbRenderSparks)
    {
        // As above, ARTIST reads the arguments before it clears the batches (0x8291DF6C..0x8291DF8C).
        BrnParticle::Native::SparkBatchArray& lrSparkBatchArray = data->mSparkBatchArray;
        BrnParticle::Native::SparkArray* const lpaSparkArrays =
            const_cast<BrnParticle::Native::SparkArray*>(data->mpaSparkArrays);
        const bool lbIsCrash        = data->mbIsCrash;
        const f32  lfTimeMultiplier = data->mfTimeMultiplier;
        const f32  lfWhiteLevel     = data->mfWhiteLevel;
        lrSparkBatchArray.Clear();
        BrnParticle::Native::SparkVertexBufferBuilder::BuildDispatchData(
            &data->mDestinationVertexBuffer, lrSparkBatchArray, lpaSparkArrays, 4,
            lfTimeMultiplier, data->mSparkFrameDataSet, lfWhiteLevel, lbIsCrash);
    }
}
