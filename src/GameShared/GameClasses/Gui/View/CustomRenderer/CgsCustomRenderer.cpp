#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "types.hpp"

#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsCustomRenderer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

// CgsCustomRenderer.cpp -- the custom-render component base bodies, plus the one
// derived-renderer leaf DecFIGS attributes to this file.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   CgsGui::CustomRenderComponentInterface::GetRenderOutput @ 0x828476C0  (cpp:112)
//   CgsGui::CustomRenderComponentInterface::Render          @ 0x82857748  (cpp:135)
//   BrnGui::MainMapRenderer::SetRenderEnabled               @ 0x82C290D8
//
// (Construct @0x828476B0 is `mbRenderEnabled = false`: DWARF puts it at cpp:73 and every derived
// Construct calls it out of line, so it is defined here; the remaining trivial DWARF defaults stay
// in the header.)

static const char KAC_ARTIST_ASSERT_FILE[] =
    "..\\..\\..\\GameShared\\GameClasses\\Gui/View/CustomRenderer/CgsCustomRenderer.cpp";

namespace CgsGui
{
    // ARTIST 0x8284F430. The same sequence is inlined into GUI InputBuffer::Construct.
    void ImRendererSet::Construct()
    {
        mCamera.Construct();
        Clear();
    }

    // DecFIGS CgsCustomRenderer.cpp:38, called by Construct (:34) and ViewModule::Render (CgsGuiViewModule.cpp:840).
    void ImRendererSet::Clear()
    {
        mpIm2dRenderBuffer = 0;
        mpIm3dRenderBufferUntex = 0;
        mpIm3dRenderBufferRacePosition = 0;
        mpIm3dRenderBufferMenusAndHud = 0;
    }

    // ---- CustomRendererManager::Construct @ 0x828577C0 (cpp:228) / Destruct @ 0x828577D8 (cpp:289) ----
    // Out-of-line in ARTIST and called by the derived manager's Construct / Destruct (0x824443C4 is
    // `bl 0x828577d8`), so the bodies are not in the header.
    void CustomRendererManager::Construct()
    {
        mpHeapAllocator    = 0;
        mpTextureAllocator = 0;
        mEventQueue.Construct();
    }

    void CustomRendererManager::Destruct()
    {
        mEventQueue.Destruct();
    }

    // cpp:250 -- ARTIST 0x82847748: the two allocator stores and `return true`; the derived Prepare calls it out of line
    // (0x82444150 `bl 0x82847748`).
    bool CustomRendererManager::Prepare(rw::IResourceAllocator* lpHeapAllocator,
                                        rw::IResourceAllocator* lpTextureAllocator)
    {
        mpHeapAllocator    = lpHeapAllocator;
        mpTextureAllocator = lpTextureAllocator;
        return true;
    }

    // ---- Construct @ 0x828476B0 (cpp:73) ---------------------------------------------
    void CustomRenderComponentInterface::Construct()
    {
        mbRenderEnabled = false;
    }

    // ---- Destruct (cpp:91) -----------------------------------------------------------
    void CustomRenderComponentInterface::Destruct()
    {
    }

    // ---- GetRenderOutput @ 0x828476C0 -----------------------------------------------
    // The base refuses: a component that does not render to a texture must never be asked
    // for one. Both console asserts are reproduced verbatim (the null out-pointer check,
    // then the unconditional refusal), and the out-pointer is zeroed BETWEEN them exactly
    // as the guest does.
    renderengine::Texture* CustomRenderComponentInterface::GetRenderOutput(
        s32 /*liTextureIndex*/, s32* lpiShaderProgram, ImRendererSet* /*lpRendererSet*/)
    {
        CGS_ASSERT_AT(lpiShaderProgram != 0,
            "lpiShaderProgram != NULL",
                KAC_ARTIST_ASSERT_FILE, 114 /* ARTIST 0x828476F0 */);


        *lpiShaderProgram = 0;

        CGS_FAIL_AT(
            "attempting to get a texture for a component which does not render to texture",
                KAC_ARTIST_ASSERT_FILE, 118 /* ARTIST 0x82847714 */);

        return 0;
    }

    // ARTIST 0x82857748: publish default states before each custom component.
    void CustomRenderComponentInterface::Render(ImRendererSet* lpRendererSet)
    {
        CgsGraphics::Im2dRenderBuffer& lrBuffer = *lpRendererSet->mpIm2dRenderBuffer;
        lrBuffer.BeginRendering();
        lrBuffer.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lrBuffer.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        lrBuffer.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
        lrBuffer.EndRendering();
        RenderComponent(lpRendererSet);
    }

}

// ⭐ 2026-08-29 (map-world wave) -- BrnGui::MainMapRenderer::SetRenderEnabled @0x82C290D8
// NO LONGER LIVES HERE. DecFIGS keys the leaf to CgsCustomRenderer.h only because it is an
// ICF-folded `stb r4, 4(r3); blr`; its identity is MainMapRenderer's, and the DWARF
// declares it `virtual void SetRenderEnabled(bool)` at BrnMainMapRenderer.cpp:377.
//
// The body that used to sit here had the signature `MainMapRenderer* SetRenderEnabled(bool)`
// on a class that had no base -- a NON-virtual, wrong-return-type member that would have
// SHADOWED the base vtable slot instead of overriding it the moment the class became a real
// CgsGui::CustomRenderComponentInterface (the H3b shadowing-redeclaration defect class).
// MainMapRenderer is now that real component, so the override lives with the rest of the
// class in GameSource/Gui/CustomRenderer/Renderers/BrnMainMapRenderer.cpp. Nothing about
// this file's own two bodies changed.
