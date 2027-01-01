#include "GameSource/Graphics/BrnCoronaManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsDepthStencilStateFactory.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/RenderEngineClub/MAIN/components/include/coronas/rwgcoronarenderer.h"
#include <vectorintrinsics.h>
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero
#include "rw/math/vpu/vector2_operation.h"                   // Vector2 * VecFloat

// DWARF BrnCoronaManager.cpp:28..:30, the atlas cells' edges. ARTIST keeps them in the unity's .rdata at 0x8203DAA4,
// 0x8203DBFC and 0x8203DCEC; the table's initializer 0x82C4EDD8 reads the first and the third there.
static const f32 kfOneThird = 0.33333334f;
static const f32 kfTwoThirds = 0.66666669f;
static const f32 kfTwoThirdsPlusASixth = 0.83333331f;
// PLACEHOLDER, not original code. ARTIST keeps kfTwoThirds at 0x8203DBFC, but the table below loads its 2/3 from the literal at 0x8200AECC. So
// something parsed in this unit names the constant; no build shows what. This one only keeps the word in place and is never called.
inline f32 PlaceholderReader_kfTwoThirds() { return kfTwoThirds; }

// 0x82FAFC10 is zero in the image; the initializer 0x82C4EDD8 constructs the 48 vectors.
Vector2 BrnCoronaManager::s_atlasUVs[12][4] =
{
    { Vector2(0.0f, 0.0f), Vector2(kfOneThird, 0.0f), Vector2(kfOneThird, kfOneThird), Vector2(0.0f, kfOneThird) },
    { Vector2(kfOneThird, 0.0f), Vector2(0.66666669f, 0.0f), Vector2(0.66666669f, kfOneThird), Vector2(kfOneThird, kfOneThird) },
    { Vector2(0.66666669f, 0.0f), Vector2(1.0f, 0.0f), Vector2(1.0f, kfOneThird), Vector2(0.66666669f, kfOneThird) },
    { Vector2(0.0f, kfOneThird), Vector2(kfOneThird, kfOneThird), Vector2(kfOneThird, 0.66666669f), Vector2(0.0f, 0.66666669f) },
    { Vector2(kfOneThird, kfOneThird), Vector2(0.66666669f, kfOneThird), Vector2(0.66666669f, 0.66666669f), Vector2(kfOneThird, 0.66666669f) },
    { Vector2(0.66666669f, kfOneThird), Vector2(1.0f, kfOneThird), Vector2(1.0f, 0.66666669f), Vector2(0.66666669f, 0.66666669f) },
    { Vector2(0.0f, 0.66666669f), Vector2(kfOneThird, 0.66666669f), Vector2(kfOneThird, 1.0f), Vector2(0.0f, 1.0f) },
    { Vector2(kfOneThird, 0.66666669f), Vector2(0.66666669f, 0.66666669f), Vector2(0.66666669f, 1.0f), Vector2(kfOneThird, 1.0f) },
    { Vector2(0.66666669f, 0.66666669f), Vector2(kfTwoThirdsPlusASixth, 0.66666669f), Vector2(kfTwoThirdsPlusASixth, kfTwoThirdsPlusASixth), Vector2(0.66666669f, kfTwoThirdsPlusASixth) },
    { Vector2(kfTwoThirdsPlusASixth, 0.66666669f), Vector2(1.0f, 0.66666669f), Vector2(1.0f, kfTwoThirdsPlusASixth), Vector2(kfTwoThirdsPlusASixth, kfTwoThirdsPlusASixth) },
    { Vector2(0.66666669f, kfTwoThirdsPlusASixth), Vector2(kfTwoThirdsPlusASixth, kfTwoThirdsPlusASixth), Vector2(kfTwoThirdsPlusASixth, 1.0f), Vector2(0.66666669f, 1.0f) },
    { Vector2(kfTwoThirdsPlusASixth, kfTwoThirdsPlusASixth), Vector2(1.0f, kfTwoThirdsPlusASixth), Vector2(1.0f, 1.0f), Vector2(kfTwoThirdsPlusASixth, 1.0f) }
};

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form (gszSourceFile, which a second
// member of BrnGraphicsUnity also defined) changes the order in which the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnCoronaManager.cpp"

// DWARF BrnCoronaManager.cpp:32/:33/:36/:60/:64/:68 print these in the global namespace without `extern`:
// internal linkage at global scope (an anonymous namespace here gave each its own anchor symbol).
static f32 kfCoronaFadeDistance = 48400.0f; // ARTIST82F242CC, squared distance.
static const f32 kfNoFadeDistanceSqrd = 62500.0f;
static rw::RGBA gPropCoronaColour(255, 255, 255, 255); // ARTIST82F242D0.
// ARTIST82F242D4/E8/FC; DWARF BrnCoronaManager.cpp:60/64/68.
static const BrnEffects::Curves::SmoothStep kVehicleCoronaScale = BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1400.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.75f, 2.25f));
static const BrnEffects::Curves::SmoothStep kTrafficLightScale = BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 10000.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.75f, 1.0f));
static const BrnEffects::Curves::SmoothStep kPropCoronaScale = BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1400.0f, 14500.0f), rw::math::fpu::Vector2Template<f32>(0.75f, 2.25f));

// ARTIST82F24310 and CRT82C4F418:25 records, literal or genuine named curves.
BrnCoronaTypeParams BrnCoronaTypeParams::mParams[eCoronaTypeCount] =
{
    { Vector2(0.699999988f, 0.699999988f), 2, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 4800.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.349999994f, 1.39999998f)) },
    { Vector2(0.400000006f, 0.400000006f), 1, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 3600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.600000024f, 3.0f)) },
    { Vector2(0.349999994f, 0.349999994f), 7, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.699999988f, 3.0f)) },
    { Vector2(0.25f, 0.25f), 10, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.75f, 2.5f)) },
    { Vector2(0.324999988f, 0.324999988f), 0, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.899999976f, 1.29999995f), 5, 0.349999994f,
      kTrafficLightScale },
    { Vector2(0.899999976f, 0.899999976f), 4, 0.349999994f,
      kTrafficLightScale },
    { Vector2(0.899999976f, 0.899999976f), 3, 0.349999994f,
      kTrafficLightScale },
    { Vector2(0.656000018f, 0.656000018f), 0, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 6400.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.300000012f, 2.25f)) },
    { Vector2(0.550000012f, 0.550000012f), 1, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1600.0f, 12000.0f), rw::math::fpu::Vector2Template<f32>(0.699999988f, 3.0f)) },
    { Vector2(0.349999994f, 0.349999994f), 7, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.349999994f, 0.349999994f), 10, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.125f, 0.125f), 7, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.5f, 0.5f), 3, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 3600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.400000006f, 2.25f)) },
    { Vector2(0.5f, 0.5f), 0, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 3600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.400000006f, 2.25f)) },
    { Vector2(0.324999988f, 0.324999988f), 3, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 3600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.449999988f, 2.25f)) },
    { Vector2(0.524999976f, 0.524999976f), 0, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1400.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.300000012f, 2.25f)) },
    { Vector2(0.300000012f, 0.300000012f), 1, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.300000012f, 0.300000012f), 7, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.150000006f, 0.150000006f), 10, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.125f, 0.125f), 2, 0.5f,
      kVehicleCoronaScale },
    { Vector2(0.5f, 0.5f), 3, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 3600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.400000006f, 2.25f)) },
    { Vector2(0.5f, 0.5f), 0, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 3600.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.400000006f, 2.25f)) },
    { Vector2(0.324999988f, 0.324999988f), 0, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 1400.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.324999988f, 2.25f)) },
    { Vector2(0.174999997f, 0.474999994f), 11, 0.5f,
      BrnEffects::Curves::SmoothStep(rw::math::fpu::Vector3Template<f32>(400.0f, 5700.0f, 22500.0f), rw::math::fpu::Vector2Template<f32>(0.224999994f, 2.0f)) }
};

// ARTIST823FCD90. No host readiness or allocation fallthrough exists here.
void BrnCoronaManager::Construct(rw::IResourceAllocator& lrAllocator)
{
    mbActive = true;
    renderengine::CoronaRenderer::Initialize(lrAllocator);
    renderengine::CoronaRenderer::SetBlendState(CgsBlendStateFactory::GetState(2));
    renderengine::CoronaRenderer::SetDepthStencilStates(CgsDepthStencilStateFactory::GetState(2),
        CgsDepthStencilStateFactory::GetState(1));
    renderengine::CoronaRenderer::SetTextureAtlas(0, 1, &s_atlasUVs[0][0]);

    renderengine::CoronaBuffer::Parameters bufferParameters;                                        // DWARF :312
    bufferParameters.SetNumCoronas(512);
    rw::ResourceDescriptor descriptor = renderengine::CoronaBuffer::GetResourceDescriptor(bufferParameters);  // :314
    m_coronaBuffer0Resource = lrAllocator.Allocate(descriptor, 0);
    m_coronaBuffer1Resource = lrAllocator.Allocate(descriptor, 0);
    m_coronaBuffer0 = renderengine::CoronaBuffer::Initialize(m_coronaBuffer0Resource, bufferParameters);
    m_coronaBuffer1 = renderengine::CoronaBuffer::Initialize(m_coronaBuffer1Resource, bufferParameters);

    int i;                                                                                          // :321
    renderengine::Corona defaultCorona;                                                             // :322
    defaultCorona.mvPosition = Vector3(0.0f, 0.0f, 0.0f);
    defaultCorona.mvDirection = Vector3(0.0f, 0.0f, 1.0f);
    defaultCorona.mvSize = Vector2(1.0f, 1.0f);
    defaultCorona.mfDistance = 1.0f;
    defaultCorona.muColour = renderengine::RGBA8(255, 255, 255, 255);
    defaultCorona.miTextureID = 0;

    renderengine::CoronaBuffer::Iterator iterator0, iterator1;                                      // :329
    m_coronaBuffer0->Lock(iterator0);
    m_coronaBuffer1->Lock(iterator1);
    for (i = 0; i < 512; ++i)
    {
        iterator0.Write(defaultCorona);
        iterator1.Write(defaultCorona);
    }
    m_coronaBuffer0->Unlock();
    m_coronaBuffer1->Unlock();

    mu8SubmissionSwapIndex = 0;
    m_textureStateAtlas = 0;
    mSubmissionInterface[0].mpBuffer = m_coronaBuffer0;
    mSubmissionInterface[1].mpBuffer = m_coronaBuffer1;
}

// ARTIST 0x823F7720
bool BrnCoronaManager::Release(rw::IResourceAllocator& lrAllocator)
{
    if (m_textureStateAtlas != 0)
        lrAllocator.DoFree(m_textureStateAtlasResource);
    m_coronaBuffer1->Release();
    m_coronaBuffer0->Release();
    lrAllocator.DoFree(m_coronaBuffer1Resource);
    lrAllocator.DoFree(m_coronaBuffer0Resource);
    renderengine::CoronaRenderer::Release(lrAllocator);
    return true;
}

// ARTIST824075D8. Begin is unconditional after the active/atlas gates.
void BrnCoronaManager::Render(f32 lfWhiteLevel)
{
    if (mbActive && m_textureStateAtlas)
    {
        BrnSubmissionInterface* lpSubInt = &mSubmissionInterface[mu8SubmissionSwapIndex ^ 1];       // DWARF :455
        renderengine::CoronaRenderer::RenderParameters renderParameters;                            // DWARF :457
        Vector4 lCameraPosPlusWhiteLevel(lpSubInt->mCameraPosition, lfWhiteLevel);                  // DWARF :460
        renderParameters.SetCameraPositionPlusWhiteLevel(lCameraPosPlusWhiteLevel);
        renderParameters.SetViewProjectionMatrix(lpSubInt->mViewProj);
        renderParameters.SetViewXyScale(lpSubInt->mViewXyScale);
        renderengine::CoronaRenderer::Begin<shadow::Device>(renderParameters);
        if (lpSubInt->mBufferIterator.GetNumCoronasWritten())
        {
            renderengine::CoronaRenderer::BatchParameters batchParameters;
            batchParameters.SetFlags(renderengine::CoronaRenderer::BatchParameters::FLAG_OCCLUSION_ZTEST);
            batchParameters.SetNumCoronas(lpSubInt->mBufferIterator.GetNumCoronasWritten());
            renderengine::CoronaRenderer::Dispatch<shadow::Device>(batchParameters, lpSubInt->mpBuffer);
        }
        renderengine::CoronaRenderer::End<shadow::Device>();
    }
}

// ARTIST823FD000. The existing real TextureState provider owns parameter defaults.
void BrnCoronaManager::SetTextureAtlas(const rw::IResourceAllocator& lrAllocator,
    renderengine::Texture* lpTextureAtlas)
{
    rw::IResourceAllocator& lAllocator = const_cast<rw::IResourceAllocator&>(lrAllocator);
    if (m_textureStateAtlas)
        lAllocator.Free(m_textureStateAtlasResource);

    renderengine::TextureState::Parameters textureStateParameters;                                  // DWARF :501
    textureStateParameters.SetTexture(lpTextureAtlas);
    textureStateParameters.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    textureStateParameters.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    textureStateParameters.SetMipFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
    textureStateParameters.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    textureStateParameters.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    textureStateParameters.SetAddressW(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    rw::ResourceDescriptor descriptor = renderengine::TextureState::GetResourceDescriptor(textureStateParameters);  // :509
    m_textureStateAtlasResource = lAllocator.Allocate(descriptor, 0);
    m_textureStateAtlas = renderengine::TextureState::Initialize(m_textureStateAtlasResource, textureStateParameters);
    renderengine::CoronaRenderer::SetTextureAtlas(m_textureStateAtlas, 4, &s_atlasUVs[0][0]);
}

/// ARTIST823FD138: size is a packed FPU pair, not a third vector-register argument. DWARF BrnCoronaManager.cpp:531, locals
// lDistSqr (:536), lScaleCurve (:537) and lvScaledVPUSize (:539); the colour is the file-scope gPropCoronaColour.
void BrnCoronaManager::BrnSubmissionInterface::AddPropCorona(Vector3 lvPosition, Vector3 lvDirection,
    const rw::math::fpu::Vector2Template<f32>& lrSize, f32 lfAlpha, s32 liTextureID)
{
    if (mBufferIterator.GetNumCoronasWritten() >= static_cast<u32>(KI_MAX_CORONAS))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "mBufferIterator.GetNumCoronasWritten() < static_cast<uint32_t>( KI_MAX_CORONAS )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 533));
        CgsDev::Assert::EndAssert();
    }
    const Vector3 lvPosToCamera = lvPosition - mCameraPosition;
    const f32 lDistSqr = rw::math::vpu::MagnitudeSquared(lvPosToCamera);
    BrnEffects::Curves::SmoothStep lScaleCurve = kPropCoronaScale;
    lScaleCurve.mScaleFactors = lrSize;
    const VecFloat lvScale = lScaleCurve.Evaluate(lDistSqr);
    gPropCoronaColour.SetAlpha(static_cast<u8>(lfAlpha * 255.0f));
    const Vector2 lvScaledVPUSize(lvScale.mV);
    mBufferIterator.Write(lvPosition, lvDirection, lvScaledVPUSize, KF_CORONA_OFFSET,
        gPropCoronaColour, liTextureID);
}

/// ARTIST823FD270: this r3, position/direction v1/v2, scale/opacity f1/f2, params r6. DWARF BrnCoronaManager.cpp:567:
// lColour (:569) and lvPosToCamera (:571); the facing test is Dot's operator<, the inner block (:576..:580) holds
// lfAlphaScale, lfDistSqr (MagnitudeSquared -> float) and lvDistScale (a VecFloat).
void BrnCoronaManager::BrnSubmissionInterface::AddCorona(Vector3 lvPosition, Vector3 lvDirection,
    f32 lfScale, f32 lfOpacity, const BrnCoronaTypeParams& lrType)
{
    // The lazy colour initialization precedes the facing test.
    static rw::RGBA lColour(255, 255, 255, 255);
    const Vector3 lvPosToCamera = lvPosition - mCameraPosition;
    if (!(rw::math::vpu::Dot(lvPosToCamera, lvDirection) < rw::math::vpu::GetVecFloat_Zero()))
        return;

    f32 lfAlphaScale = 1.0f;
    const f32 lfDistSqr = rw::math::vpu::MagnitudeSquared(lvPosToCamera);
    const VecFloat lvDistScale = lrType.mScaleCurve.Evaluate(lfDistSqr) * lfScale;
    if (lfDistSqr > kfCoronaFadeDistance)
    {
        const f32 lfFade = 1.0f - (lfDistSqr - kfCoronaFadeDistance) /
            (kfNoFadeDistanceSqrd - kfCoronaFadeDistance);
        lfAlphaScale = static_cast<f32>(__fsel(-lfFade, 0.0, lfFade));
    }
    if (mBufferIterator.GetNumCoronasWritten() >= static_cast<u32>(KI_MAX_CORONAS))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "mBufferIterator.GetNumCoronasWritten() < static_cast<uint32_t>( KI_MAX_CORONAS )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 593));
        CgsDev::Assert::EndAssert();
    }
    lColour.SetAlpha(static_cast<u8>((lfAlphaScale * lfOpacity) * 255.0f));
    mBufferIterator.Write(lvPosition, lvDirection, lrType.mvSize * lvDistScale, lrType.mfBiasDistance,
        lColour, lrType.miTextureID);
}

// ARTIST823FD428: preserve vector/FPR inputs; replace only r6 with table[type].
void BrnCoronaManager::BrnSubmissionInterface::AddCorona(Vector3 lvPosition, Vector3 lvDirection,
    f32 lfScale, f32 lfOpacity, const BrnCoronaType& leType)
{
    AddCorona(lvPosition, lvDirection, lfScale, lfOpacity,
        BrnCoronaTypeParams::GetCoronaTypeParams(leType));
}

#undef CGS_ARTIST_FILE
