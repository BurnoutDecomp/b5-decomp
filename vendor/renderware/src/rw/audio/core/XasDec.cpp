// =====================================================================================
// rw::audio::core::XasDec bodies.
//
// EARenderWare "rwaudio" XAS0 (block-ADPCM) stream decoder plug-in, "version 0" sibling
// of Xas1Dec. Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative
// for every offset, width and side-effect. No DecFIGS DWARF exists
// for this TU. See XasDec.h for the appended layout and Decoder.h for the shared base.
//   CreateInstanceEvent @0x82B91EA0
//   GetSize             @0x82B91E70
//   GetDecoderDesc      @0x82B91E80
//   DecodeEvent         @0x82B94118  -- the XAS0 block decode; its coefficient rodata
//                                       (flt_8215A7F0 / flt_8215A810) is dumped below.
//
// The `_savegprlr_24` / `_restgprlr_24` calls in the pseudocode are the compiler's
// register save/restore prologue/epilogue helpers -- not source-level calls -- so they
// are dropped.
// =====================================================================================

#include "rw/audio/core/XasDec.h"
#include "rw/audio/core/DecoderRegistry.h" // complete DecoderDesc (the descriptor is DEFINED in this TU)

namespace rw
{
namespace audio
{
namespace core
{

// This codec's static registration descriptor (off_82F8A528, .data). DEFINED here
// (2026-08-25, faithful-audio-engine phase A2). XEX recovery (big-endian):
//   +0x00 0x82B91E70 XasDec::GetSize      +0x04 0x82B91EA0 XasDec::CreateInstanceEvent
//   +0x08 0 (no ReleaseEvent)             +0x0C 0x82B94118 XasDec::DecodeEvent
//   +0x10 mpNext = 0                      +0x14 muId = 0x58617330 'Xas0'
static bool XasDecCreateThunk(Decoder *decoder)
{
    return XasDec::CreateInstanceEvent(static_cast<XasDec *>(decoder)) != 0;
}

DecoderDesc XasDec::sDecoderDesc = {   // ARTIST 0x82F8A528 (IDA off_82F8A528)
    &XasDec::GetSize,
    &XasDecCreateThunk,
    0,
    &XasDec::DecodeEvent,
    0,
    0x58617330u, // 'Xas0'
    32
};

// -------------------------------------------------------------------------------------
// CreateInstanceEvent @0x82B91EA0
// Plug-in "create instance" event: reset the streaming state for a fresh XAS stream by
// clearing the encoded cursor and the remaining-sample counter, then report success.
// The asm operates on the instance passed in r3 and always returns 1.
// -------------------------------------------------------------------------------------
// PS3 _ZN2rw5audio4core6XasDec5ResetEv 0xE17884: CreateInstanceEvent and DecodeEvent call it there; ARTIST expands both calls
// (0x82B91EA0, 0x82B9414C) and keeps no copy.
void XasDec::Reset()
{
    miRemainingSamples = 0;   // +0x38
    mpEncodedCursor = 0;      // +0x34
}

s32 XasDec::CreateInstanceEvent(XasDec *pDecoder)
{
    pDecoder->Reset();
    return 1;
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B91E70
// Report the codec's per-instance allocation footprint: the required alignment (4) is
// written through the out-param and the fixed X360 instance size (60 bytes / 0x3C) is
// returned. The descriptor framework passes the instance pointer in r3, but the asm
// overwrites r3 with the return value without reading it, so it is unused here.
// -------------------------------------------------------------------------------------
u32 XasDec::GetSize(u32 /*uNumChannels*/, u32 *puAlignment)
{
    *puAlignment = 4;
    return static_cast<u32>(sizeof(XasDec));
}

// -------------------------------------------------------------------------------------
// GetDecoderDesc @0x82B91E80
// Hand back the address of this codec's static registration descriptor. Callers
// (DecoderRegistry::RegisterStandardRunTimeDecoders, the AEMS sample factories) use it to
// register / instantiate the XAS0 decoder.
// -------------------------------------------------------------------------------------
DecoderDesc *XasDec::GetDecoderDesc()
{
    return &sDecoderDesc;
}

// -------------------------------------------------------------------------------------
// XAS0 coefficient rodata, dumped from BURNOUT_X360_ARTIST.XEX (headless IDA, big-endian
// f32). These are the classic EA-XA ADPCM prediction filters and the residual scale
// ladder; the binary keeps an IDENTICAL second copy at 0x8215A844/0x8215A864 for
// Xas1Dec::DecodeChannel (per-TU `static const` duplication), which is why each TU
// carries its own copy here too.
//
// KF_XAS0_FILTER_COEF @0x8215A7F0 (flt_8215A7F0 / flt_8215A7F4, 8-byte pair stride).
// [i][0] multiplies out[n-1], [i][1] multiplies out[n-2]. Entry count 4 is MEASURED:
// the table runs exactly up to the scale ladder at +0x20 (0x8215A810), and the
// Xas1Dec duplicate at 0x8215A844 has the same 0x20-byte span.
const f32 XasDec::sFilterPairs[4][2] =
{
    { 0.0f,      0.0f      }, // 0x00000000, 0x00000000
    { 0.9375f,   0.0f      }, // 0x3F700000, 0x00000000   ( 240/256, 0)
    { 1.796875f, -0.8125f  }, // 0x3FE60000, 0xBF500000   ( 460/256, -208/256)
    { 1.53125f,  -0.859375f}, // 0x3FC40000, 0xBF5C0000   ( 392/256, -220/256)
};

// KF_XAS0_RESIDUAL_SCALE @0x8215A810 (flt_8215A810): entry[e] = 2^-(31+e). A 4-bit
// residual nibble is pre-shifted to nibble<<28 before the multiply, so exponent e
// yields nibble * 2^-(3+e) -- full scale +/-1.0 at e=0. Entry count 13 is MEASURED
// three ways: (a) the next rodata item (Xas1Dec's duplicate pair table) starts at
// 0x8215A844 = 0x8215A810 + 13*4; (b) the Xas1Dec duplicate's own scale copy at
// 0x8215A864 is bounded by the pointer table off_8215A898 at exactly +13 entries;
// (c) the exact 2^-n geometric ladder stops after 13 steps (2^-31 .. 2^-43).
const f32 XasDec::sShiftMulLut[13] =
{
    4.65661287e-10f, // 0x30000000  2^-31
    2.32830644e-10f, // 0x2F800000  2^-32
    1.16415322e-10f, // 0x2F000000  2^-33
    5.82076609e-11f, // 0x2E800000  2^-34
    2.91038305e-11f, // 0x2E000000  2^-35
    1.45519152e-11f, // 0x2D800000  2^-36
    7.27595761e-12f, // 0x2D000000  2^-37
    3.63797881e-12f, // 0x2C800000  2^-38
    1.81898940e-12f, // 0x2C000000  2^-39
    9.09494702e-13f, // 0x2B800000  2^-40
    4.54747351e-13f, // 0x2B000000  2^-41
    2.27373675e-13f, // 0x2A800000  2^-42
    1.13686838e-13f, // 0x2A000000  2^-43
};

// Seed-sample dequantisation constant (flt_820ADBE8 = 0x38000000 = 2^-15 = 1/32768,
// shared image-wide): the two 16-bit seed samples per block are normalised to [-1, 1).

// -------------------------------------------------------------------------------------
// DecodeEvent @0x82B94118
// Codec decode callback (installed as Decoder::mpDecodeCallback). Decodes one 32-sample
// XAS0 block for every interleaved channel into `pOutput` and always returns 32.
//
// When the current request is drained (miRemainingSamples <= 0), pull the next request
// descriptor and re-seed: the encoded cursor lands at the request's data base and the
// remaining-sample counter is loaded from the request's end sample. Unlike Xas1Dec
// (XAS1), XAS0 never seeks by the request's start sample and never trims leading
// samples -- every call yields a whole 32-sample block. The binary dereferences the
// GetCurrentRequestDesc result without a null guard (lbz r11,0x10(r3) @0x82B94140
// directly after the call), and that shape is reproduced verbatim.
//
// Frame layout, 0x13 (19) bytes per channel per block, channel-interleaved:
//   bytes [0      .. 2*ch)   per-channel 2-byte header0: seed sample out[0] in the
//                            upper 12 bits of a LITTLE-endian 16-bit word (the asm
//                            composes (s8)byte1<<8 | byte0&0xF0), filter index in the
//                            low nibble of byte0;
//   bytes [2*ch   .. 4*ch)   per-channel 2-byte header1: seed sample out[1], residual
//                            scale exponent in the low nibble of its byte0;
//   bytes [4*ch   .. 19*ch)  15 rows of `ch` residual bytes (row-major across
//                            channels); each byte holds two 4-bit residuals, HIGH
//                            nibble first.
// Recurrence per sample: out[n] = out[n-1]*c1 + out[n-2]*c2 + residual * scale.
//
// INDEX-RANGE NOTE: the asm extracts both table selectors as raw 4-bit nibbles
// (rlwinm masks, no bound check), while the rodata tables physically hold 4 pairs /
// 13 scales. A filter index > 3 or exponent > 12 read past the table into the
// neighbouring rodata on console (garbage audio, not a fault); valid XAS0 streams
// never encode them. The nibble extraction is reproduced as-is here, so malformed
// input indexes out of range exactly as the console build would.
// -------------------------------------------------------------------------------------
s32 XasDec::DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32)
{
    XasDec *pThis = static_cast<XasDec *>(pDecoder);

    if (pThis->miRemainingSamples <= 0)
    {
        DecoderRequest *pRequest = pThis->GetCurrentRequestDesc();

        if (!pRequest->mucContinue)
        {
            pThis->Reset();
        }

        pThis->mpEncodedCursor = const_cast<u8 *>(static_cast<const u8 *>(pRequest->mpFedData));
        pThis->miRemainingSamples = pRequest->miEndSample;
    }

    const u32 numChannels = pThis->mucChannelCount;
    for (u32 channel = 0; channel < numChannels; ++channel)
    {
        f32 *pDst = pSampleBuffer->mpData + pSampleBuffer->muStride * channel;
        const u8 *pSrc = pThis->mpEncodedCursor;

        s32 seed = (static_cast<s8>(pSrc[channel * 2 + 1]) << 8) + (pSrc[channel * 2] & 0xF0);
        s32 filter = pSrc[channel * 2] & 0xF;
        const f32 c0 = sFilterPairs[filter][0];
        const f32 c1 = sFilterPairs[filter][1];
        *pDst++ = static_cast<f32>(seed) * 3.0517578125e-05f; // ARTIST 0x820ADBE8
        pSrc += numChannels * 2;
        seed = (static_cast<s8>(pSrc[channel * 2 + 1]) << 8) + (pSrc[channel * 2] & 0xF0);
        filter = pSrc[channel * 2] & 0xF;
        const f32 shiftMul = sShiftMulLut[filter];
        *pDst++ = static_cast<f32>(seed) * 3.0517578125e-05f; // ARTIST 0x820ADBE8
        pSrc += numChannels * 2;
        pSrc += channel;

        // Fifteen bytes a channel, two residuals each, planted in the top nibble.
        for (s32 i = 0; i < 15; ++i)
        {
            const s32 packed = *pSrc;
            const s32 high = static_cast<s32>((packed << 24) & 0xF0000000);
            const s32 low = packed << 28;
            pSrc += numChannels;
            // ARTIST adds the second residual without fusing (0x82B942BC): it is an element of an array. The name is ours.
            f32 samples[2];
            samples[0] = pDst[-1] * c0 + pDst[-2] * c1 + static_cast<f32>(high) * shiftMul;
            samples[1] = static_cast<f32>(low) * shiftMul;
            *pDst++ = samples[0];
            *pDst++ = pDst[-1] * c0 + pDst[-2] * c1 + samples[1];
        }
    }

    pThis->mpEncodedCursor += numChannels * 19;
    pThis->miRemainingSamples -= 32;
    return 32;
}

} // namespace core
} // namespace audio
} // namespace rw
