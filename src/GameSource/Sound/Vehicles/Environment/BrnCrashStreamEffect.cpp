#include "GameSource/Sound/Vehicles/Environment/BrnCrashStreamEffect.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include "SDKs/EATech/include/Nicotine/IDynamicMixer.hpp"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/Sound/BrnMixerData.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModule.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_CRASHSTREAMEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Environment/BrnCrashStreamEffect.cpp"

// =============================================================================
// BrnSound::Vehicles::Environment::CrashStreamEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Recon'd function set:
//   CrashStreamEffect()            @ 0x826B9CB8  (MSVC inlined full-object ctor)
//   CreateObject(u32)              @ 0x826B9E50  (the RTTI factory hook)
//   GetContentSpecToPlay(bool)     @ 0x8269B908
//   `vector deleting destructor'   @ 0x826D0E98  (-> ~CrashStreamEffect anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Environment
{

// The two stream voice specs a take plays through: show time uses the music spec, a
// crash its own crash-stream spec.
static const CgsSound::Playback::Name K_MusicVoiceSpecName("MusicVoiceSpec");
static const CgsSound::Playback::Name K_CrashStreamVoiceSpecName("CrashStreamVoiceSpec");

// ---------------------------------------------------------------------------
// ARTIST 0x82F2F7C8: {0x10060, "CrashStreamEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> CrashStreamEffect::sTypeInfo(
    0x10060, "CrashStreamEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &CrashStreamEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* CrashStreamEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* CrashStreamEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* CrashStreamEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// CrashStreamEffect::CrashStreamEffect()  @ 0x826B9CB8
//
// MSVC's INLINED full-object constructor: it inlines the base member zero-inits and
// installs THREE leaf vptrs directly (this+0 primary + this+4 IResourceRequester
// sub-object == the committed BrnEffectObject dual base; this+0x38 == the IStreamUser
// interface sub-object). In reconstructed C++ those three vptr installs + the base
// member zero-inits are produced structurally by the two base sub-objects' own default
// constructors (BrnEffectObject BY NAME + IStreamUser BY NAME). The only attested leaf
// effect modelled by name is mePrepareState = E_PREPARE_STATE_CONSTRUCT_VOICE.
//
// The leaf zero words and the -1 are mParams' default construction; the two data points
// start false and the submix voice starts empty.
// ---------------------------------------------------------------------------
CrashStreamEffect::CrashStreamEffect()
    : BrnEffectObject()                         // primary vptr @+0 + IResourceRequester vptr @+4, base zero-init (BY NAME)
    , BrnSound::Logic::Streaming::IStreamUser() // IStreamUser interface vptr @+0x38 (BY NAME)
    , mParams()
    , mbShowTime(false)
    , mbIsCrashing(false)
    , mSubmix()
    , mePrepareState(E_PREPARE_STATE_CONSTRUCT_VOICE)
{
}

s32 CrashStreamEffect::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 0 : -1;
}

void CrashStreamEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x826862B0: no null test; a switch whose default asserts.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_CRASHSTREAMEFFECT_CPP_FILE, 114);
        break;
    }
}

// ---------------------------------------------------------------------------
// CrashStreamEffect::Prepare
//
// First call: latch the state and logic module (the base Prepare, inlined on the
// console) and construct the submix voice. Every call until the voice reports ready
// returns false with the state parked on CONNECT_VOICE. The show-time data point is then
// pushed false. A call in any later state only asserts and reports ready.
// ---------------------------------------------------------------------------
bool CrashStreamEffect::Prepare(CgsSound::Logic::State* lpState)
{
    switch (mePrepareState)
    {
    case E_PREPARE_STATE_CONSTRUCT_VOICE:
        mePrepareState = E_PREPARE_STATE_CONSTRUCT_VOICE;
        CgsSound::Logic::EffectBase::Prepare(lpState);
        mSubmix.Construct(GetLogicModule(),
                          static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                          static_cast<u32>(CgsSound::Playback::Name("SubmixVoiceSpec").GetValue()));
        // fall through
    case E_PREPARE_STATE_CONNECT_VOICE:
        mePrepareState = E_PREPARE_STATE_CONNECT_VOICE;
        if (!mSubmix.IsReady())
            return false;
        break;
    default:
        // ARTIST 0x826E6164 (streamed assert, DWARF lStrStream :165): the state is streamed between the two literals.
        CGS_FAIL_STREAM_AT("Unexpected state " << mePrepareState << "in Prepare.\n", BRN_CRASHSTREAMEFFECT_CPP_FILE, 165);
        break;
    }

    mbShowTime = false;
    return true;
}

// ---------------------------------------------------------------------------
// CrashStreamEffect::UpdateParams
//
// 1. Once the submix voice is ready, connect its Send01 to the global collision submix.
// 2. Show time is "the current game mode is offline or online show time"; its rising
//    and falling edges switch the show-time dynamic-mixer snapshot on and off.
// 3. The player's fatal-crash flag is sampled into mbIsCrashing.
// 4. On any edge of either flag the running stream is stopped at once and, while either
//    flag is set, a new take is requested: a show-time take through MusicVoiceSpec or a
//    crash take through CrashStreamVoiceSpec, sent into the effect's own submix.
// ---------------------------------------------------------------------------
void CrashStreamEffect::UpdateParams(f32 lf32TimeStep)
{
    using namespace BrnGameState::GameStateModuleIO;

    if (mePrepareState < E_PREPARE_STATE_DONE)
    {
        CGS_ASSERT_AT(E_PREPARE_STATE_CONNECT_VOICE == mePrepareState,
                   "E_PREPARE_STATE_CONNECT_VOICE == mePrepareState", BRN_CRASHSTREAMEFFECT_CPP_FILE, 200);
        const BrnSound::Logic::GlobalStateManager* lpMgr =
            static_cast<BrnSound::Logic::GlobalStateManager*>(
                GetBrnLogicModule()->GetEnvironment().GetStateManager(0));
        CGS_ASSERT_AT(lpMgr != 0, "lpMgr", BRN_CRASHSTREAMEFFECT_CPP_FILE, 206);
        mSubmix.Connect(static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue()),
                        static_cast<u32>(lpMgr->GetSubmixVoice(
                            BrnSound::Logic::GlobalStateManager::E_SUBMIX_VOICE_COLLISION)
                                             .GetIdent()));
        mePrepareState = E_PREPARE_STATE_DONE;
    }

    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGmi =
        GetBrnLogicModule()->GetBrnInputStructure()->GetGameModeInterface();
    EGameModeType leGameMode = lpGmi ? static_cast<EGameModeType>(lpGmi->GetCurrentState()->GetGameModeType()) : E_MODE_NONE;
    mbShowTime = (leGameMode == E_MODE_ONLINE_SHOWTIME || leGameMode == E_MODE_OFFLINE_SHOWTIME);

    if (mbShowTime.HasChangedTo(true))
        GetBrnLogicModule()->GetEnvironment().GetDynamicMixer().SetSnapshot(
            BrnSound::E_SNAPSHOT_TYPE_SHOW_TIME, true);
    else if (mbShowTime.HasChangedTo(false))
        GetBrnLogicModule()->GetEnvironment().GetDynamicMixer().SetSnapshot(
            BrnSound::E_SNAPSHOT_TYPE_SHOW_TIME, false);

    mbIsCrashing = GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarFatalyCrashing();

    if (!mbIsCrashing.HasChanged() && !mbShowTime.HasChanged())
        return;

    BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMgr =
        static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
            GetBrnLogicModule()->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMgr != 0, "lpStreamingStateMgr", BRN_CRASHSTREAMEFFECT_CPP_FILE, 242);
    BrnSound::Logic::Streaming::StreamStopRequest lStopRequest(this, 0.0f);
    lpStreamingStateMgr->PostStreamRequest(lStopRequest);

    if (!mbIsCrashing.GetCurrent() && !mbShowTime.GetCurrent())
        return;

    if (mbShowTime.GetCurrent())
        mParams.mVoiceSpecName = static_cast<u32>(K_MusicVoiceSpecName.GetValue());
    else
        mParams.mVoiceSpecName = static_cast<u32>(K_CrashStreamVoiceSpecName.GetValue());
    mParams.miSendIndex = 0;
    mParams.mpLogicModule = mpLogicModule;
    mParams.mFactoryName = static_cast<u32>(
        CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
    mParams.mSlotName = static_cast<u32>(
        CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
    mParams.mContentSpecName = static_cast<u32>(GetContentSpecToPlay(mbShowTime.GetCurrent()).GetValue());
    mParams.mSendName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));
    mParams.mSubMixVoiceID = static_cast<u32>(mSubmix.GetIdent());
    BrnSound::Logic::Streaming::StreamRequest lRequest(this, 1, 0.1f);  // 0x820ABB14
    lpStreamingStateMgr->PostStreamRequest(lRequest);
}

// ---------------------------------------------------------------------------
// CrashStreamEffect::Detach
//
// After the base detach succeeds, a stop request with a 0.25 s fade-out is posted
// unconditionally (the null manager asserts, it does not skip).
// ---------------------------------------------------------------------------
bool CrashStreamEffect::Detach()
{
    if (!BrnEffectObject::Detach())
        return false;

    BrnSound::Logic::Streaming::StreamingStateManager* lpStreamingStateMan =
        static_cast<BrnSound::Logic::Streaming::StreamingStateManager*>(
            static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)
                ->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_CRASHSTREAMEFFECT_CPP_FILE, 297);
    lpStreamingStateMan->PostStreamRequest(
        BrnSound::Logic::Streaming::StreamStopRequest(this, 0.25f));
    return true;
}

const CgsSound::Logic::VoiceWrapper::CreateParams&
CrashStreamEffect::GetCreateParams() const
{
    return mParams;
}

// ---------------------------------------------------------------------------
// CrashStreamEffect::UpdateVoiceParams
//
// Branches on the voice spec the stream voice was created with. Both specs clear
// PauseControl (parameter 1). A show-time take (MusicVoiceSpec) sends the stream gain
// scaled by mixer output 3. A crash take (CrashStreamVoiceSpec) sends the stream gain
// unscaled and drives its gain array: Gain0 / Gain1 (parameters 2, 3) from mixer
// output 0 and Gain2 / Gain3 (parameters 4, 5) from mixer output 1.
// ---------------------------------------------------------------------------
void CrashStreamEffect::UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& arVoice,
                                           f32 lfStreamGain, f32 /*lfElapsedTime*/)
{
    // ARTIST 0x826B9EB0 reads the generated name arrays: MusicVoiceSpec's parameters 0x83008430 and sends 0x83006064,
    // CrashStreamVoiceSpec's parameters 0x82FFBEA0 and send 0x830080BC.
    if (K_MusicVoiceSpecName.GetValue() == arVoice.GetCreateParams().mVoiceSpecName)
    {
        using namespace BrnSound::ParameterIndexes::MusicVoiceSpec;
        arVoice.SetParameter(PauseControl, 0.0f, gaMusicVoiceSpecParameterNames[PauseControl]);
        arVoice.SetGain(0, GetRWACMixerOutputValue(E_MIXER_SHOWTIME_STREAM_IMPACT_VOLUME, Nicotine::DMixIO::DMX_VOL) * lfStreamGain,
                        BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames[0]);
    }
    else
    {
        using namespace BrnSound::ParameterIndexes::CrashStreamVoiceSpec;
        arVoice.SetParameter(1, 0.0f, gaCrashStreamVoiceSpecParameterNames[1]);   // PauseControl
        arVoice.SetGain(0, lfStreamGain, BrnSound::SendIndexes::CrashStreamVoiceSpec::gaCrashStreamVoiceSpecSendNames[0]);

        // DWARF BrnCrashStreamEffect.cpp:358 / :359 / :364 / :365.
        ECrashStreamOutputParameters leRealTimeSlider   = E_MIXER_CRASH_STREAM_REALTIME_VOLUME;
        ECrashStreamOutputParameters leImpactTimeSlider = E_MIXER_CRASH_STREAM_IMPACT_VOLUME;
        f32 lfVolumeNormalTime = GetRWACMixerOutputValue(leRealTimeSlider, Nicotine::DMixIO::DMX_VOL);
        f32 lfVolumeImpactTime = GetRWACMixerOutputValue(leImpactTimeSlider, Nicotine::DMixIO::DMX_VOL);

        arVoice.SetParameter(2, lfVolumeImpactTime, gaCrashStreamVoiceSpecParameterNames[2]);   // Gain0
        arVoice.SetParameter(3, lfVolumeImpactTime, gaCrashStreamVoiceSpecParameterNames[3]);   // Gain1
        arVoice.SetParameter(4, lfVolumeNormalTime, gaCrashStreamVoiceSpecParameterNames[4]);   // Gain2
        arVoice.SetParameter(5, lfVolumeNormalTime, gaCrashStreamVoiceSpecParameterNames[5]);   // Gain3
    }
}

// ---------------------------------------------------------------------------
// CrashStreamEffect::CreateObject(u32)  @ 0x826B9E50   (the RTTI factory hook)
// Allocates a 132-byte (0x84) block via CgsSound::MemBase::operator new(size, tag,
// flavour) tagged "CrashStreamEffect", placement-constructs a CrashStreamEffect, and
// returns the EffectObject base pointer (+4). The incoming u32 only selects the
// operator-new flavour (0/1). DWARF (BrnCrashStreamEffect.h:62): EffectObject*
// CreateObject(uint32_t).
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectObject* CrashStreamEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) CrashStreamEffect();
    else
        return new (sTypeInfo.typeName, true) CrashStreamEffect();
}

// ---------------------------------------------------------------------------
// CrashStreamEffect::GetContentSpecToPlay(bool bShowTime) const  @ 0x8269B908
//
// Formats a rotating content-spec name ("ShowTime00".. modulo 4, or "Crash00".. modulo
// 15) from a per-variant static counter and returns the interned Name for it. The two
// counters are function-local statics, each a u16 that post-increments every call so
// successive calls cycle through the take indices.
//
// The modulo is `suSampleSelector % KU_COLLECTION_SIZE` on the promoted (signed) int, DWARF cpp:394-402 (the
// 0x88888889 constant is the signed division-by-15 reciprocal). ARTIST emits the Crash arm first (`bne` to the
// ShowTime arm), which the negated condition reproduces; the comparator does not check the two counters'
// .bss order (ARTIST: ShowTime 0x8300C6C4, Crash 0x8300C6C8).
// ---------------------------------------------------------------------------
const CgsSound::Playback::Name CrashStreamEffect::GetContentSpecToPlay(bool lbShowTime) const
{
    char lacContentName[32];   // DWARF cpp:390

    if (!lbShowTime)
    {
        static u16 suSampleSelector;                  // DWARF cpp:394 (word_8300C6C8)
        const u16 KU_COLLECTION_SIZE = 15;            // :395
        CgsCore::SPrintf(lacContentName, 32, "Crash%02u", suSampleSelector++ % KU_COLLECTION_SIZE);
    }
    else
    {
        static u16 suSampleSelector;                  // DWARF cpp:401 (word_8300C6C4)
        const u16 KU_COLLECTION_SIZE = 4;             // :402
        CgsCore::SPrintf(lacContentName, 32, "ShowTime%02u", suSampleSelector++ % KU_COLLECTION_SIZE);
    }

    CgsSound::Playback::Name lName(CgsSound::Playback::Name::MakeHash(lacContentName));   // :407
    return lName;
}

// ---------------------------------------------------------------------------
// ~CrashStreamEffect  @ 0x826D0E98  (anchor for the X360 `vector deleting destructor').
// All observable member teardown lives in the committed BrnEffectObject / IStreamUser
// base chains + the mSubmix member destructor (the voice release), so this anchor body is
// empty; the host toolchain re-synthesises the vector deleting destructor + operator
// delete from this class's MI base list + virtual destructor. The (a2 & 1) allocator-
// free tail is left to the host toolchain (off_82FFB954 not homed here).
// ---------------------------------------------------------------------------
// (~CrashStreamEffect is implicit: see the header.)

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound
