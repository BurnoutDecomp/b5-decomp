#include "GameShared/GameClasses/Development/VectorFont/CgsVectorFont.h"

#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"  // DrawLine
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector2_operation.h"                                                      // vpu::operator* (Construct / SetSize)
#include "GameShared/GameClasses/Development/VectorFont/CgsVectorFontData.h"                   // the glyph data

#define CGS_ARTIST_CGSVECTORFONT_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/VectorFont/CgsVectorFont.cpp"

// CgsDev::VectorFont bodies, laid out in DWARF's order (CgsVectorFont.cpp:55 .. :331). A glyph is drawn as its
// CharLine strokes: each stroke endpoint is (pen + coord * mSize); the pen advances by KAN_CHARWIDTH. The stroke
// coords live in an 8x8 cell (KF_CHARWIDTH / KF_CHARHEIGHT), so Construct / SetSize divide the requested text size by
// the cell to get the per-coord scale.

namespace CgsDev
{
    using namespace CompressedFontData;

    // DWARF CgsVectorFont.cpp:57 (local lSize :58, call list Vector2::Vector2): the default font is ten units high and
    // wide, white; ARTIST expands both constructors at their callers (Debug2DImmediateRender::Construct 0x8281A258,
    // CgsAssert::Construct 0x828207E4): the size vector is built from (10, 10) and multiplied by the splatted 0.125 scale.
    void VectorFont::Construct()
    {
        const Vector2 lSize(10.0f, 10.0f);
        Construct(lSize, rw::RGBA(255, 255, 255, 255));
    }

    // DWARF :77 (call list operator*): the cell-normalised scale is the size times 0.125 (8x8 glyph cells), the VecFloat
    // splatted from a stack float (ARTIST 0x8281A26C..0x8281A2E4: lfs 0x82004010, stfs, lvx, vspltw, vmulfp128 size * scale).
    void VectorFont::Construct(Vector2 lSize, RGBA lColour)
    {
        mSize = lSize * 0.125f;
        mColour = lColour;
        mp2DRenderer = 0;
        mp3DRenderer = 0;
    }

    // DWARF :85 (call list operator*).
    void VectorFont::SetSize(Vector2 lSize)
    {
        mSize = lSize * 0.125f;
    }

    // DWARF :116 (local lExtent :118, call list operator+<VectorAxisY> and VecFloat::operator float). ARTIST 0x8281FBF8:
    // the position and colour go to PrintComplex with the minimum X equal to the start X; the result is the extent's Y
    // plus one character height (CalcCharacterHeight of the size's Y, a float multiply).
    f32 VectorFont::Print(f32 lfX, f32 lfY, const char* lpcText, RGBA lColourRGBA)
    {
        const Vector2 lExtent = PrintComplex(lfX, lfY, lpcText, lColourRGBA, lfX);
        return lExtent.GetY() + CalcCharacterHeight(mSize.GetY());
    }

    // DWARF :128 (locals lLocalPos :138, lPosition1 :139, lPosition2 :140, lpcString :145; per glyph liCharIndex :163,
    // liNumCharLines :164, lpCurLine :165). ARTIST 0x8281F8A8: a null text returns the start position untouched (its own
    // exit, before any local exists: 0x8281F8D4..0x8281F900); otherwise the pen starts at (x, y), a newline returns it
    // to the minimum X one character height down, a tab advances it by four times the width at table index 32 (' '),
    // and every glyph in 0x1F..0x87 draws its strokes (both endpoints built with the two-VecFloat Vector2 constructor,
    // the vperm control 0x82CDA350) and advances the pen by its table width. The strokes are counted down (the decrement
    // sits ahead of the stroke arithmetic, 0x8281FAA0). The result is the pen.
    Vector2 VectorFont::PrintComplex(f32 lfCurrentX, f32 lfCurrentY, const char* lpcText, RGBA lColourRGBA, f32 lfMinX)
    {
        if (lpcText == 0)
        {
            return Vector2(lfCurrentX, lfCurrentY);
        }

        Vector2 lLocalPos;
        Vector2 lPosition1;
        Vector2 lPosition2;
        const unsigned char* lpcString = reinterpret_cast<const unsigned char*>(lpcText);
        lLocalPos.Set(lfCurrentX, lfCurrentY);
        while (*lpcString != 0)
        {
            if (*lpcString == '\n')
            {
                // DWARF's call list for PrintComplex names Set(float, float) with a VecFloat::operator float of the sum
                // (CgsVectorFont.cpp dump lines 122..127): the conversion is explicit because Set(VecFloat, VecFloat)
                // (vector2_type_inline.h:142) is an overload too, and the mixed argument types are ambiguous.
                lLocalPos.Set(lfMinX, static_cast<f32>(lLocalPos.GetY() + mSize.GetY() * KF_CHARHEIGHT));
            }
            else if (*lpcString == '\t')
            {
                lLocalPos.SetX(lLocalPos.GetX() + mSize.GetX() * static_cast<f32>(KAN_CHARWIDTH[' ']) * 4.0f);
            }
            else if (*lpcString >= 0x1F && *lpcString <= 0x87)
            {
                const int liCharIndex = *lpcString - KI_FIRST_CHAR;
                int liNumCharLines = KAN_LINECOUNT[liCharIndex];
                const CharLine* lpCurLine = KA_CHARSET[liCharIndex];
                while (liNumCharLines-- != 0)
                {
                    lPosition1 = Vector2(lLocalPos.GetX() + mSize.GetX() * static_cast<f32>(lpCurLine->miStartX),
                                         lLocalPos.GetY() + mSize.GetY() * static_cast<f32>(lpCurLine->miStartY));
                    lPosition2 = Vector2(lLocalPos.GetX() + mSize.GetX() * static_cast<f32>(lpCurLine->miEndX),
                                         lLocalPos.GetY() + mSize.GetY() * static_cast<f32>(lpCurLine->miEndY));
                    DrawLine(lPosition1, lPosition2, lColourRGBA);
                    ++lpCurLine;
                }
                lLocalPos.SetX(lLocalPos.GetX() + mSize.GetX() * static_cast<f32>(KAN_CHARWIDTH[liCharIndex]));
            }
            ++lpcString;
        }
        return lLocalPos;
    }

    // DWARF :208 (locals l3DPos1 :216, l3DPos2 :217, call list VecFloatRef<X / Y>::operator float, Vector3::Vector3 x2).
    // ARTIST 0x8281F150: the 2D renderer takes the endpoints as they are; the 3D one gets them widened with a zero Z,
    // both widened BEFORE the renderer is asserted (the assert fires from the plain-if form, line 219).
    void VectorFont::DrawLine(Vector2 lPosition1, Vector2 lPosition2, RGBA lColourRGBA)
    {
        if (mp2DRenderer != 0)
        {
            mp2DRenderer->DrawLine(lPosition1, lPosition2, lColourRGBA);
        }
        else
        {
            Vector3 l3DPos1(lPosition1.GetX(), lPosition1.GetY(), 0.0f);
            Vector3 l3DPos2(lPosition2.GetX(), lPosition2.GetY(), 0.0f);
            CGS_ASSERT_AT(mp3DRenderer != 0, "mp3DRenderer", CGS_ARTIST_CGSVECTORFONT_FILE, 219);
            mp3DRenderer->Draw2DLineForVectorFont(l3DPos1, l3DPos2, lColourRGBA);
        }
    }

    // DWARF :253 (locals lSize :262, lpcString :265, lfY :268, lfLongestLine :271, lfLineLength :272, liCharIndex :295).
    // ARTIST 0x82818E10 (a static: the text arrives in r3, the size in v1). A null text measures nothing; a newline keeps
    // the line as the longest when it is longer than the longest so far (and only then starts the next line at zero:
    // ARTIST's `fmr f0, f13` at 0x82818EC0 sits inside the compare's fall-through, 0x82818EB8 skips it), and adds one
    // character height; the last line is compared once more, and a non-empty one adds its height.
    Vector2 VectorFont::ComputeTextExtent(const char* lpcText, Vector2 lTextSize)
    {
        Vector2 lSize;
        if (lpcText == 0)
        {
            return Vector2(0.0f, 0.0f);
        }

        lSize = lTextSize * 0.125f;
        const unsigned char* lpcString = reinterpret_cast<const unsigned char*>(lpcText);
        f32 lfY = 0.0f;
        f32 lfLongestLine = 0.0f;
        f32 lfLineLength = 0.0f;
        while (*lpcString != 0)
        {
            if (*lpcString == '\n')
            {
                if (lfLineLength > lfLongestLine)
                {
                    lfLongestLine = lfLineLength;
                    lfLineLength = 0.0f;
                }
                lfY += lSize.GetY() * KF_CHARHEIGHT;
            }
            else if (*lpcString == '\t')
            {
                lfLineLength += lSize.GetX() * static_cast<f32>(KAN_CHARWIDTH[' ']) * 4.0f;
            }
            else if (*lpcString <= 0x87)
            {
                const int liCharIndex = *lpcString - KI_FIRST_CHAR;
                lfLineLength += lSize.GetX() * static_cast<f32>(KAN_CHARWIDTH[liCharIndex]);
            }
            ++lpcString;
        }
        if (lfLineLength > lfLongestLine)
        {
            lfLongestLine = lfLineLength;
        }
        if (lfLineLength > 0.0f)
        {
            lfY += lSize.GetY() * KF_CHARHEIGHT;
        }
        return Vector2(lfLongestLine, lfY);
    }

    // DWARF :331 (declared h:108): the character height for a text size. ARTIST keeps no copy (Print inlines it).
    f32 VectorFont::CalcCharacterHeight(f32 lfTextSize)
    {
        return lfTextSize * KF_CHARHEIGHT;
    }
}
