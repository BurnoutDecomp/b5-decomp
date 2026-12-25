#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/Sound/Streaming/BrnStreamingState.h"
#include "GameShared/GameClasses/System/CgsHardwareSku.h"
#include "GameSource/Sound/Streaming/BrnIStreamUser.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint / gxMessageFilterFlags (UpdateParams re-post spew)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Streaming/BrnStreamingStateManager.cpp"
// =============================================================================
// BrnSound::Logic::Streaming::StreamingStateManager -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// This canonical home (CONFIRMED by the Prepare FireAssert source path) brings the
// streamed-audio sound-logic state manager up as a CONCRETE, registrable leaf the
// StateManager factory CreateStateMan @ 0x826A5B60 can construct. The streaming
// audio domain (per-stream voices, language stream-header banks) is deferred -- see
// the per-function FLAGs.
//
// Sources:
//   StreamingStateManager::CreateObject  @ 0x82700B68  (real)
//   StreamingStateManager::Prepare       @ 0x826EE680  (stub -- domain cascade)
//   StreamingStateManager::ctor          @ 0x826FBFE0  (real -- self-contained shell)
// GetTypeName @0x82683A88 reads the name pointer from the typed descriptor at +4.
// The descriptor values and CRT registration thunk are pinned by ARTIST_CRT_ORDER.json.
// =============================================================================

#define KAC_ARTIST_ASSERT_FILE "..\\..\\..\\GameSource\\Sound/Streaming/BrnStreamingStateManager.h"
// The unity-path spelling of this file's own asserts (string 0x820AED80).
#define KAC_STREAMING_STATE_MANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Streaming/BrnStreamingStateManager.cpp"

namespace BrnSound
{
namespace Logic
{
namespace Streaming
{

// DWARF BrnStreamingStateManager.cpp:29: the re-post spew switch (ARTIST dword_82FFB82C, read
// by UpdateParams 0x826B0E1C).
static uint32_t KI_SPEW_STREAM_MGR_INFO = 0;

// ---------------------------------------------------------------------------
// StreamingStateManager::StreamingStateManager()  ctor @ 0x826FBFE0
//
//   result = CgsSound::Logic::StateManager::StateManager();   ; base ctor
//   *(result+144) = off_820AB608;                             ; (transient) +0x90 vtable
//   *result       = off_820B7F80;                             ; primary vtable @ +0
//   *(result+144) = off_820B7F78;                             ; IResourceRequester vtable @ +0x90
//   <zero-init the dense f32 + int table at +0x98 .. +0x214>
//   return result;
//
// The two vtable stores are the compiler's devirtualisation of the base/derived
// (primary @ +0) and IResourceRequester sub-object (@ +0x90) vptrs; in reconstructed
// C++ they are produced implicitly by constructing a polymorphic class deriving from
// BrnStateManager, so the only observable work to express here is the base
// construction (implicit base ctor) and the zero-init of the streaming members.
//
// FLAG (deferred member init -- self-contained shell): the X360 ctor zero-inits a
// dense block of per-stream f32 + int fields (+0x98 through +0x214 -- gains, fades,
// voice handles, the streaming bookkeeping). Those members are the deferred ~360
// bytes of streaming-voice state (maDeferredStreamingState, see header FLAG) and are
// NOT individually modelled, so this ctor reproduces only the base construction; the
// deferred pad is left default-initialised. NOT a member-for-member faithful body --
// the streaming-voice table is deferred with the streaming audio domain. (The ctor
// builds NO sub-objects with their own vtables / refcounts beyond the inherited
// IResourceRequester, so there is nothing for the dtor to release.)
// ---------------------------------------------------------------------------
// The request counters (DWARF h:233..237) are not written here: ARTIST's ctor ends at the table
// clear (0x826FBFE0, 464 B); Construct sets them.
StreamingStateManager::StreamingStateManager()
    : BrnSound::Logic::BrnStateManager()
{
}

// ---------------------------------------------------------------------------
// StreamingStateManager::CreateObject(u32)  @ 0x82700B68   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(552, "StreamingStateManager", 1) ) return new'd ctor; }
//   else      { if ( MemBase::operator new(552, "StreamingStateManager", 0) ) return new'd ctor; }
//   return 0;
//
// The X360 allocates a 552-byte (0x228) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "StreamingStateManager" (off_82F2E850) and
// placement-constructs a StreamingStateManager into it. Both arms call the SAME
// size+ctor; the `a1` argument only selects the operator-new flavour (0/1). The
// factory CreateStateMan @ 0x826A5B60 calls this as createObject(0).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::StateManager* StreamingStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) StreamingStateManager();
    else
        return new (sTypeInfo.typeName, true) StreamingStateManager();
}

// ARTIST descriptor 0x82F2E84C: ObjectID 6, name "StreamingStateManager", base
// StateManager descriptor 0x82F2FAA0, factory 0x82700B68. The typed static object is
// registered by its constructor (ARTIST CRT thunk 0x82C61C10 -> ClassTypeInfo<StateManager>::AddToClassTypeInfoArray).
// ---------------------------------------------------------------------------
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> StreamingStateManager::sTypeInfo(
    6,
    "StreamingStateManager",
    &CgsSound::Logic::StateManager::sTypeInfo,
    &StreamingStateManager::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* StreamingStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

// ---------------------------------------------------------------------------
// StreamingStateManager::GetTypeInfo() const  (vtable RTTI hook)
//   Returns this leaf's static descriptor.
// ---------------------------------------------------------------------------
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* StreamingStateManager::GetTypeInfo() const
{
    return GetStaticTypeInfo();
}

// ---------------------------------------------------------------------------
// StreamingStateManager::GetTypeName() const -- ARTIST @0x82683A88 returns the
// descriptor's name pointer from +4; CreateObject uses the same pointer as its tag.
// ---------------------------------------------------------------------------
const char* StreamingStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// DWARF BrnStreamingStateManager.cpp:69, locals leSystemLanguage :79, liId :125. ARTIST 0x826EE680: a missing language
// asserts and loads nothing; the monitor is created before the state waits for the headers (OnAssetLoaded moves it on).
bool StreamingStateManager::Prepare()
{
    switch (mePrepareState)
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        // fall through
    case E_PREPARE_BEGIN:
        mePrepareState = E_PREPARE_BEGIN;
        switch (CgsSystem::HardwareSku::FindLanguage())                                     // :79
        {
        case 7:
        case 8:
            LoadAsset("sound\\streams\\StreamHeaders.bundle", 0, ResourceRegistrar::E_DATA);
            break;
        case 10:
            LoadAsset("sound\\streams\\StreamHeaders_FR.bundle", 0, ResourceRegistrar::E_DATA);
            break;
        case 15:
            LoadAsset("sound\\streams\\StreamHeaders_IT.bundle", 0, ResourceRegistrar::E_DATA);
            break;
        case 11:
            LoadAsset("sound\\streams\\StreamHeaders_DE.bundle", 0, ResourceRegistrar::E_DATA);
            break;
        case 22:
            LoadAsset("sound\\streams\\StreamHeaders_ES.bundle", 0, ResourceRegistrar::E_DATA);
            break;
        case 16:
            LoadAsset("sound\\streams\\StreamHeaders_JP.bundle", 0, ResourceRegistrar::E_DATA);
            break;
        default:
            CGS_FAIL_STREAM_AT("Unhandled Language when loading Sound Stream Headers.\n", KAC_STREAMING_STATE_MANAGER_FILE, 102);
            break;
        }
        SetCpuMonitor(CgsDev::PerfMonCpu::AddMonitor("Streams", CgsDev::E_PMP_14, false, 1.0f, true));
        // fall through
    case E_PREPARE_UPDATING:
        mePrepareState = E_PREPARE_UPDATING;
        return false;
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;
        if (!PrepareStates(1, 3, 0))
            return false;
        // fall through
    case E_PREPARE_FINISHED:
        muPlayRequestCount = 0;
        muStopRequestCount = 0;
        muNumRePostRequests = 0;
        muUniqueId = 0;
        mePrepareState = E_PREPARE_FINISHED;
        return true;
    default:
        return false;
    }
}

// ---------------------------------------------------------------------------
// StreamingStateManager::ResourcesAreReady()  (IResourceRequester completion callback)
//
// FLAG (stub -- domain cascade): the IResourceRequester completion callback (invoked
// by the resource broker once the StreamHeaders bundle resolves) seeds the per-stream
// voice/header state -- the deferred streaming audio domain. Not reconstructed in this
// slice and not needed for boot: it is invoked only AFTER LoadAsset resolves, which
// this slice's Prepare stub never issues. Bodied as a no-op so the leaf is concrete;
// NOT X360-faithful. Deferred with the streaming audio domain.
// ---------------------------------------------------------------------------
void StreamingStateManager::ResourcesAreReady()
{
    if (mePrepareState == E_PREPARE_UPDATING)
        mePrepareState = E_PREPARE_STATES;
}

// ---------------------------------------------------------------------------
// StreamingStateManager::GetResourceRegistrar()  (IResourceRequester slot 1)
//
// Recovered semantically from the sibling BrnEffectObject::GetResourceRegistrar
// @ 0x82696850: load this->mpLogicModule (+0x2C), tail-call the IResourceRequester
// slot-1 of the module's embedded ResourceRegistrar. The state-manager leaves share
// the +0x2C module back-pointer (stamped by CreateStateMan).
//
// FLAG (module opaque): the minimal CgsSound::Logic::StateManager view in this TU
// (via BrnStateManager.h) does not expose mpLogicModule (+0x2C), and the
// SoundLogicModule home is not reconstructed in this slice -- so this cannot be bodied
// faithfully here. Provided as a non-cascading stub that abort-asserts if ever reached
// on boot (PrepareStateManagersOnBoot does NOT call it; it is only used on the per-
// frame attach/detach path this slice never exercises). Returns a TU-local empty
// registrar purely to satisfy the non-void signature; NOT a faithful body. Body via
// the module once the full StateManager view (mpLogicModule) + SoundLogicModule are
// available.
// ---------------------------------------------------------------------------
// ARTIST vtable 0x820B7F80, slot +0x10, points to the shared true leaf.
bool StreamingStateManager::Release()
{
    return true;
}

// ---------------------------------------------------------------------------
// StreamingStateManager::PostStreamRequest(const StreamRequest&)  @ 0x826834F0
//   DWARF (BrnStreamingStateManager.h:255): void PostStreamRequest(const StreamRequest&).
//   (Hex-Rays `float*(float*,float*)` mislabels `this` as `result`; return is void.)
//
// Guard that the 6-deep play-request ring isn't full, append the request at
// maPlayRequests[muPlayRequestCount], stamp its timestamp from the manager's current
// time (base CgsStateManager::mfCurrentTime) and its id from the running unique-id
// counter, then bump both counters. Per-slot stride == sizeof(StreamRequest) (24 B).
// The X360 6-word straight-line copy is expressed as a struct assignment. Assert
// message is X360 rodata reproduced VERBATIM (no trailing \n; path/line dropped).
// ---------------------------------------------------------------------------
void StreamingStateManager::PostStreamRequest( const StreamRequest& lStreamRequest )
{
    CGS_ASSERT_AT( muPlayRequestCount < E_MAX_STREAM_REQUESTS,
        "muPlayRequestCount < E_MAX_STREAM_REQUESTS",
            KAC_ARTIST_ASSERT_FILE, 257 /* ARTIST 0x82683520 */);


    maPlayRequests[muPlayRequestCount] = lStreamRequest;

    maPlayRequests[muPlayRequestCount].mfTimeStamp  = mfCurrentTime;
    maPlayRequests[muPlayRequestCount].mu32UniqueId = muUniqueId;
    ++muUniqueId;

    ++muPlayRequestCount;

    // [DIAG] NOT IN THE X360 BINARY (BRN_STREAM_DIAG=1). Witnesses the PLAY request
    // as posted: which user, which ContentSpec, what priority, which ring slot.

}

// ---------------------------------------------------------------------------
// StreamingStateManager::PostStreamRequestInternal(const StreamRequest&)  @ 0x826836A8
//   DWARF (BrnStreamingStateManager.h:305): private void (const StreamRequest&).
//
// Appends a pending play request to the maPlayRequests ring then bumps the count. The
// X360 BeginAssert/FireAssert/EndAssert triple is a NON-GATING tripwire (both branches
// of cmplwi>=6 join at the copy+increment), so it collapses to a single non-gating
// CGS_ASSERT. The raw 6-word copy is expressed as a struct assignment. Message VERBATIM
// (no trailing \n).
// ---------------------------------------------------------------------------
void StreamingStateManager::PostStreamRequestInternal( const StreamRequest& arRequest )
{
    CGS_ASSERT_AT( muPlayRequestCount < E_MAX_STREAM_REQUESTS,
        "muPlayRequestCount < E_MAX_STREAM_REQUESTS",
            KAC_ARTIST_ASSERT_FILE, 307 /* ARTIST 0x826836D8 */);


    maPlayRequests[muPlayRequestCount] = arRequest;
    ++muPlayRequestCount;
}

// ---------------------------------------------------------------------------
// StreamingStateManager::RePostStreamRequest(const StreamRequest&)  @ 0x82683750
//   DWARF (BrnStreamingStateManager.h:347): private void (const StreamRequest&).
//
//   if ( muNumRePostRequests >= E_MAX_REQUEST_RE_POSTS ) CGS_ASSERT(false, "...");
//   maRePostRequests[muNumRePostRequests] = request;   // 24-byte (6 DWORD) copy
//   ++muNumRePostRequests;
//
// Appends a re-post request to the maRePostRequests ring (24-byte stride) then bumps
// muNumRePostRequests. Assert collapses the BeginAssert/FireAssert/EndAssert triple ->
// one CGS_ASSERT; message reproduced VERBATIM from FireAssert rodata (no trailing \n).
// ---------------------------------------------------------------------------
void StreamingStateManager::RePostStreamRequest( const StreamRequest& request )
{
    CGS_ASSERT_AT( muNumRePostRequests < E_MAX_REQUEST_RE_POSTS,
        "muNumRePostRequests < E_MAX_REQUEST_RE_POSTS",
            KAC_ARTIST_ASSERT_FILE, 349 /* ARTIST 0x82683780 */);


    maRePostRequests[muNumRePostRequests] = request;
    ++muNumRePostRequests;
}

void StreamingStateManager::PostStreamRequest(const StreamStopRequest& lStopRequest)
{
    CGS_ASSERT_AT(muStopRequestCount < E_MAX_STREAM_REQUESTS,
               "muStopRequestCount < E_MAX_STREAM_REQUESTS", KAC_ARTIST_ASSERT_FILE, 282);
    // ARTIST 0x82683620..0x8268368C copies the request to its slot before
    // stamping the current time and request identifier there.
    maStopRequests[muStopRequestCount] = lStopRequest;
    maStopRequests[muStopRequestCount].mfTimeStamp = mfCurrentTime;
    maStopRequests[muStopRequestCount].mu32UniqueId = muUniqueId;
    ++muUniqueId;
    ++muStopRequestCount;
}

void StreamingStateManager::PostStreamRequestInternal(const StreamStopRequest& arRequest)
{
    CGS_ASSERT_AT(muStopRequestCount < E_MAX_STREAM_REQUESTS,
               "muStopRequestCount < E_MAX_STREAM_REQUESTS", KAC_ARTIST_ASSERT_FILE, 328);
    maStopRequests[muStopRequestCount++] = arRequest;
}

void StreamingStateManager::RemoveRequestsForUser(const StreamStopRequest& arRequest)
{
    for (u32 luIndex = 0; luIndex < muPlayRequestCount; ++luIndex)
    {
        StreamRequest& lrRequest = maPlayRequests[luIndex];
        if (lrRequest.mu32UniqueId < arRequest.mu32UniqueId &&
            lrRequest.mpAttachment == arRequest.mpAttachment)
            lrRequest.mbDirty = true;
    }
}

// DWARF locals lStrStream and luIndex. ARTIST 0x82698140: the assert (line 478) does not return; the duplicate report streams
// "[Stream] User " << the requesting attachment << " made multiple requests\n" (0x820AEE28 / 0x820AEE38, line 487).
void StreamingStateManager::CheckForDuplicates(u32 luSourceIndex) const
{
    CGS_ASSERT_AT(luSourceIndex < muPlayRequestCount,
               "luSourceIndex < muPlayRequestCount", KAC_STREAMING_STATE_MANAGER_FILE, 478);
    for (u32 luIndex = 0; luIndex < muPlayRequestCount; ++luIndex)
    {
        if (luIndex != luSourceIndex && !maPlayRequests[luIndex].mbDirty &&
            maPlayRequests[luIndex].mpAttachment == maPlayRequests[luSourceIndex].mpAttachment)
            CGS_FAIL_STREAM_AT("[Stream] User " << maPlayRequests[luSourceIndex].mpAttachment << " made multiple requests\n", KAC_STREAMING_STATE_MANAGER_FILE, 487);
    }
}

// DWARF BrnStreamingStateManager.cpp:358, locals laRePostRequests :361, luNumRePosts :362, luIndex :364, lRequest :367,
// liStreamIndex :370, lpStreamingState :373, lbRequestPresent :389, luRePostIndex :391. ARTIST 0x82697D60.
void StreamingStateManager::ProcessStopRequests()
{
    StreamStopRequest laRePostRequests[E_MAX_REQUEST_RE_POSTS];
    u32 luNumRePosts = 0;

    for (u32 luIndex = 0; luIndex < muStopRequestCount; ++luIndex)
    {
        const StreamStopRequest& lRequest = maStopRequests[luIndex];
        s32 liStreamIndex = 0;
        for (StreamingState* lpStreamingState = static_cast<StreamingState*>(mpHeadState); lpStreamingState != 0;
             lpStreamingState = static_cast<StreamingState*>(lpStreamingState->GetNextState()))
        {
            if (lpStreamingState->IsAttached()
                && lpStreamingState->GetRequest().mpAttachment == lRequest.mpAttachment
                && lpStreamingState->GetRequest().mu32UniqueId < lRequest.mu32UniqueId)         // :376
            {
                if (!lpStreamingState->Detach())                                            // :380
                {
                    if (KI_SPEW_STREAM_MGR_INFO)                                            // :382
                    {
                        if (CgsDev::Message::gxMessageFilterFlags & 1)                      // :384
                        {
                            *CgsDev::Log::gpDebugPrint << "[Stream] Failed to stop index " << liStreamIndex << " for user "
                                                       << const_cast<IStreamUser*>(lRequest.mpAttachment) << "\n";   // the address (ARTIST 0x82697EC8, 0x82697FF4)
                        }
                    }
                    bool lbRequestPresent = false;                                          // :389
                    for (u32 luRePostIndex = 0; luRePostIndex < luNumRePosts && !lbRequestPresent; ++luRePostIndex)   // :392
                    {
                        if (laRePostRequests[luRePostIndex].mpAttachment == lRequest.mpAttachment)
                            lbRequestPresent = true;                                        // :394
                    }
                    if (!lbRequestPresent)
                    {
                        CGS_ASSERT_AT(luNumRePosts < E_MAX_REQUEST_RE_POSTS,
                                      "luNumRePosts < E_MAX_REQUEST_RE_POSTS", KAC_STREAMING_STATE_MANAGER_FILE, 402);
                        laRePostRequests[luNumRePosts] = lRequest;                          // :403
                        ++luNumRePosts;                                                     // :404
                    }
                }
                else
                {
                    lpStreamingState->SetFadeOut(lRequest.mfFadeOut);                       // :410
                    if (KI_SPEW_STREAM_MGR_INFO)
                    {
                        if (CgsDev::Message::gxMessageFilterFlags & 1)                      // :412
                        {
                            *CgsDev::Log::gpDebugPrint << "[Stream] Stopping index " << liStreamIndex << " for user "
                                                       << const_cast<IStreamUser*>(lRequest.mpAttachment) << "\n";   // the address (ARTIST 0x82697EC8, 0x82697FF4)
                        }
                    }
                }
            }
            ++liStreamIndex;
        }
        RemoveRequestsForUser(lRequest);                                                    // :420
    }

    muStopRequestCount = 0;
    for (u32 luIndex = 0; luIndex < luNumRePosts; ++luIndex)
        PostStreamRequestInternal(laRePostRequests[luIndex]);
}

// DWARF BrnStreamingStateManager.cpp:249..:345 (liStreamIdx :252, liFreeStreamIdx :253, lpResultState :257 / :295, lpCurrentState :259,
// lpRequest :294, lpStreamingState :301, lCachedRequest :328). ARTIST 0x826B0EB8: the first pass takes an unattached state
// (the last one whose update state is UNATTACHED wins over an earlier one), the second, when none is free, takes the attached
// state with the lowest priority below the request's, detaches it and re-posts its request (the copy lCachedRequest). The
// "lpvObjectPtr" assert (:293) is not a guard, and each pass that finds a state spews "[Stream] Starting index" on
// KI_SPEW_STREAM_MGR_INFO (:281..:285, :334..:336).
CgsSound::Logic::State* StreamingStateManager::GetFreeState(void* lpvObjectPtr)
{
    int32_t liStreamIdx = 0;
    int32_t liFreeStreamIdx = 0;
    {
        CgsSound::Logic::State* lpResultState = 0;
        CgsSound::Logic::State* lpCurrentState = mpHeadState;
        while (lpCurrentState)
        {
            if (!lpCurrentState->IsAttached() &&
                (!lpResultState || lpCurrentState->GetUpdateState().GetCurrent() == CgsSound::Logic::State::E_UPDATE_UNATTACHED))
            {
                liFreeStreamIdx = liStreamIdx;
                lpResultState = lpCurrentState;
            }
            ++liStreamIdx;
            lpCurrentState = lpCurrentState->GetNextState();
        }
        if (lpResultState)
        {
            if (KI_SPEW_STREAM_MGR_INFO)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "[Stream] Starting index " << liFreeStreamIdx << " for user "
                                               << static_cast<StreamRequest*>(lpvObjectPtr)->mpAttachment << "\n";
                }
            }
            return lpResultState;
        }
    }

    CGS_ASSERT_AT(lpvObjectPtr != 0, "lpvObjectPtr", KAC_STREAMING_STATE_MANAGER_FILE, 293);
    const StreamRequest* lpRequest = static_cast<const StreamRequest*>(lpvObjectPtr);
    StreamingState* lpResultState = 0;
    liStreamIdx = 0;
    CgsSound::Logic::State* lpCurrentState = mpHeadState;
    while (lpCurrentState)
    {
        StreamingState* lpStreamingState = static_cast<StreamingState*>(lpCurrentState);
        CGS_ASSERT_AT(lpStreamingState->IsAttached(), "lpStreamingState->IsAttached()", KAC_STREAMING_STATE_MANAGER_FILE, 304);
        if (lpStreamingState->GetRequest().mu32Priority < lpRequest->mu32Priority &&
            (!lpResultState || lpStreamingState->GetRequest().mu32Priority < lpResultState->GetRequest().mu32Priority))
        {
            liFreeStreamIdx = liStreamIdx;
            lpResultState = lpStreamingState;
        }
        ++liStreamIdx;
        lpCurrentState = lpCurrentState->GetNextState();
    }

    if (lpResultState)
    {
        const StreamRequest lCachedRequest = lpResultState->GetRequest();
        if (lpResultState->Detach())
        {
            lpResultState->SetFadeOut(lpRequest->mfLagTolerance);
            RePostStreamRequest(lCachedRequest);
            if (KI_SPEW_STREAM_MGR_INFO)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "[Stream] Starting index " << liFreeStreamIdx << " for user "
                                               << lpRequest->mpAttachment << "\n";
                }
            }
            return lpResultState;
        }
    }
    return 0;
}

void StreamingStateManager::UpdateParams(f32 lfTimeStep)
{
    // ARTIST 0x826B0D38: the CPU monitor spans the whole update (DWARF lMonitor :196), the
    // prepare-state assert does not return (cpp:199), the dirty-request skip, the re-post spew
    // on KI_SPEW_STREAM_MGR_INFO, and both counts re-read each iteration.
    PerfMonHelper lMonitor(GetCpuMonitor());
    CgsSound::Logic::StateManager::UpdateParams(lfTimeStep);
    CGS_ASSERT_AT(mePrepareState == E_PREPARE_FINISHED, "mePrepareState == E_PREPARE_FINISHED",
                  KAC_STREAMING_STATE_MANAGER_FILE, 199);

    ProcessStopRequests();
    muNumRePostRequests = 0;
    uint32_t luIndex;
    for (luIndex = 0; luIndex < muPlayRequestCount; ++luIndex)
    {
        if (!maPlayRequests[luIndex].mbDirty)
        {
            CheckForDuplicates(luIndex);
            StreamingState* lpFreeState =
                static_cast<StreamingState*>(GetFreeState(&maPlayRequests[luIndex]));
            if (lpFreeState)
            {
                lpFreeState->Attach(&maPlayRequests[luIndex]);
            }
            else
            {
                if (KI_SPEW_STREAM_MGR_INFO)
                {
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                    {
                        *CgsDev::Log::gpDebugPrint << "[Stream] Re-posting request\n";
                    }
                }
                RePostStreamRequest(maPlayRequests[luIndex]);
            }
        }
    }

    muPlayRequestCount = 0;
    for (luIndex = 0; luIndex < muNumRePostRequests; ++luIndex)
    {
        PostStreamRequestInternal(maRePostRequests[luIndex]);
    }
}

} // namespace Streaming
} // namespace Logic
} // namespace BrnSound

#undef KAC_ARTIST_ASSERT_FILE
#undef KAC_STREAMING_STATE_MANAGER_FILE

#undef CGS_ARTIST_FILE
