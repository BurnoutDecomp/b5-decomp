#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"   // IncrementUtf8Pointer
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT (RenderDropShadow's two console asserts)

#include "SDKs/EATech/include/cmn/renderengine/types.h"   // renderengine::RGBA8: the vertex colour word
#include "rw/math/fpu/vector2_operation.h"                // fpu::operator+ (RenderBorder / RenderDropShadow corner sums)
#include "rw/math/fpu/scalar_operation.h"                 // fpu::Max (CalculateAutosizing)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"    // GetVecFloat_Zero (RenderBufferRenderEnd's z lane)
#include <cmath>    // fabsf
#define CGS_ARTIST_CGSFONTRENDERER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Font/CgsFontRenderer.cpp"
// CgsGraphics::TextObject + TextRenderer bodies (faithful X360 ARTIST ports):
//   TextObject::Construct       0x827EEE70
//   TextRenderer::RenderString  0x82801998
//   TextRenderer::RenderStringInternal  0x827FF670  (translated from the PPC asm -- the Hex-Rays
//       output was VPU-garbled; see progress/scratch_dossiers/rsi_notes.md for the full decode)

namespace CgsGraphics
{
    // DWARF CgsFontRenderer.cpp:41 K_COLOUR_BLACK: the colour the TextObject ctor fills in, read from
    // .data 0x82F30FDC = 0xFF000000 (opaque black) at every store of TextObject::Construct 0x827EEEC4..
    const RGBA K_COLOUR_BLACK(0, 0, 0, 255);

    // DWARF CgsFontRenderer.cpp:42 K_COLOUR_WHITE, .data 0x82F30FE0 = 0xFFFFFFFF: the first RenderEmboss pass colours every
    // copied vertex with it (ARTIST 0x827FE130 reads the word from memory).
    const RGBA K_COLOUR_WHITE(255, 255, 255, 255);

    // DWARF CgsFontRenderer.cpp:421, namespace CgsGraphics, printed without `extern`: a file-local helper,
    // `RGBA Interpolate(RGBA, RGBA, float32_t)`. ARTIST 0x827E9DB8 (324 B, frameless, no .pdata record) keeps it
    // out of line: RenderStringInternal calls it at 0x8280036C / 0x828003AC and RenderStringFadingY at
    // 0x8280150C / 0x8280154C (the gradient colour pair of a glyph quad). It lerps each channel of two packed
    // colours on a 0..1 scale and truncates to a byte: (b/255 - a/255) * t + a/255, times 255.
    // The gradient branches of RenderStringInternal and RenderStringFadingY call it (the glyph's top and bottom colours).
    static RGBA Interpolate(RGBA lColour0, RGBA lColour1, f32 lfInterpolation)
    {
        const f32 lfAlpha0 = static_cast<f32>(lColour0.GetAlpha()) * (1.0f / 255.0f);
        const f32 lfBlue0  = static_cast<f32>(lColour0.GetBlue())  * (1.0f / 255.0f);
        const f32 lfGreen0 = static_cast<f32>(lColour0.GetGreen()) * (1.0f / 255.0f);
        const f32 lfRed0   = static_cast<f32>(lColour0.GetRed())   * (1.0f / 255.0f);
        const f32 lfAlpha  = ((static_cast<f32>(lColour1.GetAlpha()) * (1.0f / 255.0f)) - lfAlpha0) * lfInterpolation + lfAlpha0;
        const f32 lfBlue   = ((static_cast<f32>(lColour1.GetBlue())  * (1.0f / 255.0f)) - lfBlue0)  * lfInterpolation + lfBlue0;
        const f32 lfGreen  = ((static_cast<f32>(lColour1.GetGreen()) * (1.0f / 255.0f)) - lfGreen0) * lfInterpolation + lfGreen0;
        const f32 lfRed    = ((static_cast<f32>(lColour1.GetRed())   * (1.0f / 255.0f)) - lfRed0)   * lfInterpolation + lfRed0;
        return RGBA(static_cast<u8>(lfRed * 255.0f), static_cast<u8>(lfGreen * 255.0f),
                    static_cast<u8>(lfBlue * 255.0f), static_cast<u8>(lfAlpha * 255.0f));
    }

    // DWARF CgsFontRenderer.cpp:462, namespace CgsGraphics, printed without `extern`: a file-local `RGBA8 Min(RGBA8, RGBA8)`.
    // ARTIST expands it at the glyph's gradient colour (0x82800410..0x82800440): the first colour is kept only when each of
    // its red, green and blue is below the other's (alpha is not compared); otherwise the second colour is the result.
    static renderengine::RGBA8 Min(renderengine::RGBA8 lColour0, renderengine::RGBA8 lColour1)
    {
        if (lColour0.GetRed() < lColour1.GetRed() &&
            lColour0.GetGreen() < lColour1.GetGreen() &&
            lColour0.GetBlue() < lColour1.GetBlue())
        {
            return lColour0;
        }
        return lColour1;
    }

    // DWARF CgsFontRenderer.cpp:487, namespace CgsGraphics, printed without `extern`: a file-local `RGBA8 Neg(RGBA8)`.
    // ARTIST expands it in RenderEmboss's second pass (0x827FE378..0x827FE3D0, `subfic rN, rN, 0xff` per colour channel,
    // then `li r5, 0xff` for the alpha): each of red, green and blue is inverted, the result is opaque.
    static renderengine::RGBA8 Neg(renderengine::RGBA8 lColour)
    {
        return renderengine::RGBA8(static_cast<u8>(255 - lColour.GetRed()), static_cast<u8>(255 - lColour.GetGreen()),
                                   static_cast<u8>(255 - lColour.GetBlue()), 255);
    }

    // DWARF CgsFontRenderer.cpp:76 `const float32_t KF_GRADIENT_SCALE`, read from ARTIST 0x820D4C60 (0.73).
    static const f32 KF_GRADIENT_SCALE = 0.73f;
    // TextObject's private constants (DWARF CgsFontRenderer.h:164 / :165, printed `extern const float32_t`): ARTIST
    // 0x820D4C68 = 15.0, 0x820D4C6C = 5.0, the words after KF_GRADIENT_SCALE and the 35.0 at 0x820D4C64.
    const f32 TextObject::KF_MIN_AUTOSIZED_FONT_SIZE = 15.0f;
    const f32 TextObject::KF_MIN_AUTOSIZED_SLACK_SPACE = 5.0f;

    // X360 0x827EEE70 (DWARF cpp:106; call list SafeResourceHandle<Font>::operator=, two Vector2Template<float>::
    // operator=, ResourceHandle::Construct). Fills the default state: alignment LEFT, char-spacing 1.0, string-width -1
    // (unmeasured), current-height -> mfFontHeight, every colour K_COLOUR_BLACK, font = the null handle; the
    // alternate-colour table args are stored as given. The statement ORDER is the PS3 line table's
    // (TextObject::Construct(const RGBA*, int) 0xAB4C58, CgsFontRenderer.cpp lines 108..144, one statement per
    // line): mpUtf8String :108, the font handle between :108 and :111, mfFontHeight :111, mfAutosizedFontHeight
    // :112, mpfCurrentFontHeight :113, mfStringWidth :114, mTextColour :115, the two corners :117 / :118,
    // mfCharSpacingMultiplier :120, meAlignment :122, then mbBackground :124, mbBorder :125, mbItalic :126,
    // mbMultiLine :127, mbGradient :128, mbWordWrap :129, mbDropShadow :130, mbEmbossed :131, mbAutosize :132,
    // the background corners TL / BL / TR / BR :134..:137 (offsets 0x48 / 0x50 / 0x4C / 0x54), the four colours
    // :138..:141 and the two arguments :143 / :144. Written in that order the XDK's schedule is ARTIST's (exact).
    void TextObject::Construct(const RGBA* lpAlternateColours, s32 liNumAlternateColours)
    {
        mpUtf8String = 0;
        // ARTIST 0x827EEE94..0x827EEE9C reads the two words of the null handle (0x83011A50, the const NULLResourceHandle,
        // never written) and stores them at +4 / +0.
        mpFont = CgsResource::NULLResourceHandle;
        mfFontHeight          = 0.0f;
        mfAutosizedFontHeight = 0.0f;
        mpfCurrentFontHeight  = &mfFontHeight;
        mfStringWidth = -1.0f;
        mTextColour = K_COLOUR_BLACK;
        mv2TopLeft = Basic2dColouredVertex::Vector2(0.0f, 0.0f);
        mv2BottomRight = Basic2dColouredVertex::Vector2(0.0f, 0.0f);
        mfCharSpacingMultiplier = 1.0f;
        meAlignment = E_ALIGNMENT_LEFT;
        mbBackground = 0;
        mbBorder     = 0;
        mbItalic     = 0;
        mbMultiLine  = 0;
        mbGradient   = false;
        mbWordWrap   = 0;
        mbDropShadow = false;
        mbEmbossed   = false;
        mbAutosize   = false;
        mBackgroundColours.mTopLeft     = K_COLOUR_BLACK;
        mBackgroundColours.mBottomLeft  = K_COLOUR_BLACK;
        mBackgroundColours.mTopRight    = K_COLOUR_BLACK;
        mBackgroundColours.mBottomRight = K_COLOUR_BLACK;
        mDropShadowColour = K_COLOUR_BLACK;
        mBorderColour     = K_COLOUR_BLACK;
        mGradientColour1  = K_COLOUR_BLACK;
        mGradientColour2  = K_COLOUR_BLACK;
        mpAlternateTextColours = lpAlternateColours;
        miNumAlternateColours  = liNumAlternateColours;
    }

    // Faithful port of X360 0x827EEF58: pick the autosized font height so the string fits the box
    // width. If the box is already wide enough (boxWidth >= mfStringWidth * mfFontHeight) the height
    // is kept; otherwise it is scaled down and floored at 15.0. Only mfAutosizedFontHeight (+0x0C) is
    // written -- the asm does NOT touch mpfCurrentFontHeight (+0x10).
    void TextObject::CalculateAutosizing()
    {
        // DWARF CgsFontRenderer.cpp:242: locals lfFontHeight :245, lfTextAreaWidth :246 and, inside the shrink branch,
        // lfProportionOver :251; the call list names fpu::Max<float>. KF_MIN_AUTOSIZED_FONT_SIZE / _SLACK_SPACE are
        // TextObject's private constants (h:164 / :165); ARTIST 0x820D4C68 / 0x820D4C6C hold 15.0 / 5.0.
        f32 lfFontHeight = mfFontHeight;
        const f32 lfTextAreaWidth = mv2BottomRight.x - mv2TopLeft.x;
        if (lfTextAreaWidth < mfStringWidth * lfFontHeight)
        {
            const f32 lfProportionOver = (mfStringWidth * lfFontHeight + KF_MIN_AUTOSIZED_SLACK_SPACE) / lfTextAreaWidth;
            lfFontHeight = rw::math::fpu::Max(KF_MIN_AUTOSIZED_FONT_SIZE, lfFontHeight / lfProportionOver);
        }
        mfAutosizedFontHeight = lfFontHeight;
    }

    // Faithful port of X360 0x827F7C10. Counts the wrapped lines of mpUtf8String laid out in
    // this object's box and reports the start of line luStartLine (1-based) via *lppLine. When
    // the object is not both multiline AND word-wrapped (mbWordWrap / mbMultiLine), it is a
    // single line (returns 1). Otherwise it walks the string line-by-line with
    // Font::GetStringStartAndEnd (the same line measurer RenderStringInternal uses), counting a
    // line per embedded newline (when multiline) and a final line per wrapped segment (when
    // word-wrapped), recording the requested line's start pointer along the way.
    u32 TextObject::GetNumLinesAndStartLine(u32 luStartLine, const CgsResource::CgsUtf8** lppLine) const
    {
        using CgsResource::CgsUtf8;

        // mbWordWrap (+0x34) and mbMultiLine (+0x30) must both be set to do line counting.
        if (mbWordWrap == 0 || mbMultiLine == 0)
            return 1;

        const f32 lfWidthInEm =
            (mv2BottomRight.x - mv2TopLeft.x) / *mpfCurrentFontHeight;

        const CgsUtf8* lpCursor = mpUtf8String;
        u32 luNumLines = 1;

        CGS_ASSERT_AT(lppLine != 0, "lppLine != NULL", CGS_ARTIST_CGSFONTRENDERER_FILE, 176);
        *lppLine = lpCursor;

        const CgsResource::Font* lpFont = mpFont.operator->();

        while (*lpCursor != 0)
        {
            bool lbSawNewline = false;
            const CgsUtf8* lpLineStart = lpCursor;
            const CgsUtf8* lpLineEnd   = lpCursor;
            lpFont->GetStringStartAndEnd(lpCursor, lfWidthInEm, &lpLineStart, &lpLineEnd, true);
            lpCursor = lpLineEnd;

            // Multiline: consume the run of CR/LF after the measured line, counting a new line
            // for each LF and recording the requested line's start when it is reached.
            if (mbMultiLine != 0)
            {
                while (true)
                {
                    const CgsUtf8 lcCh = *lpCursor;
                    if (lcCh != 13 && lcCh != 10)
                        break;
                    if (lcCh == 10)
                    {
                        ++luNumLines;
                        lbSawNewline = true;
                        if (luStartLine == luNumLines)
                            *lppLine = lpCursor + 1;
                    }
                    ++lpCursor;
                }
            }

            // Word-wrap: a wrapped (non-newline-terminated) segment also begins a new line.
            if (mbWordWrap != 0)
            {
                if (!lbSawNewline && luStartLine == ++luNumLines)
                    *lppLine = lpCursor;
            }
        }

        return luNumLines;
    }

    // Construct @0x827E9D98 -- zero-init the render-buffer pointers + the single per-type vertex
    // slot state (console: `stw 0` at +0/+4/+8/+0xC, `stb 0` at +0x10). The temp-vertex scratch
    // (maaTempVertices) is deliberately left uninitialised, exactly as the console leaves it.
    void TextRenderer::Construct()
    {
        mpIm2dRenderBuffer      = 0;   // +0x00
        mpIm3dRenderBuffer      = 0;   // +0x04
        mauVertexCount[0]       = 0;   // +0x08
        mapaVertices[0]         = 0;   // +0x0C
        mabTempVerticesInUse[0] = false;   // +0x10
    }

    // Faithful port of X360 0x82801998: render through the Im2d buffer, then clear it.
    void TextRenderer::RenderString(Im2dRenderBuffer* lpRenderBuffer, const TextObject& lrTextObject)
    {
        mpIm2dRenderBuffer     = lpRenderBuffer;
        mpIm3dRenderBuffer     = 0;
        RenderStringInternal(lrTextObject, EImRenderingType_Buffered);
        mpIm2dRenderBuffer = 0;
    }

    // ARTIST828019E8: r4 is the real buffered3D renderer, r5 the TextObject.
    void TextRenderer::RenderString(Im3dRenderBuffer* lpRenderBuffer, const TextObject& lrTextObject)
    {
        mpIm2dRenderBuffer = 0;
        mpIm3dRenderBuffer = lpRenderBuffer;
        RenderStringInternal(lrTextObject, EImRenderingType_Buffered);
        mpIm3dRenderBuffer = 0;
    }

    namespace
    {
        // renderengine::PrimitiveType for a triangle strip (X360 RenderBufferRenderEnd arg = 6).
        const u32 KU_PRIMITIVE_TRIANGLE_STRIP = 6u;

        // DWARF CgsFontRenderer.cpp:36..:39 / :62 / :63. The 2D drop-shadow and emboss offsets are const Vector2U_32 OBJECTS
        // (a class with a constructor: statically initialised data that ARTIST loads from memory at every use, never
        // folded): KAV2_DROPSHADOW_OFFSETS = (2, 3) at .data 0x82F31004 (RenderDropShadow 0x827FD968 adds it to every glyph
        // vertex), KAV2_EMBOSS_OFFSETS = (-0, 1) at 0x82F3100C (RenderEmboss 0x827FE050 adds it to the second pass). The
        // emboss X lane reads 0x80000000 (negative zero): `-KF_EMBOSS_X` with a zero KF_EMBOSS_X (the constant's value is
        // inferred; the sign is the evidence).
        const f32 KF_DROPSHADOW_X = 2.0f;
        const f32 KF_DROPSHADOW_Y = 3.0f;
        const f32 KF_EMBOSS_X = 0.0f;
        const f32 KF_EMBOSS_Y = 1.0f;
        const Basic2dColouredVertex::Vector2 KAV2_DROPSHADOW_OFFSETS(KF_DROPSHADOW_X, KF_DROPSHADOW_Y);
        const Basic2dColouredVertex::Vector2 KAV2_EMBOSS_OFFSETS(-KF_EMBOSS_X, KF_EMBOSS_Y);
        // DWARF :64 `const Vector3U_32 KAV3_DROPSHADOW_OFFSETS`, .data 0x82F31014 = (0.03, 0.03, 0.001): the 3D branch's shift.
        const rw::math::fpu::Vector3Template<f32> KAV3_DROPSHADOW_OFFSETS(0.03f, 0.03f, 0.001f);

        // DWARF CgsFontRenderer.cpp:26..:29 / :34 / :54: the border corners and their offsets. KAV2_BORDER_OFFSETS is
        // non-const (printed without `const` or `extern`), so it is initialised data and ARTIST loads the four
        // offsets from it (0x82F30FE4..0x82F31004 in .data: (-3,-3), (3,-3), (-3,3), (3,3)) instead of folding them.
        const u32 KU_BORDER_TOPLEFT = 0;
        const u32 KU_BORDER_TOPRIGHT = 1;
        const u32 KU_BORDER_BOTTOMLEFT = 2;
        const u32 KU_BORDER_BOTTOMRIGHT = 3;
        const f32 KF_BORDER_WIDTH = 3.0f;
        Basic2dColouredVertex::Vector2 KAV2_BORDER_OFFSETS[4] =
        {
            Basic2dColouredVertex::Vector2(-KF_BORDER_WIDTH, -KF_BORDER_WIDTH),
            Basic2dColouredVertex::Vector2( KF_BORDER_WIDTH, -KF_BORDER_WIDTH),
            Basic2dColouredVertex::Vector2(-KF_BORDER_WIDTH,  KF_BORDER_WIDTH),
            Basic2dColouredVertex::Vector2( KF_BORDER_WIDTH,  KF_BORDER_WIDTH)
        };

        // Write one Im2d vertex. The colour is the vertex word ARTIST builds with renderengine::RGBA8(const RGBA &)
        // (red on top): its channels go to the vertex's r / g / b / a bytes.
        void lEmitVertex(CgsGraphics::Basic2dColouredTexturedVertex& lrVtx,
                         f32 lfX, f32 lfY, f32 lfU, f32 lfV, renderengine::RGBA8 lColour)
        {
            lrVtx.mv2Pos.x    = lfX;
            lrVtx.mv2Pos.y    = lfY;
            lrVtx.mv2Tex0UV.x = lfU;
            lrVtx.mv2Tex0UV.y = lfV;
            lrVtx.mv4Colour = lColour;
        }


    }

    // Translated from the X360 PPC asm (0x827FF670) per rsi_notes.md. Lays each line of the text out as
    // a run of glyph quads (a triangle strip with degenerate connectors), scaled by the font height,
    // coloured by mTextColour / the alternate-colour table (selected by '^N' codes), and submitted to
    // the Im2d buffer with the font's texture state bound.
    //
    // CORE path implemented: scale/layout setup, the per-line loop, the per-glyph quad emit, and the
    // colour codes, plus the DROP-SHADOW pass (0x827FFF1C -> RenderDropShadow @0x827FD968).
    // NOTE (asm branches still not ported): the background/border/emboss passes
    // and the gradient colour interpolation are guarded features -- added in a follow-on; the common
    // (plain coloured text) path is complete. The line measurer Font::GetStringStartAndEnd and the
    // RenderBuffer* helpers are declared; their bodies are the next pass (so this displays once those land).
    void TextRenderer::RenderStringInternal(const TextObject& lrTextObject, EImRenderingType leType)
    {
        using CgsResource::CgsUtf8;     // these live in CgsResource (this TU is in CgsGraphics)
        using CgsResource::FontChar;

        const CgsResource::Font* lpFont = lrTextObject.mpFont.operator->();
        // (X360 asserts here: font set, string set, font->mpTextureState set, valid UTF-8 string.)

        mauVertexCount[leType] = 0;


        const f32 lfFontHeight = *lrTextObject.mpfCurrentFontHeight;
        const f32 lfGlyphX     = lpFont->mScaleUV.x * lfFontHeight;                    // X360 f29
        const f32 lfGlyphY     = lpFont->mScaleUV.y * lfFontHeight;                    // X360 f28
        const f32 lfWidthInEm  = (lrTextObject.mv2BottomRight.x - lrTextObject.mv2TopLeft.x) / lfFontHeight;  // f25

        // Alignment factor (X360 table unk_820D408C+0xBC0[meAlignment]): START/LEFT 0, CENTER 0.5, RIGHT 1.
        static const f32 skafAlignFactor[TextObject::E_ALIGNMENT_COUNT] = { 0.0f, 0.0f, 0.5f, 1.0f };
        const u32 luAlign = (lrTextObject.meAlignment >= 0 && lrTextObject.meAlignment < TextObject::E_ALIGNMENT_COUNT)
                            ? static_cast<u32>(lrTextObject.meAlignment)
                            : static_cast<u32>(TextObject::E_ALIGNMENT_LEFT);
        const f32 lfAlignFactor = skafAlignFactor[luAlign];

        // DWARF cpp:531 / :539 / :540. The gradient's colour ramps over the glyph's height in font units:
        // |height / font->mScaleUV.y * KF_GRADIENT_SCALE| (ARTIST 0x827FF790..0x827FF7AC) and the object's two
        // gradient colours are copied once (0x827FF7C8 / 0x827FF7CC).
        const f32 lfVColourScale = fabsf((lfFontHeight / lpFont->mScaleUV.y) * KF_GRADIENT_SCALE);
        const RGBA lGradientColour1 = lrTextObject.mGradientColour1;
        const RGBA lGradientColour2 = lrTextObject.mGradientColour2;

        f32 lfPenY = lrTextObject.mv2TopLeft.y;
        s32 liColourIndex = -1;
        const CgsUtf8* lpCursor = lrTextObject.mpUtf8String;

        // X360 0x827FF9C0 / 0x827FF9CC: the per-line MEASURE is only reached when the object is
        // multiline or word-wrapped. A plain single-line field takes the fast path below instead --
        // whole string, no measure, no wrap. That gate is what stops an over-long single line from
        // breaking at a space: the apt dynamic-text fields routinely author a box NARROWER than the
        // string (e.g. BrnIntro's $DMV_INTRO_1 "DEPARTMENT OF MOTOR VEHICLES", bMultiLine=0 /
        // bWordWrap=0 in a 286.8-wide box), and they are meant to overflow it, not wrap.
        const bool lbLineWalk = (lrTextObject.mbMultiLine != 0 || lrTextObject.mbWordWrap != 0);

        while (*lpCursor != 0 && lfPenY < lrTextObject.mv2BottomRight.y)
        {
            const CgsUtf8* lpLineStart = lpCursor;
            const CgsUtf8* lpLineEnd   = lpCursor;
            f32 lfLineWidth;
            if (lbLineWalk)
            {
                // Measure the next line; GetStringStartAndEnd gives [start,end) + its width. The
                // console passes word-wrap TRUE unconditionally here (`li r8, 1` @0x827FFB18) --
                // this call is only reached for a multiline / word-wrapped object, so the flag is
                // already known set.
                lfLineWidth = lpFont->GetStringStartAndEnd(lpCursor, lfWidthInEm, &lpLineStart, &lpLineEnd, true);
            }
            else
            {
                // Single-line fast path (X360 0x827FF9D8): the line IS the whole remaining string
                // (CgsUnicode::ByteLength), and its width is the one Prepare already measured
                // (mfStringWidth, +0x70) -- no line measurer, so no wrap is possible.
                lpLineEnd   = lpCursor + CgsUnicode::ByteLength(lpCursor);
                lfLineWidth = lrTextObject.mfStringWidth;
            }

            // Right-aligned text aligns against the SPACED width (X360 0x827FFB28 / 0x827FF9F8: the
            // only alignment for which the console folds mfCharSpacingMultiplier into the measured
            // line width -- the measurers themselves are spacing-unaware).
            if (lrTextObject.meAlignment == TextObject::E_ALIGNMENT_RIGHT)
                lfLineWidth *= lrTextObject.mfCharSpacingMultiplier;

            f32 lfPenX = lrTextObject.mv2TopLeft.x + (lfAlignFactor * (lfWidthInEm - lfLineWidth)) * lfFontHeight;

            // Reserve the strip: 6 verts per non-control char (a slight over-reserve for '^' codes, which
            // is harmless -- mauVertexCount tracks the actual emitted count for submission).
            u32 luGlyphCount = 0;
            for (const CgsUtf8* lpScan = lpLineStart; lpScan < lpLineEnd;
                 lpScan = CgsUnicode::IncrementUtf8Pointer(lpScan))
            {
                if (*lpScan != '^')
                    ++luGlyphCount;
            }

            Im2dVertex* const lpVtxBase = RenderBufferRenderStart(6u * luGlyphCount, leType);
            if (lpVtxBase == 0)
            {
                // [PC guard] the buffered stream is full (RenderStart's graceful-fail
                // path) -- writing the glyph run through the null base would AV. The
                // line is dropped, exactly like the buffer's own rewind semantics.
                break;
            }
            Im2dVertex* lpVtx = lpVtxBase;
            mauVertexCount[leType] = 0;
            // (The console binds the font atlas once per PASS, after the run is laid out --
            // 0x827FFF3C for the drop shadow, 0x827FFF98 for the main pass -- not here.)

            for (const CgsUtf8* lpChar = lpLineStart; lpChar < lpLineEnd; )
            {
                // Colour codes: "^^" ends a colour run (literal caret); "^<digits>" selects an alternate colour.
                if (*lpChar == '^')
                {
                    if (liColourIndex > -1 && lpChar[1] == '^')
                    {
                        liColourIndex = -1;
                        lpChar += 2;
                        continue;
                    }
                    if (lpChar[1] >= '0' && lpChar[1] <= '9')
                    {
                        s32 liNumber = 0;
                        s32 liDigits = 0;
                        for (const CgsUtf8* lpDigit = lpChar + 1; lpDigit < lpLineEnd && *lpDigit != '^';
                             lpDigit = CgsUnicode::IncrementUtf8Pointer(lpDigit))
                        {
                            liNumber = liNumber * 10 + (*lpDigit - '0');
                            ++liDigits;
                        }
                        if (liDigits > 0)
                        {
                            liColourIndex = (liNumber >= 0 && liNumber < lrTextObject.miNumAlternateColours) ? liNumber : -1;
                            lpChar += liDigits + 2;   // skip "^<digits>^"
                            continue;
                        }
                    }
                }

                const FontChar* lpFc = lpFont->GetFontChar(lpChar);

                if (lpFc->mbIsRenderable != 0 && lpVtx != 0)
                {
                    const f32 lfLeftU   = lpFc->mTopLeftUV.x;
                    const f32 lfTopV    = lpFc->mTopLeftUV.y;
                    const f32 lfRightU  = lfLeftU + lpFc->mDimensionsUV.x;
                    const f32 lfBottomV = lfTopV  + lpFc->mDimensionsUV.y;
                    const f32 lfLeftX   = lfPenX + lpFc->mStart.x * lfGlyphX;
                    const f32 lfTopY    = lfPenY + lpFc->mStart.y * lfGlyphY;
                    const f32 lfRightX  = lfLeftX + lpFc->mDimensionsUV.x * lfGlyphX;
                    const f32 lfBottomY = lfTopY  + lpFc->mDimensionsUV.y * lfGlyphY;

                    // The glyph's colours (ARTIST 0x82800358..0x828005F4): the object's gradient ramps between its two
                    // colours over the glyph's height; otherwise the '^N' alternate colour while one is selected, else
                    // the text colour. The bottom row of the quad takes the bottom colour, the top row the top colour.
                    renderengine::RGBA8 lTopColour;
                    renderengine::RGBA8 lBottomColour;
                    if (lrTextObject.mbGradient)
                    {
                        // DWARF cpp:820 / :821 and :825 / :826. The two Interpolate calls are 0x8280036C / 0x828003AC;
                        // the bottom colour is then clamped against the second gradient colour by Min.
                        const f32 lfTopColourScale = lpFc->mStart.y * lfVColourScale;
                        const f32 lfBottomColourScale = lpFc->mDimensionsUV.y * lfVColourScale + lfTopColourScale;
                        lTopColour = renderengine::RGBA8(Interpolate(lGradientColour1, lGradientColour2, lfTopColourScale));
                        lBottomColour = Min(renderengine::RGBA8(Interpolate(lGradientColour1, lGradientColour2,
                                                                            lfBottomColourScale)),
                                            renderengine::RGBA8(lGradientColour2));
                    }
                    else if (liColourIndex >= 0 && liColourIndex < lrTextObject.miNumAlternateColours)
                    {
                        lTopColour = renderengine::RGBA8(lrTextObject.mpAlternateTextColours[liColourIndex]);
                        lBottomColour = lTopColour;
                    }
                    else
                    {
                        lTopColour = renderengine::RGBA8(lrTextObject.mTextColour);
                        lBottomColour = lTopColour;
                    }

                    // 6 verts: BL, BL, BR, TL, TR, TR (triangle strip; the dup first/last are connectors).
                    lEmitVertex(lpVtx[0], lfLeftX,  lfBottomY, lfLeftU,  lfBottomV, lBottomColour);
                    lEmitVertex(lpVtx[1], lfLeftX,  lfBottomY, lfLeftU,  lfBottomV, lBottomColour);
                    lEmitVertex(lpVtx[2], lfRightX, lfBottomY, lfRightU, lfBottomV, lBottomColour);
                    lEmitVertex(lpVtx[3], lfLeftX,  lfTopY,    lfLeftU,  lfTopV,    lTopColour);
                    lEmitVertex(lpVtx[4], lfRightX, lfTopY,    lfRightU, lfTopV,    lTopColour);
                    lEmitVertex(lpVtx[5], lfRightX, lfTopY,    lfRightU, lfTopV,    lTopColour);
                    lpVtx += 6;
                    mauVertexCount[leType] += 6;
                }

                // Advance the pen by the glyph's advance, scaled the same way as the glyph WIDTH
                // (mScaleUV.x * fontHeight = lfGlyphX) and the char-spacing multiplier. X360 0x82800718:
                // penX += (mfAdvance * mfCharSpacingMultiplier) * f29, where f29 == lfGlyphX. (Using
                // lfScale here, the 0.73 line metric, made the advance far too small -> glyphs stacked.)
                lfPenX += lpFc->mfAdvance * lrTextObject.mfCharSpacingMultiplier * lfGlyphX;
                lpChar = CgsUnicode::IncrementUtf8Pointer(lpChar);
            }

            // Submit the buffer the glyphs were written into (the RenderStart return). The X360
            // stashes that pointer in mapaVertices[leType] (`stwx r31, r24, r16` @0x827FFDFC, with
            // r24 = (leType+3)*4) and submits FROM there (`lwzx r5, r24, r16` @0x827FFFAC), then
            // clears the slot (`stwx r26, r24, r16` @0x827FFFB8) -- the epilogue @0x82800754
            // asserts it is null again. The slot is not just bookkeeping: the effect passes
            // (drop shadow @0x827FD968, emboss) READ it, which is how the shadow re-walks the
            // glyph run that was just laid out. (An earlier note here claimed the 2D path does
            // NOT stash it -- it does; only the 3D TEMP scratch is maaTempVertices.)
            mapaVertices[leType] = lpVtxBase;

            // The guarded effect passes the console runs over the finished glyph run, in its
            // order: background (0x827FFE68), border (0x827FFEC4), DROP SHADOW (0x827FFF1C),
            // then the main pass -- so each earlier pass lands UNDER the glyphs in the command
            // stream. Background / border / emboss / the gradient colour ramp are still
            // unported (see the note above RenderStringInternal).
            if (lrTextObject.mbDropShadow)
            {
                RenderBufferSetTextureState(lpFont->mpTextureState, leType);
                RenderDropShadow(lrTextObject.mDropShadowColour, leType);
            }

            RenderBufferSetTextureState(lpFont->mpTextureState, leType);
            RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, mapaVertices[leType],
                                  mauVertexCount[leType], leType);
            mapaVertices[leType] = 0;

            // Advance to the next line (ensure forward progress, then skip a trailing newline).
            lpCursor = (lpLineEnd > lpCursor) ? lpLineEnd : CgsUnicode::IncrementUtf8Pointer(lpCursor);
            if (*lpCursor == '\n' || *lpCursor == '\r')
                lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
            lfPenY += lfFontHeight;
        }

    }

    // -------------------------------------------------------------------------------------
    // TextRenderer::RenderDropShadow -- X360 0x827FD968 (DWARF CgsFontRenderer.cpp:1483; locals luVertex :1485,
    // luVertexCount :1486, lpInVert :1487, then lpOutVerts / lpOutVert per branch: :1493 / :1496 and :1515 / :1518).
    //
    // The line's glyph run has already been written into the vertex stream and parked in
    // mapaVertices[leRenderingType] / mauVertexCount[leRenderingType]. This reserves a SECOND run of exactly the
    // same length and copies each vertex across with the position nudged by KAV2_DROPSHADOW_OFFSETS = (+2, +3)
    // (Vector2Template operator+), the UV kept (operator=) and the colour replaced by lDropShadowColour through
    // RGBA8(const RGBA &), then submits it as its own triangle strip. Because the console calls
    // this BEFORE the main pass's RenderEnd (0x827FFF50 vs 0x827FFFB4), the shadow's draw
    // command precedes the glyph draw in the dispatched stream and therefore lands underneath.
    //
    // The assert on lpInVert does not return (ARTIST has no early exit); each branch declares its walking vertex pointer
    // before its count assert, so the pointer lives across the assert's calls (callee-saved r29 in both branches).
    //
    // With a 3D render buffer set (mpIm3dRenderBuffer) the copy goes into that buffer's own 32-byte vertices,
    // positions shifted by KAV3_DROPSHADOW_OFFSETS (.03, .03, .001: 0x82F31014..0x82F3101C).
    // -------------------------------------------------------------------------------------
    void TextRenderer::RenderDropShadow(const RGBA& lDropShadowColour, EImRenderingType leRenderingType)
    {
        const Im2dVertex* lpInVert = mapaVertices[leRenderingType];
        u32 luVertexCount = mauVertexCount[leRenderingType];
        CGS_ASSERT_AT(lpInVert != NULL, "lpInVert", CGS_ARTIST_CGSFONTRENDERER_FILE, 1513);

        if (mpIm3dRenderBuffer == NULL)
        {
            Im2dVertex* lpOutVerts = RenderBufferRenderStart(luVertexCount, leRenderingType);
            if (lpOutVerts != NULL)
            {
                Im2dVertex* lpOutVert = lpOutVerts;
                CGS_ASSERT_AT(luVertexCount < KU_MAX_VERTICES, "luVertexCount < KU_MAX_VERTICES", CGS_ARTIST_CGSFONTRENDERER_FILE, 1523);
                for (u32 luVertex = 0; luVertex < luVertexCount; ++luVertex)
                {
                    lpOutVert->mv2Pos = lpInVert->mv2Pos + KAV2_DROPSHADOW_OFFSETS;
                    lpOutVert->mv4Colour = renderengine::RGBA8(lDropShadowColour);
                    lpOutVert->mv2Tex0UV = lpInVert->mv2Tex0UV;
                    ++lpInVert;
                    ++lpOutVert;
                }
                RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, lpOutVerts, luVertexCount, leRenderingType);
            }
        }
        else
        {
            // ARTIST 0x827FDC90..0x827FE040: the same copy into the 3D buffer's own vertices (Im3dVertex); the shifted position is
            // built as Vector3(VecFloat, VecFloat, VecFloat) from the 2D position lanes plus KAV3_DROPSHADOW_OFFSETS, the z lane
            // read straight from the constant (lvewx / vspltw / vperm / vrlimi128).
            Im3dVertex* lpOutVerts = mpIm3dRenderBuffer->RenderStart(luVertexCount);
            if (lpOutVerts != NULL)
            {
                Im3dVertex* lpOutVert = lpOutVerts;
                CGS_ASSERT_AT(luVertexCount < KU_MAX_VERTICES, "luVertexCount<KU_MAX_VERTICES", CGS_ARTIST_CGSFONTRENDERER_FILE, 1545);
                for (u32 luVertex = 0; luVertex < luVertexCount; ++luVertex)
                {
                    lpOutVert->mv3Pos = rw::math::vpu::Vector3(
                        rw::math::vpu::VecFloat(lpInVert->mv2Pos.x + KAV3_DROPSHADOW_OFFSETS.GetX()),
                        rw::math::vpu::VecFloat(lpInVert->mv2Pos.y + KAV3_DROPSHADOW_OFFSETS.GetY()),
                        rw::math::vpu::VecFloat(KAV3_DROPSHADOW_OFFSETS.GetZ()));
                    lpOutVert->mv4Colour = renderengine::RGBA8(lDropShadowColour);
                    lpOutVert->mv2Tex0UV = lpInVert->mv2Tex0UV;
                    ++lpInVert;
                    ++lpOutVert;
                }
                mpIm3dRenderBuffer->RenderEnd(static_cast<renderengine::PrimitiveType>(KU_PRIMITIVE_TRIANGLE_STRIP), lpOutVerts, luVertexCount);
            }
        }
    }

    // --- Render-buffer helpers (faithful X360 ports). Each dispatches to whichever immediate buffer
    //     the TextRenderer holds: mpIm2dRenderBuffer for 2D text (the debug-text path), or
    //     mpIm3dRenderBuffer for 3D text. The X360 reaches the buffer methods at +4 (the render-buffer
    //     subobject), exactly one buffer is set at a time. The3D scratch/vertex
    //     widening is distinct from the2D reservation, as in the original. ---

    // X360 0x827F7D80 (DWARF CgsFontRenderer.cpp:1688, parameters luNumVertices / leRenderingType): reserve luNumVertices
    // vertices on whichever buffer is set and return the write pointer. ARTIST's asserts: 0x6b3 (a rendering type other
    // than Buffered, streamed message), 0x6b7 (exactly one buffer), 0x6c1 (the 3D scratch bound), 0x6c2 (the scratch is
    // not already in use, streamed), 0x6c8 (no buffer at all); the stream asserts are the DWARF lStrStream locals.
    TextRenderer::Im2dVertex* TextRenderer::RenderBufferRenderStart(u32 luNumVertices, EImRenderingType leRenderingType)
    {
        CGS_ASSERT_STREAM_AT(leRenderingType == EImRenderingType_Buffered, "V_APTRENDER_ON_DISPATCH_THREAD is not fully supported!",
                             CGS_ARTIST_CGSFONTRENDERER_FILE, 1715);

        CGS_ASSERT_AT((mpIm2dRenderBuffer != NULL && mpIm3dRenderBuffer == NULL) || (mpIm2dRenderBuffer == NULL && mpIm3dRenderBuffer != NULL),
                      "(mpIm2dRenderBuffer!=NULL && mpIm3dRenderBuffer==NULL) || (mpIm2dRenderBuffer==NULL && mpIm3dRenderBuffer!=NULL)",
                      CGS_ARTIST_CGSFONTRENDERER_FILE, 1719);

        if (mpIm2dRenderBuffer != NULL)
        {
            return mpIm2dRenderBuffer->RenderStart(luNumVertices);
        }
        else if (mpIm3dRenderBuffer != NULL)
        {
            CGS_ASSERT_AT(luNumVertices < KU_MAX_VERTICES, "luNumVertices<KU_MAX_VERTICES", CGS_ARTIST_CGSFONTRENDERER_FILE, 1729);
            CGS_ASSERT_STREAM_AT(!mabTempVerticesInUse[leRenderingType],
                                 "Cannot nest text renders in 3D (some fancy font FX like drop shadow are possible, others aren't yet)",
                                 CGS_ARTIST_CGSFONTRENDERER_FILE, 1730);
            mabTempVerticesInUse[leRenderingType] = true;
            return maaTempVertices[leRenderingType];
        }

        CGS_FAIL_AT("No render buffer set for text renderer", CGS_ARTIST_CGSFONTRENDERER_FILE, 1736);
        return 0;
    }

    // X360 0x827FE050 (DWARF CgsFontRenderer.cpp:1549; locals luVertex :1551, luVertexCount :1552, lpInVert :1553, lpOutVerts
    // :1554, lpOutVert :1555): the emboss pass over the finished glyph run. First a white copy of the run (position and UV
    // copied lane by lane, the colour K_COLOUR_WHITE through RGBA8(const RGBA &)) goes out through the standard blend
    // state; then, with the subtractive-colour state set, the run itself is moved by KAV2_EMBOSS_OFFSETS (Vector2Template::
    // operator+=), recoloured with Neg, submitted, forgotten (mapaVertices cleared) and the standard state restored.
    void TextRenderer::RenderEmboss(EImRenderingType leRenderingType)
    {
        const u32 luVertexCount = mauVertexCount[leRenderingType];
        CGS_ASSERT_AT(luVertexCount < KU_MAX_VERTICES, "luVertexCount < KU_MAX_VERTICES", CGS_ARTIST_CGSFONTRENDERER_FILE, 1582);
        const Im2dVertex* lpInVert = mapaVertices[leRenderingType];
        CGS_ASSERT_AT(lpInVert != NULL, "lpInVert", CGS_ARTIST_CGSFONTRENDERER_FILE, 1586);
        Im2dVertex* lpOutVerts = RenderBufferRenderStart(luVertexCount, leRenderingType);
        if (lpOutVerts != NULL)
        {
            Im2dVertex* lpOutVert = lpOutVerts;
            for (u32 luVertex = 0; luVertex < luVertexCount; ++luVertex)
            {
                lpOutVert->mv2Pos = lpInVert->mv2Pos;
                lpOutVert->mv4Colour = renderengine::RGBA8(K_COLOUR_WHITE);
                lpOutVert->mv2Tex0UV = lpInVert->mv2Tex0UV;
                ++lpInVert;
                ++lpOutVert;
            }
            RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, lpOutVerts, luVertexCount, leRenderingType);

            RenderBufferSetBlendState(ImRendererBase::GetStateLibrary().mpBlendState_SubtractiveColour, leRenderingType);
            lpOutVert = mapaVertices[leRenderingType];
            CGS_ASSERT_AT(lpOutVert != NULL, "lpOutVert", CGS_ARTIST_CGSFONTRENDERER_FILE, 1606);
            for (u32 luVertex = 0; luVertex < luVertexCount; ++luVertex)
            {
                lpOutVert->mv2Pos += KAV2_EMBOSS_OFFSETS;
                lpOutVert->mv4Colour = Neg(lpOutVert->mv4Colour);
                ++lpOutVert;
            }
            RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, mapaVertices[leRenderingType], luVertexCount, leRenderingType);
            mapaVertices[leRenderingType] = NULL;
        }
        RenderBufferSetBlendState(ImRendererBase::GetStateLibrary().mpBlendState_Standard, leRenderingType);
    }

    // X360 0x827FE5A0 (DWARF CgsFontRenderer.cpp:1609; locals KU_NUM_VERTS_FOR_BACKGROUND :1611, lpOutVerts :1613): a
    // four-vertex strip over the rectangle, one corner colour per vertex through renderengine::RGBA8(const RGBA &), the
    // UV pinned at (0.5, 0.5) (0x82001DA0). DWARF's call list names the SDK operations: Vector2Template<float>::
    // operator= for the top-left and bottom-right corners and Set for the two mixed corners and the four UV pairs.
    void TextRenderer::RenderBackground(Basic2dColouredVertex::Vector2& lTopLeft, Basic2dColouredVertex::Vector2& lBottomRight,
                                        const TextBackground& lBackground, EImRenderingType leRenderingType)
    {
        const u32 KU_NUM_VERTS_FOR_BACKGROUND = 4;
        Im2dVertex* lpOutVerts = RenderBufferRenderStart(KU_NUM_VERTS_FOR_BACKGROUND, leRenderingType);
        if (lpOutVerts != NULL)
        {
            lpOutVerts[0].mv2Pos = lTopLeft;
            lpOutVerts[1].mv2Pos.Set(lBottomRight.GetX(), lTopLeft.GetY());
            lpOutVerts[2].mv2Pos.Set(lTopLeft.GetX(), lBottomRight.GetY());
            lpOutVerts[3].mv2Pos = lBottomRight;

            lpOutVerts[0].mv2Tex0UV.Set(0.5f, 0.5f);
            lpOutVerts[1].mv2Tex0UV.Set(0.5f, 0.5f);
            lpOutVerts[2].mv2Tex0UV.Set(0.5f, 0.5f);
            lpOutVerts[3].mv2Tex0UV.Set(0.5f, 0.5f);

            lpOutVerts[0].mv4Colour = renderengine::RGBA8(lBackground.mTopLeft);
            lpOutVerts[1].mv4Colour = renderengine::RGBA8(lBackground.mTopRight);
            lpOutVerts[2].mv4Colour = renderengine::RGBA8(lBackground.mBottomLeft);
            lpOutVerts[3].mv4Colour = renderengine::RGBA8(lBackground.mBottomRight);

            RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, lpOutVerts, KU_NUM_VERTS_FOR_BACKGROUND, leRenderingType);
        }
    }

    // X360 0x827FE730 (DWARF CgsFontRenderer.cpp:1647; locals KU_NUM_VERTS_FOR_BORDER :1649, lpOutVerts :1651, luVertex
    // :1667): a ten-vertex strip, each corner followed by the corner moved by its KAV2_BORDER_OFFSETS entry (the table in
    // .data at 0x82F30FE4, DWARF cpp:54 non-const) with Vector2Template operator+, closing on the top-left; every vertex
    // takes the UV (0.5, 0.5) and the border colour through one renderengine::RGBA8(const RGBA &) (the loop ARTIST fully
    // unrolls). The two mixed corners are built from the corner lanes each time (ARTIST reloads them from the arguments
    // for every sum: no stored vertex is read back).
    void TextRenderer::RenderBorder(Basic2dColouredVertex::Vector2& lTopLeft, Basic2dColouredVertex::Vector2& lBottomRight,
                                    RGBA lBorderColour, EImRenderingType leRenderingType)
    {
        const u32 KU_NUM_VERTS_FOR_BORDER = 10;
        Im2dVertex* lpOutVerts = RenderBufferRenderStart(KU_NUM_VERTS_FOR_BORDER, leRenderingType);
        if (lpOutVerts != NULL)
        {
            lpOutVerts[0].mv2Pos = lTopLeft;
            lpOutVerts[1].mv2Pos = lTopLeft + KAV2_BORDER_OFFSETS[KU_BORDER_TOPLEFT];

            lpOutVerts[2].mv2Pos = Basic2dColouredVertex::Vector2(lBottomRight.x, lTopLeft.y);
            lpOutVerts[3].mv2Pos = Basic2dColouredVertex::Vector2(lBottomRight.GetX(), lTopLeft.GetY()) + KAV2_BORDER_OFFSETS[KU_BORDER_TOPRIGHT];

            lpOutVerts[4].mv2Pos = lBottomRight;
            lpOutVerts[5].mv2Pos = lBottomRight + KAV2_BORDER_OFFSETS[KU_BORDER_BOTTOMRIGHT];

            lpOutVerts[6].mv2Pos = Basic2dColouredVertex::Vector2(lTopLeft.x, lBottomRight.y);
            lpOutVerts[7].mv2Pos = Basic2dColouredVertex::Vector2(lTopLeft.GetX(), lBottomRight.GetY()) + KAV2_BORDER_OFFSETS[KU_BORDER_BOTTOMLEFT];

            lpOutVerts[8].mv2Pos = lTopLeft;
            lpOutVerts[9].mv2Pos = lTopLeft + KAV2_BORDER_OFFSETS[KU_BORDER_TOPLEFT];

            for (u32 luVertex = 0; luVertex < KU_NUM_VERTS_FOR_BORDER; ++luVertex)
            {
                lpOutVerts[luVertex].mv2Tex0UV.Set(0.5f, 0.5f);
                lpOutVerts[luVertex].mv4Colour = renderengine::RGBA8(lBorderColour);
            }

            RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, lpOutVerts, KU_NUM_VERTS_FOR_BORDER, leRenderingType);
        }
    }

    // X360 0x82800798. Render the text object's string clipped and faded to a vertical window (DWARF
    // CgsFontRenderer.h:313, parameters lfTopFadeStart / lfTopFadeEnd / lfBottomFadeStart / lfBottomFadeEnd): each glyph
    // quad is cut at lfTopFadeStart and lfBottomFadeEnd (its V range follows), and its top and bottom rows fade in over
    // [lfTopFadeStart, lfTopFadeEnd] and out over [lfBottomFadeStart, lfBottomFadeEnd]. NOTE (RenderStringInternal
    // precedent): the CORE path is implemented; the guarded background/border/drop-shadow/emboss/italic passes are a
    // follow-on (the credits caller never enables them). Shares the line measurer + RenderBuffer* helpers with
    // RenderStringInternal (defined above).
    void TextRenderer::RenderStringFadingY(Im2dRenderBuffer* lpRenderBuffer, const TextObject& lrTextObject,
                                           f32 lfTopFadeStart, f32 lfTopFadeEnd,
                                           f32 lfBottomFadeStart, f32 lfBottomFadeEnd)
    {
        using CgsResource::CgsUtf8;
        using CgsResource::FontChar;

        mpIm2dRenderBuffer     = lpRenderBuffer;
        mpIm3dRenderBuffer     = 0;

        const CgsResource::Font* lpFont = lrTextObject.mpFont.operator->();

        mauVertexCount[EImRenderingType_Buffered] = 0;

        const f32 lfFontHeight = *lrTextObject.mpfCurrentFontHeight;
        const f32 lfGlyphX     = lpFont->mScaleUV.x * lfFontHeight;
        const f32 lfGlyphY     = lpFont->mScaleUV.y * lfFontHeight;
        const f32 lfWidthInEm  = (lrTextObject.mv2BottomRight.x - lrTextObject.mv2TopLeft.x) / lfFontHeight;

        static const f32 skafAlignFactor[TextObject::E_ALIGNMENT_COUNT] = { 0.0f, 0.0f, 0.5f, 1.0f };
        const u32 luAlign = (lrTextObject.meAlignment >= 0 && lrTextObject.meAlignment < TextObject::E_ALIGNMENT_COUNT)
                            ? static_cast<u32>(lrTextObject.meAlignment)
                            : static_cast<u32>(TextObject::E_ALIGNMENT_LEFT);
        const f32 lfAlignFactor = skafAlignFactor[luAlign];

        // The gradient's colour scale and the object's two gradient colours (see RenderStringInternal; ARTIST
        // 0x828008C0..0x828008D8 and 0x828008F4 / 0x828008F8).
        const f32 lfVColourScale = fabsf((lfFontHeight / lpFont->mScaleUV.y) * KF_GRADIENT_SCALE);
        const RGBA lGradientColour1 = lrTextObject.mGradientColour1;
        const RGBA lGradientColour2 = lrTextObject.mGradientColour2;

        f32 lfPenY = lrTextObject.mv2TopLeft.y;
        s32 liColourIndex = -1;
        const CgsUtf8* lpCursor = lrTextObject.mpUtf8String;

        // Same single-line gate as RenderStringInternal (X360 0x827FF9C0/0x827FF9CC).
        const bool lbLineWalk = (lrTextObject.mbMultiLine != 0 || lrTextObject.mbWordWrap != 0);

        while (*lpCursor != 0 && lfPenY < lrTextObject.mv2BottomRight.y)
        {
            const CgsUtf8* lpLineStart = lpCursor;
            const CgsUtf8* lpLineEnd   = lpCursor;
            f32 lfLineWidth;
            if (lbLineWalk)
            {
                lfLineWidth = lpFont->GetStringStartAndEnd(lpCursor, lfWidthInEm, &lpLineStart, &lpLineEnd, true);
            }
            else
            {
                lpLineEnd   = lpCursor + CgsUnicode::ByteLength(lpCursor);
                lfLineWidth = lrTextObject.mfStringWidth;
            }

            if (lrTextObject.meAlignment == TextObject::E_ALIGNMENT_RIGHT)
                lfLineWidth *= lrTextObject.mfCharSpacingMultiplier;

            f32 lfPenX = lrTextObject.mv2TopLeft.x + (lfAlignFactor * (lfWidthInEm - lfLineWidth)) * lfFontHeight;

            u32 luGlyphCount = 0;
            for (const CgsUtf8* lpScan = lpLineStart; lpScan < lpLineEnd;
                 lpScan = CgsUnicode::IncrementUtf8Pointer(lpScan))
            {
                if (*lpScan != '^')
                    ++luGlyphCount;
            }

            Im2dVertex* const lpVtxBase = RenderBufferRenderStart(6u * luGlyphCount, EImRenderingType_Buffered);
            if (lpVtxBase == 0)
            {
                // [PC guard] full buffered stream -- same drop semantics as
                // RenderStringInternal's guard above.
                break;
            }
            Im2dVertex* lpVtx = lpVtxBase;
            mauVertexCount[EImRenderingType_Buffered] = 0;
            RenderBufferSetTextureState(lpFont->mpTextureState, EImRenderingType_Buffered);

            for (const CgsUtf8* lpChar = lpLineStart; lpChar < lpLineEnd; )
            {
                if (*lpChar == '^')
                {
                    if (liColourIndex > -1 && lpChar[1] == '^')
                    {
                        liColourIndex = -1;
                        lpChar += 2;
                        continue;
                    }
                    if (lpChar[1] >= '0' && lpChar[1] <= '9')
                    {
                        s32 liNumber = 0;
                        s32 liDigits = 0;
                        for (const CgsUtf8* lpDigit = lpChar + 1; lpDigit < lpLineEnd && *lpDigit != '^';
                             lpDigit = CgsUnicode::IncrementUtf8Pointer(lpDigit))
                        {
                            liNumber = liNumber * 10 + (*lpDigit - '0');
                            ++liDigits;
                        }
                        if (liDigits > 0)
                        {
                            liColourIndex = (liNumber >= 0 && liNumber < lrTextObject.miNumAlternateColours) ? liNumber : -1;
                            lpChar += liDigits + 2;
                            continue;
                        }
                    }
                }

                const FontChar* lpFc = lpFont->GetFontChar(lpChar);

                if (lpFc->mbIsRenderable != 0 && lpVtx != 0)
                {
                    // DWARF cpp:1242..:1245: the quad's top-left corner and size on the screen (ARTIST
                    // 0x828013A8..0x828013DC).
                    const f32 lStartTimesScaleX = lpFc->mStart.x * lfGlyphX;
                    const f32 lStartTimesScaleY = lpFc->mStart.y * lfGlyphY;
                    const f32 lScaleTimesSizeX  = lpFc->mDimensionsUV.x * lfGlyphX;
                    const f32 lScaleTimesSizeY  = lpFc->mDimensionsUV.y * lfGlyphY;
                    f32 lTopLeftX     = lStartTimesScaleX + lfPenX;
                    f32 lTopLeftY     = lStartTimesScaleY + lfPenY;
                    f32 lBottomRightX = lTopLeftX + lScaleTimesSizeX;
                    f32 lBottomRightY = lTopLeftY + lScaleTimesSizeY;

                    // DWARF cpp:1248 / :1256: the share of the V range cut off at the top and at the bottom of the
                    // window (0x828013D8..0x82801408). The bottom cut is measured from the (clamped) top.
                    f32 lfTopVInterp = 0.0f;
                    if (lTopLeftY < lfTopFadeStart)
                    {
                        lfTopVInterp = (lfTopFadeStart - lTopLeftY) / lScaleTimesSizeY;
                        lTopLeftY = lfTopFadeStart;
                    }
                    f32 lfBottomVInterp = 1.0f;
                    if (lBottomRightY > lfBottomFadeEnd)
                    {
                        lfBottomVInterp = (lfBottomFadeEnd - lTopLeftY) / lScaleTimesSizeY;
                        lBottomRightY = lfBottomFadeEnd;
                    }

                    // DWARF cpp:1264 / :1271: how far the top row is into the fade-in band and the bottom row into
                    // the fade-out band (0x82801408..0x82801448).
                    f32 lfTopFade = 1.0f;
                    if (lTopLeftY >= lfTopFadeStart && lTopLeftY <= lfTopFadeEnd)
                    {
                        lfTopFade = (lTopLeftY - lfTopFadeStart) / (lfTopFadeEnd - lfTopFadeStart);
                    }
                    f32 lfBottomFade = 1.0f;
                    if (lBottomRightY >= lfBottomFadeStart && lBottomRightY <= lfBottomFadeEnd)
                    {
                        lfBottomFade = (lBottomRightY - lfBottomFadeEnd) / (lfBottomFadeStart - lfBottomFadeEnd);
                    }

                    // DWARF cpp:1167 `lbOutOfBox`: a quad wholly outside the window collapses onto its bottom-right
                    // corner (0x82801448..0x82801460).
                    const bool lbOutOfBox = (lTopLeftY > lfBottomFadeEnd) || (lBottomRightY < lfTopFadeStart);
                    if (lbOutOfBox)
                    {
                        lTopLeftX = lBottomRightX;
                        lTopLeftY = lBottomRightY;
                    }

                    // DWARF cpp:1308..:1315: the glyph's UV rectangle, its V range cut like the quad.
                    const f32 lfLeftU   = lpFc->mTopLeftUV.x;
                    const f32 lfTopV    = lpFc->mTopLeftUV.y;
                    const f32 lfRightU  = lfLeftU + lpFc->mDimensionsUV.x;
                    const f32 lfBottomV = lfTopV  + lpFc->mDimensionsUV.y;
                    const f32 lfCorrectedTopV    = (lfBottomV - lfTopV) * lfTopVInterp + lfTopV;
                    const f32 lfCorrectedBottomV = (lfBottomV - lfTopV) * lfBottomVInterp + lfTopV;

                    // The glyph's colours (ARTIST 0x828014E4..0x82801808): gradient, '^N' alternate colour or text
                    // colour, then the alpha of the top row scales by lfTopFade and the bottom row's by lfBottomFade.
                    renderengine::RGBA8 lTopColour;
                    renderengine::RGBA8 lBottomColour;
                    if (lrTextObject.mbGradient)
                    {
                        // DWARF cpp:1328 / :1329 and :1334 / :1335; the Interpolate calls are 0x8280150C / 0x8280154C.
                        const f32 lfTopColourScale = lpFc->mStart.y * lfVColourScale;
                        const f32 lfBottomColourScale = lpFc->mDimensionsUV.y * lfVColourScale + lfTopColourScale;
                        lTopColour = renderengine::RGBA8(Interpolate(lGradientColour1, lGradientColour2, lfTopColourScale));
                        lBottomColour = Min(renderengine::RGBA8(Interpolate(lGradientColour1, lGradientColour2,
                                                                            lfBottomColourScale)),
                                            renderengine::RGBA8(lGradientColour2));
                    }
                    else if (liColourIndex >= 0 && liColourIndex < lrTextObject.miNumAlternateColours)
                    {
                        lTopColour = renderengine::RGBA8(lrTextObject.mpAlternateTextColours[liColourIndex]);
                        lBottomColour = lTopColour;
                    }
                    else
                    {
                        lTopColour = renderengine::RGBA8(lrTextObject.mTextColour);
                        lBottomColour = lTopColour;
                    }
                    lTopColour.SetAlpha(static_cast<u8>(static_cast<f32>(lTopColour.GetAlpha()) * lfTopFade));
                    lBottomColour.SetAlpha(static_cast<u8>(static_cast<f32>(lBottomColour.GetAlpha()) * lfBottomFade));

                    // 6 verts: BL, BL, BR, TL, TR, TR (triangle strip; the dup first/last are connectors).
                    lEmitVertex(lpVtx[0], lTopLeftX,     lBottomRightY, lfLeftU,  lfCorrectedBottomV, lBottomColour);
                    lEmitVertex(lpVtx[1], lTopLeftX,     lBottomRightY, lfLeftU,  lfCorrectedBottomV, lBottomColour);
                    lEmitVertex(lpVtx[2], lBottomRightX, lBottomRightY, lfRightU, lfCorrectedBottomV, lBottomColour);
                    lEmitVertex(lpVtx[3], lTopLeftX,     lTopLeftY,     lfLeftU,  lfCorrectedTopV,    lTopColour);
                    lEmitVertex(lpVtx[4], lBottomRightX, lTopLeftY,     lfRightU, lfCorrectedTopV,    lTopColour);
                    lEmitVertex(lpVtx[5], lBottomRightX, lTopLeftY,     lfRightU, lfCorrectedTopV,    lTopColour);
                    lpVtx += 6;
                    mauVertexCount[EImRenderingType_Buffered] += 6;
                }

                lfPenX += lpFc->mfAdvance * lrTextObject.mfCharSpacingMultiplier * lfGlyphX;
                lpChar = CgsUnicode::IncrementUtf8Pointer(lpChar);
            }

            RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, lpVtxBase,
                                  mauVertexCount[EImRenderingType_Buffered], EImRenderingType_Buffered);

            lpCursor = (lpLineEnd > lpCursor) ? lpLineEnd : CgsUnicode::IncrementUtf8Pointer(lpCursor);
            if (*lpCursor == '\n' || *lpCursor == '\r')
                lpCursor = CgsUnicode::IncrementUtf8Pointer(lpCursor);
            lfPenY += lfFontHeight;
        }

        mpIm2dRenderBuffer = 0;
    }

    // X360 0x827FAC28 (DWARF CgsFontRenderer.h:398): bind the texture state (the font atlas) for the next submission on
    // whichever buffer is set. Exactly one of the two buffers is (the :1815 assert), and the one rendering type is
    // EImRenderingType_Buffered (any other value is the :1857 failure). ARTIST's asserts: 0x827FAC4C (li r5, 0x741),
    // 0x827FACA0 (0x717), 0x827FACFC (0x723).
    void TextRenderer::RenderBufferSetTextureState(const renderengine::TextureState* lpTextureState, EImRenderingType leType)
    {
        switch (leType)
        {
        case EImRenderingType_Buffered:
            CGS_ASSERT_AT((mpIm2dRenderBuffer != NULL && mpIm3dRenderBuffer == NULL) || (mpIm2dRenderBuffer == NULL && mpIm3dRenderBuffer != NULL),
                          "(mpIm2dRenderBuffer!=NULL && mpIm3dRenderBuffer==NULL) || (mpIm2dRenderBuffer==NULL && mpIm3dRenderBuffer!=NULL)",
                          CGS_ARTIST_CGSFONTRENDERER_FILE, 1815);
            if (mpIm2dRenderBuffer != NULL)
            {
                mpIm2dRenderBuffer->SetState(lpTextureState);
            }
            else if (mpIm3dRenderBuffer != NULL)
            {
                mpIm3dRenderBuffer->SetState(lpTextureState);
            }
            else
            {
                CGS_FAIL_AT("TextRenderer: no renderer interface", CGS_ARTIST_CGSFONTRENDERER_FILE, 1827);
            }
            break;
        default:
            CGS_FAIL_AT("Unhandled ImRenderingType", CGS_ARTIST_CGSFONTRENDERER_FILE, 1857);
            break;
        }
    }

    // X360 0x827FAD18 (DWARF CgsFontRenderer.h:403): the same dispatch for a blend state; asserts 0x827FAD3C (li r5, 0x783),
    // 0x827FAD90 (0x759), 0x827FADEC (0x765).
    void TextRenderer::RenderBufferSetBlendState(const renderengine::BlendState* lpBlendState, EImRenderingType leType)
    {
        switch (leType)
        {
        case EImRenderingType_Buffered:
            CGS_ASSERT_AT((mpIm2dRenderBuffer != NULL && mpIm3dRenderBuffer == NULL) || (mpIm2dRenderBuffer == NULL && mpIm3dRenderBuffer != NULL),
                          "(mpIm2dRenderBuffer!=NULL && mpIm3dRenderBuffer==NULL) || (mpIm2dRenderBuffer==NULL && mpIm3dRenderBuffer!=NULL)",
                          CGS_ARTIST_CGSFONTRENDERER_FILE, 1881);
            if (mpIm2dRenderBuffer != NULL)
            {
                mpIm2dRenderBuffer->SetState(lpBlendState);
            }
            else if (mpIm3dRenderBuffer != NULL)
            {
                mpIm3dRenderBuffer->SetState(lpBlendState);
            }
            else
            {
                CGS_FAIL_AT("TextRenderer: no renderer interface", CGS_ARTIST_CGSFONTRENDERER_FILE, 1893);
            }
            break;
        default:
            CGS_FAIL_AT("Unhandled ImRenderingType", CGS_ARTIST_CGSFONTRENDERER_FILE, 1923);
            break;
        }
    }

    // X360 0x827FA988: submit luVertexCount vertices as one primitive of the given topology.
    void TextRenderer::RenderBufferRenderEnd(u32 luPrimitiveType, const Im2dVertex* lpVertices,
                                             u32 luVertexCount, EImRenderingType leRenderingType)
    {
        CGS_ASSERT_AT(lpVertices != NULL, "lpVertices", CGS_ARTIST_CGSFONTRENDERER_FILE, 1754);
        CGS_ASSERT_STREAM_AT(leRenderingType == EImRenderingType_Buffered, "V_APTRENDER_ON_DISPATCH_THREAD is not fully supported!",
                             CGS_ARTIST_CGSFONTRENDERER_FILE, 1756);
        CGS_ASSERT_AT((mpIm2dRenderBuffer != NULL && mpIm3dRenderBuffer == NULL) || (mpIm2dRenderBuffer == NULL && mpIm3dRenderBuffer != NULL),
                      "(mpIm2dRenderBuffer!=NULL && mpIm3dRenderBuffer==NULL) || (mpIm2dRenderBuffer==NULL && mpIm3dRenderBuffer!=NULL)",
                      CGS_ARTIST_CGSFONTRENDERER_FILE, 1760);

        if (mpIm2dRenderBuffer != NULL)
        {
            mpIm2dRenderBuffer->RenderEnd(static_cast<renderengine::PrimitiveType>(luPrimitiveType), lpVertices, luVertexCount);
        }
        else if (mpIm3dRenderBuffer != NULL)
        {
            CGS_ASSERT_AT(luVertexCount < KU_MAX_VERTICES, "luNumVertices<KU_MAX_VERTICES", CGS_ARTIST_CGSFONTRENDERER_FILE, 1769);
            CGS_ASSERT_STREAM_AT(mabTempVerticesInUse[leRenderingType], "Something's got screwy with 3D text renderer (temp not in use)",
                                 CGS_ARTIST_CGSFONTRENDERER_FILE, 1770);
            CGS_ASSERT_STREAM_AT(lpVertices == maaTempVertices[leRenderingType], "Something's got screwy with 3D text renderer (verts not temp buffer)",
                                 CGS_ARTIST_CGSFONTRENDERER_FILE, 1771);

            // ARTIST 0x827FAB7C..0x827FAC18: widen the 2D run into the 3D buffer's own vertices (the position's z lane zero).
            Im3dVertex* lpDestVertices = mpIm3dRenderBuffer->RenderStart(luVertexCount);
            const Im2dVertex* lpInVert = lpVertices;
            Im3dVertex* lpOutVert = lpDestVertices;
            for (u32 luVertex = 0; luVertex < luVertexCount; ++luVertex)
            {
                lpOutVert->mv3Pos = rw::math::vpu::Vector3(rw::math::vpu::VecFloat(lpInVert->mv2Pos.x),
                                                           rw::math::vpu::VecFloat(lpInVert->mv2Pos.y),
                                                           rw::math::vpu::GetVecFloat_Zero());
                lpOutVert->mv4Colour = lpInVert->mv4Colour;
                lpOutVert->mv2Tex0UV = lpInVert->mv2Tex0UV;
                ++lpInVert;
                ++lpOutVert;
            }
            mpIm3dRenderBuffer->RenderEnd(static_cast<renderengine::PrimitiveType>(luPrimitiveType), lpDestVertices, luVertexCount);
            mabTempVerticesInUse[leRenderingType] = false;
        }
    }
}
