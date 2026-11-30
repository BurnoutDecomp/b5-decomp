#pragma once

#include "rw/audio/core/FastFirEngine.h"
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/PlugIn.h"

namespace rw
{
namespace audio
{
namespace core
{

struct EventDescRunTime;

class ReverbIR1 : public PlugIn
{
public:
    static const u32 GUID = 0x52495231u;
    static PlugInDescRunTime *GetPlugInDescRunTime();
    static BufferStatus Process(PlugIn *plugIn, Mixer *mixer, bool discontinuity);

    enum EventId
    {
        EVENT_APPLYREVERB,
        EVENT_STOPREVERB
    };

    struct ReverbParams
    {
        void *pReverbIRFile;
    };

private:
    static u32 GetSize(PlugInConfig *config);
    static bool CreateInstance(PlugIn *plugIn, void *constructorParams);
    virtual void EventEvent(int event, void *parameterBuffer);
    void Configure(int firFilterNumber);
    static int ApplyReverbHandler(Command *command);
    static int StopReverbHandler(Command *command);

    struct ApplyReverbCommand : public Command
    {
        void *pReverbIRFile;
    };

    struct Request
    {
        void *pReverbIRFile;
    };

    struct FilterInfo
    {
        s32 id;
        s32 version;
        s32 numChannels;
        s32 numSamplesPerChannel;
        s32 sampleRate;
        s32 samplesPerBlock;
        s32 samplesPerBlockRetained;
        s32 samplesPerFFTRetained;
        s32 bigEndian;
        s16 *pFilter;
    };

    enum FilterState
    {
        FILTERSTATE_OFF,
        FILTERSTATE_ON
    };

    enum { MAX_NUMBER_OF_FASTFIRS = 1 };

    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static EventDescRunTime sEventDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    Request mRequest;
    FilterInfo mFilter[MAX_NUMBER_OF_FASTFIRS];
    FastFirEngine mFastFirEngine[MAX_NUMBER_OF_FASTFIRS];
    s32 *mpFilterBigEndianField;
    FilterState mFilterState;
};

} // namespace core
} // namespace audio
} // namespace rw
