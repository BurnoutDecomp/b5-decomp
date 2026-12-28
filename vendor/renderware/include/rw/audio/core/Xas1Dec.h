#pragma once

// =====================================================================================
// rw::audio::core::Xas1Dec -- the EARenderWare "rwaudio" XAS (block-ADPCM) stream
// decoder plug-in. XAS packs 128-sample blocks per channel into fixed 76-byte frames:
// four 4-sample sub-blocks, each prefixed by a byte pair (filter-coefficient index +
// per-sub-block exponent) followed by the 4-bit residuals. Xas1Dec derives from the
// shared streaming-decoder base rw::audio::core::Decoder (it supplies the +0x14 decode
// callback, DecodeEvent, and registers via its static DecoderDesc); the base owns the
// request ring + source-buffer bookkeeping (see Decoder.h).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// offset, width and side-effect. The legacy header and native SDK map identify the callback and channel routine. Sibling to the committed rw::audio::core homes (Decoder, EaLayer3Dec, Unpack0, ...).
// The rwaudio type name / base is confirmed by Decoder.h's own header roster
// (".. XasDec, Xas1Dec, Layer3Dec .. each supply the +0x14 decode callback").
//
// LAYOUT NOTE (X360 byte offsets, from the asm). Fixed base header is Decoder's (see
// Decoder.h); Xas1Dec appends two members past the base. Because the compile target is
// x64 PC the base's pointer members widen, so these X360 offsets describe the console
// image only and are reached solely by named member:
//   +0x34  mpEncodedSample      (u8*  : running pointer into the current XAS frame data)
//   +0x38  mRemainingSamples   (s32  : samples still owed from the current request)
// =====================================================================================

#include "types.hpp" // s32, u8, f32

#include "rw/audio/core/Decoder.h" // rw::audio::core::Decoder (base), DecoderBuffer

namespace rw
{
namespace audio
{
namespace core
{

// rwaudio codec registration descriptor (name / GUID / factory callbacks). Its full
// layout is not recovered here; GetDecoderDesc only hands back the address of this
// codec's static instance, so an incomplete type is sufficient. Referenced by
// DecoderRegistry::RegisterStandardRunTimeDecoders and the AEMS sample factories.
struct DecoderDesc;

// -------------------------------------------------------------------------------------
// Xas1Dec -- XAS block-ADPCM decoder plug-in. See the file header for the appended
// layout; the base (Decoder) carries the request ring and streaming state.
// -------------------------------------------------------------------------------------
class Xas1Dec : public Decoder
{
public:
    // @0x82B91E90 -- return the address of this codec's static registration descriptor.
    static DecoderDesc *GetDecoderDesc();

private:
    // The codec's registration descriptor GetDecoderDesc returns: X360 audio MAP
    // ?sDecoderDesc@Xas1Dec@core@audio@rw@@0UDecoderDesc@234@A (private static); PS3 _ZN2rw5audio4core7Xas1Dec12sDecoderDescE;
    // ARTIST 0x82F8A544 (IDA off_82F8A544). Defined in Xas1Dec.cpp.
    static DecoderDesc sDecoderDesc;

public:

    // @0x82B94308 -- the codec's decode entry (installed as Decoder::mpDecodeCallback).
    // Pulls the next request when the current one is drained, decodes every interleaved
    // channel of one 128-sample block into `pOutput`, discards the samples that precede
    // the request's start, and returns the number of samples produced.
    static s32 DecodeEvent(Decoder *decoder, DecoderBuffer *output, s32 numSamples);

private:
    enum { SAMPLES_PER_GROUP = 128, BYTES_PER_GROUP = 76 };

    static bool CreateInstanceEvent(Decoder *decoder);
    static u32 GetSize(u32 numChannels, u32 *alignment);
    void DecodeChannel(u8 *pSrc, f32 *pDst);

    static const f32 sShiftMulLut[13];   // ARTIST 0x8215A864 (DWARF decxas1.h:34)
    static const f32 sFilterPairs[4][2]; // ARTIST 0x8215A844 (DWARF decxas1.h:35)
    void Reset();
    u8  *mpEncodedSample;      // +0x34
    s32  mRemainingSamples;   // +0x38
};

} // namespace core
} // namespace audio
} // namespace rw
