// ParticleRenderJob.cpp: the worker's own unit. ARTIST's entry 0x8291DD58 calls Execute 0x8291DF38 out of line (0x8291DE7C).
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "GameSource/Jobs/ParticleRender/ParticleRender.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON: ARTIST runs it first (CRT slot 0x82CD3B74)
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

namespace
{
    const u32 kPreLionTypes[10] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    const u32 kPostLionTypes[2] = { 1, 2 };
}

// ARTIST 8291DE88: split the simple batches around the Lion draw.
void ParticleRenderJob::RenderSimpleParticles(ParticleRenderJobData* lpData)
{
    // ARTIST reads the crash flag, the particle arrays, the time and the white level once, before the first build
    // (0x8291DEB0..0x8291DEC0), and keeps them for both.
    BrnParticle::Native::SimpleParticleBatchArray& lrSimpleParticleBatchArray = lpData->mSimpleParticleBatchArray;
    const bool lbIsCrash = lpData->mbIsCrash;
    BrnParticle::Native::BrnSimpleParticleArray* const lpaSimpleParticleArrays =
        const_cast<BrnParticle::Native::BrnSimpleParticleArray*>(lpData->mpaSimpleParticleArrays);
    const f32 lfCurrentTime = lpData->mfCurrentTime;
    const f32 lfWhiteLevel  = lpData->mfWhiteLevel;

    lrSimpleParticleBatchArray.Clear();
    BrnParticle::Native::SimpleParticleVertexBufferBuilder::BuildDispatchData(
        &lpData->mDestinationVertexBuffer, lrSimpleParticleBatchArray, lpaSimpleParticleArrays, kPreLionTypes, 10,
        lfCurrentTime, lpData->mCamera, lfWhiteLevel, lbIsCrash);
    lrSimpleParticleBatchArray.SetPreLionCount();
    BrnParticle::Native::SimpleParticleVertexBufferBuilder::BuildDispatchData(
        &lpData->mDestinationVertexBuffer, lrSimpleParticleBatchArray, lpaSimpleParticleArrays, kPostLionTypes, 2,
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
