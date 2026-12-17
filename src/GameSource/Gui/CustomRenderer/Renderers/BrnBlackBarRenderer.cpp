#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameSource/Gui/CustomRenderer/Renderers/BrnBlackBarRenderer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnBlackBarRenderer.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h"
#include "GameSource/Gui/Events/BrnGuiEventSetBlackBars.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"

namespace BrnGui
{
    // Construct @0x82446E68; base owns mbRenderEnabled (guest +4).
    void BlackBarRenderer::Construct()
    {
        CgsGui::CustomRenderComponentInterface::Construct();
        mfBarHeight = 0.0f;
        mbStartedGame = false;
    }

    // RecvEvent @0x82446EA8. The queue holds payload bytes, without the GuiEvent header.
    void BlackBarRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventType)
    {
        if (liEventType == 221)
        {
            // The clamp stores the member in each arm, the low bound first and the 0.5 bound
            // as the fall-through (ARTIST 0x82446EC0 bgt / 0x82446ED8 blt); the flag re-reads it.
            const f32 lfBarHeight = *reinterpret_cast<const f32*>(lpEvent);
            if (lfBarHeight <= 0.0f)
                mfBarHeight = 0.0f;
            else if (lfBarHeight >= 0.5f)
                mfBarHeight = 0.5f;
            else
                mfBarHeight = lfBarHeight;
            mbRenderEnabled = mfBarHeight > 0.0f;
        }
        else if (liEventType == 145)
        {
            mbStartedGame = true;
        }
    }

    // GetID @0x82446F18 builds the complete CgsID in r3, including the high word.
    CgsID BlackBarRenderer::GetID() const
    {
        return 0x55082A6E21681C00ull;
    }

    // RenderComponent @0x8245CA80. Bars are drawn after the game-start event,
    // as two opaque black strips whose height is the event-supplied amount.
    void BlackBarRenderer::RenderComponent(CgsGui::ImRendererSet* lpRendererSet)
    {
        if (!mbStartedGame)
            return;

        CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = lpRendererSet->mpIm2dRenderBuffer;   // DWARF cpp:159
        CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];                               // DWARF cpp:160

        // One colour word through RGBA8(const RGBA &), opaque black, stored into the four vertices. ARTIST reads it from
        // the .data colour 0x82F25BAC (0xFF000000; lwz/lhz/lbz at 0x8245CAB0..0x8245CAD0), whose name neither the DWARF
        // nor LegacySrc gives: an unnamed temporary until the name is found (review bmFull17 C reverted an invented global)
        // (the stores at ARTIST 0x8245CB0C..0x8245CB18). The strip is (0,0) (0,h) (1,0) (1,h) with
        // the matching 0/1 UVs (0x8245CAD4..0x8245CB00 and 0x8245CBA4..0x8245CBC4).
        lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
        lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
        lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
        lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);
        lVertexList[3].mv4Colour = lVertexList[2].mv4Colour = lVertexList[1].mv4Colour = lVertexList[0].mv4Colour = rw::RGBA(0, 0, 0, 255);

        CGS_ASSERT_AT(lpIm2dRenderBuffer != 0, "lpIm2dRenderBuffer", CGS_ARTIST_FILE, 179);

        lpIm2dRenderBuffer->BeginRendering();
        lpIm2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetDefault());   // ARTIST 0x8245CB58, mgDefault 0x830112D0
        lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
        lpIm2dRenderBuffer->SetTexture(CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White);   // +0x38
        lVertexList[0].mv2Pos.Set(0.0f, 0.0f);
        lVertexList[1].mv2Pos.Set(0.0f, mfBarHeight);
        lVertexList[2].mv2Pos.Set(1.0f, 0.0f);
        lVertexList[3].mv2Pos.Set(1.0f, mfBarHeight);
        lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);

        // The bottom bar: the same strip moved to (0,1-h) (0,1) (1,1-h) (1,1) (ARTIST 0x8245CBD8..0x8245CC00).
        lVertexList[0].mv2Pos.Set(0.0f, 1.0f - mfBarHeight);
        lVertexList[1].mv2Pos.Set(0.0f, 1.0f);
        lVertexList[2].mv2Pos.Set(1.0f, 1.0f - mfBarHeight);
        lVertexList[3].mv2Pos.Set(1.0f, 1.0f);
        lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
        lpIm2dRenderBuffer->EndRendering();
    }
}
