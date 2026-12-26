#pragma once
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/depthstencilstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rasterizerstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/samplerstate.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"   // ImRendererBase::SetState(SamplerState*, u32) forwards to shadow::Device

// ARTIST bakes this header's path into the inline accessors' asserts (GetPixelProgram :554, GetVertexProgram :570).
#define CGS_ARTIST_CGSIMRENDERER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h"

namespace renderengine
{
    class BlendState;
    class Texture;
    class TextureState;
    enum PrimitiveType;   // platform primitive-topology enum (external API)
    class VertexDescriptor;     // the per-stream vertex-format descriptor (renderengine/VertexDescriptor.h)
    class ProgramBuffer;        // a single compiled vertex/pixel program (renderengine states/programbuffer.h)
}

namespace rw { struct IResourceAllocator; }
namespace BrnGame { struct LoadingScreenRenderer; }
class cParticleRender;

namespace CgsGraphics
{
    struct OcclusionCullManager;

    typedef renderengine::BlendState BlendState;
    typedef renderengine::DepthStencilState DepthStencilState;
    typedef renderengine::RasterizerState RasterizerState;
    using renderengine::RenderTargetState;
    using renderengine::SamplerState;
    class ProgramBuffer;

    struct ImRendererBase
    {
        friend struct BrnGame::LoadingScreenRenderer;
        friend class ::cParticleRender;

        void SetState(const BlendState* lpState);
        void SetState(const DepthStencilState* lpState);
        void SetState(const DepthStencilState* lpState, u32 luStencilRef);
        void SetState(const RasterizerState* lpState);
        void SetState(const RenderTargetState* lpState);
        void SetState(const SamplerState* lpState);
        void SetState(const SamplerState* lpState, u32 luSampler);
        // CgsImRenderer.h:151. Header-inline without an active-renderer assert: ARTIST BlitComposite 0x82406B78..0x82406BA0 loads both programs, then binds them.
        void SetState(const renderengine::ProgramBufferData* const lpVertexProgramBuffer, const renderengine::ProgramBufferData* const lpPixelProgramBuffer)
        {
            shadow::Device::SetVertexProgram(lpVertexProgramBuffer);
            shadow::Device::SetPixelProgram(lpPixelProgramBuffer);
        }
        void SetState(const renderengine::TextureState* lpTextureState);
        void SetState(const renderengine::TextureState* lpTextureState, u32 luStage);

        void SetTexture(renderengine::Texture* lpTexture);
        void SetTexture(renderengine::Texture* lpTexture, u32 luStage);

        struct StateLibrary
        {
            const BlendState*        mpBlendState_Standard;
            const BlendState*        mpBlendState_Additive;
            const BlendState*        mpBlendState_Subtractive;
            const BlendState*        mpBlendState_SubtractiveColour;
            const BlendState*        mpBlendState_Premultiplied;
            const BlendState*        mpBlendState_NoAlphaTest;
            const BlendState*        mpBlendState_NoBlendNoAlphaTest;
            const RasterizerState*   mpRasterizerState_CullNone;
            const RasterizerState*   mpRasterizerState_CullCCW;
            const RasterizerState*   mpRasterizerState_CullCW;
            const DepthStencilState* mpDepthStencilState_ZBufferOn;
            const DepthStencilState* mpDepthStencilState_ZBufferOnWriteOff;
            const DepthStencilState* mpDepthStencilState_ZBufferGreaterEqWriteOff;
            const DepthStencilState* mpDepthStencilState_ZBufferOff;
            renderengine::Texture*   mpTexture_White;
            const renderengine::TextureState* mpTextureState_Untextured;
            const SamplerState*      mpSamplerState_Linear_MipNearest_ClampUV;
            const SamplerState*      mpSamplerState_Linear_MipNearest_TileUV;
            const SamplerState*      mpSamplerState_Nearest_MipNearest_ClampUV;
            const SamplerState*      mpSamplerState_Nearest_MipNearest_TileUV;
        };

        // DecFIGS h88; ARTIST82854A24 reads the shared white-texture slot.
        static const StateLibrary& GetStateLibrary() { return mgStateLibrary; }

    protected:
        static StateLibrary mgStateLibrary;
        static bool mgbStateLibraryConstructed;

        static void ConstructOnceOnly(rw::IResourceAllocator* lpAllocator);

    private:
        static const BlendState* ConstructNoAlphaTestBlendState(rw::IResourceAllocator* lpAllocator);
        static const BlendState* ConstructNoBlendNoAlphaTestBlendState(rw::IResourceAllocator* lpAllocator);
        static const BlendState* ConstructBlendState(rw::IResourceAllocator* lpAllocator,
            renderengine::BlendState::Input leSource, renderengine::BlendState::Input leDestination,
            renderengine::BlendState::Operation leOperation);
        static const RasterizerState* ConstructRasteriserState(
            rw::IResourceAllocator* lpAllocator, renderengine::RasterizerState::CullMode leCullMode);
        static const DepthStencilState* ConstructDepthStencilState(
            rw::IResourceAllocator* lpAllocator, bool lbDepthTestEnable, bool lbDepthWriteEnable,
            renderengine::DepthStencilState::Function leFunction);
        static const SamplerState* ConstructSamplerState(
            rw::IResourceAllocator* lpAllocator, SamplerState::FilterMode leMinMagFilter,
            SamplerState::FilterMode leMipFilter, SamplerState::AddressingMode leAddressU,
            SamplerState::AddressingMode leAddressV);
        static renderengine::Texture* ConstructWhiteTexture(rw::IResourceAllocator* lpAllocator);
        static const renderengine::TextureState* ConstructDefaultTextureState(
            rw::IResourceAllocator* lpAllocator, renderengine::Texture* lpTexture);

    public:
        static ImRendererBase*        mgpActiveRenderer;          // dword_83010F9C
    };

    const s8 KI8_MAX_PROGRAMS = 8;

    // DWARF CgsImRenderer.h declares SetState(const SamplerState*, uint32_t) (:108) and no .cpp dump defines it: it is
    // header-inline, which is why ARTIST's assert bakes this header's path with line 839. BrnDebrisRenderer::BeginRender
    // 0x82281F44 expands it (the active-renderer compare, then shadow::Device::SetState on the sampler slot); ARTIST has
    // no out-of-line copy.
    inline void ImRendererBase::SetState(const SamplerState* lpState, u32 luSampler)
    {
        CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this",
                      CGS_ARTIST_CGSIMRENDERER_H_FILE, 839);
        shadow::Device::SetState(lpState, luSampler);
    }

    template <typename V>
    struct ImRenderer : public ImRendererBase
    {
        friend struct OcclusionCullManager;

        void BeginRendering();
        void BeginRendering(s8 li8Program);
        void EndRendering();
        void Render(renderengine::PrimitiveType lePrimitiveType, const V* lpVertices, u32 luCount);

        void Construct(rw::IResourceAllocator* lpAllocator,
                       const void* const* lapVertexProgramBinary,
                       const u32* lauVertexProgramSize,
                       const void* const* lapPixelProgramBinary,
                       const u32* lauPixelProgramSize,
                       s8 li8NumberPrograms);

        s8 AddProgram(rw::IResourceAllocator* lpAllocator,
                      const void* lpVertexProgramBinary, u32 luVertexProgramSize,
                      const void* lpPixelProgramBinary, u32 luPixelProgramSize);

        virtual bool SetProgram(s8 li8Program);

        // DWARF CgsImRenderer.h:552 / :568. Header-inline: ARTIST expands them at every use (the Im3d*
        // constructors, e.g. Im3dUntex::Construct 0x827FCC6C..0x827FCC94), the tripwires at ARTIST
        // lines 554 / 570 (strings 0x82010E04 / 0x82010E30).
        renderengine::ProgramBuffer* GetPixelProgram(s8 li8Program);
        renderengine::ProgramBuffer* GetVertexProgram(s8 li8Program);

    protected:
        renderengine::Device::DirectDraw::Parameters mDirectDrawParameters;
        renderengine::Device::DirectDraw::BatchIterator mDirectDrawBatchIterator;
        renderengine::VertexDescriptor*  mpVertexDescriptor;
        renderengine::ProgramBuffer*     mapVertexProgramBuffer[KI8_MAX_PROGRAMS];
        renderengine::ProgramBuffer*     mapPixelProgramBuffer[KI8_MAX_PROGRAMS];
        s8                               mi8CurrentProgram;
    };

    template <typename V>
    inline renderengine::ProgramBuffer* ImRenderer<V>::GetPixelProgram(s8 li8Program)
    {
        CGS_ASSERT_AT(mapPixelProgramBuffer[li8Program] != 0, "mapPixelProgramBuffer[ li8Program ] != NULL",
                      CGS_ARTIST_CGSIMRENDERER_H_FILE, 554);
        return mapPixelProgramBuffer[li8Program];
    }

    template <typename V>
    inline renderengine::ProgramBuffer* ImRenderer<V>::GetVertexProgram(s8 li8Program)
    {
        CGS_ASSERT_AT(mapVertexProgramBuffer[li8Program] != 0, "mapVertexProgramBuffer[ li8Program ] != NULL",
                      CGS_ARTIST_CGSIMRENDERER_H_FILE, 570);
        return mapVertexProgramBuffer[li8Program];
    }

    // DWARF CgsImRenderer.h declares EndRendering (:644) and no .cpp dump defines it: it is header-inline, which
    // is why ARTIST's assert bakes this header's path with line 645. SparkRenderer::Dispatch 0x8228BE24 and the
    // other particle renderers inline it; the out-of-line copies (0x8227B830 BasicColouredTexturedVertex, 0x823ABFD8,
    // 0x823F9A38, 0x82459738, 0x827EB0F0) come from each vertex type's explicit instantiation.
    template <typename V>
    inline void ImRenderer<V>::EndRendering()
    {
        CGS_ASSERT_AT(mgpActiveRenderer == static_cast<ImRendererBase*>(this), "mgpActiveRenderer == this",
                      CGS_ARTIST_CGSIMRENDERER_H_FILE, 645);
        mgpActiveRenderer = 0;
    }

    // DWARF CgsImRenderer.h:660..:678, a template body like EndRendering: ARTIST emits the Basic2dColouredTexturedVertex
    // copy, 0x823C7030, with the game unit, whose loading screen calls it.
    template <typename V>
    void ImRenderer<V>::Render(renderengine::PrimitiveType lePrimitiveType, const V* lpVertices, u32 lnNumVertices)
    {
        CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 667);
        renderengine::Device::DirectDraw::BatchIterator lDirectDrawBatchIterator;
        typename V::VertexIterator lVertexIterator;
        mDirectDrawParameters.SetPrimitiveType(lePrimitiveType);
        shadow::Device::FlushVertexProgramState();
        renderengine::Device::BeginDirectDraw(mDirectDrawParameters, lDirectDrawBatchIterator);
        CGS_ASSERT_AT(lpVertices, "lpVertices", CGS_ARTIST_CGSIMRENDERER_H_FILE, 676);
        if (lDirectDrawBatchIterator.BeginBatch(lnNumVertices, lVertexIterator))
        {
            for (u32 i = 0; i < lnNumVertices; ++i)
                lVertexIterator.Write(lpVertices[i]);
            lDirectDrawBatchIterator.EndBatch(lVertexIterator);
        }
    }

    // These three keep their own native upload paths until their vertex iterators are recovered.
    struct Basic2dColouredVertex;
    struct BasicColouredTexturedVertex;
    struct BasicColouredVertex;
    template <> void ImRenderer<Basic2dColouredVertex>::Render(
        renderengine::PrimitiveType lePrimitiveType, const Basic2dColouredVertex* lpVertices, u32 luCount);
    template <> void ImRenderer<BasicColouredTexturedVertex>::Render(
        renderengine::PrimitiveType lePrimitiveType, const BasicColouredTexturedVertex* lpVertices, u32 luCount);
    template <> void ImRenderer<BasicColouredVertex>::Render(
        renderengine::PrimitiveType lePrimitiveType, const BasicColouredVertex* lpVertices, u32 luCount);
}


namespace CgsGraphics {
inline void ImRendererBase::SetState(const renderengine::TextureState* lpTextureState, u32 luStage)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 881);
    shadow::Device::SetState(lpTextureState, luStage);
}

inline void ImRendererBase::SetTexture(renderengine::Texture* lpTexture, u32 luStage)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 919);
    shadow::Device::SetResource(lpTexture, luStage);
}
}


namespace CgsGraphics {
inline void ImRendererBase::SetState(const BlendState* lpState)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 711);
    shadow::Device::SetState(lpState);
}

inline void ImRendererBase::SetState(const DepthStencilState* lpState)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 732);
    shadow::Device::SetState(reinterpret_cast<const renderengine::DepthStencilState*>(lpState));
}

// ARTIST 827DB558: renderengine::Device::SetState (82B61B50) applies the complete depth state with an
// explicit stencil reference, then the ordinary shadow cache is invalidated.
inline void ImRendererBase::SetState(const DepthStencilState* p, u32 luStencilRef)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 754);
    renderengine::Device::SetState(p, luStencilRef);
    shadow::Device::m_Shadow.m_pDepthStencilState = 0;
}

// ARTIST827DB5D8 and 823A6118 share the existing shadow state homes.
inline void ImRendererBase::SetState(const RenderTargetState* lpState)
{
    if (mgpActiveRenderer != this)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mgpActiveRenderer == this",
            CGS_ASSERT_LOCATION(CGS_ARTIST_CGSIMRENDERER_H_FILE, 797));
        CgsDev::Assert::EndAssert();
    }
    shadow::Device::SetState(lpState);
}

inline void ImRendererBase::SetState(const SamplerState* lpState)
{
    if (mgpActiveRenderer != this)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mgpActiveRenderer == this",
            CGS_ASSERT_LOCATION(CGS_ARTIST_CGSIMRENDERER_H_FILE, 818));
        CgsDev::Assert::EndAssert();
    }
    shadow::Device::SetState(lpState, 0);
}

// X360 CgsGraphics::ImRendererBase::SetState(const RasterizerState*) @0x82276E48.
// Its active-renderer assertion is followed by the shadow device's rasterizer lock,
// compare, low-level apply, and cache update (the same stages as shadow::Device::SetState
// @0x82276B38).
inline void ImRendererBase::SetState(const RasterizerState* lpState)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 776);

    shadow::Device::SetState(reinterpret_cast<const renderengine::RasterizerState*>(lpState));
}

inline void ImRendererBase::SetTexture(renderengine::Texture* lpTexture)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 900);

    // Sampler 0 -- `li r4, 0` @0x82276F54. SetResource re-derives the same 0x80000000 bind mask and
    // caches into the same two slots.
    shadow::Device::SetResource(lpTexture, 0);
}

// ARTIST 8240625C..82406298 inlines the stage-zero TextureState overload.
// The indexed twin is homed in CgsIm2d_wBT_01.cpp; both reach the one shadow.
inline void ImRendererBase::SetState(const renderengine::TextureState* lpTextureState)
{
    CGS_ASSERT_AT(mgpActiveRenderer == this, "mgpActiveRenderer == this", CGS_ARTIST_CGSIMRENDERER_H_FILE, 859);
    shadow::Device::SetState(lpTextureState, 0);
}
}
