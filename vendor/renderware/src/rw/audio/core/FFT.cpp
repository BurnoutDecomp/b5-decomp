#include "rw/audio/core/FastFirEngine.h"
#include "rw/audio/core/PlugIn.h"
#include <cmath>
#include <cstddef>

namespace rw { namespace audio { namespace core
{
    // This six-word record precedes the cosine, sine and bit-reversal tables.
    struct FFTState
    {
        s32 miSizeLog2;
        s32 miTwiddleCount;
        s32 miTransformSize;
        s32 muCosOffset;
        s32 muSinOffset;
        s32 muPermutationOffset;
    };

    CGS_STATIC_ASSERT(sizeof(FFTState) == 0x18, "ARTIST FFT context header");
    CGS_STATIC_ASSERT(sizeof(DataDescriptor) == 8, "ARTIST FFT data descriptor");
    CGS_STATIC_ASSERT(offsetof(DataDescriptor, pData) == 0, "ARTIST FFT data pointer");
    CGS_STATIC_ASSERT(offsetof(DataDescriptor, size) == 4, "ARTIST FFT allocation size");
    CGS_STATIC_ASSERT(sizeof(FastFirEngine) == 0x8C, "ARTIST FFT engine size");
    CGS_STATIC_ASSERT(offsetof(FastFirEngine, mFFTInstance) == 0x6C, "ARTIST FFT allocation owner");
    CGS_STATIC_ASSERT(offsetof(FastFirEngine, miInputChannels) == 0x74, "ARTIST FFT allocation end");

    // ARTIST 0x82B6D550
    s32 FFT_Alloc(s32 sizeLog2, bool isComplex, DataDescriptor* allocation)
    {
        if (!isComplex)
            --sizeLog2;

        const int length = 1 << sizeLog2;
        const int tableLength = (static_cast<u32>(length) >> 1) + 1;
        const u32 bytes = (length + 2 * tableLength + 2) * sizeof(f32) + sizeof(FFTState);

        FFTState* state = static_cast<FFTState*>(
            System::GetInstance()->mpAllocator->Alloc(bytes, "FFT instance", 1, 128, 0));
        if (!state)
        {
            allocation->size = 0;
            allocation->pData = 0;
            return -1;
        }
        state->miSizeLog2 = sizeLog2;
        state->miTwiddleCount = tableLength;
        state->miTransformSize = length;
        int offset = sizeof(FFTState);
        const s32 tableBytes = tableLength * static_cast<s32>(sizeof(f32));
        state->muCosOffset = offset;
        offset += tableBytes;
        state->muSinOffset = offset;
        offset += tableBytes;
        state->muPermutationOffset = offset;
        allocation->size = bytes;
        allocation->pData = state;
        return 0;
    }

    // ARTIST 0x82B68888
    s32 FFT_Init(void* pInstance)
    {
        FFTState* pState = static_cast<FFTState*>(pInstance);
        const s32 log2Size = pState->miSizeLog2;
        const s32 tableLength = pState->miTwiddleCount;
        const s32 size = pState->miTransformSize;
        f32* pCos = reinterpret_cast<f32*>(static_cast<u8*>(pInstance) + pState->muCosOffset);
        f32* pSin = reinterpret_cast<f32*>(static_cast<u8*>(pInstance) + pState->muSinOffset);
        u32* pBitReverse = reinterpret_cast<u32*>(static_cast<u8*>(pInstance) + pState->muPermutationOffset);

        for (s32 i = 0; i < tableLength; ++i)
        {
            pCos[i] = cosf((i * 3.14159265f) / size); // 0x8214AED4
            pSin[i] = sinf((i * 3.14159265f) / size); // 0x8214AED4
        }

        for (s32 i = 0; i < size; ++i)
        {
            u32 bits = i;
            pBitReverse[i] = 0;
            for (s32 j = 0; j < log2Size; ++j)
            {
                pBitReverse[i] <<= 1;
                pBitReverse[i] |= bits & 1;
                bits >>= 1;
            }
        }
        pBitReverse[size] = size;
        pBitReverse[size + 1] = size + 1;
        return 0;
    }

    // The instance as the transforms use it: the header with its table offsets turned into pointers.
    struct FFTInstance
    {
        s32 nOrder;
        s32 tableLength;
        s32 nLength;
        f32* pCosTable;
        f32* pSinTable;
        s32* pBitRevTable;

        FFTInstance(void* pInstance)
        {
            const FFTState* pHeader = static_cast<const FFTState*>(pInstance);
            nOrder = pHeader->miSizeLog2;
            tableLength = pHeader->miTwiddleCount;
            nLength = pHeader->miTransformSize;
            pCosTable = reinterpret_cast<f32*>(static_cast<u8*>(pInstance) + pHeader->muCosOffset);
            pSinTable = reinterpret_cast<f32*>(static_cast<u8*>(pInstance) + pHeader->muSinOffset);
            pBitRevTable = reinterpret_cast<s32*>(static_cast<u8*>(pInstance) + pHeader->muPermutationOffset);
        }
    };

    #define K_DIAGONAL 0.70710678f

    // ARTIST 0x82B689C8. In place, decimation in time: bit reversal, the first three radix-2 passes written
    // out, then the general passes, four symmetric butterflies per twiddle.
    void FFT_ForwardComplex(void* pInstance, f32* pData)
    {
        FFTInstance f(pInstance);
        f32 fSin, fCos;
        f32 fLowReal, fLowImag, fHighReal, fHighImag, fTempReal, fTempImag;
        s32 i;
        s32 nLength = 1 << f.nOrder;

        for (i = 0; i < nLength; ++i)
        {
            if (i < f.pBitRevTable[i])
            {
                const s32 nOther = f.pBitRevTable[i];
                fLowReal = pData[2 * i];
                fLowImag = pData[2 * i + 1];
                pData[2 * i] = pData[2 * nOther];
                pData[2 * i + 1] = pData[2 * nOther + 1];
                pData[2 * nOther] = fLowReal;
                pData[2 * nOther + 1] = fLowImag;
            }
        }

        for (i = 0; i < 2 * nLength; i += 4)
        {
            fLowReal = pData[i];
            fLowImag = pData[i + 1];
            fHighReal = pData[i + 2];
            fHighImag = pData[i + 2 + 1];
            pData[i] = fLowReal + fHighReal;
            pData[i + 1] = fLowImag + fHighImag;
            pData[i + 2] = fLowReal - fHighReal;
            pData[i + 2 + 1] = fLowImag - fHighImag;
        }

        for (i = 0; i < 2 * nLength; i += 8)
        {
            fLowReal = pData[i];
            fLowImag = pData[i + 1];
            fHighReal = pData[i + 4];
            fHighImag = pData[i + 4 + 1];
            pData[i] = fLowReal + fHighReal;
            pData[i + 1] = fLowImag + fHighImag;
            pData[i + 4] = fLowReal - fHighReal;
            pData[i + 4 + 1] = fLowImag - fHighImag;

            fLowReal = pData[i + 2];
            fLowImag = pData[i + 2 + 1];
            fHighReal = pData[i + 6];
            fHighImag = pData[i + 6 + 1];
            pData[i + 2] = fLowReal + fHighImag;
            pData[i + 2 + 1] = fLowImag - fHighReal;
            pData[i + 6] = fLowReal - fHighImag;
            pData[i + 6 + 1] = fLowImag + fHighReal;
        }

        for (i = 0; i < 2 * nLength; i += 16)
        {
            fLowReal = pData[i];
            fLowImag = pData[i + 1];
            fHighReal = pData[i + 8];
            fHighImag = pData[i + 8 + 1];
            pData[i] = fLowReal + fHighReal;
            pData[i + 1] = fLowImag + fHighImag;
            pData[i + 8] = fLowReal - fHighReal;
            pData[i + 8 + 1] = fLowImag - fHighImag;

            fLowReal = pData[i + 4];
            fLowImag = pData[i + 4 + 1];
            fHighReal = pData[i + 12];
            fHighImag = pData[i + 12 + 1];
            pData[i + 4] = fLowReal + fHighImag;
            pData[i + 4 + 1] = fLowImag - fHighReal;
            pData[i + 12] = fLowReal - fHighImag;
            pData[i + 12 + 1] = fLowImag + fHighReal;

            fLowReal = pData[i + 2];
            fLowImag = pData[i + 2 + 1];
            fTempReal = pData[i + 10] * K_DIAGONAL;
            fTempImag = pData[i + 10 + 1] * K_DIAGONAL;
            fHighReal = fTempReal + fTempImag;
            fHighImag = fTempReal - fTempImag;
            pData[i + 2] = fLowReal + fHighReal;
            pData[i + 2 + 1] = fLowImag - fHighImag;
            pData[i + 10] = fLowReal - fHighReal;
            pData[i + 10 + 1] = fLowImag + fHighImag;

            fLowReal = pData[i + 6];
            fLowImag = pData[i + 6 + 1];
            fTempReal = pData[i + 14] * K_DIAGONAL;
            fTempImag = pData[i + 14 + 1] * K_DIAGONAL;
            fHighReal = fTempReal - fTempImag;
            fHighImag = fTempReal + fTempImag;
            pData[i + 6] = fLowReal - fHighReal;
            pData[i + 6 + 1] = fLowImag - fHighImag;
            pData[i + 14] = fLowReal + fHighReal;
            pData[i + 14 + 1] = fLowImag + fHighImag;
        }

        // The general passes. One offset variable is set for every butterfly and both halves of the data are read
        // through it: the X360 audio debug data's line table has one line for each such assignment and one for each
        // load and store (0x82B68CE0 .. 0x82B68F40). The variable's name is ours.
        s32 nGroups = nLength >> 4;
        s32 nSpan = 16;
        for (s32 nStage = 0; nStage < f.nOrder - 3; ++nStage)
        {
            s32 nStart = 0;
            for (s32 nGroup = 0; nGroup < nGroups; ++nGroup)
            {
                s32 nOffset;
                const s32 nPartner = nStart + nSpan;

                fLowReal = pData[nStart];
                fLowImag = pData[nStart + 1];
                fHighReal = pData[nPartner];
                fHighImag = pData[nPartner + 1];

                pData[nStart] = fLowReal + fHighReal;
                pData[nStart + 1] = fLowImag + fHighImag;
                pData[nPartner] = fLowReal - fHighReal;
                pData[nPartner + 1] = fLowImag - fHighImag;

                nOffset = nSpan >> 1;
                fLowReal = pData[nStart + nOffset];
                fLowImag = pData[nStart + nOffset + 1];
                fHighReal = pData[nPartner + nOffset];
                fHighImag = pData[nPartner + nOffset + 1];

                pData[nStart + nOffset] = fLowReal + fHighImag;
                pData[nStart + nOffset + 1] = fLowImag - fHighReal;
                pData[nPartner + nOffset] = fLowReal - fHighImag;
                pData[nPartner + nOffset + 1] = fLowImag + fHighReal;

                nOffset = nSpan >> 2;
                fLowReal = pData[nStart + nOffset];
                fLowImag = pData[nStart + nOffset + 1];
                fTempReal = pData[nPartner + nOffset] * K_DIAGONAL;
                fTempImag = pData[nPartner + nOffset + 1] * K_DIAGONAL;
                fHighReal = fTempReal + fTempImag;
                fHighImag = fTempReal - fTempImag;

                pData[nStart + nOffset] = fLowReal + fHighReal;
                pData[nStart + nOffset + 1] = fLowImag - fHighImag;
                pData[nPartner + nOffset] = fLowReal - fHighReal;
                pData[nPartner + nOffset + 1] = fLowImag + fHighImag;

                nOffset = (nSpan >> 1) + (nSpan >> 2);
                fLowReal = pData[nStart + nOffset];
                fLowImag = pData[nStart + nOffset + 1];
                fTempReal = pData[nPartner + nOffset] * K_DIAGONAL;
                fTempImag = pData[nPartner + nOffset + 1] * K_DIAGONAL;
                fHighReal = fTempReal - fTempImag;
                fHighImag = fTempReal + fTempImag;

                pData[nStart + nOffset] = fLowReal - fHighReal;
                pData[nStart + nOffset + 1] = fLowImag - fHighImag;
                pData[nPartner + nOffset] = fLowReal + fHighReal;
                pData[nPartner + nOffset + 1] = fLowImag + fHighImag;

                for (s32 k = 2; k < (nSpan >> 2); k += 2)
                {
                    fCos = f.pCosTable[k * nGroups];
                    fSin = f.pSinTable[k * nGroups];

                    nOffset = k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = pData[nPartner + nOffset + 1] * fSin + pData[nPartner + nOffset] * fCos;
                    fHighImag = pData[nPartner + nOffset + 1] * fCos - pData[nPartner + nOffset] * fSin;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                    nOffset = nSpan - k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = pData[nPartner + nOffset + 1] * fSin - pData[nPartner + nOffset] * fCos;
                    fHighImag = -(pData[nPartner + nOffset + 1] * fCos) - pData[nPartner + nOffset] * fSin;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                    nOffset = (nSpan >> 1) - k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = pData[nPartner + nOffset] * fSin + pData[nPartner + nOffset + 1] * fCos;
                    fHighImag = pData[nPartner + nOffset + 1] * fSin - pData[nPartner + nOffset] * fCos;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                    nOffset = (nSpan >> 1) + k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = pData[nPartner + nOffset + 1] * fCos - pData[nPartner + nOffset] * fSin;
                    fHighImag = -(pData[nPartner + nOffset + 1] * fSin) - pData[nPartner + nOffset] * fCos;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;
                }
                nStart += nSpan * 2;
            }
            nSpan *= 2;
            nGroups >>= 1;
        }
    }

    // ARTIST 0x82B69098. The first pass also scales by 1 / length. The tables are held in locals as in the two
    // real transforms: with them the last butterfly multiplies the sine by the data (0x82B6960C, 0x82B69614).
    void FFT_InverseComplex(void* pInstance, f32* pData)
    {
        FFTInstance f(pInstance);
        const f32* cosine = f.pCosTable;
        const f32* sine = f.pSinTable;
        f32 fSin, fCos;
        f32 fLowReal, fLowImag, fHighReal, fHighImag, fTempReal, fTempImag;
        s32 i;
        s32 nLength = 1 << f.nOrder;
        const f32 fScale = 1.0f / static_cast<f32>(nLength);

        for (i = 0; i < nLength; ++i)
        {
            if (i < f.pBitRevTable[i])
            {
                const s32 nOther = f.pBitRevTable[i];
                fLowReal = pData[2 * i];
                fLowImag = pData[2 * i + 1];
                pData[2 * i] = pData[2 * nOther];
                pData[2 * i + 1] = pData[2 * nOther + 1];
                pData[2 * nOther] = fLowReal;
                pData[2 * nOther + 1] = fLowImag;
            }
        }

        for (i = 0; i < 2 * nLength; i += 4)
        {
            fLowReal = pData[i];
            fLowImag = pData[i + 1];
            fHighReal = pData[i + 2];
            fHighImag = pData[i + 3];
            pData[i] = (fLowReal + fHighReal) * fScale;
            pData[i + 1] = (fLowImag + fHighImag) * fScale;
            pData[i + 2] = (fLowReal - fHighReal) * fScale;
            pData[i + 3] = (fLowImag - fHighImag) * fScale;
        }

        for (i = 0; i < 2 * nLength; i += 8)
        {
            fLowReal = pData[i];
            fLowImag = pData[i + 1];
            fHighReal = pData[i + 4];
            fHighImag = pData[i + 4 + 1];
            pData[i] = fLowReal + fHighReal;
            pData[i + 1] = fLowImag + fHighImag;
            pData[i + 4] = fLowReal - fHighReal;
            pData[i + 4 + 1] = fLowImag - fHighImag;

            fLowReal = pData[i + 2];
            fLowImag = pData[i + 2 + 1];
            fHighReal = pData[i + 6];
            fHighImag = pData[i + 6 + 1];
            pData[i + 2] = fLowReal - fHighImag;
            pData[i + 2 + 1] = fLowImag + fHighReal;
            pData[i + 6] = fLowReal + fHighImag;
            pData[i + 6 + 1] = fLowImag - fHighReal;
        }

        for (i = 0; i < 2 * nLength; i += 16)
        {
            fLowReal = pData[i];
            fLowImag = pData[i + 1];
            fHighReal = pData[i + 8];
            fHighImag = pData[i + 8 + 1];
            pData[i] = fLowReal + fHighReal;
            pData[i + 1] = fLowImag + fHighImag;
            pData[i + 8] = fLowReal - fHighReal;
            pData[i + 8 + 1] = fLowImag - fHighImag;

            fLowReal = pData[i + 4];
            fLowImag = pData[i + 4 + 1];
            fHighReal = pData[i + 12];
            fHighImag = pData[i + 12 + 1];
            pData[i + 4] = fLowReal - fHighImag;
            pData[i + 4 + 1] = fLowImag + fHighReal;
            pData[i + 12] = fLowReal + fHighImag;
            pData[i + 12 + 1] = fLowImag - fHighReal;

            fLowReal = pData[i + 2];
            fLowImag = pData[i + 2 + 1];
            fTempReal = pData[i + 10] * K_DIAGONAL;
            fTempImag = pData[i + 10 + 1] * K_DIAGONAL;
            fHighReal = fTempReal - fTempImag;
            fHighImag = fTempReal + fTempImag;
            pData[i + 2] = fLowReal + fHighReal;
            pData[i + 2 + 1] = fLowImag + fHighImag;
            pData[i + 10] = fLowReal - fHighReal;
            pData[i + 10 + 1] = fLowImag - fHighImag;

            fLowReal = pData[i + 6];
            fLowImag = pData[i + 6 + 1];
            fTempReal = pData[i + 14] * K_DIAGONAL;
            fTempImag = pData[i + 14 + 1] * K_DIAGONAL;
            fHighReal = fTempReal + fTempImag;
            fHighImag = fTempReal - fTempImag;
            pData[i + 6] = fLowReal - fHighReal;
            pData[i + 6 + 1] = fLowImag + fHighImag;
            pData[i + 14] = fLowReal + fHighReal;
            pData[i + 14 + 1] = fLowImag - fHighImag;
        }

        // The general passes, written as in the forward transform.
        s32 nGroups = nLength >> 4;
        s32 nSpan = 16;
        for (s32 nStage = 0; nStage < f.nOrder - 3; ++nStage)
        {
            s32 nStart = 0;
            for (s32 nGroup = 0; nGroup < nGroups; ++nGroup)
            {
                s32 nOffset;
                const s32 nPartner = nStart + nSpan;

                fLowReal = pData[nStart];
                fLowImag = pData[nStart + 1];
                fHighReal = pData[nPartner];
                fHighImag = pData[nPartner + 1];

                pData[nStart] = fLowReal + fHighReal;
                pData[nStart + 1] = fLowImag + fHighImag;
                pData[nPartner] = fLowReal - fHighReal;
                pData[nPartner + 1] = fLowImag - fHighImag;

                nOffset = nSpan >> 1;
                fLowReal = pData[nStart + nOffset];
                fLowImag = pData[nStart + nOffset + 1];
                fHighReal = pData[nPartner + nOffset];
                fHighImag = pData[nPartner + nOffset + 1];

                pData[nStart + nOffset] = fLowReal - fHighImag;
                pData[nStart + nOffset + 1] = fLowImag + fHighReal;
                pData[nPartner + nOffset] = fLowReal + fHighImag;
                pData[nPartner + nOffset + 1] = fLowImag - fHighReal;

                nOffset = nSpan >> 2;
                fLowReal = pData[nStart + nOffset];
                fLowImag = pData[nStart + nOffset + 1];
                fTempReal = pData[nPartner + nOffset] * K_DIAGONAL;
                fTempImag = pData[nPartner + nOffset + 1] * K_DIAGONAL;
                fHighReal = fTempReal - fTempImag;
                fHighImag = fTempReal + fTempImag;

                pData[nStart + nOffset] = fLowReal + fHighReal;
                pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                pData[nPartner + nOffset] = fLowReal - fHighReal;
                pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                nOffset = (nSpan >> 1) + (nSpan >> 2);
                fLowReal = pData[nStart + nOffset];
                fLowImag = pData[nStart + nOffset + 1];
                fTempReal = pData[nPartner + nOffset] * K_DIAGONAL;
                fTempImag = pData[nPartner + nOffset + 1] * K_DIAGONAL;
                fHighReal = fTempReal + fTempImag;
                fHighImag = fTempReal - fTempImag;

                pData[nStart + nOffset] = fLowReal - fHighReal;
                pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                pData[nPartner + nOffset] = fLowReal + fHighReal;
                pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                for (s32 k = 2; k < (nSpan >> 2); k += 2)
                {
                    fCos = cosine[k * nGroups];
                    fSin = sine[k * nGroups];

                    nOffset = k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = pData[nPartner + nOffset] * fCos - pData[nPartner + nOffset + 1] * fSin;
                    fHighImag = pData[nPartner + nOffset + 1] * fCos + pData[nPartner + nOffset] * fSin;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                    nOffset = nSpan - k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = -(pData[nPartner + nOffset] * fCos) - pData[nPartner + nOffset + 1] * fSin;
                    fHighImag = pData[nPartner + nOffset] * fSin - pData[nPartner + nOffset + 1] * fCos;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                    nOffset = (nSpan >> 1) - k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = pData[nPartner + nOffset] * fSin - pData[nPartner + nOffset + 1] * fCos;
                    fHighImag = pData[nPartner + nOffset + 1] * fSin + pData[nPartner + nOffset] * fCos;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;

                    nOffset = (nSpan >> 1) + k;
                    fLowReal = pData[nStart + nOffset];
                    fLowImag = pData[nStart + nOffset + 1];
                    fHighReal = -(pData[nPartner + nOffset] * fSin) - pData[nPartner + nOffset + 1] * fCos;
                    fHighImag = pData[nPartner + nOffset] * fCos - pData[nPartner + nOffset + 1] * fSin;

                    pData[nStart + nOffset] = fLowReal + fHighReal;
                    pData[nStart + nOffset + 1] = fLowImag + fHighImag;
                    pData[nPartner + nOffset] = fLowReal - fHighReal;
                    pData[nPartner + nOffset + 1] = fLowImag - fHighImag;
                }
                nStart += nSpan * 2;
            }
            nSpan *= 2;
            nGroups >>= 1;
        }
    }

    // ARTIST 0x82B68F98. The packed real transform includes a complex endpoint
    // at float index 2 * count. Copy it before recombining inward through the center.
    void FFT_ForwardReal(void* pInstance, f32* pData)
    {
        FFTInstance f(pInstance);
        const s32 log2Size = f.nOrder;
        const f32* cosine = f.pCosTable;
        const f32* sine = f.pSinTable;
        FFT_ForwardComplex(pInstance, pData);

        const s32 size = 1 << (log2Size + 1);
        pData[size] = pData[0];
        pData[size + 1] = pData[1];
        for (s32 i = 0, j = 0; i <= (size >> 1); i += 2, ++j)
        {
            const f32 sumReal = pData[i] + pData[size - i];
            const f32 deltaReal = pData[i] - pData[size - i];
            const f32 sumImag = pData[i + 1] + pData[size - i + 1];
            const f32 deltaImag = pData[i + 1] - pData[size - i + 1];
            const f32 cosineTerm = cosine[j];
            const f32 sineTerm = sine[j];
            const f32 sineReal = sineTerm * deltaReal;
            const f32 cosineReal = cosineTerm * deltaReal;
            const f32 sineImag = sineTerm * sumImag;
            const f32 cosineImag = cosineTerm * sumImag;
            pData[i] = ((sumReal - sineReal) + cosineImag) * 0.5f;
            pData[i + 1] = ((deltaImag - cosineReal) - sineImag) * 0.5f;
            pData[size - i] = ((sineReal + sumReal) - cosineImag) * 0.5f;
            pData[size - i + 1] = ((-deltaImag - cosineReal) - sineImag) * 0.5f;
        }
    }

    // ARTIST 0x82B69698. Recombine the same endpoint-inclusive spectrum before
    // the complex inverse. The complex first pass supplies the normalization.
    void FFT_InverseReal(void* pInstance, f32* pData)
    {
        FFTInstance f(pInstance);
        const s32 log2Size = f.nOrder;
        const f32* cosine = f.pCosTable;
        const f32* sine = f.pSinTable;
        const s32 size = 1 << (log2Size + 1);
        for (s32 i = 0; i <= (size >> 1); i += 2)
        {
            const f32 sumReal = pData[i] + pData[size - i];
            const f32 deltaReal = pData[i] - pData[size - i];
            const f32 sumImag = pData[i + 1] + pData[size - i + 1];
            const f32 deltaImag = pData[i + 1] - pData[size - i + 1];
            const f32 cosineTerm = cosine[i >> 1];
            const f32 sineTerm = sine[i >> 1];
            const f32 cosineReal = cosineTerm * deltaReal;
            const f32 sineReal = sineTerm * deltaReal;
            const f32 cosineImag = cosineTerm * sumImag;
            const f32 sineImag = sineTerm * sumImag;
            pData[i + 1] = (cosineReal + deltaImag) - sineImag;
            pData[i] = (sumReal - sineReal) - cosineImag;
            pData[size - i] = (cosineImag + sineReal) + sumReal;
            pData[size - i + 1] = (cosineReal - deltaImag) - sineImag;
        }
        FFT_InverseComplex(pInstance, pData);
    }

    // ARTIST 0x82B6D618
    s32 FFT_Free(DataDescriptor* pAllocation)
    {
        System::GetInstance()->mpAllocator->Free(pAllocation->pData, 0);
        pAllocation->pData = 0;
        pAllocation->size = 0;
        return 0;
    }
} } }
