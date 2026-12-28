// =====================================================================================
// rw::audio::core::Xas1Dec bodies.
//
// EARenderWare "rwaudio" XAS (block-ADPCM) stream decoder plug-in. Reconstructed from
// BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every offset, width and
// side-effect. The legacy declaration and native SDK map establish the callback and channel routine types. See Xas1Dec.h
// for the appended layout and Decoder.h for the shared streaming base.
//   GetDecoderDesc @0x82B91E90
//   DecodeEvent    @0x82B94308
//   DecodeChannel  @0x82B91EB8  -- reconstructed 2026-08-25 (the coefficient rodata
//                                  was recovered by the XasDec.cpp table measurement).
//
// The `_savegprlr_26` / `_restgprlr_26` calls in the pseudocode are the compiler's
// register save/restore prologue/epilogue helpers -- not source-level calls -- so they
// are dropped.
// =====================================================================================

#include "rw/audio/core/Xas1Dec.h"
#include "rw/audio/core/DecoderRegistry.h" // complete DecoderDesc (the descriptor is DEFINED in this TU)

#include <cstring> // memmove

namespace rw
{
namespace audio
{
namespace core
{

// This codec's static registration descriptor (off_82F8A544, .data). DEFINED here
// (2026-08-25, faithful-audio-engine phase A2). XEX recovery (big-endian):
//   +0x00 0x82B91E48 GetSize (ICF-shared with Pcm16BigDec::GetSize -- identical body)
//   +0x04 0x82B91EA0 CreateInstanceEvent (shared with XasDec -- identical body)
//   +0x08 0 (no ReleaseEvent)            +0x0C 0x82B94308 Xas1Dec::DecodeEvent
//   +0x10 mpNext = 0                     +0x14 muId = 0x58617331 'Xas1'
DecoderDesc Xas1Dec::sDecoderDesc = {   // ARTIST 0x82F8A544 (IDA off_82F8A544)
    &Xas1Dec::GetSize,
    &Xas1Dec::CreateInstanceEvent,
    0,
    &Xas1Dec::DecodeEvent,
    0,
    0x58617331u, // 'Xas1'
    128
};

bool Xas1Dec::CreateInstanceEvent(Decoder *decoder)
{
    static_cast<Xas1Dec *>(decoder)->Reset();
    return true;
}

void Xas1Dec::Reset()
{
    mRemainingSamples = 0;
    mpEncodedSample = 0;
}

u32 Xas1Dec::GetSize(u32 /*uNumChannels*/, u32 *puAlignment)
{
    *puAlignment = 16;
    return static_cast<u32>(sizeof(Xas1Dec));
}

// -------------------------------------------------------------------------------------
// GetDecoderDesc @0x82B91E90
// Hand back the address of this codec's static registration descriptor. Callers
// (DecoderRegistry::RegisterStandardRunTimeDecoders, the AEMS sample factories) use it to
// register / instantiate the XAS decoder.
// -------------------------------------------------------------------------------------
DecoderDesc *Xas1Dec::GetDecoderDesc()
{
    return &sDecoderDesc;
}

// -------------------------------------------------------------------------------------
// DecodeEvent @0x82B94308
// Codec decode callback (installed as Decoder::mpDecodeCallback). Produces one 128-sample
// block across all interleaved channels into `pOutput` and returns the sample count.
//
// When the current request is drained (mRemainingSamples <= 0), pull the next request
// descriptor and re-seed the XAS frame cursor: the request's start sample selects the
// 128-sample block (frame index = startSample / 128), and the encoded cursor lands at
// the request's data base plus that block's byte span (76 bytes per channel per block).
// `iSkip` is how many samples at the front of the decoded block precede the request's
// start; those are shifted out per channel. The first block of a request thus yields
// (128 - iSkip) samples, every later block yields a full 128.
// -------------------------------------------------------------------------------------
s32 Xas1Dec::DecodeEvent(Decoder *decoder, DecoderBuffer *output, s32)
{
    Xas1Dec *self = static_cast<Xas1Dec *>(decoder);
    s32 skip = 0;
    if (self->mRemainingSamples <= 0)
    {
        DecoderRequest *request = self->GetCurrentRequestDesc();
        if (!request->mucContinue)
            self->Reset();

        self->mpEncodedSample = const_cast<u8 *>(static_cast<const u8 *>(request->mpFedData));
        const s32 group = request->miStartSample / SAMPLES_PER_GROUP;
        self->mpEncodedSample += self->mucChannelCount * group * BYTES_PER_GROUP;
        skip = request->miStartSample - group * SAMPLES_PER_GROUP;
        self->mRemainingSamples = request->miEndSample - request->miStartSample;
    }

    const u32 channels = self->mucChannelCount;
    for (u32 channel = 0; channel < channels; ++channel)
    {
        f32 *samples = output->mpData + output->muStride * channel;
        self->DecodeChannel(self->mpEncodedSample, samples);
        self->mpEncodedSample += BYTES_PER_GROUP;
        if (skip > 0)
            std::memmove(samples, samples + skip, (SAMPLES_PER_GROUP - skip) * sizeof(f32));
    }

    s32 produced = SAMPLES_PER_GROUP;
    if (skip > 0)
        produced -= skip;
    self->mRemainingSamples -= produced;
    return produced;
}

// -------------------------------------------------------------------------------------
// XAS1 coefficient rodata -- the binary's per-TU DUPLICATE copies of the XAS tables
// (flt_8215A844 pair table / flt_8215A864 scale ladder), byte-identical to XasDec's
// own @0x8215A7F0 / @0x8215A810 (see that TU's
// measurement notes; the duplication itself is the shipped `static const` per-TU copy,
// reproduced here 2026-08-25, faithful-audio-engine phase A).
// -------------------------------------------------------------------------------------
const f32 Xas1Dec::sFilterPairs[4][2] =
{
    { 0.0f,      0.0f      }, // 0x00000000, 0x00000000
    { 0.9375f,   0.0f      }, // 0x3F700000, 0x00000000   ( 240/256, 0)
    { 1.796875f, -0.8125f  }, // 0x3FE60000, 0xBF500000   ( 460/256, -208/256)
    { 1.53125f,  -0.859375f}, // 0x3FC40000, 0xBF5C0000   ( 392/256, -220/256)
};

const f32 Xas1Dec::sShiftMulLut[13] =
{
    4.65661287e-10f, 2.32830644e-10f, 1.16415322e-10f, 5.82076609e-11f,
    2.91038305e-11f, 1.45519152e-11f, 7.27595761e-12f, 3.63797881e-12f,
    1.81898940e-12f, 9.09494702e-13f, 4.54747351e-13f, 2.27373675e-13f,
    1.13686838e-13f,
};

// -------------------------------------------------------------------------------------
// DecodeChannel @0x82B91EB8  (reconstructed 2026-08-25, faithful-audio-engine phase A --
// was declared-only pending the coefficient rodata, which the XasDec.cpp measurement
// recovered).
//
// Decode one channel's 128-sample XAS1 block (76 encoded bytes) into pOutput. The block
// is FOUR parallel sub-streams of 32 consecutive samples each (sub-stream j occupies
// pOutput[32j .. 32j+31]):
//   * 16 header bytes: per sub-stream {seed0 hdr, seed1 hdr} pairs -- each seed is the
//     upper 12 bits of a little-endian 16-bit word ((s8)byte1<<8 | byte0&0xF0, scaled by
//     1/32768); byte0's low nibble carries the filter index (seed0 header) and the
//     residual scale exponent (seed1 header);
//   * 60 residual bytes: 15 rows x 4 sub-stream bytes, two 4-bit residual nibbles per
//     byte (hi nibble = the earlier sample). Each nibble is pre-shifted to nibble<<28
//     (signed) and scaled by the 2^-(31+e) ladder entry -- full scale at e=0.
// Filter: out[n] = coef0*out[n-1] + coef1*out[n-2] + residual, history read back from
// the output buffer itself (the asm's stack seed copies are register staging only).
//
// DecodeEvent advances the encoded cursor after the channel decode.
// -------------------------------------------------------------------------------------
// The X360 audio debug data names pSrc, pDst, f0, f1, shiftMul and interleavedDst (written, never read, as in ARTIST).
void Xas1Dec::DecodeChannel(u8 *pSrc, f32 *pDst)
{
    f32 f0[4];
    f32 f1[4];
    f32 shiftMul[4];
    f32 interleavedDst[8];

    // The sixteen header bytes: two seed samples, the filter and the scale of each of the four interleaved streams.
    for (s32 i = 0; i < 4; ++i)
    {
        s32 seed = (static_cast<s8>(pSrc[1]) << 8) + (pSrc[0] & 0xF0);
        const s32 index = pSrc[0] & 0xF;
        f0[i] = sFilterPairs[index][0];
        f1[i] = sFilterPairs[index][1];
        f32 sample = static_cast<f32>(seed) * 3.0517578125e-05f;
        pDst[32 * i] = sample;
        interleavedDst[i] = sample;

        seed = (static_cast<s8>(pSrc[3]) << 8) + (pSrc[2] & 0xF0);
        shiftMul[i] = sShiftMulLut[pSrc[2] & 0xF];
        pDst[32 * i + 1] = static_cast<f32>(seed) * 3.0517578125e-05f;
        interleavedDst[i + 4] = pDst[32 * i + 1];
        pSrc += 4;
    }

    // Fifteen rows of four bytes, two residuals each, planted in the top nibble.
    f32 *p = pDst + 2;
    for (s32 row = 0; row < 15; ++row)
    {
        for (s32 j = 0; j < 4; ++j)
        {
            const s32 packed = pSrc[row * 4 + j];
            const s32 high = static_cast<s32>((packed << 24) & 0xF0000000);
            const s32 low = packed << 28;
            // These three stand alone before the sums (0x82B9201C, 0x82B91FF0, 0x82B92020): elements of an array, named by us.
            f32 terms[3];
            terms[2] = static_cast<f32>(low) * shiftMul[j];
            terms[0] = p[32 * j - 2] * f1[j] + static_cast<f32>(high) * shiftMul[j];
            terms[1] = p[32 * j - 1] * f1[j];
            p[32 * j] = p[32 * j - 1] * f0[j] + terms[0];
            p[32 * j + 1] = p[32 * j] * f0[j] + terms[1] + terms[2];
        }
        p += 2;
    }
}

} // namespace core
} // namespace audio
} // namespace rw
