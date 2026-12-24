// =====================================================================================
// rw::audio::core::SndPlayer1 -- the engine's sample player.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// store and branch. Full body decode, adversarially verified:
// progress/scratch_dossiers/sndplayer1_bodies_decode.md.
//   GetSize               @0x82BA0220 -- the computed layout
//   CreateInstance        @0x82BA6C80 -- 27 init stores, in the asm's order
//   PreProcess            @0x82B9C2D8
//   WaitForStartTime      @0x82B9C148
//   Declick               @0x82B9C1C0
//   AdvanceCurrentRequest @0x82B9C2E8
//   GetFeedSlot           @0x82BA0380
//   GetPpuTicksEvent      @0x82BDD2D0 (vt[2])
// The full event, decoder, StreamPool, timer, and process paths are live. The console's
// StreamPool registry is writer-less and therefore empty; the faithful host home preserves
// that behavior instead of adding a null-pool guard absent from the binary.
// See plugins/SndPlayer1.h for the layout and the per-field hazards.
// =====================================================================================

#include "rw/audio/core/plugins/SndPlayer1.h"
#include "rw/audio/core/Mixer.h"        // Mixer (the process context) + SampleBuffer + StackAllocator
#include "rw/audio/core/TimerManager.h" // TimerManager::AddTimer
#include "rw/audio/core/Decoder.h"      // Decoder::Decode / GetSamplesRemaining + DecoderBuffer
#include "rw/audio/core/DecoderRegistry.h"
#include "rw/audio/core/BitGetter.h"
#include "rw/audio/core/private/ibase.h"
#include "SDKs/EATech/include/snd/snd_endian.h" // ENDIAN
#include "rw/audio/core/SeekTableParser.h"
#include "rw/audio/core/StreamPool.h"
#include "rw/audio/core/Voice.h"

#include <cassert>
#include <cstddef> // offsetof (the SampleBuffer/DecoderBuffer aliasing pins)
#include <cstring> // std::memcpy
#include <xtl.h>   // XMemCpy / XMemSet, the XDK block copy and fill ARTIST calls (0x82BA43A4, 0x82BA0788)
#include <limits>
#include <new>
#include <ppcintrinsics.h>

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
    const f32 KF_MIX_FRAME = 256.0f;      // flt_820ADBFC

    struct SndPlayer1IsRequestDoneParams
    {
        f32 requestHandle;
        f32 isRequestDone;
    };

    struct SndPlayer1GetRequestBufferedParams
    {
        f32 requestHandle;
        f32 streamBytesBuffered;
        f32 isFullyBuffered;
    };

    struct SndPlayer1ModifyStartTimeParams
    {
        f64 newStartTime;
        f32 requestHandle;
    };

    struct SndPlayer1PlayParams
    {
        f64 startTime;
        f64 streamFileOffset;
        f64 seekTime;
        const char *pStreamFilePath;
        void *pRamData;
        void *pSeekTable;
        u32 streamPoolGuid;
        f32 expelMode;
        f32 requestHandle;
    };


    // rwaudiocore/3.03.00/source/plugins/sndplayerfileformat.h:108
    struct SndPlayerChunkHeader
    {
        unsigned int bytes;
        unsigned int samples;
    };

    struct SndPlayer1ModifyStartTimeCommand : Command
    {
        f64 startTime;
        f32 requestHandle;
    };

    // X360 audio PDB: 0x38 bytes, the stream path follows it in the command buffer.
    struct SndPlayer1PlayCommand : Command
    {
        f64 startTime;
        f64 streamFileOffset;
        f64 seekTime;
        u32 streamPoolGuid;
        void *pRamData;
        void *pSeekTable;
        u16 sizeOfCommand;
        u8 expelMode;
        char pad;
        f32 requestHandle;
    };
}

// GetSize @0x82BA0220. DWARF sndplayer1.cpp:930/948: locals maxRequests and size, summed
// through LinearAllocAddSize.
u32 SndPlayer1::GetSize(PlugInConfig *pPlugInConfig)
{
    unsigned int maxRequests;
    if (pPlugInConfig->pConstructorParams)
        maxRequests = static_cast<unsigned int>(
            static_cast<ConstructorParams *>(pPlugInConfig->pConstructorParams)->maxRequests);
    else
        maxRequests = 1;

    unsigned int size = 0;
    LinearAllocAddSize(size, sizeof(SndPlayer1), 8);
    LinearAllocAddSize(size, sizeof(f32) * pPlugInConfig->outputChannels, 8);
    LinearAllocAddSize(size, sizeof(RequestInternal) * maxRequests, 8);
    return size;
}

// CreateInstance @0x82BA6C80. DWARF sndplayer1.cpp:1041-1172 gives the locals and the abort
// label; a failure leaves the clean-up to the generic caller.
bool SndPlayer1::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    unsigned int maxRequests;
    if (pConstructorParams)
        maxRequests = static_cast<unsigned int>(
            static_cast<ConstructorParams *>(pConstructorParams)->maxRequests);
    else
        maxRequests = 1;

    SndPlayer1 *pThis = static_cast<SndPlayer1 *>(pPlugIn);
    Initialize<SndPlayer1>(pThis, offsetof(SndPlayer1, mAttribute));

    uintptr_t pMemBlock = reinterpret_cast<uintptr_t>(pThis) + sizeof(SndPlayer1);
    uintptr_t pDeclickBuffer;
    uintptr_t pRequestInternalArray;
    pThis->mbTimerAdded = false;
    LinearAlloc(pDeclickBuffer, pMemBlock, sizeof(f32) * pThis->mOutputChannels, 8);
    pThis->mDeclickBufferOffset =
        static_cast<u16>(pDeclickBuffer - reinterpret_cast<uintptr_t>(pThis));
    LinearAlloc(pRequestInternalArray, pMemBlock, sizeof(RequestInternal) * maxRequests, 8);
    pThis->mRequestInternalOffset =
        static_cast<u16>(pRequestInternalArray - reinterpret_cast<uintptr_t>(pThis));

    // One block holds the request handle counter, then the RequestExternal array at +4.
    pThis->mpRequestHandle = static_cast<f32 *>(pThis->mpSystemUseGetSystemAccessor->Alloc(
        sizeof(f32) + sizeof(RequestExternal) * maxRequests,
        "SndPlayer1 RequestHandle and RequestExternal array", 16, 0));
    if (!pThis->mpRequestHandle)
        goto abort;
    pThis->mpRequestExternal = reinterpret_cast<RequestExternal *>(pThis->mpRequestHandle + 1);
    pThis->mMaxRequests = static_cast<u8>(maxRequests);

    for (unsigned int i = 0; i < maxRequests; i++)
        pThis->GetRequestInternal(i)->state = REQUESTSTATE_FREE;

    pThis->mMaxChannels = pThis->mOutputChannels;
    pThis->mAttribute[ATTRIBUTE_GETCURRENTREQUEST].f32 = 0.0f;
    pThis->mAttribute[ATTRIBUTE_GETSAMPLELENGTH].f64 = 0.0;
    pThis->mAttribute[ATTRIBUTE_GETSAMPLEPOSITION].f64 = 0.0;
    *pThis->mpRequestHandle = 0.0f;
    pThis->mCurrentRequest = 0;
    pThis->mLastRequestHandleProcessed = 0.0f;
    pThis->mNextRequestToFree = 0;
    pThis->mNextFreeRequest = 0;
    pThis->mLastRequestHandleSuccessfullyProcessed = 0.0f;
    pThis->mCurrentRequestHandle = 0.0f;
    pThis->mCurrentRequestSamplesPlayed = 0;
    pThis->mCurrentRequestSampleRate = 48000.0f;
    pThis->mCurrentRequestNumSamples = 0;
    pThis->mPreviousSampleRate = 48000.0f;
    pThis->mNumDeclickSamples = 0;
    pThis->mDcOffsetsGathered = 0;
    pThis->mNextFeedSlotToFill = 0;
    pThis->mNextFeedSlotToFree = 0;
    pThis->mNextFeedSlotToCleanup = 0;

    for (int i = 0; i < KU_MAX_DECODERFEEDS; i++)
    {
        pThis->mFeedDesc[i].feedState = FEEDSTATE_FREE;
        pThis->mFeedDesc[i].pChunkInfo = 0;
    }

    if (pThis->mpSystemUseGetSystemAccessor->mTimerManager.AddTimer(
            &pThis->mTimerClient, &SndPlayer1::RwacTimerClient, pThis, "SndPlayer",
            TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
        goto abort;

    pThis->mbTimerAdded = true;
    return true;

abort:
    return false;
}

// -------------------------------------------------------------------------------------
// PreProcess @0x82B9C2D8 -- four instructions. Stow the requested count and cascade 0 to
// the next lower stage, of which there is none: this is the source stage. The context and
// the discontinuity flag are decode-attested UNUSED.
// -------------------------------------------------------------------------------------
int SndPlayer1::PreProcess(SndPlayer1 *self, AudioProcessContext * /*ctx*/,
                           bool /*discontinuity*/, int aiRequestedCount)
{
    // A halfword store; the caller clamps its cascade to 256, so it is lossless there.
    self->mSamplesRequested = static_cast<u16>(aiRequestedCount);
    return 0;
}

// -------------------------------------------------------------------------------------
// WaitForStartTime @0x82B9C148 -- how much silence, if any, precedes a scheduled start.
//
// ARTIST's nonpositive branch is taken when the stream-time comparison is
// unordered at 0x82B9C160. A positive delay uses the ordered frame comparison.
// -------------------------------------------------------------------------------------
bool SndPlayer1::WaitForStartTime(AudioProcessContext *ctx, f64 adStartTime,
                                  u32 *apuSamples)
{
    const f64 ldDelta = adStartTime - ctx->mdStreamTime;
    if (ldDelta > 0.0)
    {
        const f32 lfFrames = static_cast<f32>(ctx->mpFormat->mfSampleRate * ldDelta);
        if (!(lfFrames < KF_MIX_FRAME))
            return false;
        // ARTIST 0x82B9C1A4: truncate to a 64-bit integer and store only its low word.
        __stfiwx(__fctidz(ctx->mfResampleGain * lfFrames), 0, apuSamples);
    }
    else
    {
        *apuSamples = 0;
    }
    return true;
}

// Declick @0x82B9C1C0 -- ramps the last sample of the previous request to silence. ARTIST reads
// the channel count and the stride once, ahead of the loop that stores samples
// (0x82B9C200..0x82B9C20C), and sinks the declick store out of the sample loop (0x82B9C258):
// both need the two sample pointers to be restrict.
BufferStatus SndPlayer1::Declick(Mixer *pMixer)
{
    SampleBuffer *pDstBuffer = pMixer->mpDstBuffer;
    f32 *__restrict pDeclickBuffer = GetDeclickBuffer();
    const u32 numSamples =
        mNumDeclickSamples < mSamplesRequested ? mNumDeclickSamples : mSamplesRequested;

    for (int channel = 0; channel < mOutputChannels; channel++)
    {
        f32 *__restrict pDst = pDstBuffer->LockChannel(channel);
        const f32 delta = pDeclickBuffer[channel] * (1.0f / static_cast<f32>(mNumDeclickSamples));
        for (u32 sample = 0; sample < numSamples; sample++)
        {
            pDeclickBuffer[channel] -= delta;
            pDst[sample] = pDeclickBuffer[channel];
        }
    }

    mNumDeclickSamples = static_cast<u8>(mNumDeclickSamples - numSamples);
    pMixer->SwapBuffers();
    pMixer->mbChannelCount = mOutputChannels;
    pMixer->mfSampleRate = mPreviousSampleRate;
    pMixer->mNumSamples = numSamples;
    if (mNumDeclickSamples == 0)
        mDcOffsetsGathered = 0;
    return BUFFERSTATUS_AVAILABLE;
}

// -------------------------------------------------------------------------------------
// AdvanceCurrentRequest @0x82B9C2E8 -- step the request cursor and refresh the cached
// "current request" fields.
//
// The two COUNT caches are cleared unconditionally; the handle and sample rate are
// refreshed ONLY for an active slot and are deliberately left STALE otherwise.
// -------------------------------------------------------------------------------------
void SndPlayer1::AdvanceCurrentRequest()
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

// -------------------------------------------------------------------------------------
// GetFeedSlot @0x82BA0380 -- claim the next feed slot, if it is free.
// -------------------------------------------------------------------------------------
bool SndPlayer1::GetFeedSlot(s32 *apiOutSlot)
{
    const u8 luSlot = mNextFeedSlotToFill;
    if (mFeedDesc[luSlot].feedState == FEEDSTATE_FREE)
    {
        *apiOutSlot = luSlot;
        u8 luNext = static_cast<u8>(mNextFeedSlotToFill + 1);
        if (luNext == KU_MAX_DECODERFEEDS)
            luNext = 0;
        mNextFeedSlotToFill = luNext;
        return true;
    }
    return false;
}

// -------------------------------------------------------------------------------------
// GetPpuTicksEvent @0x82BDD2D0 (vt[2]) -- `lwz r3, 0x50(r3) ; blr`: the timer client's
// accumulated CPU ticks.
// -------------------------------------------------------------------------------------
unsigned int SndPlayer1::GetPpuTicksEvent() const
{
    return mTimerClient.mCpuTicks;
}

// =====================================================================================
// STREAMPOOL RETAIL BEHAVIOR
//
// The pool decode
// (progress/scratch_dossiers/streampool_decode_codex.md, verified three independent ways):
// StreamPool::GetInstance @0x82B6BA68 reads its registry list head from the .bss global at
// 0x83271C7C, and NO INSTRUCTION IN THE ENTIRE IMAGE EVER WRITES THAT GLOBAL. So it returns
// null for every guid on the real console too. AcquireStream @0x82B6BAB0 then dereferences
// its `this` with no null guard (`lbz r11,0x28(r30)` @0x82B6BAD4), and PlayHandler passes the
// pool straight in, testing only the RESULT (@0x82BA431C).
//
// Therefore SndPlayer1's stream-open path is COMPILED-IN DEAD CODE: reaching it would fault
// on retail hardware. The guard is RequestExternal::playType (@0x82BA42E4) -- 0 (resident)
// skips the pool entirely, while 1 (streamed) and 2 (hybrid) walk into it. Retail works, so
// retail only ever gives a 'SnP1' voice resident requests; real streaming goes through the
// game's own fork 'JStr' (SndPlayer1_CgsStreamMod) and the module's IStreamProvider, which
// an independent decode confirmed never touches this pool.
//
// The pool home is faithful, not defensive.
// An empty registry whose lookup fails is EXACT -- it fails for the same reason the console's
// does. Do NOT add a null-pool guard the console lacks; that would hide a genuine content
// divergence behind silently different behaviour.
// =====================================================================================
void SndPlayer1::ReleaseEvent()
{
    StreamLostCallback(this);
    if (mbTimerAdded == 1)
        System::RemoveTimer(mpSystemUseGetSystemAccessor, &mTimerClient);
    if (mpRequestHandle != 0)
        mpSystemUseGetSystemAccessor->Free(mpRequestHandle, 0);
}

void SndPlayer1::GetFileInfo(void* apData, FileInfo* apInfo)
{
    BitGetter lBits;
    lBits.SetBitBuffer(apData);
    lBits.GetBits(4); // version
    lBits.GetBits(4); // codec
    apInfo->numChannels = static_cast<u8>(lBits.GetBits(6) + 1u);
    apInfo->sampleRate = lBits.GetBits(18);
    lBits.GetBits(3); // play type + loop flag
    apInfo->numSamples = lBits.GetBits(29);
}

f64 SndPlayer1::GetSamplePositionAttribute() const
{
    f64 lValue;
    std::memcpy(&lValue, &mAttribute[ATTRIBUTE_GETSAMPLEPOSITION], sizeof(lValue));
    return lValue;
}

f64 SndPlayer1::GetSampleLengthAttribute() const
{
    f64 lValue;
    std::memcpy(&lValue, &mAttribute[ATTRIBUTE_GETSAMPLELENGTH], sizeof(lValue));
    return lValue;
}

// EventEvent @0x82BA5C48 (vtable slot 1). The two play events share one path: the older parameter
// block is widened into a PlayParams1 first.
void SndPlayer1::EventEvent(int event, void *pParameterBuffer)
{
    System *pSystem = mpSystemUseGetSystemAccessor;

    if (event == EVENT_PLAY || event == EVENT_PLAY1)
    {
        SndPlayer1PlayParams tempParams;
        SndPlayer1PlayParams *pPlayParams;
        if (event == EVENT_PLAY)
        {
            const PlayLegacyParams *pOldParams = static_cast<const PlayLegacyParams *>(pParameterBuffer);
            tempParams.startTime = pOldParams->startTime;
            tempParams.streamFileOffset = pOldParams->streamFileOffset;
            tempParams.seekTime = 0.0;
            tempParams.pStreamFilePath = pOldParams->pStreamFilePath;
            tempParams.pRamData = pOldParams->pRamData;
            tempParams.pSeekTable = 0;
            tempParams.streamPoolGuid = pOldParams->streamPoolGuid;
            tempParams.expelMode = pOldParams->expelMode;
            tempParams.requestHandle = pOldParams->requestHandle;
            pPlayParams = &tempParams;
        }
        else
        {
            pPlayParams = static_cast<SndPlayer1PlayParams *>(pParameterBuffer);
        }

        *mpRequestHandle += 1.0f;
        if (*mpRequestHandle > static_cast<f32>(KI_MAX_REQUEST_HANDLE_VALUE))
            *mpRequestHandle = 1.0f;
        pPlayParams->requestHandle = *mpRequestHandle;
        if (event == EVENT_PLAY)
            static_cast<PlayLegacyParams *>(pParameterBuffer)->requestHandle = pPlayParams->requestHandle;

        size_t pathSize;
        if (pPlayParams->pStreamFilePath)
            pathSize = strlen(pPlayParams->pStreamFilePath) + 1;
        else
            pathSize = 1;

        const u32 sizeOfCommand = AlignUp<u32>(sizeof(SndPlayer1PlayCommand) + pathSize, 4);
        SndPlayer1PlayCommand *pCommand =
            static_cast<SndPlayer1PlayCommand *>(pSystem->GetCommandSlot(sizeOfCommand));
        pCommand->pObject = this;
        pCommand->handler = &SndPlayer1::PlayHandler;
        pCommand->requestHandle = *mpRequestHandle;
        pCommand->startTime = pPlayParams->startTime;
        pCommand->streamFileOffset = pPlayParams->streamFileOffset;
        pCommand->seekTime = pPlayParams->seekTime;
        pCommand->pRamData = pPlayParams->pRamData;
        pCommand->pSeekTable = pPlayParams->pSeekTable;
        pCommand->streamPoolGuid = pPlayParams->streamPoolGuid;
        pCommand->expelMode = static_cast<u8>(pPlayParams->expelMode);
        pCommand->sizeOfCommand = static_cast<u16>(sizeOfCommand);
        if (pathSize == 1)
            *reinterpret_cast<char *>(pCommand + 1) = '\0';
        else
            strcpy(reinterpret_cast<char *>(pCommand + 1), pPlayParams->pStreamFilePath);
    }
    else if (event == EVENT_STOP)
    {
        Command *pCommand = pSystem->GetCommandSlot(sizeof(Command));
        pCommand->handler = &SndPlayer1::StopHandler;
        pCommand->pObject = this;
    }
    else if (event == EVENT_ISREQUESTDONE)
    {
        SndPlayer1IsRequestDoneParams *pParams =
            static_cast<SndPlayer1IsRequestDoneParams *>(pParameterBuffer);
        f32 isRequestDone = 0.0f;
        if (pParams->requestHandle < mAttribute[ATTRIBUTE_GETCURRENTREQUEST].f32)
        {
            isRequestDone = 1.0f;
        }
        else if (pParams->requestHandle == mAttribute[ATTRIBUTE_GETCURRENTREQUEST].f32 ||
                 (pParams->requestHandle <= mLastRequestHandleProcessed &&
                  pParams->requestHandle > mLastRequestHandleSuccessfullyProcessed))
        {
            if (mAttribute[ATTRIBUTE_GETSAMPLELENGTH].f64 == 0.0)
                isRequestDone = 1.0f;
        }
        pParams->isRequestDone = isRequestDone;
    }
    else if (event == EVENT_GETREQUESTBUFFERED)
    {
        SndPlayer1GetRequestBufferedParams *pParams =
            static_cast<SndPlayer1GetRequestBufferedParams *>(pParameterBuffer);
        for (unsigned int i = 0; i < mMaxRequests; i++)
        {
            RequestInternal *pRequestInternal = GetRequestInternal(i);
            if (pRequestInternal->requestHandle == pParams->requestHandle &&
                IsRequestActive(pRequestInternal->state))
            {
                RequestExternal *pRequestExternal = &mpRequestExternal[i];
                if (pRequestExternal->playType == 1 || pRequestExternal->playType == 2)
                {
                    pParams->streamBytesBuffered = static_cast<f32>(pRequestExternal->numBytesFed);
                    pParams->isFullyBuffered = 0.0f;
                    if (pRequestExternal->pRwCoreStream)
                    {
                        if (pRequestInternal->loopStart >= 0 &&
                            static_cast<f32>(i) == mAttribute[ATTRIBUTE_GETCURRENTREQUEST].f32)
                        {
                            pParams->streamBytesBuffered +=
                                static_cast<f32>(pRequestExternal->pRwCoreStream->Gettable());
                        }
                        else
                        {
                            pParams->streamBytesBuffered += static_cast<f32>(
                                pRequestExternal->pRwCoreStream->Gettable(pRequestExternal->streamerRequestId));
                        }
                        if (pRequestExternal->pRwCoreStream->GetRequestState(
                                pRequestExternal->streamerRequestId) !=
                                rw::core::filesys::Stream::REQUESTSTATE_COMPLETED &&
                            pRequestExternal->pRwCoreStream->GetState() !=
                                rw::core::filesys::Stream::STATE_STOPPED)
                            return;
                    }
                    pParams->isFullyBuffered = 1.0f;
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
    else if (event == EVENT_MODIFYSTARTTIME)
    {
        const SndPlayer1ModifyStartTimeParams *pParams =
            static_cast<const SndPlayer1ModifyStartTimeParams *>(pParameterBuffer);
        SndPlayer1ModifyStartTimeCommand *pCommand = static_cast<SndPlayer1ModifyStartTimeCommand *>(
            pSystem->GetCommandSlot(sizeof(SndPlayer1ModifyStartTimeCommand)));
        pCommand->handler = &SndPlayer1::ModifyStartTimeHandler;
        pCommand->pObject = this;
        pCommand->startTime = pParams->newStartTime;
        pCommand->requestHandle = pParams->requestHandle;
    }
}

// PlayHandler @0x82BA41D8. DWARF sndplayer1.cpp:1487-1775 gives the locals, the scopes and the
// abort label.
int SndPlayer1::PlayHandler(Command *pCommand)
{
    SndPlayer1PlayCommand *pPlayCommand = static_cast<SndPlayer1PlayCommand *>(pCommand);
    SndPlayer1 *pThis = static_cast<SndPlayer1 *>(pPlayCommand->pObject);

    pThis->mLastRequestHandleProcessed = pPlayCommand->requestHandle;
    RequestInternal *pRequestInternal = pThis->GetRequestInternal(pThis->mNextFreeRequest);
    System *pSystem = pThis->mpSystemUseGetSystemAccessor;
    if (pRequestInternal->state == REQUESTSTATE_FREE)
    {
        RequestExternal *pRequestExternal = &pThis->mpRequestExternal[pThis->mNextFreeRequest];
        int seekSample;

        pRequestInternal->requestHandle = pPlayCommand->requestHandle;
        pRequestInternal->pDecoder = 0;
        pRequestInternal->startTime = pPlayCommand->startTime;
        pRequestExternal->streamFileOffset = pPlayCommand->streamFileOffset;
        pRequestExternal->expelMode = pPlayCommand->expelMode;
        pRequestInternal->state = REQUESTSTATE_QUEUED;
        pRequestExternal->numSamplesFed = 0;
        pRequestExternal->numBytesFed = 0;
        pRequestExternal->streamHandle = 0;
        pRequestExternal->streamerRequestId = 0;
        pRequestExternal->pStreamLoopFileName = 0;

        pThis->UnpackHeader(pThis->mNextFreeRequest, pPlayCommand->pRamData);

        // 0x82BA4278..0x82BA428C: fctiwz stored whole.
        seekSample = static_cast<int>(pRequestInternal->sampleRate * pPlayCommand->seekTime);
        if (seekSample <= 0)
            seekSample = 0;
        if (seekSample != 0)
        {
            if (pRequestExternal->playType == 2)
                seekSample = 0;
            if (pRequestInternal->loopStart >= 0)
                seekSample = 0;
        }
        if (pRequestInternal->numSamples <= seekSample)
        {
            pRequestInternal->numSamples = 0;
            goto abort;
        }

        pThis->SetSeekData(pThis->mNextFreeRequest, pPlayCommand->pSeekTable, seekSample);

        if (pRequestExternal->playType == 1 || pRequestExternal->playType == 2)
        {
            bool queueHead;

            pRequestExternal->pStreamPool = StreamPool::GetInstance(pPlayCommand->streamPoolGuid);
            pRequestExternal->streamHandle = pRequestExternal->pStreamPool->AcquireStream(
                pThis->mpVoice->mfPriority, &SndPlayer1::StreamLostCallback, pThis);
            if (!pRequestExternal->streamHandle)
            {
                pRequestInternal->numSamples = 0;
                goto abort;
            }
            pRequestExternal->pRwCoreStream =
                pRequestExternal->pStreamPool->GetRwCoreStream(pRequestExternal->streamHandle);

            // The path follows the fixed command (PDB PlayCommand is 0x38 bytes).
            const char *pFileName = reinterpret_cast<const char *>(pPlayCommand + 1);
            if (pRequestInternal->loopStart >= 0)
            {
                size_t stringLength = strlen(pFileName) + 1;
                pRequestExternal->pStreamLoopFileName = static_cast<char *>(
                    pSystem->Alloc(stringLength, "SndPlayer1 StreamLoopFileName", 16, 0));
                if (!pRequestExternal->pStreamLoopFileName)
                {
                    pRequestInternal->numSamples = 0;
                    goto abort;
                }
                MemCpy(pRequestExternal->pStreamLoopFileName, pFileName, stringLength);
            }

            queueHead = true;
            if (pRequestExternal->playType == 2 && pRequestInternal->loopStart >= 0 &&
                pRequestExternal->gigaSamplesInRam > pRequestInternal->loopStart)
                queueHead = false;
            if (queueHead)
            {
                pRequestExternal->streamerRequestId = pRequestExternal->pRwCoreStream->QueueFile(
                    pFileName,
                    static_cast<s64>(pRequestExternal->streamFileOffset) + pRequestExternal->mChunkOffset,
                    &SndPlayer1::SndPlayer1ChunkParser, pThis);
            }

            if (pRequestInternal->loopStart >= 0)
            {
                bool queueTail = true;
                if (pRequestExternal->playType == 2 &&
                    pRequestExternal->gigaSamplesInRam >= pRequestInternal->numSamples)
                    queueTail = false;
                if (queueTail)
                {
                    for (int i = 0; i < 2; i++)
                    {
                        const int requestId = pRequestExternal->pRwCoreStream->QueueFile(
                            pFileName,
                            static_cast<s64>(pRequestExternal->loopStartStreamOffset +
                                             pRequestExternal->streamFileOffset),
                            &SndPlayer1::SndPlayer1ChunkParser, pThis);
                        if (pRequestExternal->streamerRequestId == 0)
                            pRequestExternal->streamerRequestId = requestId;
                    }
                }
            }
        }

        pRequestInternal->state = REQUESTSTATE_QUEUED;
        pThis->mNextFreeRequest =
            IncrementCircularIndex(pThis->mNextFreeRequest, pThis->mMaxRequests);
        pThis->mLastRequestHandleSuccessfullyProcessed = pPlayCommand->requestHandle;
        return pPlayCommand->sizeOfCommand;

    abort:
        pRequestInternal->state = REQUESTSTATE_FREE;
    }
    return pPlayCommand->sizeOfCommand;
}

int SndPlayer1::StopHandler(Command *rawCommand)
{
    SndPlayer1 *self = static_cast<SndPlayer1 *>(rawCommand->pObject);
    for (u32 index = 0; index < self->mMaxRequests; ++index)
    {
        if (self->GetRequestInternal(index)->state != REQUESTSTATE_FREE)
            self->RemoveRequest(index);
    }
    self->mCurrentRequest = 0;
    self->mNextFreeRequest = 0;
    self->mNextRequestToFree = 0;
    self->mCurrentRequestSamplesPlayed = 0;
    self->mCurrentRequestNumSamples = 0;
    self->mNextFeedSlotToFill = 0;
    self->mNextFeedSlotToFree = 0;
    self->mNumDeclickSamples = 16;
    return static_cast<int>(sizeof(Command));
}

int SndPlayer1::ModifyStartTimeHandler(Command *rawCommand)
{
    const SndPlayer1ModifyStartTimeCommand *command =
        static_cast<const SndPlayer1ModifyStartTimeCommand *>(rawCommand);
    SndPlayer1 *self = static_cast<SndPlayer1 *>(command->pObject);
    const u8 maxRequests = self->mMaxRequests;
    for (u32 index = 0; index < maxRequests; ++index)
    {
        RequestInternal *request = self->GetRequestInternal(index);
        if (request->requestHandle != command->requestHandle ||
            !self->IsRequestActive(request->state))
            continue;
        if (request->startTime > self->mpSystemUseGetSystemAccessor->mfSystemTime)
            request->startTime = command->startTime;
        break;
    }
    return static_cast<int>(sizeof(SndPlayer1ModifyStartTimeCommand));
}

void SndPlayer1::RemoveRequest(u32 index)
{
    System *system = mpSystemUseGetSystemAccessor;
    RequestInternal *request = GetRequestInternal(index);
    RequestExternal &external = mpRequestExternal[index];

    if (request->pDecoder != 0)
    {
        request->pDecoder->Release();
        request->pDecoder = 0;
    }

    for (u32 slot = 0; slot < KU_MAX_DECODERFEEDS; ++slot)
    {
        SndPlayer1FeedDesc &feed = mFeedDesc[slot];
        if (feed.requestIndex != index)
            continue;
        feed.feedState = FEEDSTATE_FREE;
        if (feed.pChunkInfo != 0)
        {
            external.numBytesFed -= feed.pChunkInfo->muSize;
            if (external.streamHandle != 0)
                external.pRwCoreStream->ReleaseChunk(feed.pChunkInfo);
            feed.pChunkInfo = 0;
        }
    }

    if (external.streamHandle != 0)
    {
        system->Lock();
        external.pStreamPool->ReleaseStream(external.streamHandle);
        system->Unlock();
    }
    if (external.pStreamLoopFileName != 0)
        system->Free(external.pStreamLoopFileName, 0);
    request->state = REQUESTSTATE_FREE;
    if (external.expelMode == 1)
        Voice::ExpelAfterDecay(mpVoice);
}

void SndPlayer1::StreamLostCallback(void *context)
{
    SndPlayer1 *self = static_cast<SndPlayer1 *>(context);
    for (u32 index = 0; index < self->mMaxRequests; ++index)
    {
        if (self->GetRequestInternal(index)->state != REQUESTSTATE_FREE)
            self->RemoveRequest(index);
    }
    self->mCurrentRequest = 0;
    self->mNextFreeRequest = 0;
    self->mNextRequestToFree = 0;
}

void SndPlayer1::RequestCleanup()
{
    while (GetRequestInternal(mNextRequestToFree)->state == REQUESTSTATE_COMPLETE)
    {
        RemoveRequest(mNextRequestToFree);
        mNextRequestToFree = IncrementCircularIndex(mNextRequestToFree, mMaxRequests);
    }
}

// FeedCleanup @0x82BA0268 -- hands decoded chunks back to their stream.
void SndPlayer1::FeedCleanup()
{
    while (mNextFeedSlotToCleanup != mNextFeedSlotToFree)
    {
        SndPlayer1FeedDesc *pFeedDesc = &mFeedDesc[mNextFeedSlotToCleanup];
        if (pFeedDesc->feedState == FEEDSTATE_DECODECOMPLETED)
        {
            RequestInternal *pRequestInternal = GetRequestInternal(pFeedDesc->requestIndex);
            if (pRequestInternal->pDecoder->GetSamplesRemaining(pFeedDesc->decoderRequestHandle) == 0)
            {
                pFeedDesc->feedState = FEEDSTATE_FREE;
                if (pFeedDesc->pChunkInfo)
                {
                    RequestExternal *pRequestExternal = &mpRequestExternal[pFeedDesc->requestIndex];
                    pRequestExternal->numBytesFed -= pFeedDesc->pChunkInfo->muSize;
                    if (pFeedDesc->pRwCoreStream)
                        pFeedDesc->pRwCoreStream->ReleaseChunk(pFeedDesc->pChunkInfo);
                    pFeedDesc->pChunkInfo = 0;
                }
            }
        }
        mNextFeedSlotToCleanup =
            IncrementCircularIndex(mNextFeedSlotToCleanup, static_cast<u8>(KU_MAX_DECODERFEEDS));
    }
}

rw::core::filesys::Stream::ParseReturnValue SndPlayer1::SndPlayer1ChunkParser(
    void *buffer, u32 available, s32 /*requestId*/, void * /*context*/,
    bool (* /*filter*/)(void *, void *), void * /*filterContext*/, u32 *consumed)
{
    if (available < 8)
        return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
    // ARTIST 0x82BA400C and 0x82BA4050 copy four bytes through an aligned local.
    u32 size;
    u8 *bytes = static_cast<u8 *>(buffer);
    u8 *wordBytes = reinterpret_cast<u8 *>(&size);
    wordBytes[0] = bytes[0];
    wordBytes[1] = bytes[1];
    wordBytes[2] = bytes[2];
    wordBytes[3] = bytes[3];
    const u32 isLast = size >> 31;
    size &= 0x7FFFFFFFu;
    if (size > available)
        return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
    *consumed = size;
    if (isLast == 1)
    {
        bytes[0] = wordBytes[0];
        bytes[1] = wordBytes[1];
        bytes[2] = wordBytes[2];
        bytes[3] = wordBytes[3];
        return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
    }
    return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
}

void SndPlayer1::UnpackHeader(u32 auRequestIndex, void *apPacked)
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
    // ARTIST narrows the loop bit to a byte at 0x82B9BFD0.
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

    external.pSampleData = static_cast<char *>(apPacked) + (bits.GetBitPosition() >> 3);
}

void SndPlayer1::SetSeekData(unsigned int requestIndex, void *pSeekTable, int seekSample)
{
    RequestInternal *pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal *pRequestExternal = &mpRequestExternal[requestIndex];
    if (seekSample > 0 && pSeekTable)
    {
        SeekTableParser seekTableParser;
        seekTableParser.Parse(pSeekTable, seekSample);
        pRequestInternal->numSamplesToSkipDecoder = seekTableParser.GetDecoderSkip();
        pRequestInternal->numSamplesToSkipStream = seekTableParser.GetStreamSkip();
        pRequestExternal->mPlayerSkip = seekTableParser.GetPlayerSkip();
        pRequestExternal->mChunkOffset = seekTableParser.GetChunkOffset();
        pRequestExternal->pSeekData = seekTableParser.GetSeekData();
        pRequestExternal->mSeekDataVersion = seekTableParser.GetSeekDataVersion();
        pRequestExternal->mIsNewFeedChunk = seekTableParser.IsNewFeedChunk();
        pRequestInternal->numSamplesToSkipPlayer = 0;
        pRequestExternal->numSamplesFed = pRequestInternal->numSamplesToSkipStream;
    }
    else
    {
        pRequestInternal->numSamplesToSkipDecoder = 0;
        pRequestExternal->mPlayerSkip = 0;
        pRequestExternal->mChunkOffset = 0;
        pRequestExternal->pSeekData = 0;
        pRequestExternal->mIsNewFeedChunk = true;
        pRequestInternal->numSamplesToSkipPlayer = 0;
        pRequestInternal->numSamplesToSkipStream = 0;
    }
}

// X360 audio PDB: sndplayer1.cpp:1918, inlined at 0x82BA647C..0x82BA6494.
void *SndPlayer1::GetDecoderHandle(DecoderRegistry *pDecoderRegistry, int codec)
{
    void *decoderHandle = pDecoderRegistry->GetDecoderHandle(sDecoderGuidLut[codec].guid);
    return decoderHandle;
}

// StartRequest @0x82BA6438. DWARF sndplayer1.cpp:2367-2439 gives the locals and the abort label.
bool SndPlayer1::StartRequest(unsigned int requestIndex)
{
    System *pSystem = mpSystemUseGetSystemAccessor;
    RequestInternal *pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal *pRequestExternal = &mpRequestExternal[requestIndex];

    pSystem->Lock();

    DecoderRegistry *pDecoderRegistry = System::GetDecoderRegistry(mpSystemUseGetSystemAccessor);
    void *decoderHandle =
        GetDecoderHandle(pDecoderRegistry, pRequestExternal->codec);
    pRequestInternal->pDecoder = pDecoderRegistry->DecoderFactory(
        decoderHandle, pRequestInternal->numChannels, KU_MAX_DECODERFEEDS,
        mpSystemUseGetSystemAccessor);
    if (!pRequestInternal->pDecoder)
        goto abort;

    {
        pRequestInternal->decoderInstanceSize =
            static_cast<u16>(pRequestInternal->pDecoder->GetInstanceSize());
        bool isSeeking = pRequestInternal->numSamplesToSkipStream != 0 ||
                         pRequestInternal->numSamplesToSkipDecoder != 0 ||
                         pRequestExternal->mPlayerSkip != 0;

        if (pRequestExternal->playType == 0 || pRequestExternal->playType == 2)
        {
            int slot;
            GetFeedSlot(&slot);
            pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
            pRequestExternal->pNextChunk = SubmitChunk(
                pRequestExternal->pSampleData + pRequestExternal->mChunkOffset, requestIndex,
                pRequestExternal->mIsNewFeedChunk, isSeeking);
        }
        else
        {
            if (!StreamNextChunk(requestIndex, pRequestExternal->mIsNewFeedChunk, isSeeking))
            {
                if (pRequestInternal->pDecoder)
                {
                    pRequestInternal->pDecoder->Release();
                    pRequestInternal->pDecoder = 0;
                }
                goto abort;
            }
        }
    }

    pSystem->Unlock();
    return true;

abort:
    pSystem->Unlock();
    return false;
}

// SubmitChunk @0x82BA4570
char *SndPlayer1::SubmitChunk(char *pChunk, unsigned int requestIndex, bool resetDecoder,
                              bool isSeeking)
{
    SndPlayerChunkHeader *pChunkHeader = reinterpret_cast<SndPlayerChunkHeader *>(pChunk);
    RequestInternal *pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal *pRequestExternal = &mpRequestExternal[requestIndex];
    int numBytes;
    int numSamples;
    ENDIAN::PutUB(numBytes, pChunkHeader->bytes);
    ENDIAN::PutUB(numSamples, pChunkHeader->samples);

    SndPlayer1FeedDesc *pSndPlayer1FeedDesc = &mFeedDesc[pRequestExternal->feedSlotLatest];
    pSndPlayer1FeedDesc->feedState = FEEDSTATE_FED;
    pSndPlayer1FeedDesc->chunkSamplesPlayed = 0;
    pSndPlayer1FeedDesc->requestIndex = static_cast<u8>(requestIndex);
    pSndPlayer1FeedDesc->pRwCoreStream = pRequestExternal->pRwCoreStream;

    if (!isSeeking)
    {
        pSndPlayer1FeedDesc->decoderRequestHandle = pRequestInternal->pDecoder->Feed(
            pChunkHeader + 1, numSamples,
            resetDecoder ? Decoder::FEEDTYPE_NEW : Decoder::FEEDTYPE_CONTINUE, 0, 0, 0);
    }
    else
    {
        pSndPlayer1FeedDesc->chunkSamplesPlayed = pRequestInternal->numSamplesToSkipDecoder;
        pSndPlayer1FeedDesc->decoderRequestHandle = pRequestInternal->pDecoder->Feed(
            pChunkHeader + 1, numSamples,
            resetDecoder ? Decoder::FEEDTYPE_NEW : Decoder::FEEDTYPE_CONTINUE,
            pRequestInternal->numSamplesToSkipDecoder,
            static_cast<const u8 *>(pRequestExternal->pSeekData), pRequestExternal->mSeekDataVersion);
    }

    pRequestExternal->numSamplesFed += numSamples;
    return pChunk + numBytes;
}

// StreamNextChunk @0x82BA6080
bool SndPlayer1::StreamNextChunk(unsigned int requestIndex, bool resetDecoder, bool isSeeking)
{
    RequestInternal *pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal *pRequestExternal = &mpRequestExternal[requestIndex];
    if (pRequestInternal->state == REQUESTSTATE_QUEUED && pRequestExternal->streamerRequestId != 0)
    {
        if (pRequestExternal->pRwCoreStream->GetRequestState(pRequestExternal->streamerRequestId) ==
            rw::core::filesys::Stream::REQUESTSTATE_FREE)
        {
            pRequestInternal->numSamples = 0;
            return false;
        }
    }

    rw::core::filesys::Chunk *pChunkInfo = pRequestExternal->pRwCoreStream->GetChunk();
    if (pChunkInfo)
    {
        int slot;
        bool slotObtained = GetFeedSlot(&slot);
        pRequestExternal->numBytesFed += pChunkInfo->muSize;
        if (slotObtained)
        {
            pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
            mFeedDesc[slot].pChunkInfo = pChunkInfo;
            SubmitChunk(reinterpret_cast<char *>(pChunkInfo->mpData), requestIndex, resetDecoder,
                        isSeeking);
            return true;
        }
    }
    return false;
}

// HandleLoopStart @0x82BA6160
bool SndPlayer1::HandleLoopStart(unsigned int requestIndex)
{
    RequestInternal *pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal *pRequestExternal = &mpRequestExternal[requestIndex];
    if (pRequestExternal->playType == 0)
    {
        int slot;
        pRequestExternal->pLoopStartChunk = pRequestExternal->pNextChunk;
        GetFeedSlot(&slot);
        pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
        pRequestExternal->pNextChunk =
            SubmitChunk(pRequestExternal->pNextChunk, requestIndex, true, false);
    }
    else if (pRequestExternal->playType == 1)
    {
        if (!StreamNextChunk(requestIndex, true, false))
            return false;
    }
    else
    {
        if (pRequestInternal->loopStart < pRequestExternal->gigaSamplesInRam)
        {
            int slot;
            pRequestExternal->pLoopStartChunk = pRequestExternal->pNextChunk;
            GetFeedSlot(&slot);
            pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
            pRequestExternal->pNextChunk =
                SubmitChunk(pRequestExternal->pNextChunk, requestIndex, true, false);
        }
        else
        {
            if (!StreamNextChunk(requestIndex, true, false))
                return false;
        }
    }
    return true;
}

// HandleSampleEnd @0x82BA6248
bool SndPlayer1::HandleSampleEnd(unsigned int requestIndex, bool *requestCompleted)
{
    RequestInternal *pRequestInternal = GetRequestInternal(requestIndex);
    RequestExternal *pRequestExternal = &mpRequestExternal[requestIndex];
    if (pRequestInternal->loopStart >= 0)
    {
        *requestCompleted = false;
        if (pRequestExternal->playType == 0)
        {
            int slot;
            if (pRequestInternal->loopStart == 0)
                pRequestExternal->pLoopStartChunk = pRequestExternal->pSampleData;
            GetFeedSlot(&slot);
            pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
            pRequestExternal->numSamplesFed = pRequestInternal->loopStart;
            pRequestExternal->pNextChunk =
                SubmitChunk(pRequestExternal->pLoopStartChunk, requestIndex, true, false);
        }
        else if (pRequestExternal->playType == 1)
        {
            pRequestExternal->pRwCoreStream->QueueFile(
                pRequestExternal->pStreamLoopFileName,
                static_cast<s64>(pRequestExternal->loopStartStreamOffset +
                                 pRequestExternal->streamFileOffset),
                &SndPlayer1::SndPlayer1ChunkParser, this);
            pRequestExternal->numSamplesFed = pRequestInternal->loopStart;
            if (!StreamNextChunk(requestIndex, true, false))
                return false;
        }
        else
        {
            bool queueTail;
            pRequestExternal->numSamplesFed = pRequestInternal->loopStart;
            if (pRequestInternal->loopStart < pRequestExternal->gigaSamplesInRam)
            {
                int slot;
                if (pRequestInternal->loopStart == 0)
                    pRequestExternal->pLoopStartChunk = pRequestExternal->pSampleData;
                GetFeedSlot(&slot);
                pRequestExternal->feedSlotLatest = static_cast<u8>(slot);
                pRequestExternal->pNextChunk =
                    SubmitChunk(pRequestExternal->pLoopStartChunk, requestIndex, true, false);
            }

            queueTail = true;
            if (pRequestExternal->gigaSamplesInRam >= pRequestInternal->numSamples)
                queueTail = false;
            if (queueTail)
            {
                pRequestExternal->pRwCoreStream->QueueFile(
                    pRequestExternal->pStreamLoopFileName,
                    static_cast<s64>(pRequestExternal->loopStartStreamOffset +
                                     pRequestExternal->streamFileOffset),
                    &SndPlayer1::SndPlayer1ChunkParser, this);
                if (pRequestInternal->loopStart >= pRequestExternal->gigaSamplesInRam)
                {
                    if (!StreamNextChunk(requestIndex, true, false))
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

// Decode takes the mixer's SampleBuffer (PDB: Decoder::Decode( SampleBuffer *, int )); this
// tree still names its view of that record DecoderBuffer.
static DecoderBuffer *AsDecoderBuffer(SampleBuffer *apBuffer)
{
    return reinterpret_cast<DecoderBuffer *>(apBuffer);
}

// Process @0x82BA0568. The scratch the decoder instance needs is carved off the system's stack
// allocator (rounded up to 128 bytes) for as long as mpLoadedDecoder is set.
BufferStatus SndPlayer1::Process(PlugIn *pPlugIn, Mixer *pMixer, bool /*discontinuity*/)
{
    SndPlayer1 *pThis = static_cast<SndPlayer1 *>(pPlugIn);
    if (pThis->mNumDeclickSamples && pThis->mDcOffsetsGathered)
        return pThis->Declick(pMixer);

    pThis->mpLoadedDecoder = 0;
    RequestInternal *pRequestInternal = pThis->GetRequestInternal(pThis->mCurrentRequest);
    u8 *pMem = 0;
    u8 *pLastTop = 0;
    int samplesSkipped = 0;
    int samplesDecoded = 0;

    if (!pThis->IsRequestActive(pRequestInternal->state))
        goto abort;

    {
        while (pRequestInternal->numSamples == 0)
        {
            pRequestInternal->state = REQUESTSTATE_COMPLETE;
            pThis->AdvanceCurrentRequest();
            pRequestInternal = pThis->GetRequestInternal(pThis->mCurrentRequest);
            if (!pThis->IsRequestActive(pRequestInternal->state))
                goto abort;
        }

        if (pRequestInternal->sampleRate != pThis->mPreviousSampleRate ||
            pRequestInternal->numChannels != pThis->mOutputChannels)
        {
            pMixer->mNumSamples = 0;
            pMixer->mbChannelCount = pRequestInternal->numChannels;
            pMixer->mfSampleRate = pRequestInternal->sampleRate;
            pThis->mPreviousSampleRate = pRequestInternal->sampleRate;
            pThis->mOutputChannels = pRequestInternal->numChannels;
            return BUFFERSTATUS_AVAILABLE;
        }

        while (pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FREE &&
               pThis->mNextFeedSlotToFree != pThis->mNextFeedSlotToFill)
        {
            pThis->mNextFeedSlotToFree = IncrementCircularIndex(
                pThis->mNextFeedSlotToFree, static_cast<u8>(KU_MAX_DECODERFEEDS));
        }

        if (pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FED)
        {
            if (pRequestInternal->startTime != 0.0)
            {
                u32 silentSamples;
                if (!pThis->WaitForStartTime(pMixer, pRequestInternal->startTime, &silentSamples))
                {
                    pThis->mCurrentRequestSamplesPlayed = 0;
                    goto abort;
                }
                if (silentSamples)
                {
                    if (silentSamples >= pThis->mSamplesRequested)
                        silentSamples = pThis->mSamplesRequested;
                    SampleBuffer *pDstBuffer = pMixer->mpDstBuffer;
                    const u32 numBytes = silentSamples * sizeof(f32);
                    for (u32 channel = 0; channel < pRequestInternal->numChannels; ++channel)
                        XMemSet(pDstBuffer->LockChannel(channel), 0, numBytes);

                    pMixer->mNumSamples = silentSamples;
                    pMixer->SwapBuffers();
                    pMixer->mbChannelCount = pRequestInternal->numChannels;
                    pMixer->mfSampleRate = pRequestInternal->sampleRate;
                    pThis->mCurrentRequestSamplesPlayed = 0;
                    return BUFFERSTATUS_AVAILABLE;
                }
                pRequestInternal->startTime = 0.0;
            }

            {
                StackAllocator *pStackAllocator = static_cast<StackAllocator *>(
                    pThis->mpSystemUseGetSystemAccessor->mpObjectTable);
                pLastTop = pStackAllocator->mpTop;
                pStackAllocator->mpTop -= (pRequestInternal->decoderInstanceSize + 127) & ~127;
                pMem = pStackAllocator->mpTop;
            }

            pThis->mpLoadedDecoder = pRequestInternal->pDecoder;
            int samplesRemaining = pThis->mpLoadedDecoder->GetSamplesRemaining(
                pThis->mFeedDesc[pThis->mNextFeedSlotToFree].decoderRequestHandle);

            int samplesToSkip = samplesRemaining < pRequestInternal->numSamplesToSkipPlayer
                                    ? samplesRemaining
                                    : pRequestInternal->numSamplesToSkipPlayer;
            int samplesToDecode = pThis->mSamplesRequested < samplesRemaining - samplesToSkip
                                      ? pThis->mSamplesRequested
                                      : samplesRemaining - samplesToSkip;

            pRequestInternal = pThis->GetRequestInternal(pThis->mCurrentRequest);
            SampleBuffer *pDstBuffer = pMixer->mpDstBuffer;
            while (samplesToSkip != 0)
            {
                int samples = samplesToSkip < Mixer::KU_FRAME_SIZE ? samplesToSkip : Mixer::KU_FRAME_SIZE;
                samplesToSkip -= samples;
                samplesSkipped += pThis->mpLoadedDecoder->Decode(AsDecoderBuffer(pDstBuffer), samples);
            }
            samplesDecoded = pThis->mpLoadedDecoder->Decode(AsDecoderBuffer(pDstBuffer), samplesToDecode);

            pMixer->SwapBuffers();
            pMixer->mNumSamples = samplesDecoded;
            pMixer->mbChannelCount = pRequestInternal->numChannels;
            pMixer->mfSampleRate = pRequestInternal->sampleRate;

            pThis->mCurrentRequestHandle = pRequestInternal->requestHandle;
            if (pThis->mCurrentRequestSamplesPlayed == 0)
            {
                pThis->mCurrentRequestSamplesPlayed =
                    pRequestInternal->numSamplesToSkipStream + pRequestInternal->numSamplesToSkipDecoder;
            }
            samplesRemaining = samplesRemaining - samplesDecoded - samplesSkipped;
            pThis->mCurrentRequestSamplesPlayed += samplesDecoded + samplesSkipped;
            pThis->mCurrentRequestSampleRate = pRequestInternal->sampleRate;
            pThis->mCurrentRequestNumSamples = pRequestInternal->numSamples;
            pThis->mFeedDesc[pThis->mNextFeedSlotToFree].chunkSamplesPlayed +=
                samplesDecoded + samplesSkipped;

            if (pThis->mCurrentRequestSamplesPlayed == pRequestInternal->numSamples)
            {
                if (pRequestInternal->loopStart >= 0)
                {
                    pThis->mCurrentRequestSamplesPlayed = pRequestInternal->loopStart;
                }
                else
                {
                    pRequestInternal->state = REQUESTSTATE_COMPLETE;
                    if (pThis->mpLoadedDecoder)
                    {
                        pThis->mpLoadedDecoder = 0;
                        static_cast<StackAllocator *>(
                            pThis->mpSystemUseGetSystemAccessor->mpObjectTable)->mpTop = pLastTop;
                    }
                    pThis->AdvanceCurrentRequest();
                    pRequestInternal = pThis->GetRequestInternal(pThis->mCurrentRequest);
                    if (pThis->IsRequestActive(pRequestInternal->state) && pRequestInternal->pDecoder)
                    {
                        StackAllocator *pStackAllocator = static_cast<StackAllocator *>(
                            pThis->mpSystemUseGetSystemAccessor->mpObjectTable);
                        pLastTop = pStackAllocator->mpTop;
                        pStackAllocator->mpTop -= (pRequestInternal->decoderInstanceSize + 127) & ~127;
                        pMem = pStackAllocator->mpTop;
                        pThis->mpLoadedDecoder = pRequestInternal->pDecoder;
                    }
                }
            }

            while (samplesRemaining == 0 &&
                   pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FED)
            {
                pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState = FEEDSTATE_DECODECOMPLETED;
                pThis->mNextFeedSlotToFree = IncrementCircularIndex(
                    pThis->mNextFeedSlotToFree, static_cast<u8>(KU_MAX_DECODERFEEDS));
                if (pThis->mpLoadedDecoder &&
                    pThis->mFeedDesc[pThis->mNextFeedSlotToFree].feedState == FEEDSTATE_FED)
                {
                    samplesRemaining = pThis->mpLoadedDecoder->GetSamplesRemaining(pThis->mFeedDesc[pThis->mNextFeedSlotToFree].decoderRequestHandle);
                }
            }
        }
    }

abort:
    if (pThis->mpLoadedDecoder)
    {
        pThis->mpLoadedDecoder = 0;
        if (pMem)
            static_cast<StackAllocator *>(
                pThis->mpSystemUseGetSystemAccessor->mpObjectTable)->mpTop = pLastTop;
    }

    pMixer->mbChannelCount = pThis->mOutputChannels;
    pMixer->mfSampleRate = pThis->mPreviousSampleRate;
    if (samplesDecoded == 0 && samplesSkipped == 0 && pThis->mSamplesRequested != 0)
        return BUFFERSTATUS_UNAVAILABLE;

    if (samplesDecoded != 0)
    {
        SampleBuffer *pSrcBuffer = pMixer->mpSrcBuffer;
        const u8 channels = pMixer->mbChannelCount < pThis->mMaxChannels ? pMixer->mbChannelCount
                                                                         : pThis->mMaxChannels;
        f32 *pDeclickBuffer = pThis->GetDeclickBuffer();
        for (u32 channel = 0; channel < channels; ++channel)
            pDeclickBuffer[channel] = pSrcBuffer->LockChannel(channel)[samplesDecoded - 1];
        pThis->mDcOffsetsGathered = 1;
        return BUFFERSTATUS_AVAILABLE;
    }
    pMixer->mNumSamples = 0;
    return BUFFERSTATUS_AVAILABLE;
}

// RwacTimerClient @0x82BA6980. DWARF sndplayer1.cpp:632-648 gives the locals.
void SndPlayer1::RwacTimerClient(void *pContext, f32 /*timeToNextCall*/)
{
    SndPlayer1 *pThis = static_cast<SndPlayer1 *>(pContext);
    if (pThis->mpVoice->mucState == 2)
        return;

    pThis->FeedCleanup();
    pThis->RequestCleanup();

    RequestInternal *pRequestInternal = pThis->GetRequestInternal(pThis->mCurrentRequest);
    RequestExternal *pRequestExternal;
    u8 requestIndex = pThis->mCurrentRequest;

    if (!pThis->IsRequestActive(pRequestInternal->state))
    {
        pThis->mAttribute[ATTRIBUTE_GETCURRENTREQUEST].f32 = pThis->mCurrentRequestHandle;
        pThis->mAttribute[ATTRIBUTE_GETSAMPLELENGTH].f64 = 0.0;
        pThis->mAttribute[ATTRIBUTE_GETSAMPLEPOSITION].f64 = 0.0;
        return;
    }

    pThis->mAttribute[ATTRIBUTE_GETCURRENTREQUEST].f32 = pThis->mCurrentRequestHandle;
    pThis->mAttribute[ATTRIBUTE_GETSAMPLELENGTH].f64 =
        static_cast<f64>(pThis->mCurrentRequestNumSamples) / pThis->mCurrentRequestSampleRate;
    pThis->mAttribute[ATTRIBUTE_GETSAMPLEPOSITION].f64 =
        static_cast<f64>(pThis->mCurrentRequestSamplesPlayed) / pThis->mCurrentRequestSampleRate;

    while (pRequestInternal->numSamples == 0)
    {
        requestIndex = IncrementCircularIndex(requestIndex, pThis->mMaxRequests);
        pRequestInternal = pThis->GetRequestInternal(requestIndex);
        if (!pThis->IsRequestActive(pRequestInternal->state))
            return;
    }

    while (pThis->IsRequestActive(pRequestInternal->state) &&
           pThis->mFeedDesc[pThis->mNextFeedSlotToFill].feedState == FEEDSTATE_FREE)
    {
        pRequestExternal = &pThis->mpRequestExternal[requestIndex];
        if (pRequestExternal->streamHandle)
            pRequestExternal->pStreamPool->SetStreamPriority(
                pRequestExternal->streamHandle, pThis->mpVoice->mfPriority);

        if (pRequestInternal->state == REQUESTSTATE_QUEUED)
        {
            if (!pThis->StartRequest(requestIndex))
                return;
            pRequestInternal->state = REQUESTSTATE_FEEDING;
            if (pRequestExternal->codec == 3 && pRequestInternal->startTime == 0.0 &&
                requestIndex == pThis->mCurrentRequest)
            {
                pRequestInternal->startTime = pThis->mpSystemUseGetSystemAccessor->mfSystemTime +
                                              0.005333333333333333 /* 0x820B6460 */;
            }
        }

        if (pRequestInternal->state == REQUESTSTATE_FEEDING &&
            pThis->mFeedDesc[pThis->mNextFeedSlotToFill].feedState == FEEDSTATE_FREE)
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
                    pRequestInternal->state = REQUESTSTATE_FEEDCOMPLETE;
                    requestIndex = IncrementCircularIndex(requestIndex, pThis->mMaxRequests);
                    if (requestIndex == pThis->mCurrentRequest)
                        return;
                    pRequestInternal = pThis->GetRequestInternal(requestIndex);
                }
            }
            else
            {
                if (!pThis->StreamNextChunk(requestIndex, false, false))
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

// The codec index to decoder guid table (ARTIST 0x82174578, eight entries).
const SndPlayer1::DecoderIndexToGuidDesc SndPlayer1::sDecoderGuidLut[] = {
    { 0x58617330u }, { 0x454C3330u }, { 0x50364230u }, { 0x45586D30u },
    { 0x58617331u }, { 0x454C3331u }, { 0x4C333250u }, { 0x4C333253u }
};

static PlugInDescRunTime g_SndPlayer1Desc = {
    "SndPlayer1",
    reinterpret_cast<void *>(&SndPlayer1::GetSize),
    &SndPlayer1::CreateInstance,
    reinterpret_cast<void *>(&SndPlayer1::PreProcess),
    reinterpret_cast<void *>(&SndPlayer1::Process),
    0, 0, 0, 0,
    0,
    SndPlayer1::KU_GUID,
    0, 1, 3, 6, 0, 1,
    0
};

PlugInDescRunTime *SndPlayer1::GetPlugInDescRunTime()
{
    return &g_SndPlayer1Desc;
}

} // namespace core
} // namespace audio
} // namespace rw
