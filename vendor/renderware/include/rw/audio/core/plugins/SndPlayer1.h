#pragma once

// =====================================================================================
// rw::audio::core::SndPlayer1 -- the engine's sample player: the SOURCE stage of every
// splice voice ('SnP1' is stage 0 of all 88 of them), and the gate the whole splice-voice
// staging waits on.
//
// It owns a ring of REQUESTS (each a scheduled sound: start time, decoder, sample range,
// loop point) and a ring of FEEDS (each a chunk handed to the decoder). A play event queues
// a request; the per-frame timer starts it, creates its decoder and pumps chunks in; and
// Process pulls decoded samples out into the mixer's buffer.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the asm is
// authoritative. Full body decode, adversarially verified:
// progress/scratch_dossiers/sndplayer1_bodies_decode.md -- READ ITS VERIFICATION SECTION
// before touching this type; it enumerates about a dozen places where the natural
// transliteration of this class is WRONG on x64.
//
// ⭐ NAMES come from the same class one minor version older. The ARTIST build is 3.03-era and ADDS
// fields; those are marked [3.03] below. Where the two disagree the ARTIST asm wins, and the one
// place it matters is called out at mpRequestHandle.
//
// Descriptor off_82F901C4 'SnP1', plugInType 0 (SOURCE stage), 1 constructor parameter,
// 3 attributes, 6 events.
// =====================================================================================

#include "types.hpp"                        // f32, f64, s32, u32, u16, u8
#include "rw/audio/core/PlugIn.h"           // PlugIn (polymorphic base) + Attribute_t + System
#include "rw/audio/core/TimerHandle.h"      // TimerHandle (the per-frame timer client)
#include "rw/audio/core/Mixer.h"            // Mixer + BufferStatus
#include "rw/audio/core/Voice.h"            // PlugInConfig (GetSize's argument)
#include "rw/audio/core/StreamPool.h"       // StreamPool::StreamHandle
#include "SDKs/EATech/rwcore/filesys/stream.h" // Stream::ParseReturnValue

#include <cstddef> // size_t

namespace rw
{
namespace audio
{
namespace core
{

class Mixer;
typedef Mixer AudioProcessContext;
class Decoder;
class DecoderRegistry;
class SampleBuffer;

class SndPlayer1 : public PlugIn
{
public:
    // Declared inline in the X360 audio PDB (line 146 of its header); the destructor is the compiler's.
    SndPlayer1() {}

    enum { KU_GUID = 0x536E5031u };                        // 'SnP1'
    enum { KU_MAX_DECODERFEEDS = 20 };                     // vendor MAX_DECODERFEEDS
    enum { KI_MAX_REQUEST_HANDLE_VALUE = 4194304 };        // vendor MAX_REQUEST_HANDLE_VALUE

    // The one constructor parameter: how deep to make the request ring. The splice configs
    // pass &1.0f (mono voices) and &2.0f (stereo voices).
    struct ConstructorParams { f32 maxRequests; };

    // DecFIGS sndplayer1.h:137 (SDKs/EATech/include/rw/audio/core/plugins/sndplayer1.h): sampleRate and numSamples are
    // `int`. ARTIST converts both with lwa (sign-extended) before the fcfid in the AEMS sample-player factory
    // (0x82B72690 / 0x82B72694).
    struct FileInfo
    {
        u8  numChannels;
        u8  maPad[3];
        int sampleRate;
        int numSamples;
    };

    struct PlayLegacyParams
    {
        f64 startTime;
        f64 streamFileOffset;
        const char* pStreamFilePath;
        void* pRamData;
        u32 streamPoolGuid;
        f32 expelMode;
        f32 requestHandle;
    };

    // sndplayer1.h:82/113 (DecFIGS). ARTIST's generic-RWAC command bridge uses
    // these source-level names for the same play record and its two-float
    // completion query. Splicer keeps the historical PlayLegacyParams spelling.
    typedef PlayLegacyParams PlayParams;

    struct IsRequestDoneParams
    {
        f32 requestHandle;
        f32 isRequestDone;
    };

    enum Attribute
    {
        ATTRIBUTE_GETCURRENTREQUEST  = 0,   // f32 slot
        ATTRIBUTE_GETSAMPLEPOSITION  = 1,   // ⚠️ written as f64 ACROSS the whole 8-byte slot
        ATTRIBUTE_GETSAMPLELENGTH    = 2,   // ⚠️ likewise f64
        ATTRIBUTE_MAX = 3
    };

    enum EventId
    {
        EVENT_PLAY               = 0,
        EVENT_STOP               = 1,
        EVENT_ISREQUESTDONE      = 2,
        EVENT_GETREQUESTBUFFERED = 3,
        EVENT_MODIFYSTARTTIME    = 4,
        EVENT_PLAY1              = 5
    };

    enum RequestState
    {
        REQUESTSTATE_FREE         = 0,
        REQUESTSTATE_QUEUED       = 1,
        REQUESTSTATE_FEEDING      = 2,
        REQUESTSTATE_FEEDCOMPLETE = 3,
        REQUESTSTATE_COMPLETE     = 4
    };
    // FREE and COMPLETE are dead; the three in between are live.

    enum FeedState
    {
        FEEDSTATE_FREE            = 0,
        FEEDSTATE_FED             = 1,
        FEEDSTATE_DECODECOMPLETED = 2
    };

    // ---- RequestInternal: one scheduled sound. Console stride 0x30, but it carries a
    // Decoder* and a leading f64, so ⚠️ NEVER use 0x30 on the host -- always sizeof().
    struct RequestInternal
    {
        f64 startTime;                 // +0x00 scheduled start; cleared once reached
        Decoder *pDecoder;             // +0x08 *** WIDENS *** StartRequest stores the factory result
        f32 requestHandle;             // +0x0C the caller's handle for this request
        f32 sampleRate;                // +0x10 UnpackHeader's 18-bit field
        s32 numSamples;                // +0x14 UnpackHeader's 29-bit field
        s32 loopStart;                 // +0x18 -1 == no loop
        s32 numSamplesToSkipPlayer;    // +0x1C [3.03] Process's skip budget
        s32 numSamplesToSkipDecoder;   // +0x20 [3.03]
        s32 numSamplesToSkipStream;    // +0x24 [3.03]
        u16 decoderInstanceSize;       // +0x28 ⚠️ a 32->16 TRUNCATION of Decoder+0x20, and
                                       //       that total GROWS on the host -- see the
                                       //       report's hazard list before trusting it
        u8  state;                     // +0x2A RequestState -- the ONLY field the ctor writes
        u8  numChannels;               // +0x2B UnpackHeader's 6-bit field, plus one
    };

    // ---- RequestExternal: the streaming state for one request. Console stride 0x50 with
    // SEVEN pointers, so ⚠️ never 0x50 on the host.
    struct RequestExternal
    {
        f64 streamFileOffset;          // +0x00 (the console puts THIS at allocation base + 4)
        char *pSampleData;             // +0x08 *** WIDENS *** payload, past the packed header
        s32 loopStartStreamOffset;     // +0x0C
        s32 gigaSamplesInRam;          // +0x10 resident prefix of a hybrid asset
        s32 numSamplesFed;             // +0x14
        s32 numBytesFed;               // +0x18
        char *pStreamLoopFileName;     // +0x1C *** WIDENS ***
        StreamPool *pStreamPool;       // +0x20 *** WIDENS ***
        StreamPool::StreamHandle streamHandle; // +0x24 *** WIDENS ***
        rw::core::filesys::Stream *pRwCoreStream; // +0x28 *** WIDENS ***
        int  streamerRequestId;        // +0x2C rw::core::filesys::Stream::RequestId
        char *pNextChunk;              // +0x30 *** WIDENS ***
        char *pLoopStartChunk;         // +0x34 *** WIDENS ***
        // ---- the SeekTableParser output block, +0x38..+0x44 and +0x4C -------------------
        // ⭐ NAMED AND RETYPED 2026-08-29 from SndPlayer1::SetSeekData @0x82B9C068, whose
        // store block maps the 32-byte parser (a stack local at r1+0x50) onto these fields
        // one word at a time. Verified instruction by instruction:
        //   lwz r11,0x50(r1) / stw r11,0x38(r31)   parser mpSeekData      -> +0x38  ⚠️ POINTER
        //   lwz r11,0x5C(r1) / stw r11,0x3C(r31)   parser mPlayerSkip     -> +0x3C
        //   lwz r11,0x60(r1) / stw r11,0x40(r31)   parser mChunkOffset    -> +0x40
        //   lwz r11,0x64(r1) / stw r11,0x44(r31)   parser mSeekDataVersion-> +0x44
        //   lbz r11,0x6C(r1) / stb r11,0x4C(r31)   parser mIsNewFeedChunk -> +0x4C
        // (The parser's mStreamSkip / mDecoderSkip go to the RequestInternal instead, at
        // +0x24 / +0x20, which is why they are absent here.)
        //
        // ⚠️ mpSeekData IS A POINTER and was previously modelled as `s32 mSeekBlockA`. It is
        // the value SubmitChunk hands to Decoder::Feed in r8 (`lwz r8,0x38(r29)` @0x82BA464C)
        // and that Feed stores into DecoderRequest::mpSeekData -- where EaXmaDec already
        // dereferences it. A 32-bit field cannot hold it on x64.
        void *pSeekData;               // +0x38 [3.03] parser mpSeekData  *** WIDENS ***
        s32 mPlayerSkip;               // +0x3C [3.03] parser mPlayerSkip
        u32 mChunkOffset;              // +0x40 [3.03] parser mChunkOffset
        s32 mSeekDataVersion;          // +0x44 [3.03] parser mSeekDataVersion
        u8  codec;                     // +0x48 indexes the 8-entry decoder GUID table
        u8  playType;                  // +0x49 0 resident, 1 streamed, 2 hybrid
        u8  feedSlotLatest;            // +0x4A
        u8  expelMode;                 // +0x4B
        // ⭐ RENAMED 2026-08-29: this is the parser's mIsNewFeedChunk byte, not a
        // "no seek table" flag. SetSeekData's SUCCESS path copies the parser's byte through
        // (`lbz r11,0x6C(r1)` / `stb r11,0x4C(r31)`); its RESET path stores a literal 1
        // (`stb r10,0x4C(r31)` with r10 = 1 @0x82BA... 0x82B9C120). SubmitChunk passes
        // `continue = !mIsNewFeedChunk` to Decoder::Feed, which is what makes the reset
        // value of 1 mean "this is a new feed chunk, do NOT continue the previous stream".
        // ⚠️ SetSeekData's reset is ASYMMETRIC -- it leaves mSeekDataVersion (+0x44) and
        // numSamplesFed (+0x14) STALE while clearing the rest. That is console behaviour,
        // confirmed at 0x82B9C108..0x82B9C128, and must not be "tidied".
        bool mIsNewFeedChunk;          // +0x4C [3.03] parser mIsNewFeedChunk
    };

    // ---- SndPlayer1FeedDesc: one chunk in flight. Console stride 0x10, count 20.
    // ⚠️ This is NOT the SndPlayer1_CgsStreamMod feed record -- that fork's is 12 bytes and
    // pointer-free. This one carries TWO pointers, so it widens.
    struct SndPlayer1FeedDesc
    {
        rw::core::filesys::Chunk *pChunkInfo; // +0x00 *** WIDENS ***
        rw::core::filesys::Stream *pRwCoreStream; // +0x04 *** WIDENS ***
        s32   chunkSamplesPlayed;      // +0x08
        u8    decoderRequestHandle;    // +0x0C Decoder::Feed's return
        u8    feedState;               // +0x0D FeedState
        u8    requestIndex;            // +0x0E the owning request
        u8    mPad0F;                  // +0x0F (no writer found)
    };

    // ARTIST vtable 0x8217F344. The first three slots own the release, event,
    // and timer queries. The fourth slot is the compiler's deleting destructor.
    // The release event frees the timer registration and request handle.
    virtual void ReleaseEvent();
    virtual void EventEvent(int event, void *pParameterBuffer);   // vt[1] EventEvent   @0x82BA5C48
    virtual unsigned int GetPpuTicksEvent() const;

    static PlugInDescRunTime *GetPlugInDescRunTime();                              // @0x82B9BE60
    static u32 GetSize(PlugInConfig *pPlugInConfig);                               // @0x82BA0220
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);         // @0x82BA6C80
    static void   GetFileInfo(void* apData, FileInfo* apInfo);         // @0x82B9BE70
    static int    PreProcess(SndPlayer1 *self, AudioProcessContext *ctx,
                             bool discontinuity, int aiRequestedCount);// @0x82B9C2D8
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity); // @0x82BA0568

    BufferStatus Declick(Mixer *pMixer);                                // @0x82B9C1C0
    static void RwacTimerClient(void *pContext, f32 timeToNextCall);    // @0x82BA6980

    void FeedCleanup();                                                 // @0x82BA0268
    bool StartRequest(unsigned int requestIndex);                       // @0x82BA6438
    char *SubmitChunk(char *pChunk, unsigned int requestIndex, bool resetDecoder,
                      bool isSeeking);                                  // @0x82BA4570
    bool StreamNextChunk(unsigned int requestIndex, bool resetDecoder,
                         bool isSeeking);                               // @0x82BA6080
    bool HandleLoopStart(unsigned int requestIndex);                    // @0x82BA6160
    bool HandleSampleEnd(unsigned int requestIndex, bool *requestCompleted); // @0x82BA6248
    void SetSeekData(unsigned int requestIndex, void *pSeekTable, int seekSample); // @0x82B9C068

    struct DecoderIndexToGuidDesc
    {
        u32 guid;
    };
    static const DecoderIndexToGuidDesc sDecoderGuidLut[];              // 0x82174578

    // ---- the two variable-length tails. NOT members: they live past the object at the
    // stored 16-bit offsets, which is the mechanism that keeps the widening invisible to
    // every consumer (the vendor header has these same two accessors).
    RequestInternal *GetRequestInternal(u32 auIndex)
    {
        RequestInternal *lpArray = reinterpret_cast<RequestInternal *>(
            reinterpret_cast<char *>(this) + mRequestInternalOffset);
        return &lpArray[auIndex];
    }
    f32 *GetDeclickBuffer()
    {
        return reinterpret_cast<f32 *>(
            reinterpret_cast<char *>(this) + mDeclickBufferOffset);
    }

    f64 GetSamplePositionAttribute() const;
    f64 GetSampleLengthAttribute() const;

    // ---- layout (console offsets documentary; host widths, by-name access) -------------
    Attribute_t mAttribute[ATTRIBUTE_MAX];             // +0x28 .. +0x3F
    TimerHandle mTimerClient;                          // +0x40
    RequestExternal *mpRequestExternal;                // +0x58 == allocation base + 4
    SndPlayer1FeedDesc mFeedDesc[KU_MAX_DECODERFEEDS]; // +0x5C .. +0x19B
    Decoder *mpLoadedDecoder;                          // +0x19C (Process zeroes it each entry)
    f32 mCurrentRequestHandle;                         // +0x1A0
    f32 mCurrentRequestSampleRate;                     // +0x1A4
    s32 mCurrentRequestSamplesPlayed;                  // +0x1A8
    s32 mCurrentRequestNumSamples;                     // +0x1AC
    // ⚠️ A POINTER, not an inline float. The 2.11 vendor header has `float mRequestHandle`
    // here; the 3.03 ARTIST build dereferences this and System::Free's it, so the older
    // shape must NOT be used. It is the base of the one private allocation, whose first
    // word is the running request-handle counter and whose tail is the RequestExternal array.
    f32 *mpRequestHandle;                              // +0x1B0
    f32 mLastRequestHandleProcessed;                   // +0x1B4
    f32 mLastRequestHandleSuccessfullyProcessed;       // +0x1B8
    f32 mPreviousSampleRate;                           // +0x1BC
    u16 mSamplesRequested;                             // +0x1C0 (PreProcess; not ctor-set)
    u16 mDeclickBufferOffset;                          // +0x1C2
    u16 mRequestInternalOffset;                        // +0x1C4
    u8  mMaxChannels;                                  // +0x1C6
    u8  mNextFreeRequest;                              // +0x1C7
    u8  mNextRequestToFree;                            // +0x1C8
    u8  mCurrentRequest;                               // +0x1C9
    u8  mMaxRequests;                                  // +0x1CA ⚠️ the LOW BYTE of the count
    u8  mDcOffsetsGathered;                            // +0x1CB
    u8  mNumDeclickSamples;                            // +0x1CC
    u8  mNextFeedSlotToFill;                           // +0x1CD
    u8  mNextFeedSlotToFree;                           // +0x1CE
    u8  mNextFeedSlotToCleanup;                        // +0x1CF [3.03]
    bool mbTimerAdded;                                 // +0x1D0

private:
    void AdvanceCurrentRequest();                                      // @0x82B9C2E8
    bool IsRequestActive(u8 au8State)
    {
        // The request record stores the state in one byte.
        const RequestState leState = static_cast<RequestState>(au8State);
        // X360 audio PDB: the test on line 394, the closing brace on 397. Process orders its add (0x82BA0834) by the
        // temporaries the if form makes.
        if (leState != REQUESTSTATE_COMPLETE && leState != REQUESTSTATE_FREE)
            return true;
        return false;
    }
    static int StopHandler(Command *apCommand);
    static int PlayHandler(Command *apCommand);
    static int ModifyStartTimeHandler(Command *apCommand);
    bool WaitForStartTime(AudioProcessContext *ctx, f64 adStartTime,
                          u32 *apuSamples);                            // @0x82B9C148
    bool GetFeedSlot(s32 *apiOutSlot); // @0x82BA0380
    static void StreamLostCallback(void *apContext);
    static rw::core::filesys::Stream::ParseReturnValue SndPlayer1ChunkParser(
        void *buffer, u32 available, s32 requestId, void *context,
        bool (*filter)(void *, void *), void *filterContext, u32 *consumed);
    void RemoveRequest(u32 index);
    void RequestCleanup();
    void *GetDecoderHandle(DecoderRegistry *pDecoderRegistry, int codec);
    void UnpackHeader(u32 auRequestIndex, void *apPacked);

};

} // namespace core
} // namespace audio
} // namespace rw
