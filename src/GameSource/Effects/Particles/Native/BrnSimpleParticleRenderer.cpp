#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include <xtl.h>
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
// ============================================================================
// GameSource/Effects/Particles/Native/BrnSimpleParticleRenderer.cpp
//
// BrnParticle::Native::BrnSimpleParticleRenderer::Construct  @0x82284518
// BrnParticle::Native::BrnSimpleParticleRenderer::Dispatch   @0x8228CA18
//
// ⭐ 2026-09-24 (FX-CRASHVFX): REWRITTEN to the DWARF shape (see the header). The previous body of
// Construct had the right three-template skeleton but two defects that the asm settles:
//   * its first slot was an `int` stored from the THIRD argument and returned a pointer through
//     `reinterpret_cast<int>` -- r5 is the Im3dSmokeRenderer* (DWARF :418 mpRenderer) and the
//     function returns nothing;
//   * it set the byte at params +0x30 (mbHasCustomBlendFactors) where the console stores to +0x36
//     (`stb r29, var_14A`, var_14A == var_180 + 0x36 == mbState16 -- AlphaTestEnable), and it
//     sized ONE ResourceDescriptorEntry where GetResourceDescriptor writes five.
// ============================================================================

#include "GameSource/Effects/Particles/Native/BrnSimpleParticleRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnSimpleParticleArray.h"   // GetTexture
#include "GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h"  // canonical packed GPU stride
#include "GameSource/Effects/Particles/Native/BrnIm3dSmokeRenderer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"    // ImRendererBase::mgpActiveRenderer
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"  // the 24-byte stride
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"      // shadow::Device
#include "GameShared/GameClasses/Graphics/CgsRenderTarget.h"                    // CgsRenderTarget::GetRenderTarget
#include "SDKs/RenderEngineClub/MAIN/components/include/postfx/rwgpfxrendertarget.h"  // GetDepthStencilTextureState / GetHalfPixelOffset
#include <cstdlib>   // malloc

// The unity path ARTIST bakes into this file's tripwires (0x82010C38).
#define CGS_ARTIST_UNITY_BRNSIMPLEPARTICLERENDERER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnSimpleParticleRenderer.cpp"

// The device surface Dispatch binds through -- the same minimal extern surface SparkRenderer::Dispatch
// (BrnSparkRenderer_Render.cpp) and the Lion dispatch declare.
struct IDirect3DDevice9;
extern IDirect3DDevice9* gpD3DDevice;


namespace BrnParticle
{
namespace Native
{
    namespace
    {
        // The Xenos primitive Dispatch passes to D3DDevice_DrawVertices (`li r4, 0xD` at 0x8228CD34):
        // QUADLIST -- four vertices per particle, which is what Render writes. The PC shim expands it
        // (XenonD3D9Shims.cpp WorldDraw_NonIndexedUP, the Lion pass's same primitive).
        const u32 KU_XENOS_QUADLIST = 13u;

        // Dispatch's soft-particle fade distance (flt_82004740 = 0.3, loaded into f3 at 0x8228CBA8).
        const f32 KF_ZFADE_DISTANCE = 0.30000001192092896f;

        // The BlendStateParameters block the console default-constructs on the stack before each of
        // its three GetParameters reads (0x82284524..0x822845A8, repeated twice): four 0x07060706
        // factor words, AlphaFunc 7 (ALWAYS), four colour-write masks of 15, AlphaToMaskOffsets 0x87,
        // AlphaRef 0, BlendFactor -1, every bool clear.
        void DefaultConstructBlendParameters(renderengine::BlendStateParameters& lrParameters)
        {
            const u32 KU_TEMPLATE_BLEND_WORD = 0x07060706u;   // `lis r11, 0x706 ; ori r22, r11, 0x706`
            lrParameters.maBlendFactor[0] = KU_TEMPLATE_BLEND_WORD;
            lrParameters.maBlendFactor[1] = KU_TEMPLATE_BLEND_WORD;
            lrParameters.maBlendFactor[2] = KU_TEMPLATE_BLEND_WORD;
            lrParameters.maBlendFactor[3] = KU_TEMPLATE_BLEND_WORD;
            lrParameters.muState15 = 7u;             // r28 -- AlphaFunc ALWAYS
            lrParameters.muState4  = 15u;            // r30 -- ColorWriteEnable x4
            lrParameters.muState5  = 15u;
            lrParameters.muState6  = 15u;
            lrParameters.muState7  = 15u;
            lrParameters.muState8  = 0x87u;          // r23 -- AlphaToMaskOffsets
            lrParameters.muState17 = 0u;             // r31 -- AlphaRef
            lrParameters.muState9  = 0xFFFFFFFFu;    // r27 -- BlendFactor
            lrParameters.mbHasCustomBlendFactors = 0u;
            lrParameters.mbState10 = 0u;
            lrParameters.mbState11 = 0u;
            lrParameters.mbState12 = 0u;
            lrParameters.mbState13 = 0u;
            lrParameters.mbState14 = 0u;
            lrParameters.mbState16 = 0u;
        }

        // The per-template edit (0x822845B0..0x822845DC, and twice more): the ALPHA half of word 0
        // becomes source ONE (1), op ADD (0), destination INVSRCALPHA (7) -- `stb r28(=7)` into the
        // word's top byte, `rlwinm 0,11,7` + `insrwi r29(=1),5,11` into bits 11..15 -- and the alpha
        // test turns on at GREATER (4) than 1. The COLOUR half is the template's.
        renderengine::BlendMaterialState* BuildBlendState(renderengine::BlendStateParameters& lrParameters)
        {
            u32& lruWord = lrParameters.maBlendFactor[0];
            lruWord = (lruWord & 0x00FFFFFFu) | (7u << 24);              // stb 7 -> byte 0 (big-endian)
            lrParameters.mbState16 = 1u;                                 // AlphaTestEnable (params +0x36)
            lruWord = (lruWord & 0xFF1FFFFFu);                           // rlwinm r11, r11, 0, 11, 7
            lrParameters.muState15 = 4u;                                 // AlphaFunc GREATER
            lrParameters.muState17 = 1u;                                 // AlphaRef 1
            lruWord = (lruWord & ~0x001F0000u) | (1u << 16);             // insrwi r11, r29(=1), 5, 11

            const rw::ResourceDescriptor descriptor =
                renderengine::BlendState::GetResourceDescriptor(lrParameters);
            rw::Resource resource;
            resource.m_baseResources[0] = std::malloc(descriptor.m_baseResourceDescriptors[0].m_size);
            return renderengine::BlendState::Initialize(resource, lrParameters);
        }
    }

    // =============================================================================================
    // Construct @0x82284518. The heap argument is unread (r4 is never touched), exactly as in the
    // sibling SparkRenderer / TrailRenderer Constructs; the three states come from the CRT malloc.
    // =============================================================================================
    void BrnSimpleParticleRenderer::Construct(CgsMemory::HeapMalloc* /*lpHeapMalloc*/,
                                              BrnGraphics::Im3dSmokeRenderer* lpRenderer)
    {
        mpRenderer = lpRenderer;   // `stw r5, 0(r26)`

        renderengine::BlendStateParameters lParameters;

        DefaultConstructBlendParameters(lParameters);
        CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard->GetParameters(lParameters);   // Standard
        mpStandardBlend = BuildBlendState(lParameters);                     // `stw r3, 4(r26)`

        DefaultConstructBlendParameters(lParameters);
        CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive->GetParameters(lParameters);                // dword_83010F24, Additive
        mpAdditiveBlend = BuildBlendState(lParameters);                     // `stw r3, 8(r26)`

        DefaultConstructBlendParameters(lParameters);
        CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Subtractive->GetParameters(lParameters);                // dword_83010F28, Subtractive
        mpSubtractiveBlend = BuildBlendState(lParameters);                  // `stw r3, 0xC(r26)`
    }

    // =============================================================================================
    // Dispatch @0x8228CA18 (DWARF BrnSimpleParticleRenderer.cpp:1318; locals lapBlendStates :1329, lStateLibrary
    // :1346, lDrawParams :1351, lfFadeDistance :1367, lvDepthUVOffset :1369, lpVertexDescriptor :1374, luCount
    // :1386, lBatch :1388, lpBlendState :1393, lpTexture :1396). Draws batches [luFirstBatch, luLastBatch):
    //   - the blend table on the stack, indexed by meBlendMode: [0] Normal +0x04, [1] Subtractive +0x0C,
    //     [2] Additive +0x08 (0x8228CA54..0x8228CA68);
    //   - the two range tripwires (:1336 / :1337 of the unity), the rasteriser / depth-stencil states and the
    //     library sampler, then the z-fade byte: clear -> BeginRendering(1) (SansZFade); set -> BeginRendering(0), the
    //     depth target's texture state on sampler 1, its half-pixel offset and SetConstants(offset, near, far, 0.3);
    //   - the vertex descriptor and the doubled SetStreamSource (see SparkRenderer::Dispatch);
    //   - per batch: the vertex-count and blend-range tripwires (:1389 / :1390), the blend state (inlined inside the
    //     loop: ARTIST's out-of-line copy is 0x82276A68), the type's texture on sampler 0, and the QUADLIST draw
    //     (primitive 13: four vertices per particle, as Render writes them);
    //   - ImRenderer<>::EndRendering inlined (CgsImRenderer.h:645).
    // =============================================================================================
    void BrnSimpleParticleRenderer::Dispatch(renderengine::VertexBuffer* const lpVertexBuffer,
                                             const SimpleParticleBatchArray& lBatchArray,
                                             const u32 luFirstBatch,
                                             const u32 luLastBatch,
                                             CgsRenderTarget* const lpZFadeRenderTarget,
                                             const f32 lfNearPlane,
                                             const f32 lfFarPlane,
                                             const bool lbEnableZFade)
    {
        if (luFirstBatch != luLastBatch)
        {
            renderengine::BlendMaterialState* const lapBlendStates[eParticleBlendMax] =
            {
                mpStandardBlend,      // eParticleBlendNormal
                mpSubtractiveBlend,   // eParticleBlendSubtractive
                mpAdditiveBlend,      // eParticleBlendAdditive
            };

            CGS_ASSERT_AT(luFirstBatch < luLastBatch, "luFirstBatch < luLastBatch",
                          CGS_ARTIST_UNITY_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 1336);
            CGS_ASSERT_AT(luLastBatch <= lBatchArray.GetLength(), "luLastBatch <= lBatchArray.GetLength()",
                          CGS_ARTIST_UNITY_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 1337);

            shadow::Device::ResetShadowing();

            const CgsGraphics::ImRendererBase::StateLibrary& lStateLibrary = CgsGraphics::ImRendererBase::GetStateLibrary();
            shadow::Device::SetState(lStateLibrary.mpRasterizerState_CullNone);
            shadow::Device::SetState(lStateLibrary.mpDepthStencilState_ZBufferOnWriteOff);
            shadow::Device::SetState(lStateLibrary.mpSamplerState_Linear_MipNearest_ClampUV, 0);

            renderengine::DrawParameters lDrawParams;
            lDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(KU_XENOS_QUADLIST));

            if (!lbEnableZFade)
            {
                mpRenderer->BeginRendering(BrnGraphics::Im3dSmokeRenderer::KI8_PROGRAM_SANS_ZFADE);
            }
            else
            {
                // flt_82004740 (0x8228CBA8: `lfs f3, 0x4740(r10)`).
                const f32 lfFadeDistance = KF_ZFADE_DISTANCE;

                mpRenderer->BeginRendering(BrnGraphics::Im3dSmokeRenderer::KI8_PROGRAM_ZFADE);
                mpRenderer->SetState(lpZFadeRenderTarget->GetRenderTarget()->GetDepthStencilTextureState(), 1);
                const rw::math::vpu::Vector2 lvDepthUVOffset = lpZFadeRenderTarget->GetRenderTarget()->GetHalfPixelOffset();
                mpRenderer->SetConstants(lvDepthUVOffset, lfNearPlane, lfFarPlane, lfFadeDistance);
            }

            renderengine::VertexDescriptorData* const lpVertexDescriptor = NativeParticleVertex::GetVertexDescriptor();
            shadow::Device::SetVertexDescriptor(lpVertexDescriptor);
            D3DDevice_SetStreamSource(gpD3DDevice, 0, static_cast<D3DVertexBuffer*>(lpVertexBuffer), 0, 0, 1);
            D3DDevice_SetStreamSource(gpD3DDevice, 0, static_cast<D3DVertexBuffer*>(lpVertexBuffer), 0,
                                      lpVertexDescriptor->GetElementStrides()[0], 1);

            for (u32 luCount = luFirstBatch; luCount < luLastBatch; ++luCount)
            {
                const SimpleParticleBatch& lBatch = lBatchArray[luCount];
                CGS_ASSERT_AT(lBatch.GetVertexCount() > 0, "lBatch.GetVertexCount() > 0",
                              CGS_ARTIST_UNITY_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 1389);
                CGS_ASSERT_AT(lBatch.meBlendMode < eParticleBlendMax,
                              "lBatch.meBlendMode < AttribSys::Enums::ParticleBlend::eParticleBlendMax",
                              CGS_ARTIST_UNITY_BRNSIMPLEPARTICLERENDERER_CPP_FILE, 1390);

                renderengine::BlendMaterialState* const lpBlendState = lapBlendStates[lBatch.meBlendMode];
                shadow::Device::SetState(lpBlendState);

                renderengine::Texture* const lpTexture =
                    BrnSimpleParticleArray::GetTexture(static_cast<ENativeParticleType>(lBatch.meParticleType));
                shadow::Device::SetResource(lpTexture, 0);

                lDrawParams.SetStartVertex(lBatch.GetStartVertex());
                lDrawParams.SetVertexCount(lBatch.GetVertexCount());
                shadow::Device::Draw(lDrawParams);
            }

            mpRenderer->EndRendering();
        }
    }
}
}
