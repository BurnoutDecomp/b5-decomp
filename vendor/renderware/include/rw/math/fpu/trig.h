#pragma once

// Native Xbox 360 RenderWare rwmath scalar (FPU) trigonometry, EARenderWare rwmath 1.02.00
// include/rw/math/fpu/trig.h (references/LegacySrc/BrnEntityModuleUnity/EARenderWare/stable/
// external/rwmath/1.02.00/...). DWARF lists `rw::math::fpu::DegToRad<float>(float angle_degrees)`
// (trig.h:21) in BrnWorldAIUnity.cpp, where BrnAIDriver.cpp's angle tunables are initialised with
// it. Only the angle conversions are carried here; Sin/Cos/Tan live in scalar_operation.h.

#include "rw/math/fpu/constants.h"
#include "rw/math/fpu/scalar_operation.h"   // Sin / Cos (SinCos below)

namespace rw
{
namespace math
{
namespace fpu
{
    template <class T> inline T DegToRad(T angle_degrees)
    {
        return angle_degrees * DEGREES_TO_RADIANS;
    }

    template <class T> inline T RadToDeg(T angle_radians)
    {
        return angle_radians * RADIANS_TO_DEGREES;
    }

    // DWARF fpu/trig.h:40 `float ASin(float)` and :43 `float ACos(float)` (the float specialisations of the SDK's
    // ASin<T> / ACos<T>, rwmath 1.02.00 fpu/trig.h: asinf / acosf).
    inline float ASin(float a) { return std::asin(a); }
    inline float ACos(float a) { return std::acos(a); }

    // DWARF trig.h:131 `SinCos<float>(float, float &, float &)`: the scalar build computes the two in turn
    // (ARTIST's expansion in CgsResource::DebugPoolWindow::CalculateColour calls sin then cos on one angle,
    // 0x828E3B28 / 0x828E3B38). ARTIST expands it at every use, also four times in LoadingScreenRenderer::Render
    // (0x823E7FD0, 0x823E81CC, 0x823E83B8, 0x823E8570), where a plain inline stays a call.
    template <class T> __forceinline void SinCos(T lAngle, T& lrSin, T& lrCos)
    {
        lrSin = Sin(lAngle);
        lrCos = Cos(lAngle);
    }
}
}
}
