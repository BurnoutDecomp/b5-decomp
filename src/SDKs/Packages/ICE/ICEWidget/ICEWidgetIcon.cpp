// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.cpp
//
// ICE::ICEWidgetIcon::Render @0x82534478 -- the dev-only ICE camera-take editor
// icon widget's draw. It turns the icon's (mfX, mfY) position + (mfWidth,
// mfHeight) size into a 2D screen-space quad and draws it as a flat grey box
// through ICE::ICERender::RenderPoly. There is no LegacySrc source and no ICEWidgetIcon DWARF
// (the only widget dump is ICEWidgetColorPicker); the body is read from ARTIST.
//
//   * GEOMETRY -- four floats off `this` (mfX, mfY, mfWidth, mfHeight): the quad's
//     left = X, top = Y, right = X + W, bottom = Y + H (0x82534498..0x825344E0), built by the Poly
//     constructor (ICERender.hpp) at depth 7.0 (flt_820054D0).
//   * COLOUR -- a flat grey at full alpha, (128, 128, 128, 255): flt_820080E4 = 128.0 and
//     flt_82010C20 = 255.0, one Vector4 passed as all four colour pointers (0x825345C4..0x82534628).
//   * CALL -- the editor's ICERender is `this` of RenderPoly (r3 = r4 of Render).
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.hpp"

namespace ICE
{
    // The icon's fixed 2D depth/scale lane, written into every quad vertex's Z
    // (flt_820054D0 in the X360 build).
    static const f32 KF_ICE_ICON_QUAD_Z = 7.0f;

    // The icon box colour: flat grey at full alpha, per-channel in [0,255]
    // (flt_820080E4 = 128.0 RGB, flt_82010C20 = 255.0 A).
    static const f32 KF_ICE_ICON_GREY  = 128.0f;
    static const f32 KF_ICE_ICON_ALPHA = 255.0f;

    // ------------------------------------------------------------------------
    // ICEWidgetIcon::Render @0x82534478
    // ------------------------------------------------------------------------
    void ICEWidgetIcon::Render(ICERender* lpRender)
    {
        Poly lPoly;
        lPoly.Vertices[2].X() = mfX + mfWidth;
        lPoly.Vertices[3].X() = mfX;
        lPoly.Vertices[1].X() = lPoly.Vertices[2].X();
        lPoly.Vertices[0].X() = lPoly.Vertices[3].X();
        lPoly.Vertices[3].Y() = mfY + mfHeight;
        lPoly.Vertices[1].Y() = mfY;
        lPoly.Vertices[0].Y() = lPoly.Vertices[1].Y();
        lPoly.Vertices[2].Y() = lPoly.Vertices[3].Y();
        lPoly.Vertices[3].Z() = KF_ICE_ICON_QUAD_Z;
        lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z();
        lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z();
        lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z();
        const Vector4 lColour(KF_ICE_ICON_GREY, KF_ICE_ICON_GREY, KF_ICE_ICON_GREY, KF_ICE_ICON_ALPHA);
        lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
    }
}
