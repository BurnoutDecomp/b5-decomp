// =====================================================================================
// rw::audio::core::Xas1Enc bodies -- the 'Xas1' (XAS1 block-ADPCM) stream encoder.
//
// EARenderWare "rwaudio". Reconstructed from the console image; its PowerPC asm is
// authoritative for every store, branch and rounding point. See Xas1Enc.h / Encoder.h.
//
// Floating-point notes, kept exact because the residuals are quantised from them:
//   * single precision throughout; the console contracts multiply-add expressions
//     to fused operations (one rounding) and every other product/sum as a plain f32 operation (the
//     closed-loop prediction here is two products and a sum, NOT fused);
//   * the float-to-int conversions truncate toward zero;
//   * the comparisons keep the console's NaN behaviour (a NaN error magnitude is negated
//     and then replaces the running maximum).
// =====================================================================================

#include "rw/audio/core/Xas1Enc.h"
#include "rw/audio/core/PlugIn.h" // System::Alloc

#include <cstring> // std::memcpy
#include <xtl.h>   // XMemCpy
#include <new>     // placement new (the v-table install over the System allocation)

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
enum
{
    KI_SUBBLOCK_SAMPLES = 32,
    KI_RESIDUALS = 30, // samples per sub-block after the two header samples
    KI_PREDICTORS = 4,
    KI_HEADER_BYTES = 4,
    KI_RESIDUAL_BYTES = 15
};

} // namespace

// ARTIST 0x82BA7D28. System::New2 allocates and constructs.
Encoder *Xas1Enc::CreateInstance(s32 iNumChannels, s32 iSampleRate, System *pSystem)
{
    Xas1Enc *pThis;
    pSystem->New2(&pThis, 0, 0, 16, 0);
    if (!pThis)
        goto abort;

    pThis->mAverageDataRate = static_cast<f32>(iNumChannels * iSampleRate) * 0.59375f /* 0x820580BC, 76 bytes per 128 samples */;
    pThis->mCbrRate = 4000;
    pThis->miBufferedSamples = 0;
    pThis->mVbrQuality = 0.0f;
    return pThis;

abort:
    return 0;
}

// -------------------------------------------------------------------------------------
// CustomInterleaveXAS -- the four 4-byte sub-block headers first (one XMemCpy each), then
// for each residual byte position i, that byte of sub-blocks 0, 1, 2, 3.
// -------------------------------------------------------------------------------------
void Xas1Enc::CustomInterleaveXAS(u8 *pSubBlocks, u8 *pOutput)
{
    const u8 *pHeaderSource = pSubBlocks;
    u8 *pHeaderDestination = pOutput;
    for (s32 header = 0; header < KI_SUBBLOCKS; ++header)
    {
        XMemCpy(pHeaderDestination, pHeaderSource, KI_HEADER_BYTES);
        pHeaderSource += KI_SUBBLOCK_BYTES;
        pHeaderDestination += KI_HEADER_BYTES;
    }

    const u8 *const pResiduals = pSubBlocks + KI_HEADER_BYTES;
    u8 *pDestination = pOutput + KI_HEADER_BYTES * KI_SUBBLOCKS;
    for (s32 byte = 0; byte < KI_RESIDUAL_BYTES; ++byte)
    {
        s32 subBlock = 0;
        const u8 *pSubBlock = pResiduals + byte;
        do
        {
            pDestination[subBlock] = *pSubBlock;
            pSubBlock += KI_SUBBLOCK_BYTES;
        } while (++subBlock < KI_SUBBLOCKS);
        pDestination += KI_SUBBLOCKS;
    }
}

// The four second-order predictors, {previous sample, sample before} pairs (0x8217F5E8).
const f32 Xas1Enc::sFilterPairs[4][2] = {
    { 0.0f, 0.0f },
    { -0.9375f, 0.0f },
    { -1.796875f, 0.8125f },
    { -1.53125f, 0.859375f },
};

// -------------------------------------------------------------------------------------
// EncodeBlock -- per channel, four 32-frame sub-blocks: take the sub-block's first two
// frames as its header samples, pick the predictor whose largest open-loop error over the
// remaining 30 frames is smallest (predictor 0 wins at once when its error is at most 7),
// derive the shift from that peak error, then quantise the scaled input against a
// closed-loop history seeded with the two header samples. The four 19-byte sub-blocks are
// assembled in a local block and reordered by CustomInterleaveXAS into the channel's 76
// output bytes. The selected predictor index is NOT reset between sub-blocks or channels.
// -------------------------------------------------------------------------------------
// The X360 audio debug data names src, dest, channels, smp1, dstarr, tempint, maxerror and encodedBlocks; the locals
// kept in registers have names of ours.
void Xas1Enc::EncodeBlock(f32 *src, u8 *dest, s32 channels)
{
    s32 predictor = 0;

    for (s32 chan = 0; chan < channels; ++chan)
    {
        u8 encodedBlocks[KI_SUBBLOCKS * KI_SUBBLOCK_BYTES];
        u8 *out = encodedBlocks;
        const f32 *in = src;

        for (s32 block = 0; block < KI_SUBBLOCKS; ++block)
        {
            f32 dstarr[KI_PREDICTORS][KI_RESIDUALS];
            f32 maxerror[KI_PREDICTORS];
            f32 minerror = 1.0e9f;

            // The two header samples: scaled, rounded to twelve bits, clamped from above only.
            s32 header0 = static_cast<s32>(in[chan] * 32767.0f + 8.0f) & ~0xF;
            in += channels;
            s32 header1 = static_cast<s32>(in[chan] * 32767.0f + 8.0f) & ~0xF;
            if (header0 > 0x7FF0)
                header0 = 0x7FF0;
            if (header1 > 0x7FF0)
                header1 = 0x7FF0;
            in += channels;

            for (s32 k = 0; k < KI_PREDICTORS; ++k)
            {
                s32 smp1 = header1;
                s32 smp2 = header0;
                maxerror[k] = 0.0f;
                for (s32 n = 0; n < KI_RESIDUALS; ++n)
                {
                    dstarr[k][n] = in[n * channels + chan] * 32767.0f;
                    f32 error = smp2 * sFilterPairs[k][1] + smp1 * sFilterPairs[k][0] + in[n * channels + chan] * 32767.0f;
                    if (!(error > 0.0f))
                        error = -error;
                    if (!(maxerror[k] >= error))
                        maxerror[k] = error;
                    smp2 = smp1;
                    smp1 = static_cast<s32>(in[n * channels + chan] * 32767.0f);
                }
                if (!(minerror <= maxerror[k]))
                {
                    minerror = maxerror[k];
                    predictor = k;
                }
                if (k == 0 && maxerror[0] <= 7.0f)
                {
                    predictor = 0;
                    break;
                }
            }
            in += KI_RESIDUALS * channels;

            // The peak error decides the shift: the leading positions free below bit 14, at most 12.
            s32 tempint = static_cast<s32>(maxerror[predictor]);
            if (tempint > 0x7FFF)
                tempint = 0x7FFF;
            if (tempint < -0x8000)
                tempint = -0x8000;

            s32 mask = 0x4000;
            s32 shift;
            for (shift = 0; shift < 12; ++shift)
            {
                if (((mask >> 3) + tempint) & mask)
                    break;
                mask >>= 1;
            }

            const s32 word0 = header0 | predictor;
            const s32 word1 = shift | header1;
            out[0] = static_cast<u8>(word0);
            out[1] = static_cast<u8>(word0 >> 8);
            out[2] = static_cast<u8>(word1);
            out[3] = static_cast<u8>(word1 >> 8);
            out += KI_HEADER_BYTES;

            f32 hist2 = static_cast<f32>(header0);
            f32 hist1 = static_cast<f32>(header1);
            for (s32 n = 0; n < KI_RESIDUALS; ++n)
            {
                // Both products are rounded before the sum (0x82BA777C..0x82BA778C, 0x82BA77F8).
                const f32 product1 = hist1 * sFilterPairs[predictor][0];
                const f32 product2 = hist2 * sFilterPairs[predictor][1];
                s32 code = (static_cast<s32>((1 << shift) * (product1 + product2 + dstarr[predictor][n])) + 0x800) & ~0xFFF;
                if (code > 0x7FFF)
                    code = 0x7FFF;
                if (code < -0x8000)
                    code = -0x8000;
                if (n & 1)
                {
                    *out |= (code >> 12) & 0xF;
                    ++out;
                }
                else
                {
                    *out = static_cast<u8>((code >> 8) & 0xF0);
                }
                const f32 predicted = product1 + product2;
                hist2 = hist1;
                hist1 = static_cast<f32>(code >> shift) - predicted;
            }
        }

        CustomInterleaveXAS(encodedBlocks, dest);
        dest += KI_BLOCK_BYTES;
    }
}

// -------------------------------------------------------------------------------------
// Encode -- top up a buffered partial block first (coding it when it reaches 128 frames),
// code every whole block straight from the input, and buffer the remainder. Returns the
// frames coded by this call (a frame left in the buffer is counted when its block is coded).
// -------------------------------------------------------------------------------------
s32 Xas1Enc::Encode(f32 *pafInput, u8 *pOutput, s32 iNumSamples, s32 *piBytesWritten,
                    void * /*pSeekData*/, s32 *piAuxOut)
{
    s32 liCoded = 0;
    *piBytesWritten = 0;
    if (piAuxOut)
        *piAuxOut = 0;

    if (miBufferedSamples != 0)
    {
        s32 liTake = KI_BLOCK_SAMPLES - miBufferedSamples;
        if (iNumSamples < liTake)
            liTake = iNumSamples;
        std::memcpy(mafBuffer + mNumChannels * miBufferedSamples, pafInput,
                    4 * mNumChannels * liTake);
        iNumSamples -= liTake;
        miBufferedSamples += liTake;
        pafInput += mNumChannels * liTake;

        if (miBufferedSamples == KI_BLOCK_SAMPLES)
        {
            EncodeBlock(mafBuffer, pOutput, mNumChannels);
            liCoded = KI_BLOCK_SAMPLES;
            const s32 liBytes = KI_BLOCK_BYTES * mNumChannels;
            *piBytesWritten += liBytes;
            pOutput += liBytes;
            miBufferedSamples = 0;
        }
    }

    s32 liBlocks = iNumSamples / KI_BLOCK_SAMPLES;
    if (liBlocks > 0)
    {
        iNumSamples -= liBlocks * KI_BLOCK_SAMPLES;
        liCoded += liBlocks * KI_BLOCK_SAMPLES;
        do
        {
            EncodeBlock(pafInput, pOutput, mNumChannels);
            const s32 liBytes = KI_BLOCK_BYTES * mNumChannels;
            pOutput += liBytes;
            pafInput += KI_BLOCK_SAMPLES * mNumChannels;
            *piBytesWritten += liBytes;
        } while (--liBlocks);
    }

    if (iNumSamples != 0)
    {
        miBufferedSamples = iNumSamples;
        std::memcpy(mafBuffer, pafInput, 4 * mNumChannels * iNumSamples);
    }
    return liCoded;
}

// -------------------------------------------------------------------------------------
// Flush -- when a partial block is buffered, repeat its last frame to fill the block, code
// it, report its bytes and return the frames that were buffered; otherwise report 0 bytes
// and return 0.
// -------------------------------------------------------------------------------------
s32 Xas1Enc::Flush(u8 *pOutput, s32 *piBytesWritten, void * /*pSeekData*/, s32 *piAuxOut)
{
    if (piAuxOut)
        *piAuxOut = 0;

    const s32 liBuffered = miBufferedSamples;
    // ARTIST validates the saved buffered count and the pending block bound
    // before copying the last complete frame to the remaining frame slots.
    if (liBuffered > 0 && miBufferedSamples < KI_BLOCK_SAMPLES)
    {
        f32* lpBuffer = mafBuffer;
        f32* lpLast = lpBuffer + ((liBuffered - 1) * mNumChannels);
        f32* lpFill = lpLast + mNumChannels;
        s32 liPad = KI_BLOCK_SAMPLES - liBuffered;
        do
        {
            for (s32 c = 0; c < mNumChannels; ++c)
                *lpFill++ = lpLast[c];
        } while (--liPad);

        EncodeBlock(lpBuffer, pOutput, mNumChannels);
        miBufferedSamples = 0;
        *piBytesWritten = KI_BLOCK_BYTES * mNumChannels;
        return liBuffered;
    }

    *piBytesWritten = 0;
    return 0;
}

} // namespace core
} // namespace audio
} // namespace rw
