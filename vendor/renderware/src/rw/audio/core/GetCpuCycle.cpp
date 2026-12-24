// =====================================================================================
// rw::audio::core::GetCpuCycle @0x82B64558 -- the timebase read.
//
// The X360 audio PDB places it in the private header pbase.h, and every caller in ARTIST and in
// the PDB's image calls it out of line (Dac 0x82B96F2C, Profiler 0x82B6A9DC). It has its own
// source here so no caller sees the body.
// =====================================================================================

#include "types.hpp"
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

u32 GetCpuCycle()
{
    return __mftb32();
}

} // namespace core
} // namespace audio
} // namespace rw
