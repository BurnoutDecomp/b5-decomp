#pragma once

#include "SDKs/EATech/include/snd/snd9_result.h"

namespace rw { namespace audio { namespace core { class PlugIn; } } }

void SNDSYS_linkealayer3();   // @0x82B85438

namespace Snd9
{

// The X360 audio PDB lists Snd9::System's static members (IsInited, SetSse, ...); ARTIST links Init.
class System
{
public:
    static Result Init(rw::audio::core::PlugIn* pSubMix);   // @0x82B85E88
};

} // namespace Snd9
