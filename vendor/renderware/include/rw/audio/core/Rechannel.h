#pragma once

// =====================================================================================
// rw::audio::core::Rechannel -- the channel-remap audio plug-in. A PlugIn processing-graph
// node that forces its input frame to a fixed output channel count: when the incoming
// buffer's channel count differs from the plug-in's configured output count it remaps the
// source channels into the destination buffer through rw::audio::core::ReChannelGainWrite
// (the store-for-store channel-fold kernel the Send + Gain paths also drive), ping-pongs
// the context's src/dst channel-buffer slots, and records the new active channel count back
// into the context.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is
// authoritative for every member offset. No LegacySrc reference source and no DecFIGS DWARF exist
// for this TU; the X360 audio MAP lists its vftable (??_7Rechannel@core@audio@rw@@6B@), so it
// derives from PlugIn like every plug-in. Each offset below is grounded in the disassembly of:
//   CreateInstance         @0x82BA37D0
//   GetPlugInDescRunTime   @0x82B9A718
//   GetSize                @0x82B982E0
//   PreProcess             @0x82B97F98
//   Process                @0x82B9A728
//   `scalar deleting destructor' @0x82BA1C20
//
// Lowercase rw::audio:: namespaces match the third-party middleware API. ARTIST's vtable
// 0x8217F4F4 keeps PlugIn's three hooks and adds only the scalar deleting destructor.
// =====================================================================================

#include "types.hpp" // f32, u32, u8
#include "rw/audio/core/Iir2Filters.h" // AudioProcessContext / AudioChannelBuffer
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// Rechannel -- GetSize() @0x82B982E0 returns 36 (0x24) == the PlugIn base, and the only
// members Process/CreateInstance touch are the vptr (+0x00) and PlugIn's two channel-count
// bytes:
//   mInputChannels  (+0x20) -- latched incoming source channel count (set when a frame
//                              carries no samples, so the count is tracked while idle)
//   mOutputChannels (+0x21) -- the configured OUTPUT channel count the remap targets.
// The Rechannel therefore adds NO fields of its own.
// -------------------------------------------------------------------------------------
class Rechannel : public PlugIn
{
public:
    static bool CreateInstance(PlugIn* instance, void* context);                          // @0x82BA37D0
    static PlugInDescRunTime *GetPlugInDescRunTime();                                   // @0x82B9A718
    static int    GetSize();                                                // @0x82B982E0
    static int    PreProcess(Rechannel *self, AudioProcessContext *ctx,
                             int a3, int outputSamples);                    // @0x82B97F98
    static BufferStatus Process(PlugIn* plugIn, Mixer* mixer, bool discontinuity);       // @0x82B9A728
    // `scalar deleting destructor' @0x82BA1C20 is the compiler's, from PlugIn's virtual
    // destructor.
};

} // namespace core
} // namespace audio
} // namespace rw
