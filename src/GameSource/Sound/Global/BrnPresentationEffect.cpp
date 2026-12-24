#include "GameSource/Sound/Global/BrnPresentationEffect.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_BRNPRESENTATIONEFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnPresentationEffect.cpp"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"        // MusicVoiceSpec send names (UpdateVoiceParams)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // MusicVoiceSpec parameter names (UpdateVoiceParams)
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include <cstring>
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"

// ARTIST's assert path for this unity member (__FILE__ inside BrnSoundUnity).
#define BRN_PRESENTATIONEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnPresentationEffect.cpp"

// =============================================================================
// BrnSound::Logic::PresentationEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// PresentationEffect is a multiple-inheritance effect-object leaf: BrnEffectObject dual
// base (@ +0/+4) + Streaming::IStreamUser (@ +0x38). See BrnPresentationEffect.h for the
// triple-vptr layout rationale, the maVoices[4] AgingVoice array, and the
// deferred-member FLAGs.
//
// This TU's SHIPPED function set:
//   PresentationEffect()                        @ 0x826E7628  (ctor)
//   FindFreeVoice()                             @ 0x82687D68  (DWARF cpp:554)
//   FindOrStealAVoice(const PresentationEntry&) @ 0x826D2AD8  (DWARF cpp:485)
//   `vector deleting destructor'                @ 0x826E78A8  (compiler-synthesised)
//   `vector deleting destructor'`adjustor{4}'   @ 0x826E7728  (compiler-synthesised)
// =============================================================================

// The enum name tables (DWARF `extern const char *[] gaNames`), stripped of their symbols: ARTIST 0x82F2CFC0 and 0x82F2CFF8.
namespace AttribSys
{
namespace Enums
{
namespace PresentationAction
{
const char* gaNames[KI_NUM_ENUMS] =
{
    "OnEnter", "OnExit", "OnFocus", "OnLoseFocus", "OnAccept", "OnCancel", "OnTick",
    "OnChange", "OnUp", "OnDown", "OnLeft", "OnLeftSweep", "OnRight", "OnRightSweep"
};
}
namespace PresentationOutput
{
const char* gaNames[10] =
{
    "Pitch", "Azimuth", "Cutoff", "VolumeMenu", "VolumeMenu2", "VolumeMenu3",
    "VolumeInGame", "VolumeInGame2", "VolumeInGame3", "VolumeStream"
};
}
}
}

namespace BrnSound
{
namespace Logic
{
// DecFIGS BrnPresentationEffect.cpp:22, no `extern` (internal linkage); the value is 1.25f at 0x820AA55C, which
// UpdateParams loads through its own address (ARTIST 0x826D299C `lfs f13,-0x5aa4(r29)`).
const f32 KF_TICK_SUSTAIN_TIME = 1.25f;
bool KB_SPEW_PRESENTATION_MESSAGES = false; // ARTIST82FFB8D3, DecFIGS :23

// ---------------------------------------------------------------------------
// PresentationEffect::PresentationEffect()  @ 0x826E7628  (MINIMAL -- see FLAGs)
//
// X360 STORE ORDER (0x826E7628-0x826E7720):
//   stfs 0.0f, 0x20 ; stfs 0.0f, 0x1C ; sth 0,0x10 ; stw 0,0xC ; stw 0,0x34 ; stw 0,8
//   stb 0,0x30 ; stw 0,0x28 ; stw 0,0x24 ; sth 0,0x12       ; leaf scalars (un-homed)
//   stw off_820AE954,4 ; stw off_820ABB88,0x38               ; (transient base vptrs)
//   stw off_820B5F44,0 ; stw off_820B5F10,4 ; stw off_820B5F04,0x38 ; (final 3 vptrs)
//   for (i = 3; i >= 0; --i) over v2 = this+0x40, v2 += 0x80: ; maVoices[4]
//       sth 0, 0(v2)                            ; AgingVoice::mu16Age = 0  @slot+0x00
//       CgsSound::Logic::VoiceWrapper::VoiceWrapper(v2 + 4);   ; mVoice ctor @slot+0x04
//   stw 0, 0x25C..0x284 ; stw -1, 0x288         ; leaf words (un-homed)
//   Attrib::Gen::presentationactionlist::presentationactionlist(this+0x28C, 0, 0);
//   stw 0, 0x29C ; stw 0, 0x2A0                 ; leaf words (un-homed)
//   return this
//
// MSVC's INLINED full-object constructor: it does NOT `bl` a base ctor -- it inlines the
// base member zero-inits and installs THREE leaf vptrs directly (this+0 primary + this+4
// IResourceRequester sub-object == the committed BrnEffectObject dual base; this+0x38 ==
// the IStreamUser interface sub-object). In reconstructed C++ those three vptr installs +
// base member zero-inits are produced structurally by the two base sub-objects' own
// default constructors (BrnEffectObject BY NAME + IStreamUser BY NAME). The only
// hand-written tail effect is the attested maVoices[] AgingVoice array (each slot zeroes
// mu16Age and default-constructs its embedded VoiceWrapper).
//
// The constructor clears mStreamParams (including its -1 send index) and both
// mMode samples. Attach resets mMode and selects stream output 9; it does not
// initialize the stream voice parameters.
//
// ---------------------------------------------------------------------------
PresentationEffect::PresentationEffect()
    : BrnEffectObject()                       // primary vptr @+0 + IResourceRequester vptr @+4, base zero-init (BY NAME)
    , BrnSound::Logic::Streaming::IStreamUser() // IStreamUser interface vptr @+0x38 (BY NAME)
    , maVoices()                              // 4x { mu16Age = 0 ; VoiceWrapper ctor } -- this+0x40, stride 0x80
    , mStreamParams()
    , mActions()
    , mMode()
{
    // DataPoint<eMode>'s default constructor emits the two attested zero stores.
}

// ---------------------------------------------------------------------------
// ~PresentationEffect  (the out-of-line anchor the vector deleting destructor
// @ 0x826E78A8 and its adjustor{4} @ 0x826E7728 forward to).
//
//   0x826E78A8 vector deleting destructor:
//     bl ~PresentationEffect ; if (a2 & 1) { free via off_82FFB954 (slot +0x14) } ; return this
//   0x826E7728 adjustor{4}: addi r3,r3,-4 ; b <vector deleting destructor>
//     -> recovers the primary PresentationEffect `this` from the +4 IResourceRequester
//        sub-object pointer, then tail-forwards to the vector deleting destructor.
//
// Both are MSVC compiler-synthesised thunks over this virtual destructor. All observable
// member teardown lives in the committed BrnEffectObject / IStreamUser base chains + the
// leaf members (maVoices), so this anchor body is empty; the host toolchain re-synthesises
// the vector deleting destructor + the +4 MI adjustor from this class's MI base list +
// virtual dtor. The (a2 & 1) tail frees the object through the global sound MemBase
// allocator (off_82FFB954); that allocator is not homed here, so the `delete` half is
// left to the host operator delete (no fabricated allocator).
// ---------------------------------------------------------------------------
PresentationEffect::~PresentationEffect()
{
}

CgsSound::Logic::EffectObject* PresentationEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) PresentationEffect();
    else
        return new (sTypeInfo.typeName, true) PresentationEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
PresentationEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
PresentationEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST 0x82F2F8CC: {0x0, "PresentationEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> PresentationEffect::sTypeInfo(
    0x0, "PresentationEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &PresentationEffect::CreateObject);

const char* PresentationEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

bool PresentationEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule);
    // ARTIST 0x8269E2F8..0x8269E30C: the global data's collection key (RefSpec +0x4D8) goes through
    // presentationactionlist::ChangeWithDefault(Key); PS3 0x8319DC is the same call sequence.
    mActions.ChangeWithDefault(lpModule->GetGlobalData().mPresentationActions().GetCollectionKey());
    CGS_ASSERT_AT(mActions.NumOfActions() > 0, "mActions.NumOfActions() > 0", BRN_PRESENTATIONEFFECT_CPP_FILE, 195);
    CalculateDataOffsets(mActions);
    mMode.Flush(E_MODE_NONE);
    mu8StreamOutput = 9;
    return true;
}

const CgsSound::Logic::VoiceWrapper::CreateParams&
PresentationEffect::GetCreateParams() const
{
    return mStreamParams;
}

// DWARF BrnPresentationEffect.cpp (params lVoice / lfStreamGain / lfElapsedTime, local lfMixerVolume). ARTIST 0x826BC4E0: assert
// mu8StreamOutput <= VolumeStream (cmplwi 9, line 334, 0x826BC50C..0x826BC534); the mixer volume is the stream output's DMixIO Q15 volume
// (0x826BC554, scale 0x820AA8F8), 0.0 without a mixer; then the voice's PauseControl parameter is zeroed and its Send01 gain set, both
// through the MusicVoiceSpec name arrays (0x83008434 / 0x83006064), like SpeechEffect::UpdateVoiceParams (0x826BCB60).
void PresentationEffect::UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& lVoice,
                                           f32 lfStreamGain, f32 lfElapsedTime)
{
    CGS_ASSERT_AT(mu8StreamOutput <= 9, "mu8StreamOutput <= AttribSys::Enums::PresentationOutput::VolumeStream",
                  BRN_PRESENTATIONEFFECT_CPP_FILE, 334);
    const f32 lfMixerVolume = GetRWACMixerOutputValue(mu8StreamOutput, Nicotine::DMixIO::DMX_VOL);

    lVoice.SetParameter(BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl, 0.0f,
        BrnSound::ParameterIndexes::MusicVoiceSpec::gaMusicVoiceSpecParameterNames[BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl]);
    lVoice.SetGain(0, lfMixerVolume * lfStreamGain, BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames[0]);
}

void PresentationEffect::StreamStopped()
{
    mu8StreamOutput = 9;
}

PresentationEffect::eMode PresentationEffect::GetMode(
    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface) const
{
    using namespace BrnGameState::GameStateModuleIO;

    // DWARF (_compile/BrnSoundUnity.cpp:4611): leState :734, leResult :736, calls GetCurrentState /
    // State::GetGameModeState; PS3 :738 tests the type, :742 the state (ARTIST inlines it into UpdateParams
    // at 0x826D2A4C).
    const EGameModeState leState = lpGameModeInterface->GetCurrentState()->GetGameModeState();
    eMode leResult = E_MODE_NONE;
    if (lpGameModeInterface->GetCurrentState()->GetGameModeType() == E_MODE_ONLINE_FREE_BURN_LOBBY &&
        (leState == E_GMS_ONLINE_LOADING || leState == E_GMS_INTRO))
    {
        leResult = E_MODE_ONLINE_ENTRANCE;
    }
    return leResult;
}

void PresentationEffect::PlayStream(CgsSound::Logic::Command::QueueElement auContentSpec)
{
    // DWARF BrnPresentationEffect.cpp:698 lpStreamingStateMan, :712 lStopRequest, :713 lRequest: no lpModule local, the
    // module is read again at 0x8269E460 for the create params.
    Streaming::StreamingStateManager* lpStreamingStateMan =
        static_cast<Streaming::StreamingStateManager*>(
            GetLogicModule()->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_PRESENTATIONEFFECT_CPP_FILE, 700);

    // ARTIST 0x8269E418 initializes only the live fields in CreateParams, in this
    // order. Its constructor's cleared post-init/content/reverb fields remain intact.
    mStreamParams.mpLogicModule = GetLogicModule();
    mStreamParams.mFactoryName = static_cast<u32>(
        CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
    mStreamParams.mVoiceSpecName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("MusicVoiceSpec"));
    mStreamParams.mSlotName = static_cast<u32>(
        CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
    mStreamParams.mContentSpecName = auContentSpec;
    mStreamParams.mSendName = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());   // ARTIST dword_8300A6E0 (0x8269E4DC)
    mStreamParams.miSendIndex = 0;
    mStreamParams.mSubMixVoiceID = 1;

    Streaming::StreamStopRequest lStopRequest(this, 0.25f);   // 0.25f: ARTIST 0x82003F40 (0x8269E494)
    Streaming::StreamRequest lRequest(this, 4, 0.1f);   // 0.1f: ARTIST 0x820ABB14 (0x8269E4D4)
    lpStreamingStateMan->PostStreamRequest(lStopRequest);
    lpStreamingStateMan->PostStreamRequest(lRequest);
}

// @ 0x8269E368 (DWARF BrnPresentationEffect.cpp:354). A trigger without a label is looked up by its component's name.
void PresentationEffect::Resolve(PresentationEntry& lEntryOut, const BrnGui::GuiAudioTriggerEvent* lpTriggerEvent)
{
    CGS_ASSERT_AT(lpTriggerEvent != 0, "lpTriggerEvent", BRN_PRESENTATIONEFFECT_CPP_FILE, 359);

    CgsResource::ID lScreenId;   // :361
    lScreenId.Construct(lpTriggerEvent->macMovie);
    const u64 lu64ScreenId = lScreenId.GetHash();                                                       // :364
    const EPresentationAction leAction = static_cast<EPresentationAction>(lpTriggerEvent->meAction);    // :365
    if (_strnicmp("uninitialised", lpTriggerEvent->macLabel, sizeof(lpTriggerEvent->macLabel)) == 0)
    {
        CgsResource::ID lComponentId;   // :369
        lComponentId.Construct(lpTriggerEvent->macComponent);
        const u64 lu64ComponentId = lComponentId.GetHash();   // :372
        Resolve(lEntryOut, lu64ComponentId, lu64ScreenId, leAction);
        lEntryOut.mu64StringId = lu64ComponentId;
        lEntryOut.mu64ScreenId = lu64ScreenId;
    }
    else
    {
        CgsResource::ID lStringId;   // :383
        lStringId.Construct(lpTriggerEvent->macLabel);
        const u64 lu64StringId = lStringId.GetHash();   // :386
        Resolve(lEntryOut, lu64StringId, lu64ScreenId, leAction);
        lEntryOut.mu64StringId = lu64StringId;
        lEntryOut.mu64ScreenId = lu64ScreenId;
    }
}

// @ 0x82687990 (DWARF BrnPresentationEffect.cpp:410). The action's rows are searched for the string and the screen together, then
// for the string alone, then for the screen alone.
void PresentationEffect::Resolve(PresentationEntry& lEntryOut, u64 lu64StringId, u64 lu64ScreenId, EPresentationAction leAction)
{
    const u8 lu8DataOffset = mau8DataOffsets[leAction];   // :412
    const u8 lu8DataEnd    = mau8DataEnds[leAction];      // :413

    for (u32 i = lu8DataOffset; i <= lu8DataEnd; ++i)
    {
        if (mActions.Actions(i) == leAction && mActions.CustomStringIds(i) == lu64StringId && mActions.ScreenIds(i) == lu64ScreenId)
        {
            lEntryOut.Construct(mActions.ContentSpecNames(i), mActions.SpliceIndicies(i), mActions.ChokeGroups(i),
                                mActions.Behaviours(i), mActions.MixerOutputs(i));
            return;
        }
    }
    if (lu64StringId != 0)
    {
        for (u32 i = lu8DataOffset; i <= lu8DataEnd; ++i)
        {
            if (mActions.Actions(i) == leAction && mActions.CustomStringIds(i) == lu64StringId && mActions.ScreenIds(i) == 0ULL)
            {
                lEntryOut.Construct(mActions.ContentSpecNames(i), mActions.SpliceIndicies(i), mActions.ChokeGroups(i),
                                    mActions.Behaviours(i), mActions.MixerOutputs(i));
                return;
            }
        }
    }
    if (lu64ScreenId != 0)
    {
        for (u32 i = lu8DataOffset; i <= lu8DataEnd; ++i)
        {
            if (mActions.Actions(i) == leAction && mActions.CustomStringIds(i) == 0ULL && mActions.ScreenIds(i) == lu64ScreenId)
            {
                lEntryOut.Construct(mActions.ContentSpecNames(i), mActions.SpliceIndicies(i), mActions.ChokeGroups(i),
                                    mActions.Behaviours(i), mActions.MixerOutputs(i));
                return;
            }
        }
    }
    lEntryOut.Construct();
}

// @ 0x826F78D8 (DWARF BrnPresentationEffect.cpp:580).
void PresentationEffect::Play(const PresentationEntry& lPresentationEntry)
{
    CGS_ASSERT_AT(lPresentationEntry.IsValid(), "lPresentationEntry.IsValid()", BRN_PRESENTATIONEFFECT_CPP_FILE, 585);

    const ePresentationContent leContent = lPresentationEntry.GetContent();   // :587
    switch (leContent)
    {
    case E_PRESENTATION_CONTENT_SPLICE:
    {
        AgingVoice* lpVoice = FindOrStealAVoice(lPresentationEntry);   // :592
        if (lpVoice != 0)
        {
            CGS_ASSERT_AT(!lpVoice->mVoice.IsAlive(), "!lpVoice->mVoice.IsAlive()", BRN_PRESENTATIONEFFECT_CPP_FILE, 596);

            CgsSound::Logic::VoiceWrapper::CreateParams lParams;   // :598
            GlobalStateManager* lpStateManager = static_cast<GlobalStateManager*>(GetStateBase()->GetStateManager());   // :600
            lParams.mpLogicModule  = GetLogicModule();
            lParams.mFactoryName   = CgsSound::Playback::SplicerFactory::SK_NAME.GetValue();
            lParams.mVoiceSpecName = CgsSound::Playback::Name("SplicerVoiceSpec").GetValue();
            lParams.mSlotName      = CgsSound::Playback::Name("~SplicerPlayerVoice::Slot~").GetValue();
            lParams.mpContent      = &lpStateManager->GetPresentationSpliceBank();
            lParams.mSendName      = CgsSound::Playback::K_DefaultSendName.GetValue();
            lParams.mSubMixVoiceID = 1;
            lParams.miSendIndex    = 0;
            lpVoice->mVoice.Create(lParams);
            lpVoice->mVoice.Play(lPresentationEntry.mu16Splice);
            lpVoice->mDataEntry          = lPresentationEntry;
            lpVoice->mfTimeSinceLastTick = 0.0f;
            SetMixerInputValue(lPresentationEntry.mu8MixerOutput, 0x7FFF);

            if (KB_SPEW_PRESENTATION_MESSAGES)
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "Presentation: Playing Splice idx:" << lPresentationEntry.mu16Splice
                    << " Slider:" << AttribSys::Enums::PresentationOutput::gaNames[lPresentationEntry.mu8MixerOutput]
                    << " Choke:" << lPresentationEntry.mu8ChokeGroup << " behavior:" << lPresentationEntry.mu8Behaviour << "\n";
            }
        }
        break;
    }

    case E_PRESENTATION_CONTENT_WAVE_FILE:
    {
        AgingVoice* lpVoice = FindOrStealAVoice(lPresentationEntry);   // :630
        if (lpVoice != 0)
        {
            CGS_ASSERT_AT(!lpVoice->mVoice.IsAlive(), "!lpVoice->mVoice.IsAlive()", BRN_PRESENTATIONEFFECT_CPP_FILE, 634);

            CgsSound::Logic::VoiceWrapper::CreateParams lParams;   // :636
            lParams.mpLogicModule    = GetLogicModule();
            lParams.mFactoryName     = CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue();
            lParams.mVoiceSpecName   = CgsSound::Playback::Name("StereoWavVoiceSpec").GetValue();
            lParams.mContentSpecName = lPresentationEntry.mContentSpec;
            lParams.mSlotName        = CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue();
            lParams.mSendName        = CgsSound::Playback::K_DefaultSendName.GetValue();
            lParams.mSubMixVoiceID   = 1;
            lParams.miSendIndex      = 0;
            lpVoice->mVoice.Create(lParams);
            lpVoice->mVoice.Play(0);
            lpVoice->mDataEntry          = lPresentationEntry;
            lpVoice->mfTimeSinceLastTick = 0.0f;
            SetMixerInputValue(lPresentationEntry.mu8MixerOutput, 0x7FFF);

            if (KB_SPEW_PRESENTATION_MESSAGES)
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "Presentation WAV: Playing WAV Spec:" << lPresentationEntry.mContentSpec
                    << " Slider:" << AttribSys::Enums::PresentationOutput::gaNames[lPresentationEntry.mu8MixerOutput]
                    << " Choke:" << lPresentationEntry.mu8ChokeGroup << " Behaviour:" << lPresentationEntry.mu8Behaviour << "\n";
            }
        }
        break;
    }

    case E_PRESENTATION_CONTENT_STREAM:
        PlayStream(lPresentationEntry.mContentSpec);
        mu8StreamOutput = lPresentationEntry.mu8MixerOutput;
        if (KB_SPEW_PRESENTATION_MESSAGES)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "Presentation Stream: Playing Stream Spec:" << lPresentationEntry.mContentSpec
                << " Slider:" << AttribSys::Enums::PresentationOutput::gaNames[lPresentationEntry.mu8MixerOutput]
                << " Choke:" << lPresentationEntry.mu8ChokeGroup << " Behaviour:" << lPresentationEntry.mu8Behaviour << "\n";
        }
        break;
    }
}

// DWARF BrnPresentationEffect.cpp:774, inlined in Notify (ARTIST 0x826FFA58..0x826FFA98).
void PresentationEffect::HandleTick(const PresentationEntry& lPresentationEntry)
{
    for (s32 liVoice = 0; liVoice < 4; ++liVoice)   // :776
    {
        if (maVoices[liVoice].mDataEntry.mu64StringId == lPresentationEntry.mu64StringId &&
            maVoices[liVoice].mDataEntry.mu64ScreenId == lPresentationEntry.mu64ScreenId)
        {
            maVoices[liVoice].mfTimeSinceLastTick = 0.0f;
        }
    }
}

// @ 0x826FF840 (DWARF BrnPresentationEffect.cpp:255).
void PresentationEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", BRN_PRESENTATIONEFFECT_CPP_FILE, 257);
    CGS_ASSERT_AT(lpMessageHeader->GetEventId() == 6, "lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_GUI_AUDIO_TRIGGER",
                  BRN_PRESENTATIONEFFECT_CPP_FILE, 258);

    const CgsSound::Io::Message<BrnGui::GuiAudioTriggerEvent>* lpMessage =   // :260
        static_cast<const CgsSound::Io::Message<BrnGui::GuiAudioTriggerEvent>*>(lpMessageHeader);
    if (KB_SPEW_PRESENTATION_MESSAGES)
    {
        BrnSound::Debug::DebugComponent::mLogCombined
            << "[" << mfRunningTime << "] " << "PresentationEffect : Received audio trigger: Component "
            << lpMessage->mData.macComponent << " Action "
            << AttribSys::Enums::PresentationAction::gaNames[lpMessage->mData.meAction]
            << " Movie " << lpMessage->mData.macMovie << " Label " << lpMessage->mData.macLabel << "\n";
    }

    PresentationEntry lPresentationEntry;   // :279
    Resolve(lPresentationEntry, &lpMessage->mData);
    const EPresentationAction leAction = static_cast<EPresentationAction>(lpMessage->mData.meAction);   // :283
    if (leAction == AttribSys::Enums::PresentationAction::OnTick)
    {
        HandleTick(lPresentationEntry);
    }
    if (lPresentationEntry.IsValid())
    {
        Play(lPresentationEntry);
    }
}

void PresentationEffect::UpdateParams(f32 lf32TimeStep)
{
    // DWARF BrnPresentationEffect.cpp:75 lists liVoice only: the voice is subscripted at each use.
    for (s32 liVoice = 0; liVoice < 4; ++liVoice)
    {
        if (!maVoices[liVoice].mVoice.IsAlive())
            continue;
        maVoices[liVoice].mfTimeSinceLastTick += lf32TimeStep;
        if (maVoices[liVoice].mDataEntry.mu8Behaviour == 1 &&
            maVoices[liVoice].mfTimeSinceLastTick > KF_TICK_SUSTAIN_TIME)
            maVoices[liVoice].mVoice.Release();
    }

    // DWARF BrnPresentationEffect.cpp:90 / :93: lpLogicModule (asserted at :91, ARTIST 0x826D29D4) and
    // lpGameModeInterface (:94) through BrnEffectObject::GetBrnLogicModule.
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_PRESENTATIONEFFECT_CPP_FILE, 91);
    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =
        lpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
    CGS_ASSERT_AT(lpGameModeInterface != 0, "lpGameModeInterface", BRN_PRESENTATIONEFFECT_CPP_FILE, 94);

    mMode.Update(GetMode(lpGameModeInterface));
    if (mMode.HasChangedTo(E_MODE_ONLINE_ENTRANCE))
    {
        PlayStream(static_cast<CgsSound::Logic::Command::QueueElement>(
            CgsSound::Playback::Name::MakeHash("OnlineEntry")));
        mu8StreamOutput = 9;
    }
}

void PresentationEffect::ProcessUpdate()
{
    // ARTIST 0x826E7994..0x826E7AE4 (DWARF i :121, lfVolume :130): the alive test is VoiceWrapper::IsAlive (materialised
    // bool; a dead slot's age is cleared at 0x826E7AD4), the mixer output is the RWAC form, SetGain / SetParameter test
    // the voice object themselves, and the names are SplicerVoiceSpec's send name (0x8300866C), StereoWavVoiceSpec's pitch
    // name (0x830082D4, the wave arm) and SplicerVoiceSpec's (0x8300832C).
    s32 i;   // DWARF :121, shared by both loops
    for (i = 0; i < 4; ++i)
    {
        maVoices[i].mVoice.Update();

        if (maVoices[i].mVoice.IsAlive())
        {
            CGS_ASSERT_AT(maVoices[i].mDataEntry.mu8MixerOutput <= 9,
                       "maVoices[ i ].mDataEntry.mu8MixerOutput <= AttribSys::Enums::PresentationOutput::VolumeStream",
                       CGS_ARTIST_BRNPRESENTATIONEFFECT_FILE, 129);
            const f32 lfVolume = GetRWACMixerOutputValue(
                maVoices[i].mDataEntry.mu8MixerOutput, Nicotine::DMixIO::DMX_VOL);
            ++maVoices[i].mu16Age;
            maVoices[i].mVoice.SetGain(0, lfVolume, SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);

            switch (maVoices[i].mDataEntry.GetContent())
            {
            case E_PRESENTATION_CONTENT_SPLICE:
                maVoices[i].mVoice.SetParameter(
                    0, 1.0f, ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
                break;
            case E_PRESENTATION_CONTENT_WAVE_FILE:
                maVoices[i].mVoice.SetParameter(
                    0, 1.0f, ParameterIndexes::StereoWavVoiceSpec::gaStereoWavVoiceSpecParameterNames[0]);
                break;
            }
        }
        else
        {
            maVoices[i].mu16Age = 0;
        }
    }

    // ARTIST 0x826E7B00: `cmpwi r31,9 ; ble` -- the last mixer input is PresentationOutput::VolumeStream (9).
    for (i = 0; i <= 9; ++i)
        SetMixerInputValue(i, 0);
}

// ---------------------------------------------------------------------------
// PresentationEffect::FindFreeVoice()  @ 0x82687D68
//   Return the first FREE maVoices[] slot, else null. A slot's per-VoiceWrapper
//   state word (console slot+0x4C == the wrapper's +0x48 miState) reads 0 (unused)
//   or 7 (idle) when available.
//   asm: v1=0; for(cur=this+0x8C;;cur+=0x80){ if(*cur==7||*cur==0) return
//        this+0x40+(v1<<7); if(++v1>=4) return 0; }
//   (2026-08-25 wave 4: the raw this+0x8C/stride-0x80 cursor is retired -- the walk
//   subscripts maVoices[] and reads the state via VoiceWrapper::GetState by name.)
// ---------------------------------------------------------------------------
PresentationEffect::AgingVoice* PresentationEffect::FindFreeVoice()
{
    // DWARF cpp:556: the one local, `int32_t liIndex`. The state test is the inlined VoiceWrapper::IsAlive() (ARTIST
    // 0x82687D70..0x82687D90: state != FINISHED(7) && state != IDLE(0), as a bool), negated.
    for (s32 liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (!maVoices[liIndex].mVoice.IsAlive())
            return &maVoices[liIndex];
    }
    return 0;
}

// ---------------------------------------------------------------------------
// PresentationEffect::FindOrStealAVoice(rEntry)  @ 0x826D2AD8
//   Pick the AgingVoice slot to (re)use for the new presentation entry rEntry:
//     1. If a busy STREAM request (query mu8Behaviour == 2) content-matches the
//        stored entry field-for-field, the exact stream is already playing ->
//        return 0 (do NOT allocate a voice). [asm: match -> break -> result = 0]
//     2. Track a steal candidate: nonzero choke-group -> if it equals the query
//        choke-group Release() its voice + prefer; if it is LOWER, prefer;
//        choke-group 0 -> prefer the OLDEST (max mu16Age).
//     3. After the 4-slot walk: prefer FindFreeVoice()'s free slot; else the
//        tracked steal candidate (Release its voice first); else 0.
//
//   X360 walks cur=this+0x8C (maVoices[0] slot+0x4C) in 0x80 strides. The stored
//   PresentationEntry sits at slot+0x58 (AgingVoice::mDataEntry); its compared
//   fields mirror the query entry 1:1 (+0x10 mContentSpec leading word, +0x14
//   mu16Splice, +0x16 mu8ChokeGroup, +0x17 mu8Valid, +0x18 mu8Behaviour, +0x19
//   mu8MixerOutput). mu16Age is slot+0x00; the wrapper (Release target) slot+0x04.
//
//   (2026-08-25 wave 4: the raw u8* cursor walk is retired -- AgingVoice now
//   materialises mDataEntry, so both sides of every compare are named members; the
//   console byte offsets stay in the comments as the asm anchors.)
// ---------------------------------------------------------------------------
PresentationEffect::AgingVoice* PresentationEffect::FindOrStealAVoice(const PresentationEntry& lPresentationEntry)
{
    AgingVoice* lpFreeVoice = FindFreeVoice();            // DWARF :489
    s32 liCandidate = -1;                                 // :490, the best steal slot
    u32 luOldestValue = 0;                                // :491, the oldest mu16Age (choke group 0)

    for (u32 i = 0; i < 4; ++i)                           // :493
    {
        // A live STREAM request whose stored entry content-matches means the exact stream is already playing: the X360
        // returns 0 without allocating a voice.
        if (maVoices[i].mVoice.IsAlive())
        {
            if (lPresentationEntry.mu8Behaviour == 2)     // the STREAM behaviour
            {
                if (PresentationEntry::IsContentMatch(lPresentationEntry, maVoices[i].mDataEntry))
                    return 0;
            }
        }

        // Steal-candidate selection, keyed on the STORED entry's choke group.
        if (maVoices[i].mDataEntry.mu8ChokeGroup == 0)
        {
            if (maVoices[i].mu16Age > luOldestValue)
            {
                luOldestValue = maVoices[i].mu16Age;
                liCandidate = static_cast<s32>(i);
            }
        }
        else
        {
            if (maVoices[i].mDataEntry.mu8ChokeGroup == lPresentationEntry.mu8ChokeGroup)
            {
                maVoices[i].mVoice.Release();
                liCandidate = static_cast<s32>(i);
            }
            else if (maVoices[i].mDataEntry.mu8ChokeGroup < lPresentationEntry.mu8ChokeGroup)
            {
                liCandidate = static_cast<s32>(i);
            }
        }
    }

    if (lpFreeVoice != 0)
        return lpFreeVoice;
    if (liCandidate >= 0)
    {
        CGS_ASSERT_AT(liCandidate < 4, "liCandidate < E_POLYPHONY", CGS_ARTIST_BRNPRESENTATIONEFFECT_FILE, 534);
        maVoices[liCandidate].mVoice.Release();
        return &maVoices[liCandidate];
    }
    return 0;
}


// ---------------------------------------------------------------------------
// PresentationEffect::Detach  @ 0x826F77D0   (vtable 0x820B5F10 slot +0x20)
//
// BASE POINTER: this == primary + 4 (the IResourceRequester sub-object). Three
// independent tells:
//   * slot 0 of the table this body lives in (0x820B5F10) is
//     PresentationEffect::`vector deleting destructor'`adjustor{4}' @0x826E7728;
//   * 0x826F788C `addic. r11, r27, -4` -- the body itself materialises the primary;
//   * 0x826F785C `lwz r11, 0x28(r27)` == primary +0x2C == mpLogicModule, exactly the
//     committed BrnEffectObject model.
//
//   826F77E0  bl 0x826EBF88             ; BrnEffectObject::Detach, r3 passed through
//   826F77E4  clrlwi/bne ; 826F77F0 li r3,0  -> return false
//   826F77FC  addi r31, r27, 0x88       ; cursor = &maVoices[0].mVoice.meUpdateStage
//   826F7800  li   r30, 4               ; four iterations
//   826F7850  addi r31, r31, 0x80       ; stride 0x80 == sizeof(AgingVoice)
//   the loop body is CgsSound::Logic::VoiceWrapper::Stop() @0x826DC570 INLINED:
//       lwz 0(cursor)      meUpdateStage      (VoiceWrapper +0x48)
//       stb 0, 4(cursor)   mbPlay = false     (VoiceWrapper +0x4C)
//       if (stage == 6 && mVoiceObject.mVoiceHandle != 0)
//            Voice::Stop() @0x826C5148 ; meUpdateStage = 7
//       else if (stage < 6)
//            VoiceWrapper::Release() @0x826C5270
//   826F785C  lwz r11, 0x28(r27) / lwz r31, 0x296C(r11)
//   826F786C  assert "lpStreamingStateMan"   (BrnPresentationEffect.cpp:234)
//   826F788C  addic./addi/bne/mr        ; the null-preserving (IStreamUser*)this adjust
//   826F78B0  lfs f0, [0x82003F40] = 0.25f   ; the stop request's fade-out
//   826F78C4  bl 0x826835D8             ; StreamingStateManager::PostStreamRequest
//   826F78C8  li r3, 1
//
// module+0x296C is GetEnvironment().GetStateManager(6) -- the same expression this TU's
// Play() and SpeechEffect::Attach already write. (CreateStateManagers @0x826AFF18 does
// `addi r26, r29, 0x2950` before Environment::AddStateManager, so the Environment
// sub-object is module+0x2950, and the committed CgsEnvironment.h puts
// mapStateManagers[0] at Environment+0x04: 0x2950 + 0x1C == 0x296C.)
//
// ⚠️ NOTE THE ASSERT IS NOT A GUARD. The console asserts the manager and then posts
// UNCONDITIONALLY. The sibling SpeechEffect::Detach in this tree replaces that with a
// silent `if (mpStreamingManager)`, which is an invented arm -- deliberately not
// copied here.
//
// [FLAG] KF_STREAM_STOP_FADE_OUT: the NAME is ours. .rdata 0x82003F40 == 0.25f carries no
// symbol and the DWARF has no constant for it; the value and the address are the console's.
// [FLAG] The state-manager slot is written as the literal 6, matching this TU's existing
// Play()/Attach() sites; no enumerator name for the streaming slot was recovered.
// ---------------------------------------------------------------------------
bool PresentationEffect::Detach()
{
    static const f32 KF_STREAM_STOP_FADE_OUT = 0.25f;   // .rdata 0x82003F40

    // 826F77E0 / 826F77EC / 826F77F0
    if (!BrnEffectObject::Detach())
        return false;

    // 826F77FC..826F7858 -- VoiceWrapper::Stop() @0x826DC570 inlined over maVoices[4].
    for (s32 liVoice = 0; liVoice < 4; ++liVoice)
        maVoices[liVoice].mVoice.Stop();

    // 826F785C / 826F7860
    // DWARF BrnPresentationEffect.cpp:232 lpStreamingStateMan (no lpModule local); the module is read through
    // GetLogicModule().
    Streaming::StreamingStateManager* lpStreamingStateMan =
        static_cast<Streaming::StreamingStateManager*>(
            GetLogicModule()->GetEnvironment().GetStateManager(6));
    // 826F786C..826F7888 -- the console's own expression string; NO guard follows it.
    CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_PRESENTATIONEFFECT_CPP_FILE, 234);

    // 826F788C..826F78C4
    lpStreamingStateMan->PostStreamRequest(
        Streaming::StreamStopRequest(this, KF_STREAM_STOP_FADE_OUT));

    return true;                                        // 826F78C8  li r3, 1
}

// ---------------------------------------------------------------------------
// CalculateDataOffsets  @ 0x82687DC0  (DWARF cpp:800; `using namespace AttribSys::Enums` at :802)
//
// Per PresentationAction, the first (mau8DataOffsets, 0xFF = none) and last (mau8DataEnds) index of
// that action in the list; the aging-voice code walks [offset, end] to find an action's entries.
// Asserts at :814 / :819 (li r5, 0x32E / 0x333); the PS3 body (0x828B64) agrees statement for
// statement.
// ---------------------------------------------------------------------------
void PresentationEffect::CalculateDataOffsets(const Attrib::Gen::presentationactionlist& lActionList)
{
    using namespace AttribSys::Enums;

    for (s32 liAction = 0; liAction < PresentationAction::KI_NUM_ENUMS; ++liAction)
    {
        mau8DataOffsets[liAction] = 0xFF;
        mau8DataEnds[liAction] = 0;
    }

    const u16 lu16NumActions = lActionList.NumOfActions();
    CGS_ASSERT_AT(lu16NumActions < 0xFF, "lu16NumActions < 0xFF", BRN_PRESENTATIONEFFECT_CPP_FILE, 814);
    for (s32 liIndex = 0; liIndex < lu16NumActions; ++liIndex)
    {
        const PresentationAction::PresentationAction leAction = lActionList.Actions(liIndex);
        CGS_ASSERT_AT(leAction < PresentationAction::KI_NUM_ENUMS,
                      "leAction < PresentationAction::KI_NUM_ENUMS", BRN_PRESENTATIONEFFECT_CPP_FILE, 819);
        if (mau8DataOffsets[leAction] == 0xFF)
            mau8DataOffsets[leAction] = static_cast<u8>(liIndex);
        mau8DataEnds[leAction] = static_cast<u8>(liIndex);
    }
}

} // namespace Logic
} // namespace BrnSound

#undef BRN_PRESENTATIONEFFECT_CPP_FILE
