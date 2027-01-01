#pragma once

// rw::audio::core::Util: gain and pitch conversions. Constants and their lines: DWARF util.h:37 to :66; the class and its
// prototypes: the X360 audio debug data. Values: ARTIST 0x8208F898..0x8208F8A0, the same run in every unit that includes it.
//
// GainLinearToDb and PitchLinearToCents have bodies of their own (Util.cpp) and read LINEARGAIN_MIN and LINEARPITCH_MIN.
// Those two words are in no game unit of ARTIST, only in the audio library's own object (0x8214AF08..0x8214AF18), while
// DECIBEL_MIN, CENTS_MIN and PITCHLINEARTOCENTSCONST are in both: the inlines parsed in the game are the other pair. The debug data declares both in class Util, no build expands
// them, and their bodies here are inferred: the inverses of the PS3 pair.

#include "types.hpp" // f32
#include <math.h>    // powf

namespace rw
{
namespace audio
{
namespace core
{

static const f32 DECIBEL_MIN = -1000.0f;                 // util.h:37, ARTIST 0x8208F898
static const f32 LINEARGAIN_MIN = 0.0f;                  // util.h:40
static const f32 CENTS_MIN = -100000.0f;                 // util.h:59, ARTIST 0x8208F89C
static const f32 LINEARPITCH_MIN = 5.71785e-26f;         // util.h:62
static const f32 PITCHLINEARTOCENTSCONST = 3986.3137f;   // util.h:66, ARTIST 0x8208F8A0 (1200 / log10(2))

class Dac;

class Util
{
public:
    static f32 GainLinearToDb(f32 gain);
    static f32 PitchLinearToCents(f32 pitch);
    static Dac *CreateBasicMasteringVoice(); // the X360 audio debug data; no body here (CreateBasicMasterVoice.cpp)

    static f32 GainDbToLinear(f32 decibels)
    {
        if (decibels > DECIBEL_MIN)
            return powf(10.0f, decibels / 20.0f);
        return 0.0f;
    }

    static f32 PitchCentsToLinear(f32 cents)
    {
        if (cents > CENTS_MIN)
            return powf(10.0f, cents / PITCHLINEARTOCENTSCONST);
        return 0.0f;
    }
};

} // namespace core
} // namespace audio
} // namespace rw
