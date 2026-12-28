#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/TimerHandle.h"
#include "rw/audio/core/Voice.h"

namespace rw
{
namespace audio
{
namespace core
{

struct EventDescRunTime;

// Records the voice at the caller's rate and channel count, and hands each block of 16-bit samples to a callback.
// Declarations and members: X360 audio PDB (plugins/samplecapture.h, size 0x80); layout confirmed by ARTIST 0x82B9FC08.
class SampleCapture : public PlugIn
{
public:
    // Declared inline in the X360 audio PDB (line 103 of its header); the destructor is the compiler's.
    SampleCapture() {}

    static const u32 GUID = 0x53637030u; // 'Scp0'

    typedef void (*RecordingCallbackFunc)(void *pBuffer, u32 numBytes, void *pUserData);

    enum Attribute
    {
        ATTRIBUTE_ISRECORDING,
        ATTRIBUTE_MAX
    };
    enum EventId
    {
        EVENT_START,
        EVENT_STOP
    };
    enum Format
    {
        FORMAT_16BIT_INT_LE,
        FORMAT_MAX
    };
    enum Boolean
    {
        BOOLEAN_FALSE,
        BOOLEAN_TRUE,
        BOOLEAN_MAX
    };
    enum
    {
        NUM_STARTPARAMS = 5,
        NUM_STOPPARAMS = 0
    };

    struct IsRecordingParams
    {
        f32 isRecording; // 0x00
    };
    struct StartParams
    {
        f32 samplingRate;               // 0x00
        f32 numChannels;                // 0x04
        f32 samplingFormat;             // 0x08
        RecordingCallbackFunc callback; // 0x0C
        void *userData;                 // 0x10
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);

private:
    static const u32 MAX_OUTPUTSIZE = 0x2000;
    static const u8 MAX_RESAMPLE_RATIO = 4;
    static const u8 MAX_RESAMPLE_HISTORY = 6;

    static u32 GetSize(PlugInConfig *pPlugInConfig);
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);

    virtual void ReleaseEvent();
    virtual void EventEvent(int event, void *pParameterBuffer);
    virtual unsigned int GetPpuTicksEvent() const { return mTimerHandle.mCpuTicks; }

    static void RwacTimerClient(void *pContext, f32 timeToNextCall);
    static int StartHandler(Command *pCommand);
    static int StopHandler(Command *pCommand);

    f32 *GetHistoryBuffer() { return reinterpret_cast<f32 *>(reinterpret_cast<char *>(this) + mHistoryBufferOffset); }
    u32 GetOutputSamples(u32 totalInputSamples);
    void SetResampleIncrement(f32 resampleRatio);

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static EventDescRunTime sEventDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    TimerHandle mTimerHandle;              // 0x24
    Attribute_t mAttribute[ATTRIBUTE_MAX]; // 0x40
    f32 mSamplingRate;                     // 0x48
    u32 mNumChannels;                      // 0x4C
    u32 mSamplingFormat;                   // 0x50
    RecordingCallbackFunc mCallback;       // 0x54
    void *mUserData;                       // 0x58
    f32 mRequestedResampleRatio;           // 0x5C
    u32 mNumResampledSamples;              // 0x60
    u32 mIncr16_16;                        // 0x64
    u32 mAcc16_16;                         // 0x68
    u32 mSizeOfBuffer;                     // 0x6C
    u32 mNumBytesBuffered;                 // 0x70
    u16 mHistoryBufferOffset;              // 0x74
    u16 mSizeOfSample;                     // 0x76
    s16 *mpBuf;                            // 0x78
    u8 mCurrentHistorySamples;             // 0x7C
    u8 mTargetHistorySamples;              // 0x7D
    u8 mTimerAdded;                        // 0x7E
};

} // namespace core
} // namespace audio
} // namespace rw
