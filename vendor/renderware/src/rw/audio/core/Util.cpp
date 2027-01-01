// rw::audio::core::Util, the two conversions that have bodies of their own (the X360 audio debug data: cmn/util.cpp, lines 9 to
// 20 and 23 to 35). ARTIST's linker dropped both; the bodies are the PS3 build's (0xE16AB0, 0xE16A60).

#include "rw/audio/core/util.h"

namespace rw
{
namespace audio
{
namespace core
{

f32 Util::GainLinearToDb(f32 gain)
{
    if (gain <= LINEARGAIN_MIN)
        return DECIBEL_MIN;

    return log10f(gain) * 20.0f;
}

f32 Util::PitchLinearToCents(f32 pitch)
{
    if (pitch <= LINEARPITCH_MIN)
        return CENTS_MIN;

    return log10f(pitch) * PITCHLINEARTOCENTSCONST;
}

} // namespace core
} // namespace audio
} // namespace rw
