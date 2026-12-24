// =====================================================================================
// rw::audio::core::ClipFloats @0x82B64B68 -- clamp samples in place.
//
// The X360 audio PDB gives this function its own source, clipfloats.cpp, and its MAP places it
// in the common object (BB_runtime.rwaudiocore_cmn.cpp) after Butterworth, where ARTIST has it
// too. The Dac calls it out of line (0x82B971F8).
// =====================================================================================

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

void ClipFloats(f32 *apValues, f32 afMin, f32 afMax, int aiCount)
{
    f32 *lpValue = apValues;
    f32 *lpEnd = apValues + aiCount;
    for (; lpValue < lpEnd; ++lpValue)
    {
        f32 lfSample = *lpValue;
        if (lfSample < afMin)
            *lpValue = afMin;
        else if (lfSample > afMax)
            *lpValue = afMax;
    }
}

} // namespace core
} // namespace audio
} // namespace rw
