#ifndef BRN_SOUND_LOGIC_STREAMING_STREAMING_STATE_MANAGER_H
#define BRN_SOUND_LOGIC_STREAMING_STREAMING_STATE_MANAGER_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "GameSource/Sound/Module/LogicModule/BrnStateManager.h"   // BrnSound::Logic::BrnStateManager (committed base)

// =============================================================================
// BrnSound::Logic::Streaming::StreamingStateManager
//   GameSource/Sound/Streaming/BrnStreamingStateManager.{h,cpp}
//   (canonical home -- CONFIRMED by the FireAssert source-path string inside
//    Prepare @ 0x826EE680:
//    "d:\p4\b5_main\burnout\main\code\gamesource\unity\../Sound/Streaming/BrnStreamingStateManager.cpp")
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// StreamingStateManager is the sound-logic state manager that owns the streamed
// audio voices (the per-stream playback bookkeeping). It is one of the 9 managers
// the SoundLogicModule factory CreateStateManagers (0x826AFEF8) creates via
// CreateStateMan.
//
// BASE CHAIN: StreamingStateManager : public BrnSound::Logic::BrnStateManager
//   (-> CgsSound::Logic::StateManager primary base + BrnSound::Logic::
//    IResourceRequester sub-object). Evidence: the ctor @ 0x826FBFE0 installs a
//   primary vtable @ +0 (off_820B7F80) AND a secondary sub-object vtable @ +0x90
//   (*(result+144) = off_820B7F78, after a transient off_820AB608) -- the
//   IResourceRequester sub-object vptr -- and Prepare @ 0x826EE680 routes through it.
//   Same shape as the committed siblings AIVehicleStateManager / PassbyStateManager.
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): the X360 object is 552 bytes (0x228)
// behind 4-byte pointers/vptrs (CreateObject @ 0x82700B68 allocates 552); on the
// 64-bit host the layout differs, so members are pinned BY NAME only and the 0x228
// size / absolute offsets are NOT static_asserted. The ctor zero-inits a dense block
// of f32 + int fields from +0x98..+0x214 (the per-stream voice/parameter table); no
// recovered body in this slice names an individual data member by a recovered field
// name, so the ~360 bytes of streaming-voice state are deferred (see FLAG) and a
// single opaque pad honestly names it.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Streaming
{

// Forward decl for StreamRequest.mpAttachment (pointer only; real home
// BrnStreamingEffect.h -- an interface, not reconstructed here).
struct IStreamUser;

// BrnStreamingStateManager.h:49 (DWARF) -- 24 bytes / 6 dwords (== X360 slot stride).
// The maPlayRequests / maRePostRequests ring element. ALSO the type of
// StreamingState::mRequest (DWARF BrnStreamingState.h:105 types it StreamRequest;
// the state ctor @0x826B0CB0 zeroes it field-for-field) -- an earlier note here
// called the state's embedded request a distinct type; the wave-5 reconciliation
// (2026-08-25) proved them the same and retired the state-side rival.
struct StreamRequest
{
    IStreamUser* mpAttachment;   // +0x00
    u32          mu32Priority;   // +0x04
    f32          mfLagTolerance; // +0x08
    f32          mfTimeStamp;    // +0x0C  (stamped in PostStreamRequest)
    u32          mu32UniqueId;   // +0x10  (stamped in PostStreamRequest)
    bool         mbDirty;        // +0x14  (+3 pad -> 24)

    // DWARF BrnStreamingStateManager.h:53 / :59: defined in this header (ARTIST has no copies).
    StreamRequest()
        : mpAttachment(0), mu32Priority(0), mfLagTolerance(0.0f), mfTimeStamp(0.0f),
          mu32UniqueId(0), mbDirty(false)
    {
    }
    StreamRequest(IStreamUser* apAttachment, u32 auPriority, f32 afLagTolerance)
        : mpAttachment(apAttachment), mu32Priority(auPriority), mfLagTolerance(afLagTolerance),
          mfTimeStamp(0.0f), mu32UniqueId(0), mbDirty(false)
    {
    }
};

// BrnStreamingStateManager.h:81 (DWARF) -- 16-byte stop-request ring element.
struct StreamStopRequest
{
    const IStreamUser* mpAttachment; // +0x00
    f32                mfFadeOut;    // +0x04
    f32                mfTimeStamp;  // +0x08
    u32                mu32UniqueId; // +0x0C

    // DWARF BrnStreamingStateManager.h:85 / :90: defined in this header (ARTIST has no copies).
    StreamStopRequest()
        : mpAttachment(0), mfFadeOut(0.0f), mfTimeStamp(0.0f), mu32UniqueId(0)
    {
    }
    StreamStopRequest(const IStreamUser* apAttachment, f32 afFadeOut)
        : mpAttachment(apAttachment), mfFadeOut(afFadeOut), mfTimeStamp(0.0f), mu32UniqueId(0)
    {
    }
};

class StreamingStateManager : public BrnSound::Logic::BrnStateManager
{
public:
    // StreamingStateManager @ 0x826FBFE0. Forwards to the BrnStateManager base ctor
    // and zero-inits the per-stream voice/parameter table.
    StreamingStateManager();
    // No user-declared destructor: DWARF lists ~StreamingStateManager without a declaration line and
    // places its body on the class's closing line (BrnStreamingStateManager.h:107), the compiler's implicit
    // one; ARTIST's scalar deleting destructor 0x826FC1B0 calls the base destructor without
    // restoring the vftable pointer(s).

    // ---- RTTI hooks (the per-class descriptor + factory). STATIC GetStaticTypeInfo
    // / CreateObject so &CreateObject is storable in ClassTypeInfo<StateManager>::
    // mpfnCreateObject (the X360 CreateObject @ 0x82700B68 never touches an instance
    // -- its int arg is the operator-new flavour selector, not `this`). ----
    virtual CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* GetTypeInfo() const override;
    virtual const char* GetTypeName() const override;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* GetStaticTypeInfo();
    static CgsSound::Logic::StateManager* CreateObject( u32 luType );                     // @ 0x82700B68

    // ---- boot + lifecycle virtuals ----
    virtual bool Prepare();                       // @ 0x826EE680
    virtual bool Release();
    virtual void UpdateParams(f32 lfTimeStep);    // @ 0x826B0D38
    virtual CgsSound::Logic::State* GetFreeState(void* apRequest); // @ 0x826B0EB8
    virtual void ResourcesAreReady();

    // ---- request-ring API (DWARF-attested) ----
    // Capacity of the play/stop/re-post rings (asm cmplwi cr6, count, 6).
    enum { E_MAX_STREAM_REQUESTS = 6, E_MAX_REQUEST_RE_POSTS = 6 };

    // @ 0x826834F0 (DWARF h:255). Append a play request, stamp its timestamp + unique
    // id from the manager's running counters, then bump both.
    void PostStreamRequest( const StreamRequest& lStreamRequest );
    void PostStreamRequest( const StreamStopRequest& lStopRequest );

private:
    // @ 0x826836A8 (DWARF h:305). Append a play request to the ring + bump the count.
    void PostStreamRequestInternal( const StreamRequest& arRequest );
    void PostStreamRequestInternal( const StreamStopRequest& arRequest );

    // @ 0x82683750 (DWARF h:347). Append a re-post request to the ring + bump the count.
    void RePostStreamRequest( const StreamRequest& request );
    void ProcessStopRequests();
    void RemoveRequestsForUser(const StreamStopRequest& arRequest);
    void CheckForDuplicates(u32 auSourceIndex) const;

private:
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> sTypeInfo;

    // DWARF-attested request rings (BrnStreamingStateManager.h:229-237), in declaration
    // ORDER. The PostStreamRequest/PostStreamRequestInternal/RePostStreamRequest bodies
    // touch these BY NAME. mfCurrentTime (the timestamp source) is the committed base
    // member (CgsStateManager.h:253). Offsets are X360 facts; pinned BY NAME, the 0x228
    // total NOT static_asserted on host.
    StreamRequest     maRePostRequests[6];  // +0x098 (DWARF :229)
    StreamRequest     maPlayRequests[6];    // +0x128 (DWARF :230; the PostStreamRequest ring)
    StreamStopRequest maStopRequests[6];    // +0x1B8 (DWARF :231)
    u32               muPlayRequestCount;   // +0x218 (DWARF :233)
    u32               muStopRequestCount;   // +0x21C (DWARF :234)
    u32               muNumRePostRequests;  // +0x220 (DWARF :235)
    u32               muUniqueId;           // +0x224 (DWARF :237; monotonic id stamped per post)
};

} // namespace Streaming
} // namespace Logic
} // namespace BrnSound

#ifndef CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE
#define CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE "..\\..\\..\\GameSource\\Sound/Streaming/BrnStreamingStateManager.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnSound { namespace Logic { namespace Streaming {
inline void StreamingStateManager::PostStreamRequest( const StreamRequest& lStreamRequest )
{
    CGS_ASSERT_AT( muPlayRequestCount < E_MAX_STREAM_REQUESTS,
        "muPlayRequestCount < E_MAX_STREAM_REQUESTS",
            CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE, 257 /* ARTIST 0x82683520 */);


    maPlayRequests[muPlayRequestCount] = lStreamRequest;

    maPlayRequests[muPlayRequestCount].mfTimeStamp  = mfCurrentTime;
    maPlayRequests[muPlayRequestCount].mu32UniqueId = muUniqueId;
    ++muUniqueId;

    ++muPlayRequestCount;

    // [DIAG] NOT IN THE X360 BINARY (BRN_STREAM_DIAG=1). Witnesses the PLAY request
    // as posted: which user, which ContentSpec, what priority, which ring slot.

}

inline void StreamingStateManager::PostStreamRequestInternal( const StreamRequest& arRequest )
{
    CGS_ASSERT_AT( muPlayRequestCount < E_MAX_STREAM_REQUESTS,
        "muPlayRequestCount < E_MAX_STREAM_REQUESTS",
            CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE, 307 /* ARTIST 0x826836D8 */);


    maPlayRequests[muPlayRequestCount] = arRequest;
    ++muPlayRequestCount;
}

inline void StreamingStateManager::RePostStreamRequest( const StreamRequest& request )
{
    CGS_ASSERT_AT( muNumRePostRequests < E_MAX_REQUEST_RE_POSTS,
        "muNumRePostRequests < E_MAX_REQUEST_RE_POSTS",
            CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE, 349 /* ARTIST 0x82683780 */);


    maRePostRequests[muNumRePostRequests] = request;
    ++muNumRePostRequests;
}

inline void StreamingStateManager::PostStreamRequest(const StreamStopRequest& lStopRequest)
{
    CGS_ASSERT_AT(muStopRequestCount < E_MAX_STREAM_REQUESTS,
               "muStopRequestCount < E_MAX_STREAM_REQUESTS", CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE, 282);
    // ARTIST 0x82683620..0x8268368C copies the request to its slot before
    // stamping the current time and request identifier there.
    maStopRequests[muStopRequestCount] = lStopRequest;
    maStopRequests[muStopRequestCount].mfTimeStamp = mfCurrentTime;
    maStopRequests[muStopRequestCount].mu32UniqueId = muUniqueId;
    ++muUniqueId;
    ++muStopRequestCount;
}

inline void StreamingStateManager::PostStreamRequestInternal(const StreamStopRequest& arRequest)
{
    CGS_ASSERT_AT(muStopRequestCount < E_MAX_STREAM_REQUESTS,
               "muStopRequestCount < E_MAX_STREAM_REQUESTS", CGS_ARTIST_BRNSTREAMINGSTATEMANAGER_H_FILE, 328);
    maStopRequests[muStopRequestCount++] = arRequest;
}
}}}

#endif // BRN_SOUND_LOGIC_STREAMING_STREAMING_STATE_MANAGER_H
