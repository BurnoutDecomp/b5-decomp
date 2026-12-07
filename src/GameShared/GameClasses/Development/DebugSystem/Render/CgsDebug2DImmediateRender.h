#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                         // CGS_ASSERT_AT (SetDebugFont)
#include "rw/core/base/detail/hosttype.h"                                                    // rw::RGBA
#include "BrnCommonTypes.h"                                                     // Vector2 (rw::math::vpu::Vector2)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"               // CgsGraphics::Im2d, Basic2dColouredTexturedVertex
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"         // renderengine::PrimitiveType
#include "GameShared/GameClasses/Development/VectorFont/CgsVectorFont.h"          // mVectorFont (DrawText)
#include "GameShared/GameClasses/Fonts/CgsFont.h"                                 // SafeResourceHandle<Font> (SetDebugFont)
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"                 // CgsGraphics::TextRenderer (resource-font DrawText)

// CgsDev::Debug2DImmediateRender - the screen-space immediate-mode debug renderer. This is what
// actually draws the on-screen "debug squares" (DrawBox) + lines/text the debug HUD emits each
// frame. It batches CgsGraphics::Basic2dColouredTexturedVertex into a fixed array and flushes them
// through the real immediate-mode renderer (CgsGraphics::Im2d, which the loading screen already
// renders through) via ImRenderer<V>::Render. Recovered from the DecFIGS DWARF
// (Development/DebugSystem/Render/CgsDebug2DImmediateRender.h).
//
// X360 box path: Begin (assert mpRenderBuffer + reset the batch + mpRenderBuffer->BeginRendering +
// SetDebugRenderStates) -> DrawBox/DrawLine (append a quad/segment of verts to maIm2dVertsArray) ->
// End (DispatchVertices flushes the batch via mpRenderBuffer->Render, then EndRendering). RGBA is the
// packed u32 colour; Vector2 is the screen-space point.
//
// INCREMENTAL: the X360 layout also carries the text path's members (SafeResourceHandle<Font> mpFont,
// VectorFont mVectorFont, TextRenderer mTextRenderer) ahead of mpRenderBuffer. Those + the DrawText/
// font API are the text follow-on (the squares need only the box path); they are declared but the
// members are deferred, so this models the box-path layout, not the byte-exact X360 offsets.

namespace rw { struct IResourceAllocator; }   // struct -- must match rwcore_structs.h's class-key (MSVC mangling)

namespace CgsDev
{
    using rw::RGBA;     // DWARF CgsDebug2DImmediateRender.h:99-205: every colour parameter is rw::RGBA

    struct Debug2DImmediateRender
    {
        enum DrawingMode
        {
            E_DRAWING_LINES = 0,
            E_DRAWING_TRIANGLES = 1,
            E_DRAWING_QUADS = 2,
            E_DRAWING_TRISTRIP_SOLID = 3,
            E_DRAWING_TRISTRIP_LINES = 4,
            E_DRAWING_FONT = 5,
            E_DRAWING_COUNT = 6,
        };

        static const s32 KI_VERTEX_BUFFER_SIZE = 1000;

        void Construct(rw::IResourceAllocator* lpAllocator, f32 lfVirtualScreenWidth, f32 lfVirtualScreenHeight);
        void Destruct();

        void Begin();
        void End();

        Vector2 GetVirtualScreenSize() const
        {
            // DecFIGS cpp:1029 and header:241 record the zero vector and
            // per-lane extent setters (ARTIST 82818838..82818870).
            Vector2 lVector;
            lVector.SetZero();
            lVector.SetX(mfVirtualScreenWidth);
            lVector.SetY(mfVirtualScreenHeight);
            return lVector;
        }

        // True if the screen-space point lies within the virtual-screen rect
        // [0,mfVirtualScreenWidth] x [0,mfVirtualScreenHeight] (inclusive). Used by the
        // line/text cull (Is2DLineOnScreen / DrawText). X360 @ 0x82818838.
        bool Is2DPointOnScreen(Vector2 lv2Point) const;
        bool Is2DLineOnScreen(Vector2 lv2Start, Vector2 lv2End) const;
        bool Is2DBoxOnScreen(Vector2 lPosition, Vector2 lSize) const;
        bool Is2DPolygonOnScreen(const Vector2* lpaPoints, u32 luCount) const;

        // ARTIST 8281C2A0 takes position + size. The scalar wrapper 8281C3E0
        // takes two corners and subtracts them before calling the vector form.
        void DrawBox(Vector2 lv2Position, Vector2 lv2Size, RGBA lColour);
        void DrawBox(f32 lfX0, f32 lfY0, f32 lfX1, f32 lfY1, RGBA lColour);
        void DrawLine(Vector2 lv2Start, Vector2 lv2End, RGBA lColour);
        void DrawFrame(Vector2 lPosition, Vector2 lSize, RGBA lColour);
        // 6-arg frame overload (X360 @0x8281C960): draw a bordered frame around the rect
        // (x0,y0)-(x1,y1) with the given border thickness (four DrawBox strips; bodied in
        // this TU). Used by ErrorWindow::Render + the GPU perfmon graph frame.
        void DrawFrame(f32 lfX0, f32 lfY0, f32 lfX1, f32 lfY1, RGBA lColour, f32 lfBorderSize);
        // Wrapped, size + aligned text drawn into the rect (x0,y0)-(x1,y1). Declared-only;
        // body is the text follow-on (used by ErrorWindow::Render). lfAlign in [0,1] centres.
        void DrawTextInBox(const char* lpcText, f32 lfX0, f32 lfY0, f32 lfX1, f32 lfY1,
                           f32 lfSize, RGBA lColour, f32 lfAlign);
        void DrawAlignedText(const char* lpcText, f32 lfX, f32 lfY, f32 lfScale,
                             RGBA lColour, f32 lfAlignment);
        void DrawWirePolygon(const rw::math::vpu::Vector2* lpaPoints, u32 luCount, RGBA lColour);
        void DrawSolidConvexPolygon(const rw::math::vpu::Vector2* lpaPoints, u32 luCount, RGBA lColour);
        void DrawCircle(Vector2 lv2Centre, f32 lfRadius, s32 liSegments, RGBA lColour);

        // Text + bar/value helpers: declared for the full API; bodies are the text/font follow-on.
        void DrawText(const char* lpcText, Vector2 lv2Position, f32 lfScale, RGBA lColour, bool lbCheckScreen);
        void DrawText(const char* lpcText, f32 lfX, f32 lfY, f32 lfScale, RGBA lColour);
        // ARTIST 0x82824140: signed MB/KB/byte formatting, unchecked text draw.
        void DrawDataSize(s32 liBytes, f32 lfX, f32 lfY, f32 lfScale, RGBA lColour);
        void DrawHorizontalBar(Vector2 lv2Min, Vector2 lv2Max, f32 lfValue, f32 lfMax,
                               RGBA lForeColour, RGBA lBackColour);
        void DrawTextWithBackground(const char* lpcText, f32 lfX, f32 lfY, f32 lfScale,
                                    RGBA lTextColour, RGBA lBackgroundColour, f32 lfBorder);

        // X360 @0x82824098: sprintf the integer value as "%d" and draw it as text at (x,y). Used by the
        // debug HUDs to print a labelled numeric read-out next to a name. Body lives in this TU.
        void DrawValue(s32 liValue, f32 lfX, f32 lfY, f32 lfScale, RGBA lColour);

        // Width (in virtual-screen units) the given text would occupy at the given scale; used by
        // label/value layout code to position a value just after its label. Body is the text/font
        // follow-on (lives in this TU).
        f32 CalcTextWidth(const char* lpcText, f32 lfScale) const;
        Vector2 CalcTextExtent(const char* lpcText, f32 lfScale) const;

        // ARTIST DebugManager::Render at 0x8282F858-0x8282F880 inlines the header's checked setter.
        void SetRenderBuffer(CgsGraphics::Im2dRenderBuffer* lpRenderBuffer)
        {
            CGS_ASSERT_AT(lpRenderBuffer != 0, "lpRenderBuffer != NULL",
                          "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Render/CgsDebug2DImmediateRender.h", 253);
            mpRenderBuffer = lpRenderBuffer;
        }
        bool HasRenderBuffer() const { return mpRenderBuffer != 0; }   // safe to Begin() only once set

        // The debug-font handoff (X360 0x823B13A8): store the loaded bitmap Font's handle so DrawText
        // switches off the vector-font fallback onto the resource-font path. Driven by
        // DebugManager::SetDebugFont, which the game calls once the "Default.font" bundle resolves
        // (see GamePrepare). HasResourceFont mirrors DrawText's "mpFont != NULLResourceHandle" test.
        void SetDebugFont(CgsResource::SafeResourceHandle<CgsResource::Font>& lpFont);
        bool HasResourceFont() const { return !mpFont.IsNull(); }

    private:
        bool Do2DLinesIntersect(Vector2 lv2StartA, Vector2 lv2EndA,
                                Vector2 lv2StartB, Vector2 lv2EndB) const;
        // ARTIST 82816E50. Bounds are compared as supplied, with inclusive edges
        // and no normalization of reversed corners or unordered coordinates.
        bool Do2DBoxesIntersect(Vector2 lv2MinA, Vector2 lv2MaxA,
                                Vector2 lv2MinB, Vector2 lv2MaxB) const;
        void DispatchVertices();
        void SetDebugRenderStates();
        // DWARF CgsDebug2DImmediateRender.h:166 SetDrawingMode, :172 AddVertex, :173 AddLine, :174 AddTriangle, :175 AddQuad.
        void SetDrawingMode(DrawingMode leDrawingMode);
        void AddVertex(Vector2 lPoint, RGBA lColourRGBA);
        void AddLine(Vector2 lPoint1, Vector2 lPoint2, RGBA lColourRGBA);
        void AddTriangle(Vector2 lPoint1, Vector2 lPoint2, Vector2 lPoint3, RGBA lColourRGBA);
        void AddQuad(Vector2 lTopLeft, Vector2 lBottomLeft, Vector2 lBottomRight, Vector2 lTopRight, RGBA lColourRGBA);

        DrawingMode                              meDrawingMode;
        // The loaded bitmap-font handle (X360 +0x04/+0x08). Null = no bundle loaded -> DrawText uses
        // the vector font; non-null (set via SetDebugFont) -> the resource-font TextRenderer path.
        CgsResource::SafeResourceHandle<CgsResource::Font> mpFont;
        // The debug VECTOR font - DrawText's fallback when mpFont is null (the vector font needs no
        // font resource). The X360 carries both the resource-font handle (above) and this here.
        VectorFont                               mVectorFont;
        CgsGraphics::Im2dRenderBuffer*           mpRenderBuffer;
        f32                                      mfVirtualScreenWidth;
        f32                                      mfVirtualScreenHeight;
        CgsGraphics::Basic2dColouredTexturedVertex maIm2dVertsArray[KI_VERTEX_BUFFER_SIZE];
        s16                                      miIm2dVertsHead;
        // The bitmap-font text renderer (X360 carries this inline). DrawText drives it when a font
        // bundle is loaded (mpFont set); it batches glyph quads into mpRenderBuffer.
        CgsGraphics::TextRenderer                mTextRenderer;
        renderengine::PrimitiveType              mePrimitiveType;
    };

    // X360 0x823B13A8 -- the debug-font handoff (DWARF CgsDebug2DImmediateRender.h:147). The body sits in the header, as
    // the assert's file string (the header path) and line 263 show: the game's GamePrepare loads the
    // "Language\Fonts\Default.font" bundle, calls Font::CreateTextureState on the resolved font, then
    // DebugManager::SetDebugFont -> here. Storing a non-null handle flips DrawText off the vector-font fallback onto
    // the resource-font TextRenderer path. ARTIST's message names the parameter `lpFont`.
#define CGS_ARTIST_DEBUG2D_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
    inline void Debug2DImmediateRender::SetDebugFont(CgsResource::SafeResourceHandle<CgsResource::Font>& lpFont)
    {
        CGS_ASSERT_AT(lpFont != CgsResource::NULLResourceHandle, "lpFont != CgsResource::NULLResourceHandle",
                      CGS_ARTIST_DEBUG2D_H_FILE, 263);
        mpFont = lpFont;
    }
#undef CGS_ARTIST_DEBUG2D_H_FILE
}
