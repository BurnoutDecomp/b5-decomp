#include "rw/audio/core/plugins/HighPassFir64.h"

#include "rw/audio/core/Fir64.h"
#include "rw/audio/core/Voice.h"

#include <cstddef>
#include <cmath>
#include <new>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
const f32 kPi = 3.1415927410125732f;
}

ChannelMapPair HighPassFir64::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime HighPassFir64::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 96000.0, 0 }
};

// ARTIST 0x82F8CEFC supplies the runtime descriptor and callback bindings.
PlugInDescRunTime HighPassFir64::sPlugInDescRunTime = {
    "HighPassFir64",
    reinterpret_cast<void *>(&HighPassFir64::GetSize),
    &HighPassFir64::CreateInstance,
    0,
    reinterpret_cast<void *>(&HighPassFir64::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    4, 0, ATTRIBUTE_MAX, 0, 0, 0, 0
};

PlugInDescRunTime *HighPassFir64::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

u32 HighPassFir64::GetSize(PlugInConfig *config)
{
    return Fir64::GetSize(config->outputChannels, FILTER_ORDER) + sizeof(HighPassFir64);
}

bool HighPassFir64::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(HighPassFir64) == 0xC0, "ARTIST FIR allocation header");
    CGS_STATIC_ASSERT(offsetof(HighPassFir64, mCoefficients) == 0x30, "ARTIST coefficient table");
    CGS_STATIC_ASSERT(offsetof(HighPassFir64, mFir64Offset) == 0xB8, "ARTIST FIR offset");
    HighPassFir64 *filter = new (plugIn) HighPassFir64;
    filter->mpAttribute = filter->mAttribute;
    filter->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 0.0f;
    filter->mLastNormalizedFrequency = 0.0f;

    const f32 decay = static_cast<f32>(FILTER_ORDER);
    const f32 decayDelta = decay - filter->mDecaySamples;
    filter->mLatencyInSamples = FILTER_ORDER / 2;
    filter->mpVoice->mfFadeStart = decayDelta + filter->mpVoice->mfFadeStart;
    filter->mDecaySamples = decay;

    // ARTIST aligns the kernel following the derived object to eight bytes.
    const uintptr_t start = reinterpret_cast<uintptr_t>(filter + 1);
    const uintptr_t firStorage = (start + 7) & ~static_cast<uintptr_t>(7);
    Fir64::CreateInstance(filter->mpSystemUseGetSystemAccessor, filter->mOutputChannels, FILTER_ORDER, firStorage);
    filter->mFir64Offset = static_cast<u16>(firStorage - reinterpret_cast<uintptr_t>(filter));
    return true;
}

#if defined(_XBOX) && defined(_MSC_VER)
// Both Xbox 360 images use a scalar counted loop and a common return path.
#pragma optimize("s", on)
#endif
void HighPassFir64::CalculateFilterCoefficients(f32 frequency)
{
    int tap = -FILTER_ORDER / 2;
    f32 *coefficient = mCoefficients;
    Fir64 *fir = reinterpret_cast<Fir64 *>(reinterpret_cast<char *>(this) + mFir64Offset);
    for (int remaining = FILTER_ORDER / 2; remaining != 0; --remaining)
    {
        const f32 position = static_cast<f32>(tap);
        const f32 denominator = position * kPi;
        const f32 upper = static_cast<f32>(sin(denominator));
        const f32 lower = static_cast<f32>(sin(position * frequency));
        *coefficient++ = (upper - lower) / denominator;
        ++tap;
    }

    mCoefficients[FILTER_ORDER / 2] = 1.0f - frequency * (1.0f / kPi);
    fir->HammingWindow(mCoefficients, FILTER_ORDER);
}

BufferStatus HighPassFir64::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    HighPassFir64 *filter = static_cast<HighPassFir64 *>(plugIn);
    Fir64 *fir = reinterpret_cast<Fir64 *>(reinterpret_cast<char *>(filter) + filter->mFir64Offset);
    f32 frequency = (filter->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 / mixer->mpFormat->mfSampleRate) * (2.0f * kPi);
    if (!(frequency > 0.0f))
    {
        if (filter->mLastNormalizedFrequency > 0.0f)
            fir->ClearBuffer();
        filter->mLastNormalizedFrequency = frequency;
    }
    else
    {
        if (frequency > kPi)
            frequency = kPi;
        if (frequency != filter->mLastNormalizedFrequency)
        {
            filter->CalculateFilterCoefficients(frequency);
            filter->mLastNormalizedFrequency = frequency;
        }
        fir->Filter(mixer, filter->mCoefficients);
    }

    return BUFFERSTATUS_AVAILABLE;
}

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

} // namespace core
} // namespace audio
} // namespace rw
