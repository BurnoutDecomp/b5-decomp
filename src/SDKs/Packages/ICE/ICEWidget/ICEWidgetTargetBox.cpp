// ============================================================================
// SDKs/Packages/ICE/ICEWidget/ICEWidgetTargetBox.cpp
//
// ICE::ICEWidgetTargetBox::Render @0x8252D2B8 -- draw the camera-take editor's 3D
// "target box": a small fixed-size cube (a reticle / bounding box) drawn in the
// widget's world transform (i.e. at the take's look-at point), through the CgsDev
// debug system's 3D renderer.
//
// X360 shape (@0x8252D2B8): two fixed corner vectors are built on the stack
// (min = {-0.05,-0.05,-0.05,0}, max = {+0.05,+0.05,+0.05,0} -- a +/-0.05 cube), a
// stack DebugInterface is constructed, its 3D DebugRender is acquired (GetRender,
// NOT Get2dRender), DrawBox draws the cube in the `this+0x10` world transform (the
// caller's 4-row matrix; look-at translation at +0x40) in white (colour -1 ==
// 0xFFFFFFFF), then the manager is thread-safe-released. The
// release mirrors ICERender's idiom (the DebugInterface holds the acquired manager;
// the X360 release is gated on the interface's automatic-class flag, which a
// default-constructed acquiring interface sets).
// ============================================================================

#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetTargetBox.hpp"

#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"         // CgsDev::DebugRender::DrawBox (3D) / RGBA
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"          // CgsDev::DebugManager::ThreadSafeRelease

namespace ICE
{
    // ARTIST 0x8252D2B8 calls DebugRender::DrawBox(Vector3 min, Vector3 max, const Matrix44Affine&, RGBA)
    // (CgsDebugRender.h:132): the corners ride in v1 / v2, r4 = this + 0x10 (the widget's transform), r5 = -1
    // (white). The two +/-0.05 cube corners are built before the DebugInterface (0x8252D2F0..0x8252D31C): three
    // stfs and a zero w word each, flt_82004E3C = -0.05 and flt_820047C8 = +0.05.
    void ICEWidgetTargetBox::Render(ICERender* /*lpRender*/)
    {
        const rw::math::vpu::Vector3 lv3MinCorner(-0.05f, -0.05f, -0.05f);
        const rw::math::vpu::Vector3 lv3MaxCorner(0.05f, 0.05f, 0.05f);

        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.GetRender().DrawBox(lv3MinCorner, lv3MaxCorner, mTransform, rw::RGBA(255, 255, 255, 255));
    }
}
