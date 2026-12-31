#pragma once

// =====================================================================================
// The library's two sample-by-sample products. Names, parameters, their __restrict and the common header come
// from the X360 audio debug data (inline functions of 132 and 148 bytes, the lengths of these bodies compiled
// alone). The bodies are read from ARTIST's expansions, 0x82B97570 (GainFader::Process), 0x82B67058 and
// 0x82B6710C (CompressorLimiter1::Process): 16 samples a round, the round's addresses first, which is what puts
// the stepped pointer on the third vector. The debug data has both as public functions, and only __forceinline
// expands a public one of this size here. The vector pointers' names are ours.
// =====================================================================================

#include "types.hpp" // f32

#include <xtl.h>
#include <xboxmath.h>

namespace rw
{
namespace audio
{
namespace core
{

__forceinline void VectorProductInPlace(f32 *__restrict pSrc1Dst, f32 *__restrict pSrc2, int numSamples)
{
    int i = 0;
    do
    {
        __vector4 *pSrc1DstVector0 = reinterpret_cast<__vector4 *>(&pSrc1Dst[i]);
        __vector4 *pSrc1DstVector1 = reinterpret_cast<__vector4 *>(&pSrc1Dst[i + 4]);
        __vector4 *pSrc1DstVector2 = reinterpret_cast<__vector4 *>(&pSrc1Dst[i + 8]);
        __vector4 *pSrc1DstVector3 = reinterpret_cast<__vector4 *>(&pSrc1Dst[i + 12]);

        const __vector4 *pSrc2Vector0 = reinterpret_cast<const __vector4 *>(&pSrc2[i]);
        const __vector4 *pSrc2Vector1 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 4]);
        const __vector4 *pSrc2Vector2 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 8]);
        const __vector4 *pSrc2Vector3 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 12]);

        *pSrc1DstVector0 = __vmulfp(*pSrc2Vector0, *pSrc1DstVector0);
        *pSrc1DstVector1 = __vmulfp(*pSrc2Vector1, *pSrc1DstVector1);
        *pSrc1DstVector2 = __vmulfp(*pSrc2Vector2, *pSrc1DstVector2);
        *pSrc1DstVector3 = __vmulfp(*pSrc2Vector3, *pSrc1DstVector3);

        i += 16;
    } while (i < numSamples);
}

__forceinline void VectorProduct(f32 *__restrict pDst, f32 *__restrict pSrc1, f32 *__restrict pSrc2, int numSamples)
{
    int i = 0;
    do
    {
        __vector4 *pDstVector0 = reinterpret_cast<__vector4 *>(&pDst[i]);
        __vector4 *pDstVector1 = reinterpret_cast<__vector4 *>(&pDst[i + 4]);
        __vector4 *pDstVector2 = reinterpret_cast<__vector4 *>(&pDst[i + 8]);
        __vector4 *pDstVector3 = reinterpret_cast<__vector4 *>(&pDst[i + 12]);

        const __vector4 *pSrc1Vector0 = reinterpret_cast<const __vector4 *>(&pSrc1[i]);
        const __vector4 *pSrc1Vector1 = reinterpret_cast<const __vector4 *>(&pSrc1[i + 4]);
        const __vector4 *pSrc1Vector2 = reinterpret_cast<const __vector4 *>(&pSrc1[i + 8]);
        const __vector4 *pSrc1Vector3 = reinterpret_cast<const __vector4 *>(&pSrc1[i + 12]);

        const __vector4 *pSrc2Vector0 = reinterpret_cast<const __vector4 *>(&pSrc2[i]);
        const __vector4 *pSrc2Vector1 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 4]);
        const __vector4 *pSrc2Vector2 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 8]);
        const __vector4 *pSrc2Vector3 = reinterpret_cast<const __vector4 *>(&pSrc2[i + 12]);

        *pDstVector0 = __vmulfp(*pSrc1Vector0, *pSrc2Vector0);
        *pDstVector1 = __vmulfp(*pSrc1Vector1, *pSrc2Vector1);
        *pDstVector2 = __vmulfp(*pSrc1Vector2, *pSrc2Vector2);
        *pDstVector3 = __vmulfp(*pSrc1Vector3, *pSrc2Vector3);

        i += 16;
    } while (i < numSamples);
}

} // namespace core
} // namespace audio
} // namespace rw
