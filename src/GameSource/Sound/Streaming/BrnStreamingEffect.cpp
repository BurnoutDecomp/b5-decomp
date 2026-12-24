#include "GameSource/Sound/Streaming/BrnStreamingEffect.h"
#include "GameSource/Sound/Streaming/BrnIStreamUser.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"  // GetGlobalData().StreamSettings()
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (lpState / IsAttached tripwires)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // gpDebugPrint / gxMessageFilterFlags (FindStreamSettings' own miss print)
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"  // CgsSound::Utils::Curve (Detach's equal-power fade)
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "rw/math/fpu/scalar_operation.h"                // rw::math::fpu::Clamp (Detach's fsel clamp)
#include <algorithm>
#define CGS_ARTIST_BRNSTREAMINGEFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Streaming/BrnStreamingEffect.cpp"
// =============================================================================
// BrnSound::Logic::Streaming::StreamingEffect -- out-of-line bodies for the
// functions owned by this TU (ledger id class:BrnSound::Logic::Streaming):
//   StreamingEffect::StreamingEffect  @ 0x826C9D10 (ctor)
//   StreamingEffect::GetRequest       @ 0x82683B40
//   StreamingEffect::~StreamingEffect (anchors the vector deleting dtor @ 0x826E24B8)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// See BrnStreamingEffect.h / BrnStreamingState.h for the layout and the
// dual-base / minimal-flagged-home notes.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Streaming
{

// ---------------------------------------------------------------------------
// StreamingEffect::StreamingEffect  @ 0x826C9D10
//
//   stfs 0.0f, 0x20(r31) / 0x1C(r31)           ; base leaf f32 = 0.0f (un-homed)
//   stw  off_820AE954, 4(r31)                   ; (transient) IResourceRequester base vptr
//   sth  0, 0x10(r31) / 0x12(r31)               ; base leaf s16 = 0 (un-homed)
//   stw  0, 0xC(r31)                            ; mpState = nullptr
//   stw  0, 0x34/0x08/0x28/0x24(r31); stb 0, 0x30(r31) ; base leaf fields = 0 (un-homed)
//   stw  off_820B38A0, 0(r31)                   ; primary leaf vptr (this+0)   -- final
//   stw  off_820B386C, 4(r31)                   ; IResourceRequester vptr (this+4) -- final
//   stw  0, 0x38(r31) .. 0x60(r31)              ; leaf word run = 0 (un-homed, 11 words)
//   stw  -1, 0x64(r31)                          ; leaf word = -1 (un-homed, sentinel)
//   bl   CgsSound::Logic::VoiceWrapper::VoiceWrapper(r31+0x68)        ; mVoiceWrapper ctor
//   bl   Attrib::Gen::streamsettings::streamsettings(r31+0xB8, 0, 0)  ; maStreamSettings ctor
//   return this
//
// This is MSVC's INLINED full-object constructor (same shape as the committed
// ExplosionEffect::ExplosionEffect @ 0x826D5480 sibling): it does NOT `bl` a base
// constructor -- it inlines the BrnEffectObject dual-base member zero-init and
// installs the two leaf vptrs directly (off_820B38A0 @ this+0, off_820B386C @
// this+4), then constructs the embedded VoiceWrapper at +0x68 and the embedded
// generated streamsettings block at +0xB8. In reconstructed C++ the two vptr
// installs and the base member zero-init are produced implicitly by the
// BrnEffectObject base sub-object's own default constructor (reused BY NAME);
// mpState's explicit nullptr-init is reproduced by name (the +0x0C member
// GetRequest() asserts non-null); the tail effects are the embedded VoiceWrapper
// sub-object construction and the embedded streamsettings sub-object construction.
//
// The inlined stores through +0x34 are BrnEffectObject base state; +0x38..+0x64
// initializes the twelve words of mCreateParams (including miSendIndex = -1).
// The typed base and mCreateParams constructors below reproduce them. ARTIST makes
// no stores to the streaming tail after constructing streamsettings at +0xB8.
//
// The tail `Attrib::Gen::streamsettings::streamsettings(this+0xB8, 0, 0)` is the
// AttribSys-generated ctor (@0x82697400, homed in Generated/classes/streamsettings.h)
// constructing the instance with NO collection: the console binds it later, on every
// Attach @0x826EE8D0, from BurnoutGlobalData's `StreamSettings` RefSpec (see Attach).
// ---------------------------------------------------------------------------
StreamingEffect::StreamingEffect()
    : BrnEffectObject()   // installs the base vptrs + zero-inits the base members (BY NAME)
    , mCreateParams()
    , mVoice()
    , mStreamSettings()
{
}

// ---------------------------------------------------------------------------
// StreamingEffect::GetRequest  @ 0x82683B40
//
//   lwz   state, 0xC(this)                 ; mpState
//   if (!state) assert("lpState", BrnStreamingEffect.cpp)   ; non-gating
//   lbz   r11, 0x48(state)                 ; state->mbAttached (IsAttached())
//   if (!r11) assert("IsAttached()", BrnStreamingState.h:168)   ; non-gating
//   addi  r3, state, 0x54                  ; return &state->mRequest
//   blr
//
// Returns a reference to the owned StreamingState's embedded Request (at state
// +0x54), after asserting the state exists and is attached. Both asserts are the
// CGS_ASSERT-vacuous tripwires (non-gating). Members reached BY NAME.
// ---------------------------------------------------------------------------
const StreamRequest& StreamingEffect::GetRequest() const
{
    CGS_ASSERT( mpState != 0, "lpState" );
    const StreamingState* lpState = static_cast<const StreamingState*>(mpState);
    CGS_ASSERT( lpState->IsAttached(), "IsAttached()" );
    return lpState->GetRequest();
}

// ---------------------------------------------------------------------------
// StreamingEffect::~StreamingEffect  (anchors the X360 `vector deleting destructor'
// @ 0x826E24B8)
//
//   bl   StreamingEffect::~StreamingEffect          ; chain to the real (out-of-line) dtor
//   if (a2 & 1) { <sound allocator>.Free(this) }     ; the `delete' half (off_82FFB954 slot +0x14)
//   return this
//
// Identical in shape to the committed sibling ExplosionEffect/CollisionEffect
// `vector deleting destructor'. The inner dtor adds no teardown of its own here (the
// dual-base settle + embedded VoiceWrapper/streamsettings destruction is
// compiler-synthesised from the virtual dtor declared in the header). The (a2 & 1)
// tail frees the object through the global sound MemBase allocator (off_82FFB954);
// that dispatch is host codegen and is DEFERRED rather than reproduced. Only the
// empty out-of-line virtual destructor body is authored, anchoring vtable/thunk
// emission to this TU.
// ---------------------------------------------------------------------------
StreamingEffect::~StreamingEffect()
{
}

CgsSound::Logic::EffectObject* StreamingEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) StreamingEffect();
    else
        return new (sTypeInfo.typeName, true) StreamingEffect();
}

// ARTIST 0x82F2E85C: {0x60000, "StreamingEffect", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> StreamingEffect::sTypeInfo(
    393216, "StreamingEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &StreamingEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* StreamingEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* StreamingEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* StreamingEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}


// @ 0x826EE8D0 (DWARF BrnStreamingEffect.cpp:119). The settings are bound on every attach to the global data's StreamSettings.
bool StreamingEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    CGS_ASSERT_AT(GetRequest().mpAttachment != 0, "GetRequest().mpAttachment", CGS_ARTIST_BRNSTREAMINGEFFECT_FILE, 128);
    mCreateParams = GetRequest().mpAttachment->GetCreateParams();
    mVoice.Create(mCreateParams);
    mVoice.Play(0);

    mStreamSettings.ChangeWithDefault(GetBrnLogicModule()->GetGlobalData().StreamSettings());
    CGS_ASSERT_AT(mStreamSettings.Num_ContentSpecs() == mStreamSettings.Num_Volumes(),
               "mStreamSettings.Num_ContentSpecs() == mStreamSettings.Num_Volumes()", CGS_ARTIST_BRNSTREAMINGEFFECT_FILE, 135);
    mfGain = FindStreamSettings(mStreamSettings, mCreateParams.mContentSpecName);

    mVoiceId = static_cast<CgsSound::Logic::Command::QueueElement>(mVoice.GetVoice().GetIdent());
    mfElapsedTime = 0.0f;
    mfTimeThroughFade = 0.0f;
    mfGainPreFade = 0.0f;
    mbBufferReleased = false;
    return true;
}

void StreamingEffect::UpdateParams(f32 af32DeltaTime)
{
    mfElapsedTime += af32DeltaTime;
    mfTimeThroughFade += af32DeltaTime;
}

// @ 0x826E2540 (DWARF BrnStreamingEffect.cpp:82).
void StreamingEffect::ProcessUpdate()
{
    CGS_ASSERT_AT(GetRequest().mpAttachment, "GetRequest().mpAttachment", CGS_ARTIST_BRNSTREAMINGEFFECT_FILE, 88);

    mVoice.Update();
    if (mVoice.IsAlive())
    {
        GetRequest().mpAttachment->UpdateVoiceParams(mVoice, mfGain, mfElapsedTime);
    }
    else
    {
        const StreamRequest lCachedRequest = GetRequest();    // :97, the detach clears the state's own
        CgsSound::Logic::State* lpState = GetStateBase();     // :99
        if (lpState->Detach())
        {
            lCachedRequest.mpAttachment->StreamStopped();
        }
    }
}

f32 StreamingEffect::GetFadeOut() const
{
    const StreamingState* lpState = static_cast<const StreamingState*>(mpState);
    CGS_ASSERT_AT(lpState != 0, "lpState", CGS_ARTIST_BRNSTREAMINGEFFECT_FILE, 287);
    return lpState->GetFadeOut();
}

// ---------------------------------------------------------------------------
// StreamingEffect::Detach  @0x826EEA68 (switch on meDetachState, jpt_826EEAAC)
//   case 0 (0x826EEAC0..0x826EEAE4)  mfTimeThroughFade = 0.0 (flt_82001CC0); mfGainPreFade =
//                                    VoiceWrapper::GetGain @0x826C5218 of the "Send01" send --
//                                    dword_8300A6E0, MakeHash("Send01") by the CRT thunk
//                                    0x82C61A18..0x82C61A34 (string 0x820AF630) -- not the stream's
//                                    own send name
//   case 1 (0x826EEAE8..0x826EEBE8)  both clocks += dt; f = mfTimeThroughFade / GetFadeOut() (`fdivs`,
//                                    no guard on the length) clamped to [0, 1] by `fneg ; fsel` +
//                                    `fsubs ; fsel` (a NaN -> 1.0) = rw::math::fpu::Clamp; the send
//                                    gain = Curve::GetOutput(1 - f, E_ONE_MINUS_EQPWR) * mfGainPreFade --
//                                    GetOutput inlined at 0x826EEB38..0x826EEBC8 (its CgsSoundUtils.cpp:161
//                                    assert, `fmsubs x*511 - 511` flt_820AA7B0, `fctiwz`, 1 -
//                                    gafArraySinTable[..]): the equal-power fade, 1 - sin(f * pi/2),
//                                    not a linear 1 - f -- written through the wrapper's voice-present
//                                    test (0x826EEB70..0x826EEB7C) to the stream's own send (index,
//                                    name); then GetFadeOut() AGAIN (0x826EEBD4): still fading ->
//                                    false (`blt`, a NaN goes on), else release the voice
//   case 2 (0x826EEBEC..0x826EEBFC)  wait for the stream buffer (mbBufferReleased)
//   case 3 (0x826EEC00..0x826EEC1C)  BrnEffectObject::Detach
// ---------------------------------------------------------------------------
bool StreamingEffect::Detach()
{
    // Each case opens with its own state store (ARTIST 0x826EEAD0 / 0x826EEB10 / 0x826EEBF8 / 0x826EEC08).
    switch (meDetachState)
    {
    case E_DETACH_STATE_NONE:
    {
        meDetachState = E_DETACH_STATE_NONE;
        mfTimeThroughFade = 0.0f;
        const s32 liSendName = static_cast<s32>(
            CgsSound::Playback::K_DefaultSendName.GetValue());
        mfGainPreFade = mVoice.GetGain(&liSendName);
        // fall through
    }
    case E_DETACH_STATE_BEGIN:
    {
        meDetachState = E_DETACH_STATE_BEGIN;
        mfElapsedTime += mfDeltaTime;
        mfTimeThroughFade += mfDeltaTime;
        // GetFadeOut() at 0x826EEB14
        const f32 lfNormalisedFadeTime = rw::math::fpu::Clamp(mfTimeThroughFade / GetFadeOut(), 0.0f, 1.0f);
        const f32 lfVolume = CgsSound::Utils::Curve::GetOutput(
                                 1.0f - lfNormalisedFadeTime, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR) *
                             mfGainPreFade;
        mVoice.SetGain(static_cast<u32>(mCreateParams.miSendIndex), lfVolume,
                       CgsSound::Playback::Name(static_cast<uintptr_t>(mCreateParams.mSendName)));

        if (mfTimeThroughFade < GetFadeOut())                                        // 0x826EEBD4
            return false;
        mVoice.Release();
        // fall through
    }
    case E_DETACH_STATE_UPDATING:
        meDetachState = E_DETACH_STATE_UPDATING;
        if (!mbBufferReleased)
            return false;
        // fall through
    case E_DETACH_STATE_FINISHED:
        meDetachState = E_DETACH_STATE_FINISHED;
        if (BrnEffectObject::Detach())
            return true;
        break;
    default:
        break;
    }
    return false;
}

void StreamingEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    // No null guard after the first assert: ARTIST 0x82683AF8 reads the header straight away (DWARF
    // BrnStreamingEffect.cpp:240..:243: the two asserts, then lpMessage).
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", CGS_ARTIST_BRNSTREAMINGEFFECT_FILE, 240);
    CGS_ASSERT_AT(lpMessageHeader->GetEventId() == 16,
               "lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_QUEUE_ELEMENT", CGS_ARTIST_BRNSTREAMINGEFFECT_FILE, 241);
    const CgsSound::Io::Message<CgsSound::Io::QueueElement>* lpMessage =
        static_cast<const CgsSound::Io::Message<CgsSound::Io::QueueElement>*>(lpMessageHeader);
    if (lpMessage->mData == mVoiceId)
        mbBufferReleased = true;
}

bool StreamingEffect::IsBusy() const
{
    // ARTIST has no function of this name: StreamingState::Detach 0x826C9C88..0x826C9CD0 inlines the two voice-stage tests,
    // 7/0 (IsAlive: not FINISHED, not IDLE) then 6 (IsPlaying), at the voice wrapper's +0x48 stage.
    return mVoice.IsAlive() && !mVoice.IsPlaying();
}

// @ 0x82683BC0 (DWARF BrnStreamingEffect.cpp:323). A binary search of the ascending ContentSpecs; 1.0 when the stream has no entry.
f32 StreamingEffect::FindStreamSettings(const Attrib::Gen::streamsettings& lStreamSettings,
                                        CgsSound::Logic::Command::QueueElement lContentSpecName)
{
    s32 liLow  = 0;                                                               // :325
    s32 liHigh = static_cast<s32>(lStreamSettings.Num_ContentSpecs()) - 1;        // :326

    while (liLow <= liHigh)
    {
        const s32 liMidPoint = (liLow + liHigh) / 2;   // :330
        if (lContentSpecName < lStreamSettings.ContentSpecs(liMidPoint))
        {
            liHigh = liMidPoint - 1;
        }
        else if (lContentSpecName > lStreamSettings.ContentSpecs(liMidPoint))
        {
            liLow = liMidPoint + 1;
        }
        else
        {
            return lStreamSettings.Volumes(liMidPoint);
        }
    }

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "FindStreamSettings : Not found for " << lContentSpecName << "\n";
    }
    return 1.0f;
}

} // namespace Streaming
} // namespace Logic
} // namespace BrnSound
