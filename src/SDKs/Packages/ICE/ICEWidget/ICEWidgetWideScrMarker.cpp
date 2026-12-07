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
// RECONSTRUCTION (from the X360 asm; there is no LegacySrc source and no
// ICEWidgetWideScrMarker DWARF):
//
//   * NO `this` ACCESS -- the Render body never dereferences r3(`this`); every
//     coordinate and the colour is an inline rodata constant. The only
//     register-passed input is the render context (r4), forwarded to RenderPoly.
//     The widget is therefore an empty struct (see the .hpp).
//
//   * GEOMETRY -- the X360 composes the quad vertices from inline `flt_*` scalars
//     via vrlimi128 lane merges. Simulating that lane dataflow gives the exact
//     four (x, y, z) vertices per quad (w lane unused by RenderPoly):
//
//       QUAD 0 (z = 1.0):
//         V0 = (-2.0, 480.0, 1.0)   V1 = ( 0.0, 480.0, 1.0)
//         V2 = ( 0.0,   0.0, 1.0)   V3 = (-2.0,   0.0, 1.0)
//         -> RenderPoly corner V0 = (-2, 480), extent V2-V0 = (+2, -480):
//            a 2-wide x 480-tall marker rectangle down the left edge.
//
//       QUAD 1 (z = 0.0):
//         V0 = (480.0,   0.0, 0.0)  V1 = (  1.0,   0.0, 0.0)
//         V2 = (  1.0, 480.0, 0.0)  V3 = (480.0, 480.0, 0.0)
//         -> RenderPoly corner V0 = (480, 0), extent V2-V0 = (-479, +480):
//            the complementary marker rectangle spanning x 1..480, y 0..480.
//
//     The constants: flt_82006D70 = -2.0, flt_82001CC0 = 0.0, flt_82056DC0 /
//     flt_8207B974 = 480.0, flt_82001C98 / flt_82057930 = 1.0, and
//     flt_8201A1F0 = 200.0 for the colour alpha.
//
//   * COLOUR -- the X360 passes {0, 0, 0, 200} as RenderPoly's colour vector.
//     RenderPoly clamp-packs colour0 to RGBA8, so the marker is black with alpha
//     200. The -2.0 constant supplies the first quad's left edge, not its colour.
//
//   * CALLS -- ICE::ICERender::RenderPoly(poly, colour, colour, localWorld) twice.
//     The X360 marshals the render context (r4) as RenderPoly's first arg; the
//     committed all-static RenderPoly drops the context, so `lpRender` is mapped
//     to the localWorld/context slot (which RenderPoly ignores) for call-shape
//     parity, exactly as ICEWidgetIcon::Render does.
//
// FLAG: the empty layout, every quad vertex/colour constant, and the two-call
//       structure are DERIVED FROM ASM (DWARF-sparse: the only ICE widget DWARF is
//       ICEWidgetColorPicker.hpp, which does not cover this widget). The quad lanes
//       were recovered by simulating the X360 vrlimi128/vspltw composition.
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetWideScrMarker.hpp"
#include "SDKs/Packages/ICE/ICEMath.hpp"   // ICE::Matrix4 (the take->screen context slot)

namespace ICE
{
    // RenderPoly's colour vector alpha (flt_8201A1F0).
    static const f32 KF_ICE_WIDESCR_COLOUR_ALPHA = 200.0f;

    // ------------------------------------------------------------------------
    // ICEWidgetWideScrMarker::Render @0x82537B88
    // ------------------------------------------------------------------------
    void ICEWidgetWideScrMarker::Render(ICERender* lpRender)
    {
        // The X360's {0, 0, 0, 200} marker colour, with every RGBA lane initialized.
        const Vector4 lColour(0.0f, 0.0f, 0.0f, KF_ICE_WIDESCR_COLOUR_ALPHA);

        // Quad 0 (depth 1.0): left, top, right, bottom = -2, 480, 0, 0 (flt_82006D70, flt_82056DC0,
        // flt_82001CC0, flt_82001CC0; V0 = (-2, 480) .. V2 = (0, 0)).
        Poly lQuad0;
        lQuad0.Vertices[2].X() = 0.0f;
        lQuad0.Vertices[3].X() = -2.0f;
        lQuad0.Vertices[1].X() = lQuad0.Vertices[2].X();
        lQuad0.Vertices[0].X() = lQuad0.Vertices[3].X();
        lQuad0.Vertices[3].Y() = 0.0f;
        lQuad0.Vertices[1].Y() = 480.0f;
        lQuad0.Vertices[0].Y() = lQuad0.Vertices[1].Y();
        lQuad0.Vertices[2].Y() = lQuad0.Vertices[3].Y();
        lQuad0.Vertices[3].Z() = 1.0f;
        lQuad0.Vertices[2].Z() = lQuad0.Vertices[3].Z();
        lQuad0.Vertices[1].Z() = lQuad0.Vertices[2].Z();
        lQuad0.Vertices[0].Z() = lQuad0.Vertices[1].Z();
        lpRender->RenderPoly(&lQuad0, &lColour, &lColour, &lColour, &lColour);

        // Quad 1 (depth 0.0): 480, 0, 1, 480 (V0 = (480, 0) .. V2 = (1, 480)).
        Poly lQuad1;
        lQuad1.Vertices[2].X() = 1.0f;
        lQuad1.Vertices[3].X() = 480.0f;
        lQuad1.Vertices[1].X() = lQuad1.Vertices[2].X();
        lQuad1.Vertices[0].X() = lQuad1.Vertices[3].X();
        lQuad1.Vertices[3].Y() = 480.0f;
        lQuad1.Vertices[1].Y() = 0.0f;
        lQuad1.Vertices[0].Y() = lQuad1.Vertices[1].Y();
        lQuad1.Vertices[2].Y() = lQuad1.Vertices[3].Y();
        lQuad1.Vertices[3].Z() = 0.0f;
        lQuad1.Vertices[2].Z() = lQuad1.Vertices[3].Z();
        lQuad1.Vertices[1].Z() = lQuad1.Vertices[2].Z();
        lQuad1.Vertices[0].Z() = lQuad1.Vertices[1].Z();
        lpRender->RenderPoly(&lQuad1, &lColour, &lColour, &lColour, &lColour);
    }
}
