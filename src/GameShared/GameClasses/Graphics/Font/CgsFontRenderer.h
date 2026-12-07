#ifndef CGS_FONT_RENDERER_H
#define CGS_FONT_RENDERER_H

#include "types.hpp"
#include "rw/core/base/detail/hosttype.h"                      // rw::RGBA
#include "GameShared/GameClasses/Fonts/CgsFont.h"   // CgsResource::Font, CgsUtf8
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"  // Im2dVertex
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h"  // Im2dRenderBuffer (RenderStart/SetState/RenderEnd)

namespace renderengine { class TextureState; class BlendState; }   // RenderBufferSetTextureState / SetBlendState bind them

// CgsGraphics::TextObject + TextRenderer -- the resource-font (bitmap) text path. A TextObject
// describes one piece of text (which Font, colour, screen rect, alignment, the multiline / italic /
// background / border / gradient / drop-shadow / emboss options); TextRenderer turns it into Im2d
// quads. This is the path CgsDev::Debug2DImmediateRender::DrawText takes when a font BUNDLE is
// loaded (the no-bundle fallback is the built-in CgsVectorFont). Layout + bodies recovered from the
// DecFIGS PS3 header (Graphics/Font/CgsFontRenderer.h) and the X360 ARTIST bodies. X360 field offsets
// noted; pointers widen on the x64 target.

// CgsResource::SafeResourceHandle<T> is defined in CgsFont.h (included above).

namespace CgsGraphics
{
    using rw::RGBA;     // DWARF CgsFontRenderer.h:34-221: the colours are rw::RGBA

    // DWARF CgsFontRenderer.h:105 / :106 type the text box corners `BasicColouredTexturedVertex::Vector2U_32`, the SDK's
    // rw::math::fpu::Vector2Template<float> (the same type as Basic2dColouredVertex::Vector2); the tree had a {mX, mY}
    // fork named TextVector2.

    // Im2dRenderBuffer / Im3dRenderBuffer come from CgsImRenderBuffer.h (the canonical render buffer).

    // The four corner colours for a text background quad.
    struct TextBackground
    {
        RGBA mTopLeft;
        RGBA mTopRight;
        RGBA mBottomLeft;
        RGBA mBottomRight;
    };

    // CgsGraphics::TextObject -- field order + offsets from X360 TextObject::Construct (0x827EEE70).
    struct TextObject
    {
        enum ETextAlignment
        {
            E_ALIGNMENT_START  = 0,
            E_ALIGNMENT_LEFT   = 1,
            E_ALIGNMENT_CENTER = 2,
            E_ALIGNMENT_RIGHT  = 3,
            E_ALIGNMENT_COUNT  = 4
        };

        CgsResource::SafeResourceHandle<CgsResource::Font> mpFont;  // X360 +0x00 (8 bytes)
        f32           mfFontHeight;             // +0x08
        f32           mfAutosizedFontHeight;    // +0x0C
        f32*          mpfCurrentFontHeight;     // +0x10 (-> mfFontHeight by default)
        RGBA          mTextColour;              // +0x14
        Basic2dColouredVertex::Vector2 mv2TopLeft;      // +0x18 (DWARF :105)
        Basic2dColouredVertex::Vector2 mv2BottomRight;  // +0x20 (DWARF :106)
        f32           mfCharSpacingMultiplier;  // +0x28
        s32           meAlignment;              // +0x2C (ETextAlignment)
        s32           mbMultiLine;              // +0x30
        s32           mbWordWrap;               // +0x34
        s32           mbItalic;                 // +0x38
        s32           mbBackground;             // +0x3C
        s32           mbBorder;                 // +0x40
        bool          mbGradient;               // +0x44
        bool          mbDropShadow;             // +0x45
        bool          mbEmbossed;               // +0x46
        TextBackground mBackgroundColours;      // +0x48 (16 bytes)
        RGBA          mDropShadowColour;        // +0x58
        RGBA          mBorderColour;            // +0x5C
        RGBA          mGradientColour1;         // +0x60
        RGBA          mGradientColour2;         // +0x64
        const RGBA*   mpAlternateTextColours;   // +0x68 (Construct arg)
        s32           miNumAlternateColours;    // +0x6C (Construct arg)
        f32           mfStringWidth;            // +0x70 (-1 = not yet measured)
        const CgsResource::CgsUtf8* mpUtf8String; // +0x74
        bool          mbAutosize;               // +0x78

        // X360 TextObject::Construct (0x827EEE70): set the defaults (alignment LEFT, colours white,
        // char-spacing 1.0, string-width -1, font = the default handle); alt-colour args stored.
        void Construct(const RGBA* lpAlternateColours, s32 liNumAlternateColours);

        // DWARF CgsFontRenderer.h:131 / :134, header-inline: ARTIST reads the table and the count in place at every glyph of
        // RenderStringInternal (0x82800464..0x82800474, 0x828000E0..).
        RGBA GetAlternateColour(s32 liIndex) const { return mpAlternateTextColours[liIndex]; }
        s32 GetNumAlternateColours() const { return miNumAlternateColours; }

        // Autosize the font height to fit mv2TopLeft..mv2BottomRight (X360 0x827EEF58). Body deferred.
        void CalculateAutosizing();

        // DWARF CgsFontRenderer.h:146 / :153, header-inline: ARTIST expands both in Debug2DImmediateRender::DrawText
        // (0x82823EA4..0x82823EC4 and 0x82823F84..0x82823F9C): the store, then the autosize refresh when the flag is set
        // (`cmplwi 1`, a comparison with true).
        void SetText(const CgsResource::CgsUtf8* lpUtf8String)
        {
            mpUtf8String = lpUtf8String;
            if (mbAutosize == true)
            {
                CalculateAutosizing();
            }
        }
        void SetStringWidth(f32 lfStringWidth)
        {
            mfStringWidth = lfStringWidth;
            if (mbAutosize == true)
            {
                CalculateAutosizing();
            }
        }
        const CgsResource::CgsUtf8* GetText() const { return mpUtf8String; }   // DWARF h:149
        f32 GetStringWidth() const { return mfStringWidth; }                   // DWARF h:156 (ARTIST 0x827FF9F0 `lfs f30, 0x70(r27)`)

        // Count the wrapped lines of mpUtf8String laid out in this object's box, and return
        // (via lppLine) the start of line luStartLine (1-based). X360 0x827F7C10. Returns 1
        // when the object is single-line / has no multiline+wordwrap flags set. Used by the
        // credits renderer (RecalculateParagraphs) to size each paragraph and by CgsAptString.
        u32 GetNumLinesAndStartLine(u32 luStartLine, const CgsResource::CgsUtf8** lppLine) const;

    private:
        // DWARF CgsFontRenderer.h:164 / :165, `extern const float32_t` in the private section; defined in
        // CgsFontRenderer.cpp (ARTIST 0x820D4C68 = 15.0, 0x820D4C6C = 5.0).
        static const f32 KF_MIN_AUTOSIZED_FONT_SIZE;
        static const f32 KF_MIN_AUTOSIZED_SLACK_SPACE;
    };

    // CgsGraphics::TextRenderer -- batches a TextObject's glyphs into Im2d vertices and submits them.
    // Layout from the DecFIGS PS3 header (CgsFontRenderer.h); the temp-vertex scratch is sized to
    // KU_MAX_VERTICES. One slot ([1]) per EImRenderingType.
    struct TextRenderer
    {
        enum EImRenderingType
        {
            EImRenderingType_Buffered = 0,
            EImRenderingType_Num      = 1
        };

        static const u32 KU_MAX_VERTICES = 1536;

        typedef CgsGraphics::Basic2dColouredTexturedVertex Im2dVertex;

        // Construct @0x827E9D98 -- zero the render-buffer pointers + the per-type vertex slot state
        // (the object is otherwise POD; the temp-vertex scratch needs no init). Called by
        // CgsGui::ViewModule::Construct as part of the GUI-IO render context bring-up.
        void Construct();

        // Render one text object's string into the given Im2d buffer. X360 0x82801998: stashes the
        // buffer, runs RenderStringInternal (Buffered), clears the buffer pointer.
        void RenderString(Im2dRenderBuffer* lpRenderBuffer, const TextObject& lrTextObject);
        // ARTIST828019E8: the same glyph builder, widened into the 3D command buffer.
        void RenderString(Im3dRenderBuffer* lpRenderBuffer, const TextObject& lrTextObject);

        // Render the text object's string clipped and faded to a vertical window (DWARF CgsFontRenderer.h:313):
        // each glyph quad is cut at lfTopFadeStart and lfBottomFadeEnd, fades in over [lfTopFadeStart, lfTopFadeEnd]
        // and out over [lfBottomFadeStart, lfBottomFadeEnd]. X360 0x82800798 -- the same per-line / per-glyph layout
        // as RenderStringInternal. Used by the scrolling credits renderer (RenderComponent).
        void RenderStringFadingY(Im2dRenderBuffer* lpRenderBuffer, const TextObject& lrTextObject,
                                 f32 lfTopFadeStart, f32 lfTopFadeEnd,
                                 f32 lfBottomFadeStart, f32 lfBottomFadeEnd);

    private:
        // DWARF CgsFontRenderer.h:351, defined in CgsFontRenderer.cpp:395: the italic shear of one glyph quad (inlined by ARTIST).
        void ItaliciseVertices(Im2dVertex* lpVertices, f32 lfBottomEdge);

        // The glyph-quad builder (X360 0x827FF670). Translated from the PPC asm (the Hex-Rays output
        // is VPU-garbled); the body is written in passes.
        void RenderStringInternal(const TextObject& lrTextObject, EImRenderingType leType);

        // Re-submit the glyph run the current line just laid out (mapaVertices[leType],
        // mauVertexCount[leType]) offset by the console's 2D drop-shadow offset and recoloured
        // to *lpDropShadowColour, BEFORE the main pass. X360 0x827FD968; called from
        // RenderStringInternal @0x827FFF50 when TextObject::mbDropShadow is set.
        void RenderDropShadow(const RGBA& lDropShadowColour, EImRenderingType leType);

        // DWARF CgsFontRenderer.h:365 (X360 0x827FE050, an export hole: the console's body has no name in the image).
        void RenderEmboss(EImRenderingType leRenderingType);

        // DWARF CgsFontRenderer.h: the rectangle passes (X360 0x827FE5A0 / 0x827FE730). The rectangle corners are
        // BasicColouredTexturedVertex::Vector2U_32 there, a two-float vector.
        // The corners are taken by value (DWARF's mangled names carry the class by value): RenderStringInternal builds two stack copies
        // of the object's corners per call.
        void RenderBackground(Basic2dColouredVertex::Vector2 lTopLeft, Basic2dColouredVertex::Vector2 lBottomRight, const TextBackground& lBackground, EImRenderingType leRenderingType);
        void RenderBorder(Basic2dColouredVertex::Vector2 lTopLeft, Basic2dColouredVertex::Vector2 lBottomRight, RGBA lBorderColour, EImRenderingType leRenderingType);

        // Vertex-buffer helpers the glyph emit drives (X360 TextRenderer privates). RenderBufferRenderStart
        // reserves luVertexCount verts (returns the write pointer), RenderBufferRenderEnd submits them as
        // a primitive, RenderBufferSetTextureState binds the font atlas. Bodies are a follow-on pass.
        Im2dVertex* RenderBufferRenderStart(u32 luNumVertices, EImRenderingType leRenderingType);
        void        RenderBufferRenderEnd(u32 luPrimitiveType, const Im2dVertex* lpVertices, u32 luVertexCount, EImRenderingType leType);
        void        RenderBufferSetTextureState(const renderengine::TextureState* lpTextureState, EImRenderingType leType);
        void        RenderBufferSetBlendState(const renderengine::BlendState* lpBlendState, EImRenderingType leType);

        Im2dRenderBuffer* mpIm2dRenderBuffer;                    // X360 +0x00
        Im3dRenderBuffer* mpIm3dRenderBuffer;                    // X360 +0x04
        u32               mauVertexCount[1];                     // X360 +0x08
        Im2dVertex*       mapaVertices[1];                       // X360 +0x0C
        bool              mabTempVerticesInUse[1];               // X360 +0x10 (+pad)
        Im2dVertex        maaTempVertices[1][KU_MAX_VERTICES];   // X360 +0x14

    };
}

#endif
