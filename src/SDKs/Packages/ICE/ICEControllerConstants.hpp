#ifndef SDKS_PACKAGES_ICE_ICECONTROLLERCONSTANTS_HPP
#define SDKS_PACKAGES_ICE_ICECONTROLLERCONSTANTS_HPP

// File-local data and helper of ICEController.cpp, shared by the parts that file is split into in this tree.

#include "types.hpp"
#include "SDKs/Packages/ICE/ICEMath.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"   // Mult(Vector4, Matrix44Affine)

namespace ICE
{
    // ARTIST holds a 32.0f and a 480.0f of their own between ICECameraMover.cpp's constants and the bubble's (0x8207ACA0,
    // 0x8207ACA4), that is at the top of ICEController.cpp. The time bar's origin is defined there and is the only data of that
    // file they fit: the left margin, and the screen's height less 62. PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
    static const f32 KF_ICE_SCREEN_MARGIN = 32.0f;    // 0x8207ACA0
    static const f32 KF_ICE_SCREEN_HEIGHT = 480.0f;   // 0x8207ACA4

    // The main time bar's origin, from which the editor places its other parts (ARTIST .data 0x82F28848 = 32, 0x82F2884C = 418).
    // Not const: every use loads them. Static: ConstructMenus keeps both in volatile registers across ICEWidgetTimeBar::Construct
    // (0x825320D8..0x82532118), which the compiler does for data no other file can write.
    static f32 KF_ICE_TIMEBAR_X = KF_ICE_SCREEN_MARGIN;
    static f32 KF_ICE_TIMEBAR_Y = KF_ICE_SCREEN_HEIGHT - 62.0f;

    // The vector with a zero w lane times the affine. ARTIST expands it six times in ToBubble and FromBubble with one frame slot for the vector and its
    // four-lane form (0x8253A480..0x8253A4F0) and once in Update (0x8253FC9C..0x8253FD10); no build names it.
    static inline void RotateVector(Vector3* lpDst, const Vector3* lpSrc, const Matrix4* lpMatrix)
    {
        *lpDst = Vector3(rw::math::vpu::Mult(Vector4(*lpSrc, 0.0f), *lpMatrix).mV);
    }
}

#endif // SDKS_PACKAGES_ICE_ICECONTROLLERCONSTANTS_HPP
