#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Voice.h"

namespace rw
{
namespace audio
{
namespace core
{

// Copies each output channel from a chosen input channel. The channel map follows the fixed object.
// Declarations and members: X360 audio PDB (plugins/mapchannels.h); layout confirmed by ARTIST 0x82BA3218.
class MapChannels : public PlugIn
{
public:
    static const u32 GUID = 0x4D436830u; // 'MCh0'

    // One entry per output channel: the input channel it takes, or -1 for silence.
    struct ConstructorParams
    {
        f32 outputChannel0;
        f32 outputChannel1;
        f32 outputChannel2;
        f32 outputChannel3;
        f32 outputChannel4;
        f32 outputChannel5;
        f32 outputChannel6;
        f32 outputChannel7;
        f32 outputChannel8;
        f32 outputChannel9;
        f32 outputChannel10;
        f32 outputChannel11;
        f32 outputChannel12;
        f32 outputChannel13;
        f32 outputChannel14;
        f32 outputChannel15;
        f32 outputChannel16;
        f32 outputChannel17;
        f32 outputChannel18;
        f32 outputChannel19;
        f32 outputChannel20;
        f32 outputChannel21;
        f32 outputChannel22;
        f32 outputChannel23;
        f32 outputChannel24;
        f32 outputChannel25;
        f32 outputChannel26;
        f32 outputChannel27;
        f32 outputChannel28;
        f32 outputChannel29;
        f32 outputChannel30;
        f32 outputChannel31;
        f32 outputChannel32;
        f32 outputChannel33;
        f32 outputChannel34;
        f32 outputChannel35;
        f32 outputChannel36;
        f32 outputChannel37;
        f32 outputChannel38;
        f32 outputChannel39;
        f32 outputChannel40;
        f32 outputChannel41;
        f32 outputChannel42;
        f32 outputChannel43;
        f32 outputChannel44;
        f32 outputChannel45;
        f32 outputChannel46;
        f32 outputChannel47;
        f32 outputChannel48;
        f32 outputChannel49;
        f32 outputChannel50;
        f32 outputChannel51;
        f32 outputChannel52;
        f32 outputChannel53;
        f32 outputChannel54;
        f32 outputChannel55;
        f32 outputChannel56;
        f32 outputChannel57;
        f32 outputChannel58;
        f32 outputChannel59;
        f32 outputChannel60;
        f32 outputChannel61;
        f32 outputChannel62;
        f32 outputChannel63;
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static int PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamplesRequested);
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);

private:
    static u32 GetSize(PlugInConfig *pPlugInConfig);
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    u16 mMapChannelsOffset; // 0x24
};

} // namespace core
} // namespace audio
} // namespace rw
