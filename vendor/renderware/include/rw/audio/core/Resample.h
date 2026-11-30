#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

class Resample : public PlugIn
{
public:
    static const u32 GUID = 0x52737030u;

    enum ResampleMethod
    {
        LINEAR_INTERPOLATION,
        MAX_METHODS
    };

    enum Attribute
    {
        ATTRIBUTE_SETPITCH,
        ATTRIBUTE_MAX
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static int PreProcess(PlugIn *plugIn, Mixer *mixer, bool discontinuity, int outputSamples);
    static BufferStatus Process(PlugIn *plugIn, Mixer *mixer, bool discontinuity);

private:
    static u32 GetSize(PlugInConfig *config);
    static bool CreateInstance(PlugIn *plugIn, void *constructorParams);
    void LinearInterpolate(u32 frames, f32 *__restrict src, f32 *__restrict dst,
                           u32 *accWhole, u32 *accFrac, u32 increment);
    u32 GetOutputSamples(u32 inputSamplesAvailable);
    void SetResampleIncrement(f32 ratio);

    f32 *GetHistoryBuffer()
    {
        return reinterpret_cast<f32 *>(reinterpret_cast<uintptr_t>(this) + mHistoryBufferOffset);
    }

    static const u32 RESAMPLE_UNITY = 0x010000;
    static const u8 MAX_RESAMPLE_RATIO = 4;
    static const u8 MAX_RESAMPLE_HISTORY = 2 + MAX_RESAMPLE_RATIO;
    static const u32 MAX_OUTPUTSIZE = 8192;

    static PlugInDescRunTime sPlugInDescRunTime;
    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];

    Attribute_t mAttribute[ATTRIBUTE_MAX];
    f32 mActualResampleRatio;
    f32 mRequestedResampleRatio;
    f32 mPreviousSampleRate;
    u32 mIncr16_16;
    u32 mAcc16_16;
    u16 mHistoryBufferOffset;
    u16 mOutputSamplesRequested;
    u8 mCurrentHistorySamples;
    u8 mTargetHistorySamples;
};

} // namespace core
} // namespace audio
} // namespace rw
