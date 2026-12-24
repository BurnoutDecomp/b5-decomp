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
    // ------------------------------------------------------------------------
    // ICEWidgetIcon::Prepare
    // ------------------------------------------------------------------------
    void ICEWidgetIcon::Prepare(f32 lfX, f32 lfY, f32 lfWidth, f32 lfHeight)
    {
        mfX      = lfX;
        mfY      = lfY;
        mfWidth  = lfWidth;
        mfHeight = lfHeight;
    }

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
        lPoly.Vertices[3].Z() = 7.0f;
        lPoly.Vertices[2].Z() = lPoly.Vertices[3].Z();
        lPoly.Vertices[1].Z() = lPoly.Vertices[2].Z();
        lPoly.Vertices[0].Z() = lPoly.Vertices[1].Z();
        const Vector4 lColour(128.0f, 128.0f, 128.0f, 255.0f);
        lpRender->RenderPoly(&lPoly, &lColour, &lColour, &lColour, &lColour);
    }
}
