// ARTIST's particle job half of BrnSimpleParticleRenderer.cpp (the path at 0x821013B0 in its assertions):
// CB4ParticleBank::Render 0x8291E600 and SimpleParticleVertexBufferBuilder::BuildDispatchData 0x8291F870. The PS3 build renders
// these particles on the SPU and its DWARF has neither function, so their parameter and local names are ours.
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON, the only start-up constant of ARTIST's object (CRT slot 0x82CD3B78)
#include "GameSource/Effects/Particles/Native/BrnSimpleParticleArray.h"
#include "GameSource/Effects/Particles/Native/ShadedRotatingRenderMethod.h"
#include "GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h"
#include "GameSource/Effects/Particles/EffectsVertexBuffer.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "rw/math/vpu/matrix44_operation.h"
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"
#include "rw/math/fpu/scalar_operation.h"
#include "rw/math/fpu/vector2_operation.h"

// ARTIST 0x821013B0.
#define CGS_ARTIST_BRNSIMPLEPARTICLERENDERER_CPP_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Effects\\Particles\\Native\\BrnSimpleParticleRenderer.cpp"

namespace BrnParticle
{
namespace Native
{
    // ARTIST 0x8291E600. A bank is evaluated four particles at a time: each vector below holds one value for each of the
    // four, except positions and colours, which are one vector a particle. Its instructions in the loop are ARTIST's but for four
    // more spills there; still different: their order, and with it the registers.
    void BrnSimpleParticleArray::CB4ParticleBank::Render(NativeParticleVertex::VertexIterator& lrIterator,
                                                         const BrnSimpleParticleArray& lrArray,
                                                         const SimpleParticleRenderState& lrState) const
    {
        using rw::math::vpu::Mask4;
        using rw::math::vpu::Vector3;
        using rw::math::vpu::Vector4;
        using rw::math::vpu::VecFloat;
        using rw::math::vpl::VecSplat_Word;
        typedef rw::math::fpu::Vector2Template<f32> Vector2;

        const u32 luNumFreeVertices = lrIterator.GetVerticesFree();

        ShadedRotatingRenderMethod lRenderMethod(lrArray.mpStandardParams->mLightingMinMax);

        CGS_ASSERT_AT(luNumFreeVertices >= ( muNumParticles * 4 ), "luNumFreeVertices >= ( muNumParticles * 4 )",
                      CGS_ARTIST_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 487);
        if (luNumFreeVertices < muNumParticles * 4)
            return;

        const CB4ParticleArrayStandardParams* const lpParams = lrArray.mpStandardParams;
        const VecFloat lScreenWidth = lrState.mvScreenSize.GetX();

        // A quad's corners and their colours.
        Vector4 laPositions[4] = { rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero() };
        renderengine::RGBA8 laColours[4];

        const Vector4 lMaxScreenSize(lrArray.mParticleData.mSizeParams.GetW() / lScreenWidth);
        // The clip and fade distances follow the lens: they are scaled by the cotangent of half the field of view.
        const f32 lfZoom = lrState.mCamera.m_oneOverTanHalfFovHorizontal;
        const f32 lfNearFade = lrArray.mParticleData.mrNearFade * lfZoom;
        const f32 lfNearClip = lrArray.mParticleData.mrNearClip * lfZoom;
        const f32 lfFarFade  = lrArray.mParticleData.mrFarFade * lfZoom;
        const f32 lfFarClip  = lrArray.mParticleData.mrFarClip * lfZoom;
        f32 lfOneOverNearFade = 1.0f / lfNearFade;
        const rw::math::vpu::Matrix44 lViewProjection = lrState.mCamera.mViewProjection;
        f32 lfOneOverFarFade  = 1.0f / lfFarFade;
        const rw::math::vpu::Matrix44Affine lViewMatrix = lrState.mCamera.mView;
        const Vector4 lNearPlane(VecFloat(rw::math::fpu::Max(lrState.mCamera.m_nearClipPlane, lfNearClip)));
        const Vector4 lFarPlane(VecFloat(rw::math::fpu::Min(lrState.mCamera.m_farClipPlane, lfFarClip)));
        f32 lfScreenScale     = lfZoom * 0.25f;   // 0x82003F40
        const Vector4 lOneOverFarFade((VecFloat(lfOneOverFarFade)));
        const Vector4 lOneOverNearFade((VecFloat(lfOneOverNearFade)));
        const Vector4 lScreenScale((VecFloat(lfScreenScale)));
        f32 lfAspect          = lrState.mCamera.m_oneOverTanHalfFovVertical / lfZoom;
        const Vector4 lAspect((VecFloat(lfAspect)));

        // The four particles of a pass live different lengths (0x831BBEE0: 0x82001C98, 0x820054C8, 0x82005450, 0x82004C68).
        static const Vector4 lLifetimeScales(1.0f, 0.8f, 0.9f, 0.7f);
        const Vector4 lSizeParams = lrArray.mParticleData.mSizeParams;
        // The velocity's scale runs from the initial to the terminal value over the drag duration and then holds, as in
        // SparkArray::CalculateSparkPosition: (initial, terminal, (terminal - initial) / (2 * duration), duration * terminal).
        f32 lfDragDuration = lpParams->mrDragDuration;
        Vector4 lDragParams(lpParams->mrDragInitialVelocityScale, lpParams->mrDragTerminalVelocityScale,
                            (lpParams->mrDragTerminalVelocityScale - lpParams->mrDragInitialVelocityScale) / (lfDragDuration * 2.0f),
                            lpParams->mrDragTerminalVelocityScale * lfDragDuration);
        const Vector4 lCurrentTime((VecFloat(lrState.mfCurrentTime)));
        Vector4 lDragDuration((VecFloat(lfDragDuration)));
        const Vector4 lLifetimes = lLifetimeScales * lrArray.mParticleData.mrLifeTime;
        const Vector4 lMidTimes = lLifetimes * lrArray.mParticleData.mrMidTime;
        // The white level leaves alpha alone.
        const Vector4 lWhiteLevel(lrState.mfWhiteLevel, lrState.mfWhiteLevel, lrState.mfWhiteLevel, 1.0f);
        if (!lpParams->mbUseDrag)
        {
            lDragDuration = Vector4(VecFloat(0.0f));
            lDragParams = Vector4(0.0f, 1.0f, 0.0f, 0.0f);
        }
        const Vector4 lMinAlpha(VecFloat(0.01568627543747425f));   // 0x82101380, four parts in 255
        const Vector4 lStartColour = lrArray.mParticleData.mStartColour * lWhiteLevel;
        const Vector4 lEndColour   = lrArray.mParticleData.mEndColour * lWhiteLevel;
        const Vector4 lMidColour   = lrArray.mParticleData.mMidColour * lWhiteLevel;

        // The corner of each tile of the texture.
        const u32 luNumberOfTiles = lpParams->muTilesHigh * lpParams->muTilesWide;
        CGS_ASSERT_AT(luNumberOfTiles <= 16, "luNumberOfTiles <= 16", CGS_ARTIST_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 608);
        Vector2 laTileUvs[16];
        for (u32 luRow = 0; luRow < lpParams->muTilesHigh; ++luRow)
        {
            for (u32 luColumn = 0; luColumn < lpParams->muTilesWide; ++luColumn)
            {
                laTileUvs[luRow * lpParams->muTilesWide + luColumn].Set(static_cast<f32>(luColumn) / static_cast<f32>(lpParams->muTilesWide),
                                                                        static_cast<f32>(luRow) / static_cast<f32>(lpParams->muTilesHigh));
            }
        }

        const Vector2 lTileSize(1.0f / static_cast<f32>(lpParams->muTilesWide), 1.0f / static_cast<f32>(lpParams->muTilesWide));
        const Vector2 lUv0 = Vector2(0.0f, 0.0f) * lTileSize;
        const Vector2 lUv1 = Vector2(1.0f, 0.0f) * lTileSize;
        const Vector2 lUv2 = Vector2(1.0f, 1.0f) * lTileSize;
        const Vector2 lUv3 = Vector2(0.0f, 1.0f) * lTileSize;

        u32 luParticle = 0;
        const u32 luNumBlocks = muNumParticles / 16;
        for (u32 luBlock = 0; luBlock < luNumBlocks; ++luBlock)
        {
            const CB4Particle* lpParticles = &mpaParticles[luBlock * 16];

            Vector4 laAges[4];
            laAges[0] = lCurrentTime - Vector4(lpParticles[0].mPositionTime.GetPlus(), lpParticles[1].mPositionTime.GetPlus(),
                                               lpParticles[2].mPositionTime.GetPlus(), lpParticles[3].mPositionTime.GetPlus());
            laAges[1] = lCurrentTime - Vector4(lpParticles[4].mPositionTime.GetPlus(), lpParticles[5].mPositionTime.GetPlus(),
                                               lpParticles[6].mPositionTime.GetPlus(), lpParticles[7].mPositionTime.GetPlus());
            laAges[2] = lCurrentTime - Vector4(lpParticles[8].mPositionTime.GetPlus(), lpParticles[9].mPositionTime.GetPlus(),
                                               lpParticles[10].mPositionTime.GetPlus(), lpParticles[11].mPositionTime.GetPlus());
            laAges[3] = lCurrentTime - Vector4(lpParticles[12].mPositionTime.GetPlus(), lpParticles[13].mPositionTime.GetPlus(),
                                               lpParticles[14].mPositionTime.GetPlus(), lpParticles[15].mPositionTime.GetPlus());

            for (u32 luPass = 0; luPass < 4; ++luPass, lpParticles += 4, luParticle += 4)
            {
                const Vector4 lAges = laAges[luPass];
                const Mask4 lAlive = And(CompLessThan(lAges, lLifetimes), CompGreaterThan(lAges, rw::math::vpu::GetVector4_Zero()));
                if (CompAnyTrue(lAlive).GetBool())
                {
                    const Vector4 lDragTimes  = rw::math::vpu::Min(lAges, lDragDuration);
                    const Vector4 lFinalTimes = rw::math::vpu::Max(lAges, lDragDuration);
                    const Vector4 lDistances = lDragTimes * VecFloat(VecSplat_Word<0>(lDragParams.mV)) + lFinalTimes * VecFloat(VecSplat_Word<1>(lDragParams.mV))
                                             + lDragTimes * lDragTimes * VecFloat(VecSplat_Word<2>(lDragParams.mV)) - VecFloat(VecSplat_Word<3>(lDragParams.mV));
                    const Vector4 lAgesSquared = lAges * lAges;
                    const Vector3 lAcceleration = lrArray.mParticleData.mAcceleration;
                    const Vector3 lPosition0 = lpParticles[0].mPositionTime.GetVector3() + lpParticles[0].mVelocityRotation.GetVector3() * VecFloat(VecSplat_Word<0>(lDistances.mV)) + lAcceleration * VecFloat(VecSplat_Word<0>(lAgesSquared.mV));
                    const Vector3 lPosition1 = lpParticles[1].mPositionTime.GetVector3() + lpParticles[1].mVelocityRotation.GetVector3() * VecFloat(VecSplat_Word<1>(lDistances.mV)) + lAcceleration * VecFloat(VecSplat_Word<1>(lAgesSquared.mV));
                    const Vector3 lPosition2 = lpParticles[2].mPositionTime.GetVector3() + lpParticles[2].mVelocityRotation.GetVector3() * VecFloat(VecSplat_Word<2>(lDistances.mV)) + lAcceleration * VecFloat(VecSplat_Word<2>(lAgesSquared.mV));
                    const Vector3 lPosition3 = lpParticles[3].mPositionTime.GetVector3() + lpParticles[3].mVelocityRotation.GetVector3() * VecFloat(VecSplat_Word<3>(lDistances.mV)) + lAcceleration * VecFloat(VecSplat_Word<3>(lAgesSquared.mV));
                    // Colour and size run from the start to the middle value, then from the end value back to it.
                    const Mask4 lBeforeMid = CompLessThan(lAges, lMidTimes);
                    const Vector4 lKeyTimes = Select(lBeforeMid, rw::math::vpu::GetVector4_Zero(), lLifetimes);
                    const Vector4 lSizeKeys = lSizeParams;
                    const Vector4 lKeySizes = Select(lBeforeMid, Vector4(VecFloat(lSizeKeys.GetX())), Vector4(VecFloat(lSizeKeys.GetZ())));
                    const Vector4 lFractions = (lAges - lKeyTimes) / (lMidTimes - lKeyTimes);
                    Vector4 laParticleColours[4];
                    const Vector4 lScales(lpParticles[0].mScaleAlpha.GetZ(), lpParticles[1].mScaleAlpha.GetZ(),
                                          lpParticles[2].mScaleAlpha.GetZ(), lpParticles[3].mScaleAlpha.GetZ());
                    const Vector4 lKeyColour0 = Select(lBeforeMid.GetX(), lStartColour, lEndColour);
                    const Vector4 lKeyColour1 = Select(lBeforeMid.GetY(), lStartColour, lEndColour);
                    const Vector4 lKeyColour2 = Select(lBeforeMid.GetZ(), lStartColour, lEndColour);
                    const Vector4 lKeyColour3 = Select(lBeforeMid.GetW(), lStartColour, lEndColour);
                    laParticleColours[0] = lKeyColour0 + (lMidColour - lKeyColour0) * lFractions.GetX();
                    laParticleColours[1] = lKeyColour1 + (lMidColour - lKeyColour1) * lFractions.GetY();
                    laParticleColours[2] = lKeyColour2 + (lMidColour - lKeyColour2) * lFractions.GetZ();
                    laParticleColours[3] = lKeyColour3 + (lMidColour - lKeyColour3) * lFractions.GetW();
                    const Vector4 lClip0(TransformPoint(lPosition0, lViewProjection).mV);
                    const Vector4 lClip1(TransformPoint(lPosition1, lViewProjection).mV);
                    const Vector4 lClip2(TransformPoint(lPosition2, lViewProjection).mV);
                    const Vector4 lClip3(TransformPoint(lPosition3, lViewProjection).mV);
                    const Vector4 lDepths(lClip0.GetW(), lClip1.GetW(), lClip2.GetW(), lClip3.GetW());
                    const Vector4 lOneOverDepths = rw::math::vpu::GetVector4_One() / lDepths;
                    const Vector4 lProjected0 = lClip0 * lOneOverDepths.GetX();
                    const Vector4 lProjected1 = lClip1 * lOneOverDepths.GetY();
                    const Vector4 lProjected2 = lClip2 * lOneOverDepths.GetZ();
                    const Vector4 lProjected3 = lClip3 * lOneOverDepths.GetW();
                    const Vector4 lSizes = (lKeySizes + (Vector4(VecFloat(lSizeKeys.GetY())) - lKeySizes) * lFractions) * lScales;
                    const Vector4 lSizesX = rw::math::vpu::Min(lSizes * lOneOverDepths * lScreenScale, lMaxScreenSize);
                    const Vector4 lSizesY = lSizesX * lAspect;
                    const Vector4 lColourAlphas(laParticleColours[0].GetW(), laParticleColours[1].GetW(), laParticleColours[2].GetW(), laParticleColours[3].GetW());
                    const Vector4 lParticleAlphas(lpParticles[0].mScaleAlpha.GetW(), lpParticles[1].mScaleAlpha.GetW(),
                                                  lpParticles[2].mScaleAlpha.GetW(), lpParticles[3].mScaleAlpha.GetW());
                    const Vector4 lNearFades = (lDepths - lNearPlane) * lOneOverNearFade;
                    const Vector4 lFarFades  = (lFarPlane - lDepths) * lOneOverFarFade;
                    const Vector4 lFades = rw::math::vpu::Min(rw::math::vpu::Min(lNearFades, lFarFades), rw::math::vpu::GetVector4_One());
                    const Vector4 lAlphas = lParticleAlphas * lColourAlphas * lFades;
                    // A quad is dropped when it lies wholly beyond an edge of the screen. The two depth tests are joined by an OR.
                    const Vector4 lCentresX(lProjected0.GetX(), lProjected1.GetX(), lProjected2.GetX(), lProjected3.GetX());
                    const Vector4 lCentresY(lProjected0.GetY(), lProjected1.GetY(), lProjected2.GetY(), lProjected3.GetY());
                    const Vector4 lEdges = rw::math::vpu::Max(rw::math::vpu::Abs(lCentresX) - lSizesX, rw::math::vpu::Abs(lCentresY) - lSizesY);
                    const Mask4 lInDepth = Or(CompGreaterThan(lDepths, lNearPlane), CompLessThan(lDepths, lFarPlane));
                    const Mask4 lOnScreen = CompLessThan(lEdges, rw::math::vpu::GetVector4_One());
                    const Mask4 lOpaque = CompGreaterThan(lAlphas, lMinAlpha);
                    const Mask4 lVisible = And(And(And(lInDepth, lOnScreen), lOpaque), lAlive);

                    if (lVisible.GetX().GetBool())
                    {
                        lRenderMethod.BuildQuad(laPositions, laColours, lpParticles[0], lViewMatrix, lProjected0,
                                                Vector4(Vector3(lSizesX.GetX(), lSizesY.GetX(), rw::math::vpu::GetVecFloat_Zero()).mV),
                                                laParticleColours[0], lAges.GetX(), lAlphas.GetX());
                        const Vector2 lUv = laTileUvs[luParticle % luNumberOfTiles];
                        lrIterator.Write(laPositions[0], laColours[0], lUv + lUv0);
                        lrIterator.Write(laPositions[1], laColours[1], lUv + lUv1);
                        lrIterator.Write(laPositions[2], laColours[2], lUv + lUv2);
                        lrIterator.Write(laPositions[3], laColours[3], lUv + lUv3);
                    }

                    if (lVisible.GetY().GetBool())
                    {
                        lRenderMethod.BuildQuad(laPositions, laColours, lpParticles[1], lViewMatrix, lProjected1,
                                                Vector4(Vector3(lSizesX.GetY(), lSizesY.GetY(), rw::math::vpu::GetVecFloat_Zero()).mV),
                                                laParticleColours[1], lAges.GetY(), lAlphas.GetY());
                        const Vector2 lUv = laTileUvs[(luParticle + 1) % luNumberOfTiles];
                        lrIterator.Write(laPositions[0], laColours[0], lUv + lUv0);
                        lrIterator.Write(laPositions[1], laColours[1], lUv + lUv1);
                        lrIterator.Write(laPositions[2], laColours[2], lUv + lUv2);
                        lrIterator.Write(laPositions[3], laColours[3], lUv + lUv3);
                    }

                    if (lVisible.GetZ().GetBool())
                    {
                        lRenderMethod.BuildQuad(laPositions, laColours, lpParticles[2], lViewMatrix, lProjected2,
                                                Vector4(Vector3(lSizesX.GetZ(), lSizesY.GetZ(), rw::math::vpu::GetVecFloat_Zero()).mV),
                                                laParticleColours[2], lAges.GetZ(), lAlphas.GetZ());
                        const Vector2 lUv = laTileUvs[(luParticle + 2) % luNumberOfTiles];
                        lrIterator.Write(laPositions[0], laColours[0], lUv + lUv0);
                        lrIterator.Write(laPositions[1], laColours[1], lUv + lUv1);
                        lrIterator.Write(laPositions[2], laColours[2], lUv + lUv2);
                        lrIterator.Write(laPositions[3], laColours[3], lUv + lUv3);
                    }

                    if (lVisible.GetW().GetBool())
                    {
                        lRenderMethod.BuildQuad(laPositions, laColours, lpParticles[3], lViewMatrix, lProjected3,
                                                Vector4(Vector3(lSizesX.GetW(), lSizesY.GetW(), rw::math::vpu::GetVecFloat_Zero()).mV),
                                                laParticleColours[3], lAges.GetW(), lAlphas.GetW());
                        const Vector2 lUv = laTileUvs[(luParticle + 3) % luNumberOfTiles];
                        lrIterator.Write(laPositions[0], laColours[0], lUv + lUv0);
                        lrIterator.Write(laPositions[1], laColours[1], lUv + lUv1);
                        lrIterator.Write(laPositions[2], laColours[2], lUv + lUv2);
                        lrIterator.Write(laPositions[3], laColours[3], lUv + lUv3);
                    }
                }
            }
        }
    }

    // ARTIST 0x8291F870. One batch per listed type. A bank is walked only while its newest particle may still be alive; the
    // compare at 0x8291F940 / 0x8291F970 is a `bge` over the call, so an unordered age skips the bank. The crash bank goes
    // into the batch of the regular one.
    void SimpleParticleVertexBufferBuilder::BuildDispatchData(EffectsVertexBufferLocked* lpLockedBuffer,
                                                              SimpleParticleBatchArray&  lrBatches,
                                                              BrnSimpleParticleArray*    lpArrays,
                                                              const u32*                 lpauParticleTypes,
                                                              u32                        luNumParticleTypes,
                                                              f32                        lfCurrentTime,
                                                              const CgsGraphics::Camera& lrCamera,
                                                              f32                        lfWhiteLevel,
                                                              bool                       lbRenderCrashBanks)
    {
        SimpleParticleRenderState            lState;
        NativeParticleVertex::VertexIterator lIterator;
        SimpleParticleBatch                  lBatch;
        lState.mCamera        = lrCamera;
        const rw::math::vpu::Vector2 lvScreenSize(1280.0f, 720.0f);   // 0x8201A7A8, 0x8201A7A4
        lState.mvScreenSize   = lvScreenSize;
        lState.mfCurrentTime  = lfCurrentTime;
        lState.mfWhiteLevel   = lfWhiteLevel;

        for (u32 luEntry = 0; luEntry < luNumParticleTypes; ++luEntry)
        {
            const u32 luParticleType = lpauParticleTypes[luEntry];
            BrnSimpleParticleArray& lrArray = lpArrays[luParticleType];

            lpLockedBuffer->BeginBatch(lIterator, lBatch, NativeParticleVertex::GetStride());

            if ((lfCurrentTime - lrArray.mBankRegular.mrLastSpawnTime) < lrArray.mParticleData.mrLifeTime)   // bge skips
                lrArray.mBankRegular.Render(lIterator, lrArray, lState);
            if (lbRenderCrashBanks
                && (lfCurrentTime - lrArray.mBankCrash.mrLastSpawnTime) < lrArray.mParticleData.mrLifeTime)   // bge skips
            {
                lrArray.mBankCrash.Render(lIterator, lrArray, lState);
            }

            lpLockedBuffer->EndBatch(lIterator, lBatch, NativeParticleVertex::GetStride());

            if (lBatch.muVertexCount != 0)
            {
                lBatch.meBlendMode = lrArray.mpStandardParams->meBlendMode;
                CGS_ASSERT_AT(lBatch.meBlendMode < eParticleBlendMax,
                              "lBatch.meBlendMode < AttribSys::Enums::ParticleBlend::eParticleBlendMax",
                              CGS_ARTIST_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 1300);
                lBatch.meParticleType = luParticleType;
                lrBatches.Append(lBatch);
            }
        }
    }
}
}
