#include "GameSource/Graphics/BrnRendererMemory.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"               // GetVector4_Zero / GetVector4_One
#include "rw/math/vpu/vector4_operation.h"                           // operator*=
#include <xgraphics.h>
#include "GameShared/GameClasses/Graphics/CgsRenderTarget.h"
#include "GameSource/Graphics/BrnAntiAliasTiling.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
#include "GameSource/Resource/BrnResourceAllocator.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"

// ARTIST 82F2423E has initial image value 1. Both native blits read this byte;
// the descriptive name records its role where no original symbol survived.
bool gBlitHalfPixelOffset82F2423E = true;

// DWARF BrnRendererMemory.cpp:52 / :53: file-scope NON-const uint32_t KU32_SHADOWMAPBUFFER0_WIDTH / _HEIGHT, printed
// without `extern` (internal linkage: static, which is also what lets the XDK reach both from one anchor, ARTIST
// 0x823F6DA4..0x823F6DC0). ARTIST holds them as initialised .data, 0x82F24240 = 0x500 (1280) and 0x82F24244 = 0x780
// (1920); CreateShadowmapBuffer loads both and divides the height by the section count with a runtime divwu
// (0x823F6DC4), where a const would fold to 640.
static u32 KU32_SHADOWMAPBUFFER0_WIDTH  = 1280u;
static u32 KU32_SHADOWMAPBUFFER0_HEIGHT = 1920u;

namespace
{

    const u32 KU_COLOUR_SURFACE_BUFFER_FORMAT  = 0x18280186u;
    const u32 KU_COLOUR_SURFACE_TEXTURE_FORMAT = 0x18280106u;

    const u32 KU_SHADOW_MAP_NUM_CASCADES     = 3u;

    const u32 KU_DEPTH_SURFACE_FORMAT = 0x2D200196u;

    const u32 KU_WORK_BUFFER_WIDTH            = 320u;
    const u32 KU_WORK_BUFFER_HEIGHT           = 180u;
    const u32 KU_BLOOM_BUFFER_WIDTH           = 320u;
    const u32 KU_BLOOM_BUFFER_HEIGHT          = 180u;

    const u32 KU_DEPTH_OF_FIELD_BUFFER_WIDTH  = 320u;
    const u32 KU_DEPTH_OF_FIELD_BUFFER_HEIGHT = 180u;

    const u32 KU_ENV_MAP_FACE_SIZE            = 128u;
    const u32 KU_ENV_MAP_TEXTURE_TYPE_CUBE    = 3u;
    const s32 KI_ENV_MAP_MULTISAMPLE_FORMAT   = 2;

    const u32 KU_ENV_MAP_DEPTH_FORMAT         = 0x1A220197u;

    const u32 KU_ENV_MAP_DEPTH_BASE_EDRAM_TILES = 64u;
    const u32 KU_SUN_CORONA_BUFFER_EXTENT     = 1u;

    const u32 KU_EDRAM_PARTICLE_ROW_ALIGNMENT = 32u;
}

namespace
{
// ARTIST 8203DAA8, 340 bytes, unchanged native shader data.
const u32 kaDepthBlitVertexProgram[] =
{
    0x102A1101u, 0x000000DCu, 0x00000078u, 0x00000000u, 0x00000024u, 0x00000000u, 0x000000A4u, 0x00000000u,
    0x00000000u, 0x0000007Cu, 0x0000001Cu, 0x00000070u, 0xFFFE0300u, 0x00000002u, 0x0000001Cu, 0x00000008u,
    0x00000069u, 0x00000044u, 0x00020000u, 0x00010000u, 0x00000050u, 0x00000000u, 0x00000060u, 0x00020001u,
    0x00010000u, 0x00000050u, 0x00000000u, 0x674F6666u, 0x73657458u, 0x595A00ABu, 0x00010003u, 0x00010004u,
    0x00010000u, 0x00000000u, 0x67526967u, 0x68745570u, 0x0076735Fu, 0x335F3000u, 0x322E302Eu, 0x36353334u,
    0x2E3100ABu, 0x00000000u, 0x00000078u, 0x00010000u, 0x00000000u, 0x00000000u, 0x00000821u, 0x00000001u,
    0x00000002u, 0x00000001u, 0x00000290u, 0x00000003u, 0x00005007u, 0x00003050u, 0x00001008u, 0x10011003u,
    0x00001200u, 0xC2000000u, 0x00003004u, 0x00001200u, 0xC4000000u, 0x10092007u, 0x00002200u, 0x00000000u,
    0x05F80000u, 0x00000E47u, 0x00000000u, 0x14C8C03Eu, 0x000000C6u, 0xC2000000u, 0xC801803Eu, 0x00B26E6Cu,
    0x91000100u, 0xC802803Eu, 0x00B2B3B1u, 0x91000100u, 0x05F80000u, 0x00000FC8u, 0x00000000u, 0xC8038000u,
    0x00B0B000u, 0xE2000000u, 0x00000000u, 0x00000000u, 0x00000000u,
};

// ARTIST 8203DC00, 236 bytes, unchanged native shader data.
const u32 kaDepthBlitPixelProgram[] =
{
    0x102A1100u, 0x000000B0u, 0x0000003Cu, 0x00000000u, 0x00000024u, 0x00000000u, 0x0000008Cu, 0x00000000u,
    0x00000000u, 0x00000064u, 0x0000001Cu, 0x00000057u, 0xFFFF0300u, 0x00000001u, 0x0000001Cu, 0x00000008u,
    0x00000050u, 0x00000030u, 0x00030000u, 0x00010000u, 0x00000040u, 0x00000000u, 0x44696666u, 0x75736553u,
    0x616D706Cu, 0x657200ABu, 0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u, 0x70735F33u, 0x5F300032u,
    0x2E302E36u, 0x3533342Eu, 0x3100ABABu, 0x00000000u, 0x0000003Cu, 0x18000000u, 0x00000004u, 0x00000000u,
    0x00000821u, 0x00010001u, 0x00000011u, 0x00003050u, 0x00000000u, 0x3001C400u, 0x22000009u, 0x10080001u,
    0x1F1FFFF8u, 0x00004000u, 0x2010C000u, 0x0100006Cu, 0xE2000080u, 0x1610803Du, 0x0000006Cu, 0xE2000000u,
    0x00000000u, 0x00000000u, 0x00000000u,
};

// ARTIST 8203DCF0, 400 bytes, unchanged native shader data.
const u32 kaCompositeBlitVertexProgram[] =
{
    0x102A1101u, 0x00000118u, 0x00000078u, 0x00000000u, 0x00000024u, 0x00000000u, 0x000000E0u, 0x00000000u,
    0x00000000u, 0x000000B8u, 0x0000001Cu, 0x000000ADu, 0xFFFE0300u, 0x00000004u, 0x0000001Cu, 0x00000008u,
    0x000000A6u, 0x0000006Cu, 0x00020000u, 0x00010000u, 0x00000078u, 0x00000000u, 0x00000088u, 0x00020001u,
    0x00010000u, 0x00000078u, 0x00000000u, 0x00000091u, 0x00020002u, 0x00010000u, 0x00000078u, 0x00000000u,
    0x0000009Cu, 0x00020003u, 0x00010000u, 0x00000078u, 0x00000000u, 0x674F6666u, 0x73657458u, 0x595A00ABu,
    0x00010003u, 0x00010004u, 0x00010000u, 0x00000000u, 0x67526967u, 0x68745570u, 0x00675556u, 0x4F666673u,
    0x65747300u, 0x67555653u, 0x63616C65u, 0x73007673u, 0x5F335F30u, 0x00322E30u, 0x2E363533u, 0x342E3100u,
    0x00000000u, 0x00000078u, 0x00010000u, 0x00000000u, 0x00000000u, 0x00001021u, 0x00000001u, 0x00000002u,
    0x00000001u, 0x00000290u, 0x00000003u, 0x00005007u, 0x0000F050u, 0x00001008u, 0x10011003u, 0x00001200u,
    0xC2000000u, 0x00003004u, 0x00001200u, 0xC4000000u, 0x10092007u, 0x00002200u, 0x00000000u, 0x05F80000u,
    0x00000E47u, 0x00000000u, 0x14C8C03Eu, 0x000000C6u, 0xC2000000u, 0xC801803Eu, 0x00B26E6Cu, 0x91000100u,
    0xC802803Eu, 0x00B2B3B1u, 0x91000100u, 0x05F80000u, 0x00000FC8u, 0x00000000u, 0xC80F8000u, 0x00A00000u,
    0x8B000302u, 0x00000000u, 0x00000000u, 0x00000000u,
};

// ARTIST 8203DE80, 508 bytes, unchanged native shader data.
const u32 kaCompositeBlitPixelProgram[] =
{
    0x102A1100u, 0x0000012Cu, 0x000000D0u, 0x00000000u, 0x00000024u, 0x000000E0u, 0x00000108u, 0x00000000u,
    0x00000000u, 0x000000B8u, 0x0000001Cu, 0x000000ABu, 0xFFFF0300u, 0x00000003u, 0x0000001Cu, 0x00000008u,
    0x000000A4u, 0x00000058u, 0x00030000u, 0x00010000u, 0x00000064u, 0x00000000u, 0x00000074u, 0x00030001u,
    0x00010000u, 0x00000064u, 0x00000000u, 0x00000083u, 0x00020000u, 0x00010000u, 0x00000094u, 0x00000000u,
    0x42617365u, 0x53616D70u, 0x6C657200u, 0x0004000Cu, 0x00010001u, 0x00010000u, 0x00000000u, 0x4F766572u,
    0x6C617953u, 0x616D706Cu, 0x65720067u, 0x5175696Eu, 0x63756E78u, 0x4F666673u, 0x65747300u, 0x00010003u,
    0x00010004u, 0x00010000u, 0x00000000u, 0x70735F33u, 0x5F300032u, 0x2E302E36u, 0x3533342Eu, 0x3100ABABu,
    0x00000000u, 0x00000001u, 0x00000000u, 0x00000000u, 0x00000014u, 0x01FC0010u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000040u, 0x00000090u, 0x10000200u, 0x00000004u, 0x00000000u, 0x00001021u,
    0x00010001u, 0x00000001u, 0x0000F050u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3F000000u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x6002C400u, 0x12000950u, 0x00003008u, 0x00002200u,
    0x00000000u, 0xC8030001u, 0x00B0B000u, 0xA0000000u, 0xC80C0001u, 0x02ACAC00u, 0xA0000000u, 0xB8180001u,
    0x1F1FF688u, 0x00004000u, 0xB8082021u, 0x1F1FFE88u, 0x00004000u, 0x10081021u, 0x1F1FFE88u, 0x00004000u,
    0xC8070001u, 0x00C0C000u, 0xE0020100u, 0xC8070001u, 0x00C06C00u, 0xA101FF00u, 0xC8070000u, 0x00C0C000u,
    0xE0010000u, 0xC88FC000u, 0x04C01BC0u, 0xEB010000u, 0x00000000u, 0x00000000u, 0x00000000u,
};
}

namespace BrnGraphics
{
    // X360 unk_8203E080: multisample format 1, the screen split into two horizontal bands.
    extern const AntiAliasTilingPlan KMSAA_TILING_PLAN =
    {
        1, 2, { { 0, 0, 1280, 384 }, { 0, 384, 1280, 720 } }
    };

    // X360 unk_8203E0C8: no multisampling, one full-screen tile.
    // The rectangles past mu32NumTiles are zero in the image, up to 0x8203E110.
    extern const AntiAliasTilingPlan KNO_MSAA_TILING_PLAN =
    {
        0, 1, { { 0, 0, 1280, 720 } }
    };
}

// ARTIST823FCA38. Device parameters are passed by value using the original
// seven GPR doublewords,44stack bytes, allocatorSP+8C and boolSP+97.
void BrnRendererMemory::Construct(renderengine::Device::Parameters lRenderTargetParameters,
    rw::IResourceAllocator* lpAllocator, bool lbEnableMSAA)
{
    uint32_t i;                                                                         // DWARF :173
    uint32_t luDeviceWidth = lRenderTargetParameters.GetFrontBufferWidth();             // DWARF :174
    uint32_t luDeviceHeight = lRenderTargetParameters.GetFrontBufferHeight();           // DWARF :175

    mu8TileIndex = 0;
    muTileCompressionAddress = 0;
    mu8ZCullIndex = 0;
    muZCullAddress = 0;
    mu32ScreenWidth = luDeviceWidth;
    mu32ScreenHeight = luDeviceHeight;
    for (i = 0; i < E_RENDER_TARGET_COUNT; ++i)
    {
        mapRenderTarget[i] = 0;
    }

    CreateAntiAliasBuffer(lpAllocator, lbEnableMSAA);
    CreateDownSampleBuffer(lpAllocator);
    CreateShadowmapBuffer(lpAllocator);
    CreateBloomBuffer(lpAllocator);
    CreateDepthOfFieldBuffer(lpAllocator);
    CreateWorkBuffer(lpAllocator);
    CreateEnvmapBuffer(lpAllocator);
    CreateParticleBuffer(lpAllocator);
    CreateSunCoronaBuffer(lpAllocator);
    CreateBackBuffer(lpAllocator, luDeviceWidth, luDeviceHeight);

    {
        renderengine::ProgramBufferParameters lVertexProgramBufferParams;   // DWARF :232
        lVertexProgramBufferParams.SetType(0);
        lVertexProgramBufferParams.SetBuffer(kaDepthBlitVertexProgram);
        lVertexProgramBufferParams.SetSize(sizeof(kaDepthBlitVertexProgram));
        rw::ResourceDescriptor lVertexProgramResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVertexProgramBufferParams);
        rw::Resource lVertexProgramResource = lpAllocator->Allocate(lVertexProgramResDesc, 0);
        mpDepthBlitVertexProgramBuffer = renderengine::ProgramBuffer::Initialize(&lVertexProgramResource, &lVertexProgramBufferParams);
    }
    {
        renderengine::ProgramBufferParameters lPixelProgramBufferParams;   // DWARF :243
        lPixelProgramBufferParams.SetType(1);
        lPixelProgramBufferParams.SetBuffer(kaDepthBlitPixelProgram);
        lPixelProgramBufferParams.SetSize(sizeof(kaDepthBlitPixelProgram));
        rw::ResourceDescriptor lPixelProgramResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPixelProgramBufferParams);
        rw::Resource lPixelProgramResource = lpAllocator->Allocate(lPixelProgramResDesc, 0);
        mpDepthBlitPixelProgramBuffer = renderengine::ProgramBuffer::Initialize(&lPixelProgramResource, &lPixelProgramBufferParams);
    }
    {
        renderengine::ProgramBufferParameters lVertexProgramBufferParams;   // DWARF :262
        lVertexProgramBufferParams.SetType(0);
        lVertexProgramBufferParams.SetBuffer(kaCompositeBlitVertexProgram);
        lVertexProgramBufferParams.SetSize(sizeof(kaCompositeBlitVertexProgram));
        rw::ResourceDescriptor lVertexProgramResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lVertexProgramBufferParams);
        rw::Resource lVertexProgramResource = lpAllocator->Allocate(lVertexProgramResDesc, 0);
        mpCompositeBlitVertexProgramBuffer = renderengine::ProgramBuffer::Initialize(&lVertexProgramResource, &lVertexProgramBufferParams);
    }
    {
        renderengine::ProgramBufferParameters lPixelProgramBufferParams;   // DWARF :273
        lPixelProgramBufferParams.SetType(1);
        lPixelProgramBufferParams.SetBuffer(kaCompositeBlitPixelProgram);
        lPixelProgramBufferParams.SetSize(sizeof(kaCompositeBlitPixelProgram));
        rw::ResourceDescriptor lPixelProgramResDesc = renderengine::ProgramBuffer::GetResourceDescriptor(lPixelProgramBufferParams);
        rw::Resource lPixelProgramResource = lpAllocator->Allocate(lPixelProgramResDesc, 0);
        mpCompositeBlitPixelProgramBuffer = renderengine::ProgramBuffer::Initialize(&lPixelProgramResource, &lPixelProgramBufferParams);
    }

    renderengine::TextureState::Parameters lBlitTextureStateParams;                     // DWARF :291
    mBlitTextureStateResource = BrnResource::GetGraphicsAllocator()->Allocate(
        renderengine::TextureState::GetResourceDescriptor(lBlitTextureStateParams), 0);
    mpBlitTextureState = 0;
}

void BrnRendererMemory::CreateShadowmapBuffer(rw::IResourceAllocator* lpAllocator)
{
    const u32 luShadowMapWidth  = KU32_SHADOWMAPBUFFER0_WIDTH;                                    // DWARF :618
    const u32 luShadowMapHeight = KU32_SHADOWMAPBUFFER0_HEIGHT / KU_SHADOW_MAP_NUM_CASCADES;      // DWARF :619

    CgsRenderTarget* lpShadowMap = new CgsRenderTarget();
    mapRenderTarget[E_RENDER_TARGET_SHADOW_MAP_0] = lpShadowMap;

    lpShadowMap->ClearColourTargetInUse();

    // Statement order as ARTIST's stores run (0x823F6E10..0x823F6E2C: width +4, height +8, sections +0x14,
    // multisample +0x10, mip count +0xC); DWARF's PS3 call list orders the setters differently (73.5 in that order).
    lpShadowMap->SetDimensions(luShadowMapWidth, luShadowMapHeight);
    lpShadowMap->SetNumSections(static_cast<u8>(KU_SHADOW_MAP_NUM_CASCADES));
    lpShadowMap->SetMultisampleFormat(0);
    lpShadowMap->SetNumMipMaps(1);
    lpShadowMap->SetUseDepthStencilAsTexture(true);

    lpShadowMap->SetDepthTargetInUse(true);
    lpShadowMap->SetDepthTargetBufferFormat(KU_DEPTH_SURFACE_FORMAT);
    lpShadowMap->SetDepthTargetTextureFormat(KU_DEPTH_SURFACE_FORMAT);
    lpShadowMap->SetDepthTargetBaseEDRAM(0);

    lpShadowMap->SetDepthTargetTileIndex(0);

    lpShadowMap->Construct(lpAllocator);
}

void BrnRendererMemory::CreateBackBuffer(rw::IResourceAllocator* lpAllocator, u32 luWidth, u32 luHeight)
{
    CgsRenderTarget* lpBackBuffer = new CgsRenderTarget();

    lpBackBuffer->ClearColourTargetInUse();

    lpBackBuffer->SetDimensions(luWidth, luHeight);
    lpBackBuffer->SetUseDepthStencilAsTexture(false);
    lpBackBuffer->SetNumMipMaps(1);
    lpBackBuffer->SetColourTargetInUse(0, true);
    lpBackBuffer->SetDepthTargetInUse(false);
    lpBackBuffer->SetColourFilterMode(0, 1);
    lpBackBuffer->SetMultisampleFormat(0);
    lpBackBuffer->SetColourTargetUseDevice(0, true);
    lpBackBuffer->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpBackBuffer->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_TEXTURE_FORMAT);
    lpBackBuffer->SetColourTargetBaseEDRAM(0, 0);

    lpBackBuffer->Construct(lpAllocator);

    if (GetDownSampleBuffer() == NULL)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("GetDownSampleBuffer() != NULL",
            CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererMemory.cpp", 856));
        CgsDev::Assert::EndAssert();
    }

    rw::graphics::postfx::RenderTarget* lpBackBufferTarget = lpBackBuffer->GetRenderTarget();
    rw::graphics::postfx::RenderTarget* lpDownSampleTarget =
        GetDownSampleBuffer()->GetRenderTarget();
    typedef rw::graphics::postfx::RenderTarget NativeRenderTarget;
    typedef rw::graphics::postfx::Target NativeTarget;
    CGS_STATIC_ASSERT((offsetof(NativeRenderTarget, maColourTargets) +
        offsetof(NativeTarget, mpTextureState) == 0x2C), "ARTIST shared colour sampler");
    CGS_STATIC_ASSERT((offsetof(NativeRenderTarget, mpSection0State) == 0x1C), "ARTIST section-zero state");

    // ARTIST823F7064..7080 aliases the down-sample colour sampling state.
    // This is a Target member, not a fifth entry in a section-state array.
    lpBackBufferTarget->maColourTargets[0].mpTextureState =
        lpDownSampleTarget->maColourTargets[0].mpTextureState;
    lpBackBufferTarget->mpSection0State = const_cast<renderengine::RenderTargetState*>(
        renderengine::Device::GetDefaultRenderTargetState());

    mapRenderTarget[E_RENDER_TARGET_BACK_BUFFER] = lpBackBuffer;
}

CgsRenderTarget* BrnRendererMemory::GetShadowMapBuffer(s32 liIndex)
{
    // ARTIST 0x823F492C/0x823F4934 test both bounds signed (cmpwi 0 ; cmpwi 4), the assert text.
    if (!(liIndex >= 0 && liIndex < 4))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("liIndex >=0 && liIndex<4",
            CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\Graphics/BrnRendererMemory.h", 359));
        CgsDev::Assert::EndAssert();
    }
    return mapRenderTarget[liIndex + 1];
}

void BrnRendererMemory::CreateAntiAliasBuffer(rw::IResourceAllocator* lpAllocator, bool lbEnableMSAA)
{

    CgsRenderTarget* lpAntiAlias = new CgsRenderTarget();
    mapRenderTarget[E_RENDER_TARGET_ANTI_ALIAS] = lpAntiAlias;

    lpAntiAlias->ClearColourTargetInUse();

    lpAntiAlias->SetDimensions(mu32ScreenWidth, mu32ScreenHeight);
    lpAntiAlias->SetNumMipMaps(1);

    lpAntiAlias->SetColourTargetInUse(0, true);
    lpAntiAlias->SetDepthTargetInUse(true);

    const BrnGraphics::AntiAliasTilingPlan& lrPlan = lbEnableMSAA ? BrnGraphics::KMSAA_TILING_PLAN : BrnGraphics::KNO_MSAA_TILING_PLAN;
    lpAntiAlias->SetUseDepthStencilAsTexture(false);

    lpAntiAlias->SetColourTargetBaseEDRAM(0, 0);
    lpAntiAlias->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpAntiAlias->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_TEXTURE_FORMAT);

    lpAntiAlias->SetMultisampleFormat(lrPlan.mn32MultiSampleFormat);
    lpAntiAlias->SetDepthTargetBufferFormat(KU_DEPTH_SURFACE_FORMAT);
    lpAntiAlias->SetDepthTargetTextureFormat(KU_DEPTH_SURFACE_FORMAT);

    // ARTIST 0x823F6C14..0x823F6C70 is XGSurfaceSize inlined on the first tile's extent.
    lpAntiAlias->SetDepthTargetBaseEDRAM(XGSurfaceSize(lrPlan.maTile[0].x2, lrPlan.maTile[0].y2, D3DFMT_LIN_A8R8G8B8,
        static_cast<D3DMULTISAMPLE_TYPE>(lrPlan.mn32MultiSampleFormat)));

    lpAntiAlias->Construct(lpAllocator);
}

void BrnRendererMemory::CreateDownSampleBuffer(rw::IResourceAllocator* lpAllocator)
{
    CgsRenderTarget* lpDownSample = new CgsRenderTarget();

    lpDownSample->ClearColourTargetInUse();

    // Statement order as ARTIST's stores run (0x823F6ED4..0x823F6F40: width, mip count, height, colour in use +0x1C,
    // filter +0x18, depth as texture +0x15, depth in use +0xDC, multisample +0x10, colour formats, depth formats).
    lpDownSample->SetDimensions(mu32ScreenWidth, mu32ScreenHeight);
    lpDownSample->SetNumMipMaps(1);

    lpDownSample->SetColourTargetInUse(0, true);
    lpDownSample->SetColourFilterMode(0, 1);

    lpDownSample->SetUseDepthStencilAsTexture(true);
    lpDownSample->SetDepthTargetInUse(true);

    const u32 luDepthTargetEDRAMBase = XGSurfaceSize(
        mu32ScreenWidth, mu32ScreenHeight, D3DFMT_LIN_A8R8G8B8, D3DMULTISAMPLE_NONE);
    lpDownSample->SetMultisampleFormat(D3DMULTISAMPLE_NONE);

    lpDownSample->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpDownSample->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_TEXTURE_FORMAT);
    lpDownSample->SetColourTargetBaseEDRAM(0, 0);

    lpDownSample->SetDepthTargetBufferFormat(KU_DEPTH_SURFACE_FORMAT);
    lpDownSample->SetDepthTargetTextureFormat(KU_DEPTH_SURFACE_FORMAT);

    lpDownSample->SetDepthTargetBaseEDRAM(luDepthTargetEDRAMBase);

    lpDownSample->Construct(lpAllocator);

    mapRenderTarget[E_RENDER_TARGET_DOWN_SAMPLE] = lpDownSample;
}

void BrnRendererMemory::CreateWorkBuffer(rw::IResourceAllocator* lpAllocator)
{
    CgsRenderTarget* lpWorkBuffer = new CgsRenderTarget();

    lpWorkBuffer->ClearColourTargetInUse();

    // Same store order as CreateBloomBuffer (ARTIST @0x823F71A4 / @0x823F725C).
    lpWorkBuffer->SetUseDepthStencilAsTexture(false);
    lpWorkBuffer->SetDimensions(KU_WORK_BUFFER_WIDTH, KU_WORK_BUFFER_HEIGHT);
    lpWorkBuffer->SetNumMipMaps(1);
    lpWorkBuffer->SetColourTargetInUse(0, true);
    lpWorkBuffer->SetDepthTargetInUse(false);
    lpWorkBuffer->SetMultisampleFormat(0);
    lpWorkBuffer->SetColourTargetBaseEDRAM(0, 0);
    lpWorkBuffer->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpWorkBuffer->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);

    lpWorkBuffer->Construct(lpAllocator);

    mapRenderTarget[E_RENDER_TARGET_WORK] = lpWorkBuffer;
}

void BrnRendererMemory::CreateEnvmapBuffer(rw::IResourceAllocator* lpAllocator)
{
    mapRenderTarget[E_RENDER_TARGET_ENV_MAP] = new CgsRenderTarget();
    GetEnvMapBuffer()->ClearColourTargetInUse();
    GetEnvMapBuffer()->SetDimensions(KU_ENV_MAP_FACE_SIZE, KU_ENV_MAP_FACE_SIZE);
    GetEnvMapBuffer()->SetNumMipMaps(1);
    GetEnvMapBuffer()->SetUseDepthStencilAsTexture(true);
    GetEnvMapBuffer()->SetColourTargetInUse(0, true);
    GetEnvMapBuffer()->SetDepthTargetInUse(true);
    GetEnvMapBuffer()->SetTextureType(0, renderengine::Texture::TYPE_CUBE);
    GetEnvMapBuffer()->SetMultisampleFormat(KI_ENV_MAP_MULTISAMPLE_FORMAT);
    GetEnvMapBuffer()->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    GetEnvMapBuffer()->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_TEXTURE_FORMAT);
    GetEnvMapBuffer()->SetColourTargetBaseEDRAM(0, 0);
    GetEnvMapBuffer()->SetDepthTargetBufferFormat(KU_ENV_MAP_DEPTH_FORMAT);
    GetEnvMapBuffer()->SetDepthTargetTextureFormat(KU_ENV_MAP_DEPTH_FORMAT);
    GetEnvMapBuffer()->SetDepthTargetBaseEDRAM(KU_ENV_MAP_DEPTH_BASE_EDRAM_TILES);
    GetEnvMapBuffer()->Construct(lpAllocator);
}

void BrnRendererMemory::CreateBloomBuffer(rw::IResourceAllocator* lpAllocator)
{
    CgsRenderTarget* lpBloom = new CgsRenderTarget();

    lpBloom->ClearColourTargetInUse();

    // Statement order follows ARTIST's store order (identical in CreateBloomBuffer @0x823F70EC,
    // CreateWorkBuffer @0x823F71A4 and CreateDepthOfFieldBuffer @0x823F725C): +0x15, the
    // dimensions and mip count, the colour section, +0xDC, +0x10, then the EDRAM base and formats.
    lpBloom->SetUseDepthStencilAsTexture(false);
    lpBloom->SetDimensions(KU_BLOOM_BUFFER_WIDTH, KU_BLOOM_BUFFER_HEIGHT);
    lpBloom->SetNumMipMaps(1);
    lpBloom->SetColourTargetInUse(0, true);
    lpBloom->SetDepthTargetInUse(false);
    lpBloom->SetMultisampleFormat(0);
    lpBloom->SetColourTargetBaseEDRAM(0, 0);
    lpBloom->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpBloom->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);

    lpBloom->Construct(lpAllocator);

    mapRenderTarget[E_RENDER_TARGET_BLOOM] = lpBloom;
}

void BrnRendererMemory::CreateDepthOfFieldBuffer(rw::IResourceAllocator* lpAllocator)
{
    CgsRenderTarget* lpDepthOfField = new CgsRenderTarget();

    lpDepthOfField->ClearColourTargetInUse();

    // Same store order as CreateBloomBuffer (ARTIST @0x823F71A4 / @0x823F725C).
    lpDepthOfField->SetUseDepthStencilAsTexture(false);
    lpDepthOfField->SetDimensions(KU_DEPTH_OF_FIELD_BUFFER_WIDTH, KU_DEPTH_OF_FIELD_BUFFER_HEIGHT);
    lpDepthOfField->SetNumMipMaps(1);
    lpDepthOfField->SetColourTargetInUse(0, true);
    lpDepthOfField->SetDepthTargetInUse(false);
    lpDepthOfField->SetMultisampleFormat(0);
    lpDepthOfField->SetColourTargetBaseEDRAM(0, 0);
    lpDepthOfField->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpDepthOfField->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);

    lpDepthOfField->Construct(lpAllocator);

    mapRenderTarget[E_RENDER_TARGET_DEPTH_OF_FIELD] = lpDepthOfField;
}

void BrnRendererMemory::CreateParticleBuffer(rw::IResourceAllocator* lpAllocator)
{
    CgsRenderTarget* lpParticle = new CgsRenderTarget();

    // DWARF :1046 / :1047. ARTIST aligns the height to 32 rows (0x823F730C..0x823F7314) and sizes the surface
    // (0x823F72F0..0x823F7334) before the colour clear; the stores run in ARTIST's order (0x823F7354..).
    u32 luBufferWidth = mu32ScreenWidth / 2u;
    u32 luBufferHeight = mu32ScreenHeight / 2u;
    const u32 luDepthTargetEDRAMBase = XGNextMultiple(luBufferWidth, GPU_EDRAM_TILE_WIDTH_IN_FRAGMENTS) *
        ((luBufferHeight + KU_EDRAM_PARTICLE_ROW_ALIGNMENT - 1) & ~(KU_EDRAM_PARTICLE_ROW_ALIGNMENT - 1)) * 4 / GPU_EDRAM_TILE_SIZE;

    lpParticle->ClearColourTargetInUse();

    lpParticle->SetDimensions(luBufferWidth, luBufferHeight);
    lpParticle->SetNumMipMaps(1);

    lpParticle->SetUseDepthStencilAsTexture(true);

    lpParticle->SetColourTargetInUse(0, true);
    lpParticle->SetDepthTargetInUse(true);

    lpParticle->SetMultisampleFormat(0);

    lpParticle->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpParticle->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_TEXTURE_FORMAT);
    lpParticle->SetColourTargetBaseEDRAM(0, 0);

    lpParticle->SetDepthTargetBaseEDRAM(luDepthTargetEDRAMBase);
    lpParticle->SetDepthTargetBufferFormat(KU_DEPTH_SURFACE_FORMAT);
    lpParticle->SetDepthTargetTextureFormat(KU_DEPTH_SURFACE_FORMAT);

    lpParticle->Construct(lpAllocator);

    mapRenderTarget[E_RENDER_TARGET_PARTICLE] = lpParticle;
}

void BrnRendererMemory::CreateSunCoronaBuffer(rw::IResourceAllocator* lpAllocator)
{
    CgsRenderTarget* lpSunCorona = new CgsRenderTarget();

    lpSunCorona->ClearColourTargetInUse();

    // Statement order follows ARTIST's store order (0x823F7424..0x823F7458): +0x15, the
    // dimensions and mip count, the colour section, +0xDC, +0x10, the formats, then the EDRAM base.
    lpSunCorona->SetUseDepthStencilAsTexture(false);
    lpSunCorona->SetDimensions(KU_SUN_CORONA_BUFFER_EXTENT, KU_SUN_CORONA_BUFFER_EXTENT);
    lpSunCorona->SetNumMipMaps(1);
    lpSunCorona->SetColourTargetInUse(0, true);
    lpSunCorona->SetDepthTargetInUse(false);
    lpSunCorona->SetMultisampleFormat(0);
    lpSunCorona->SetColourTargetBufferFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpSunCorona->SetColourTargetTextureFormat(0, KU_COLOUR_SURFACE_BUFFER_FORMAT);
    lpSunCorona->SetColourTargetBaseEDRAM(0, 0);

    lpSunCorona->Construct(lpAllocator);

    mapRenderTarget[E_RENDER_TARGET_SUN_CORONA] = lpSunCorona;
}

// ARTIST 82406A68. The two quincunx booleans are not read by this X360 body.
void BrnRendererMemory::BlitComposite(CgsGraphics::Im2d& lIm2d,
    CgsRenderTarget* lpInSourceRenderTargetBase, CgsRenderTarget* lpInSourceRenderTargetOverlay, bool, bool)
{
    rw::graphics::postfx::RenderTarget* lpSourceRenderTargetBase = lpInSourceRenderTargetBase->GetRenderTarget();        // DWARF :1296
    rw::graphics::postfx::RenderTarget* lpSourceRenderTargetOverlay = lpInSourceRenderTargetOverlay->GetRenderTarget();  // DWARF :1297
    CgsGraphics::Im2dTransform lTransform;                                                      // DWARF :1301
    lTransform = CgsGraphics::Im2dTransform::GetDefault();
    const renderengine::TextureState* const lpSourceTextureStateBase =
        lpSourceRenderTargetBase->maColourTargets[0].mpTextureState;                            // DWARF :1305
    const renderengine::TextureState* const lpSourceTextureStateOverlay =
        lpSourceRenderTargetOverlay->maColourTargets[0].mpTextureState;                         // DWARF :1306
    lIm2d.BeginRendering();
    lIm2d.SetTransform(lTransform);
    lIm2d.SetState(lpSourceTextureStateBase, 0);
    lIm2d.SetState(lpSourceTextureStateOverlay, 1);
    lIm2d.SetState(mpCompositeBlitVertexProgramBuffer, mpCompositeBlitPixelProgramBuffer);

    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];                                  // DWARF :1346
    lVertexList[0].mv2Pos.Set(0.0f, 0.0f);
    lVertexList[1].mv2Pos.Set(0.0f, 1.0f);
    lVertexList[2].mv2Pos.Set(1.0f, 0.0f);
    lVertexList[3].mv2Pos.Set(1.0f, 1.0f);
    lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
    lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
    lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
    lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);

    rw::math::vpu::Vector4 lUVOffsets = rw::math::vpu::GetVector4_Zero();                       // DWARF :1359
    rw::math::vpu::Vector4 lUVScales = rw::math::vpu::GetVector4_One();                         // DWARF :1360
    if (gBlitHalfPixelOffset82F2423E)
    {
        // X360 only: one offset vector per target, inserted lane by lane (0x82406C14..0x82406D00).
        const rw::math::vpu::Vector4 lHalfPixelOffsetBase = lpSourceRenderTargetBase->GetHalfPixelOffset();
        const rw::math::vpu::Vector4 lHalfPixelOffsetOverlay = lpSourceRenderTargetOverlay->GetHalfPixelOffset();
        lUVOffsets.SetX(lHalfPixelOffsetBase.GetX());
        lUVOffsets.SetY(lHalfPixelOffsetBase.GetY());
        lUVOffsets.SetZ(lHalfPixelOffsetOverlay.GetX());
        lUVOffsets.SetW(lHalfPixelOffsetOverlay.GetY());
    }

    renderengine::ProgramVariableHandle lUVOffsetsHandle;                                       // DWARF :1391
    renderengine::ProgramBuffer::GetVariableHandleByName(mpCompositeBlitVertexProgramBuffer,
        reinterpret_cast<const u8*>("gUVOffsets"), &lUVOffsetsHandle);
    renderengine::ProgramVariableHandle lUVScaleHandle;                                         // DWARF :1394
    renderengine::ProgramBuffer::GetVariableHandleByName(mpCompositeBlitVertexProgramBuffer,
        reinterpret_cast<const u8*>("gUVScales"), &lUVScaleHandle);
    renderengine::FloatShaderStateIterator lShaderStateIterator;                                // DWARF :1398
    renderengine::Device::BeginShaderStates(lUVOffsetsHandle, lShaderStateIterator);
    lShaderStateIterator.Write(lUVOffsets);
    ++lShaderStateIterator.m_dest;
    renderengine::Device::BeginShaderStates(lUVScaleHandle, lShaderStateIterator);
    lShaderStateIterator.Write(lUVScales);
    ++lShaderStateIterator.m_dest;

    rw::math::vpu::Vector4 lQuincunxOffsets(0.166f, -0.166f, 0.0f, 0.0f);                       // DWARF :1431; 0x820479C8 / 0x820479C4
    rw::math::vpu::Vector4 lTexelSize(1.0f / static_cast<f32>(lpSourceRenderTargetBase->muWidth),
        1.0f / static_cast<f32>(lpSourceRenderTargetBase->muHeight), 0.0f, 0.0f);               // DWARF :1440
    lTexelSize.SetZ(lTexelSize.GetX());
    lTexelSize.SetW(lTexelSize.GetY());
    lQuincunxOffsets *= lTexelSize;
    renderengine::ProgramVariableHandle lQuincunxOffsetsHandle;                                 // DWARF :1446
    renderengine::ProgramBuffer::GetVariableHandleByName(mpCompositeBlitPixelProgramBuffer,
        reinterpret_cast<const u8*>("gQuincunxOffsets"), &lQuincunxOffsetsHandle);
    renderengine::Device::BeginShaderStates(lQuincunxOffsetsHandle, lShaderStateIterator);
    lShaderStateIterator.Write(lQuincunxOffsets);

    const renderengine::RGBA8 lWhite(255, 255, 255, 255);                                       // DWARF :1460
    lVertexList[0].mv4Colour = lWhite;
    lVertexList[1].mv4Colour = lWhite;
    lVertexList[2].mv4Colour = lWhite;
    lVertexList[3].mv4Colour = lWhite;
    lIm2d.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList, 4);
    lIm2d.EndRendering();
    shadow::Device::ResetShadowing();
}

// ARTIST 82406EA8. Reinitializes the shared blit sampler for the live depth texture.
void BrnRendererMemory::BlitDepth(CgsGraphics::Im2d& lIm2d, CgsRenderTarget* lpInSourceRenderTarget)
{
    rw::graphics::postfx::RenderTarget* lpSourceRenderTarget = lpInSourceRenderTarget->GetRenderTarget();  // DWARF :1485
    D3DDevice_SetShaderGPRAllocation(::gpD3DDevice, 0, 64, 64);

    CgsGraphics::Im2dTransform lTransform;                                                      // DWARF :1498
    lTransform = CgsGraphics::Im2dTransform::GetDefault();
    lIm2d.BeginRendering();
    lIm2d.SetTransform(lTransform);
    {
        renderengine::TextureState::Parameters lBlitTextureStateParams;                         // DWARF :1506
        lBlitTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
        lBlitTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
        lBlitTextureStateParams.SetTexture(lpSourceRenderTarget->mDepthTarget.mpTexture);
        mpBlitTextureState = renderengine::TextureState::Initialize(mBlitTextureStateResource, lBlitTextureStateParams);
        lIm2d.SetState(mpBlitTextureState);
    }
    lIm2d.SetState(mpDepthBlitVertexProgramBuffer, mpDepthBlitPixelProgramBuffer);

    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];                                  // DWARF :1514
    lVertexList[0].mv2Pos.Set(0.0f, 0.0f);
    lVertexList[1].mv2Pos.Set(0.0f, 1.0f);
    lVertexList[2].mv2Pos.Set(1.0f, 1.0f);
    lVertexList[3].mv2Pos.Set(1.0f, 0.0f);
    {
        f32 lOffsetX = 0.0f;                                                                    // DWARF :1524 / :1525
        f32 lOffsetY = 0.0f;
        if (gBlitHalfPixelOffset82F2423E)
        {
            // X360 only: one offset vector, 0x82407080..0x824070F8 (DWARF's name for it in the post effect code).
            const rw::math::vpu::Vector4 lHalfPixelOffset4 = lpSourceRenderTarget->GetHalfPixelOffset();
            lOffsetX = lHalfPixelOffset4.GetX();
            lOffsetY = lHalfPixelOffset4.GetY();
        }
        lVertexList[0].mv2Tex0UV.Set(lOffsetX, lOffsetY);
        lVertexList[1].mv2Tex0UV.Set(lOffsetX, lOffsetY + 1.0f);
        lVertexList[2].mv2Tex0UV.Set(lOffsetX + 1.0f, lOffsetY + 1.0f);
        lVertexList[3].mv2Tex0UV.Set(lOffsetX + 1.0f, lOffsetY);
    }
    lVertexList[0].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
    lVertexList[1].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
    lVertexList[2].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
    lVertexList[3].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
    lIm2d.Render(static_cast<renderengine::PrimitiveType>(D3DPT_RECTLIST), lVertexList, 3);
    lIm2d.EndRendering();
    D3DDevice_SetShaderGPRAllocation(::gpD3DDevice, 0, 0, 0);
    shadow::Device::ResetShadowing();
}
