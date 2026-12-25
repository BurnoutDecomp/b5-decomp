#pragma once

#include "rw/audio/core/Fir64.h"
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

class HighPassFir64 : public PlugIn
{
public:
    static const u32 GUID = 0x48463630u;
    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *plugIn, Mixer *mixer, bool discontinuity);

private:
    enum Attribute
    {
        ATTRIBUTE_SETFREQUENCY,
        ATTRIBUTE_MAX
    };

    enum { FILTER_ORDER = 64 };

    static u32 GetSize(PlugInConfig *config);
    static bool CreateInstance(PlugIn *plugIn, void *constructorParams);
    void CalculateFilterCoefficients(f32 frequency);

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    Attribute_t mAttribute[ATTRIBUTE_MAX];
    f32 mCoefficients[FILTER_ORDER / 2 + 1];
    f32 mLastNormalizedFrequency;
    u16 mFir64Offset;
};

} // namespace core
} // namespace audio
} // namespace rw
