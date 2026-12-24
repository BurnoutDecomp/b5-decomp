// =====================================================================================
// rw::audio::core::Pcm16BigEnc bodies -- the 'P6B0' (16-bit PCM) stream encoder.
//
// EARenderWare "rwaudio". Reconstructed from the console image; its PowerPC asm is
// authoritative for every store. See Pcm16BigEnc.h / Encoder.h.
//
// The samples are written as native 16-bit words, the same convention Pcm16BigDec reads
// them back with on this host.
// =====================================================================================

#include "rw/audio/core/Pcm16BigEnc.h"
#include "rw/audio/core/PlugIn.h" // System::Alloc

#include <new> // placement new (the v-table install over the System allocation)

namespace rw
{
namespace audio
{
namespace core
{


// -------------------------------------------------------------------------------------
// CreateInstance -- pSystem->Alloc(size, no name, align 16), then on success install
// the v-table and seed +0x08 / +0x0C / +0x04 in the console's store order.
// The console asks for its own sizeof (0x20); the host asks for the host sizeof, which the
// widened mpSystem makes larger.
// -------------------------------------------------------------------------------------
Pcm16BigEnc *Pcm16BigEnc::CreateInstance(s32 iNumChannels, s32 iSampleRate, System *pSystem)
{
    Pcm16BigEnc *pThis;
    pSystem->New2(&pThis, 0, 0, 16, 0);
    if (!pThis)
        goto abort;

    pThis->mAverageDataRate = static_cast<f32>(iNumChannels * iSampleRate) * 2.0f;
    pThis->mVbrQuality = 0.0f;
    pThis->mCbrRate = 4000;
    return pThis;

abort: // the audio PDB's label
    return 0;
}

// -------------------------------------------------------------------------------------
// Encode -- convert channels * iNumSamples f32 samples to 16-bit words: each sample is
// scaled by 32767, truncated toward zero, and its low 16 bits are stored (no clamp).
// Reports 2 bytes per sample written, clears the optional out word, and returns
// iNumSamples (everything was consumed).
// -------------------------------------------------------------------------------------
s32 Pcm16BigEnc::Encode(f32 *pafInput, u8 *pOutput, s32 iNumSamples,
                        s32 *piBytesWritten, void * /*pSeekData*/, s32 *piAuxOut)
{
    // ARTIST stores the PCM sample words with sth at 0x82BA7C4C.
    s16 *lpOut = reinterpret_cast<s16 *>(pOutput);
    const s32 liTotal = mNumChannels * iNumSamples;
    for (s32 i = 0; i < liTotal; ++i)
    {
        const s16 sample = static_cast<s16>(*pafInput++ * 32767.0f /* 0x820AD310 */);
        *lpOut++ = sample;
    }

    *piBytesWritten = 2 * liTotal;
    if (piAuxOut)
        *piAuxOut = 0;
    return iNumSamples;
}

// -------------------------------------------------------------------------------------
// Flush -- nothing is ever buffered: report 0 bytes, clear the optional out word, return 0.
// -------------------------------------------------------------------------------------
s32 Pcm16BigEnc::Flush(u8 * /*pOutput*/, s32 *piBytesWritten, void * /*pSeekData*/, s32 *piAuxOut)
{
    *piBytesWritten = 0;
    if (piAuxOut)
        *piAuxOut = 0;
    return 0;
}

} // namespace core
} // namespace audio
} // namespace rw
