#include "rw/audio/core/plugins/BandPassFir64.h"

#include "rw/audio/core/Fir64.h"
#include "rw/audio/core/Mixer.h"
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
const f32 kBandPassPi = 3.1415927410125732f;
const f32 kBandPassInitialFrequency = 1000000.0f;
const f32 kBandPassInitialBandwidth = 1000000.0f;
}

ChannelMapPair BandPassFir64::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime BandPassFir64::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 96000.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 192000.0, 0 }
};

// ARTIST 0x82F8C2B4 supplies the runtime descriptor and callback bindings.
PlugInDescRunTime BandPassFir64::sPlugInDescRunTime = {
    "BandPassFir64",
    reinterpret_cast<void *>(&BandPassFir64::GetSize),
    &BandPassFir64::CreateInstance,
    0,
    reinterpret_cast<void *>(&BandPassFir64::Process),
    sChannelMaps,
    sParameterDescRunTime,
    0, 0, 0,
    GUID,
    4, 0, ATTRIBUTE_MAX, 0, 0, 0, 0
};

PlugInDescRunTime *BandPassFir64::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

u32 BandPassFir64::GetSize(PlugInConfig *config)
{
    return Fir64::GetSize(config->outputChannels, FILTER_ORDER) + sizeof(BandPassFir64);
}

bool BandPassFir64::CreateInstance(PlugIn *plugIn, void *)
{
    CGS_STATIC_ASSERT(sizeof(BandPassFir64) == 0xC8, "ARTIST FIR allocation header");
    CGS_STATIC_ASSERT(offsetof(BandPassFir64, mCoefficients) == 0x38, "ARTIST coefficient table");
    CGS_STATIC_ASSERT(offsetof(BandPassFir64, mFir64Offset) == 0xC4, "ARTIST FIR offset");
    BandPassFir64 *filter = new (plugIn) BandPassFir64;
    filter->mpAttribute = filter->mAttribute;
    filter->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = kBandPassInitialFrequency;
    filter->mLastNormalizedFrequency = kBandPassInitialFrequency;
    filter->mAttribute[ATTRIBUTE_SETBANDWIDTH].f32 = kBandPassInitialBandwidth;
    filter->mLastNormalizedBandwidth = kBandPassInitialBandwidth;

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
// Both Xbox 360 images use the scalar counted loop and a common return path.
#pragma optimize("s", on)
#endif
void BandPassFir64::CalculateFilterCoefficients(f32 frequency, f32 bandwidth)
{
    Fir64 *fir = reinterpret_cast<Fir64 *>(reinterpret_cast<char *>(this) + mFir64Offset);
    const f32 halfBandwidth = bandwidth * 0.5f;
    f32 low = frequency - halfBandwidth;
    if (low < 0.0f)
        low = 0.0f;
    f32 high = halfBandwidth + frequency;
    if (high > kBandPassPi)
        high = kBandPassPi;

    int tap = -FILTER_ORDER / 2;
    f32 *coefficient = mCoefficients;
    for (int remaining = FILTER_ORDER / 2; remaining != 0; --remaining)
    {
        const f32 position = static_cast<f32>(tap);
        const f32 upper = static_cast<f32>(sin(position * high));
        const f32 lower = static_cast<f32>(sin(position * low));
        *coefficient++ = (upper - lower) / (position * kBandPassPi);
        ++tap;
    }

    mCoefficients[FILTER_ORDER / 2] = (high - low) * (1.0f / kBandPassPi);
    fir->HammingWindow(mCoefficients, FILTER_ORDER);
}

BufferStatus BandPassFir64::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    BandPassFir64 *filter = static_cast<BandPassFir64 *>(plugIn);
    Fir64 *fir = reinterpret_cast<Fir64 *>(reinterpret_cast<char *>(filter) + filter->mFir64Offset);
    const f32 inverseRate = 1.0f / mixer->mpFormat->mfSampleRate;
    f32 frequency = filter->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 * inverseRate * (2.0f * kBandPassPi);
    f32 bandwidth = filter->mAttribute[ATTRIBUTE_SETBANDWIDTH].f32 * inverseRate * (2.0f * kBandPassPi);
    if (frequency < 0.0f)
        frequency = 0.0f;
    if (frequency > kBandPassPi)
        frequency = kBandPassPi;
    if (bandwidth < 0.0f)
        bandwidth = 0.0f;

    const f32 mid = kBandPassPi * 0.5f;
    if ((frequency <= mid && bandwidth > (kBandPassPi - frequency) * 2.0f) ||
        (frequency > mid && bandwidth > frequency * 2.0f))
    {
        const f32 previous = filter->mLastNormalizedFrequency;
        if ((previous > mid || filter->mLastNormalizedBandwidth <= (kBandPassPi - previous) * 2.0f) &&
            (previous <= mid || filter->mLastNormalizedBandwidth <= previous * 2.0f))
            fir->ClearBuffer();
        filter->mLastNormalizedFrequency = frequency;
        filter->mLastNormalizedBandwidth = bandwidth;
    }
    else
    {
        if (frequency != filter->mLastNormalizedFrequency || bandwidth != filter->mLastNormalizedBandwidth)
        {
            filter->CalculateFilterCoefficients(frequency, bandwidth);
            filter->mLastNormalizedFrequency = frequency;
            filter->mLastNormalizedBandwidth = bandwidth;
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
