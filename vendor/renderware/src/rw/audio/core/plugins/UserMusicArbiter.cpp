#include "rw/audio/core/plugins/UserMusicArbiter.h"

#include <new>
#include <xtl.h>
#include <xmp.h>

namespace rw
{
namespace audio
{
namespace core
{

void *UserMusicArbiter::mNotificationListener = 0;
u8 UserMusicArbiter::mPreviousTitleHasControl = 1;

ChannelMapPair UserMusicArbiter::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

PlugInDescRunTime UserMusicArbiter::sPlugInDescRunTime = {
    "UserMusicArbiter",
    reinterpret_cast<void *>(&UserMusicArbiter::GetSize),
    &UserMusicArbiter::CreateInstance,
    0,
    reinterpret_cast<void *>(&UserMusicArbiter::Process),
    sChannelMaps,
    0, 0, 0, 0,
    GUID,
    4, 0, 0, 0, 0, 0, 0
};

PlugInDescRunTime *UserMusicArbiter::GetPlugInDescRunTime()
{
    if (!mNotificationListener)
    {
        mNotificationListener = XNotifyCreateListener(XNOTIFY_XMP);
        BOOL hasControl;
        XMPTitleHasPlaybackControl(&hasControl);
        mPreviousTitleHasControl = hasControl != FALSE;
    }
    return &sPlugInDescRunTime;
}

u32 UserMusicArbiter::GetSize(PlugInConfig *)
{
    return sizeof(UserMusicArbiter);
}

#if defined(_XBOX) && defined(_MSC_VER)
// Both Xbox 360 builds keep one factory return and the scalar sample loop.
#pragma optimize("s", on)
#endif
bool UserMusicArbiter::CreateInstance(PlugIn *plugIn, void *)
{
    new (plugIn) UserMusicArbiter;
    return true;
}

void UserMusicArbiter::SourceScaling(f32 startVolume, f32 endVolume, Mixer *mixer)
{
    if (startVolume == 1.0f && endVolume == 1.0f)
        return;

    SampleBuffer *source = mixer->mpSrcBuffer;
    const f32 step = (endVolume - startVolume) * (1.0f / Mixer::KU_FRAME_SIZE);
    for (u32 channel = 0; channel < mOutputChannels; ++channel)
    {
        f32 *sample = source->LockChannel(channel);
        f32 gain = startVolume;
        for (int remaining = Mixer::KU_FRAME_SIZE; remaining; --remaining)
        {
            gain += step;
            *sample = *sample * gain;
            ++sample;
        }
    }
}

BufferStatus UserMusicArbiter::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    UserMusicArbiter *arbiter = static_cast<UserMusicArbiter *>(plugIn);
    SampleBuffer *source = mixer->mpSrcBuffer;
    u8 hasControl = mPreviousTitleHasControl;
    DWORD id;
    ULONG_PTR controller;
    if (XNotifyGetNext(mNotificationListener, XN_XMP_PLAYBACKCONTROLLERCHANGED, &id, &controller) &&
        id == XN_XMP_PLAYBACKCONTROLLERCHANGED)
        hasControl = static_cast<u8>(controller);

    if (hasControl != mPreviousTitleHasControl)
    {
        if (hasControl)
            arbiter->SourceScaling(0.0f, 1.0f, mixer);
        else
            arbiter->SourceScaling(1.0f, 0.0f, mixer);
        mPreviousTitleHasControl = hasControl;
    }
    else if (!mPreviousTitleHasControl)
    {
        for (u32 channel = 0; channel < arbiter->mOutputChannels; ++channel)
            XMemSet(source->LockChannel(channel), 0, sizeof(f32) * Mixer::KU_FRAME_SIZE);
    }
    return BUFFERSTATUS_AVAILABLE;
}

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

} // namespace core
} // namespace audio
} // namespace rw
