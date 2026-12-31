#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h" // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector2_operation.h"   // vpu::operator+ (Is2DBoxOnScreen, DrawBox, DrawFrame)

#include <math.h>
#include <cstring>

#include <stdlib.h>
#include <vectorintrinsics.h>
#define CGS_ARTIST_DEBUG2D_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Render/CgsDebug2DImmediateRender.cpp"


// ARTIST 0x82824048, which IDA names "MaybeDrawText", is no global helper: it is the member
// Debug2DImmediateRender::DrawText(const char*, f32, f32, f32, RGBA) (DWARF CgsDebug2DImmediateRender.h:114,
// cpp:409; PS3 DecFIGS 0xB37B4C, called through the trampolines 0x12970/0x4C09B8 by every HUD caller).
// Its body is below with the other DrawText overload.





namespace CgsDev
{
    void Debug2DImmediateRender::Construct(rw::IResourceAllocator* /*lpAllocator*/, f32 lfVirtualScreenWidth, f32 lfVirtualScreenHeight)
    {
        // DWARF CgsDebug2DImmediateRender.cpp:56 (call list SafeResourceHandle<Font>::operator=, ResourceHandle::Construct,
        // VectorFont::SetRenderer). ARTIST 0x8281A258 sets neither the drawing mode nor the primitive type (Begin does);
        // the font handle is copied from the null handle (0x830356F4) and the vector font is constructed inline.
        mpRenderBuffer        = 0;
        mpFont                = CgsResource::NULLResourceHandle;
        mVectorFont.Construct();
        mVectorFont.SetRenderer(this);   // glyph strokes draw through this renderer's DrawLine
        mfVirtualScreenWidth  = lfVirtualScreenWidth;
        mfVirtualScreenHeight = lfVirtualScreenHeight;
        miIm2dVertsHead       = 0;
        mTextRenderer.Construct(); // ARTIST 8281A304
    }

    void Debug2DImmediateRender::Destruct()
    {
        mpRenderBuffer = 0;
    }

    // X360 0x82818838 -- screen-bounds test for a virtual-screen point: four single-lane
    // rwmath compares (DecFIGS cpp:1027: operator>=<VectorAxisX,VectorAxisX>, <Y,Y>, then
    // operator<=<X,X>, <Y,Y>; locals lZero :1029, lScreen :1030), each a vcmpgefp. that
    // short-circuits to a 0 return.
    bool Debug2DImmediateRender::Is2DPointOnScreen(const Vector2 lPosition) const
    {
        Vector2 lZero;
        lZero.SetZero();
        Vector2 lScreen = GetVirtualScreenSize();
        // ARTIST's tail (li r3,1 / bnelr / li r3,0) is the if-return-true form.
        if (lPosition.X() >= lZero.X() && lPosition.Y() >= lZero.Y() &&
            lPosition.X() <= lScreen.X() && lPosition.Y() <= lScreen.Y())
        {
            return true;
        }
        return false;
    }

    // ARTIST 82818988: the two segment parameters in rwmath VecFloats (DecFIGS cpp:1214-1238: lfAX..lfDY,
    // lfDenominator, lfR, lfS; VecFloat<VectorAxisX/Y> from the lane references, operator/=, == and the
    // >= / <= compares against float literals, each a { f } fill: 0.0f 0x82001CC0, 1.0f 0x82001C98).
    bool Debug2DImmediateRender::Do2DLinesIntersect(const Vector2 lLineOneStartPos, const Vector2 lLineOneEndPos,
                                                    const Vector2 lLineTwoStartPos, const Vector2 lLineTwoEndPos) const
    {
        VecFloat lfAX = lLineOneStartPos.X();
        VecFloat lfAY = lLineOneStartPos.Y();

        VecFloat lfBX = lLineOneEndPos.X();
        VecFloat lfBY = lLineOneEndPos.Y();

        VecFloat lfCX = lLineTwoStartPos.X();
        VecFloat lfCY = lLineTwoStartPos.Y();

        VecFloat lfDX = lLineTwoEndPos.X();
        VecFloat lfDY = lLineTwoEndPos.Y();

        VecFloat lfDenominator = (lfBX - lfAX) * (lfDY - lfCY) - (lfBY - lfAY) * (lfDX - lfCX);
        if (lfDenominator == 0.0f)
        {
            return false;
        }

        VecFloat lfR = (lfAY - lfCY) * (lfDX - lfCX) - (lfAX - lfCX) * (lfDY - lfCY);
        lfR /= lfDenominator;
        VecFloat lfS = (lfAY - lfCY) * (lfBX - lfAX) - (lfAX - lfCX) * (lfBY - lfAY);
        lfS /= lfDenominator;

        return lfR >= 0.0f && lfR <= 1.0f && lfS >= 0.0f && lfS <= 1.0f;
    }

    // ARTIST 8281A318: test endpoints, then the four viewport edges in order.
    // The screen edges walk from the origin through lEdgeStart/lEdgeEnd, one lane set per edge (DecFIGS
    // cpp:1079-1086: lZero, lScreen, lEdgeStart, lEdgeEnd; SetY<VectorAxisY> / SetX<VectorAxisX>, the
    // vrlimi128 lane inserts at 0x8281A39C/0x8281A3DC/0x8281A410/0x8281A444).
    bool Debug2DImmediateRender::Is2DLineOnScreen(const Vector2 lPoint1, const Vector2 lPoint2) const
    {
        if (Is2DPointOnScreen(lPoint1) || Is2DPointOnScreen(lPoint2))
        {
            return true;
        }

        Vector2 lZero;
        lZero.SetZero();
        Vector2 lScreen = GetVirtualScreenSize();

        // Both edge points start from their own SetZero (ARTIST builds lEdgeEnd from the zero register before
        // the screen size, 0x8281A36C, and passes the zero itself as the first lEdgeStart).
        Vector2 lEdgeStart;
        lEdgeStart.SetZero();
        Vector2 lEdgeEnd;
        lEdgeEnd.SetZero();
        lEdgeEnd.SetY(lScreen.Y());
        if (Do2DLinesIntersect(lPoint1, lPoint2, lEdgeStart, lEdgeEnd))
        {
            return true;
        }

        lEdgeStart = lEdgeEnd;
        lEdgeEnd.SetX(lScreen.X());
        if (Do2DLinesIntersect(lPoint1, lPoint2, lEdgeStart, lEdgeEnd))
        {
            return true;
        }

        lEdgeStart = lEdgeEnd;
        lEdgeEnd.SetY(lZero.Y());
        if (Do2DLinesIntersect(lPoint1, lPoint2, lEdgeStart, lEdgeEnd))
        {
            return true;
        }

        lEdgeStart = lEdgeEnd;
        lEdgeEnd.SetX(lZero.X());
        if (Do2DLinesIntersect(lPoint1, lPoint2, lEdgeStart, lEdgeEnd))
        {
            return true;
        }
        return false;
    }

    // DWARF CgsDebug2DImmediateRender.cpp:1143 (locals lMin0 / lMax0 / lMin1 / lMax1 :1145; call list SetZero,
    // GetVirtualScreenSize, operator+): the screen box against the box (position, position + size). ARTIST expands it
    // in DrawBox and keeps no out-of-line copy.
    bool Debug2DImmediateRender::Is2DBoxOnScreen(const Vector2 lPosition, const Vector2 lSize) const
    {
        Vector2 lMin0;
        Vector2 lMax0;
        Vector2 lMin1;
        Vector2 lMax1;
        lMin0.SetZero();
        lMax0 = GetVirtualScreenSize();
        lMin1 = lPosition;
        lMax1 = lPosition + lSize;
        return Do2DBoxesIntersect(lMin0, lMax0, lMin1, lMax1);
    }

    // ARTIST 0x828188F8 reads the first vertex unconditionally. The draw callers
    // require at least two vertices. The second bound uses the updated minimum
    // and the current vertex, then the original adds the two vectors.
    bool Debug2DImmediateRender::Is2DPolygonOnScreen(const Vector2* lpaPoints, u32 luCount) const
    {
        Vector2 lv2Minimum = lpaPoints[0];
        Vector2 lv2Upper = lv2Minimum;
        if (luCount > 1)
        {
            const Vector2* lpPoint = lpaPoints + 1;
            u32 luRemaining = luCount - 1;
            do
            {
                const __vector4 lvPoint = lpPoint->mV;
                lv2Minimum.mV = __vminfp(lv2Minimum.mV, lvPoint);
                lv2Upper.mV = __vmaxfp(lv2Minimum.mV, lvPoint);
                ++lpPoint;
            }
            while (--luRemaining != 0);
        }

        Vector2 lv2ScreenMin;
        lv2ScreenMin.SetZero();
        const Vector2 lv2ScreenMax = GetVirtualScreenSize();
        lv2Upper.mV = __vaddfp(lv2Minimum.mV, lv2Upper.mV);
        return Do2DBoxesIntersect(lv2ScreenMin, lv2ScreenMax, lv2Minimum, lv2Upper);
    }

    // X360 Begin: open the render block, set the debug render states, reset the vertex batch.
    void Debug2DImmediateRender::Begin()
    {
        miIm2dVertsHead = 0;
        CGS_ASSERT_AT(mpRenderBuffer && !mpRenderBuffer->IsInARenderingBlock(),
            "mpRenderBuffer && !mpRenderBuffer->IsInARenderingBlock()",
            CGS_ARTIST_DEBUG2D_FILE, 110);
        if (mpRenderBuffer)
            mpRenderBuffer->BeginRendering();
        SetDebugRenderStates();
        meDrawingMode = E_DRAWING_COUNT;
    }

    // X360 End: flush any batched verts, then close the render block.
    void Debug2DImmediateRender::End()
    {
        if (miIm2dVertsHead > 0)
            DispatchVertices();
        miIm2dVertsHead = 0;
        CGS_ASSERT_AT(mpRenderBuffer && mpRenderBuffer->IsInARenderingBlock(),
            "mpRenderBuffer && mpRenderBuffer->IsInARenderingBlock()",
            CGS_ARTIST_DEBUG2D_FILE, 144);
        if (mpRenderBuffer && mpRenderBuffer->IsInARenderingBlock())
            mpRenderBuffer->EndRendering();
    }

    // Alpha-blended, no-texture 2D state - matches the loading screen's SetState(nullptr blend) before
    // an untextured coloured quad. The full debug state set (depth/raster/sampler) is the follow-on.
    void Debug2DImmediateRender::SetDebugRenderStates()
    {
#if defined(_XBOX)
        if (mpRenderBuffer)
        {
            // DecFIGS CgsDebug2DImmediateRender.cpp:1292 lists lTransform and Construct.
            // ARTIST 0x8281B7A0-0x8281B848 loads the origin, scale and colour components.
            CgsGraphics::Im2dTransform lTransform;
            lTransform.Construct(rw::math::vpu::Vector2(-1.0f, 1.0f), // 0x820037C8, 0x82001C98
                                 rw::math::vpu::Vector2(2.0f / mfVirtualScreenWidth, 0.0f), // 0x82001D9C, 0x82001CC0
                                 rw::math::vpu::Vector2(0.0f, -2.0f / mfVirtualScreenHeight), // 0x82001CC0, 0x82006D70
                                 0.0f, // 0x82001CC0
                                 rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f), // 0x82001CC0
                                 rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f)); // 0x82001C98
            mpRenderBuffer->SetTransform(lTransform);
            mpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
            mpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
            mpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
        }
#else
        mpRenderBuffer->SetState(static_cast<const renderengine::BlendState*>(0));

        // CRITICAL: the debug prims are solid-coloured, but the Im2d stage modulates texture x diffuse
        // and the loading screen leaves its texture bound - so without unbinding it the boxes sample
        // that texture at UV(0,0) instead of drawing their colour (the squares were invisible). Drop the
        // texture; an unbound D3D stage defaults to white, leaving pure vertex colour.
        mpRenderBuffer->SetTexture(0);
#endif
    }

    void Debug2DImmediateRender::DispatchVertices()
    {
        // ARTIST 8281B6F4 tests the signed short for a nonzero vertex count.
        if (miIm2dVertsHead != 0)
        {
            if (mpRenderBuffer)
            {
                // ARTIST 8281B718..8281B740: restore the shared untextured state
                // before copying the batch; preserve the selected drawing mode.
#if defined(_XBOX)
                mpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpTextureState_Untextured);
#endif
                mpRenderBuffer->Render(mePrimitiveType, maIm2dVertsArray, static_cast<u32>(miIm2dVertsHead));
            }
            miIm2dVertsHead = 0;
        }
    }

    // DWARF CgsDebug2DImmediateRender.cpp:166. The body is the position through Set, the colour word (RGBA8 built from
    // the RGBA), the UV pinned at (0.5, 0.5) (0x82001DA0, as in the text renderer's untextured passes), then the head
    // advances.
    // D19 baseline: ARTIST expands it at all nine sites (AddLine 0x8281BC18 twice, AddTriangle 0x8281BD90 three times,
    // AddQuad 0x8281BF80 four times) and the image holds no out-of-line copy (the 3D class's AddVertex 0x8281CC78 is another
    // function). The XDK keeps this 45-instruction body out of line under plain `inline` (the same body without its UV
    // store is inlined: the size threshold is crossed by one store pair; tried: `inline`, the UV through operator=); with
    // the directive AddLine / AddTriangle / AddQuad are byte-identical (25.2 / 19.4 -> exact).
    __forceinline void Debug2DImmediateRender::AddVertex(const Vector2 lPoint, RGBA lColourRGBA)
    {
        maIm2dVertsArray[miIm2dVertsHead].mv2Pos.Set(lPoint.GetX(), lPoint.GetY());
        maIm2dVertsArray[miIm2dVertsHead].mv4Colour = renderengine::RGBA8(lColourRGBA);
        maIm2dVertsArray[miIm2dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm2dVertsHead;
    }

    // DWARF :196. ARTIST 0x8281BC18 flushes at KI_VERTEX_BUFFER_SIZE - 2 (cmpwi 0x3E6), then pushes both points.
    void Debug2DImmediateRender::AddLine(const Vector2 lPoint1, const Vector2 lPoint2, RGBA lColourRGBA)
    {
        if (miIm2dVertsHead >= KI_VERTEX_BUFFER_SIZE - 2)
        {
            DispatchVertices();
        }
        AddVertex(lPoint1, lColourRGBA);
        AddVertex(lPoint2, lColourRGBA);
    }

    // DWARF :230. ARTIST 0x8281BD90: flush at KI_VERTEX_BUFFER_SIZE - 3 (0x3E5).
    void Debug2DImmediateRender::AddTriangle(const Vector2 lPoint1, const Vector2 lPoint2, const Vector2 lPoint3,
                                             RGBA lColourRGBA)
    {
        if (miIm2dVertsHead >= KI_VERTEX_BUFFER_SIZE - 3)
        {
            DispatchVertices();
        }
        AddVertex(lPoint1, lColourRGBA);
        AddVertex(lPoint2, lColourRGBA);
        AddVertex(lPoint3, lColourRGBA);
    }

    // DWARF :273. ARTIST 0x8281BF80 (an export hole, 620 B): flush at KI_VERTEX_BUFFER_SIZE - 4 (0x3E4); the four corners
    // go out in argument order (the quad-list primitive, 0xD).
    void Debug2DImmediateRender::AddQuad(const Vector2 lTopLeft, const Vector2 lBottomLeft, const Vector2 lBottomRight,
                                         const Vector2 lTopRight, RGBA lColourRGBA)
    {
        if (miIm2dVertsHead >= KI_VERTEX_BUFFER_SIZE - 4)
        {
            DispatchVertices();
        }
        AddVertex(lTopLeft, lColourRGBA);
        AddVertex(lBottomLeft, lColourRGBA);
        AddVertex(lBottomRight, lColourRGBA);
        AddVertex(lTopRight, lColourRGBA);
    }

    // DWARF :1319. ARTIST inlines it at every draw call: a mode change flushes the batch, sets the mode and, for the
    // primitive modes, the primitive type (line list 2, triangle list 4, quad list 0xD, strips 6 / 3). The font mode
    // sets none (DrawText 0x82823E6C..0x82823E80).
    void Debug2DImmediateRender::SetDrawingMode(DrawingMode leDrawingMode)
    {
        if (meDrawingMode != leDrawingMode)
        {
            DispatchVertices();
            meDrawingMode = leDrawingMode;
            switch (leDrawingMode)
            {
            case E_DRAWING_LINES:
                mePrimitiveType = static_cast<renderengine::PrimitiveType>(2);
                break;
            case E_DRAWING_TRIANGLES:
                mePrimitiveType = static_cast<renderengine::PrimitiveType>(4);
                break;
            case E_DRAWING_QUADS:
                mePrimitiveType = static_cast<renderengine::PrimitiveType>(13);
                break;
            case E_DRAWING_TRISTRIP_SOLID:
                mePrimitiveType = static_cast<renderengine::PrimitiveType>(6);
                break;
            case E_DRAWING_TRISTRIP_LINES:
                mePrimitiveType = static_cast<renderengine::PrimitiveType>(3);
                break;
            default:
                break;
            }
        }
    }

    // ARTIST 82816E50: reject only a strict separating comparison per lane (DecFIGS cpp:1257-1259:
    // the loop index liIndex and rwmath operator< / operator> on the lane references). Reversed
    // corners are not sorted, and an unordered comparison does not separate.
    bool Debug2DImmediateRender::Do2DBoxesIntersect(const Vector2 lBox0Min, const Vector2 lBox0Max,
                                                   const Vector2 lBox1Min, const Vector2 lBox1Max) const
    {
        for (int32_t liIndex = 0; liIndex < 2; ++liIndex)
        {
            if (lBox0Max[liIndex] < lBox1Min[liIndex] || lBox0Min[liIndex] > lBox1Max[liIndex])
            {
                return false;
            }
        }
        return true;
    }

    // DWARF CgsDebug2DImmediateRender.cpp:456 (block locals lWidth :466 and lHeight :467; call list VecFloatRef<X>::
    // operator float, two Vector2::Vector2). ARTIST 0x8281C2A0: the culling test is Is2DBoxOnScreen inlined, then the
    // quad-list mode, then AddQuad(position, position + height, position + size, position + width).
    void Debug2DImmediateRender::DrawBox(const Vector2 lPosition, const Vector2 lSize, RGBA lColourRGBA)
    {
        if (Is2DBoxOnScreen(lPosition, lSize))
        {
            SetDrawingMode(E_DRAWING_QUADS);
            const Vector2 lWidth(lSize.GetX(), 0.0f);
            const Vector2 lHeight(0.0f, lSize.GetY());
            AddQuad(lPosition, lPosition + lHeight, lPosition + lSize, lPosition + lWidth, lColourRGBA);
        }
    }

    // DWARF :486 (locals lPosition :488 and lSize :489, each filled through Vector2::Set); ARTIST 0x8281C3E0, an export
    // hole (96 B): the size is the difference of the corners.
    void Debug2DImmediateRender::DrawBox(f32 lfX1, f32 lfY1, f32 lfX2, f32 lfY2, RGBA lColourRGBA)
    {
        Vector2 lPosition;
        Vector2 lSize;
        lPosition.Set(lfX1, lfY1);
        lSize.Set(lfX2 - lfX1, lfY2 - lfY1);
        DrawBox(lPosition, lSize, lColourRGBA);
    }

    // DWARF :669 (no locals, no call list of its own). ARTIST 0x8281C960 (an export hole, 348 B): the border as four
    // boxes through DrawBox(x1, y1, x2, y2) inlined, each given by its corners: the top and bottom strips span the
    // frame width including the corners, the left and right strips run between them. The sizes are corner differences
    // (0x8281C9C0 y1 - (y1 - border), 0x8281C9E0 (y2 + border) - y2, ...), which is why x1 stays live across the body.
    void Debug2DImmediateRender::DrawFrame(f32 lfX1, f32 lfY1, f32 lfX2, f32 lfY2, RGBA lColourRGBA, f32 lfBorderSize)
    {
        DrawBox(lfX1 - lfBorderSize, lfY1 - lfBorderSize, lfX2 + lfBorderSize, lfY1, lColourRGBA);
        DrawBox(lfX1 - lfBorderSize, lfY2, lfX2 + lfBorderSize, lfY2 + lfBorderSize, lColourRGBA);
        DrawBox(lfX1 - lfBorderSize, lfY1, lfX1, lfY2, lColourRGBA);
        DrawBox(lfX2, lfY1, lfX2 + lfBorderSize, lfY2, lColourRGBA);
    }

    // DWARF :430. ARTIST 0x8281C1F0: the on-screen test, the line-list mode (SetDrawingMode inlined) and AddLine.
    void Debug2DImmediateRender::DrawLine(const Vector2 lPoint1, const Vector2 lPoint2, RGBA lColourRGBA)
    {
        if (Is2DLineOnScreen(lPoint1, lPoint2))
        {
            SetDrawingMode(E_DRAWING_LINES);
            AddLine(lPoint1, lPoint2, lColourRGBA);
        }
    }

    // DWARF :582 (locals lWidth :585 and lHeight :586; call list operator+ x3): the four edges as lines, ARTIST
    // 0x8281C5A0 (position->top-right, position->bottom-left, top-right->far corner, bottom-left->far corner).
    void Debug2DImmediateRender::DrawFrame(const Vector2 lPosition, const Vector2 lSize, RGBA lColourRGBA)
    {
        const Vector2 lWidth(lSize.GetX(), 0.0f);
        const Vector2 lHeight(0.0f, lSize.GetY());
        DrawLine(lPosition, lPosition + lWidth, lColourRGBA);
        DrawLine(lPosition, lPosition + lHeight, lColourRGBA);
        DrawLine(lPosition + lWidth, lPosition + lSize, lColourRGBA);
        DrawLine(lPosition + lHeight, lPosition + lSize, lColourRGBA);
    }

    // DWARF :507 (locals luPoint0 / luPoint1 :522). ARTIST 0x8281C440: fewer than two points draw nothing; the closing
    // segment joins the last point to the first through the modulo.
    void Debug2DImmediateRender::DrawWirePolygon(const rw::math::vpu::Vector2* lpPoints, uint32_t luNumPoints, RGBA lColourRGBA)
    {
        if (luNumPoints >= 2 && Is2DPolygonOnScreen(lpPoints, luNumPoints))
        {
            SetDrawingMode(E_DRAWING_LINES);
            for (uint32_t luPoint0 = 0; luPoint0 < luNumPoints; ++luPoint0)
            {
                const uint32_t luPoint1 = (luPoint0 + 1) % luNumPoints;
                AddLine(lpPoints[luPoint0], lpPoints[luPoint1], lColourRGBA);
            }
        }
    }

    // DWARF :544 (locals luPoint0 / luPoint1 :559). ARTIST 0x8281C4F0: a fan of triangles from point 0 (the last one
    // degenerates back onto it through the modulo).
    void Debug2DImmediateRender::DrawSolidConvexPolygon(const rw::math::vpu::Vector2* lpPoints, uint32_t luNumPoints, RGBA lColourRGBA)
    {
        if (luNumPoints >= 3 && Is2DPolygonOnScreen(lpPoints, luNumPoints))
        {
            SetDrawingMode(E_DRAWING_TRIANGLES);
            for (uint32_t luPoint0 = 1; luPoint0 < luNumPoints; ++luPoint0)
            {
                const uint32_t luPoint1 = (luPoint0 + 1) % luNumPoints;
                AddTriangle(lpPoints[0], lpPoints[luPoint0], lpPoints[luPoint1], lColourRGBA);
            }
        }
    }

    // DWARF :608 (locals lrAngleInRadians :624, lrAngleDeltaInRadians :625, lPosition1 :631, lPosition2 :633; the box test's
    // lBBoxMin :614 / lBBoxDims :615 in a scope of their own; call list Vector2::Vector2, operator-<X / Y>, Cos, Sin,
    // operator+<X / Y>). ARTIST 0x8281C688: the circle's bounding box goes through Is2DBoxOnScreen inlined; the angular step
    // is a full turn over the division count (the float at 0x820DBFC4); the first point is (centre.x + radius, centre.y),
    // every later one (centre.x + Cos(angle) * radius, centre.y + Sin(angle) * radius) with the arguments evaluated right
    // to left (the Sin call first, 0x8281C7F4 / 0x8281C828). The loop runs while the angle is within a turn plus two
    // steps (the limit is `delta * 2 + turn`, one fmadds) and joins the previous point to the next; the angle is stepped
    // after the point is built, so the first point after the start is built twice (a degenerate first segment pair, as
    // the console draws it).
    void Debug2DImmediateRender::DrawCircle(const Vector2 lCentre, f32 lrRadius, s32 liNumDivisions, RGBA lColourRGBA)
    {
        {
            const Vector2 lBBoxMin(lCentre.GetX() - lrRadius, lCentre.GetY() - lrRadius);
            const Vector2 lBBoxDims(lrRadius * 2.0f, lrRadius * 2.0f);
            if (!Is2DBoxOnScreen(lBBoxMin, lBBoxDims))
                return;
        }

        f32 lrAngleInRadians;
        f32 lrAngleDeltaInRadians;
        // 0x8281C7E4 / 0x8281C7EC: the division result is copied into the angle (fdivs f29 ; fmr f30,f29).
        lrAngleInRadians = lrAngleDeltaInRadians = rw::math::fpu::TWO_PI / static_cast<f32>(liNumDivisions);
        Vector2 lPosition1 = Vector2(lCentre.GetX() + lrRadius, lCentre.GetY());
        Vector2 lPosition2 = Vector2(lCentre.GetX() + rw::math::fpu::Cos(lrAngleInRadians) * lrRadius,
                                     lCentre.GetY() + rw::math::fpu::Sin(lrAngleInRadians) * lrRadius);
        // The angle starts again from the step in the loop's head (PS3 :637 holds start, test and step).
        for (lrAngleInRadians = lrAngleDeltaInRadians;
             lrAngleInRadians <= rw::math::fpu::TWO_PI + lrAngleDeltaInRadians * 2.0f;
             lrAngleInRadians += lrAngleDeltaInRadians)
        {
            DrawLine(lPosition1, lPosition2, lColourRGBA);
            lPosition1 = lPosition2;
            lPosition2.Set(lCentre.GetX() + rw::math::fpu::Cos(lrAngleInRadians) * lrRadius,
                           lCentre.GetY() + rw::math::fpu::Sin(lrAngleInRadians) * lrRadius);
        }
    }

    // DWARF :878 (no locals; the call list is the lane operations: VecFloatRef<X / Y>::operator float x2 each, operator+<X>,
    // operator-, operator-<X,X>, operator-<Y>, operator+<Y>, VecFloat::operator float, operator*). ARTIST 0x8281CAC0: the
    // bar is drawn only for a positive maximum and a value inside [0, max]; the back colour fills the whole rectangle
    // through DrawBox(x1, y1, x2, y2) (0x8281C3E0), then the fore colour fills the inset rectangle: its left edge is the
    // rectangle's own, top = min.y + 2, bottom = max.y - 2, right = (min.x + 1) + (width - 2) * (value / max) (the VMX
    // multiply-add at 0x8281CC30; the sum written in this order is what gives ARTIST's temporary order).
    void Debug2DImmediateRender::DrawHorizontalBar(const Vector2 lMin, const Vector2 lMax, f32 lfValue, f32 lfMax,
                                                   RGBA lForeColourRGBA, RGBA lBackColourRGBA)
    {
        if (lfMax > 0.0f && lfValue >= 0.0f && lfValue <= lfMax)
        {
            DrawBox(lMin.GetX(), lMin.GetY(), lMax.GetX(), lMax.GetY(), lBackColourRGBA);
            DrawBox(lMin.GetX(), lMin.GetY() + 2.0f,
                    (lMin.GetX() + 1.0f) + ((lMax.GetX() - lMin.GetX()) - 2.0f) * (lfValue / lfMax),
                    lMax.GetY() - 2.0f, lForeColourRGBA);
        }
    }

    // DWARF :361 (locals lTextObject :364 and lBottomRight :365; call list operator!=, TextObject::SetText, operator=,
    // ResourceHandle::Construct, operator->, operator+<Y> / operator+<X>, Vector2::SetY / SetX, Vector2Template::operator=
    // x2, TextObject::SetStringWidth, Vector2::Vector2). ARTIST 0x82823DE0: a bitmap font loaded (SetDebugFont) draws the
    // string through a TextObject that is one font-height tall and as wide as the font measures it; without one the
    // built-in vector font draws it. The mode is switched first (SetDrawingMode inlined); the text box corners are
    // built in VMX (lPosition + (width * size, size)) and copied lane by lane into the SDK vectors.
    void Debug2DImmediateRender::DrawText(const char* lpcText, const Vector2 lPosition, f32 lfSize, RGBA lColourRGBA, bool lbCull)
    {
        if (lbCull && !Is2DPointOnScreen(lPosition))
        {
            return;
        }

        if (mpFont != CgsResource::NULLResourceHandle)
        {
            SetDrawingMode(E_DRAWING_FONT);

            const CgsResource::CgsUtf8* lpUtf8 = reinterpret_cast<const CgsResource::CgsUtf8*>(lpcText);

            CgsGraphics::TextObject lTextObject;
            lTextObject.Construct(0, 0);
            lTextObject.mpFont = mpFont;
            lTextObject.mfFontHeight = lfSize;
            lTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_LEFT;
            lTextObject.SetText(lpUtf8);
            lTextObject.mTextColour = lColourRGBA;

            Vector2 lBottomRight;
            lBottomRight.SetX(lPosition.GetX() + mpFont->GetStringWidth(lpUtf8) * lfSize);
            lBottomRight.SetY(lPosition.GetY() + lfSize);
            lTextObject.mv2TopLeft = CgsGraphics::Basic2dColouredVertex::Vector2(lPosition.GetX(), lPosition.GetY());
            lTextObject.mv2BottomRight = CgsGraphics::Basic2dColouredVertex::Vector2(lBottomRight.GetX(), lBottomRight.GetY());

            // The second measure goes through the TextObject's own copy of the font handle (ARTIST 0x82823EF4: r3 = &lTextObject).
            lTextObject.SetStringWidth(lTextObject.mpFont->GetStringWidth(lTextObject.GetText()));

            mTextRenderer.RenderString(mpRenderBuffer, lTextObject);
        }
        else
        {
            SetDrawingMode(E_DRAWING_LINES);
            mVectorFont.SetSize(Vector2(lfSize, lfSize));
            mVectorFont.Print(lPosition.GetX(), lPosition.GetY(), lpcText, lColourRGBA);
        }
    }

    // ARTIST 0x82824048 (DWARF cpp:409, local lPosition cpp:411): pack (x, y, 0, 0) and draw
    // without culling.
    void Debug2DImmediateRender::DrawText(const char* lpcText, f32 lfX, f32 lfY, f32 lfSize, RGBA lColourRGBA)
    {
        const Vector2 lPosition(lfX, lfY);
        DrawText(lpcText, lPosition, lfSize, lColourRGBA, false);
    }

    // ARTIST 0x8282C4C0. Alignment is expressed as 0=left, .5=centre, 1=right.
    void Debug2DImmediateRender::DrawAlignedText(const char* lpcText, f32 lfX, f32 lfY,
                                                 f32 lfScale, RGBA lColour, f32 lfAlignment)
    {
        DrawText(lpcText, lfX - CalcTextWidth(lpcText, lfScale) * lfAlignment,
                 lfY, lfScale, lColour);
    }

    // DWARF :898 (locals lExtent :901, lBorder :904, lPosition :905; call list Vector2::Vector2 twice). ARTIST 0x8282C6A8:
    // the box starts at the text origin moved back by the border and is the text extent plus ONE border in each lane
    // (vsubfp128 / vaddfp 0x8282C73C..0x8282C740: position - border, extent + border), drawn under the text.
    void Debug2DImmediateRender::DrawTextWithBackground(const char* lpcText, f32 lfX, f32 lfY, f32 lfSize,
                                                         RGBA lTextColourRGBA, RGBA lBackgroundColourRGBA, f32 lfBorder)
    {
        const Vector2 lExtent = CalcTextExtent(lpcText, lfSize);
        const Vector2 lBorder(lfBorder, lfBorder);
        const Vector2 lPosition(lfX, lfY);
        DrawBox(lPosition - lBorder, lExtent + lBorder, lBackgroundColourRGBA);
        DrawText(lpcText, lPosition, lfSize, lTextColourRGBA, false);
    }

    // ARTIST 0x82824098.
    void Debug2DImmediateRender::DrawValue(s32 liValue, f32 lfX, f32 lfY,
                                            f32 lfScale, RGBA lColour)
    {
        char lacValue[256];
        CgsCore::SPrintf(lacValue, sizeof(lacValue), "%d", liValue);
        DrawText(lacValue, lfX, lfY, lfScale, lColour);
    }

    // DWARF :940 (locals lacBuffer :942, KI_MB_SIZE :944, KI_KB_SIZE :945, KI_B_SIZE :946, liMB :948, liKB :949, liB :950).
    // ARTIST 0x82824140: each unit is the remainder of the larger ones divided by its size, the largest non-empty
    // unit onward is printed (strings at 0x8209DEA8 / 0x8209DE9C / 0x8209DE98).
    void Debug2DImmediateRender::DrawDataSize(s32 liDataSize, f32 lfXPos, f32 lfYPos, f32 lfTextSize, RGBA lColour)
    {
        char lacBuffer[256];

        const s32 KI_MB_SIZE = 1024 * 1024;
        const s32 KI_KB_SIZE = 1024;
        const s32 KI_B_SIZE = 1;

        const s32 liMB = liDataSize / KI_MB_SIZE;
        const s32 liKB = (liDataSize - liMB * KI_MB_SIZE) / KI_KB_SIZE;
        const s32 liB = (liDataSize - liMB * KI_MB_SIZE - liKB * KI_KB_SIZE) / KI_B_SIZE;

        if (liMB > 0)
        {
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%dMB, %dKB, %dB", liMB, liKB, liB);
        }
        else if (liKB > 0)
        {
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%dKB, %dB", liKB, liB);
        }
        else
        {
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%dB", liB);
        }

        DrawText(lacBuffer, Vector2(lfXPos, lfYPos), lfTextSize, lColour, false);
    }

    // DWARF :729 (locals lfWidth :731, lfX :733, lfY :734, liMaxChars :737, lpcLine :745; in the loop lpcEnd :749,
    // lacBuf[512] :756, liLength :757). ARTIST 0x8282C548 is a fixed-width line splitter (rather than word wrapping): the
    // maximum character count comes from the width of "A", explicit newlines end a line, every line is aligned
    // independently inside the box, and the loop stops before another line would cross the bottom.
    void Debug2DImmediateRender::DrawTextInBox(const char* lpcText, f32 lfX1, f32 lfY1, f32 lfX2, f32 lfY2,
                                               f32 lfSize, RGBA lColourRGBA, f32 lfAlign)
    {
        const f32 lfWidth = lfX2 - lfX1;
        const f32 lfX = lfX1 + lfWidth * lfAlign;
        f32 lfY = lfY1;

        s32 liMaxChars = static_cast<s32>(lfWidth / CalcTextWidth("A", lfSize));
        if (liMaxChars > 511)
        {
            liMaxChars = 511;
        }

        const char* lpcLine = lpcText;
        while (*lpcLine != 0)
        {
            const char* lpcEnd = lpcLine;
            while (*lpcEnd != '\n' && *lpcEnd != 0)
            {
                ++lpcEnd;
            }

            char lacBuf[512];
            s32 liLength = static_cast<s32>(lpcEnd - lpcLine);
            if (liLength > liMaxChars)
            {
                liLength = liMaxChars;
            }
            std::strncpy(lacBuf, lpcLine, liLength);
            lacBuf[liLength] = 0;

            DrawText(lacBuf, Vector2(lfX - CalcTextWidth(lacBuf, lfSize) * lfAlign, lfY), lfSize, lColourRGBA, false);

            lfY += lfSize;
            if (lfY + lfSize > lfY2)
            {
                break;
            }

            lpcLine += liLength;
            if (*lpcLine == '\n')
            {
                ++lpcLine;
            }
        }
    }

    // X360 0x82824250. The resource font stores advances in em-like units and is scaled by
    // the requested height; the no-resource path measures the original vector-font table.
    f32 Debug2DImmediateRender::CalcTextWidth(const char* lpcText, f32 lfScale) const
    {
        if (mpFont != CgsResource::NULLResourceHandle)    // DWARF: SafeResourceHandle<Font>::operator!=
        {
            const CgsResource::CgsUtf8* lpUtf8 =
                reinterpret_cast<const CgsResource::CgsUtf8*>(lpcText);
            return mpFont->GetStringWidth(lpUtf8) * lfScale;
        }

        return VectorFont::ComputeTextExtent(
            lpcText, rw::math::vpu::Vector2( lfScale, lfScale)).mV.x;
    }

    // X360 0x82824308 (DWARF :1415, local lTextExtent :1417 at function level and in the font branch; call list
    // operator!=, ResourceHandle::IsEqual, operator->, Vector2::SetX, Vector2::SetY, Vector2::Vector2). Bitmap-font height
    // is exactly the requested text size (the extent's two lanes are set one at a time on the uninitialised local: the
    // XDK's SetX / SetY copy the vector through the stack, 0x82824374..0x828243A8); vector-font measurement handles
    // embedded newlines and tabs itself.
    Vector2 Debug2DImmediateRender::CalcTextExtent(const char* lpcText, f32 lfSize) const
    {
        Vector2 lTextExtent;
        if (mpFont != CgsResource::NULLResourceHandle)    // DWARF: SafeResourceHandle<Font>::operator!=
        {
            const CgsResource::CgsUtf8* lpUtf8 =
                reinterpret_cast<const CgsResource::CgsUtf8*>(lpcText);
            lTextExtent.SetX(mpFont->GetStringWidth(lpUtf8) * lfSize);
            lTextExtent.SetY(lfSize);
        }
        else
        {
            lTextExtent = VectorFont::ComputeTextExtent(lpcText, Vector2(lfSize, lfSize));
        }
        return lTextExtent;
    }
}
#undef CGS_ARTIST_DEBUG2D_FILE
