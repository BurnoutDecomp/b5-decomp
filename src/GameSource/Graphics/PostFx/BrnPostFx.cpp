#include "GameSource/Graphics/PostFx/BrnPostFx.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                    // CgsDev::Assert::MessageAt
#include <cstddef>
#include <new>                                                                  // placement new (the carved effects)
#include "GameSource/Graphics/BrnRendererMemory.h"                              // the render-target pool
#include "SDKs/RenderEngineClub/MAIN/components/include/postfx/rwgpfxrendertarget.h"
#include "GameShared/GameClasses/Graphics/CgsRenderTarget.h"                     // CgsRenderTarget::GetRenderTarget
#include "GameShared/GameClasses/Graphics/CgsDepthStencilStateFactory.h"        // saDepthStencilStates[1] (Render)
#include "GameShared/GameClasses/Graphics/CgsRasterizerStateFactory.h"          // saRasterizerStates[2]   (Render)
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"               // saBlendStates[1]        (Construct: B4Blur scatter)
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"           // shadow::Device::SetState
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT
#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxhelper.h"  // PfxHelper + gpPfxHelper
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include "GameShared/Jobs/TintBlend/TintBlend.h"                                // TintBlendEntry
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/PostFx/BrnPostFx.cpp"

BrnPostFx msPostFx;

// ARTIST 82407FC8.
BrnPostFx::BrnPostFx()
    : m_enabledFx(0)
    , m_deviceRt(0)
    , m_renderTarget(0)
    , m_pfxDof(0)
    , m_pfxVignette(0)
    , m_pfxB4Blur(0)
    , m_processTint(false)
    , m_currentTintBuffer(0)
    , m_blendJob(0)
{
    for (uint32_t i = 0; i < KU_POST_FX_NUM_TINT_BUFFERS; ++i)      // DWARF :87
    {
        m_pfxTint[i] = 0;
    }
}

// ARTIST 82409F80.
void BrnPostFx::Construct(rw::IResourceAllocator* lpAllocator)
{
    using namespace rw::graphics::postfx;

    mnActiveLayerBitMask = 0;
    mnActiveLayerCount = 0;
    m_enabledFx = 0;

    rw::ResourceDescriptor resDesc;                                                     // DWARF :116

    PfxHelper::Parameters helperParams;                                                 // DWARF :119
    helperParams.allocator = lpAllocator;
    resDesc = PfxHelper::GetResourceDescriptor(helperParams);
    PfxHelper::Initialize(lpAllocator->Allocate(resDesc, 0), helperParams);

    DepthOfField::Parameters dofParams;                                                 // DWARF :125
    resDesc = DepthOfField::GetResourceDescriptor(dofParams);
    m_pfxDof = DepthOfField::Initialize(lpAllocator->Allocate(resDesc, 0), dofParams);

    Vignette::Parameters vignetteParams;                                                // DWARF :132
    vignetteParams.SetAllocator(lpAllocator);
    resDesc = Vignette::GetResourceDescriptor(vignetteParams);
    m_pfxVignette = Vignette::Initialize(lpAllocator->Allocate(resDesc, 0), vignetteParams);

    Tint::SetBlendState(gpPfxHelper->GetOpaqueBlendState());
    Tint::InitializePixelProgram(lpAllocator);

    Tint::Parameters tintParams;                                                        // DWARF :143
    tintParams.muSize = 32;
    tintParams.mpAllocator = lpAllocator;
    resDesc = Tint::GetResourceDescriptor(tintParams);
    for (uint32_t i = 0; i < KU_POST_FX_NUM_TINT_BUFFERS; ++i)                          // DWARF :147
    {
        m_pfxTint[i] = Tint::Initialize(lpAllocator->Allocate(resDesc, 0), tintParams);
    }

    m_blendJob.Clear();
    m_blendJob.GetEntryPoint().SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL, reinterpret_cast<const void*>(&TintBlendEntry), 0);
    m_blendJob.GetEntryPoint().SetName("TintBlend");

    B4Blur::Parameters b4blurParams;                                                    // DWARF :158
    b4blurParams.SetAllocator(lpAllocator);
    b4blurParams.SetBlendState(
        CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
    resDesc = B4Blur::GetResourceDescriptor(b4blurParams);
    m_pfxB4Blur = B4Blur::Initialize(lpAllocator->Allocate(resDesc, 0), b4blurParams);

    mnActiveLayerCount = 1;
    mMotionBlurState.Construct();
    mPostFxShader.Construct(lpAllocator);
    mpAllocator = lpAllocator;
    mBloom.Construct(lpAllocator);
}

// ARTIST 82408138.
void BrnPostFx::Destruct()
{
    for (uint32_t i = 0; i < KU_POST_FX_NUM_TINT_BUFFERS; ++i)                          // DWARF :232
    {
        m_pfxTint[i]->Release();
    }
    m_pfxDof->Release();
    m_pfxVignette->Release();
    rw::graphics::postfx::gpPfxHelper->Release();

    rw::IResourceAllocator* const lpAllocator = mpAllocator;                            // DWARF :240
    mPostFxShader.Destruct(lpAllocator);
    mBloom.Destruct();
}

// ARTIST 82408E88.
void BrnPostFx::PrepareDownSampleBuffers(BrnRendererMemory& lrAllocatedMemory,
                                         rw::graphics::postfx::RenderTarget* lpResultRt,
                                         f32 lfWhiteLevel)
{
    if ((m_enabledFx & E_FX_BLOOM) != 0u)
    {
        mBloom.Render(lrAllocatedMemory.GetBloomBuffer()->GetRenderTarget(),
                      lrAllocatedMemory.GetWorkBuffer()->GetRenderTarget(),
                      lpResultRt,
                      mBloomData.mfThreshold,
                      lfWhiteLevel);
    }

    if ((m_enabledFx & E_FX_DEPTH_OF_FIELD) != 0u)
    {
        m_pfxDof->DownSampleAndGaussianBlur(
            lrAllocatedMemory.GetDepthOfFieldBuffer()->GetRenderTarget(),
            lpResultRt,
            lrAllocatedMemory.GetWorkBuffer()->GetRenderTarget());
    }
}

// ARTIST 8240A468.
void BrnPostFx::Render(BrnRendererMemory& lAllocatedMemory,
                       rw::graphics::postfx::RenderTarget* lpSourceRenderTarget,
                       rw::graphics::postfx::RenderTarget* lpDestinationRenderTarget,
                       rw::math::vpu::Vector4 lTintColour,
                       bool lbMotionBlurEnabled,
                       f32 lfBrightness, f32 lfContrast, f32 lfWhiteLevel, f32 lfAspectCorrection,
                       renderengine::Texture* lpOverrideSourceTexture)
{
    if (m_processTint)
    {
        m_processTint = false;
        m_blendJob.WaitOn();
        EndTintBlend();
    }

    if (mnActiveLayerCount != 0)
    {
        shadow::Device::SetState(
            CgsDepthStencilStateFactory::GetState(E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
        shadow::Device::SetState(
            CgsRasterizerStateFactory::GetState(E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));

        PrepareDownSampleBuffers(lAllocatedMemory, lpSourceRenderTarget, lfWhiteLevel);

        // DWARF :374..:393.
        renderengine::Texture* const lpDefaultSourceTexture = lpSourceRenderTarget->GetTexture(0);
        renderengine::Texture* const lpSourceTexture =
            lpOverrideSourceTexture ? lpOverrideSourceTexture : lpDefaultSourceTexture;
        renderengine::Texture* const lpBloomTexture =
            lAllocatedMemory.GetBloomBuffer()->GetRenderTarget()->GetTexture(0);
        renderengine::Texture* const lpDofTexture =
            lAllocatedMemory.GetDepthOfFieldBuffer()->GetRenderTarget()->GetTexture(0);
        const renderengine::TextureState* const lp3dTintTexture = m_pfxTint[m_currentTintBuffer]->GetTextureState();
        renderengine::TextureState* const lpDepthStencilTexture =
            lAllocatedMemory.GetDownSampleBuffer()->GetRenderTarget()->GetDepthStencilTextureState();
        const rw::math::vpu::Vector4 lHalfPixelOffset4 = lpSourceRenderTarget->GetHalfPixelOffset();
        const rw::math::vpu::Vector2 lHalfPixelOffset(lHalfPixelOffset4.GetX(), lHalfPixelOffset4.GetY());
        const bool lbInCalibrationScreen = (lpOverrideSourceTexture != 0);
        const bool lbEnablePostFx = !lbInCalibrationScreen;
        const bool lbBilinearSource = lbInCalibrationScreen;
        const f32 lfAdjustedWhiteLevel = lbInCalibrationScreen ? 1.0f : lfWhiteLevel;

        lpDestinationRenderTarget->Begin(0);
        mPostFxShader.Render(lfAdjustedWhiteLevel,
                             mBloomData,
                             m_vignetteState,
                             m_dofState,
                             mMotionBlurState,
                             lTintColour,
                             lfBrightness,
                             lfContrast,
                             lbEnablePostFx && ((m_enabledFx & E_FX_DEPTH_OF_FIELD) != 0),
                             lbEnablePostFx && ((m_enabledFx & E_FX_BLOOM) != 0),
                             lbEnablePostFx && ((m_enabledFx & E_FX_TINT) != 0),
                             lbEnablePostFx && ((m_enabledFx & E_FX_VIGNETTE) != 0),
                             lbEnablePostFx && lbMotionBlurEnabled,
                             lpSourceTexture,
                             lpBloomTexture,
                             lpDofTexture,
                             lp3dTintTexture,
                             lpDepthStencilTexture,
                             lHalfPixelOffset,
                             lfAspectCorrection,
                             lbBilinearSource);
        lpDestinationRenderTarget->Resolve(true, true);
    }
}

// ARTIST 823F8380: fill the fixed-up source pointers, then submit the native job.
void BrnPostFx::BeginTintBlend()
{
    CGS_STATIC_ASSERT(offsetof(BrnPostFx, mnActiveLayerCount) == 0x380, "ARTIST postfx active count");
    CGS_STATIC_ASSERT(offsetof(BrnPostFx, m_pfxTint) == 0x5C0, "ARTIST postfx tints");
    CGS_STATIC_ASSERT(offsetof(BrnPostFx, m_colourCubes) == 0x5CC, "ARTIST postfx cubes");
    CGS_STATIC_ASSERT(offsetof(BrnPostFx, m_tintFactors) == 0x5E0, "ARTIST postfx factors");
    CGS_STATIC_ASSERT(offsetof(BrnPostFx, m_processTint) == 0x5F4, "ARTIST postfx pending byte");
    CGS_STATIC_ASSERT(offsetof(BrnPostFx, m_blendJob) == 0x600, "ARTIST postfx blend job");
    CGS_STATIC_ASSERT(offsetof(rw::graphics::postfx::RenderTarget, mDepthTarget) +
        offsetof(rw::graphics::postfx::Target, mpTextureState) == 0x8C, "ARTIST postfx depth state");
    if (mnActiveLayerCount == 0u)
    {
        return;
    }
    if ((m_enabledFx & static_cast<u32>(E_FX_TINT)) == 0u)
    {
        return;
    }

    m_currentTintBuffer = (m_currentTintBuffer - 1u) & 1u;

    rw::graphics::postfx::TintBlendParameters& lrBlendParameters =
        m_pfxTint[m_currentTintBuffer]->BeginBlendJob();

    lrBlendParameters.numSources = m_numCubesToBlend;
    for (u32 luSource = 0u; luSource < m_numCubesToBlend; ++luSource)
    {
        lrBlendParameters.src[luSource]    = m_colourCubes[luSource]->GetPixels();
        lrBlendParameters.factor[luSource] = m_tintFactors[luSource];
    }

    CGS_ASSERT_AT(m_numCubesToBlend <= 5u,
               "m_numCubesToBlend <= 5", CGS_ARTIST_FILE, 266);   // ARTIST 0x823F8430

    lrBlendParameters.factor[5] = 0.0f;   // stfs flt_82001CC0, 0x40(r29)

    m_blendJob.SetData(&lrBlendParameters,
                       sizeof(rw::graphics::postfx::TintBlendParameters));   // X360: 128

    CgsSystem::JobManager()->AddJobs(&m_blendJob, 1);

    m_processTint = true;
}

#undef CGS_ARTIST_FILE
