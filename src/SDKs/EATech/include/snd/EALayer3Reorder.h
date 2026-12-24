#ifndef SDKS_EATECH_SND_EALAYER3REORDER_H
#define SDKS_EATECH_SND_EALAYER3REORDER_H

#include "types.hpp"

// ============================================================================
// SDKs/EATech/include/snd/EALayer3Reorder.h
//
// EATech "Snd" EALayer3 codec spectral-buffer helpers. These are the pure DSP
// coefficient shuffles the EALayer3 decoder runs between the Huffman/dequant
// stage and the polyphase synthesis filter. Each operates in place / element by
// element on the granule's float sample buffer -- no codec state, no external
// codebook tables -- so the parameters are modelled as plain f32* signal
// buffers (raw indexed access is faithful here; these are signal arrays, not
// C++ objects).
//
//   - Snd::FrequencyInversionX4    @ 0x82B79468
//   - Snd::ReorderForFPolySynth    @ 0x82B8A9B0
//   - Snd::ReorderForVectoring     @ 0x82B89A28
//
// Callers: Snd::CEALayer3::DecodeMono / DecodeStereo (and the shared
// rw::audio::core::Layer3Dec / EALayer3Core decode paths). Cited by X360 address
// only -- no reference-source provenance and no DWARF for this source path.
// ============================================================================

namespace Snd
{
    // Signatures and parameter names: the X360 audio PDB.
    // 0x82B79468. Negate the odd lines of the odd sub-bands of a granule (float[8][18][4], four sub-bands interleaved).
    void FrequencyInversionX4(f32 (*samples)[18][4]);

    // 0x82B8A9B0. From the interleaved layout to 18 time slots of 32 sub-band samples.
    void ReorderForFPolySynth(f32 (*source)[18][4], f32 (*dest)[32]);

    // 0x82B89A28. From 32 sub-bands of 18 lines to the interleaved layout.
    void ReorderForVectoring(f32* source, f32 (*dest)[18][4]);
} // namespace Snd

#endif // SDKS_EATECH_SND_EALAYER3REORDER_H
