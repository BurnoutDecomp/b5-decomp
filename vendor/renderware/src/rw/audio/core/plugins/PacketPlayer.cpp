#include "rw/audio/core/plugins/PacketPlayer.h"

#include "rw/audio/core/Decoder.h"
#include "rw/audio/core/DecoderRegistry.h"
#include "rw/audio/core/StackAllocator.h"

#include <cstddef>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

struct EventDescToolSide;
struct EventDescRunTime
{
    int numParameters;
    EventDescToolSide *pEventDescToolSide;
};

// ARTIST 0x82169E8C
const PacketPlayer::DecoderIndexToGuidDesc PacketPlayer::sDecoderGuidLut[] = {
    { 0x50364C30u } // 'P6L0'
};

// ARTIST 0x82F8EBAC
ChannelMapPair PacketPlayer::sChannelMaps[] = {
    { 0, CHANNELMAPVALUE_ANY },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

// ARTIST 0x82F8EBB0: the attribute, then the play, submit and is-packet-done parameters
ParameterDescRunTime PacketPlayer::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_OUTPUT, PARAMETERTYPE_FLOAT64, 0.0, 2251799813685248.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_ENUM, 0.0, 0.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 192000.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 6.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_POINTER, 0.0, 0.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_POINTER, 0.0, 0.0, 0 },
    { PARAMETERDIRECTION_OUTPUT, PARAMETERTYPE_ENUM, 0.0, 1.0, 0 }
};

// ARTIST 0x82F8EC90
EventDescRunTime PacketPlayer::sEventDescRunTime[] = {
    { 3, 0 }, { 0, 0 }, { 1, 0 }, { 2, 0 }
};

// ARTIST 0x82F8ECB0
PlugInDescRunTime PacketPlayer::sPlugInDescRunTime = {
    "PacketPlayer",
    reinterpret_cast<void *>(&PacketPlayer::GetSize),
    &PacketPlayer::CreateInstance,
    reinterpret_cast<void *>(&PacketPlayer::PreProcess),
    reinterpret_cast<void *>(&PacketPlayer::Process),
    sChannelMaps,
    sParameterDescRunTime,
    sEventDescRunTime,
    0, 0,
    GUID,
    0, 0, ATTRIBUTE_MAX, EVENT_MAX_, 0, 1, 0
};

PlugInDescRunTime *PacketPlayer::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

// ARTIST 0x82B9EBB8
u32 PacketPlayer::GetSize(PlugInConfig *pPlugInConfig)
{
    return sizeof(PacketPlayer) + pPlugInConfig->outputChannels * sizeof(f32);
}

// ARTIST 0x82BA6598
bool PacketPlayer::CreateInstance(PlugIn *pPlugIn, void *)
{
    PacketPlayer *pThis = static_cast<PacketPlayer *>(pPlugIn);
    Initialize(pThis, offsetof(PacketPlayer, mAttribute));

    pThis->mTimerAdded = 0;
    pThis->mDeclickBufferOffset = static_cast<u16>(
        ((reinterpret_cast<uintptr_t>(pThis + 1) + 7) & ~7) - reinterpret_cast<uintptr_t>(pThis));

    pThis->mpRequestExternal = static_cast<RequestExternal *>(pThis->mpSystemUseGetSystemAccessor->Alloc(
        sizeof(RequestExternal), "PacketPlayer RequestExternal array", 16, 0));
    if (pThis->mpRequestExternal == 0)
        goto abort;

    pThis->mPlayRequestInfo.state = REQUESTSTATE_FREE;
    pThis->mMaxChannels = pThis->mOutputChannels;
    pThis->mAttribute[ATTRIBUTE_GETTIMEPLAYED].f64 = 0.0;
    pThis->mSubmittedPackets.Reset();
    pThis->mCurrentSamplesPlayed = 0;
    pThis->mPreviousSampleRate = 48000.0f;
    pThis->mNumDeclickSamples = 0;
    pThis->mDcOffsetsGathered = 0;
    pThis->mNextFeedSlotToFill = 0;
    pThis->mNextFeedSlotToFree = 0;

    for (int i = 0; i < MAX_DECODERFEEDS; i++)
    {
        pThis->mFeedDesc[i].feedState = FEEDSTATE_FREE;
        pThis->mFeedDesc[i].pPacket = 0;
    }

    if (pThis->mpSystemUseGetSystemAccessor->mTimerManager.AddTimer(
            &pThis->mTimerHandle, &PacketPlayer::RwacTimerClient, pThis, "PacketPlayer",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
        goto abort;

    pThis->mTimerAdded = 1;
    return true;

abort:
    return false;
}

// ARTIST 0x82B98368
void PacketPlayer::ReleaseEvent()
{
    if (mTimerAdded)
        System::RemoveTimer(mpSystemUseGetSystemAccessor, &mTimerHandle);

    if (mpRequestExternal)
        mpSystemUseGetSystemAccessor->Free(mpRequestExternal, 0);
}

// ARTIST 0x82BA66A0
void PacketPlayer::EventEvent(int event, void *pParameterBuffer)
{
    System *pSystem = mpSystemUseGetSystemAccessor;

    if (event == EVENT_PLAY)
    {
        PlayParams *pParams = static_cast<PlayParams *>(pParameterBuffer);
        PlayCommand *pCommand = static_cast<PlayCommand *>(pSystem->GetCommandSlot(sizeof(PlayCommand)));
        pCommand->handler = &PacketPlayer::PlayHandler;
        pCommand->pObject = this;
        pCommand->sampleFormat = pParams->sampleFormat;
        pCommand->sampleRate = pParams->sampleRate;
        pCommand->numChannels = pParams->numChannels;
    }
    else if (event == EVENT_STOP)
    {
        pSystem->SetHandler(&PacketPlayer::StopHandler, this);
    }
    else if (event == EVENT_SUBMIT)
    {
        SubmitParams *pParams = static_cast<SubmitParams *>(pParameterBuffer);
        SubmitCommand *pCommand = static_cast<SubmitCommand *>(pSystem->GetCommandSlot(sizeof(SubmitCommand)));
        pCommand->handler = &PacketPlayer::SubmitHandler;
        pCommand->pObject = this;
        pCommand->packet = pParams->packet;
    }
    else if (event == EVENT_ISPACKETDONE)
    {
        IsPacketDoneParams *pParams = static_cast<IsPacketDoneParams *>(pParameterBuffer);
        Packet *donePacket = pParams->packet;
        bool pending = false;

        for (Packet *packet = mSubmittedPackets.Head(); packet; packet = packet->GetNext())
        {
            if (packet == donePacket)
            {
                pending = true;
                break;
            }
        }

        if (!pending)
        {
            for (int i = 0; i < MAX_DECODERFEEDS; i++)
            {
                if (mFeedDesc[i].pPacket == donePacket)
                {
                    pending = mFeedDesc[i].feedState != FEEDSTATE_DECODECOMPLETED;
                    break;
                }
            }
        }

        if (pending)
            pParams->isPacketDone = 0.0f;
        else
            pParams->isPacketDone = 1.0f;
    }
}

// ARTIST 0x82BA54F8
int PacketPlayer::PlayHandler(Command *pCommand)
{
    PacketPlayer *pThis;
    PlayCommand *pPlayCommand;
    System::HandlerGetThis(pCommand, &pThis, &pPlayCommand);
    RequestExternal *pRequestExternal = pThis->mpRequestExternal;

    pThis->mPlayRequestInfo.pDecoder = 0;
    pThis->mPlayRequestInfo.sampleFormat = static_cast<u8>(pPlayCommand->sampleFormat);
    pThis->mPlayRequestInfo.sampleRate = pPlayCommand->sampleRate;
    pThis->mPlayRequestInfo.numChannels = static_cast<u8>(pPlayCommand->numChannels);
    pThis->mPlayRequestInfo.state = REQUESTSTATE_QUEUED;

    pRequestExternal->numSamplesFed = 0;
    pRequestExternal->codec = pThis->mPlayRequestInfo.sampleFormat;

    if (!IsPlaying(pThis->mPlayRequestInfo.state))
        pThis->StartPlaying();

    return sizeof(PlayCommand);
}

// ARTIST 0x82B9EBC8
int PacketPlayer::StopHandler(Command *pCommand)
{
    PacketPlayer *pThis = static_cast<PacketPlayer *>(pCommand->pObject);

    XMemSet(&pThis->mPlayRequestInfo, 0, sizeof(PlayRequestInfo));
    pThis->mPlayRequestInfo.state = REQUESTSTATE_COMPLETE;

    Packet *packet = pThis->mSubmittedPackets.Dequeue();
    while (packet)
        packet = pThis->mSubmittedPackets.Dequeue();

    for (int i = 0; i < MAX_DECODERFEEDS; i++)
    {
        pThis->mFeedDesc[i].feedState = FEEDSTATE_FREE;
        pThis->mFeedDesc[i].pPacket = 0;
    }

    pThis->mNextFeedSlotToFill = 0;
    pThis->mNextFeedSlotToFree = 0;
    pThis->mNumDeclickSamples = 16;

    return sizeof(Command);
}

// ARTIST 0x82B9EC88
int PacketPlayer::SubmitHandler(Command *pCommand)
{
    PacketPlayer *pThis;
    SubmitCommand *pSubmitCommand;
    System::HandlerGetThis(pCommand, &pThis, &pSubmitCommand);

    pThis->mSubmittedPackets.Enqueue(pSubmitCommand->packet);

    return sizeof(SubmitCommand);
}

// ARTIST 0x82BA3318
bool PacketPlayer::SubmitNextPacket(DecoderReset resetDecoder)
{
    bool submitted = false;
    int slot;

    while (mSubmittedPackets.Head() != 0)
    {
        if (!GetFeedSlot(&slot))
            break;

        Packet *packet = mSubmittedPackets.Dequeue();
        RequestExternal *pRequestExternal = mpRequestExternal;
        pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
        mFeedDesc[slot].pPacket = packet;

        PlayFeedDesc *pFeedDesc = &mFeedDesc[pRequestExternal->feedSlotLatest];
        pFeedDesc->packetSamplesPlayed = 0;
        pFeedDesc->feedState = FEEDSTATE_FED;
        pFeedDesc->decoderRequestHandle = mPlayRequestInfo.pDecoder->Feed(
            packet->GetData(), packet->GetNumSamples(),
            resetDecoder == RESET_DECODER ? Decoder::FEEDTYPE_NEW : Decoder::FEEDTYPE_CONTINUE, 0, 0, 0);

        submitted = true;
        pRequestExternal->numSamplesFed += packet->GetNumSamples();
    }

    return submitted;
}

// ARTIST 0x82BA5598
void PacketPlayer::RwacTimerClient(void *pContext, f32 timeToNextCall)
{
    PacketPlayer *pThis = static_cast<PacketPlayer *>(pContext);

    if (pThis->mpVoice->mucState == 2)
        return;

    pThis->FeedCleanup();

    if (!IsPlaying(pThis->mPlayRequestInfo.state))
    {
        pThis->mAttribute[ATTRIBUTE_GETTIMEPLAYED].f64 = 0.0;
        return;
    }

    pThis->mAttribute[ATTRIBUTE_GETTIMEPLAYED].f64 =
        static_cast<f64>(pThis->mCurrentSamplesPlayed) / pThis->mPlayRequestInfo.sampleRate;

    while (IsPlaying(pThis->mPlayRequestInfo.state) &&
           pThis->mFeedDesc[pThis->mNextFeedSlotToFill].feedState == FEEDSTATE_FREE)
    {
        if (pThis->mPlayRequestInfo.state == REQUESTSTATE_QUEUED)
        {
            if (!pThis->StartPlaying())
                break;
            pThis->mPlayRequestInfo.state = REQUESTSTATE_FEEDING;
        }

        if (pThis->mPlayRequestInfo.state == REQUESTSTATE_FEEDING &&
            pThis->mFeedDesc[pThis->mNextFeedSlotToFill].feedState == FEEDSTATE_FREE)
        {
            if (!pThis->SubmitNextPacket(DONT_RESET_DECODER))
                break;
        }
    }
}

// ARTIST 0x82B9ECC0
void PacketPlayer::FeedCleanup()
{
    for (int i = 0; i < MAX_DECODERFEEDS; i++)
    {
        if (mFeedDesc[i].feedState == FEEDSTATE_DECODECOMPLETED &&
            mPlayRequestInfo.pDecoder->GetSamplesRemaining(mFeedDesc[i].decoderRequestHandle) == 0)
        {
            mFeedDesc[i].feedState = FEEDSTATE_FREE;
            mFeedDesc[i].pPacket = 0;
        }
    }
}

// ARTIST 0x82B9ED38
bool PacketPlayer::GetFeedSlot(int *pSlot)
{
    if (mFeedDesc[mNextFeedSlotToFill].feedState == FEEDSTATE_FREE)
    {
        *pSlot = mNextFeedSlotToFill;
        u8 nextSlot = static_cast<u8>(mNextFeedSlotToFill + 1);
        if (nextSlot == MAX_DECODERFEEDS)
            nextSlot = 0;
        mNextFeedSlotToFill = nextSlot;
        return true;
    }
    return false;
}

// Inlined in StartPlaying (ARTIST 0x82BA3434..0x82BA344C)
inline void *PacketPlayer::GetDecoderHandle(DecoderRegistry *pDecoderRegistry, int codec)
{
    return pDecoderRegistry->GetDecoderHandle(sDecoderGuidLut[codec].guid);
}

// ARTIST 0x82BA3408
bool PacketPlayer::StartPlaying()
{
    System *pSystem = mpSystemUseGetSystemAccessor;
    bool started = false;
    RequestExternal *pRequestExternal = mpRequestExternal;

    pSystem->Lock();

    DecoderRegistry *pDecoderRegistry = System::GetDecoderRegistry(mpSystemUseGetSystemAccessor);
    void *decoderHandle = GetDecoderHandle(pDecoderRegistry, pRequestExternal->codec);
    mPlayRequestInfo.pDecoder = pDecoderRegistry->DecoderFactory(
        decoderHandle, mPlayRequestInfo.numChannels, MAX_DECODERFEEDS, mpSystemUseGetSystemAccessor);
    if (mPlayRequestInfo.pDecoder)
    {
        mPlayRequestInfo.decoderInstanceSize = static_cast<u16>(mPlayRequestInfo.pDecoder->GetInstanceSize());
        SubmitNextPacket(RESET_DECODER);
        started = true;
    }

    pSystem->Unlock();
    return started;
}

// ARTIST 0x82B983C0
BufferStatus PacketPlayer::Declick(Mixer *pMixer)
{
    f32 *__restrict pDeclickBuffer = GetDeclickBuffer();
    SampleBuffer *pDst = pMixer->mpDstBuffer;
    u32 numDeclickSamples = mNumDeclickSamples;
    u32 numSamples = numDeclickSamples < mSamplesRequested ? numDeclickSamples : mSamplesRequested;

    for (u32 channel = 0; channel < mOutputChannels; channel++)
    {
        f32 *__restrict pDstData = pDst->LockChannel(channel);
        f32 delta = pDeclickBuffer[channel] * (1.0f / static_cast<int>(numDeclickSamples));
        for (u32 i = 0; i < numSamples; i++)
        {
            pDeclickBuffer[channel] -= delta;
            pDstData[i] = pDeclickBuffer[channel];
        }
    }

    mNumDeclickSamples = static_cast<u8>(numDeclickSamples - numSamples);
    pMixer->SwapBuffers();
    pMixer->mbChannelCount = mOutputChannels;
    pMixer->mfSampleRate = mPreviousSampleRate;
    pMixer->mNumSamples = numSamples;

    if (mNumDeclickSamples == 0)
        mDcOffsetsGathered = 0;

    return BUFFERSTATUS_AVAILABLE;
}

// ARTIST 0x82B984D8
int PacketPlayer::PreProcess(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity, int outputSamplesRequested)
{
    static_cast<PacketPlayer *>(pPlugIn)->mSamplesRequested = static_cast<u16>(outputSamplesRequested);
    return 0;
}

// ARTIST 0x82B9ED88
BufferStatus PacketPlayer::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    PacketPlayer *pThis = static_cast<PacketPlayer *>(pPlugIn);

    if (pThis->mNumDeclickSamples && pThis->mDcOffsetsGathered)
        return pThis->Declick(pMixer);

    StackMemoryHandle decoderHandle = { 0, 0 };
    int samplesDecoded = 0;
    pThis->mpLoadedDecoder = 0;

    int samplesRemaining;
    int samplesToDecode;

    if (!IsPlaying(pThis->mPlayRequestInfo.state))
        goto abort;

    if (pThis->mPlayRequestInfo.sampleRate != pThis->mPreviousSampleRate ||
        pThis->mPlayRequestInfo.numChannels != pThis->mOutputChannels)
    {
        pMixer->mNumSamples = 0;
        pMixer->mbChannelCount = pThis->mPlayRequestInfo.numChannels;
        pMixer->mfSampleRate = pThis->mPlayRequestInfo.sampleRate;
        pThis->mPreviousSampleRate = pThis->mPlayRequestInfo.sampleRate;
        pThis->mOutputChannels = pThis->mPlayRequestInfo.numChannels;
        return BUFFERSTATUS_AVAILABLE;
    }

    while (pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FREE &&
           pThis->mNextFeedSlotToFree != pThis->mNextFeedSlotToFill)
    {
        u8 nextSlot = pThis->mNextFeedSlotToFree;
        if (++nextSlot == MAX_DECODERFEEDS)
            nextSlot = 0;
        pThis->mNextFeedSlotToFree = nextSlot;
    }

    if (pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState != FEEDSTATE_FED)
        goto abort;

    pThis->mpSystemUseGetSystemAccessor->GetStackAllocator()->Alloc(&decoderHandle,
                                                                     pThis->mPlayRequestInfo.decoderInstanceSize);

    pThis->mpLoadedDecoder = pThis->mPlayRequestInfo.pDecoder;
    samplesRemaining = pThis->mpLoadedDecoder->GetSamplesRemaining(
        pThis->mFeedDesc[pThis->mNextFeedSlotToFree].decoderRequestHandle);

    samplesToDecode = pThis->mSamplesRequested;
    if (samplesToDecode >= samplesRemaining)
        samplesToDecode = samplesRemaining;

    samplesDecoded = pThis->mpLoadedDecoder->Decode(
        reinterpret_cast<DecoderBuffer *>(pMixer->mpDstBuffer), samplesToDecode);

    pMixer->SwapBuffers();
    pMixer->mNumSamples = samplesDecoded;
    pMixer->mbChannelCount = pThis->mPlayRequestInfo.numChannels;
    pMixer->mfSampleRate = pThis->mPlayRequestInfo.sampleRate;

    pThis->mCurrentSamplesPlayed += samplesDecoded;
    pThis->mFeedDesc[pThis->mNextFeedSlotToFree].packetSamplesPlayed += samplesDecoded;
    samplesRemaining -= samplesDecoded;

    while (samplesRemaining == 0 &&
           pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FED)
    {
        pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState = FEEDSTATE_DECODECOMPLETED;

        u8 nextSlot = pThis->mNextFeedSlotToFree;
        if (++nextSlot == MAX_DECODERFEEDS)
            nextSlot = 0;
        pThis->mNextFeedSlotToFree = nextSlot;

        if (pThis->mpLoadedDecoder &&
            pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FED)
        {
            samplesRemaining = pThis->mpLoadedDecoder->GetSamplesRemaining(
                pThis->mFeedDesc[pThis->mNextFeedSlotToFree].decoderRequestHandle);
        }
    }

abort:
    if (pThis->mpLoadedDecoder)
    {
        pThis->mpLoadedDecoder = 0;
        if (decoderHandle.pMem)
            pThis->mpSystemUseGetSystemAccessor->GetStackAllocator()->Free(&decoderHandle);
    }

    pMixer->mbChannelCount = pThis->mOutputChannels;
    pMixer->mfSampleRate = pThis->mPreviousSampleRate;

    if (samplesDecoded == 0 && pThis->mSamplesRequested)
        return BUFFERSTATUS_UNAVAILABLE;

    if (samplesDecoded)
    {
        SampleBuffer *pSrc = pMixer->mpSrcBuffer;
        u8 numChannels = pMixer->mbChannelCount < pThis->mMaxChannels ? pMixer->mbChannelCount : pThis->mMaxChannels;
        f32 *pDeclickBuffer = pThis->GetDeclickBuffer();
        for (u32 channel = 0; channel < numChannels; channel++)
            pDeclickBuffer[channel] = pSrc->LockChannel(channel)[samplesDecoded - 1];
        pThis->mDcOffsetsGathered = 1;
    }
    else
    {
        pMixer->mNumSamples = 0;
    }

    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
