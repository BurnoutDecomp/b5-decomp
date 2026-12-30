// =====================================================================================
// rw::audio::core::GetCpuCycle @0x82B64558 -- the timebase read.
//
// The X360 audio PDB places it in the private header pbase.h, and every caller in ARTIST and in
// the PDB's image calls it out of line (Dac 0x82B96F2C, Profiler 0x82B6A9DC). It has its own
// source here so no caller sees the body.
// =====================================================================================

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

// Inline assembly in the original: the two instructions are mftb r3 / blr (0x82B64558, and 8 bytes in the audio PDB too),
// and the PDB's type returns an unsigned int. For that type each XDK compiler reads the timebase through __mftb() into r11
// and narrows it into r3, three instructions. A function with an __asm block is also never expanded, as here.
u32 GetCpuCycle()
{
    // ARTIST 0x82B64558 (mftb r3): the original wrote assembly here, see above.
    __asm { mftb r3 }
}

} // namespace core
} // namespace audio
} // namespace rw
