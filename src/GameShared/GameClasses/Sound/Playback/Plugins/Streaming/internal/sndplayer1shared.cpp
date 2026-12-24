#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/Plugins/Streaming/internal/sndplayer1shared.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"  // CgsCore::MemCpy (DWARF MemCpy; ARTIST calls XMemCpy)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Sound/Playback/Plugins/Streaming/CgsStreamingPlugin.h"
#include "rw/audio/core/Decoder.h"
#include "rw/audio/core/DecoderRegistry.h"
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/TimerManager.h"
#include "rw/audio/core/Voice.h"

#include <cstring>
#include <new>
#include <ppcintrinsics.h>

CgsSound::Playback::IStreamProvider::StreamSpec::StreamSpec() {}

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x8268CD20
//   (rw::audio::core::SndPlayer1_CgsStreamMod::AdvanceCurrentRequest)
//
// Advances the "current request" cursor around the request ring, then caches the
// new current request's parameters into the mCurrentRequest* fields -- but only if
// that request is still active (state is neither COMPLETE(4) nor FREE(0)). When
// the request is inactive, handle/sampleRate keep their previous values and only
// samplesPlayed/numSamples are cleared -- matching the asm exactly.
//
//   asm: lbz 0x181 (+1, wrap vs lbz 0x182) -> stb 0x181
//        stw 0, 0x158 ; stw 0, 0x15C
//        entry = this + lhz(0x17C) + current*32          (rotlwi r9,r9,5)
//        lbz entry+0x1E; ==4 || ==0 -> return
//        stw 0, 0x158
//        lfs/stfs entry+0xC  -> 0x150   (float request handle)
//        lfs/stfs entry+0x10 -> 0x154   (float sample rate)
//        lwz/stw entry+0x14 -> 0x15C   (numSamples)
//
// (2026-08-25, audio-faithfulness wave 2: the former TU-local member-less rival
// struct + raw byte-offset transliteration is retired; the single header home
// carries the PDB-named layout and this body reads it BY NAME. The console *32
// entry stride is sizeof(RequestInternal) over the runtime-seeded
// mRequestInternalOffset tail walk on the host.)

namespace rw { namespace audio { namespace core {

    // X360 dword_82FFBA08 (see the header note). Null until the RWAC init stage
    // seeds "SOUND\\STREAMS\\".
    const char* SndPlayer1_CgsStreamMod::spPathPrefix = 0;
    // X360 off_82FFBA0C: the stream provider, published by Module::Prepare.
    CgsSound::Playback::IStreamProvider* SndPlayer1_CgsStreamMod::spStreamProvider = 0;

    void SndPlayer1_CgsStreamMod::AdvanceCurrentRequest()
    {
        ++mCurrentRequest;
        if (mCurrentRequest == mMaxRequests)
            mCurrentRequest = 0;

        const RequestInternal *lpRequest = GetRequestInternal(mCurrentRequest);
        mCurrentRequestSamplesPlayed = 0;
        mCurrentRequestNumSamples = 0;

        if (IsRequestActive(lpRequest->state))
        {
            mCurrentRequestSamplesPlayed = 0;
            mCurrentRequestHandle = lpRequest->requestHandle;
            mCurrentRequestSampleRate = lpRequest->sampleRate;
            mCurrentRequestNumSamples = lpRequest->numSamples;
        }
    }

}}}

// =====================================================================================
// PHASE E (2026-08-29) -- the complete game streaming-player plug-in.
//
// Decode report: progress/scratch_dossiers/streammod_gainarray_decode_codex.md (TARGET 1).
// =====================================================================================

#include "rw/audio/core/BitGetter.h" // the packed-header bit reader
#define CGS_ARTIST_SNDPLAYER1SHARED_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Plugins/Streaming/internal/sndplayer1.cpp"
namespace rw { namespace audio { namespace core {

namespace
{
    // rwaudiocore pbase.h:128
    template <class T>
    inline T AlignUp(T value, unsigned int alignment)
    {
        uintptr_t mask = alignment - 1;
        return static_cast<T>((value + mask) & ~mask);
    }
    // rwaudiocore ibase.h:168
    template <class T>
    inline T IncrementCircularIndex(T index, T maxIndex)
    {
        ++index;
        return index == maxIndex ? static_cast<T>(0) : index;
    }

    struct PlayParams
    {
        f64 startTime;
        f64 streamFileOffset;
        const char* pStreamFilePath;
        void* pRamData;
        u32 streamPoolGuid;
        f32 expelMode;
        f32 requestHandle;
    };

    struct IsRequestDoneParams
    {
        f32 requestHandle;
        f32 isRequestDone;
    };

    struct GetRequestBufferedParams
    {
        f32 requestHandle;
        f32 streamBytesBuffered;
        f32 isFullyBuffered;
    };

    struct ModifyStartTimeParams
    {
        f64 newStartTime;
        f32 requestHandle;
    };

    struct JStrModifyStartTimeCommand : Command
    {
        f64 startTime;
        f32 requestHandle;
    };

    struct JStrPlayCommand : Command
    {
        f64 startTime;
        f64 streamFileOffset;
        u32 streamPoolGuid;
        void* pRamData;
        u16 recordBytes;
        u8 expelMode;
        u8 pad;
        f32 requestHandle;
    };
}

// -------------------------------------------------------------------------------------
// GetSize @0x826A4210 -- the stage-carve stride. The constructor parameter's first float
// is the request-ring depth (default 1); the config's +8 byte is the channel count.
// -------------------------------------------------------------------------------------
// rw::audio::core::LinearAllocAddSize: rwaudiocore's inline (DWARF rwaudiocore/3.03.00
// source/cmn/ibase.h:54, `void LinearAllocAddSize(unsigned int&, unsigned int, unsigned int)`;
// that private package header is not in the tree, so the inline lives with its one user).
// Body from ARTIST GetSize 0x826A4238..0x826A424C: the running size is aligned first and the
// block added after it (no trailing align of the last block).
inline void LinearAllocAddSize(unsigned int& totalSize, unsigned int size, unsigned int alignment)
{
    totalSize = ((totalSize + alignment - 1) & ~(alignment - 1)) + size;
}

// ibase.h:63: place a block of `size` bytes at the next aligned address and move the block
// pointer past it (ARTIST CreateInstance 0x826EA55C..0x826EA588).
template <class TAddress, class TMemBlock>
inline void LinearAlloc(TAddress& addr, TMemBlock& memBlock, unsigned int size, unsigned int alignment)
{
    addr = (memBlock + alignment - 1) & ~static_cast<TMemBlock>(alignment - 1);
    memBlock = addr + size;
}

// endian.h:258: store a value in big-endian byte order (ARTIST SubmitChunk
// 0x826C3944..0x826C39BC copies the four bytes one at a time).
template <class TDst, class TSrc>
inline void PutUB(const TDst& dst, const TSrc& src)
{
    unsigned char* pDst = reinterpret_cast<unsigned char*>(const_cast<TDst*>(&dst));
    const unsigned char* pSrc = reinterpret_cast<const unsigned char*>(&src);
    pDst[0] = pSrc[0];
    pDst[1] = pSrc[1];
    pDst[2] = pSrc[2];
    pDst[3] = pSrc[3];
}

// The two big-endian words in front of every chunk of samples.
struct SndPlayerChunkHeader
{
    unsigned int numBytes;     // +0x00 the whole chunk, header included
    unsigned int numSamples;   // +0x04
};

// DWARF (_compile/BrnSoundUnity.cpp, sndplayer1.cpp:930/948): locals `unsigned int
// maxRequests` and `unsigned int size`, the size summed through the inlined rwaudiocore
// LinearAllocAddSize (ibase.h:54); the X360 audio PDB lists the same maxRequests for
// rw::audio::core::SndPlayer1::GetSize (68 B, as here). The float-to-unsigned conversion is
// ARTIST's fctidz/stfiwx pair (0x826A4224).
unsigned int SndPlayer1_CgsStreamMod::GetSize(PlugInConfig* pPlugInConfig)
{
    unsigned int maxRequests;
    if (pPlugInConfig->pConstructorParams)
    {
        maxRequests = static_cast<unsigned int>(*static_cast<const float*>(pPlugInConfig->pConstructorParams));
    }
    else
    {
        maxRequests = 1;
    }

    unsigned int size = 0;
    LinearAllocAddSize(size, sizeof(SndPlayer1_CgsStreamMod), 8);
    LinearAllocAddSize(size, sizeof(float) * pPlugInConfig->outputChannels, 8);
    LinearAllocAddSize(size, sizeof(RequestInternal) * maxRequests, 8);
    return size;
}

// -------------------------------------------------------------------------------------
// PreProcess @0x8268CD10 -- stow the requested count; a source stage pulls nothing from
// upstream. The 16-bit store is deliberate (the caller caps its request at 256).
// -------------------------------------------------------------------------------------
int SndPlayer1_CgsStreamMod::PreProcess(SndPlayer1_CgsStreamMod* self, Mixer* /*ctx*/,
                                        bool /*discontinuity*/, int outputSamplesRequested)
{
    self->mSamplesRequested = static_cast<u16>(outputSamplesRequested);
    return 0;
}

// -------------------------------------------------------------------------------------
// WaitForStartTime @0x8268CAF8 -- how much silence, if any, precedes a scheduled start.
//
// Three outcomes: the start has already passed (play now, no silence); it lands inside
// this frame (emit that many silent samples first); or it is still a full frame or more
// away (report false, and the caller reports the buffer unavailable).
// -------------------------------------------------------------------------------------
bool SndPlayer1_CgsStreamMod::WaitForStartTime(Mixer *ctx, f64 adStartTime, u32 *apuSilence)
{
    const f64 ldDelta = adStartTime - ctx->mdStreamTime;
    if (ldDelta > 0.0)
    {
        const f32 lfFrames = static_cast<f32>(ctx->mpFormat->mfSampleRate * ldDelta);
        if (!(lfFrames < 256.0f))
            return false;

        // ARTIST converts toward zero at 0x8268CB58 and stores the low word at 0x8268CB5C.
        __stfiwx(__fctidz(ctx->mfResampleGain * lfFrames), 0, apuSilence);
        return true;
    }

    // The branch at 0x8268CB10 also selects this zero-silence path for unordered time.
    *apuSilence = 0;
    return true;
}

// -------------------------------------------------------------------------------------
// Declick @0x8268CB78 -- ramp each channel from its captured last sample down to zero.
//
// Process captures the final sample of every channel it produced; when playback stops or a
// request is torn down, this fades that DC offset out over mNumDeclickSamples rather than
// letting the output step to silence. The ramp spans as many frames as it needs.
// -------------------------------------------------------------------------------------
int SndPlayer1_CgsStreamMod::Declick(Mixer* ctx)
{
    f32* lpDeclick = DeclickBuffer();
    SampleBuffer* lpDst = ctx->mpDstBuffer;
    const u8 luRemaining = mNumDeclickSamples;
    u32 luEmit = luRemaining;
    if (luEmit >= mSamplesRequested)
        luEmit = mSamplesRequested;

    const u8 luChannels = mOutputChannels;
    for (u32 luChannel = 0; luChannel < luChannels; ++luChannel)
    {
        const f32 lfStep = *lpDeclick / static_cast<f32>(luRemaining);
        f32* lpSamples = lpDst->LockChannel(luChannel);
        for (u32 luSample = 0; luSample < luEmit; ++luSample)
        {
            *lpDeclick -= lfStep;
            lpSamples[luSample] = *lpDeclick;
        }
        ++lpDeclick;
    }

    mNumDeclickSamples = static_cast<u8>(luRemaining - luEmit);

    ctx->SwapBuffers();
    ctx->mbChannelCount = mOutputChannels;
    ctx->mfSampleRate = mPreviousSampleRate;
    ctx->mNumSamples = luEmit;

    if (mNumDeclickSamples == 0)
        mDcOffsetsGathered = 0;   // the fade is done; stop diverting Process into here
    return BUFFERSTATUS_AVAILABLE;
}

// -------------------------------------------------------------------------------------
// GetFeedSlot @0x826A4348 -- claim the next feed-ring slot, if it is free.
// -------------------------------------------------------------------------------------
bool SndPlayer1_CgsStreamMod::GetFeedSlot(s32 *pSlot)
{
    if (mFeedDesc[mNextFeedSlotToFill].feedState == 0)
    {
        *pSlot = mNextFeedSlotToFill;
        mNextFeedSlotToFill = IncrementCircularIndex<u8>(mNextFeedSlotToFill, KU_MAX_DECODERFEEDS);
        return true;
    }
    return false;
}

// -------------------------------------------------------------------------------------
// UnpackHeader @0x8268C990 -- parse the packed sample header into the request pair.
//
// MSB-first bit layout: 4 version, 4 codec, 6 channels (STORED PLUS ONE), 18 sample rate,
// 2 play type, 1 loop flag, 29 sample count, then the optional 32-bit loop/resident words.
// The payload begins at the next whole byte past the packed header.
// -------------------------------------------------------------------------------------
void SndPlayer1_CgsStreamMod::UnpackHeader(u32 auRequestIndex, void *apPacked)
{
    BitGetter bits;
    bits.SetBitBuffer(apPacked);
    RequestInternal &request = *GetRequestInternal(auRequestIndex);
    RequestExternal &external = mpRequestExternal[auRequestIndex];

    bits.GetBits(4); // version
    external.codec = static_cast<u8>(bits.GetBits(4));
    request.numChannels = static_cast<u8>(bits.GetBits(6) + 1);
    request.sampleRate = static_cast<f32>(bits.GetBits(18));
    external.playType = static_cast<u8>(bits.GetBits(2));
    // ARTIST narrows the loop bit to a byte at 0x8268CA54.
    const u8 luLoop = static_cast<u8>(bits.GetBits(1));
    request.numSamples = static_cast<s32>(bits.GetBits(29));
    if (luLoop)
        request.loopStart = static_cast<s32>(bits.GetBits(32));
    else
        request.loopStart = -1;

    const u32 luPlayType = external.playType;
    if (luPlayType == 2)
        external.gigaSamplesInRam = static_cast<s32>(bits.GetBits(32));

    if (luLoop)
    {
        if (luPlayType == 1 || (luPlayType == 2 && request.loopStart >= external.gigaSamplesInRam))
            external.loopStartStreamOffset = static_cast<s32>(bits.GetBits(32));
        else
            external.loopStartStreamOffset = 0;
    }

    external.pSampleData = static_cast<u8 *>(apPacked) + (bits.GetBitPosition() >> 3);
}

}}}

namespace rw { namespace audio { namespace core {

bool SndPlayer1_CgsStreamMod::CreateInstance(PlugIn* pPlugIn, void* pConstructorParams)
{
    unsigned int maxRequests;
    if (pConstructorParams)
        maxRequests = static_cast<unsigned int>(*static_cast<const float*>(pConstructorParams));
    else
        maxRequests = 1;

    SndPlayer1_CgsStreamMod* pThis = static_cast<SndPlayer1_CgsStreamMod*>(pPlugIn);
    Initialize<SndPlayer1_CgsStreamMod>(pThis, offsetof(SndPlayer1_CgsStreamMod, mAttribute));
    pThis->mTimerAdded = 0;

    // The declick buffer and the request ring follow the instance.
    uintptr_t pMemBlock = reinterpret_cast<uintptr_t>(pThis) + sizeof(SndPlayer1_CgsStreamMod);
    uintptr_t pDeclickBuffer;
    LinearAlloc(pDeclickBuffer, pMemBlock, sizeof(float) * pThis->mOutputChannels, 8);
    pThis->mDeclickBufferOffset =
        static_cast<u16>(pDeclickBuffer - reinterpret_cast<uintptr_t>(pThis));
    uintptr_t pRequestInternalArray;
    LinearAlloc(pRequestInternalArray, pMemBlock, sizeof(RequestInternal) * maxRequests, 8);
    pThis->mRequestInternalOffset =
        static_cast<u16>(pRequestInternalArray - reinterpret_cast<uintptr_t>(pThis));

    pThis->mpRequestExternal = static_cast<RequestExternal*>(pThis->mpSystemUseGetSystemAccessor->Alloc(
        sizeof(RequestExternal) * maxRequests, "SndPlayer1_CgsStreamMod RequestExternal array", 16, 0));
    if (!pThis->mpRequestExternal)
        goto abort;

    pThis->mMaxRequests = static_cast<u8>(maxRequests);
    for (unsigned int i = 0; i < maxRequests; ++i)
    {
        pThis->GetRequestInternal(i)->state = E_REQUESTSTATE_FREE;
        pThis->mpRequestExternal[i].pReadStream = 0;
        pThis->mpRequestExternal[i].readSize = KU_NEWSIZE_BUFFER_SIZE;
        pThis->mpRequestExternal[i].readPointer = 0;
        pThis->mpRequestExternal[i].readBufferSelect = 0;
        pThis->mpRequestExternal[i].writeBufferSelect = 0;
        pThis->mpRequestExternal[i].unlockBufferSelect = 0;
        pThis->mpRequestExternal[i].queuedChunks = 0;
        pThis->mpRequestExternal[i].lockedChunks = 0;
        pThis->mpRequestExternal[i].streamState = E_STREAMSTATE_READ_HEADER;
        pThis->muDataReadForNewSize = 0;

        for (uint32_t j = 0; j < KU_NUM_CHUNKS; ++j)
        {
            pThis->mpRequestExternal[i].chunks[j].size = KU_DEFAULT_CHUNK_BYTES;
            pThis->mpRequestExternal[i].chunks[j].buf = static_cast<u8*>(pThis->mpSystemUseGetSystemAccessor->Alloc(
                KU_DEFAULT_CHUNK_BYTES, "SndPlayer1_CgsStreamMod Chunk", 16, 0));
            CGS_ASSERT_AT(pThis->mpRequestExternal[i].chunks[j].buf,
                          "pThis->mpRequestExternal[i].maChunk[j].buf",
                          CGS_ARTIST_SNDPLAYER1SHARED_FILE, 1116);
        }
    }

    pThis->mAttribute[0].f32 = 0.0f;
    pThis->mAttribute[2].f64 = 0.0;
    pThis->mAttribute[1].f64 = 0.0;
    pThis->mMaxChannels = pThis->mOutputChannels;
    pThis->mRequestHandle = 0.0f;
    pThis->mLastRequestHandleProcessed = 0.0f;
    pThis->mLastRequestHandleSuccessfullyProcessed = 0.0f;
    pThis->mCurrentRequest = 0;
    pThis->mNextRequestToFree = 0;
    pThis->mNextFreeRequest = 0;
    pThis->mCurrentRequestHandle = 0.0f;
    pThis->mCurrentRequestSampleRate = 48000.0f;
    pThis->mCurrentRequestSamplesPlayed = 0;
    pThis->mCurrentRequestNumSamples = 0;
    pThis->mNumDeclickSamples = 0;
    pThis->mDcOffsetsGathered = 0;
    pThis->mPreviousSampleRate = 48000.0f;
    pThis->mNextFeedSlotToFill = 0;
    pThis->mNextFeedSlotToFree = 0;

    for (int i = 0; i < KU_MAX_DECODERFEEDS; ++i)
    {
        pThis->mFeedDesc[i].feedState = 0;
        pThis->mFeedDesc[i].mbStreamed = false;
    }

    if (pThis->mpSystemUseGetSystemAccessor->mTimerManager.AddTimer(
            &pThis->mTimerHandle, &RwacTimerClient, pThis, "SndPlayer",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
        goto abort;

    pThis->mTimerAdded = 1;
    return true;

abort:
    return false;
}

void SndPlayer1_CgsStreamMod::ReleaseEvent()
{
    StreamLostCallback(this);
    if (mTimerAdded == 1)
        System::RemoveTimer(mpSystemUseGetSystemAccessor, &mTimerHandle);
    if (mpRequestExternal)
    {
        for (u32 i = 0; i < mMaxRequests; ++i)
        {
            for (u32 j = 0; j < KU_NUM_CHUNKS; ++j)
            {
                if (mpRequestExternal[i].chunks[j].buf)
                    mpSystemUseGetSystemAccessor->Free(
                                 mpRequestExternal[i].chunks[j].buf, 0);
            }
        }
        mpSystemUseGetSystemAccessor->Free(mpRequestExternal, 0);
    }
}

void SndPlayer1_CgsStreamMod::EventEvent(int event, void* pParameterBuffer)
{
    System* pSystem = mpSystemUseGetSystemAccessor;

    if (event == 0)
    {
        mRequestHandle += 1.0f;
        if (mRequestHandle > static_cast<f32>(KI_MAX_REQUEST_HANDLE_VALUE))
            mRequestHandle = 1.0f;

        PlayParams* pPlayParams = static_cast<PlayParams*>(pParameterBuffer);
        pPlayParams->requestHandle = mRequestHandle;

        size_t stringLength;
        if (pPlayParams->pStreamFilePath)
            stringLength = std::strlen(spPathPrefix) + std::strlen(pPlayParams->pStreamFilePath) + 1;
        else
            stringLength = 1;

        int sizeOfCommand = AlignUp<int>(sizeof(JStrPlayCommand) + stringLength, 4);
        JStrPlayCommand* pCommand = static_cast<JStrPlayCommand*>(pSystem->GetCommandSlot(sizeOfCommand));
        pCommand->handler = &PlayHandler;
        pCommand->pObject = this;
        pCommand->requestHandle = mRequestHandle;
        pCommand->startTime = pPlayParams->startTime;
        pCommand->streamFileOffset = pPlayParams->streamFileOffset;
        pCommand->pRamData = pPlayParams->pRamData;
        pCommand->streamPoolGuid = pPlayParams->streamPoolGuid;
        pCommand->expelMode = static_cast<u8>(pPlayParams->expelMode);
        pCommand->recordBytes = static_cast<u16>(sizeOfCommand);

        // The file name follows the command record.
        if (stringLength == 1)
        {
            *reinterpret_cast<char*>(pCommand + 1) = 0;
        }
        else
        {
            std::strcpy(reinterpret_cast<char*>(pCommand + 1), spPathPrefix);
            std::strcat(reinterpret_cast<char*>(pCommand + 1), pPlayParams->pStreamFilePath);
        }
    }
    else if (event == 1)
    {
        Command* pCommand = pSystem->GetCommandSlot(sizeof(Command));
        pCommand->handler = &StopHandler;
        pCommand->pObject = this;
    }
    else if (event == 2)
    {
        IsRequestDoneParams* pParams = static_cast<IsRequestDoneParams*>(pParameterBuffer);
        float requestHandle = pParams->requestHandle;
        float ret = 0.0f;
        if (requestHandle < mAttribute[0].f32)
        {
            ret = 1.0f;
        }
        else if (requestHandle == mAttribute[0].f32 ||
                 (requestHandle <= mLastRequestHandleProcessed &&
                  requestHandle > mLastRequestHandleSuccessfullyProcessed))
        {
            if (mAttribute[2].f64 == 0.0)
                ret = 1.0f;
        }
        pParams->isRequestDone = ret;
    }
    else if (event == 3)
    {
        GetRequestBufferedParams* pParams = static_cast<GetRequestBufferedParams*>(pParameterBuffer);
        for (unsigned int i = 0; i < mMaxRequests; ++i)
        {
            RequestInternal* pRequestInternal = GetRequestInternal(i);
            if (pRequestInternal->requestHandle == pParams->requestHandle &&
                IsRequestActive(pRequestInternal->state))
            {
                RequestExternal* pRequestExternal = &mpRequestExternal[i];
                if (pRequestExternal->playType == 1 || pRequestExternal->playType == 2)
                {
                    pParams->streamBytesBuffered = static_cast<f32>(pRequestExternal->numBytesFed);
                    pParams->isFullyBuffered = 0.0f;
                    return;
                }
                else if (pRequestExternal->playType == 0)
                {
                    pParams->isFullyBuffered = 1.0f;
                    pParams->streamBytesBuffered = 0.0f;
                    return;
                }
            }
            pParams->streamBytesBuffered = 0.0f;
            pParams->isFullyBuffered = 0.0f;
        }
    }
    else if (event == 4)
    {
        ModifyStartTimeParams* pParams = static_cast<ModifyStartTimeParams*>(pParameterBuffer);
        JStrModifyStartTimeCommand* pCommand = static_cast<JStrModifyStartTimeCommand*>(
            pSystem->GetCommandSlot(sizeof(JStrModifyStartTimeCommand)));
        pCommand->handler = &ModifyStartTimeHandler;
        pCommand->pObject = this;
        pCommand->startTime = pParams->newStartTime;
        pCommand->requestHandle = pParams->requestHandle;
    }
}

s32 SndPlayer1_CgsStreamMod::PlayHandler(Command * pCommand)
{
    // DWARF _compile/BrnSoundUnity.cpp:11051 (sndplayer1.cpp:1485..:1785): locals pThis :1487, pPlayCommand :1488,
    // pSystem :1491, pRequestInternal :1493, pRequestExternal :1494, pFileName :1622, lSpec :1627, stringLength :1645.
    // ARTIST 0x826A43A0 reads the system (+4 of the plug-in) before the request-state test (`lwz r26,4(r30)`).
    JStrPlayCommand* pPlayCommand = static_cast<JStrPlayCommand*>(pCommand);
    SndPlayer1_CgsStreamMod* pThis = static_cast<SndPlayer1_CgsStreamMod*>(pPlayCommand->pObject);
    pThis->mLastRequestHandleProcessed = pPlayCommand->requestHandle;
    RequestInternal* pRequestInternal = pThis->GetRequestInternal(pThis->mNextFreeRequest);
    System* pSystem = pThis->mpSystemUseGetSystemAccessor;
    if (pRequestInternal->state != E_REQUESTSTATE_FREE)
        return pPlayCommand->recordBytes;

    RequestExternal* pRequestExternal = &pThis->mpRequestExternal[pThis->mNextFreeRequest];
    pRequestInternal->requestHandle = pPlayCommand->requestHandle;
    pRequestInternal->pDecoder = 0;
    pRequestInternal->startTime = pPlayCommand->startTime;
    pRequestExternal->streamFileOffset = pPlayCommand->streamFileOffset;
    pRequestExternal->expelMode = pPlayCommand->expelMode;
    pRequestInternal->state = E_REQUESTSTATE_QUEUED;
    pRequestExternal->numSamplesFed = 0;
    pRequestExternal->numBytesFed = 0;
    pRequestExternal->gigaSamplesInRam = 0;
    pRequestExternal->pStreamLoopFileName = 0;
    pThis->mLastRequestHandleSuccessfullyProcessed = pPlayCommand->requestHandle;
    pThis->UnpackHeader(pThis->mNextFreeRequest, pPlayCommand->pRamData);
    if (pRequestExternal->playType == 1 || pRequestExternal->playType == 2)
    {
        // Cast: the file name is the variable-length tail Play appends to the command record (ARTIST 0x826A4460
        // ddi r25,r29,0x28, sizeof(JStrPlayCommand) on X360); the record is an opaque Command to the dispatcher.
        const char* pFileName =
            reinterpret_cast<const char*>(pPlayCommand) + sizeof(JStrPlayCommand);
        CgsSound::Playback::IStreamProvider::StreamSpec lSpec;
        lSpec.mpFilename = pFileName;
        // Cast: StreamSpec's buffer slot is void** and the request holds a typed buffer pointer; ARTIST stores the address of the
        // request's pStreamBuffer member in the spec (0x826A4458 ddi r11,r31,0x28, 0x826A446C).
        lSpec.mppvBuffer = reinterpret_cast<void**>(&pRequestExternal->pStreamBuffer);
        lSpec.mpPlugin = pThis;
        lSpec.mi32PriorityLow = 0;
        lSpec.mi32PriorityHigh = 50;
        pRequestExternal->pReadStream = spStreamProvider->DoOpenStream(lSpec);
        if (!pRequestExternal->pReadStream)
        {
            pRequestInternal->state = E_REQUESTSTATE_FREE;
            return pPlayCommand->recordBytes;
        }
        if (pRequestInternal->loopStart >= 0)
        {
            const size_t stringLength = std::strlen(pFileName) + 1;
            pRequestExternal->pStreamLoopFileName = static_cast<char*>(
                pSystem->Alloc(static_cast<u32>(stringLength),
                               "SndPlayer1_CgsStreamMod StreamLoopFileName",
                               16, 0));
            if (!pRequestExternal->pStreamLoopFileName)
            {
                pRequestInternal->numSamples = 0;
                pRequestInternal->state = E_REQUESTSTATE_FREE;
                return pPlayCommand->recordBytes;
            }
            CgsCore::MemCpy(pRequestExternal->pStreamLoopFileName, pFileName, stringLength);
        }
    }

    pRequestInternal->state = E_REQUESTSTATE_QUEUED;
    pThis->mNextFreeRequest =
        IncrementCircularIndex(pThis->mNextFreeRequest, pThis->mMaxRequests);
    return pPlayCommand->recordBytes;
}

s32 SndPlayer1_CgsStreamMod::ModifyStartTimeHandler(Command * apCommand)
{
    JStrModifyStartTimeCommand* command =
        static_cast<JStrModifyStartTimeCommand*>(apCommand);
    SndPlayer1_CgsStreamMod* self = static_cast<SndPlayer1_CgsStreamMod*>(command->pObject);
    for (u32 i = 0; i < self->mMaxRequests; ++i)
    {
        RequestInternal& request = *self->GetRequestInternal(i);
        if (request.requestHandle == command->requestHandle &&
            self->IsRequestActive(request.state))
        {
            if (request.startTime > self->mpSystemUseGetSystemAccessor->mfSystemTime)
                request.startTime = command->startTime;
            break;
        }
    }
    return sizeof(JStrModifyStartTimeCommand);
}

void SndPlayer1_CgsStreamMod::RemoveRequest(u32 auIndex)
{
    // ARTIST captures the owning system before either release callback can run.
    System *lpSystem = mpSystemUseGetSystemAccessor;
    RequestInternal *lpRequest = GetRequestInternal(auIndex);
    RequestExternal *lpExternal = &mpRequestExternal[auIndex];
    if (lpRequest->pDecoder)
    {
        lpRequest->pDecoder->Release();
        lpRequest->pDecoder = 0;
    }
    for (s32 liIndex = 0; liIndex < KU_MAX_DECODERFEEDS; ++liIndex)
    {
        if (mFeedDesc[liIndex].requestIndex == auIndex)
            mFeedDesc[liIndex].feedState = 0;
    }
    spStreamProvider->DoCloseStream(lpExternal->pReadStream);
    if (lpExternal->pStreamLoopFileName)
        lpSystem->Free(lpExternal->pStreamLoopFileName, 0);
    lpRequest->state = E_REQUESTSTATE_FREE;
    if (lpExternal->expelMode == 1)
        Voice::ExpelAfterDecay(mpVoice);
}

void SndPlayer1_CgsStreamMod::RequestCleanup()
{
    while (GetRequestInternal(mNextRequestToFree)->state == E_REQUESTSTATE_COMPLETE)
    {
        RemoveRequest(mNextRequestToFree);
        mNextRequestToFree =
            IncrementCircularIndex(mNextRequestToFree, mMaxRequests);
    }
}

void SndPlayer1_CgsStreamMod::StreamLostCallback(void* apContext)
{
    SndPlayer1_CgsStreamMod* self =
        static_cast<SndPlayer1_CgsStreamMod*>(apContext);
    for (u32 i = 0; i < self->mMaxRequests; ++i)
    {
        if (self->GetRequestInternal(i)->state != E_REQUESTSTATE_FREE)
            self->RemoveRequest(i);
    }
    self->mCurrentRequest = 0;
    self->mNextFreeRequest = 0;
    self->mNextRequestToFree = 0;
}

s32 SndPlayer1_CgsStreamMod::StopHandler(Command * apCommand)
{
    SndPlayer1_CgsStreamMod* self =
        static_cast<SndPlayer1_CgsStreamMod*>(apCommand->pObject);
    for (u32 i = 0; i < self->mMaxRequests; ++i)
    {
        if (self->GetRequestInternal(i)->state != E_REQUESTSTATE_FREE)
            self->RemoveRequest(i);
    }
    self->mCurrentRequest = 0;
    self->mNextFreeRequest = 0;
    self->mNextRequestToFree = 0;
    self->mCurrentRequestSamplesPlayed = 0;
    self->mCurrentRequestNumSamples = 0;
    self->mNextFeedSlotToFill = 0;
    self->mNextFeedSlotToFree = 0;
    self->mNumDeclickSamples = 16;
    return sizeof(Command);
}

}}}

namespace rw { namespace audio { namespace core {

void SndPlayer1_CgsStreamMod::FeedCleanup()
{
    s32 liIndex = 0;
    do
    {
        SndPlayer1FeedDesc &feed = mFeedDesc[liIndex];
        if (feed.feedState == 2)
        {
            const u32 luRequestIndex = feed.requestIndex;
            RequestInternal *lpInternal = GetRequestInternal(luRequestIndex);
            if (lpInternal->pDecoder->GetSamplesRemaining(feed.decoderRequestHandle) == 0)
            {
                feed.feedState = 0;
                RequestExternal *lpExternal = &mpRequestExternal[luRequestIndex];
                if (feed.mbStreamed)
                {
                    if (lpExternal->lockedChunks != 0)
                    {
                        u32 luNext = lpExternal->unlockBufferSelect + 1;
                        if (luNext == KU_NUM_CHUNKS)
                            luNext = 0;
                        if (luNext != lpExternal->writeBufferSelect)
                        {
                            lpExternal->unlockBufferSelect = luNext;
                            --lpExternal->lockedChunks;
                        }
                    }
                    feed.mbStreamed = false;
                }
            }
        }
    } while (++liIndex < KU_MAX_DECODERFEEDS);
}

u8* SndPlayer1_CgsStreamMod::SubmitChunk(u8* pChunk, u32 requestIndex, bool resetDecoder)
{
    SndPlayerChunkHeader* pChunkHeader = reinterpret_cast<SndPlayerChunkHeader*>(pChunk);
    RequestInternal* pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal* pRequestExternal = &mpRequestExternal[requestIndex];

    int numBytes;
    int numSamples;
    PutUB(numBytes, pChunkHeader->numBytes);
    PutUB(numSamples, pChunkHeader->numSamples);

    SndPlayer1FeedDesc* pSndPlayer1FeedDesc = &mFeedDesc[pRequestExternal->latestFeedSlot];
    pSndPlayer1FeedDesc->feedState = 1;
    pSndPlayer1FeedDesc->chunkSamplesPlayed = 0;
    pSndPlayer1FeedDesc->requestIndex = static_cast<u8>(requestIndex);
    pSndPlayer1FeedDesc->decoderRequestHandle = pRequestInternal->pDecoder->Feed(
        pChunk + sizeof(SndPlayerChunkHeader), numSamples,
        resetDecoder ? Decoder::FEEDTYPE_NEW : Decoder::FEEDTYPE_CONTINUE, 0, 0, 0);

    pRequestExternal->numSamplesFed += numSamples;
    return pChunk + numBytes;
}

bool SndPlayer1_CgsStreamMod::StreamNextChunk(
    u32 auIndex, bool abResetDecoder)
{
    RequestInternal& request = *GetRequestInternal(auIndex);
    RequestExternal& external = mpRequestExternal[auIndex];
    if (request.state == E_REQUESTSTATE_QUEUED &&
        (!external.pReadStream || !external.pReadStream->IsValid()))
        return false;
    if (external.queuedChunks == 0 ||
        mFeedDesc[mNextFeedSlotToFill].feedState != 0)
        return false;
    s32 slot;
    if (!GetFeedSlot(&slot))
        return false;
    external.latestFeedSlot = static_cast<u8>(slot);
    external.numBytesFed += static_cast<s32>(external.readSize);
    mFeedDesc[slot].mbStreamed = true;
    SubmitChunk(external.chunks[external.readBufferSelect].buf,
                auIndex, abResetDecoder);
    if (++external.readBufferSelect == KU_NUM_CHUNKS)
        external.readBufferSelect = 0;
    --external.queuedChunks;
    return true;
}

bool SndPlayer1_CgsStreamMod::HandleLoopStart(u32 requestIndex)
{
    RequestInternal* pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal* pRequestExternal = &mpRequestExternal[requestIndex];

    if (pRequestExternal->playType == 0)
    {
        int slot;
        pRequestExternal->pLoopStartChunk = pRequestExternal->pNextChunk;
        GetFeedSlot(&slot);
        pRequestExternal->latestFeedSlot = static_cast<u8>(slot);
        pRequestExternal->pNextChunk = SubmitChunk(pRequestExternal->pNextChunk, requestIndex, true);
    }
    else if (pRequestExternal->playType == 1)
    {
        if (!StreamNextChunk(requestIndex, true))
            return false;
    }
    else
    {
        if (pRequestInternal->loopStart < pRequestExternal->gigaSamplesInRam)
        {
            int slot;
            pRequestExternal->pLoopStartChunk = pRequestExternal->pNextChunk;
            GetFeedSlot(&slot);
            pRequestExternal->latestFeedSlot = static_cast<u8>(slot);
            pRequestExternal->pNextChunk = SubmitChunk(pRequestExternal->pNextChunk, requestIndex, true);
        }
        else
        {
            if (!StreamNextChunk(requestIndex, true))
                return false;
        }
    }
    return true;
}

bool SndPlayer1_CgsStreamMod::HandleSampleEnd(u32 requestIndex, bool* requestCompleted)
{
    RequestInternal* pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal* pRequestExternal = &mpRequestExternal[requestIndex];

    if (pRequestInternal->loopStart >= 0)
    {
        *requestCompleted = false;

        if (pRequestExternal->playType == 0)
        {
            if (pRequestInternal->loopStart == 0)
                pRequestExternal->pLoopStartChunk = pRequestExternal->pSampleData;

            int slot;
            GetFeedSlot(&slot);
            pRequestExternal->latestFeedSlot = static_cast<u8>(slot);
            pRequestExternal->numSamplesFed = pRequestInternal->loopStart;
            pRequestExternal->pNextChunk =
                SubmitChunk(pRequestExternal->pLoopStartChunk, requestIndex, true);
        }
        else if (pRequestExternal->playType == 1)
        {
            pRequestExternal->pReadStream->Seek(static_cast<u64>(pRequestExternal->streamFileOffset)
                                                + pRequestExternal->loopStartStreamOffset);
            pRequestExternal->numSamplesFed = pRequestInternal->loopStart;
            if (!StreamNextChunk(requestIndex, true))
                return false;
        }
        else
        {
            pRequestExternal->numSamplesFed = pRequestInternal->loopStart;
            if (pRequestInternal->loopStart < pRequestExternal->gigaSamplesInRam)
            {
                if (pRequestInternal->loopStart == 0)
                    pRequestExternal->pLoopStartChunk = pRequestExternal->pSampleData;

                int slot;
                GetFeedSlot(&slot);
                pRequestExternal->latestFeedSlot = static_cast<u8>(slot);
                pRequestExternal->pNextChunk =
                    SubmitChunk(pRequestExternal->pLoopStartChunk, requestIndex, true);
            }

            bool queueTail = true;
            if (pRequestExternal->gigaSamplesInRam >= pRequestInternal->numSamples)
                queueTail = false;
            if (queueTail)
            {
                pRequestExternal->pReadStream->Seek(
                    static_cast<u64>(pRequestExternal->streamFileOffset)
                    + pRequestExternal->loopStartStreamOffset);
                if (pRequestInternal->loopStart >= pRequestExternal->gigaSamplesInRam)
                {
                    if (!StreamNextChunk(requestIndex, true))
                        return false;
                }
            }
        }
    }
    else
    {
        *requestCompleted = true;
    }
    return true;
}

// sndplayer1.cpp:161 (0x820AA7C4)
const SndPlayer1_CgsStreamMod::DecoderIndexToGuidDesc SndPlayer1_CgsStreamMod::sDecoderGuidLut[6] =
{
    { 0x58617330u }, // 'Xas0'
    { 0x454C3330u }, // 'EL30'
    { 0x50364230u }, // 'P6B0'
    { 0x45586D30u }, // 'EXm0'
    { 0x58617331u }, // 'Xas1'
    { 0x454C3331u }  // 'EL31'
};

// sndplayer1.cpp:1861
void* SndPlayer1_CgsStreamMod::GetDecoderHandle(DecoderRegistry* pDecoderRegistry, int codec)
{
    return pDecoderRegistry->GetDecoderHandle(sDecoderGuidLut[codec].guid);
}

bool SndPlayer1_CgsStreamMod::StartRequest(u32 requestIndex)
{
    System* pSystem = mpSystemUseGetSystemAccessor;
    RequestInternal* pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal* pRequestExternal = &mpRequestExternal[requestIndex];

    pSystem->Lock();

    DecoderRegistry* pDecoderRegistry = System::GetDecoderRegistry(mpSystemUseGetSystemAccessor);
    void* decoderHandle = GetDecoderHandle(pDecoderRegistry, pRequestExternal->codec);
    pRequestInternal->pDecoder = pDecoderRegistry->DecoderFactory(
        decoderHandle, pRequestInternal->numChannels, KU_MAX_DECODERFEEDS, mpSystemUseGetSystemAccessor);
    if (!pRequestInternal->pDecoder)
        goto abort;

    pRequestInternal->decoderInstanceSize =
        static_cast<u16>(pRequestInternal->pDecoder->GetInstanceSize());

    if (pRequestExternal->playType == 0 || pRequestExternal->playType == 2)
    {
        int slot;
        GetFeedSlot(&slot);
        pRequestExternal->latestFeedSlot = static_cast<u8>(slot);
        pRequestExternal->pNextChunk = SubmitChunk(pRequestExternal->pSampleData, requestIndex, true);
    }
    else
    {
        if (!StreamNextChunk(requestIndex, true))
        {
            if (pRequestInternal->pDecoder)
            {
                pRequestInternal->pDecoder->Release();
                pRequestInternal->pDecoder = 0;
            }
            goto abort;
        }
    }

    pSystem->Unlock();
    return true;

abort:
    pSystem->Unlock();
    return false;
}

int SndPlayer1_CgsStreamMod::Process(
    SndPlayer1_CgsStreamMod* self, Mixer* mixer, bool /*abDiscontinuity*/)
{
    if (self->mNumDeclickSamples && self->mDcOffsetsGathered)
        return self->Declick(mixer);

    RequestInternal* pRequestInternal = self->GetRequestInternal(self->mCurrentRequest);
    self->mpLoadedDecoder = 0;
    u8* lpStackTop = 0;     // the scratch stack before and after the decoder's block
    u8* lpStackBlock = 0;
    s32 liProduced = 0;

    // Retire requests that hold no samples.
    while (self->IsRequestActive(pRequestInternal->state) && pRequestInternal->numSamples == 0)
    {
        pRequestInternal->state = E_REQUESTSTATE_COMPLETE;
        self->AdvanceCurrentRequest();
        pRequestInternal = self->GetRequestInternal(self->mCurrentRequest);
    }

    if (self->IsRequestActive(pRequestInternal->state))
    {
        // A format change spends one frame publishing the new format and no samples.
        if (pRequestInternal->sampleRate != self->mPreviousSampleRate ||
            pRequestInternal->numChannels != self->mOutputChannels)
        {
            mixer->mNumSamples = 0;
            mixer->mbChannelCount = pRequestInternal->numChannels;
            mixer->mfSampleRate = pRequestInternal->sampleRate;
            self->mPreviousSampleRate = pRequestInternal->sampleRate;
            self->mOutputChannels = pRequestInternal->numChannels;
            return BUFFERSTATUS_AVAILABLE;
        }

        while (self->mFeedDesc[self->mNextFeedSlotToFree].feedState == 0 &&
               self->mNextFeedSlotToFree != self->mNextFeedSlotToFill)
        {
            self->mNextFeedSlotToFree =
                IncrementCircularIndex<u8>(self->mNextFeedSlotToFree, KU_MAX_DECODERFEEDS);
        }

        if (self->mFeedDesc[self->mNextFeedSlotToFree].feedState == 1)
        {
            if (pRequestInternal->startTime != 0.0)
            {
                u32 luSilence;
                if (!self->WaitForStartTime(mixer, pRequestInternal->startTime, &luSilence))
                {
                    self->mCurrentRequestSamplesPlayed = 0;
                    goto finish;
                }
                if (luSilence)
                {
                    // The start falls inside this frame: silence up to it.
                    if (luSilence >= self->mSamplesRequested)
                        luSilence = self->mSamplesRequested;
                    SampleBuffer* lpDst = mixer->mpDstBuffer;
                    for (u32 luChannel = 0; luChannel < pRequestInternal->numChannels; ++luChannel)
                        CgsCore::MemSet(lpDst->LockChannel(luChannel), 0, luSilence * sizeof(f32));
                    mixer->mNumSamples = luSilence;
                    mixer->SwapBuffers();
                    mixer->mbChannelCount = pRequestInternal->numChannels;
                    mixer->mfSampleRate = pRequestInternal->sampleRate;
                    self->mCurrentRequestSamplesPlayed = 0;
                    return BUFFERSTATUS_AVAILABLE;
                }
                pRequestInternal->startTime = 0.0;
            }

            {
                StackAllocator* lpStack = static_cast<StackAllocator*>(
                    self->mpSystemUseGetSystemAccessor->mpObjectTable);
                lpStackTop = lpStack->mpTop;
                lpStackBlock = lpStackTop - AlignUp<unsigned int>(pRequestInternal->decoderInstanceSize, 128);
                lpStack->mpTop = lpStackBlock;
            }

            Decoder* pDecoder = pRequestInternal->pDecoder;
            self->mpLoadedDecoder = pDecoder;
            const s32 liAvailable = pDecoder->GetSamplesRemaining(
                self->mFeedDesc[self->mNextFeedSlotToFree].decoderRequestHandle);
            s32 liToDecode = self->mSamplesRequested;
            if (liToDecode >= liAvailable)
                liToDecode = liAvailable;

            pRequestInternal = self->GetRequestInternal(self->mCurrentRequest);
            liProduced = pDecoder->Decode(
                reinterpret_cast<DecoderBuffer*>(mixer->mpDstBuffer), liToDecode);

            mixer->SwapBuffers();
            mixer->mNumSamples = liProduced;
            mixer->mbChannelCount = pRequestInternal->numChannels;
            mixer->mfSampleRate = pRequestInternal->sampleRate;

            s32 liRemaining = liAvailable - liProduced;
            self->mCurrentRequestHandle = pRequestInternal->requestHandle;
            self->mCurrentRequestSamplesPlayed += liProduced;
            self->mCurrentRequestSampleRate = pRequestInternal->sampleRate;
            self->mCurrentRequestNumSamples = pRequestInternal->numSamples;
            self->mFeedDesc[self->mNextFeedSlotToFree].chunkSamplesPlayed += liProduced;

            if (self->mCurrentRequestSamplesPlayed == pRequestInternal->numSamples)
            {
                if (pRequestInternal->loopStart >= 0)
                {
                    self->mCurrentRequestSamplesPlayed = pRequestInternal->loopStart;
                }
                else
                {
                    pRequestInternal->state = E_REQUESTSTATE_COMPLETE;
                    if (self->mpLoadedDecoder)
                    {
                        self->mpLoadedDecoder = 0;
                        static_cast<StackAllocator*>(
                            self->mpSystemUseGetSystemAccessor->mpObjectTable)->mpTop = lpStackTop;
                    }
                    self->AdvanceCurrentRequest();

                    RequestInternal* pNextRequest = self->GetRequestInternal(self->mCurrentRequest);
                    if (self->IsRequestActive(pNextRequest->state) && pNextRequest->pDecoder)
                    {
                        StackAllocator* lpStack = static_cast<StackAllocator*>(
                            self->mpSystemUseGetSystemAccessor->mpObjectTable);
                        lpStackTop = lpStack->mpTop;
                        lpStackBlock = lpStackTop - AlignUp<unsigned int>(pNextRequest->decoderInstanceSize, 128);
                        lpStack->mpTop = lpStackBlock;
                        self->mpLoadedDecoder = pNextRequest->pDecoder;
                    }
                }
            }

            while (liRemaining == 0 &&
                   self->mFeedDesc[self->mNextFeedSlotToFree].feedState == 1)
            {
                self->mFeedDesc[self->mNextFeedSlotToFree].feedState = 2;
                self->mNextFeedSlotToFree =
                    IncrementCircularIndex<u8>(self->mNextFeedSlotToFree, KU_MAX_DECODERFEEDS);
                if (self->mpLoadedDecoder &&
                    self->mFeedDesc[self->mNextFeedSlotToFree].feedState == 1)
                {
                    liRemaining = self->mpLoadedDecoder->GetSamplesRemaining(
                        self->mFeedDesc[self->mNextFeedSlotToFree].decoderRequestHandle);
                }
            }
        }
    }

finish:
    if (self->mpLoadedDecoder)
    {
        self->mpLoadedDecoder = 0;
        if (lpStackBlock)
        {
            static_cast<StackAllocator*>(
                self->mpSystemUseGetSystemAccessor->mpObjectTable)->mpTop = lpStackTop;
        }
    }

    mixer->mbChannelCount = self->mOutputChannels;
    mixer->mfSampleRate = self->mPreviousSampleRate;
    if (liProduced == 0)
    {
        if (self->mSamplesRequested != 0)
            return BUFFERSTATUS_UNAVAILABLE;
        mixer->mNumSamples = 0;
        return BUFFERSTATUS_AVAILABLE;
    }

    // Keep each channel's last sample for the declick ramp.
    const u8 luChannels = mixer->mbChannelCount < self->mMaxChannels
        ? mixer->mbChannelCount : self->mMaxChannels;
    SampleBuffer* lpSrc = mixer->mpSrcBuffer;
    f32* lpDeclick = self->DeclickBuffer();
    for (u32 luChannel = 0; luChannel < luChannels; ++luChannel)
        lpDeclick[luChannel] = lpSrc->LockChannel(luChannel)[liProduced - 1];
    self->mDcOffsetsGathered = 1;
    return BUFFERSTATUS_AVAILABLE;
}

}}}

namespace rw { namespace audio { namespace core {

void SndPlayer1_CgsStreamMod::RwacTimerClient(void* pContext, f32 /*timeToNextCall*/)
{
    SndPlayer1_CgsStreamMod* pThis = static_cast<SndPlayer1_CgsStreamMod*>(pContext);
    if (pThis->mpVoice->IsExpelled())
        return;

    pThis->FeedCleanup();
    pThis->RequestCleanup();

    unsigned char requestIndex = pThis->mCurrentRequest;
    RequestInternal* pRequestInternal = pThis->GetRequestInternal(requestIndex);
    RequestExternal* pRequestExternal = &pThis->mpRequestExternal[requestIndex];
    if (!pThis->IsRequestActive(pRequestInternal->state))
    {
        pThis->mAttribute[2].f64 = 0.0;
        pThis->mAttribute[1].f64 = 0.0;
        return;
    }

    pThis->mAttribute[0].f32 = pThis->mCurrentRequestHandle;
    pThis->mAttribute[2].f64 =
        static_cast<f64>(pThis->mCurrentRequestNumSamples) / pThis->mCurrentRequestSampleRate;
    pThis->mAttribute[1].f64 =
        static_cast<f64>(pThis->mCurrentRequestSamplesPlayed) / pThis->mCurrentRequestSampleRate;

    while (pRequestInternal->numSamples == 0)
    {
        requestIndex = IncrementCircularIndex(requestIndex, pThis->mMaxRequests);
        pRequestInternal = pThis->GetRequestInternal(requestIndex);
        if (!pThis->IsRequestActive(pRequestInternal->state))
            return;
    }

    CGS_ASSERT_AT(pRequestExternal->pReadStream, "pRequestExternal->mpReadStream",
                  CGS_ARTIST_SNDPLAYER1SHARED_FILE, 684);

    uint32_t attempts = KU_NUM_CHUNKS;
    while (attempts && pRequestExternal->pReadStream->IsValid() &&
           pRequestExternal->lockedChunks < KU_NUM_CHUNKS)
    {
        uint32_t result;
        --attempts;
        switch (pRequestExternal->streamState)
        {
        case E_STREAMSTATE_READ_HEADER:
            result = pRequestExternal->pReadStream->Read(
                KU_NEWSIZE_BUFFER_SIZE - pThis->muDataReadForNewSize,
                &pThis->mau8NewSize[pThis->muDataReadForNewSize]);
            pThis->muDataReadForNewSize += result;
            if (pThis->muDataReadForNewSize == KU_NEWSIZE_BUFFER_SIZE)
            {
                uint32_t newSize = *reinterpret_cast<uint32_t*>(pThis->mau8NewSize) & 0x7FFFFFFF;
                if (newSize > pRequestExternal->chunks[pRequestExternal->writeBufferSelect].size)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "**** STREAM WARNING: reallocating Chunk from "
                            << pRequestExternal->chunks[pRequestExternal->writeBufferSelect].size
                            << " to " << newSize << " ****\n";
                    }
                    pThis->mpSystemUseGetSystemAccessor->Free(
                        pRequestExternal->chunks[pRequestExternal->writeBufferSelect].buf, 0);
                    pRequestExternal->chunks[pRequestExternal->writeBufferSelect].buf =
                        static_cast<u8*>(pThis->mpSystemUseGetSystemAccessor->Alloc(
                            newSize, "SndPlayer1_CgsStreamMod Chunk", 16, 0));
                    CGS_ASSERT_AT(pRequestExternal->chunks[pRequestExternal->writeBufferSelect].buf,
                                  "pRequestExternal->maChunk[pRequestExternal->mWriteBufferSelect].buf",
                                  CGS_ARTIST_SNDPLAYER1SHARED_FILE, 721);
                    pRequestExternal->chunks[pRequestExternal->writeBufferSelect].size = newSize;
                }
                *reinterpret_cast<uint32_t*>(
                    pRequestExternal->chunks[pRequestExternal->writeBufferSelect].buf) = newSize;
                pRequestExternal->readSize = newSize - KU_NEWSIZE_BUFFER_SIZE;
                pRequestExternal->streamState = E_STREAMSTATE_READ_CHUNK;
                pRequestExternal->readPointer = KU_NEWSIZE_BUFFER_SIZE;
            }
            break;

        case E_STREAMSTATE_READ_CHUNK:
            CGS_ASSERT_AT(pRequestExternal->readPointer + pRequestExternal->readSize
                              <= pRequestExternal->chunks[pRequestExternal->writeBufferSelect].size,
                          "pRequestExternal->mReadPointer + pRequestExternal->mReadSize <= "
                          "pRequestExternal->maChunk[pRequestExternal->mWriteBufferSelect].size",
                          CGS_ARTIST_SNDPLAYER1SHARED_FILE, 740);
            result = pRequestExternal->pReadStream->Read(
                pRequestExternal->readSize,
                pRequestExternal->chunks[pRequestExternal->writeBufferSelect].buf
                    + pRequestExternal->readPointer);
            if (result)
            {
                CGS_ASSERT_AT(result <= pRequestExternal->readSize,
                              "result <= pRequestExternal->mReadSize",
                              CGS_ARTIST_SNDPLAYER1SHARED_FILE, 750);
                pRequestExternal->readSize -= result;
                pRequestExternal->readPointer += result;
                if (pRequestExternal->readSize == 0)
                    pRequestExternal->streamState = E_STREAMSTATE_SUBMIT_CHUNK;
            }
            break;

        case E_STREAMSTATE_SUBMIT_CHUNK:
        {
            uint32_t nextBuf = pRequestExternal->writeBufferSelect + 1;
            if (nextBuf == KU_NUM_CHUNKS)
                nextBuf = 0;
            if (nextBuf != pRequestExternal->unlockBufferSelect)
            {
                pThis->muDataReadForNewSize = 0;
                pRequestExternal->streamState = E_STREAMSTATE_READ_HEADER;
                pRequestExternal->writeBufferSelect = nextBuf;
                ++pRequestExternal->queuedChunks;
                ++pRequestExternal->lockedChunks;
            }
            break;
        }
        }
    }

    while (pThis->IsRequestActive(pRequestInternal->state) &&
           pThis->mFeedDesc[pThis->mNextFeedSlotToFill].feedState == 0)
    {
        pRequestExternal = &pThis->mpRequestExternal[requestIndex];

        if (pRequestInternal->state == E_REQUESTSTATE_QUEUED)
        {
            if (!pThis->StartRequest(requestIndex))
                return;
            pRequestInternal->state = E_REQUESTSTATE_FEEDING;

            if (pRequestExternal->codec == 3 && pRequestInternal->startTime == 0.0 &&
                requestIndex == pThis->mCurrentRequest)
            {
                pRequestInternal->startTime = pThis->mpSystemUseGetSystemAccessor->mfSystemTime
                                            + 0.005333333333333333 /* 0x820B6460 */;
            }
        }

        if (pRequestInternal->state == E_REQUESTSTATE_FEEDING &&
            pThis->mFeedDesc[pThis->mNextFeedSlotToFill].feedState == 0)
        {
            if (pRequestExternal->numSamplesFed == pRequestInternal->loopStart)
            {
                if (!pThis->HandleLoopStart(requestIndex))
                    return;
            }
            else if (pRequestExternal->numSamplesFed == pRequestInternal->numSamples)
            {
                bool requestCompleted;
                if (!pThis->HandleSampleEnd(requestIndex, &requestCompleted))
                    return;
                if (requestCompleted)
                {
                    pRequestInternal->state = E_REQUESTSTATE_FEEDCOMPLETE;
                    requestIndex = IncrementCircularIndex(requestIndex, pThis->mMaxRequests);
                    if (requestIndex == pThis->mCurrentRequest)
                        return;
                    pRequestInternal = pThis->GetRequestInternal(requestIndex);
                }
            }
            else
            {
                if (!pThis->StreamNextChunk(requestIndex, false))
                    return;
            }
        }
        else
        {
            requestIndex = IncrementCircularIndex(requestIndex, pThis->mMaxRequests);
            if (requestIndex == pThis->mCurrentRequest)
                return;
            pRequestInternal = pThis->GetRequestInternal(requestIndex);
        }
    }
}

PlugInDescRunTime SndPlayer1_CgsStreamMod::sPlugInDescRunTime = {
    "SndPlayer1_CgsStreamMod",
    reinterpret_cast<void*>(&SndPlayer1_CgsStreamMod::GetSize),
    &SndPlayer1_CgsStreamMod::CreateInstance,
    reinterpret_cast<void*>(&SndPlayer1_CgsStreamMod::PreProcess),
    reinterpret_cast<void*>(&SndPlayer1_CgsStreamMod::Process),
    0, 0, 0, 0,
    0,
    0x4A537472u,
    0, 1, 3, 5, 0, 1,
    0
};


}}}
