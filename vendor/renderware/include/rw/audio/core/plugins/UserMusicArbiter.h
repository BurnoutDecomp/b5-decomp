#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

class UserMusicArbiter : public PlugIn
{
public:
    static const u32 GUID = 0x556D6130u;
    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *plugIn, Mixer *mixer, bool discontinuity);

private:
    static u32 GetSize(PlugInConfig *config);
    static bool CreateInstance(PlugIn *plugIn, void *constructorParams);
    void SourceScaling(f32 startVolume, f32 endVolume, Mixer *mixer);

    static ChannelMapPair sChannelMaps[];
    static PlugInDescRunTime sPlugInDescRunTime;
    static void *mNotificationListener;
    static u8 mPreviousTitleHasControl;
};

} // namespace core
} // namespace audio
} // namespace rw
