#include "rw/audio/core/plugins/LowPassFir64.h"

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

ChannelMapPair LowPassFir64::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime LowPassFir64::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 96000.0, 0 }
};

// ARTIST 0x82F8D368 supplies the runtime descriptor and callback bindings.
PlugInDescRunTime LowPassFir64::sPlugInDescRunTime = {
    "LowPassFir64",
    reinterpret_cast<void *>(&LowPassFir64::GetSize),
    &LowPassFir64::CreateInstance,
    0,
    reinterpret_cast<void *>(&LowPassFir64::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    4, 0, ATTRIBUTE_MAX, 0, 0, 0, 0
};

PlugInDescRunTime *LowPassFir64::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

u32 LowPassFir64::GetSize(PlugInConfig *config)
{
    return Fir64::GetSize(config->outputChannels, FILTER_ORDER) + sizeof(LowPassFir64);
}

bool LowPassFir64::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(LowPassFir64) == 0xC0, "ARTIST FIR allocation header");
    CGS_STATIC_ASSERT(offsetof(LowPassFir64, mCoefficients) == 0x30, "ARTIST coefficient table");
    CGS_STATIC_ASSERT(offsetof(LowPassFir64, mFir64Offset) == 0xB8, "ARTIST FIR offset");
    LowPassFir64 *filter = new (plugIn) LowPassFir64;
    filter->mpAttribute = filter->mAttribute;
    filter->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 1000000.0f;
    filter->mLastNormalizedFrequency = 1000000.0f;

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
void LowPassFir64::CalculateFilterCoefficients(f32 frequency)
{
    int tap = -FILTER_ORDER / 2;
    f32 *coefficient = mCoefficients;
    Fir64 *fir = reinterpret_cast<Fir64 *>(reinterpret_cast<char *>(this) + mFir64Offset);
    for (int remaining = FILTER_ORDER / 2; remaining != 0; --remaining)
    {
        const f32 position = static_cast<f32>(tap);
        const f32 numerator = static_cast<f32>(sin(position * frequency));
        *coefficient++ = numerator / (position * kPi);
        ++tap;
    }

    mCoefficients[FILTER_ORDER / 2] = frequency * (1.0f / kPi);
    fir->HammingWindow(mCoefficients, FILTER_ORDER);
}

BufferStatus LowPassFir64::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    LowPassFir64 *filter = static_cast<LowPassFir64 *>(plugIn);
    Fir64 *fir = reinterpret_cast<Fir64 *>(reinterpret_cast<char *>(filter) + filter->mFir64Offset);
    f32 frequency = (filter->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 / mixer->mpFormat->mfSampleRate) * (2.0f * kPi);
    if (!(frequency < kPi))
    {
        if (filter->mLastNormalizedFrequency < kPi)
            fir->ClearBuffer();
        filter->mLastNormalizedFrequency = frequency;
    }
    else
    {
        if (frequency < 0.0f)
            frequency = 0.0f;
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
