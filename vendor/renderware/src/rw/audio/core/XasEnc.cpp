// =====================================================================================
// rw::audio::core::XasEnc bodies -- the 'Xas0' (XAS0 block-ADPCM) stream encoder.
//
// EARenderWare "rwaudio". Reconstructed from the console image; its PowerPC asm is
// authoritative for every store, branch and rounding point. See XasEnc.h / Encoder.h.
//
// Floating-point notes, kept exact because the residuals are quantised from them:
//   * single precision throughout; the console contracts multiply-add expressions
//     to fused operations (one rounding) and every other product/sum as a plain f32 operation;
//   * the float-to-int conversions truncate toward zero;
//   * the comparisons keep the console's NaN behaviour (a NaN error magnitude is negated
//     and then replaces the running maximum).
// =====================================================================================

#include "rw/audio/core/XasEnc.h"
#include "rw/audio/core/PlugIn.h" // System::Alloc

#include <cstring> // std::memcpy
#include <new>     // placement new (the v-table install over the System allocation)

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
// The four second-order predictors, {c0 (previous sample), c1 (sample before)} pairs, as
// stored in the image's rodata.
const f32 KAF_PREDICTOR[4][2] = {
    { 0.0f, 0.0f },
    { -0.9375f, 0.0f },
    { -1.796875f, 0.8125f },
    { -1.53125f, 0.859375f },
};

enum
{
    KI_RESIDUALS = 30, // samples per block after the two header samples
    KI_PREDICTORS = 4
};

} // namespace

// -------------------------------------------------------------------------------------
// CreateInstance -- pSystem->Alloc(size, no name, align 16), then on success install
// the v-table and seed +0x20 / +0x08 / +0x0C / +0x04 in the console's store order. The
// console asks for its own sizeof (0x324); the host asks for the host sizeof.
// -------------------------------------------------------------------------------------
XasEnc *XasEnc::CreateInstance(s32 iNumChannels, s32 iSampleRate, System *pSystem)
{
    XasEnc *pThis;
    pSystem->New2(&pThis, 0, 0, 16, 0);
    if (!pThis)
        goto abort;

    pThis->mAverageDataRate = static_cast<f32>(iNumChannels * iSampleRate) * 0.59375f /* 0x820580BC, 19 bytes per 32 samples */;
    pThis->mCbrRate = 4000;
    pThis->miBufferedSamples = 0;
    pThis->mVbrQuality = 0.0f;
    return pThis;

abort:   // the form and the label of Xas1Enc::CreateInstance
    return 0;
}

// The four second-order predictors, {previous sample, sample before} pairs (0x8217F5C8).
const f32 XasEnc::sFilterPairs[4][2] = {
    { 0.0f, 0.0f },
    { -0.9375f, 0.0f },
    { -1.796875f, 0.8125f },
    { -1.53125f, 0.859375f },
};

// -------------------------------------------------------------------------------------
// EncodeBlock -- per channel: take the first two frames as the header samples, pick the
// predictor whose largest open-loop error over the remaining 30 frames is smallest
// (predictor 0 wins at once when its error is at most 7), derive the shift from that peak
// error, then quantise the stored open-loop errors against a closed-loop history that
// starts from zero. The selected predictor index is NOT reset between channels.
// The X360 audio debug data names src, dest, channels, smp1, dstarr, tempint and maxerror; the locals kept in registers
// have names of ours. Both row pointers step through the frame and are indexed by channel (0x82BA6EF0, 0x82BA6F50).
// -------------------------------------------------------------------------------------
void XasEnc::EncodeBlock(f32 *src, u8 *dest, s32 channels)
{
    s32 predictor = 0;

    for (s32 chan = 0; chan < channels; ++chan)
    {
        f32 dstarr[KI_PREDICTORS][KI_RESIDUALS];
        f32 maxerror[KI_PREDICTORS];
        f32 minerror = 1.0e9f;

        // The two header samples: scaled, rounded to twelve bits, clamped from above only.
        const f32 *in = src;
        s32 header0 = static_cast<s32>(in[chan] * 32767.0f + 8.0f) & ~0xF;
        in += channels;
        s32 header1 = static_cast<s32>(in[chan] * 32767.0f + 8.0f) & ~0xF;
        if (header0 > 0x7FF0)
            header0 = 0x7FF0;
        if (header1 > 0x7FF0)
            header1 = 0x7FF0;
        in += channels;

        f32 hist1, hist2;
        hist1 = hist2 = 0.0f;

        for (s32 k = 0; k < KI_PREDICTORS; ++k)
        {
            s32 smp1 = header1;
            s32 smp2 = header0;
            maxerror[k] = 0.0f;
            const f32 *p = in + chan;
            for (s32 n = 0; n < KI_RESIDUALS; ++n)
            {
                const f32 sample = p[n * channels] * 32767.0f;
                f32 error = smp2 * sFilterPairs[k][1] + smp1 * sFilterPairs[k][0] + sample;
                dstarr[k][n] = error;
                if (!(error > 0.0f))
                    error = -error;
                if (!(maxerror[k] >= error))
                    maxerror[k] = error;
                smp2 = smp1;
                smp1 = static_cast<s32>(sample);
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
        u8 *out = dest;
        out[chan * 2] = static_cast<u8>(word0);
        out[chan * 2 + 1] = static_cast<u8>(word0 >> 8);
        out += channels * 2;
        out[chan * 2] = static_cast<u8>(word1);
        out[chan * 2 + 1] = static_cast<u8>(word1 >> 8);
        out += channels * 2 + chan;

        for (s32 n = 0; n < KI_RESIDUALS; ++n)
        {
            const f32 target = hist1 * sFilterPairs[predictor][0] + hist2 * sFilterPairs[predictor][1] + dstarr[predictor][n];
            s32 code = (static_cast<s32>((1 << shift) * target) + 0x800) & ~0xFFF;
            if (code > 0x7FFF)
                code = 0x7FFF;
            if (code < -0x8000)
                code = -0x8000;
            if (n & 1)
            {
                *out |= (code >> 12) & 0xF;
                out += channels;
            }
            else
            {
                *out = static_cast<u8>((code >> 8) & 0xF0);
            }
            hist2 = hist1;
            hist1 = static_cast<f32>(code >> shift) - target;
        }
    }
}

// -------------------------------------------------------------------------------------
// Encode -- top up a buffered partial block first (coding it when it reaches 32 frames),
// code every whole block straight from the input, and buffer the remainder. Returns the
// frames coded by this call (a frame left in the buffer is counted when its block is coded).
// -------------------------------------------------------------------------------------
s32 XasEnc::Encode(f32 *pafInput, u8 *pOutput, s32 iNumSamples, s32 *piBytesWritten,
                   void * /*pSeekData*/, s32 *piAuxOut)
{
    if (piAuxOut)
        *piAuxOut = 0;
    *piBytesWritten = 0;
    s32 liCoded = 0;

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
// it, report its bytes and return the frames that were buffered. Otherwise report 0 bytes
// and return 0; on that path the console clears *piAuxOut without the null test it applied
// on entry, and the store is kept.
// -------------------------------------------------------------------------------------
s32 XasEnc::Flush(u8 *pOutput, s32 *piBytesWritten, void * /*pSeekData*/, s32 *piAuxOut)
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
    *piAuxOut = 0;
    return 0;
}

} // namespace core
} // namespace audio
} // namespace rw
