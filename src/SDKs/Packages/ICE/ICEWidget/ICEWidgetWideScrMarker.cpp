// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetWideScrMarker.cpp
//
// ICE::ICEWidgetWideScrMarker::Render @0x82537B88 -- the dev-only ICE camera-take
// editor's WIDESCREEN / letterbox marker draw. It builds TWO screen-space marker
// quads from inline constants and pushes each through ICE::ICERender::RenderPoly
// (two RenderPoly calls). RenderPoly consumes vertex 0 (the corner, +menu shift)
// and vertex 2 (the opposite corner, for the V2-V0 extent), so each quad is a
// box spanning V0..V2.
//
// RECONSTRUCTION (from the X360 asm; there is no ICEWidgetWideScrMarker DWARF):
//
//   * NO `this` ACCESS -- the Render body never dereferences r3(`this`); every
//     coordinate and the colour is an inline rodata constant. The only
//     register-passed input is the render context (r4), forwarded to RenderPoly.
//     The widget is therefore an empty struct (see the .hpp).
//
//   * GEOMETRY -- four vertices per quad from inline constants, the lanes shared between
//     neighbouring vertices (0x82537BA0..0x82537D34 and 0x82537D40..0x82537E8C):
//       QUAD 0: left -2, right 0, top 0, bottom 480, z 1
//       QUAD 1: left 642, right 640, top 0, bottom 480, z 1
//     flt_82006D70 = -2.0, flt_82001CC0 = 0.0, flt_82056DC0 = 480.0, flt_82001C98 = 1.0,
//     flt_8207B974 = 642.0, flt_82057930 = 640.0; flt_8201A1F0 = 200.0 is the colour's alpha.
//
//   * COLOUR -- the X360 passes {0, 0, 0, 200} as RenderPoly's colour vector.
//     RenderPoly clamp-packs colour0 to RGBA8, so the marker is black with alpha
//     200.
//
//   * CALLS -- ICE::ICERender::RenderPoly twice, on the editor's render context (r4).
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetWideScrMarker.hpp"
#include "SDKs/Packages/ICE/ICEMath.hpp"   // ICE::Matrix4 (the take->screen context slot)

namespace ICE
{
    // Half the screen each way: the unit's last two constants, after ICEWidgetTimeBar.cpp's; Render's 480, 640 and 642 are the only
    // coordinates of the unit they fold to. PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
    static const f32 KF_ICE_WIDESCR_HALF_HEIGHT = 240.0f;   // 0x8207ACE8
    static const f32 KF_ICE_WIDESCR_HALF_WIDTH  = 320.0f;   // 0x8207ACEC

    // ------------------------------------------------------------------------
    // ICEWidgetWideScrMarker::Render @0x82537B88
    // ------------------------------------------------------------------------
    void ICEWidgetWideScrMarker::Render(ICERender* lpRender)
    {
        // The bar left of the 640 x 480 area: x -2 .. 0, y 0 .. 480.
        Poly lPoly;
        lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = -(KF_ICE_WIDESCR_MARKER_STROKE * 0.5f);
        lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = 0.0f;
        lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = 0.0f;
        lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = KF_ICE_WIDESCR_HALF_HEIGHT * 2.0f;
        lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 1.0f;
        const Vector4 lColour(0.0f, 0.0f, 0.0f, 200.0f);
        lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);

        // The bar right of it: x 642 .. 640 (0x8207B974, 0x82057930).
        lPoly.Vertices[0].X() = lPoly.Vertices[3].X() = KF_ICE_WIDESCR_HALF_WIDTH * 2.0f + KF_ICE_WIDESCR_MARKER_STROKE * 0.5f;
        lPoly.Vertices[1].X() = lPoly.Vertices[2].X() = KF_ICE_WIDESCR_HALF_WIDTH * 2.0f;
        lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y() = 0.0f;
        lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y() = KF_ICE_WIDESCR_HALF_HEIGHT * 2.0f;
        lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z() = 1.0f;
        lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
    }
}
