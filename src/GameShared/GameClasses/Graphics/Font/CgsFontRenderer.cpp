#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"   // IncrementUtf8Pointer
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT (RenderDropShadow's two console asserts)
#include "GameShared/GameClasses/System/CgsHardwareSku.h"    // HardwareSku::GetSku (RenderStringInternal's right-alignment test)
#include "GameSource/Resource/BrnDLCManager.h"               // g_DLCFeatureAvailability (the same test)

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

    // DWARF CgsFontRenderer.cpp:31..:34 (printed `extern const`), then :35..:39. ARTIST lays them down in this order: 8 at
    // 0x820D213C, 1.0 at 0x820D2354, 4 at 0x820D2B3C, 3.0 at 0x820D3824, 0.16 at 0x820D408C, 2.0 at 0x820D42D4, 3.0 at
    // 0x820D4414, 0 and 1.0 at 0x820D4C44: each takes the next free word between the shader programs.
    extern const u32 KU_OUTLINE_COUNT = 8;
    extern const f32 KF_OUTLINE_WIDTH = 1.0f; // DWARF, ARTIST 0x820D2354
    extern const u32 KU_BORDER_COUNT = 4;
    extern const f32 KF_BORDER_WIDTH = 3.0f; // DWARF, ARTIST 0x820D3824

    // DWARF CgsFontRenderer.cpp:35 `const float32_t KF_ITALIC_EXTENT`: ARTIST 0x820D408C = 0.16, the base
    // register of the constants RenderStringInternal reads (the italic shear at +0, KAF_ALIGNMENT_MULTIPLIERS +0xBC0, KF_GRADIENT_SCALE
    // +0xBD4, KF_EMBOSSED_CUTOFF_HEIGHT +0xBD8).
    static const f32 KF_ITALIC_EXTENT = 0.16f;
    static const f32 KF_DROPSHADOW_X = 2.0f; // DWARF, ARTIST 0x820D42D4
    static const f32 KF_DROPSHADOW_Y = 3.0f; // DWARF, ARTIST 0x820D4414
    static const f32 KF_EMBOSS_X = 0.0f; // DWARF, ARTIST 0x820D4C44
    static const f32 KF_EMBOSS_Y = 1.0f; // DWARF, ARTIST 0x820D4C48

    // DWARF CgsFontRenderer.cpp:41 K_COLOUR_BLACK: the colour the TextObject ctor fills in, read from
    // .data 0x82F30FDC = 0xFF000000 (opaque black) at every store of TextObject::Construct 0x827EEEC4..
    const RGBA K_COLOUR_BLACK(0, 0, 0, 255);

    // DWARF CgsFontRenderer.cpp:42 K_COLOUR_WHITE, .data 0x82F30FE0 = 0xFFFFFFFF: the first RenderEmboss pass colours every
    // copied vertex with it (ARTIST 0x827FE130 reads the word from memory).
    const RGBA K_COLOUR_WHITE(255, 255, 255, 255);

    // DWARF CgsFontRenderer.cpp:45 `const float32_t[5] KAF_ALIGNMENT_MULTIPLIERS`, ARTIST 0x820D4C4C = {0, 0, 0.5, 1, 0}: the fraction of the
    // spare line width placed before the text, indexed by ETextAlignment (START, LEFT, CENTER, RIGHT; the fifth entry is the COUNT value
    // the alignment assert still admits).
    static const f32 KAF_ALIGNMENT_MULTIPLIERS[5] = { 0.0f, 0.0f, 0.5f, 1.0f, 0.0f };

    // DWARF CgsFontRenderer.cpp:421, namespace CgsGraphics, printed without `extern`: a file-local helper,
    // `RGBA Interpolate(RGBA, RGBA, float32_t)`. ARTIST 0x827E9DB8 (324 B, frameless, no .pdata record) keeps it
    // out of line: RenderStringInternal calls it at 0x8280036C / 0x828003AC and RenderStringFadingY at
    // 0x8280150C / 0x8280154C (the gradient colour pair of a glyph quad). It lerps each channel of two packed
    // colours on a 0..1 scale and truncates to a byte: (b/255 - a/255) * t + a/255, times 255.
    // The gradient branches of RenderStringInternal and RenderStringFadingY call it (the glyph's top and bottom colours).
    static RGBA Interpolate(RGBA lColourA, RGBA lColourB, f32 lfT)
    {
        const f32 KF_ONE_OVER_255 = 1.0f / 255.0f;
        f32 lfR1 = static_cast<f32>(lColourA.GetRed()) * KF_ONE_OVER_255;
        f32 lfG1 = static_cast<f32>(lColourA.GetGreen()) * KF_ONE_OVER_255;
        f32 lfB1 = static_cast<f32>(lColourA.GetBlue()) * KF_ONE_OVER_255;
        f32 lfA1 = static_cast<f32>(lColourA.GetAlpha()) * KF_ONE_OVER_255;
        f32 lfR2 = static_cast<f32>(lColourB.GetRed()) * KF_ONE_OVER_255;
        f32 lfG2 = static_cast<f32>(lColourB.GetGreen()) * KF_ONE_OVER_255;
        f32 lfB2 = static_cast<f32>(lColourB.GetBlue()) * KF_ONE_OVER_255;
        f32 lfA2 = static_cast<f32>(lColourB.GetAlpha()) * KF_ONE_OVER_255;
        return RGBA(static_cast<u8>(((lfR2 - lfR1) * lfT + lfR1) * 255.0f),
                    static_cast<u8>(((lfG2 - lfG1) * lfT + lfG1) * 255.0f),
                    static_cast<u8>(((lfB2 - lfB1) * lfT + lfB1) * 255.0f),
                    static_cast<u8>(((lfA2 - lfA1) * lfT + lfA1) * 255.0f));
    }

    // DWARF CgsFontRenderer.cpp:462, namespace CgsGraphics, printed without `extern`: a file-local `RGBA8 Min(RGBA8, RGBA8)`.
    // ARTIST expands it at the glyph's gradient colour (0x82800410..0x82800440): the first colour is kept only when each of
    // its red, green and blue is below the other's (alpha is not compared); otherwise the second colour is the result.
    static renderengine::RGBA8 Min(renderengine::RGBA8 lColourA, renderengine::RGBA8 lColourB)
    {
        if (lColourA.GetRed() < lColourB.GetRed() &&
            lColourA.GetGreen() < lColourB.GetGreen() &&
            lColourA.GetBlue() < lColourB.GetBlue())
        {
            return lColourA;
        }
        return lColourB;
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
    // DWARF CgsFontRenderer.cpp:78 `const float32_t KF_EMBOSSED_CUTOFF_HEIGHT`, ARTIST 0x820D4C64 = 35.0 (the word after KF_GRADIENT_SCALE;
    // RenderStringInternal 0x827FFF64 compares the font height against it).
    static const f32 KF_EMBOSSED_CUTOFF_HEIGHT = 35.0f;
    // TextObject's private constants (DWARF CgsFontRenderer.h:164 / :165, printed `extern const float32_t`): ARTIST
    // 0x820D4C68 = 15.0, 0x820D4C6C = 5.0, the words after KF_GRADIENT_SCALE and the 35.0 at 0x820D4C64.
    const f32 TextObject::KF_MIN_AUTOSIZED_FONT_SIZE = 15.0f;
    const f32 TextObject::KF_MIN_AUTOSIZED_SLACK_SPACE = 5.0f;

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
}

namespace CgsGraphics
{

    // DWARF CgsFontRenderer.cpp:395 (declared in CgsFontRenderer.h:351): the italic shear of one glyph quad. ARTIST keeps no out-of-line
    // copy: the unity inlines it at its two callers (RenderStringInternal 0x827FF670 at 0x828005F8, RenderStringFadingY 0x82800798). The
    // quad is six vertices (bottom-left twice, bottom-right, top-left, top-right twice): the four middle ones lean by (the bottom edge
    // minus their height) * KF_ITALIC_EXTENT, which leaves the bottom row where it is and shears the top row.
    void TextRenderer::ItaliciseVertices(Im2dVertex* lpVertices, f32 lfBottomEdge)
    {
        lpVertices[1].mv2Pos.SetX(lpVertices[1].mv2Pos.x + (lfBottomEdge - lpVertices[1].mv2Pos.y) * KF_ITALIC_EXTENT);
        lpVertices[2].mv2Pos.SetX(lpVertices[2].mv2Pos.x + (lfBottomEdge - lpVertices[2].mv2Pos.y) * KF_ITALIC_EXTENT);
        lpVertices[3].mv2Pos.SetX(lpVertices[3].mv2Pos.x + (lfBottomEdge - lpVertices[3].mv2Pos.y) * KF_ITALIC_EXTENT);
        lpVertices[4].mv2Pos.SetX(lpVertices[4].mv2Pos.x + (lfBottomEdge - lpVertices[4].mv2Pos.y) * KF_ITALIC_EXTENT);
    }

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

        const f32 lfCurrentFontHeight = *mpfCurrentFontHeight;
        const f32 lrProportionalWidth =
            (mv2BottomRight.x - mv2TopLeft.x) / lfCurrentFontHeight;
        const CgsUtf8* lpString = mpUtf8String;
        u32 luNumLines = 1;
        const CgsUtf8* lpStringEnd;

        CGS_ASSERT_AT(lppLine != NULL, "lppLine != NULL", CGS_ARTIST_CGSFONTRENDERER_FILE, 176);
        *lppLine = lpString;

        while (*lpString != 0)
        {
            bool lbNewLineFound = false;
            mpFont->GetStringStartAndEnd(lpString, lrProportionalWidth, &lpString, &lpStringEnd, true);
            lpString = lpStringEnd;

            if (mbMultiLine != 0)
            {
                while (*lpString == '\r' || *lpString == '\n')
                {
                    if (*lpString == '\n')
                    {
                        ++luNumLines;
                        lbNewLineFound = true;
                        if (luStartLine == luNumLines)
                            *lppLine = lpString + 1;
                    }
                    ++lpString;
                }
            }

            if (mbWordWrap != 0 && !lbNewLineFound)
            {
                ++luNumLines;
                if (luStartLine == luNumLines)
                    *lppLine = lpString;
            }
        }

        return luNumLines;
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

    // X360 0x827FF670 (DWARF CgsFontRenderer.cpp:508, locals :512..:556). The body follows ARTIST's statement structure, taken from
    // the asm and the PS3 line table (CgsFontRenderer.cpp :508..:950): the asserts and the locals, then one pass per line of text
    // (multi-line / word-wrapped objects measure a line with Font::GetStringStartAndEnd, a plain object takes the whole string),
    // the per-glyph quad (six vertices: UV, position, colour, italic, cache-line pre-zero) and the effect passes (background,
    // border, drop shadow, emboss, or the plain submit). ARTIST's file lines run 3 above the DWARF's at the head (the three
    // object asserts :521 / :522 / :523) and 25 above it from the streamed asserts of the line walk on.
    //
    // lpUtf8String and lpUtf8StringEnd are passed by address to Font::GetStringStartAndEnd, which is why ARTIST keeps them
    // (and the other locals that cross its calls) in the frame and reloads them after every call.
    //
    // Source facts the compile settled (each changed the bytes toward ARTIST): the glyph loop is `for (;;)` with the exits at the
    // `^^` skip and after the pointer increment (a `while (p != end)` header test is not in ARTIST); the plain-string arm is the
    // else branch of the multi-line / word-wrap test (the hoisted assert strings then come in ARTIST's order); `lbEmboss` is a
    // bool local and the plain submit is the `!lbEmboss` arm; the colour scales are computed before the gradient test. The pairs are
    // read through GetX() / GetY() (the PS3 forms the address of mv2TopLeft, mv2BottomRight, mStart and mDimensionsUV first and loads
    // at 0 / 4 from it, 0xAD99E0, 0xAD9A3C, 0xADA588). The product of lfOffsetX and the cursor's step stand in the PS3's order
    // (0xADA494..0xADA4C0, 0xADABAC..0xADABBC, no fast maths there). lpFontChar starts as NULL in both: ARTIST reloads it before the
    // two gradient colours and the alternate colour behind the `dcbzl` (0x82800678, 0x82801888), the order of their first values. Nothing
    // reads the NULL, and no build shows it.
    void TextRenderer::RenderStringInternal(const TextObject& lTextObject, EImRenderingType leRenderingType)
    {
        using CgsResource::CgsUtf8;
        using CgsResource::FontChar;

        const u32 KU_NUM_VERTS_PER_CHARACTER = 6;

        CGS_ASSERT_AT(lTextObject.mpFont != CgsResource::NULLResourceHandle, "No Font set in Text Object", CGS_ARTIST_CGSFONTRENDERER_FILE, 521);
        CGS_ASSERT_AT(lTextObject.GetText() != NULL, "No String set in Text Object", CGS_ARTIST_CGSFONTRENDERER_FILE, 522);
        CGS_ASSERT_AT(lTextObject.mpFont->mpTextureState != NULL, "No texture state in Text Object's font", CGS_ARTIST_CGSFONTRENDERER_FILE, 523);

        mauVertexCount[leRenderingType] = 0;

        CgsResource::SafeResourceHandle<CgsResource::Font> lpFont = lTextObject.mpFont;
        f32 lfCurrentFontHeight = *lTextObject.mpfCurrentFontHeight;
        const CgsUtf8* lpUtf8String = lTextObject.GetText();
        f32 lfLeft = lTextObject.mv2TopLeft.GetX();
        f32 lfTop = lTextObject.mv2TopLeft.GetY();
        f32 lfVColourScale = rw::math::fpu::Abs((lfCurrentFontHeight / lpFont->mScaleUV.GetY()) * KF_GRADIENT_SCALE);
        Basic2dColouredVertex::Vector2 lUVScale = lpFont->mScaleUV * lfCurrentFontHeight;
        Basic2dColouredVertex::Vector2 lCursor(lfLeft, lfTop);
        f32 lfProportionalWidth = (lTextObject.mv2BottomRight.GetX() - lTextObject.mv2TopLeft.GetX()) / lfCurrentFontHeight;
        const FontChar* lpFontChar = NULL;
        Im2dVertex* lpVerts;
        const CgsUtf8* lpUtf8StringEnd = NULL;
        RGBA lGradientColour1 = lTextObject.mGradientColour1;
        RGBA lGradientColour2 = lTextObject.mGradientColour2;
        s32 liAlternateColour = -1;
        u32 luLineLength;
        bool lbNewLineFound = true;

        CGS_ASSERT_STREAM_AT(CgsUnicode::IsValidUtf8String(lpUtf8String), "invalid string : \"" << reinterpret_cast<const char*>(lpUtf8String) << "\"\n",
                             CGS_ARTIST_CGSFONTRENDERER_FILE, 562);

        while (*lpUtf8String != 0)
        {
            if (lTextObject.mbMultiLine != 0 || lTextObject.mbWordWrap != 0)
            {
                if (lTextObject.mbMultiLine != 0)
                {
                    while (*lpUtf8String == '\r' || *lpUtf8String == '\n')
                    {
                        if (*lpUtf8String == '\n')
                        {
                            lCursor.SetY(lCursor.GetY() + lfCurrentFontHeight);
                            lbNewLineFound = true;
                        }
                        lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                    }
                }
                if (*lpUtf8String == 0)
                {
                    break;
                }
                if (lTextObject.mbWordWrap != 0 && !lbNewLineFound)
                {
                    lCursor.SetY(lCursor.GetY() + lfCurrentFontHeight);
                }
                lbNewLineFound = false;
                if (lCursor.GetY() >= lTextObject.mv2BottomRight.GetY())
                {
                    return;
                }

                f32 lfLineWidth = lpFont->GetStringStartAndEnd(lpUtf8String, lfProportionalWidth, &lpUtf8String, &lpUtf8StringEnd, true);
                if (lTextObject.meAlignment == TextObject::E_ALIGNMENT_RIGHT)
                {
                    lfLineWidth *= lTextObject.mfCharSpacingMultiplier;
                }
                CGS_ASSERT_STREAM_AT(lTextObject.meAlignment > TextObject::E_ALIGNMENT_START && lTextObject.meAlignment <= TextObject::E_ALIGNMENT_COUNT,
                                     "Invalid alignment in TextRenderer::RenderString", CGS_ARTIST_CGSFONTRENDERER_FILE, 628);
                f32 lfOffsetX = (lfProportionalWidth - lfLineWidth) * lfCurrentFontHeight * KAF_ALIGNMENT_MULTIPLIERS[lTextObject.meAlignment];
                lCursor.SetX(lTextObject.mv2TopLeft.GetX() + lfOffsetX);
                if (*lpUtf8String != 0)
                {
                    lCursor.x -= lpFont->GetFontChar(lpUtf8String)->mStart.GetX() * lfCurrentFontHeight;
                }

                luLineLength = 0;
                for (const CgsUtf8* lpUtf8CurrChar = lpUtf8String; lpUtf8CurrChar != lpUtf8StringEnd;
                     lpUtf8CurrChar = CgsUnicode::IncrementUtf8Pointer(lpUtf8CurrChar))
                {
                    CGS_ASSERT_STREAM_AT(lpUtf8CurrChar < lpUtf8StringEnd,
                                         "Went past end of string " << reinterpret_cast<const char*>(lTextObject.GetText()) << " at "
                                         << reinterpret_cast<const char*>(lpUtf8CurrChar),
                                         CGS_ARTIST_CGSFONTRENDERER_FILE, 648);
                    ++luLineLength;
                }
            }
            else
            {
                // A plain object: the line is the whole string, its width the one Prepare measured.
                const u32 luStringLengthInBytes = CgsUnicode::ByteLength(lpUtf8String);
                luLineLength = CgsUnicode::StringLength(lpUtf8String);
                f32 lfLineWidth = lTextObject.GetStringWidth();
                if (lTextObject.meAlignment == TextObject::E_ALIGNMENT_RIGHT)
                {
                    // ARTIST 0x827FFA00..0x827FFA3C: the right-alignment spacing is skipped for the two first SKUs
                    // unless the first DLC data pack is available.
                    const CgsLanguage::ESku leSku = CgsSystem::HardwareSku::GetSku();
                    const bool lbPackAvailable = BrnResource::g_DLCFeatureAvailability.IsPackAvailable(BrnResource::E_DLC_DATA_PACK_START);
                    if (!(leSku == CgsLanguage::E_SKU_EURO_1 || leSku == CgsLanguage::E_SKU_US) || lbPackAvailable)
                    {
                        lfLineWidth *= lTextObject.mfCharSpacingMultiplier;
                    }
                }
                f32 lfOffsetX = (lfProportionalWidth - lfLineWidth) * lfCurrentFontHeight * KAF_ALIGNMENT_MULTIPLIERS[lTextObject.meAlignment];
                lCursor.SetX(lTextObject.mv2TopLeft.GetX() + lfOffsetX);
                lpUtf8StringEnd = lpUtf8String + luStringLengthInBytes;
            }
            if (luLineLength == 0)
            {
                continue;
            }

            bool lbFoundNonWhiteSpace = false;
            for (const CgsUtf8* lpUtf8CurrChar = lpUtf8String; lpUtf8CurrChar != lpUtf8StringEnd;
                 lpUtf8CurrChar = CgsUnicode::IncrementUtf8Pointer(lpUtf8CurrChar))
            {
                CGS_ASSERT_AT(lpUtf8CurrChar < lpUtf8StringEnd, "lpUtf8CurrChar < lpUtf8StringEnd", CGS_ARTIST_CGSFONTRENDERER_FILE, 709);
                const CgsUtf8 lCurrChar = *lpUtf8CurrChar;
                if (lCurrChar != ' ' && lCurrChar != '\r' && lCurrChar != '\n' && (lCurrChar != 0xC2 || lpUtf8CurrChar[1] != 0xA0))
                {
                    lbFoundNonWhiteSpace = true;
                    break;
                }
            }
            if (!lbFoundNonWhiteSpace)
            {
                lpUtf8String = lpUtf8StringEnd;
                continue;
            }

            CGS_ASSERT_AT(mapaVertices[leRenderingType] == NULL, "mapaVertices[leRenderingType] == NULL", CGS_ARTIST_CGSFONTRENDERER_FILE, 732);
            lpVerts = RenderBufferRenderStart(KU_NUM_VERTS_PER_CHARACTER * luLineLength, leRenderingType);
            mapaVertices[leRenderingType] = lpVerts;
            u32 luVertexCount;                                   // PS3 :711, both zeros on :712
            mauVertexCount[leRenderingType] = luVertexCount = 0;

            for (;;)
            {
                if (*lpUtf8String == '^')
                {
                    if (liAlternateColour > -1 && lpUtf8String[1] == '^')
                    {
                        lpUtf8String += 2;
                        liAlternateColour = -1;
                        if (lpUtf8String >= lpUtf8StringEnd)
                        {
                            break;
                        }
                    }
                    else if (lpUtf8String[1] >= '0' && lpUtf8String[1] <= '9')
                    {
                        const CgsUtf8* lpUtf8NumberEnd = lpUtf8String + 1;
                        s32 liNumber = 0;
                        s32 liNumDigits = 0;
                        while (lpUtf8NumberEnd != lpUtf8StringEnd && *lpUtf8NumberEnd != '^')
                        {
                            liNumber = liNumber * 10 + (*lpUtf8NumberEnd - '0');
                            ++liNumDigits;
                            lpUtf8NumberEnd = CgsUnicode::IncrementUtf8Pointer(lpUtf8NumberEnd);
                        }
                        if (liNumDigits > 0)
                        {
                            lpUtf8String += liNumDigits + 2;
                            liAlternateColour = liNumber;
                            if (liAlternateColour < 0 || liAlternateColour >= lTextObject.GetNumAlternateColours())
                            {
                                liAlternateColour = -1;
                            }
                        }
                    }
                }

                CGS_ASSERT_STREAM_AT(lpUtf8String >= lTextObject.GetText(),
                                     "string is before the start character : " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lpUtf8String)
                                     << " shouldn't be before " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lTextObject.GetText()) << "\n",
                                     CGS_ARTIST_CGSFONTRENDERER_FILE, 790);
                CGS_ASSERT_STREAM_AT(lpUtf8String < lpUtf8StringEnd,
                                     "string is after the end string : " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lpUtf8String)
                                     << " shouldn't be equal to or after " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lpUtf8StringEnd) << "\n",
                                     CGS_ARTIST_CGSFONTRENDERER_FILE, 791);

                lpFontChar = lpFont->GetFontChar(lpUtf8String);
                if (lpFontChar->IsRenderable() && lpVerts != NULL)
                {
                    f32 lfLeftU = lpFontChar->mTopLeftUV.GetX();
                    f32 lfTopV = lpFontChar->mTopLeftUV.GetY();
                    f32 lfRightU = lfLeftU + lpFontChar->mDimensionsUV.GetX();
                    f32 lfBottomV = lfTopV + lpFontChar->mDimensionsUV.GetY();

                    lpVerts[0].mv2Tex0UV.Set(lfLeftU, lfBottomV);
                    lpVerts[1].mv2Tex0UV.Set(lfLeftU, lfBottomV);
                    lpVerts[2].mv2Tex0UV.Set(lfRightU, lfBottomV);
                    lpVerts[3].mv2Tex0UV.Set(lfLeftU, lfTopV);
                    lpVerts[4].mv2Tex0UV.Set(lfRightU, lfTopV);
                    lpVerts[5].mv2Tex0UV.Set(lfRightU, lfTopV);

                    Basic2dColouredVertex::Vector2 lStartTimesScale = lUVScale * lpFontChar->mStart;
                    Basic2dColouredVertex::Vector2 lScaleTimesSize = lUVScale * lpFontChar->mDimensionsUV;
                    Basic2dColouredVertex::Vector2 lTopLeft = lStartTimesScale + lCursor;
                    Basic2dColouredVertex::Vector2 lBottomRight = lTopLeft;
                    lBottomRight += lScaleTimesSize;

                    lpVerts[0].mv2Pos.Set(lTopLeft.GetX(), lBottomRight.GetY());
                    lpVerts[1].mv2Pos.Set(lTopLeft.GetX(), lBottomRight.GetY());
                    lpVerts[2].mv2Pos = lBottomRight;
                    lpVerts[3].mv2Pos = lTopLeft;
                    lpVerts[4].mv2Pos.Set(lBottomRight.GetX(), lTopLeft.GetY());
                    lpVerts[5].mv2Pos.Set(lBottomRight.GetX(), lTopLeft.GetY());

                    f32 lfTopColourScale = lpFontChar->mStart.GetY() * lfVColourScale;
                    f32 lfBottomColourScale = lpFontChar->mDimensionsUV.GetY() * lfVColourScale + lfTopColourScale;
                    if (lTextObject.mbGradient)
                    {
                        {
                            renderengine::RGBA8 lTopColour(Interpolate(lGradientColour1, lGradientColour2, lfTopColourScale));
                            renderengine::RGBA8 lBottomColour = Min(Interpolate(lGradientColour1, lGradientColour2, lfBottomColourScale), renderengine::RGBA8(lGradientColour2));
                            lpVerts[0].mv4Colour = lBottomColour;
                            lpVerts[1].mv4Colour = lBottomColour;
                            lpVerts[2].mv4Colour = lBottomColour;
                            lpVerts[3].mv4Colour = lTopColour;
                            lpVerts[4].mv4Colour = lTopColour;
                            lpVerts[5].mv4Colour = lTopColour;
                        }
                    }
                    else if (liAlternateColour >= 0 && liAlternateColour < lTextObject.GetNumAlternateColours())
                    {
                        renderengine::RGBA8 lColour(lTextObject.GetAlternateColour(liAlternateColour));
                        lpVerts[0].mv4Colour = lColour;
                        lpVerts[1].mv4Colour = lColour;
                        lpVerts[2].mv4Colour = lColour;
                        lpVerts[3].mv4Colour = lColour;
                        lpVerts[4].mv4Colour = lColour;
                        lpVerts[5].mv4Colour = lColour;
                    }
                    else
                    {
                        lpVerts[0].mv4Colour = renderengine::RGBA8(lTextObject.mTextColour);
                        lpVerts[1].mv4Colour = renderengine::RGBA8(lTextObject.mTextColour);
                        lpVerts[2].mv4Colour = renderengine::RGBA8(lTextObject.mTextColour);
                        lpVerts[3].mv4Colour = renderengine::RGBA8(lTextObject.mTextColour);
                        lpVerts[4].mv4Colour = renderengine::RGBA8(lTextObject.mTextColour);
                        lpVerts[5].mv4Colour = renderengine::RGBA8(lTextObject.mTextColour);
                    }

                    if (lTextObject.mbItalic)
                    {
                        f32 lfBottomEdge = lCursor.GetY() + lfCurrentFontHeight;
                        ItaliciseVertices(lpVerts, lfBottomEdge);
                    }

                    // ARTIST 0x82800660..0x82800668: `dcbzl` on the line after the next quad (the PS3 table: lpVerts + 248).
                    // DWARF's luAddress (:864) belongs to the PS3 form of the clear, which takes one address; __dcbz128 takes offset and base.
                    __dcbz128(128, lpVerts + KU_NUM_VERTS_PER_CHARACTER);
                    lpVerts += KU_NUM_VERTS_PER_CHARACTER;
                    luVertexCount += KU_NUM_VERTS_PER_CHARACTER;
                }

                lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                if (lpUtf8String == lpUtf8StringEnd)
                {
                    break;
                }
                CGS_ASSERT_AT(lpUtf8String >= lTextObject.GetText(), "lpUtf8String >= lTextObject.GetText()", CGS_ARTIST_CGSFONTRENDERER_FILE, 903);
                CGS_ASSERT_AT(lpUtf8String < lpUtf8StringEnd, "lpUtf8String < lpUtf8StringEnd", CGS_ARTIST_CGSFONTRENDERER_FILE, 904);
                lCursor.x += lUVScale.x * lpFontChar->mfAdvance * lTextObject.mfCharSpacingMultiplier;
            }

            if (lpVerts != NULL)
            {
                mauVertexCount[leRenderingType] = luVertexCount;
                CGS_ASSERT_AT(luVertexCount >= 3, "luVertexCount >= 3", CGS_ARTIST_CGSFONTRENDERER_FILE, 915);

                if (lTextObject.mbBackground)
                {
                    RenderBufferSetTextureState(ImRendererBase::GetStateLibrary().mpTextureState_Untextured, leRenderingType);
                    RenderBackground(lTextObject.mv2TopLeft, lTextObject.mv2BottomRight, lTextObject.mBackgroundColours, leRenderingType);
                }
                if (lTextObject.mbBorder)
                {
                    RenderBufferSetTextureState(ImRendererBase::GetStateLibrary().mpTextureState_Untextured, leRenderingType);
                    RenderBorder(lTextObject.mv2TopLeft, lTextObject.mv2BottomRight, lTextObject.mBorderColour, leRenderingType);
                }
                if (lTextObject.mbDropShadow)
                {
                    RenderBufferSetTextureState(lpFont->mpTextureState, leRenderingType);
                    RenderDropShadow(lTextObject.mDropShadowColour, leRenderingType);
                }
                bool lbEmboss = lTextObject.mbEmbossed && lfCurrentFontHeight >= KF_EMBOSSED_CUTOFF_HEIGHT;
                if (!lbEmboss)
                {
                    RenderBufferSetTextureState(lpFont->mpTextureState, leRenderingType);
                    RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, mapaVertices[leRenderingType], mauVertexCount[leRenderingType], leRenderingType);
                    mapaVertices[leRenderingType] = NULL;
                }
                else
                {
                    RenderBufferSetTextureState(lpFont->mpTextureState, leRenderingType);
                    RenderEmboss(leRenderingType);
                }
            }
        }

        CGS_ASSERT_AT(mapaVertices[leRenderingType] == NULL, "mapaVertices[leRenderingType] == NULL", CGS_ARTIST_CGSFONTRENDERER_FILE, 970);
    }

    // X360 0x82800798 (DWARF CgsFontRenderer.h:313 / CgsFontRenderer.cpp:966, locals :973..:1017). Render the text object's string
    // clipped and faded to a vertical window: each glyph quad is cut at lfTopFadeStart and lfBottomFadeEnd (its V range follows), and
    // its top and bottom rows fade in over [lfTopFadeStart, lfTopFadeEnd] and out over [lfBottomFadeStart, lfBottomFadeEnd] (the
    // fade scales the colours' alpha). The line walk, the colour codes and the effect passes are RenderStringInternal's (this copy
    // predates its right-alignment SKU test: ARTIST's has none); a line wholly outside the window reserves no vertices. ARTIST's file
    // lines here run 25 above the DWARF's. The render type is the Buffered slot throughout.
    void TextRenderer::RenderStringFadingY(Im2dRenderBuffer* lpIm2dRenderBuffer, const TextObject& lTextObject,
                                           f32 lfTopFadeStart, f32 lfTopFadeEnd,
                                           f32 lfBottomFadeStart, f32 lfBottomFadeEnd)
    {
        using CgsResource::CgsUtf8;
        using CgsResource::FontChar;

        mpIm2dRenderBuffer = lpIm2dRenderBuffer;
        mpIm3dRenderBuffer = NULL;

        const u32 KU_NUM_VERTS_PER_CHARACTER = 6;

        CGS_ASSERT_AT(lTextObject.mpFont != CgsResource::NULLResourceHandle, "No Font set in Text Object", CGS_ARTIST_CGSFONTRENDERER_FILE, 1004);
        CGS_ASSERT_AT(lTextObject.GetText() != NULL, "No String set in Text Object", CGS_ARTIST_CGSFONTRENDERER_FILE, 1005);
        CGS_ASSERT_AT(lTextObject.mpFont->mpTextureState != NULL, "No texture state in Text Object's font", CGS_ARTIST_CGSFONTRENDERER_FILE, 1006);

        mauVertexCount[EImRenderingType_Buffered] = 0;

        CgsResource::SafeResourceHandle<CgsResource::Font> lpFont = lTextObject.mpFont;
        f32 lfCurrentFontHeight = *lTextObject.mpfCurrentFontHeight;
        const CgsUtf8* lpUtf8String = lTextObject.GetText();
        f32 lfLeft = lTextObject.mv2TopLeft.GetX();
        f32 lfTop = lTextObject.mv2TopLeft.GetY();
        f32 lfVColourScale = rw::math::fpu::Abs((lfCurrentFontHeight / lpFont->mScaleUV.GetY()) * KF_GRADIENT_SCALE);
        Basic2dColouredVertex::Vector2 lUVScale = lpFont->mScaleUV * lfCurrentFontHeight;
        Basic2dColouredVertex::Vector2 lCursor(lfLeft, lfTop);
        f32 lfProportionalWidth = (lTextObject.mv2BottomRight.GetX() - lTextObject.mv2TopLeft.GetX()) / lfCurrentFontHeight;
        const FontChar* lpFontChar = NULL;
        Im2dVertex* lpVerts;
        const CgsUtf8* lpUtf8StringEnd = NULL;
        RGBA lGradientColour1 = lTextObject.mGradientColour1;
        RGBA lGradientColour2 = lTextObject.mGradientColour2;
        s32 liAlternateColour = -1;
        u32 luLineLength;
        bool lbNewLineFound = true;

        CGS_ASSERT_STREAM_AT(CgsUnicode::IsValidUtf8String(lpUtf8String), "invalid string : \"" << reinterpret_cast<const char*>(lpUtf8String) << "\"\n",
                             CGS_ARTIST_CGSFONTRENDERER_FILE, 1045);

        while (*lpUtf8String != 0)
        {
            if (lTextObject.mbMultiLine != 0 || lTextObject.mbWordWrap != 0)
            {
                if (lTextObject.mbMultiLine != 0)
                {
                    while (*lpUtf8String == '\r' || *lpUtf8String == '\n')
                    {
                        if (*lpUtf8String == '\n')
                        {
                            lCursor.SetY(lCursor.GetY() + lfCurrentFontHeight);
                            lbNewLineFound = true;
                        }
                        lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                    }
                }
                if (*lpUtf8String == 0)
                {
                    break;
                }
                if (lTextObject.mbWordWrap != 0 && !lbNewLineFound)
                {
                    lCursor.SetY(lCursor.GetY() + lfCurrentFontHeight);
                }
                lbNewLineFound = false;
                if (lCursor.GetY() >= lTextObject.mv2BottomRight.GetY())
                {
                    return;
                }

                f32 lfLineWidth = lpFont->GetStringStartAndEnd(lpUtf8String, lfProportionalWidth, &lpUtf8String, &lpUtf8StringEnd, true);
                if (lTextObject.meAlignment == TextObject::E_ALIGNMENT_RIGHT)
                {
                    lfLineWidth *= lTextObject.mfCharSpacingMultiplier;
                }
                CGS_ASSERT_STREAM_AT(lTextObject.meAlignment > TextObject::E_ALIGNMENT_START && lTextObject.meAlignment <= TextObject::E_ALIGNMENT_COUNT,
                                     "Invalid alignment in TextRenderer::RenderString", CGS_ARTIST_CGSFONTRENDERER_FILE, 1101);
                f32 lfOffsetX = (lfProportionalWidth - lfLineWidth) * lfCurrentFontHeight * KAF_ALIGNMENT_MULTIPLIERS[lTextObject.meAlignment];
                lCursor.SetX(lTextObject.mv2TopLeft.GetX() + lfOffsetX);
                if (*lpUtf8String != 0)
                {
                    lCursor.x -= lpFont->GetFontChar(lpUtf8String)->mStart.GetX() * lfCurrentFontHeight;
                }

                luLineLength = 0;
                for (const CgsUtf8* lpUtf8CurrChar = lpUtf8String; lpUtf8CurrChar != lpUtf8StringEnd;
                     lpUtf8CurrChar = CgsUnicode::IncrementUtf8Pointer(lpUtf8CurrChar))
                {
                    CGS_ASSERT_STREAM_AT(lpUtf8CurrChar < lpUtf8StringEnd,
                                         "Went past end of string " << reinterpret_cast<const char*>(lTextObject.GetText()) << " at "
                                         << reinterpret_cast<const char*>(lpUtf8CurrChar),
                                         CGS_ARTIST_CGSFONTRENDERER_FILE, 1121);
                    ++luLineLength;
                }
            }
            else
            {
                const u32 luStringLengthInBytes = CgsUnicode::ByteLength(lpUtf8String);
                luLineLength = CgsUnicode::StringLength(lpUtf8String);
                f32 lfLineWidth = lTextObject.GetStringWidth();
                if (lTextObject.meAlignment == TextObject::E_ALIGNMENT_RIGHT)
                {
                    lfLineWidth *= lTextObject.mfCharSpacingMultiplier;
                }
                f32 lfOffsetX = (lfProportionalWidth - lfLineWidth) * lfCurrentFontHeight * KAF_ALIGNMENT_MULTIPLIERS[lTextObject.meAlignment];
                lCursor.SetX(lTextObject.mv2TopLeft.GetX() + lfOffsetX);
                lpUtf8StringEnd = lpUtf8String + luStringLengthInBytes;
            }
            if (luLineLength == 0)
            {
                continue;
            }

            bool lbFoundNonWhiteSpace = false;
            for (const CgsUtf8* lpUtf8CurrChar = lpUtf8String; lpUtf8CurrChar != lpUtf8StringEnd;
                 lpUtf8CurrChar = CgsUnicode::IncrementUtf8Pointer(lpUtf8CurrChar))
            {
                CGS_ASSERT_AT(lpUtf8CurrChar < lpUtf8StringEnd, "lpUtf8CurrChar < lpUtf8StringEnd", CGS_ARTIST_CGSFONTRENDERER_FILE, 1170);
                const CgsUtf8 lCurrChar = *lpUtf8CurrChar;
                if (lCurrChar != ' ' && lCurrChar != '\r' && lCurrChar != '\n' && (lCurrChar != 0xC2 || lpUtf8CurrChar[1] != 0xA0))
                {
                    lbFoundNonWhiteSpace = true;
                    break;
                }
            }
            if (!lbFoundNonWhiteSpace)
            {
                lpUtf8String = lpUtf8StringEnd;
                continue;
            }

            bool lbOutOfBox = lCursor.GetY() > lfBottomFadeEnd || (lCursor.GetY() + lfCurrentFontHeight) < lfTopFadeStart;
            CGS_ASSERT_AT(mapaVertices[EImRenderingType_Buffered] == NULL, "mapaVertices[EImRenderingType_Buffered] == NULL", CGS_ARTIST_CGSFONTRENDERER_FILE, 1195);
            if (!lbOutOfBox)
            {
                lpVerts = RenderBufferRenderStart(KU_NUM_VERTS_PER_CHARACTER * luLineLength, EImRenderingType_Buffered);
            }
            else
            {
                lpVerts = NULL;
            }
            mapaVertices[EImRenderingType_Buffered] = lpVerts;
            u32 luVertexCount;                                   // PS3 :1181, both zeros on :1182
            mauVertexCount[EImRenderingType_Buffered] = luVertexCount = 0;

            for (;;)
            {
                if (*lpUtf8String == '^')
                {
                    if (liAlternateColour > -1 && lpUtf8String[1] == '^')
                    {
                        lpUtf8String += 2;
                        liAlternateColour = -1;
                        if (lpUtf8String >= lpUtf8StringEnd)
                        {
                            break;
                        }
                    }
                    else if (lpUtf8String[1] >= '0' && lpUtf8String[1] <= '9')
                    {
                        const CgsUtf8* lpUtf8NumberEnd = lpUtf8String + 1;
                        s32 liNumber = 0;
                        s32 liNumDigits = 0;
                        while (lpUtf8NumberEnd != lpUtf8StringEnd && *lpUtf8NumberEnd != '^')
                        {
                            liNumber = liNumber * 10 + (*lpUtf8NumberEnd - '0');
                            ++liNumDigits;
                            lpUtf8NumberEnd = CgsUnicode::IncrementUtf8Pointer(lpUtf8NumberEnd);
                        }
                        if (liNumDigits > 0)
                        {
                            lpUtf8String += liNumDigits + 2;
                            liAlternateColour = liNumber;
                            if (liAlternateColour < 0 || liAlternateColour >= lTextObject.GetNumAlternateColours())
                            {
                                liAlternateColour = -1;
                            }
                        }
                    }
                }

                CGS_ASSERT_STREAM_AT(lpUtf8String >= lTextObject.GetText(),
                                     "string is before the start character : " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lpUtf8String)
                                     << " shouldn't be before " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lTextObject.GetText()) << "\n",
                                     CGS_ARTIST_CGSFONTRENDERER_FILE, 1260);
                CGS_ASSERT_STREAM_AT(lpUtf8String < lpUtf8StringEnd,
                                     "string is after the end string : " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lpUtf8String)
                                     << " shouldn't be equal to or after " << CgsDev::E_PRINTMODE_HEXONCE << reinterpret_cast<u32>(lpUtf8StringEnd) << "\n",
                                     CGS_ARTIST_CGSFONTRENDERER_FILE, 1261);

                lpFontChar = lpFont->GetFontChar(lpUtf8String);
                if (lpFontChar->IsRenderable() && lpVerts != NULL)
                {
                    Basic2dColouredVertex::Vector2 lStartTimesScale = lUVScale * lpFontChar->mStart;
                    Basic2dColouredVertex::Vector2 lScaleTimesSize = lUVScale * lpFontChar->mDimensionsUV;
                    Basic2dColouredVertex::Vector2 lTopLeft = lStartTimesScale + lCursor;
                    Basic2dColouredVertex::Vector2 lBottomRight = lTopLeft + lScaleTimesSize;

                    f32 lfTopVInterp = 0.0f;
                    if (lTopLeft.GetY() < lfTopFadeStart)
                    {
                        lfTopVInterp = (lfTopFadeStart - lTopLeft.GetY()) / lScaleTimesSize.GetY();
                        lTopLeft.SetY(lfTopFadeStart);
                    }
                    f32 lfBottomVInterp = 1.0f;
                    if (lBottomRight.GetY() > lfBottomFadeEnd)
                    {
                        lfBottomVInterp = (lfBottomFadeEnd - lTopLeft.GetY()) / lScaleTimesSize.GetY();
                        lBottomRight.SetY(lfBottomFadeEnd);
                    }
                    f32 lfTopFade = 1.0f;
                    if (lTopLeft.GetY() >= lfTopFadeStart && lTopLeft.GetY() <= lfTopFadeEnd)
                    {
                        lfTopFade = (lTopLeft.GetY() - lfTopFadeStart) / (lfTopFadeEnd - lfTopFadeStart);
                    }
                    f32 lfBottomFade = 1.0f;
                    if (lBottomRight.GetY() >= lfBottomFadeStart && lBottomRight.GetY() <= lfBottomFadeEnd)
                    {
                        lfBottomFade = (lBottomRight.GetY() - lfBottomFadeEnd) / (lfBottomFadeStart - lfBottomFadeEnd);
                    }
                    if (lTopLeft.GetY() > lfBottomFadeEnd || lBottomRight.GetY() < lfTopFadeStart)
                    {
                        lTopLeft = lBottomRight;
                    }

                    lpVerts[0].mv2Pos.Set(lTopLeft.GetX(), lBottomRight.GetY());
                    lpVerts[1].mv2Pos.Set(lTopLeft.GetX(), lBottomRight.GetY());
                    lpVerts[2].mv2Pos = lBottomRight;
                    lpVerts[3].mv2Pos = lTopLeft;
                    lpVerts[4].mv2Pos.Set(lBottomRight.GetX(), lTopLeft.GetY());
                    lpVerts[5].mv2Pos.Set(lBottomRight.GetX(), lTopLeft.GetY());

                    f32 lfLeftU = lpFontChar->mTopLeftUV.GetX();
                    f32 lfTopV = lpFontChar->mTopLeftUV.GetY();
                    f32 lfRightU = lfLeftU + lpFontChar->mDimensionsUV.GetX();
                    f32 lfBottomV = lfTopV + lpFontChar->mDimensionsUV.GetY();
                    f32 lfCorrectedTopV = lfTopV + (lfBottomV - lfTopV) * lfTopVInterp;
                    f32 lfCorrectedBottomV = lfTopV + (lfBottomV - lfTopV) * lfBottomVInterp;

                    lpVerts[0].mv2Tex0UV.Set(lfLeftU, lfCorrectedBottomV);
                    lpVerts[1].mv2Tex0UV.Set(lfLeftU, lfCorrectedBottomV);
                    lpVerts[2].mv2Tex0UV.Set(lfRightU, lfCorrectedBottomV);
                    lpVerts[3].mv2Tex0UV.Set(lfLeftU, lfCorrectedTopV);
                    lpVerts[4].mv2Tex0UV.Set(lfRightU, lfCorrectedTopV);
                    lpVerts[5].mv2Tex0UV.Set(lfRightU, lfCorrectedTopV);

                    f32 lfTopColourScale = lpFontChar->mStart.GetY() * lfVColourScale;
                    f32 lfBottomColourScale = lpFontChar->mDimensionsUV.GetY() * lfVColourScale + lfTopColourScale;
                    if (lTextObject.mbGradient)
                    {
                        renderengine::RGBA8 lTopColour(Interpolate(lGradientColour1, lGradientColour2, lfTopColourScale));
                        renderengine::RGBA8 lBottomColour = Min(Interpolate(lGradientColour1, lGradientColour2, lfBottomColourScale), renderengine::RGBA8(lGradientColour2));
                        lTopColour.SetAlpha(static_cast<s32>(lTopColour.GetAlpha() * lfTopFade));
                        lBottomColour.SetAlpha(static_cast<s32>(lBottomColour.GetAlpha() * lfBottomFade));
                        lpVerts[3].mv4Colour = lTopColour;
                        lpVerts[4].mv4Colour = lTopColour;
                        lpVerts[5].mv4Colour = lTopColour;
                        lpVerts[0].mv4Colour = lBottomColour;
                        lpVerts[1].mv4Colour = lBottomColour;
                        lpVerts[2].mv4Colour = lBottomColour;
                    }
                    else if (liAlternateColour >= 0 && liAlternateColour < lTextObject.GetNumAlternateColours())
                    {
                        renderengine::RGBA8 lTopColour(lTextObject.GetAlternateColour(liAlternateColour));
                        renderengine::RGBA8 lBottomColour(lTextObject.GetAlternateColour(liAlternateColour));
                        lTopColour.SetAlpha(static_cast<s32>(lTopColour.GetAlpha() * lfTopFade));
                        lBottomColour.SetAlpha(static_cast<s32>(lBottomColour.GetAlpha() * lfBottomFade));
                        lpVerts[3].mv4Colour = lTopColour;
                        lpVerts[4].mv4Colour = lTopColour;
                        lpVerts[5].mv4Colour = lTopColour;
                        lpVerts[0].mv4Colour = lBottomColour;
                        lpVerts[1].mv4Colour = lBottomColour;
                        lpVerts[2].mv4Colour = lBottomColour;
                    }
                    else
                    {
                        renderengine::RGBA8 lTopColour(lTextObject.mTextColour);
                        renderengine::RGBA8 lBottomColour(lTextObject.mTextColour);
                        lTopColour.SetAlpha(static_cast<s32>(lTopColour.GetAlpha() * lfTopFade));
                        lBottomColour.SetAlpha(static_cast<s32>(lBottomColour.GetAlpha() * lfBottomFade));
                        lpVerts[3].mv4Colour = lTopColour;
                        lpVerts[4].mv4Colour = lTopColour;
                        lpVerts[5].mv4Colour = lTopColour;
                        lpVerts[0].mv4Colour = lBottomColour;
                        lpVerts[1].mv4Colour = lBottomColour;
                        lpVerts[2].mv4Colour = lBottomColour;
                    }

                    if (lTextObject.mbItalic)
                    {
                        f32 lfBottomEdge = lCursor.GetY() + lfCurrentFontHeight;
                        ItaliciseVertices(lpVerts, lfBottomEdge);
                    }

                    // ARTIST 0x82801870..0x82801878: the same `dcbzl` on the line after the next quad as RenderStringInternal's (luAddress, :1385: as there).
                    __dcbz128(128, lpVerts + KU_NUM_VERTS_PER_CHARACTER);
                    lpVerts += KU_NUM_VERTS_PER_CHARACTER;
                    luVertexCount += KU_NUM_VERTS_PER_CHARACTER;
                }

                lpUtf8String = CgsUnicode::IncrementUtf8Pointer(lpUtf8String);
                if (lpUtf8String == lpUtf8StringEnd)
                {
                    break;
                }
                CGS_ASSERT_AT(lpUtf8String >= lTextObject.GetText(), "lpUtf8String >= lTextObject.GetText()", CGS_ARTIST_CGSFONTRENDERER_FILE, 1424);
                CGS_ASSERT_AT(lpUtf8String < lpUtf8StringEnd, "lpUtf8String < lpUtf8StringEnd", CGS_ARTIST_CGSFONTRENDERER_FILE, 1425);
                lCursor.x += lUVScale.GetX() * lpFontChar->mfAdvance * lTextObject.mfCharSpacingMultiplier;
            }

            if (lpVerts != NULL)
            {
                mauVertexCount[EImRenderingType_Buffered] = luVertexCount;
                CGS_ASSERT_AT(luVertexCount >= 3, "luVertexCount >= 3", CGS_ARTIST_CGSFONTRENDERER_FILE, 1436);

                if (lTextObject.mbBackground)
                {
                    RenderBufferSetTextureState(ImRendererBase::GetStateLibrary().mpTextureState_Untextured, EImRenderingType_Buffered);
                    RenderBackground(lTextObject.mv2TopLeft, lTextObject.mv2BottomRight, lTextObject.mBackgroundColours, EImRenderingType_Buffered);
                }
                if (lTextObject.mbBorder)
                {
                    RenderBufferSetTextureState(ImRendererBase::GetStateLibrary().mpTextureState_Untextured, EImRenderingType_Buffered);
                    RenderBorder(lTextObject.mv2TopLeft, lTextObject.mv2BottomRight, lTextObject.mBorderColour, EImRenderingType_Buffered);
                }
                if (lTextObject.mbDropShadow)
                {
                    RenderBufferSetTextureState(lpFont->mpTextureState, EImRenderingType_Buffered);
                    RenderDropShadow(lTextObject.mDropShadowColour, EImRenderingType_Buffered);
                }
                bool lbEmboss = lTextObject.mbEmbossed && lfCurrentFontHeight >= KF_EMBOSSED_CUTOFF_HEIGHT;
                if (!lbEmboss)
                {
                    RenderBufferSetTextureState(lpFont->mpTextureState, EImRenderingType_Buffered);
                    RenderBufferRenderEnd(KU_PRIMITIVE_TRIANGLE_STRIP, mapaVertices[EImRenderingType_Buffered], mauVertexCount[EImRenderingType_Buffered],
                                          EImRenderingType_Buffered);
                    mapaVertices[EImRenderingType_Buffered] = NULL;
                }
                else
                {
                    RenderBufferSetTextureState(lpFont->mpTextureState, EImRenderingType_Buffered);
                    RenderEmboss(EImRenderingType_Buffered);
                }
            }
        }

        CGS_ASSERT_AT(mapaVertices[EImRenderingType_Buffered] == NULL, "mapaVertices[EImRenderingType_Buffered] == NULL", CGS_ARTIST_CGSFONTRENDERER_FILE, 1491);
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
        CGS_ASSERT_AT(lpInVert, "lpInVert", CGS_ARTIST_CGSFONTRENDERER_FILE, 1513);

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
        CGS_ASSERT_AT(lpInVert, "lpInVert", CGS_ARTIST_CGSFONTRENDERER_FILE, 1586);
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
            CGS_ASSERT_AT(lpOutVert, "lpOutVert", CGS_ARTIST_CGSFONTRENDERER_FILE, 1606);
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
    void TextRenderer::RenderBackground(Basic2dColouredVertex::Vector2 lTopLeft, Basic2dColouredVertex::Vector2 lBottomRight,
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
    void TextRenderer::RenderBorder(Basic2dColouredVertex::Vector2 lTopLeft, Basic2dColouredVertex::Vector2 lBottomRight,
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

    // X360 0x827FA988: submit luVertexCount vertices as one primitive of the given topology.
    void TextRenderer::RenderBufferRenderEnd(u32 luPrimitiveType, const Im2dVertex* lpVertices,
                                             u32 luVertexCount, EImRenderingType leRenderingType)
    {
        CGS_ASSERT_AT(lpVertices, "lpVertices", CGS_ARTIST_CGSFONTRENDERER_FILE, 1754);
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
}
