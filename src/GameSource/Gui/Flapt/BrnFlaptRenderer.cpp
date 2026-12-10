#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameSource/Gui/Flapt/BrnFlaptRenderer.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"   // CgsGraphics::Im2d (full def) + ImRenderer<V>::SetProgram + the batch/transform command API
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"     // CgsGraphics::TextRenderer / TextObject (RenderTextField submission)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"           // CGS_ASSERT, CgsDev::Assert::MessageAt
#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"                     // BrnFlapt::Mesh / FlaptFile / FlaptFile::GuiTexture / GuiVertex
#include <cmath>
#define CGS_ARTIST_BRNFLAPTRENDERER_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptRenderer.cpp"
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptRenderer.cpp".

// BrnFlapt::FlaptRenderer member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.
// This TU bodies the constructor, the shader-state accessor, the per-object render entry
// points, and the mask submission path:
//
//   Construct                     @ 0x82472270
//   SetShader                     @ 0x82470718
//   SetSpecialTextureShaderProgram@ 0x8246D748
//   RenderMesh                    @ 0x82470770
//   RenderMask                    @ 0x8246F900
//   RenderTextField               @ 0x82470A10
//
// (The remaining FlaptRenderer methods - StartRenderingFrame / StartDrawingMask /
// PopMask - land in their own TUs in this same file.)
//
// Construct and RenderMask build/apply a CgsGraphics::Im2dTransform through its four
// named Vector4 rows (mOriginXYZ / mRightUp / mColourShift / mColourScale). The X360
// emitted the row construction and the corner transform as hand-VMX (vperm against the
// KV_IM2DTRANSFORMPERMUTECONST_* tables, vmulfp/vmaddfp lane work); this reconstruction
// de-optimises that back into ordinary named-component math, which is what the inlined
// Im2dTransform::Construct / the corner-transform loop were in the original source.

namespace CgsGraphics
{
    // renderengine::PrimitiveType for a triangle strip (X360 RenderMesh passes the
    // literal 6 as the primitive-type argument; same value the font/movie paths use).
    static const u32 KU_PRIMITIVE_TRIANGLE_STRIP = 6u;
}

namespace BrnFlapt
{

// The batch command's "what changed" bitmask, from the DecFIGS DWARF
// (CgsGraphics::ImCommandBatchTransformTextureBlendRender::KU_FLAG_SETTEXTURE = 1,
// KU_FLAG_SETBLEND = 2). The command type itself has no reconstructed home, so the
// two flag values are pinned here against the DWARF rather than reaching into it.
const u8 KU_BATCH_FLAG_SETTEXTURE = 1;
const u8 KU_BATCH_FLAG_SETBLEND   = 2;

// ---- StartRenderingFrame @ 0x82470698 --------------------------------------
void FlaptRenderer::StartRenderingFrame()
{
    mpCurrentTexture = 0;
    mpCurrentBlendState = 0;

    // ARTIST 0x824706B4..0x824706F4 re-reads this->mpImRenderSet->mpIm2dRenderBuffer before each of the three
    // calls (no buffer local); `this` stays in r31.
    mpImRenderSet->mpIm2dRenderBuffer->BeginRendering();
    mpImRenderSet->mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    mpImRenderSet->mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
}

// ---- SetShader @ 0x82470718 ----------------------------------------------
// Cache-then-set the immediate-mode render buffer's vertex/pixel program. The X360
// compares the requested program id against the cached miShaderProgram (a signed
// word, initialised to -1 by Construct); only on a change does it push the
// SetProgram command and update the cache - so a redundant SetShader is a no-op.
//
// X360 call chain for the SetProgram receiver: r11 = this->mpImRenderSet (lwz 0(this)),
// r11 = mpImRenderSet->mpIm2dRenderBuffer (lwz 0(r11)), r3 = r11 + 4. The "+4" is the
// X360 polymorphic ImRenderBuffer<V>'s command-API sub-object offset; on the PC fold
// (Im2dRenderBuffer == Im2d, which derives ImRenderer<Basic2dColouredTexturedVertex>)
// SetProgram is reached as an ordinary base-class method by name, so the offset folds
// away. SetProgram takes the program id as a byte (the X360 sign-extends it with
// extsb before the call); the cache is the full word the caller passed.
void FlaptRenderer::SetShader(s32 liProgramId)
{
    if (liProgramId != miShaderProgram)
    {
        mpImRenderSet->mpIm2dRenderBuffer->SetProgram(static_cast<s8>(liProgramId));
        miShaderProgram = liProgramId;
    }
}

// ---- SetSpecialTextureShaderProgram @ 0x8246D748 -------------------------
// Record the shader program id RenderMesh installs whenever it draws the file's
// "special" (video / runtime-substituted) texture. A one-line field store
// (X360: `stw r4, 0x1C(r3); blr`).
void FlaptRenderer::SetSpecialTextureShaderProgram(s32 liShaderProgram)
{
    miSpecialTextureShaderProgram = liShaderProgram;
}

// ---- RenderMesh @ 0x82470770 ---------------------------------------------
// Draw one mesh of the movie. Resolve its texture (a negative texture id means
// "untextured", and the program is forced back to 0; the texture at index
// muNumTextures-muNumSpecialTextures is the "special" texture, which selects the
// special-texture shader). With the texture+shader chosen, either route the mesh to
// the mask path (mxFlags bit0 set) or batch a static, textured/blended vertex run for
// it through the render buffer - flagging which of the texture/blend states actually
// changed since the last submission so the command only re-binds what it must.
void FlaptRenderer::RenderMesh(const Mesh* lpMesh, const FlaptFile* lpFile)
{
    CGS_ASSERT_AT(lpMesh != 0, "lpMesh", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 198);
    CGS_ASSERT_AT(lpFile != 0, "lpFile", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 199);
    CGS_ASSERT_AT(mpImRenderSet->mpIm2dRenderBuffer != 0, "mpImRenderSet->mpIm2dRenderBuffer", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 200);
    CGS_ASSERT_AT(lpFile->mpaVerts != 0, "lpFile->mpaVerts", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 201);

    bool lbIsSpecialTexture = false;
    renderengine::Texture* lpTexture;

    const s32 liTextureId = lpMesh->miTextureId;   // signed: <0 means "no texture"
    if (liTextureId < 0)
    {
        lpTexture = CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White;
        if (miShaderProgram != 0)
        {
            // Force the program back to 0 directly (bypassing SetShader's cache, then
            // re-syncing the cache), matching the X360.
            mpImRenderSet->mpIm2dRenderBuffer->SetProgram(static_cast<s8>(0));
            miShaderProgram = 0;
        }
    }
    else
    {
        CGS_ASSERT_AT(static_cast<u32>(liTextureId) < lpFile->muNumTextures,
                   "(uint32_t)lpMesh->miTextureId < lpFile->muNumTextures", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 210);

        lpTexture = lpFile->mpapTextures[liTextureId];

        // The special textures occupy the trailing muNumSpecialTextures slots; the X360
        // tests equality against the first of those slots.
        if (liTextureId == static_cast<s32>(lpFile->muNumTextures - lpFile->muNumSpecialTextures))
        {
            lbIsSpecialTexture = true;
            SetShader(miSpecialTextureShaderProgram);
        }
        else
        {
            SetShader(0);
        }
    }

    // A non-special mesh must resolve to a real texture; any mesh without one is
    // skipped (the special texture may legitimately be unbound while its provider
    // component has not produced a frame yet).
    CGS_ASSERT_AT(lbIsSpecialTexture || lpTexture != 0, "lbIsSpecialTexture || lpTexture", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 233);
    if (lpTexture == 0)
    {
        return;
    }

    if ((mxFlags & 1u) != 0)
    {
        RenderMask(lpMesh, lpFile, lpTexture);
        return;
    }

    CGS_ASSERT_AT(static_cast<u32>(lpMesh->muVertOffset + lpMesh->muNumVerts) <= lpFile->muNumVerts,
               "(uint32_t)( lpMesh->muVertOffset + lpMesh->muNumVerts ) <= lpFile->muNumVerts", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 240);

    const renderengine::BlendState* lpBlendState = CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard;

    // Only re-bind the texture/blend state the batch command actually changes.
    u8 luFlags = 0;
    if (mpCurrentBlendState != lpBlendState)
    {
        luFlags = KU_BATCH_FLAG_SETBLEND;
        mpCurrentBlendState = const_cast<renderengine::BlendState*>(lpBlendState);
    }
    if (mpCurrentTexture != lpTexture)
    {
        mpCurrentTexture = lpTexture;
        luFlags |= KU_BATCH_FLAG_SETTEXTURE;
    }

    const FlaptFile::GuiVertex* lpVerts = &lpFile->mpaVerts[lpMesh->muVertOffset];
    const CgsGraphics::Im2dTransform& lrTransform = maTransformStack.Peek();

    mpImRenderSet->mpIm2dRenderBuffer->BatchTransformTextureBlendRenderStatic(
        lrTransform,
        lpTexture,
        lpBlendState,
        static_cast<renderengine::PrimitiveType>(CgsGraphics::KU_PRIMITIVE_TRIANGLE_STRIP),
        lpVerts,
        lpMesh->muNumVerts,
        luFlags);
}

// ---- RenderTextField @ 0x82470A10 ----------------------------------------
// Submit one text field. Set the current transform on the render buffer, reset the
// in-flight shader program (back to 0) and the cached texture/blend state, then hand
// the text object to the bitmap-font TextRenderer, which batches its glyph quads.
void FlaptRenderer::RenderTextField(const CgsGraphics::TextObject* lpTextObject)
{
    // The original BrnFlaptRenderer.cpp lines 363-365 (ARTIST 0x82470A48 / A74 / A9C).
    CGS_ASSERT_AT(lpTextObject != 0, "lpTextObject", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 363);
    CGS_ASSERT_AT(mpImRenderSet->mpIm2dRenderBuffer != 0,
               "mpImRenderSet->mpIm2dRenderBuffer", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 364);
    CGS_ASSERT_AT(mpTextRenderer != 0, "mpTextRenderer", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 365);

    const CgsGraphics::Im2dTransform& lrTransform = maTransformStack.Peek();
    mpImRenderSet->mpIm2dRenderBuffer->SetTransform(lrTransform);

    // the TextRenderer builds is in the field's LOCAL box space; this transform is what
    // carries it onto the banner. Until this round the submit path (RenderStart/RenderEnd)
    // dropped it, so every FLAPT text field landed at its authored box origin read as raw
    // screen pixels -- which is why the HUD-message banner's two strings both drew on top
    // of each other in the screen's top-left corner (both boxes author top-left (-2,-2)).
    // Printed in NDC, so a non-degenerate basis and an origin away from (-1,+1) is proof.

    if (miShaderProgram != 0)
    {
        mpImRenderSet->mpIm2dRenderBuffer->SetProgram(static_cast<s8>(0));
        miShaderProgram = 0;
    }

    // The text path leaves the buffer's bound texture/blend state cleared so the next
    // mesh submission re-binds them.
    mpCurrentBlendState = 0;
    mpCurrentTexture = 0;

    static_cast<CgsGraphics::TextRenderer*>(mpTextRenderer)->RenderString(
        mpImRenderSet->mpIm2dRenderBuffer, *lpTextObject);
}

// ---- Construct @ 0x82472270 ----------------------------------------------
// Build the renderer: cache its four collaborators, clear the cached texture/blend/
// shader state, then construct the default screen-space Im2dTransform and seed the
// transform stack with it (after folding in the display aspect ratio). The screen
// transform maps a 1280x720 logical screen onto normalised device coordinates:
//   origin   = (-1, +1)            (screen pixel (0,0) -> NDC top-left)
//   right    = ( 1/640, 0 )        (screen-X span 1280 -> NDC width 2)
//   up       = ( 0, -1/360 )       (screen-Y span 720  -> NDC height 2, Y flipped)
//   colour   : shift 0, scale 1    (identity colour transform)
//
// The X360 packs this with VMX: it scales the rwmath unit basis vectors by the two
// reciprocal half-extents (1/640 = 0.0015625, -1/360 = -0.0027777778) and permutes the
// lanes (vperm against the KV_IM2DTRANSFORMPERMUTECONST_* tables) into the transform's
// mRightUp row, which interleaves the right/up basis as {right.x, right.y, up.x, up.y}
// == the serialised flapt/apt {a,b,c,d} raw order. (The screen transform is DIAGONAL, so
// the vperm lanes cannot distinguish the interleave; the rotation-bearing FLAPTHUD
// keyframe data is the ground truth -- see ComposeDrawTransform's note.) De-optimised
// here to the equivalent named-component writes (the inlined Im2dTransform::Construct).
void FlaptRenderer::Construct(FlaptRenderSet* lpImRenderSet, void* lpTextRenderer,
                              void* lpLanguageManager, const void* lpFonts)
{
    CGS_ASSERT_AT(lpImRenderSet != 0, "lpImRenderSet", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 58);
    CGS_ASSERT_AT(lpTextRenderer != 0, "lpTextRenderer", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 59);
    CGS_ASSERT_AT(lpLanguageManager != 0, "lpLanguageManager", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 60);
    CGS_ASSERT_AT(lpFonts != 0, "lpFonts", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 61);

    mpImRenderSet     = lpImRenderSet;
    mpTextRenderer    = lpTextRenderer;
    mpLanguageManager = lpLanguageManager;
    mpFonts           = const_cast<void*>(lpFonts);

    mpCurrentTexture    = 0;
    mpCurrentBlendState = 0;
    mxFlags             = 0;
    miShaderProgram     = -1;

    // The fixed-capacity stacks both start empty-but-constructed.
    maTransformStack.Construct();
    mMaskMeshCounts.Construct();

    // Build the default screen->NDC transform by named components, then fold the
    // display aspect ratio into it in place.
    const f32 KF_NDC_PER_HALF_WIDTH  =  1.0f / 640.0f;   // 0.0015625
    const f32 KF_NDC_PER_HALF_HEIGHT = -1.0f / 360.0f;   // -0.0027777778 (Y flipped)

    CgsGraphics::Im2dTransform lScreenXForm;

    // Origin: NDC top-left corner.
    lScreenXForm.mOriginXYZ.Set(-1.0f, 1.0f, 0.0f, 0.0f);

    // Right/Up basis interleaved as {right.x, right.y, up.x, up.y}: a pure scale, so the
    // off-diagonal lanes (right.y, up.x) are zero.
    lScreenXForm.mRightUp.SetX(KF_NDC_PER_HALF_WIDTH);    // right.x (m00)
    lScreenXForm.mRightUp.SetY(0.0f);                     // right.y (m10)
    lScreenXForm.mRightUp.SetZ(0.0f);                     // up.x    (m01)
    lScreenXForm.mRightUp.SetW(KF_NDC_PER_HALF_HEIGHT);   // up.y    (m11)

    // Identity colour transform.
    lScreenXForm.mColourShift.Set(0.0f, 0.0f, 0.0f, 0.0f);
    lScreenXForm.mColourScale.Set(1.0f, 1.0f, 1.0f, 1.0f);

    lScreenXForm.TransformByAspectRatio();

    maTransformStack.Push(lScreenXForm);
}

// ---- RenderMask @ 0x8246F900 ---------------------------------------------
// Push a stencil mask region for one mesh quad. Find the quad's min-corner (the vertex
// with both the smallest X and smallest Y) and max-corner (largest X and Y); bias each
// corner's position by the current transform's origin contribution (mRightUp scale x
// mOriginXYZ origin), carry through the per-corner colour and UV, and submit the two
// corner vertices as the mask rectangle through the render buffer's PushMask. Finally
// bump the mesh tally for the active mask.
//
// ARTIST8246FC68..FC80 uses vmaddfp D,A,B,C = A*C+B: diagonal scale times
// each corner, plus origin. The mask corners are already in screen space when
// written; they must not be transformed a second time by the PC command path.
void FlaptRenderer::RenderMask(const Mesh* lpMesh, const FlaptFile* lpFile,
                               const FlaptFile::GuiTexture* lpTexture)
{
    CGS_ASSERT_AT(lpMesh != 0, "lpMesh", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 294);
    CGS_ASSERT_AT(lpFile != 0, "lpFile", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 295);
    CGS_ASSERT_AT(lpTexture != 0, "lpTexture", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 296);
    CGS_ASSERT_AT((mxFlags & 1u) != 0, "IsRenderingMask()", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 297);
    CGS_ASSERT_AT(!mMaskMeshCounts.IsEmpty(), "!mMaskMeshCounts.IsEmpty()", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 298);

    // Mask meshes must be quads (the strip is a single 4-vertex rectangle).
    CGS_ASSERT_AT(lpMesh->muNumVerts == 4, "Mask meshes need to be quads", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 305);

    const FlaptFile::GuiVertex* lpVerts = &lpFile->mpaVerts[lpMesh->muVertOffset];

    // Min-corner (smallest x AND y) and max-corner (largest x AND y), seeded from vertex 0.
    FlaptFile::GuiVertex lMinVert = lpVerts[0];
    FlaptFile::GuiVertex lMaxVert = lpVerts[0];
    for (u32 luVert = 1; luVert < lpMesh->muNumVerts; ++luVert)
    {
        const FlaptFile::GuiVertex& lrVert = lpVerts[luVert];
        if (lrVert.mv2Pos.x <= lMinVert.mv2Pos.x && lrVert.mv2Pos.y <= lMinVert.mv2Pos.y)
        {
            lMinVert = lrVert;
        }
        else if (lrVert.mv2Pos.x >= lMaxVert.mv2Pos.x && lrVert.mv2Pos.y >= lMaxVert.mv2Pos.y)
        {
            lMaxVert = lrVert;
        }
    }

    const CgsGraphics::Im2dTransform& lrTransform = maTransformStack.Peek();

    CgsGraphics::Basic2dColouredTexturedVertex laMaskVerts[2];

    __vector4 lMinPosition = __vspltisw(0);
    lMinPosition.x = lMinVert.mv2Pos.x;
    lMinPosition.y = lMinVert.mv2Pos.y;
    __vector4 lMaxPosition = __vspltisw(0);
    lMaxPosition.x = lMaxVert.mv2Pos.x;
    lMaxPosition.y = lMaxVert.mv2Pos.y;
    __vector4 lScale = __vspltisw(0);
    lScale.x = lrTransform.mRightUp.GetX().GetFloat();
    lScale.y = lrTransform.mRightUp.GetW().GetFloat();
    const __vector4 lMinTransformed = __vmaddfp(lScale, lMinPosition, lrTransform.mOriginXYZ.GetVector());
    const __vector4 lMaxTransformed = __vmaddfp(lScale, lMaxPosition, lrTransform.mOriginXYZ.GetVector());
    laMaskVerts[0].mv2Pos.x = lMinTransformed.x;
    laMaskVerts[0].mv2Pos.y = lMinTransformed.y;
    laMaskVerts[0].mv4Colour = lMinVert.mv4Colour;
    laMaskVerts[0].mv2Tex0UV = lMinVert.mv2Tex0UV;
    laMaskVerts[1].mv2Pos.x = lMaxTransformed.x;
    laMaskVerts[1].mv2Pos.y = lMaxTransformed.y;
    laMaskVerts[1].mv4Colour  = lMaxVert.mv4Colour;
    laMaskVerts[1].mv2Tex0UV  = lMaxVert.mv2Tex0UV;

    mpImRenderSet->mpIm2dRenderBuffer->PushMask(
        const_cast<renderengine::Texture*>(lpTexture), laMaskVerts);

    // Count this mesh against the currently-open mask.
    ++mMaskMeshCounts[mMaskMeshCounts.GetLength() - 1];
}

// ---- StartDrawingMask / PopMask ------------------------------------------
// ARTIST StartDrawingMask8246FD20 / PopMask8246FE80. Each layer tallies the
// number of mask meshes actually drawn; a disabled or transparent mask child
// leaves its count zero and must emit no GPU pop.

// StartDrawingMask : begin defining a mask shape. Flag the renderer into the mask path and
// open a fresh mesh tally for this mask (RenderMask bumps it per mask mesh).
void FlaptRenderer::StartDrawingMask()
{
    CGS_ASSERT_STREAM_AT((mxFlags & 1u) == 0, "Can't draw multiple masks simultaneously!", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 390);
    CGS_ASSERT_STREAM_AT(!mMaskMeshCounts.IsFull(), "Run out of masks to add!", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 391);
    mxFlags |= 1u;
    mMaskMeshCounts.Push(static_cast<u16>(0));
}

// 8246FF4C..FF8C: emit exactly the top layer's mesh count, then pop that tally.
// The movie-clip walk has already cleared the mask-drawing flag.
void FlaptRenderer::PopMask()
{
    CGS_ASSERT_STREAM_AT(!mMaskMeshCounts.IsEmpty(), "Run out of masks to pop!", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 423);
    for (u32 luMesh = 0; luMesh < mMaskMeshCounts.Peek(); ++luMesh)
        mpImRenderSet->mpIm2dRenderBuffer->PopMask();
    mMaskMeshCounts.Pop();
}

}
