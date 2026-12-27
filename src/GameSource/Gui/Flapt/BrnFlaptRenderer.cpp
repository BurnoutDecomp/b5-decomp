#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameSource/Gui/Flapt/BrnFlaptRenderer.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"   // CgsGraphics::Im2d (full def) + ImRenderer<V>::SetProgram + the batch/transform command API
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"     // CgsGraphics::TextRenderer / TextObject (RenderTextField submission)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"           // CGS_ASSERT, CgsDev::Assert::MessageAt
#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"                     // BrnFlapt::Mesh / FlaptFile / FlaptFile::GuiTexture / GuiVertex
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVector2_XAxis / GetVector2_YAxis
#include "rw/math/vpu/vector2_operation.h"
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

// DWARF BrnFlaptRenderer.cpp:120: ARTIST expands it in FlaptManager::Render 0x82472958..0x82472970.
void FlaptRenderer::EndRenderingFrame()
{
    mpImRenderSet->mpIm2dRenderBuffer->EndRendering();
    mpCurrentTexture = 0;
    mpCurrentBlendState = 0;
}

// ---- SetShader @ 0x82470718 ----------------------------------------------
// Cache-then-set the immediate-mode render buffer's vertex/pixel program. The X360
// compares the requested program id against the cached miCurrentShader (a signed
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
    if (liProgramId != miCurrentShader)
    {
        mpImRenderSet->mpIm2dRenderBuffer->SetProgram(static_cast<s8>(liProgramId));
        miCurrentShader = liProgramId;
    }
}

// ---- SetSpecialTextureShaderProgram @ 0x8246D748 -------------------------
// Record the shader program id RenderMesh installs whenever it draws the file's
// "special" (video / runtime-substituted) texture. A one-line field store
// (X360: `stw r4, 0x1C(r3); blr`).
void FlaptRenderer::SetSpecialTextureShaderProgram(s32 liShaderProgram)
{
    miSpecialTextureShader = liShaderProgram;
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

    const FlaptFile::GuiTexture* lpTexture;
    bool lbIsSpecialTexture = false;
    if (lpMesh->miTextureId >= 0)
    {
        CGS_ASSERT_AT(static_cast<u32>(lpMesh->miTextureId) < lpFile->muNumTextures,
                      "(uint32_t)lpMesh->miTextureId < lpFile->muNumTextures", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 210);
        lpTexture = lpFile->mpapTextures[lpMesh->miTextureId];

        // The special textures occupy the last muNumSpecialTextures slots; the console tests the first of those only.
        if (static_cast<u32>(lpMesh->miTextureId) != lpFile->muNumTextures - lpFile->muNumSpecialTextures)
        {
            SetShader(0);
        }
        else
        {
            lbIsSpecialTexture = true;
            SetShader(miSpecialTextureShader);
        }
    }
    else
    {
        lpTexture = CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White;
        SetShader(0);
    }

    // A special texture may still be unbound: its provider has not produced a frame yet.
    CGS_ASSERT_AT(lbIsSpecialTexture || lpTexture, "lbIsSpecialTexture || lpTexture", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 233);
    if (lpTexture != 0)
    {
        if (!IsRenderingMask())
        {
            CGS_ASSERT_AT(static_cast<u32>(lpMesh->muVertOffset + lpMesh->muNumVerts) <= lpFile->muNumVerts,
                          "(uint32_t)( lpMesh->muVertOffset + lpMesh->muNumVerts ) <= lpFile->muNumVerts", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 240);

            const renderengine::BlendState* lpNewBlendState = CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard;
            renderengine::Texture* lpNewTexture = const_cast<renderengine::Texture*>(lpTexture);

            // Only re-bind the texture / blend state that changes.
            u8 luFlags = 0;
            if (mpCurrentBlendState != lpNewBlendState)
            {
                luFlags |= KU_BATCH_FLAG_SETBLEND;
                mpCurrentBlendState = lpNewBlendState;
            }
            if (mpCurrentTexture != lpNewTexture)
            {
                luFlags |= KU_BATCH_FLAG_SETTEXTURE;
                mpCurrentTexture = lpNewTexture;
            }

            mpImRenderSet->mpIm2dRenderBuffer->BatchTransformTextureBlendRenderStatic(
                mTransformStack.Peek(),
                lpNewTexture,
                lpNewBlendState,
                static_cast<renderengine::PrimitiveType>(CgsGraphics::KU_PRIMITIVE_TRIANGLE_STRIP),
                &lpFile->mpaVerts[lpMesh->muVertOffset],
                lpMesh->muNumVerts,
                luFlags);
        }
        else
        {
            RenderMask(lpMesh, lpFile, lpTexture);
        }
    }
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

    const CgsGraphics::Im2dTransform& lrTransform = mTransformStack.Peek();
    mpImRenderSet->mpIm2dRenderBuffer->SetTransform(lrTransform);

    // the TextRenderer builds is in the field's LOCAL box space; this transform is what
    // carries it onto the banner. Until this round the submit path (RenderStart/RenderEnd)
    // dropped it, so every FLAPT text field landed at its authored box origin read as raw
    // screen pixels -- which is why the HUD-message banner's two strings both drew on top
    // of each other in the screen's top-left corner (both boxes author top-left (-2,-2)).
    // Printed in NDC, so a non-degenerate basis and an origin away from (-1,+1) is proof.

    if (miCurrentShader != 0)
    {
        mpImRenderSet->mpIm2dRenderBuffer->SetProgram(static_cast<s8>(0));
        miCurrentShader = 0;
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
    mpFonts           = lpFonts;

    mxFlags             = 0;
    mpCurrentTexture    = 0;
    mpCurrentBlendState = 0;
    miCurrentShader     = -1;

    // The fixed-capacity stacks both start empty-but-constructed.
    mTransformStack.Construct();
    mMaskMeshCounts.Construct();

    // A 1280 x 720 screen in normalised device coordinates: origin top left, y down.
    CgsGraphics::Im2dTransform lScreenXForm;
    lScreenXForm.Construct(rw::math::vpu::Vector2(-1.0f, 1.0f),
                           rw::math::vpu::GetVector2_XAxis() * (2.0f / 1280.0f),    // 0x8203A474
                           rw::math::vpu::GetVector2_YAxis() * (-2.0f / 720.0f),    // 0x8203A478
                           0.0f,
                           rw::math::vpu::GetVector4_Zero(),
                           rw::math::vpu::GetVector4_One());
    lScreenXForm.TransformByAspectRatio();

    mTransformStack.Push(lScreenXForm);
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
    CGS_ASSERT_AT(IsRenderingMask(), "IsRenderingMask()", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 297);
    CGS_ASSERT_AT(!mMaskMeshCounts.IsEmpty(), "!mMaskMeshCounts.IsEmpty()", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 298);

    const FlaptFile::GuiVertex* lpMeshVerts = &lpFile->mpaVerts[lpMesh->muVertOffset];
    CGS_ASSERT_STREAM_AT(lpMesh->muNumVerts == 4, "Mask meshes need to be quads; this one has " << lpMesh->muNumVerts << " verts", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 305);

    FlaptFile::GuiVertex laMaskVerts[2];

    // The corner with the smallest x and y, and the one with the largest.
    u32 luVert;
    FlaptFile::GuiVertex lMinVert = lpMeshVerts[0];
    FlaptFile::GuiVertex lMaxVert = lpMeshVerts[0];
    for (luVert = 1; luVert < lpMesh->muNumVerts; ++luVert)
    {
        const FlaptFile::GuiVertex* lpVert = &lpMeshVerts[luVert];
        if (lpVert->mv2Pos.X() <= lMinVert.mv2Pos.X() && lpVert->mv2Pos.Y() <= lMinVert.mv2Pos.Y())
        {
            lMinVert = *lpVert;
        }
        else if (lpVert->mv2Pos.X() >= lMaxVert.mv2Pos.X() && lpVert->mv2Pos.Y() >= lMaxVert.mv2Pos.Y())
        {
            lMaxVert = *lpVert;
        }
    }

    // The mask corners are written in screen space: diagonal scale times the corner, plus the origin (0x8246FC68..FC80).
    const CgsGraphics::Im2dTransform& lTransform = mTransformStack.Peek();
    lMinVert.mv2Pos.Set(lMinVert.mv2Pos.X() * lTransform.mRightUp.GetX() + lTransform.mOriginXYZ.GetX(),
                        lMinVert.mv2Pos.Y() * lTransform.mRightUp.GetW() + lTransform.mOriginXYZ.GetY());
    laMaskVerts[0] = lMinVert;

    lMaxVert.mv2Pos.Set(lMaxVert.mv2Pos.X() * lTransform.mRightUp.GetX() + lTransform.mOriginXYZ.GetX(),
                        lMaxVert.mv2Pos.Y() * lTransform.mRightUp.GetW() + lTransform.mOriginXYZ.GetY());
    laMaskVerts[1] = lMaxVert;

    mpImRenderSet->mpIm2dRenderBuffer->PushMask(const_cast<renderengine::Texture*>(lpTexture), laMaskVerts);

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

// DWARF BrnFlaptRenderer.cpp:407 (PS3 :409): ARTIST expands it in MovieClipInstance::Render 0x824720A0..0x824720D0.
void FlaptRenderer::StopDrawingMask()
{
    CGS_ASSERT_AT(IsRenderingMask(), "IsRenderingMask()", CGS_ARTIST_BRNFLAPTRENDERER_FILE, 409);
    mxFlags &= ~1;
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
