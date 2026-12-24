#ifndef GAMESHARED_GAMECLASSES_NUMERIC_CGS_PERLIN_NOISE_H
#define GAMESHARED_GAMECLASSES_NUMERIC_CGS_PERLIN_NOISE_H

#include "types.hpp"

// GameShared/GameClasses/Numeric/CgsPerlinNoise.h (DWARF: the class at :45).
namespace CgsNumeric
{
    struct PerlinNoise
    {
        static f32 Noise(s32 x);     // :50
        static f32 Noise(f32 lfX);   // :54, ARTIST 0x8289CCA0

    private:
        static f32 CosineInterpolation(f32 lfA, f32 lfB, f32 lfX);   // :63
    };
}

#endif // GAMESHARED_GAMECLASSES_NUMERIC_CGS_PERLIN_NOISE_H
