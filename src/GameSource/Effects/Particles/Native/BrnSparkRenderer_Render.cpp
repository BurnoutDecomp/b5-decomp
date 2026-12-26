// BrnSparkRenderer_Render.cpp: the job half of BrnSparkRenderer.cpp, which ARTIST compiles a second time for the particle
// job (the uppercase path 0x82101508 in its assertions): SparkArray::CalculateSparkPosition 0x8291FC78, RenderBank
// 0x8291FD50 and SparkVertexBufferBuilder::BuildDispatchData 0x82920D78. The PS3 build renders the sparks on the SPU and
// its DWARF has none of the three, so their parameter and local names are ours.
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "GameSource/Effects/Particles/Native/BrnSparkRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h"
#include "GameSource/Effects/Particles/EffectsVertexBuffer.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/fpu/scalar_operation.h"
#include "rw/core/base/detail/hosttype.h"   // rw::RGBA

// ARTIST 0x82101508.
#define CGS_ARTIST_BRNSPARKRENDERER_CPP_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Effects\\Particles\\Native\\BrnSparkRenderer.cpp"

namespace BrnParticle
{
namespace Native
{

namespace
{
    // "luNumSparksToRender < KU_SPARK_BUCKET_SIZE" (0x82101564), compared with 156 at 0x82920680.
    const u32 KU_SPARK_BUCKET_SIZE = SparkBucket::KuMaxNumParticles;

    // RenderBank's samples of one spark (0x190(r1)): the count, then 0x30 bytes a sample.
    struct SparkSample
    {
        rw::math::vpu::Vector4 mPosition;   // +0x00, in the view space of the sample's frame
        rw::math::vpu::Vector4 mNormal;     // +0x10, the direction of travel, then across it
        f32                    mfAge;       // +0x20
    };

    struct SparkSamples
    {
        u32         muNumSamples;                    // +0x00
        SparkSample maSamples[knSparksMaxBlurFrames];   // +0x10
    };
}

// ARTIST 0x8291FC78. The velocity's scale runs from the initial to the terminal value over the drag duration and then
// holds; lDragParams is (initial, terminal, (terminal - initial) / (2 * duration), duration * terminal). The w lane
// carries the track after the bounce SpawnSpark solved, and the higher of the two is the spark's height.
rw::math::vpu::Vector4 SparkArray::CalculateSparkPosition(
    rw::math::vpu::Vector4::InParam  lPosition,
    rw::math::vpu::Vector4::InParam  lVelocity,
    rw::math::vpu::VecFloat::InParam lAge,
    rw::math::vpu::Vector4::InParam  lHalfGravity,
    rw::math::vpu::VecFloat::InParam lDragDuration,
    rw::math::vpu::Vector4::InParam  lDragParams)
{
    const rw::math::vpu::VecFloat lDragTime  = rw::math::vpu::Min(lAge, lDragDuration);
    const rw::math::vpu::VecFloat lFinalTime = rw::math::vpu::Max(lAge, lDragDuration);

    const rw::math::vpu::VecFloat lDistance = lDragTime * lDragParams.GetX() + lFinalTime * lDragParams.GetY()
                                            + lDragTime * lDragTime * lDragParams.GetZ() - lDragParams.GetW();

    rw::math::vpu::Vector4 lResult = lPosition + lVelocity * lDistance + lHalfGravity * (lAge * lAge);
    lResult.SetY(rw::math::vpu::Max(lResult.GetComponent(1), lResult.GetComponent(3)));
    return lResult;
}

// ARTIST 0x8291FD50. Every live spark is sampled at the times of the last camera frames, each sample in that frame's
// view space, and the samples are joined into one triangle strip.
void SparkArray::RenderBank(NativeParticleVertex::VertexIterator& lrIterator,
                            EffectsVertexBufferLocked*            lpLockedBuffer,
                            SparkBatch*                           lpBatch,
                            const SparkBank&                      lrBank,
                            f32                                   lfSparkRadius,
                            const SparkFrameDataSet&              lrFrameData,
                            f32                                   lfMotionBlurWindow,
                            f32                                   lfWhiteLevel) const
{
    (void)lpLockedBuffer;   // r5 and r6 are never read
    (void)lpBatch;

    if (lrBank.mpBuckets == 0)
        return;

    const f32 lfHalfGravity = mfGravityStrength * 0.5f;
    const rw::math::vpu::Vector4 lHalfGravity(0.0f, lfHalfGravity, 0.0f, lfHalfGravity);

    // The frames inside the blur window; two equal times end the ring (0x8291FDCC..0x8291FE20).
    const f32 lfNewestTime = lrFrameData.GetFrame(0).mfTimeStamp;
    u32 luNumFrames;
    for (luNumFrames = 0; luNumFrames < knSparksMaxBlurFrames - 1; ++luNumFrames)
    {
        if (lfNewestTime - lrFrameData.GetFrame(luNumFrames).mfTimeStamp >= lfMotionBlurWindow || lrFrameData.GetFrame(luNumFrames).mfTimeStamp == lrFrameData.GetFrame(luNumFrames + 1).mfTimeStamp)
            break;
    }
    if (luNumFrames == 0)
        return;

    const f32 lfCurrentTime = lrFrameData.GetFrame(0).mfTimeStamp;


    f32 lafSampleU[knSparksMaxBlurFrames];
    const f32 lfOneOverWindow = 1.0f / lfMotionBlurWindow;
    for (u32 luFrame = 0; luFrame < luNumFrames + 1; ++luFrame)
        lafSampleU[luFrame] = (lfNewestTime - lrFrameData.GetFrame(luFrame).mfTimeStamp) * lfOneOverWindow;

    // 255.9 (0x82101590) scales a channel to a byte; the white level leaves alpha alone.
    f32 lafLifetimes[4];
    for (u32 luType = 0; luType < 4; ++luType)
        lafLifetimes[luType] = mafLifetimes[luType];
    rw::RGBA laColours[4];
    const f32 lfColourScale = lfWhiteLevel * 255.9f;   // 0x82101590
    const rw::math::vpu::Vector4 lColourScale(lfColourScale, lfColourScale, lfColourScale, 255.9f);
    const rw::math::vpu::Vector4 lMaxColour(255.9f, 255.9f, 255.9f, 255.9f);
    for (u32 luColour = 0; luColour < 4; ++luColour)
    {
        const rw::math::vpu::Vector4 lColour = rw::math::vpu::Min(maColours[luColour] * lColourScale, lMaxColour);
        laColours[luColour] = rw::RGBA(static_cast<u8>(lColour.GetX().GetFloat()), static_cast<u8>(lColour.GetY().GetFloat()),
                                       static_cast<u8>(lColour.GetZ().GetFloat()), static_cast<u8>(lColour.GetW().GetFloat()));
    }

    const rw::math::vpu::Vector4 lDragParams(mfDragInitialVelocityScale, mfDragTerminalVelocityScale,
                                             (mfDragTerminalVelocityScale - mfDragInitialVelocityScale) / (mfDragDuration * 2.0f),
                                             mfDragDuration * mfDragTerminalVelocityScale);
    const rw::math::vpu::VecFloat lDragDuration(mfDragDuration);
    const rw::math::vpu::VecFloat lNewestTime(lrFrameData.GetFrame(0).mfTimeStamp);
    const rw::math::vpu::VecFloat lOldestTime(lrFrameData.GetFrame(luNumFrames - 1).mfTimeStamp);

    const rw::math::vpu::VecFloat lZero = rw::math::vpu::GetVecFloat_Zero();   // 0x82920088, before the second GetFrame
    const rw::math::vpu::Matrix44Affine lA = lrFrameData.GetFrame(0).mViewMatrix;
    const rw::math::vpu::Matrix44Affine lB = lrFrameData.GetFrame(luNumFrames - 1).mViewMatrix;
    const rw::math::vpu::Matrix44 lA44(lA);
    const rw::math::vpu::Matrix44 lB44(lB);
    const rw::math::vpu::Matrix44 lP = lrFrameData.GetFrame(0).mProjectionMatrix;
    const rw::math::vpu::Matrix44 lNewestViewProjection = lA44 * lP;
    const rw::math::vpu::Matrix44 lOldestViewProjection = lB44 * lP;

    for (const SparkBucket* lpBucket = lrBank.mpBuckets; lpBucket != 0; lpBucket = lpBucket->GetNextBucket())
    {
        u32 lauSparksToRender[KU_SPARK_BUCKET_SIZE];
        u32 luNumSparksToRender = 0;

        for (u32 luSpark = 0; luSpark < lpBucket->NumParticlesInBucket(); ++luSpark)
        {
            const u32 luParticle  = static_cast<u8>(luSpark);
            const f32 lfBirthTime = lpBucket->GetParticleBirthTime(luParticle);
            if (lfBirthTime <= lfCurrentTime && lafLifetimes[luSpark & 3] + lfBirthTime + lfMotionBlurWindow > lfCurrentTime)
            {
                const rw::math::vpu::VecFloat lBirthTime(lfBirthTime);
                const BrnSpark& lrSpark = lpBucket->GetParticleData(luParticle);
                const rw::math::vpu::Vector4 lSparkPosition = lrSpark.mPosition;
                const rw::math::vpu::Vector4 lSparkVelocity = lrSpark.mVelocity;

                const rw::math::vpu::Vector4 lNewestPosition = CalculateSparkPosition(
                    lSparkPosition, lSparkVelocity, lNewestTime - lBirthTime, lHalfGravity, lDragDuration, lDragParams);
                const rw::math::vpu::Vector4 lOldestPosition = CalculateSparkPosition(
                    lSparkPosition, lSparkVelocity, lOldestTime - lBirthTime, lHalfGravity, lDragDuration, lDragParams);

                const rw::math::vpu::Vector4 lNewest = lNewestViewProjection.wAxis + lNewestViewProjection.xAxis * lNewestPosition.GetX()
                    + lNewestViewProjection.yAxis * lNewestPosition.GetY() + lNewestViewProjection.zAxis * lNewestPosition.GetZ();
                const rw::math::vpu::Vector4 lOldest = lOldestViewProjection.wAxis + lOldestViewProjection.xAxis * lOldestPosition.GetX()
                    + lOldestViewProjection.yAxis * lOldestPosition.GetY() + lOldestViewProjection.zAxis * lOldestPosition.GetZ();

                // A spark is dropped when both its ends are outside the same side of the view.
                if ((lNewest.GetW() > lZero || lOldest.GetW() > lZero)
                    && (lNewest.GetX() >= -lNewest.GetW() || lOldest.GetX() >= -lOldest.GetW())
                    && (lNewest.GetW() >= lNewest.GetX() || lOldest.GetW() >= lOldest.GetX())
                    && (lNewest.GetY() >= -lNewest.GetW() || lOldest.GetY() >= -lOldest.GetW())
                    && (lNewest.GetW() >= lNewest.GetY() || lOldest.GetW() >= lOldest.GetY()))
                {
                    CGS_ASSERT_AT(luNumSparksToRender < KU_SPARK_BUCKET_SIZE, "luNumSparksToRender < KU_SPARK_BUCKET_SIZE",
                                  CGS_ARTIST_BRNSPARKRENDERER_CPP_FILE, 745);
                    lauSparksToRender[luNumSparksToRender++] = luSpark;
                }
            }
        }

        if (lrIterator.GetVerticesFree() < (luNumFrames + 2) * luNumSparksToRender * 2)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "Sparks: Particle vertex buffer full.";
            return;
        }

        for (u32 luCount = 0; luCount < luNumSparksToRender; ++luCount)
        {
            const u32 luSpark     = lauSparksToRender[luCount];
            const u32 luParticle  = static_cast<u8>(luSpark);
            const f32 lfBirthTime = lpBucket->GetParticleBirthTime(luParticle);
            const f32 lfLifetime  = lafLifetimes[luSpark & 3];
            const BrnSpark& lrSpark = lpBucket->GetParticleData(luParticle);

            SparkSamples lSamples;
            lSamples.muNumSamples = luNumFrames + 1;
            const rw::math::vpu::Vector4 lSparkPosition = lrSpark.mPosition;
            const rw::math::vpu::Vector4 lSparkVelocity = lrSpark.mVelocity;
            for (u32 luFrame = 0; luFrame < lSamples.muNumSamples; ++luFrame)
            {
                const f32 lfAge = lrFrameData.GetFrame(luFrame).mfTimeStamp - lfBirthTime;
                lSamples.maSamples[luFrame].mfAge = lfAge;
                const rw::math::vpu::Vector4 lPosition = CalculateSparkPosition(
                    lSparkPosition, lSparkVelocity, rw::math::vpu::VecFloat(lfAge), lHalfGravity, lDragDuration, lDragParams);
                lSamples.maSamples[luFrame].mPosition.mV =
                    rw::math::vpu::TransformPoint(rw::math::vpu::GetXYZ(lPosition), lrFrameData.GetFrame(luFrame).mViewMatrix).mV;
            }

            lSamples.maSamples[0].mNormal = lSamples.maSamples[1].mPosition - lSamples.maSamples[0].mPosition;
            for (u32 luFrame = 1; luFrame < lSamples.muNumSamples - 1; ++luFrame)
                lSamples.maSamples[luFrame].mNormal = lSamples.maSamples[luFrame + 1].mPosition - lSamples.maSamples[luFrame - 1].mPosition;
            lSamples.maSamples[lSamples.muNumSamples - 1].mNormal = lSamples.maSamples[lSamples.muNumSamples - 1].mPosition
                                                                  - lSamples.maSamples[lSamples.muNumSamples - 2].mPosition;

            for (u32 luFrame = 0; luFrame < lSamples.muNumSamples; ++luFrame)
            {
                const rw::math::vpu::Vector3 lNormal = rw::math::vpu::Cross(rw::math::vpu::GetXYZ(lSamples.maSamples[luFrame].mPosition),
                                                                            rw::math::vpu::GetXYZ(lSamples.maSamples[luFrame].mNormal));
                if (!rw::math::vpu::IsZero(lNormal))
                    lSamples.maSamples[luFrame].mNormal.mV = rw::math::vpu::Normalize(lNormal).mV;
            }

            // The two edges of the strip, for the samples of the spark's lifetime.
            rw::math::vpu::Vector4 laLeft[knSparksMaxBlurFrames + 1];
            rw::math::vpu::Vector4 laRight[knSparksMaxBlurFrames + 1];
            f32 lafU[knSparksMaxBlurFrames + 1];
            u32 luNumEdges = 0;
            for (u32 luFrame = 0; luFrame < lSamples.muNumSamples; ++luFrame)
            {
                const f32 lfAge = lSamples.maSamples[luFrame].mfAge;
                if (lfAge < lfLifetime && lfAge > 0.0f)
                {
                    const rw::math::vpu::Vector4 lOffset = lSamples.maSamples[luFrame].mNormal * (lrSpark.mfSize * lfSparkRadius);
                    laLeft[luNumEdges]  = lSamples.maSamples[luFrame].mPosition + lOffset;
                    laRight[luNumEdges] = lSamples.maSamples[luFrame].mPosition - lOffset;
                    lafU[luNumEdges] = lafSampleU[luFrame];
                    ++luNumEdges;
                }
            }

            if (luNumEdges >= 2)
            {
                // The last edge is pulled back to the end of the blur window.
                const f32 lfLastU     = lafU[luNumEdges - 1];
                const f32 lfPreviousU = lafU[luNumEdges - 2];
                lafU[luNumEdges - 1] = rw::math::fpu::Min(lfLastU, 1.0f);
                const f32 lfT = rw::math::fpu::Min((1.0f - lfPreviousU) / (lfLastU - lfPreviousU), 1.0f);
                laLeft[luNumEdges - 1]  = rw::math::vpu::Lerp(laLeft[luNumEdges - 2], laLeft[luNumEdges - 1], lfT);
                laRight[luNumEdges - 1] = rw::math::vpu::Lerp(laRight[luNumEdges - 2], laRight[luNumEdges - 1], lfT);

                const rw::RGBA lColour = laColours[luSpark & 3];
                rw::math::fpu::Vector2Template<f32> lLeftUv(lafU[0], 0.0f);
                rw::math::fpu::Vector2Template<f32> lRightUv(1.0f, 1.0f);

                // The first and last vertices are doubled, which joins the strips of a batch.
                lrIterator.Write(laLeft[0], lColour, lLeftUv);
                for (u32 luEdge = 0; luEdge < luNumEdges; ++luEdge)
                {
                    lLeftUv.x  = lafU[luEdge];
                    lRightUv.x = lafU[luEdge];
                    lrIterator.Write(laLeft[luEdge], lColour, lLeftUv);
                    lrIterator.Write(laRight[luEdge], lColour, lRightUv);
                }
                lrIterator.Write(laRight[luNumEdges - 1], lColour, lRightUv);
            }
        }
    }
}

// ARTIST 0x82920D78. One batch per array: the crash bank goes into the batch of the regular one. The blur window is
// between an eighth and the whole of the array's motion blur time (0.875 at 0x8200D534, 0.125 at 0x82101594).
void SparkVertexBufferBuilder::BuildDispatchData(EffectsVertexBufferLocked* lpLockedBuffer,
                                                 SparkBatchArray&           lrBatches,
                                                 SparkArray*                lpSparkArrays,
                                                 u32                        luNumSparkArrays,
                                                 f32                        lfMotionBlurScale,
                                                 const SparkFrameDataSet&   lrFrameData,
                                                 f32                        lfWhiteLevel,
                                                 bool                       lbRenderCrashBanks)
{
    CGS_ASSERT_AT(luNumSparkArrays == eSparkArray_Max, "luNumSparkArrays == eSparkArray_Max",
                  CGS_ARTIST_BRNSPARKRENDERER_CPP_FILE, 1236);

    for (u32 luArray = 0; luArray < luNumSparkArrays; ++luArray)
    {
        SparkArray& lrArray = lpSparkArrays[luArray];

        NativeParticleVertex::VertexIterator lIterator;
        SparkBatch                           lBatch;
        lpLockedBuffer->BeginBatch(lIterator, lBatch, NativeParticleVertex::GetStride());

        const f32 lfMotionBlurWindow = lrArray.mfMotionBlurTime * (lfMotionBlurScale * 0.875f + 0.125f);   // 0x8200D534, 0x82101594
        lrArray.RenderBank(lIterator, lpLockedBuffer, &lBatch, lrArray.mRegularBank, lrArray.mfSparkRadius, lrFrameData,
                           lfMotionBlurWindow, lfWhiteLevel);
        if (lbRenderCrashBanks)
        {
            lrArray.RenderBank(lIterator, lpLockedBuffer, &lBatch, lrArray.mCrashBank, lrArray.mfSparkRadius, lrFrameData,
                               lfMotionBlurWindow, lfWhiteLevel);
        }

        lpLockedBuffer->EndBatch(lIterator, lBatch, NativeParticleVertex::GetStride());

        if (lBatch.muVertexCount != 0)
        {
            lBatch.meArrayId = static_cast<ESparkArrayID>(luArray);
            lrBatches.Append(lBatch);
        }
    }
}

} // namespace Native
} // namespace BrnParticle
