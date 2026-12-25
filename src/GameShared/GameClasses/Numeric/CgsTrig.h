#pragma once

// CgsTrig.h (DWARF GameShared/GameClasses/Numeric): sine and cosine of a whole vector through one polynomial of the
// angle measured in turns. ARTIST inlines every member into its callers.

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"

namespace CgsNumeric
{
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_ONEOVERTWOPI;   // DWARF :32
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_TWOPI;   // DWARF :33
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_HALF_PI;   // DWARF :34
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_ONE;   // DWARF :35
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_QUARTER;   // DWARF :36
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_QUARTER_IN_XZ;   // DWARF :37
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_FOUR;   // DWARF :38
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_ONE;   // DWARF :39

    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1;   // DWARF :41
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3;   // DWARF :42
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5;   // DWARF :43
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7;   // DWARF :44
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9;   // DWARF :45
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11;   // DWARF :46

    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_B;   // DWARF :48
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_B;   // DWARF :49
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_B;   // DWARF :50
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_B;   // DWARF :51
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_B;   // DWARF :52
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_B;   // DWARF :53

    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_TAYLOR;   // DWARF :55
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_TAYLOR;   // DWARF :56
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_TAYLOR;   // DWARF :57
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_TAYLOR;   // DWARF :58
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_TAYLOR;   // DWARF :59
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_TAYLOR;   // DWARF :60

    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_TOBY;   // DWARF :62
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_TOBY;   // DWARF :63
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_TOBY;   // DWARF :64
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_TOBY;   // DWARF :65
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_TOBY;   // DWARF :66
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_TOBY;   // DWARF :67

    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_CEDRICK;   // DWARF :69
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_CEDRICK;   // DWARF :70
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_CEDRICK;   // DWARF :71
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_CEDRICK;   // DWARF :72
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_CEDRICK;   // DWARF :73
    extern const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_CEDRICK;   // DWARF :74

    extern const rw::math::vpu::Vector4 K_TRIGFAST_VECTOR4_COS4_COEFF1;   // DWARF :76
    extern const rw::math::vpu::Vector4 K_TRIGFAST_VECTOR4_COS4_COEFF3;   // DWARF :77
    extern const rw::math::vpu::Vector4 K_TRIGFAST_VECTOR4_COS4_COEFF5;   // DWARF :78

    // DWARF :362. The three-coefficient base.
    struct TrigBaseFunctions5
    {
        // DWARF :379 (locals :382..:390). Cosine of four phases in turns (ARTIST 0x8227E7F4..0x8227E860).
        static __forceinline rw::math::vpu::Vector4 Cos4_UnitCycles(rw::math::vpu::Vector4::InParam lCycles)
        {
            rw::math::vpu::Vector4 lX = lCycles - rw::math::vpu::Vector4(__vrfim(lCycles.mV));
            const rw::math::vpu::Vector4 lOneMinusX = K_TRIG_VECTOR4_ONE - lX;
            lX = rw::math::vpu::Min(lX, lOneMinusX);
            lX += K_TRIG_VECTOR4_MINUS_QUARTER;
            const rw::math::vpu::Vector4 lX2 = lX * lX;
            rw::math::vpu::Vector4 lResult = rw::math::vpu::MultAdd(lX2, K_TRIGFAST_VECTOR4_COS4_COEFF5, K_TRIGFAST_VECTOR4_COS4_COEFF3);
            lResult = rw::math::vpu::MultAdd(lX2, lResult, K_TRIGFAST_VECTOR4_COS4_COEFF1);
            lResult *= lX;
            return lResult;
        }
    };

    // Forced inline: ARTIST expands every call (0x82287CE8..0x82287DC8, 0x8227E7A8, 0x82292A54) and holds no copy of these.
    template<class BASE>
    struct TrigFunctions
    {
        // Four sines and four cosines (DWARF CgsTrig.h:476..:478, locals lCycles, lResult). ARTIST BrnDebrisRenderer::
        // RenderDebrisArray 0x8228B664 (the quarter turn off every lane) and 0x8228B694 (the scale alone).
        static __forceinline rw::math::vpu::Vector4 Sin(rw::math::vpu::Vector4::InParam lAngles)
        {
            const rw::math::vpu::Vector4 lCycles =
                rw::math::vpu::MultAdd(lAngles, K_TRIG_VECTOR4_ONEOVERTWOPI, K_TRIG_VECTOR4_MINUS_QUARTER);
            const rw::math::vpu::Vector4 lResult = BASE::Cos4_UnitCycles(lCycles);
            return lResult;
        }
        static __forceinline rw::math::vpu::Vector4 Cos(rw::math::vpu::Vector4::InParam lAngles)
        {
            const rw::math::vpu::Vector4 lCycles = lAngles * K_TRIG_VECTOR4_ONEOVERTWOPI;
            const rw::math::vpu::Vector4 lResult = BASE::Cos4_UnitCycles(lCycles);
            return lResult;
        }

        // DWARF :574 (locals :577, :578): (sin, cos, sin, cos) of one angle.
        static __forceinline rw::math::vpu::Vector4 SinCos(rw::math::vpu::VecFloat::InParam lAngle)
        {
            const rw::math::vpu::Vector4 lCycles =
                rw::math::vpu::MultAdd(rw::math::vpu::Vector4(lAngle.mV), K_TRIG_VECTOR4_ONEOVERTWOPI, K_TRIG_VECTOR4_MINUS_QUARTER_IN_XZ);
            const rw::math::vpu::Vector4 lResult = BASE::Cos4_UnitCycles(lCycles);
            return lResult;
        }

        // DWARF :594 (locals :597..:600): (sin x, cos x, sin y, cos y).
        static __forceinline rw::math::vpu::Vector4 SinCos2(rw::math::vpu::Vector2::InParam lAnglesInXY)
        {
            const rw::math::vpu::Vector4 lAngles(rw::math::vpl::VecMergeHigh_Word(lAnglesInXY.mV, lAnglesInXY.mV));
            const rw::math::vpu::Vector4 lCycles =
                rw::math::vpu::MultAdd(lAngles, K_TRIG_VECTOR4_ONEOVERTWOPI, K_TRIG_VECTOR4_MINUS_QUARTER_IN_XZ);
            const rw::math::vpu::Vector4 lResult = BASE::Cos4_UnitCycles(lCycles);
            return lResult;
        }
    };
}
