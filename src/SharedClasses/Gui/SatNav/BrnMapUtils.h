// BrnMapUtils.h
// Home of BrnGui::MapTransform, the 2D sat-nav / mini-map coordinate-space helper.
// MapTransform is a namespace-like struct of STATIC functions over a set of static
// map-space rects and 3x3 transforms (world / normalised / device / zoomed spaces).
//
// Reconstructed out-of-line X360 functions (this TU):
//   MakeCoordSpaceFromRect @ 0x82450460  Matrix33 from a (minX,minY,maxX,maxY) rect
//   Transform (one-matrix) @ (inlined)   Vector2 = apply Matrix33 to a Vector2 point
//   Transform (from,to)    @ 0x824503C0  MakeTransform(from,to) then apply (H3b: the
//                                        X360 body at this address takes TWO matrix
//                                        pointers in r3/r4 + the point in v1 -- the
//                                        old single-matrix attribution was wrong)
//   MakeTransform          @ 0x824435C8  Matrix33 = inverse(from) composed with `to`
//   MakeCoordSpaceFromPoints @ (inlined) Matrix33 from origin + two axis points
//   SetZoomedWorldRect     @ 0x824504E8  3 zoomed-rect corners -> smv4ZoomedWorldRect
//                                        + smm33ZoomedWorldTransform (world -> zoomed-unit)
//   SetZoomedViewportRect  @ 0x82450608  viewport rect -> smm33ZoomedViewportTransform
//                                        + smm33ZoomedViewportScreenTransform
//   WorldToDevice          @ 0x82428878  world point -> zoomed-unit (optional direction-
//                                        preserving clamp) -> device space
//   DeviceToWorld          @ 0x824BAB78  Vector3 = device-point -> world-space point
//
// Sources:
//   * X360 BURNOUT_X360_ARTIST.XEX (binary). Matrix33 has three full vector rows and
//     explicit copy semantics: by-value matrix inputs arrive as pointers. The native
//     MakeTransform/MakeCoordSpaceFromRect/matrix Transform implementations preserve
//     VMX arithmetic and fourth-row lanes. Other methods need separate verification.
//   * The static map-space VALUES are read off the image's static-init thunks
//     (H3b scratch h3b_dump.txt, cinit region 0x82C51F90..0x82C52480):
//       smv4WorldRect       @0x82FB31F0 = {-4375.42, -5842.42, 5363.15, 3904.74}
//       smv4NormalizedRect  @0x82FB3660 = {0, 0, 1, 1}
//       smv4DeviceRect      @0x82FB30C0 = {0, 0, 1280, 720}
//       smm33WorldSpace     @0x82FB3610, smm33NormalisedSpace @0x82FB2FA0,
//       smm33DeviceSpace    @0x82FB3050 = MakeCoordSpaceFromRect of each rect
//       smv4SatNavViewRect  @0x82FB36A0 (live) <- HD default @0x82FB30A0 =
//         {0.778125, 0.66527778, 0.93125, 0.86666667} (SD alt @0x82FB3130;
//         GuiModule::Construct @0x82518A2C picks by the isHighDef argument)
//       smv4ZoomedWorldRect @0x82FB3440, smm33ZoomedWorldTransform @0x82FB32E0,
//       smm33ZoomedViewportTransform @0x82FB3330, ViewportScreen @0x82FB3140
//     The old "numeric contents owned by an out-of-scope init" boundary is RETIRED.
//   * references/DecFIGS/dwarfdump/SharedClasses/Gui/SatNav/BrnMapUtils.h
//     (function signatures, static-member names, the World/Normalised/Device spaces).

#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"                       // Vector2/Vector3/Vector4, Matrix33
#include "rw/math/vpu/types.h"                    // rw::math::vpu::{Vector4,Matrix33}
#include "rw/math/vpu/vector2_operation.h"        // operator-(Vector2, Vector2)
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"   // _asmCreateVectorAxis
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"           // Inverse, operator*

namespace BrnGui
{

// All members are static: MapTransform owns global map-space state, not per-instance.
struct MapTransform
{
    // ---- reconstructed (X360 out-of-line; see the header banner) ----
    static Matrix33 MakeCoordSpaceFromRect(Vector4 lv4Rect);              // @0x82450460
    // The matrices are Matrix33::InParam (a reference on Xenon): ARTIST 0x824503C0 hands its own two pointers on to MakeTransform.
    static Vector2  Transform(Vector2::InParam lv2In, Matrix33::InParam lm33Transform);                                 // DWARF :112 / :415
    static Vector2  Transform(Vector2::InParam lv2In, Matrix33::InParam lm33FromSpace, Matrix33::InParam lm33ToSpace);  // @0x824503C0
    static Vector2  Transform(Vector2::InParam lv2In, Vector4::InParam lv4FromRect, Vector4::InParam lv4ToRect);        // @0x8245A080
    static Matrix33 MakeTransform(Matrix33::InParam lm33FromSpace, Matrix33::InParam lm33ToSpace);                      // @0x824435C8
    static Matrix33 MakeCoordSpaceFromPoints(Vector2::InParam lv2Origin, Vector2::InParam lv2TopRight, Vector2::InParam lv2BottomLeft);
    static void     SetZoomedWorldRect(Vector2::InParam lv2Origin, Vector2::InParam lv2TopRight, Vector2::InParam lv2BottomLeft); // @0x824504E8
    static void     SetZoomedViewportRect(Vector4 lv4Rect);               // @0x82450608
    static Vector2  WorldToDevice(Vector3 lv3World, bool lbClamp);        // @0x82428878
    static Vector3  DeviceToWorld(Vector2 lv2Device);                     // @0x824BAB78
    // DecFIGS BrnMapUtils.h:176. ARTIST 0x8250DA9C inlines the aligned store.
    static void SetSatNavRect(Vector4 lv4Rect) { smv4SatNavViewRect = lv4Rect; }
    // DecFIGS BrnMapUtils.h:679. ARTIST 0x82518A44..0x82518A68 inlines it into GuiModule::Construct.
    static void SetIsHighDef(bool lbIsHighDef)
    {
        if (lbIsHighDef)
        {
            smv4SatNavViewRect = smv4SatNavViewRectHD;
        }
        else
        {
            smv4SatNavViewRect = smv4SatNavViewRectSD;
        }
    }

    // ---- accessors over the named statics (X360 inlines every one) ----
    static const Vector4&  GetWorldRect()            { return smv4WorldRect; }
    static const Vector4&  GetNormalisedRect()       { return smv4NormalizedRect; }
    static const Vector4&  GetDeviceRect()           { return smv4DeviceRect; }
    static const Matrix33& GetWorldSpace()           { return smm33WorldSpace; }
    static const Matrix33& GetNormalisedSpace()      { return smm33NormalisedSpace; }
    static const Matrix33& GetDeviceSpace()          { return smm33DeviceSpace; }
    static const Vector4&  GetSatNavViewRect()       { return smv4SatNavViewRect; }
    static const Vector4&  GetZoomedWorldRect()      { return smv4ZoomedWorldRect; }
    static const Matrix33& GetZoomedWorldSpace()     { return smm33ZoomedWorldTransform; }
    static const Matrix33& GetZoomedViewport()       { return smm33ZoomedViewportTransform; }
    static const Matrix33& GetZoomedViewportScreen() { return smm33ZoomedViewportScreenTransform; }

    // ---- declared-only (DWARF :81-314), out of scope for this slice ----
    static Vector2  WorldToNormalised(Vector3 lv3World);
    // Header-inline (DWARF BrnMapUtils.h:135): the map plane is world XZ, and the one callee DWARF lists for it is
    // rw::math::vpu::_asmCreateVectorAxis<VectorAxisX, VectorAxisZ> (BrnGuiUnity CU dump :1497), the vperm against
    // 0x82CDA450 = (x, z, x, x) ARTIST emits at the caller (OnlineGameRoomPlayerInfo::Update 0x824B13E8..0x824B13EC).
    static Vector2  Flatten(Vector3 lv3In)
    {
        return Vector2(rw::math::vpu::_asmCreateVectorAxis<rw::math::vpu::VectorAxisX, rw::math::vpu::VectorAxisZ>(lv3In.mV, lv3In.mV));
    }
    // DecFIGS BrnMapUtils.h:140 places Unflatten in the header. ARTIST
    // 0x82502BCC-0x82502BF8 inlines the by-value input and the three-float constructor.
    static Vector3 Unflatten(Vector2 lv2In)
    {
        return Vector3(lv2In.GetX(), 0.0f, lv2In.GetY());
    }
    static bool     IsWithinViewport(Vector3::InParam lv3WorldPos, f32 lfBiasX, f32 lfBiasY);
    // @0x8244F318 -- BODIED 2026-08-29 (main-menu wave D1), retiring the inert 1.0f gate that
    // stood in BrnMainMapLinkGates.cpp. lfBase is the aspect ratio; see the .cpp banner.
    static f32      CalculateZoomFactor(Vector2::InParam lv2Pos1, Vector2::InParam lv2Pos2, Vector2::InParam lv2DisplaySize, f32 lfAspectRatio);
    static const Vector4& GetMainMapViewRect();

private:
    static Matrix33 MakeCoordSpaceFromAxes(Vector2::InParam lv2Origin, Vector2::InParam lv2XAxis, Vector2::InParam lv2YAxis);   // DWARF :306

    // ---- static map-space state (DWARF static members; values in the banner) ----
    static const Vector4  smv4WorldRect;       // @0x82FB31F0 fixed world-space rect
    static const Vector4  smv4NormalizedRect;  // @0x82FB3660 (0,0,1,1)
    static const Vector4  smv4DeviceRect;      // @0x82FB30C0 device/screen rect (1280x720)
    static const Matrix33 smm33WorldSpace;     // @0x82FB3610 coord space of smv4WorldRect
    static const Matrix33 smm33NormalisedSpace;// @0x82FB2FA0
    static const Matrix33 smm33DeviceSpace;    // @0x82FB3050

    // The live sat-nav on-screen viewport rect (@0x82FB36A0; runtime-writable -- the
    // debug component's sliders poke it on console). Defaults to the HD rect.
    static Vector4  smv4SatNavViewRect;

    // DWARF BrnMapUtils.h:281 / :282 (ARTIST's registered callbacks 0x82C52360 / 0x82C523A8 fill 0x82FB31D0 / 0x82FB3000).
    static const Vector4  smv4MainMapViewRect;
    static const Vector4  smv4EventMapViewRect;

public:
    // The two authored sat-nav view rects GuiModule::Construct @0x82518A2C picks between
    // by its high-definition argument (`a6 ? unk_82FB30A0 : unk_82FB3130`) and stores into
    // the live rect above.
    static const Vector4&  GetSatNavViewRectHD() { return smv4SatNavViewRectHD; }   // @0x82FB30A0
    static const Vector4&  GetSatNavViewRectSD() { return smv4SatNavViewRectSD; }   // @0x82FB3130
private:
    static const Vector4  smv4SatNavViewRectHD;
    static const Vector4  smv4SatNavViewRectSD;

    static Vector4  smv4ZoomedWorldRect;             // @0x82FB3440 (SetZoomedWorldRect: {C.xy, B.xy})
    static Matrix33 smm33ZoomedWorldTransform;       // @0x82FB32E0 world -> zoomed-unit (INVERSE corner space)
    static Matrix33 smm33ZoomedViewportTransform;    // @0x82FB3330 zoomed-unit -> viewport
    static Matrix33 smm33ZoomedViewportScreenTransform; // @0x82FB3140 zoomed-unit -> device

    static const f32 KF_MIN_ZOOM_FACTOR;   // DWARF :297, 2500.0f @0x820550BC
    static const f32 KF_ZOOM_SAFEAREA;     // DWARF :311, 0.85f @0x820550C0
};

// The inline members DWARF places after the struct (BrnMapUtils.h:415 on). ARTIST emits MakeTransform (0x824435C8), WorldToDevice
// (0x82428878) and DeviceToWorld (0x824BAB78) outside BrnMapUtils.cpp's own range, in the first unit that calls each.

// DWARF :415 (locals lv3In :417, lv3Out :418).
inline Vector2 MapTransform::Transform(Vector2::InParam lv2In, Matrix33::InParam lm33Transform)
{
    Vector3 lv3In(lv2In.X(), lv2In.Y(), rw::math::vpu::GetVecFloat_One());
    Vector3 lv3Out = lv3In * lm33Transform;
    return Vector2(lv3Out.X(), lv3Out.Y());
}

inline Matrix33 MapTransform::MakeTransform(Matrix33::InParam lm33FromSpace, Matrix33::InParam lm33ToSpace)
{
    return rw::math::vpu::Inverse(lm33FromSpace) * lm33ToSpace;
}

inline Vector2 MapTransform::Transform(Vector2::InParam lv2In, Matrix33::InParam lm33FromSpace, Matrix33::InParam lm33ToSpace)
{
    return Transform(lv2In, MakeTransform(lm33FromSpace, lm33ToSpace));
}

inline Matrix33 MapTransform::MakeCoordSpaceFromAxes(Vector2::InParam lv2Origin, Vector2::InParam lv2XAxis, Vector2::InParam lv2YAxis)
{
    return Matrix33(Vector3(lv2XAxis.X(), lv2XAxis.Y(), rw::math::vpu::GetVecFloat_Zero()),
                    Vector3(lv2YAxis.X(), lv2YAxis.Y(), rw::math::vpu::GetVecFloat_Zero()),
                    Vector3(lv2Origin.X(), lv2Origin.Y(), rw::math::vpu::GetVecFloat_One()));
}

// DWARF :458 (locals lv2Origin :460, lv2XAxis :461, lv2YAxis :462).
inline Matrix33 MapTransform::MakeCoordSpaceFromRect(Vector4 lv4Rect)
{
    Vector2 lv2Origin(lv4Rect.X(), lv4Rect.Y());
    Vector2 lv2XAxis(lv4Rect.Z() - lv4Rect.X(), rw::math::vpu::GetVecFloat_Zero());
    Vector2 lv2YAxis(rw::math::vpu::GetVecFloat_Zero(), lv4Rect.W() - lv4Rect.Y());
    return MakeCoordSpaceFromAxes(lv2Origin, lv2XAxis, lv2YAxis);
}

inline Vector2 MapTransform::Transform(Vector2::InParam lv2In, Vector4::InParam lv4FromRect, Vector4::InParam lv4ToRect)
{
    return Transform(lv2In, MakeCoordSpaceFromRect(lv4FromRect), MakeCoordSpaceFromRect(lv4ToRect));
}

inline Matrix33 MapTransform::MakeCoordSpaceFromPoints(Vector2::InParam lv2Origin, Vector2::InParam lv2TopRight, Vector2::InParam lv2BottomLeft)
{
    return MakeCoordSpaceFromAxes(lv2Origin, lv2TopRight - lv2Origin, lv2BottomLeft - lv2Origin);
}

// ARTIST 0x824504E8: the two adjacent corners as the zoomed rect (0x82FB3440), the inverse of the corner space (0x82FB32E0).
inline void MapTransform::SetZoomedWorldRect(Vector2::InParam lv2Origin, Vector2::InParam lv2TopRight, Vector2::InParam lv2BottomLeft)
{
    smv4ZoomedWorldRect = Vector4(lv2BottomLeft.X(), lv2BottomLeft.Y(), lv2TopRight.X(), lv2TopRight.Y());
    smm33ZoomedWorldTransform = rw::math::vpu::Inverse(MakeCoordSpaceFromPoints(lv2Origin, lv2TopRight, lv2BottomLeft));
}

// ARTIST 0x82450608: the viewport's coord space (0x82FB3330) and its product with the device space (0x82FB3140).
inline void MapTransform::SetZoomedViewportRect(Vector4 lv4Rect)
{
    smm33ZoomedViewportTransform = MakeCoordSpaceFromRect(lv4Rect);
    smm33ZoomedViewportScreenTransform = smm33ZoomedViewportTransform * smm33DeviceSpace;
}

// ARTIST 0x82428878, DWARF :585 (locals lvViewPos :591, lvClampedPos :592, lfGradient :602, lfIntercept :603, lfAbsX :604,
// lfAbsY :605). The clamp walks a point outside the unit window back along its line to the window's centre.
inline Vector2 MapTransform::WorldToDevice(Vector3 lv3WorldPos, bool lbClamp)
{
    Vector2 lvViewPos = Transform(Flatten(lv3WorldPos), smm33ZoomedWorldTransform);
    Vector2 lvClampedPos = lvViewPos;
    if (lbClamp)
    {
        if (lvClampedPos.X() != rw::math::vpu::GetVecFloat_Half())
        {
            VecFloat lfGradient = (lvClampedPos.Y() - rw::math::vpu::GetVecFloat_Half()) / (lvClampedPos.X() - rw::math::vpu::GetVecFloat_Half());
            VecFloat lfIntercept = lvClampedPos.Y() - lfGradient * lvClampedPos.X();
            VecFloat lfAbsX(lvClampedPos.X());
            VecFloat lfAbsY(lvClampedPos.Y());
            if (lfAbsX < rw::math::vpu::GetVecFloat_Zero())
            {
                lfAbsX *= rw::math::vpu::GetVecFloat_NegativeOne();
                lfAbsX += rw::math::vpu::GetVecFloat_One();
            }
            if (lfAbsY < rw::math::vpu::GetVecFloat_Zero())
            {
                lfAbsY *= rw::math::vpu::GetVecFloat_NegativeOne();
                lfAbsY += rw::math::vpu::GetVecFloat_One();
            }
            if (lfAbsX > rw::math::vpu::GetVecFloat_One() && lfAbsX > lfAbsY)
            {
                lvClampedPos.SetX(rw::math::vpu::Clamp(lvClampedPos.X(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
                lvClampedPos.SetY(lfGradient * lvClampedPos.X() + lfIntercept);
            }
            else if (lfAbsY > rw::math::vpu::GetVecFloat_One() && lfAbsY > lfAbsX)
            {
                lvClampedPos.SetY(rw::math::vpu::Clamp(lvClampedPos.Y(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
                lvClampedPos.SetX((lvClampedPos.Y() - lfIntercept) / lfGradient);
            }
        }
        lvClampedPos.SetX(rw::math::vpu::Clamp(lvClampedPos.X(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        lvClampedPos.SetY(rw::math::vpu::Clamp(lvClampedPos.Y(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
    }
    return Transform(lvClampedPos, smm33ZoomedViewportScreenTransform);
}

// ARTIST 0x824BAB78: the way back, through the inverse of each zoomed transform.
inline Vector3 MapTransform::DeviceToWorld(Vector2 lv2Device)
{
    Vector2 lvNomalizedPos = Transform(lv2Device, rw::math::vpu::Inverse(smm33ZoomedViewportScreenTransform));    // :662, DWARF spelling
    return Unflatten(Transform(lvNomalizedPos, rw::math::vpu::Inverse(smm33ZoomedWorldTransform)));
}

} // namespace BrnGui
