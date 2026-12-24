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

// Changes the duration of the sound without its pitch: it overlaps windows of the input at the delay where they
// correlate best. Declarations and members: X360 audio PDB (plugins/timestretch.h, size 0x80); layout confirmed by
// ARTIST 0x82BA4778.
class TimeStretch : public PlugIn
{
public:
    static const u32 GUID = 0x54537430u; // 'TSt0'

    enum MultiChannelMode
    {
        MULTICHANNELMODE_INDEPENDENT_CHANNELS,
        MULTICHANNELMODE_COMBINED_CHANNELS,
        MULTICHANNELMODE_MAX
    };
    enum Efficiency
    {
        EFFICIENCY_1 = 1,
        EFFICIENCY_2 = 2,
        EFFICIENCY_3 = 4,
        EFFICIENCY_4 = 8,
        EFFICIENCY_5 = 12,
        EFFICIENCY_6 = 16,
        EFFICIENCY_7 = 20,
        EFFICIENCY_8 = 24,
        EFFICIENCY_9 = 28,
        EFFICIENCY_10 = 32
    };
    enum Attribute
    {
        ATTRIBUTE_STRETCHRATIO,
        ATTRIBUTE_MAX
    };

    struct ConstructorParams
    {
        f32 windowSize;       // 0x00
        f32 multiChannelMode; // 0x04
        f32 efficiency;       // 0x08
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static int PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamplesRequested);
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);

private:
    static const int INPUTBUFFERWINDOWS = 2;
    static const int OUTPUTBUFFERWINDOWS = 3;
    static const int FADEOUT_SAMPLES_MAX = 16;
    static const f32 WINDOWSIZEDEFAULT;
    static const f32 STRETCHRATIODEFAULT;

    enum TSState
    {
        TSSTATE_NOTSTRETCHING,
        TSSTATE_STRETCHING,
        TSSTATE_FLUSHING_UNSYNCD,
        TSSTATE_FLUSHING_SYNCD,
        TSSTATE_MAX
    };

    struct TSChanData
    {
        f32 sampleError;                    // 0x00
        f32 *pInBuffer[INPUTBUFFERWINDOWS]; // 0x04
        f32 *pOutBuffer;                    // 0x0C
        int peakCorrDelay;                  // 0x10
        int outputSamplesBuffered;          // 0x14
        int outputBufferStart;              // 0x18
    };
    struct AutoCorrData
    {
        f32 autoCorr;   // 0x00
        int delay;      // 0x04
        bool dataValid; // 0x08
    };

    static u32 GetSize(PlugInConfig *pPlugInConfig);
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);

    virtual void ReleaseEvent();

    // ARTIST 0x82B98310: the window in samples, rounded to a multiple of eight.
    static int CalcWindowSizeInSamples(f32 windowSize, f32 sampleRate)
    {
        int windowSizeSamples = static_cast<int>(windowSize * sampleRate * 0.001f);

        if (windowSizeSamples % 8 != 0)
        {
            int roundedDown = windowSizeSamples & ~7;
            if (windowSizeSamples - roundedDown > 4)
                windowSizeSamples = roundedDown + 8;
            else
                windowSizeSamples = roundedDown;
        }
        return windowSizeSamples;
    }

    TSChanData *GetTSChanData()
    {
        return reinterpret_cast<TSChanData *>(reinterpret_cast<char *>(this) + mTSChanDataOffset);
    }

    void MoveInputDataToBuffers(f32 **pLoadedInBuf, f32 **pLoadedCombinedInBuf, int firstCopySamples,
                                int secondCopySamples, int inputBufferSamples, f32 *pSrc, bool firstChannel);
    void CrossFade(f32 *pSrc1, f32 *pSrc2, f32 *pDst, int delta);
    int DetermineAction(TSChanData *pTSChanData);
    void ApplyAction(f32 *pInBuf1, f32 *pInBuf2, f32 *pOutBuf, TSChanData *pTSChanData, int delta);
    int TransferData(f32 *pSrc, TSChanData *pTSChanData, int outputSamples, f32 *pOutputData);
    void UpdateLatencyAndDecay();
    void Reset();
    f32 Correlate(f32 *pIn1, f32 *pIn2, int numSamples);
    int FindCorrPeak(f32 *pInWindow0, f32 *pInWindow1);
    f32 CalcNormdCorr(f32 *pInWindow0, f32 *pInWindow1, int delay, AutoCorrData *pAutoCorrData);
    void CalcAutocorr(f32 *pInWindow0, f32 *pInWindow1, int delay, AutoCorrData *pAutoCorrData);

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    f32 *mpBufferStart;                         // 0x24
    f32 *mpCombinedInBuffer[INPUTBUFFERWINDOWS]; // 0x28
    void *mpBuffers;                            // 0x30
    Attribute_t mAttribute[ATTRIBUTE_MAX];      // 0x38
    int mMultiChannelMode;                      // 0x40
    f32 mStretchRatio;                          // 0x44
    f32 mWindowSize;                            // 0x48
    int mWindowSizeSamples;                     // 0x4C
    int mOutputBufferSizeSamples;               // 0x50
    int mCoarseCorrGranularity;                 // 0x54
    u32 mNumChannels;                           // 0x58
    int mInputBufferSamples;                    // 0x5C
    int mOutputSamplesRequested;                // 0x60
    int mInputSamplesRequested;                 // 0x64
    int mMinOutputSamplesAvailable;             // 0x68
    TSState mTSState;                           // 0x6C
    int mPeakCorrChannel;                       // 0x70
    int mOutputBufferSize;                      // 0x74
    int mInputBufferWindowSize;                 // 0x78
    u8 mOldestInBuffer;                         // 0x7C
    u16 mTSChanDataOffset;                      // 0x7E
};

} // namespace core
} // namespace audio
} // namespace rw
