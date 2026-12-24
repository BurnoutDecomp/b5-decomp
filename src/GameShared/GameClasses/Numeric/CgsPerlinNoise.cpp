#include "GameShared/GameClasses/Numeric/CgsPerlinNoise.h"

#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Floor
#include <math.h>

namespace CgsNumeric
{
    // DWARF CgsPerlinNoise.cpp:147. ARTIST expands both calls in the float form below. The scale is 1 / 2^30 (0x8207AEF8).
    f32 PerlinNoise::Noise(s32 x)
    {
        x = (x << 13) ^ x;
        return 1.0f - ((x * (x * x * 15731 + 789221) + 1376312589) & 0x7FFFFFFF) / 1073741824.0f;
    }

    // DWARF CgsPerlinNoise.h:63 (PS3 line CgsPerlinNoise.cpp:162). ARTIST 0x8289CD18 / 0x8289CD3C..0x8289CDC0.
    f32 PerlinNoise::CosineInterpolation(f32 lfA, f32 lfB, f32 lfX)
    {
        f32 lfVal = (1.0f - cosf(lfX * 3.1415927f)) * 0.5f;   // 0x820F0F7C
        return lfA * (1.0f - lfVal) + lfB * lfVal;
    }

    // DWARF CgsPerlinNoise.cpp:174, locals lfXFloor :178, lfXFraction :179, lnX :180.
    f32 PerlinNoise::Noise(f32 lfX)
    {
        f32 lfXFloor = rw::math::fpu::Floor(lfX);
        f32 lfXFraction = lfX - lfXFloor;
        s32 lnX = static_cast<s32>(lfXFloor);
        return CosineInterpolation(Noise(lnX), Noise(lnX + 1), lfXFraction);
    }
}
