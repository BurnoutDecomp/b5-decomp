#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

class Gain : public PlugIn
{
public:
    static const u32 GUID = 0x47616930u;

    enum Attribute { ATTRIBUTE_SETGAIN, ATTRIBUTE_MAX };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *plugIn, Mixer *mixer, bool discontinuity);

private:
    static u32 GetSize(PlugInConfig *config);
    static bool CreateInstance(PlugIn *plugIn, void *constructorParams);

    static PlugInDescRunTime sPlugInDescRunTime;
    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];

    Attribute_t mAttribute[ATTRIBUTE_MAX];
    f32 mPreviousGain;
};

} // namespace core
} // namespace audio
} // namespace rw
