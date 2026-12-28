#pragma once

#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/Packet.h"
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/TimerHandle.h"
#include "rw/audio/core/Voice.h"

namespace rw
{
namespace audio
{
namespace core
{

class Decoder;
class DecoderRegistry;
struct EventDescRunTime;

// Source plug-in that plays a queue of caller-owned sample packets.
// Declarations and members: X360 audio PDB (plugins/packetplayer.h, size 0x170); layout confirmed by ARTIST 0x82BA6598.
class PacketPlayer : public PlugIn
{
public:
    // Declared inline in the X360 audio PDB (line 323 of its header); the destructor is the compiler's.
    PacketPlayer() {}

    static const u32 GUID = 0x50506C30u; // 'PPl0'

    enum Attribute
    {
        ATTRIBUTE_GETTIMEPLAYED,
        ATTRIBUTE_MAX
    };
    enum EventId
    {
        EVENT_PLAY,
        EVENT_STOP,
        EVENT_SUBMIT,
        EVENT_ISPACKETDONE,
        EVENT_MAX_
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

    struct PlayParams
    {
        f32 sampleFormat; // 0x00
        f32 sampleRate;   // 0x04
        f32 numChannels;  // 0x08
    };
    struct SubmitParams
    {
        Packet *packet; // 0x00
    };
    struct IsPacketDoneParams
    {
        Packet *packet;   // 0x00
        f32 isPacketDone; // 0x04
    };

    static PlugInDescRunTime *GetPlugInDescRunTime();
    static int PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamplesRequested);
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity);
    static void RwacTimerClient(void *pContext, f32 timeToNextCall);

private:
    static const u8 MAX_DECODERFEEDS = 20;

    enum RequestState
    {
        REQUESTSTATE_FREE,
        REQUESTSTATE_QUEUED,
        REQUESTSTATE_FEEDING,
        REQUESTSTATE_FEEDCOMPLETE,
        REQUESTSTATE_COMPLETE
    };
    enum FeedState
    {
        FEEDSTATE_FREE,
        FEEDSTATE_FED,
        FEEDSTATE_DECODECOMPLETED
    };
    enum DecoderReset
    {
        DONT_RESET_DECODER,
        RESET_DECODER
    };

    struct PlayFeedDesc
    {
        Packet *pPacket;         // 0x00
        int packetSamplesPlayed; // 0x04
        u8 decoderRequestHandle; // 0x08
        u8 feedState;            // 0x09
    };
    struct RequestExternal
    {
        int numSamplesFed; // 0x00
        u8 codec;          // 0x04
        u8 feedSlotLatest; // 0x05
    };
    struct PlayRequestInfo
    {
        Decoder *pDecoder;       // 0x00
        f32 sampleRate;          // 0x04
        u16 decoderInstanceSize; // 0x08
        u8 state;                // 0x0A
        u8 numChannels;          // 0x0B
        u8 sampleFormat;         // 0x0C
    };
    struct DecoderIndexToGuidDesc
    {
        u32 guid;
    };
    struct PlayCommand : Command
    {
        f32 sampleFormat; // 0x08
        f32 sampleRate;   // 0x0C
        f32 numChannels;  // 0x10
    };
    struct SubmitCommand : Command
    {
        Packet *packet; // 0x08
    };

    static u32 GetSize(PlugInConfig *pPlugInConfig);
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);

    virtual void ReleaseEvent();
    virtual void EventEvent(int event, void *pParameterBuffer);
    virtual unsigned int GetPpuTicksEvent() const { return mTimerHandle.mCpuTicks; }

    static int PlayHandler(Command *pCommand);
    static int StopHandler(Command *pCommand);
    static int SubmitHandler(Command *pCommand);

    f32 *GetDeclickBuffer() { return reinterpret_cast<f32 *>(reinterpret_cast<char *>(this) + mDeclickBufferOffset); }
    void *GetDecoderHandle(DecoderRegistry *pDecoderRegistry, int codec);
    bool SubmitNextPacket(DecoderReset resetDecoder);
    bool StartPlaying();
    BufferStatus Declick(Mixer *pMixer);
    static bool IsPlaying(u8 inputState)
    {
        RequestState state = static_cast<RequestState>(inputState);
        return state != REQUESTSTATE_COMPLETE && state != REQUESTSTATE_FREE;
    }
    void FeedCleanup();
    bool GetFeedSlot(int *pSlot);

    static const DecoderIndexToGuidDesc sDecoderGuidLut[];
    static ChannelMapPair sChannelMaps[];
    static ParameterDescRunTime sParameterDescRunTime[];
    static EventDescRunTime sEventDescRunTime[];
    static PlugInDescRunTime sPlugInDescRunTime;

    Attribute_t mAttribute[ATTRIBUTE_MAX];      // 0x28
    TimerHandle mTimerHandle;                   // 0x30
    RequestExternal *mpRequestExternal;         // 0x48
    PlayFeedDesc mFeedDesc[MAX_DECODERFEEDS];   // 0x4C
    Decoder *mpLoadedDecoder;                   // 0x13C
    PacketQueue mSubmittedPackets;              // 0x140
    PlayRequestInfo mPlayRequestInfo;           // 0x148
    int mCurrentSamplesPlayed;                  // 0x158
    f32 mPreviousSampleRate;                    // 0x15C
    u16 mSamplesRequested;                      // 0x160
    u16 mDeclickBufferOffset;                   // 0x162
    u8 mMaxChannels;                            // 0x164
    u8 mDcOffsetsGathered;                      // 0x165
    u8 mNumDeclickSamples;                      // 0x166
    u8 mNextFeedSlotToFill;                     // 0x167
    u8 mNextFeedSlotToFree;                     // 0x168
    u8 mTimerAdded;                             // 0x169
};

} // namespace core
} // namespace audio
} // namespace rw
