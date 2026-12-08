#include "BrnProgressBarRenderer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT
#include "GameShared/GameClasses/Gui/View/CgsParticleSystem2d.h"  // ParticleSystem2d::GetRGBA
#include "SDKs/EATech/include/rw/math/vpu/constants.h"            // GetMatrix44_Identity
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"  // ImRendererBase::GetStateLibrary
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // SetState / BeginRendering
#define CGS_ARTIST_BRNPROGRESSBARRENDERER_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnProgressBarRenderer.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnGui::ProgressBarRenderer::Construct        @ 0x82446C00  (EXECUTED in the boot trace)
//   BrnGui::ProgressBarRenderer::GetID            @ 0x82446E50
//   BrnGui::ProgressBarRenderer::Prepare          @ 0x82446C48
//   BrnGui::ProgressBarRenderer::Release          @ 0x82446CF8
//   BrnGui::ProgressBarRenderer::RecvEvent        @ 0x82446DA0
//   BrnGui::ProgressBarRenderer::RenderQuadUntex  @ 0x8245C828
//
// The boot/loading "progress bar" custom HUD renderer. Construct chains the base
// constructor and primes the cached progress to -1 (no value yet) with the two one-shot
// stage guards and the heap-allocator pointer cleared. Prepare/Release are one-shot
// state-machine steps guarded by their stage enum (assert on any unexpected stage value).
// RecvEvent caches the progress percent from the matching event. RenderQuadUntex builds a
// 4-vertex coloured quad (triangle strip) and submits it through the untextured 3D
// immediate-render buffer.

namespace BrnGui
{
namespace
{
    // The "no progress value yet" sentinel Construct stores into the cached event
    // (flt_820037C8 == -1.0f).

    // RecvEvent dispatch id: the ARTIST build compares the runtime event-type argument against
    // 225 (asm: `cmpwi r26, 0xE1`). FLAG: this is the ARTIST runtime id for the render-progress-bar
    // event; the DWARF GuiEventRenderProgressBar template tag is 223 (the PS3 id), and the header
    // derives the event from GuiEvent<225>, the X360 id. The asm value is authoritative here.
    const s32 KI_EVENT_RENDER_PROGRESS_BAR = 225;

    // RenderQuadUntex colour scale: clamp each float channel to [0,1] then map to 0..255
    // (vmulfp by the 255.0f vector constant unk_8305A950 before the float->int truncation).

    // Triangle-strip topology id passed to ImRenderer::Render (renderengine PRIMITIVETYPE_TRIANGLESTRIPS).
    const s32 KI_PRIMITIVE_TRIANGLESTRIP = 6;

    // Pack one clamped+scaled float channel (already in 0..255) to a u8 via truncation,
    // matching the X360 fctidz (round-toward-zero float->int) + low-byte extract.
    inline u8 PackChannel(f32 lfScaled0To255)
    {
        return static_cast<u8>(static_cast<s32>(lfScaled0To255));
    }
}

// 0x82446C00 -- chain the base construct, then prime the renderer's own state: the cached
// progress is set to -1 (no value), and the two stage guards + the heap-allocator pointer
// are cleared to zero.
void ProgressBarRenderer::Construct()
{
    CgsGui::CustomRenderComponentInterface::Construct();

    mRenderProgressBarEvent.mProgressPercent = (-1.0f);  // guest *(this+0x14) = -1.0f
    mePrepareStage  = E_PREPARESTAGE_START;                      // guest *(this+0x08) = 0
    meReleaseStage  = E_RELEASESTAGE_START;                      // guest *(this+0x0C) = 0
    mpHeapAllocator = 0;                                   // guest *(this+0x10) = 0
}

// 0x82446E50 -- the renderer's content id (a fixed 64-bit CgsID baked into the function).
CgsID ProgressBarRenderer::GetID() const
{
    // asm assembles 0xA77271B9CC3ADFA6 across r3 (high word A77271B9, low word CC3ADFA6).
    return 0xA77271B9CC3ADFA6ull;
}

// 0x82446C48 -- one-shot prepare step. On the START stage cache the supplied heap allocator
// (the 2nd parameter, asm stores r5) and advance to DONE; on DONE do nothing; any other stage
// value is an error (assert + return false). The queue parameter (1st) and the 2nd allocator
// (3rd) are unused by the ARTIST body.
bool ProgressBarRenderer::Prepare(void* /*lpEventQueueSmall*/, void* lpResourceAllocatorA,
                                  void* lpResourceAllocatorB)
{
    (void)lpResourceAllocatorB;  // 3rd param unused by the ARTIST body (asm never reads r6)

    // ARTIST's stage test is `cmplwi 1 ; blt START ; beq DONE` (0x82446C60): a switch whose START arm falls into
    // DONE; the unknown-stage arm is the conditional streamed assert (ARTIST calls StrStream::StrStream and
    // operator<< out of line at 0x82446C84 / 0x82446C94).
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        // asm: *(this+0x10) = r5 (the FIRST rw::IResourceAllocator*, the 2nd declared param).
        mpHeapAllocator = static_cast<rw::IResourceAllocator*>(lpResourceAllocatorA);
        mePrepareStage  = E_PREPARESTAGE_START;  // redundant guest store *(this+8)=0 before the +1 below
        // falls into DONE

    case E_PREPARESTAGE_DONE:
        mePrepareStage = E_PREPARESTAGE_DONE;  // guest *(this+8) = 1
        return true;

    default:
        CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in ProgressBarRenderer ", CGS_ARTIST_BRNPROGRESSBARRENDERER_FILE, 94);
        return false;
    }
}

// 0x82446CF8 -- one-shot release step. START or DONE advance to DONE; any other stage value is
// an error (assert + return false).
bool ProgressBarRenderer::Release()
{
    // Same switch as Prepare (ARTIST 0x82446D10 `cmplwi 1 ; blt ; beq`, the stream constructor called at 0x82446D34).
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
        meReleaseStage = E_RELEASESTAGE_START;  // redundant guest store *(this+0xC)=0 before the +1 below
        // falls into DONE

    case E_RELEASESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_DONE;  // guest *(this+0xC) = 1
        return true;

    default:
        CGS_ASSERT_STREAM_AT(false, " unknown release stage in ProgressBarRenderer ", CGS_ARTIST_BRNPROGRESSBARRENDERER_FILE, 134);
        return false;
    }
}

// 0x82446DA0 -- receive a GUI event. Asserts the event is non-null, then -- only for the
// render-progress-bar event id -- caches the event's progress percent.
void ProgressBarRenderer::RecvEvent(const void* lpEvent, s32 liEventType)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_BRNPROGRESSBARRENDERER_FILE, 187);

    if (liEventType == KI_EVENT_RENDER_PROGRESS_BAR)
    {
        // asm: this->mRenderProgressBarEvent.mProgressPercent = *(const float*)event
        // (the incoming GuiEventRenderProgressBar's leading mProgressPercent, at event offset 0).
        // DWARF lists no local for the cast: the whole event record is copied (ARTIST 0x82446E40 lwz / stw,
        // an integer copy of the leading word, not an lfs / stfs of the float member).
        mRenderProgressBarEvent = *static_cast<const GuiEventRenderProgressBar*>(lpEvent);
    }
}

// 0x824632C8 (DWARF BrnProgressBarRenderer.cpp:219; locals :229 lpIm3dRenderBuffer, :236 sv4BarRect,
// :237 sv4BackgroundColour, :238 sv4BarColour, :240 lv4BarRect, :241 lfBarWidth) -- draw the loading bar
// once the cached progress is non-negative: a dark background quad over the full rectangle, then a red
// quad whose right edge sits `progress` percent of the way across it (the VecFloat divide by 100.0f is
// DWARF's operator/ and compiles to the reciprocal multiply flt_82002138, 0.01f, ahead of the product).
// The statics' dynamic initialisers
// share one guard word (0x82FB37E0, bits 0..2) over the three rows 0x82FB37D0 / 37C0 / 37B0; the rectangle is
// (flt_8205743C 0.7, flt_82005450 0.9, flt_82004FDC 0.95, 0.95), the colours (0,0,0,1) and (1,0,0,1).
void ProgressBarRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    if ( mRenderProgressBarEvent.mProgressPercent >= 0.0f )
    {
        CgsGraphics::Im3dRenderBufferUntex* lpIm3dRenderBuffer = lpImRenderers->mpIm3dRenderBufferUntex;
        lpIm3dRenderBuffer->BeginRendering();
        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);

        static Vector4 sv4BarRect(0.7f, 0.9f, 0.95f, 0.95f);
        static renderengine::RGBA32 sv4BackgroundColour(0.0f, 0.0f, 0.0f, 1.0f);
        static renderengine::RGBA32 sv4BarColour(1.0f, 0.0f, 0.0f, 1.0f);

        Vector4 lv4BarRect = sv4BarRect;
        f32 lfBarWidth = (lv4BarRect[2] - lv4BarRect[0])
                       * rw::math::vpu::Clamp(mRenderProgressBarEvent.mProgressPercent, 0.0f, 100.0f) / 100.0f;   // 100.0f at 0x820049E0
        lv4BarRect[2] = lv4BarRect[0] + lfBarWidth;

        RenderQuadUntex(lpIm3dRenderBuffer, sv4BarRect, sv4BackgroundColour);
        RenderQuadUntex(lpIm3dRenderBuffer, lv4BarRect, sv4BarColour);

        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lpIm3dRenderBuffer->EndRendering();
    }
}

// 0x8245C828 -- draw one untextured coloured quad. The bounds Vector4 gives the screen
// rectangle (x=left, y=top, z=right, w=bottom); the colour Vector4 holds float RGBA in [0,1].
// Builds the four corners as a triangle strip (TL, BL, TR, BR), packs the shared colour to
// RGBA8, sets the identity transform, and submits the run.
void ProgressBarRenderer::RenderQuadUntex(CgsGraphics::Im3dRenderBufferUntex* lpIm3dRenderBuffer,
                                          const Vector4& lv4Rect,
                                          const renderengine::RGBA32& lv4Colour)
{
    using CgsGraphics::BasicColouredVertex;

    // DWARF's call list opens with ParticleSystem2d::GetRGBA (a header member, inlined here) and ends with
    // RGBA8::RGBA8 over the packed word.
    // FAKEMATCH: DWARF's variable hints (_compile/BrnGuiCustomRendererUnity.cpp:8616) list lVertexList only, so the named
    // colour is not a source fact. ARTIST packs the colour ONCE and stores it in the four vertices; four expansions of
    // GetRGBA without the local score 35.2 (a chained assignment 46.2) against 94.0 here (the function is not exact either
    // way). Searched for a helper that would hold the temporary (round 31): the DWARF call list names GetRGBA,
    // rw::RGBA::RGBA and RGBA8::RGBA8 exactly once each, in that order (one conversion per call, which is what a single
    // computed value gives), and no vertex setter, loop or colour-taking helper; GetRGBA's own scope (CgsParticleSystem2d.h
    // :233) declares no local. So no DWARF-named helper explains the single pack. Verified baseline until a supported form
    // passes both checks.
    const renderengine::RGBA8 lColour(CgsGui::ParticleSystem2d::GetRGBA(lv4Colour));

    // The four corners of the rectangle, as a triangle strip (TL, BL, TR, BR); the rectangle is
    // left = x, top = y, right = z, bottom = w. ARTIST 0x8245C828 reads the eight lanes through `Vector4::operator[]`:
    // each VecFloatRefIndex copies the register and `operator float` reads the lane from the stack (stvx128 v0 ; lfs),
    // as DWARF's call list names (VecFloatRefIndex::operator float). The named-axis GetX() reads in place and does not
    // give this shape. The four vertex colours are four statements (DWARF lists no loop; a loop is not unrolled).
    BasicColouredVertex lVertexList[4];   // DWARF :266
    lVertexList[0].mv3Pos.Set(lv4Rect[0], lv4Rect[1], 0.0f);   // top-left
    lVertexList[1].mv3Pos.Set(lv4Rect[0], lv4Rect[3], 0.0f);   // bottom-left
    lVertexList[2].mv3Pos.Set(lv4Rect[2], lv4Rect[1], 0.0f);   // top-right
    lVertexList[3].mv3Pos.Set(lv4Rect[2], lv4Rect[3], 0.0f);   // bottom-right
    lVertexList[0].mv4Colour = lColour;
    lVertexList[1].mv4Colour = lColour;
    lVertexList[2].mv4Colour = lColour;
    lVertexList[3].mv4Colour = lColour;

    // The identity world transform (rwmath's GetMatrix44_Identity, the four unit rows ARTIST loads from
    // 0x82181500..0x82181530), then the quad as a 4-vertex triangle strip.
    lpIm3dRenderBuffer->SetTransform(rw::math::vpu::GetMatrix44_Identity());
    lpIm3dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(KI_PRIMITIVE_TRIANGLESTRIP),
                               lVertexList, 4);
}
}
