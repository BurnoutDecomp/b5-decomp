// ============================================================================
// SDKs/EATech/include/snd/EALayer3Reorder.cpp
//
// Out-of-line definitions for the Snd EALayer3 spectral-buffer helpers declared
// in EALayer3Reorder.h. Reconstructed from the X360 assembly; the buffers are
// signal-data float arrays, indexed directly.
// ============================================================================

#include "SDKs/EATech/include/snd/EALayer3Reorder.h"

namespace Snd
{
    // 0x82B79468. The loop's end is formed from the pointer (0x82B79478 addi 0x900), eight blocks of four sub-bands; the
    // factor is -1.0f (0x820037C8), a real multiplication (fmuls).
    void FrequencyInversionX4(f32 (*samples)[18][4])
    {
        f32 (*const end)[18][4] = samples + 8;
        for (f32 (*block)[18][4] = samples; block < end; ++block)
        {
            (*block)[1][1] *= -1.0f;
            (*block)[1][3] *= -1.0f;
            (*block)[3][1] *= -1.0f;
            (*block)[3][3] *= -1.0f;
            (*block)[5][1] *= -1.0f;
            (*block)[5][3] *= -1.0f;
            (*block)[7][1] *= -1.0f;
            (*block)[7][3] *= -1.0f;
            (*block)[9][1] *= -1.0f;
            (*block)[9][3] *= -1.0f;
            (*block)[11][1] *= -1.0f;
            (*block)[11][3] *= -1.0f;
            (*block)[13][1] *= -1.0f;
            (*block)[13][3] *= -1.0f;
            (*block)[15][1] *= -1.0f;
            (*block)[15][3] *= -1.0f;
            (*block)[17][1] *= -1.0f;
            (*block)[17][3] *= -1.0f;
        }
    }

    // 0x82B8A9B0. One pass per time slot, eight groups of four sub-bands each (four loads, then four stores).
    void ReorderForFPolySynth(f32 (*source)[18][4], f32 (*dest)[32])
    {
        f32 (*const end)[32] = dest + 18;
        f32 (*src)[4] = source[0];
        for (f32 (*dst)[32] = dest; dst < end; ++src, ++dst)
        {
            {
                const f32 a = src[18 * 0][0];
                const f32 b = src[18 * 0][1];
                const f32 c = src[18 * 0][2];
                const f32 d = src[18 * 0][3];
                (*dst)[0] = a;
                (*dst)[1] = b;
                (*dst)[2] = c;
                (*dst)[3] = d;
            }
            {
                const f32 a = src[18 * 1][0];
                const f32 b = src[18 * 1][1];
                const f32 c = src[18 * 1][2];
                const f32 d = src[18 * 1][3];
                (*dst)[4] = a;
                (*dst)[5] = b;
                (*dst)[6] = c;
                (*dst)[7] = d;
            }
            {
                const f32 a = src[18 * 2][0];
                const f32 b = src[18 * 2][1];
                const f32 c = src[18 * 2][2];
                const f32 d = src[18 * 2][3];
                (*dst)[8] = a;
                (*dst)[9] = b;
                (*dst)[10] = c;
                (*dst)[11] = d;
            }
            {
                const f32 a = src[18 * 3][0];
                const f32 b = src[18 * 3][1];
                const f32 c = src[18 * 3][2];
                const f32 d = src[18 * 3][3];
                (*dst)[12] = a;
                (*dst)[13] = b;
                (*dst)[14] = c;
                (*dst)[15] = d;
            }
            {
                const f32 a = src[18 * 4][0];
                const f32 b = src[18 * 4][1];
                const f32 c = src[18 * 4][2];
                const f32 d = src[18 * 4][3];
                (*dst)[16] = a;
                (*dst)[17] = b;
                (*dst)[18] = c;
                (*dst)[19] = d;
            }
            {
                const f32 a = src[18 * 5][0];
                const f32 b = src[18 * 5][1];
                const f32 c = src[18 * 5][2];
                const f32 d = src[18 * 5][3];
                (*dst)[20] = a;
                (*dst)[21] = b;
                (*dst)[22] = c;
                (*dst)[23] = d;
            }
            {
                const f32 a = src[18 * 6][0];
                const f32 b = src[18 * 6][1];
                const f32 c = src[18 * 6][2];
                const f32 d = src[18 * 6][3];
                (*dst)[24] = a;
                (*dst)[25] = b;
                (*dst)[26] = c;
                (*dst)[27] = d;
            }
            {
                const f32 a = src[18 * 7][0];
                const f32 b = src[18 * 7][1];
                const f32 c = src[18 * 7][2];
                const f32 d = src[18 * 7][3];
                (*dst)[28] = a;
                (*dst)[29] = b;
                (*dst)[30] = c;
                (*dst)[31] = d;
            }
        }
    }

    // 0x82B89A28. One pass per line of a sub-band, eight groups of four sub-bands each (four loads, then four stores).
    void ReorderForVectoring(f32* source, f32 (*dest)[18][4])
    {
        f32* const end = source + 18;
        f32 (*dst)[4] = dest[0];
        for (f32* src = source; src < end; ++src, ++dst)
        {
            {
                const f32 a = src[0];
                const f32 b = src[18];
                const f32 c = src[36];
                const f32 d = src[54];
                dst[18 * 0][0] = a;
                dst[18 * 0][1] = b;
                dst[18 * 0][2] = c;
                dst[18 * 0][3] = d;
            }
            {
                const f32 a = src[72];
                const f32 b = src[90];
                const f32 c = src[108];
                const f32 d = src[126];
                dst[18 * 1][0] = a;
                dst[18 * 1][1] = b;
                dst[18 * 1][2] = c;
                dst[18 * 1][3] = d;
            }
            {
                const f32 a = src[144];
                const f32 b = src[162];
                const f32 c = src[180];
                const f32 d = src[198];
                dst[18 * 2][0] = a;
                dst[18 * 2][1] = b;
                dst[18 * 2][2] = c;
                dst[18 * 2][3] = d;
            }
            {
                const f32 a = src[216];
                const f32 b = src[234];
                const f32 c = src[252];
                const f32 d = src[270];
                dst[18 * 3][0] = a;
                dst[18 * 3][1] = b;
                dst[18 * 3][2] = c;
                dst[18 * 3][3] = d;
            }
            {
                const f32 a = src[288];
                const f32 b = src[306];
                const f32 c = src[324];
                const f32 d = src[342];
                dst[18 * 4][0] = a;
                dst[18 * 4][1] = b;
                dst[18 * 4][2] = c;
                dst[18 * 4][3] = d;
            }
            {
                const f32 a = src[360];
                const f32 b = src[378];
                const f32 c = src[396];
                const f32 d = src[414];
                dst[18 * 5][0] = a;
                dst[18 * 5][1] = b;
                dst[18 * 5][2] = c;
                dst[18 * 5][3] = d;
            }
            {
                const f32 a = src[432];
                const f32 b = src[450];
                const f32 c = src[468];
                const f32 d = src[486];
                dst[18 * 6][0] = a;
                dst[18 * 6][1] = b;
                dst[18 * 6][2] = c;
                dst[18 * 6][3] = d;
            }
            {
                const f32 a = src[504];
                const f32 b = src[522];
                const f32 c = src[540];
                const f32 d = src[558];
                dst[18 * 7][0] = a;
                dst[18 * 7][1] = b;
                dst[18 * 7][2] = c;
                dst[18 * 7][3] = d;
            }
        }
    }
} // namespace Snd
