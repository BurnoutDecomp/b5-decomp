#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector2 (rw::math::vpu::Vector2)
#include "rw/core/base/detail/hosttype.h"   // rw::RGBA

// CgsDev::VectorFont - the debug VECTOR font. Each glyph is a set of line strokes (CompressedFontData,
// carved from the X360 into CgsVectorFontData.h); Print walks a string and draws each glyph's strokes
// via the selected debug renderer's line callback. Recovered from the LegacySrc partial source interface + the X360
// (Print 0x8281FBF8 / PrintComplex 0x8281F8A8). This is the real debug font (no texture/atlas needed -
// the glyph stroke data is source-baked).

namespace CgsDev
{
    using rw::RGBA;   // DWARF CgsVectorFont.h:39-115: the colours are rw::RGBA
    struct Debug2DImmediateRender;
    struct Debug3DImmediateRender;

    class VectorFont
    {
    public:
        void Construct();
        void Construct(Vector2 lSize, RGBA lColour);       // DWARF CgsVectorFont.h:73
        void SetSize(Vector2 lSize);                       // text size in px; cell-normalised internally
        void SetColour(RGBA lColour) { mColour = lColour; }
        void SetRenderer(Debug2DImmediateRender* lpRenderer) { mp2DRenderer = lpRenderer; mp3DRenderer = 0; }
        void SetRenderer(Debug3DImmediateRender* lpRenderer) { mp2DRenderer = 0; mp3DRenderer = lpRenderer; }

        // Draw lpcString at (lfX, lfY) in lColour; returns the final baseline plus one font-height step.
        f32 Print(f32 lfX, f32 lfY, const char* lpcString, RGBA lColour);
        // DecFIGS h79; ARTIST8281FEC0 forwards this exact stored colour.
        f32 Print(f32 lfX, f32 lfY, const char* lpcString)
        { return Print(lfX, lfY, lpcString, mColour); }

        // Measure the longest line and total occupied line height.  This is static in the
        // original: the result depends only on the carved per-character advance table.
        static Vector2 ComputeTextExtent(const char* lpcText, Vector2 lTextSize);
        static f32 ComputeTextWidth(const char* lpcText, Vector2 lTextSize)
        {
            return ComputeTextExtent(lpcText, lTextSize).mV.x;
        }

    private:
        void DrawLine(Vector2 lP1, Vector2 lP2, RGBA lColour);

        Vector2                 mSize;          // per-coord scale (lSize / KF_CHAR*)
        RGBA                    mColour;
        Debug2DImmediateRender* mp2DRenderer;
        Debug3DImmediateRender* mp3DRenderer;
    };
}
