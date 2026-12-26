#pragma once

// =====================================================================================
// rw::audio::core::Iir2 -- a 2nd-order (biquad) IIR filter kernel home.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm
// of Iir2::Filter @0x82B69DD0 is authoritative. No DecFIGS DWARF exists for this type. Layout
// (coefficient block, persistent state, block size) is grounded directly in the disassembly -- see
// rw/audio/core/Iir2.cpp.
//
// Filter() is shared by the concrete filter shapes BandPass/HighPass/HighShelf/
// LowPass/LowShelf/PeakingIir2 (each calls it from its Process()).
// =====================================================================================

#include "types.hpp" // f32

namespace rw
{
namespace audio
{
namespace core
{

// The Xbox 360 audio PDB identifies two histories in each 16-byte Iir2.
// ARTIST clears them at 0x82B69F58, and the caller at 0x82B9E36C advances by 16 bytes.
class Iir2
{
public:
    struct FilterCoefficients
    {
        f32 a1;
        f32 a2;
        f32 b0;
        f32 b1;
        f32 b2;
    };

    // Fixed processing-block length: the kernel runs until src reaches src + 0x400
    // bytes, i.e. 256 single-precision samples (asm: r11 = r5 + 0x400; r5 += 0x20/iter).
    enum { KI_BLOCK_SAMPLES = 256 };

    // Reference rwaudiocore 2.11.00 private/iir2.h: the inline constructor clears the history
    // (PlugIn::Initialize<LowPassIir2> 0x82BA14B0 calls ClearBuffer 0x82B69F58 per slot).
    Iir2()
    {
        ClearBuffer();
    }

    void Filter(f32 *__restrict pDst, f32 *__restrict pSrc, FilterCoefficients *__restrict pFilterCoefficients);
    void ClearBuffer();

private:
    struct History
    {
        f32 delay1;
        f32 delay2;
    };

    History mInHistory;
    History mOutHistory;
};

} // namespace core
} // namespace audio
} // namespace rw
