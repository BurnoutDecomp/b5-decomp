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

// Spreads a mono input over two, four or six channels with one gain per speaker.
// Declarations and members: X360 audio PDB (plugins/matrixpanner.h); layout confirmed by ARTIST 0x82BA32A0.
class MatrixPanner : public PlugIn
{
public:
    static const u32 GUID = 0x4D745030u; // 'MtP0'

    enum Attribute
    {
        ATTRIBUTE_SETGAIN_FRONTLEFT,
        ATTRIBUTE_SETGAIN_CENTER,
        ATTRIBUTE_SETGAIN_FRONTRIGHT,
        ATTRIBUTE_SETGAIN_REARLEFT,
        ATTRIBUTE_SETGAIN_REARRIGHT,
        ATTRIBUTE_SETGAIN_LFE,
        ATTRIBUTE_MAX
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);

private:
    static u32 GetSize(PlugInConfig *) { return sizeof(MatrixPanner); }
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;
    static u8 sConfigChannelMap[3][6];

    Attribute_t mAttribute[ATTRIBUTE_MAX]; // 0x28
    f32 mGain[ATTRIBUTE_MAX];              // 0x58
    u8 mConfigChannelMapIndex;             // 0x70
};

} // namespace core
} // namespace audio
} // namespace rw
