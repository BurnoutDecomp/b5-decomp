#pragma once

// rw::audio::core::EncoderRegistry: DecoderRegistry's sibling for the encoders. Layout from the X360 audio PDB
// (sizeof 16: ListQueue mEncoderDescList, System *mpSystem at +0x0C). ARTIST reaches it only in System::Release,
// which frees the registry through its own mpSystem (0x82B6FAF0 `lwz r11, 0xc(r4)`; 0x82B6FAF8 `lwz r3, 0x14(r11)`).

#include "rw/audio/core/PlugIn.h"          // ListQueue, System

namespace rw
{
namespace audio
{
namespace core
{

class EncoderRegistry
{
private:
    friend class System;

    ListQueue mEncoderDescList;
    System *mpSystem;
};

} // namespace core
} // namespace audio
} // namespace rw
