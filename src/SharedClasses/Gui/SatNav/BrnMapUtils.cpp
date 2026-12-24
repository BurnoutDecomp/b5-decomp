// BrnMapUtils.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX. BrnGui::MapTransform's out-of-line
// 2D map-space statics, IsWithinViewport and CalculateZoomFactor; the other members are
// inline in BrnMapUtils.h, where DWARF places them. The 3x3 transforms are row-major affine:
// a 2D point p is transformed as (p.x, p.y, 1) . M, i.e.
//   out = p.x * M.xAxis + p.y * M.yAxis + M.zAxis.
//
// ⭐ H3b (2026-08-25): the static map-space VALUES are now the image's own (read off
// the cinit thunks 0x82C51F90..0x82C52480 -- scratch h3b_dump.txt); the old
// "numeric contents owned by an out-of-scope init" boundary is retired. Two committed
// bodies are also FIXED against their asm:
//   * SetZoomedWorldRect @0x824504E8 -- the old body built a rect coord space and
//     biased its translation by a "centre" argument. The real function receives THREE
//     CORNERS of the (possibly rotated) zoomed rect, stores {C.xy, B.xy} as the
//     zoomed world rect, and stores the INVERSE of the corner coord space (a full
//     adjugate/determinant 3x3 inverse in the asm) as the world -> zoomed-unit
//     transform. The old body could not represent rotation at all.
//   * SetZoomedViewportRect @0x82450608 -- the old body composed with MakeTransform
//     (an inverse). The real function stores the viewport coord space AND its
//     composition WITH the device space (plain row product, no inverse).

#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"

namespace BrnGui
{

// ---- static map-space state -------------------------------------------------
// ARTIST registered callbacks82C52010..82C52530. Preserve the original definition
// order: each rectangle is initialized immediately before its coordinate space.
const Vector4  MapTransform::smv4WorldRect(-4375.419921875f, -5842.419921875f, 5363.14990234375f, 3904.739990234375f); // 0xC588BB5C/0xC5B6935C/0x45A79933/0x45740BD7
const Matrix33 MapTransform::smm33WorldSpace      = MapTransform::MakeCoordSpaceFromRect( MapTransform::smv4WorldRect );
const Vector4  MapTransform::smv4NormalizedRect(0.0f, 0.0f, 1.0f, 1.0f);
const Matrix33 MapTransform::smm33NormalisedSpace = MapTransform::MakeCoordSpaceFromRect( MapTransform::smv4NormalizedRect );
const Vector4  MapTransform::smv4DeviceRect(0.0f, 0.0f, 1280.0f, 720.0f);
const Matrix33 MapTransform::smm33DeviceSpace     = MapTransform::MakeCoordSpaceFromRect( MapTransform::smv4DeviceRect );

// Authored HD82FB30A0 and SD82FB3130 values: all128bits are written by the original
// registered callbacks82C522B0 and82C522F8, including the equal Y components.
const Vector4 MapTransform::smv4SatNavViewRectHD(0.778124988079071f, 0.6652777791023254f, 0.9312499761581421f, 0.8666666746139526f);
const Vector4 MapTransform::smv4SatNavViewRectSD(0.750781238079071f, 0.6652777791023254f, 0.9039062261581421f, 0.8666666746139526f);

// The live sat-nav viewport rect (@0x82FB36A0). Default = the HD rect @0x82FB30A0
// (the cinit copy thunk @0x82C52340); GuiModule::Construct re-installs the HD/SD pick
// through SetSatNavRect by its high-definition argument (issue #11).
Vector4 MapTransform::smv4SatNavViewRect = MapTransform::smv4SatNavViewRectHD;

// DWARF BrnMapUtils.h:281 / :282, in this order. Both initialisers (0x82C52360 -> 0x82FB31D0, 0x82C523A8 -> 0x82FB3000) store {0 (0x82001CC0),
// 0.169722 (0x820589B4), 1 (0x82001C98), 0.838889 (0x820589B0)}; nothing in the image reads either.
const Vector4 MapTransform::smv4MainMapViewRect(0.0f, 0.16972200572490692f, 1.0f, 0.8388890027999878f);
const Vector4 MapTransform::smv4EventMapViewRect(0.0f, 0.16972200572490692f, 1.0f, 0.8388890027999878f);

Vector4 MapTransform::smv4ZoomedWorldRect; // Native default construction performs no store.
Matrix33 MapTransform::smm33ZoomedWorldTransform = MapTransform::MakeCoordSpaceFromRect(MapTransform::smv4NormalizedRect);
Matrix33 MapTransform::smm33ZoomedViewportTransform = MapTransform::MakeCoordSpaceFromRect(MapTransform::smv4NormalizedRect);
Matrix33 MapTransform::smm33ZoomedViewportScreenTransform = MapTransform::MakeCoordSpaceFromRect(MapTransform::smv4NormalizedRect);

const f32 MapTransform::KF_MIN_ZOOM_FACTOR = 2500.0f;   // 0x820550BC
const f32 MapTransform::KF_ZOOM_SAFEAREA   = 0.85f;     // 0x820550C0

// ARTIST 0x824581F0, DWARF cpp:153 (local lvViewPos :156). Each failed comparison goes straight to `return true` (0x82458364), so
// only a point on both outer sides of both axes at once is outside: the game's own condition, kept as it is.
bool MapTransform::IsWithinViewport( Vector3::InParam lv3WorldPos, f32 lfBiasX, f32 lfBiasY )
{
    Vector2 lvViewPos = Transform( Flatten( lv3WorldPos ), smm33ZoomedWorldTransform );
    if ( lvViewPos.X() < -lfBiasX && lvViewPos.X() > lfBiasX + 1.0f && lvViewPos.Y() < -lfBiasY && lvViewPos.Y() > lfBiasY + 1.0f )
    {
        return false;
    }
    return true;
}

// ARTIST 0x8244F318, DWARF cpp:184: the zoom that fits the box of the two points into the safe part of the display. The aspect
// ratio scales the width alone (0x8244F364 feeds only the x product at 0x8244F418). DWARF lists lBoundingBox (:186) and lStartToEnd
// (:187) too; neither leaves an instruction in ARTIST or on PS3, so what they were given is not known.
f32 MapTransform::CalculateZoomFactor( Vector2::InParam lv2Pos1, Vector2::InParam lv2Pos2, Vector2::InParam lv2DisplaySize, f32 lfAspectRatio )
{
    Vector4 lBoundingBox;
    Vector2 lStartToEnd;
    Vector2 lBBPos1 = rw::math::vpu::Min( lv2Pos1, lv2Pos2 );
    Vector2 lBBPos2 = rw::math::vpu::Max( lv2Pos1, lv2Pos2 );

    f32 lfWorldWidth  = lBBPos2.X() - lBBPos1.X();
    f32 lfWorldHeight = lBBPos2.Y() - lBBPos1.Y();

    f32 lfWidthScale  = lfWorldWidth / ( lv2DisplaySize.X() / smv4DeviceRect.Z() * KF_ZOOM_SAFEAREA ) / lfAspectRatio;
    f32 lfHeightScale = lfWorldHeight / ( lv2DisplaySize.Y() / smv4DeviceRect.W() * KF_ZOOM_SAFEAREA );

    f32 lfDesiredZoom = rw::math::fpu::Max( lfWidthScale, lfHeightScale );
    f32 lfActualZoom  = rw::math::fpu::Max( lfDesiredZoom, KF_MIN_ZOOM_FACTOR );
    return lfActualZoom;
}

} // namespace BrnGui
