#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h"   // EaTraxHelper::SetGlobalDataKey
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\""../Sound/Module/LogicModule/BrnSoundLogicModule.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (attached-buffer guard)
#include <cstdlib>   // std::getenv (the [music] GUI-33 witness)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // CgsDev::Log / Message filter
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // the "Resource Registrar" monitor (Prepare case 0)
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModuleIo.h"  // Io::LogicPreUpdateOutputBuffer (PreUpdate; phase C1)
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/Global/BrnFxEffect.h"     // FxMessage_StuntSmash and its siblings (message 4)
#include "GameSource/Sound/Global/BrnMusicEffect.h"  // MusicEffect::EJunkyardAmbience (message 40)
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // GuiEventGetLanguage, GuiEventLoadingScreenState
#include "GameSource/Gui/BrnGuiShared.h"             // KPC_MENU_MUSIC_STREAM_NAME
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioEventIntros.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioVoiceOver.h"
#include "GameSource/Gui/Events/BrnGuiEventNetworkCreateGame.h"
#include "GameSource/AttribSys/Enums/OnlineVoiceOver.h"
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"   // EChallengeEventType
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameSource/GameState/BrnGameEvents.h"   // GameStateModuleIO::VehicleImpactEvent (game event 31)
#include "GameSource/GameState/BrnGameActions.h"  // GameStateModuleIO::RoadRagePlayerDamageAction
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)
#define CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Module/LogicModule/BrnSoundLogicModule.cpp"
// BrnSound::Module::SoundLogicModule -- accessor bodies recovered from
// BURNOUT_X360_ARTIST.XEX. See BrnSoundLogicModule.h for the layout/slice notes.

// DWARF BrnSoundLogicModule.cpp:84 `extern int32_t gDebugAIDriverPlayer` (global namespace). ARTIST .bss 0x82FFB81C: zero
// unless a debug session hands the player's car to the AI driver; ClutchControl::ShouldBeginBoostAttack reads it.
s32 gDebugAIDriverPlayer = 0;

namespace BrnSound
{
namespace Module
{

// DWARF BrnSoundLogicModule.cpp:120 `extern VecFloat KVF_CAR_MIC_OFFSET`. ARTIST .bss 0x830060B0, filled by the CRT thunk
// 0x82C61BA8 from the float 2.5 at 0x82005548 (vspltw, stvx128).
rw::math::vpu::VecFloat KVF_CAR_MIC_OFFSET = rw::math::vpu::VecFloat(2.5f);

// DWARF BrnSoundLogicModule.cpp `const ModuleParams K_MODULE_PARAMS`: 16 voice proxies, content proxies and state managers. ARTIST
// 0x820AA480, handed to the engine base's Prepare (0x82703D2C).
const CgsSound::Logic::ModuleParams K_MODULE_PARAMS = { 16, 16, 16 };

// DWARF BrnSoundLogicModule.cpp:108: the collection key of BurnoutGlobalData.bin (ARTIST 0x82F2C9FC -> "292859").
static const char* KPC_GLOBAL_DATA_KEY = "292859";   // DWARF BrnSoundLogicModule.cpp:108: internal linkage

// ARTIST 0x826978D0. The registrar calls this through the requester vtable.
void SoundLogicModule::ResourcesAreReady()
{
    CGS_ASSERT_AT(meBrnPrepareStage == E_PREPSTAGE_BRIDGE,
                  "mePrepareStage == E_PREPARESTAGE_LOADING_GLOBAL_DATA", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 953);
    meBrnPrepareStage = E_PREPSTAGE_STATEMANAGERS;
    mBurnoutGlobalData.ChangeWithDefault(Attrib::StringToKey(KPC_GLOBAL_DATA_KEY));
}

// X360 0x826AFF88. Search the per-frame trigger-action table for the entry whose
// EntityId and result-type both match, returning it (or null when absent).
//
// X360 STRUCTURE (0x826AFF88):
//   result = 0; index = 0;
//   base   = &maTriggerActions;           // r30 = this + 0x4CA0
//   do {
//       if (base->miCount == -1) <fire "Array used before Construct/Clear was called">
//       if (index >= base->miCount) break; // unsigned compare against the live count
//       if (base->Ge(index).mEntityId == leEntityId &&
//           base->Ge(index).meResultType == leType)
//           result = &base->Ge(index);
//       ++index;
//   } while (!result);
//   return result;
//
// maTriggerActions.Ge(index) is the committed Array<T,N>::Ge, which carries the
// per-access "Array used before Construct/Clear was called" + bounds asserts the
// X360 body inlines each iteration. EntityId has no operator==, so the identity
// word is compared by its packed value (muValue), matching the X360 raw-word load.
const BrnGameState::GameStateModuleIO::SoundTriggerAction*
SoundLogicModule::GetSoundTriggerAction(
    CgsSceneManager::EntityId leEntityId,
    BrnGameState::GameStateModuleIO::SoundTriggerAction::eType leType)
{
    const BrnGameState::GameStateModuleIO::SoundTriggerAction* lpResult = 0;
    u32 luIndex = 0;
    do
    {
        if (luIndex >= maTriggerActions.GetLength())
        {
            break;
        }
        if (static_cast<u32>(maTriggerActions.Ge(luIndex).mEntityId) == static_cast<u32>(leEntityId) &&
            maTriggerActions.Ge(luIndex).meResultType == leType)
        {
            lpResult = &maTriggerActions.Ge(luIndex);
        }
        ++luIndex;
    }
    while (!lpResult);
    return lpResult;
}

// X360 0x826838C0: `addi r3, r3, 0x588; blr`. Hand out the embedded resource
// registrar by reference (the IResourceRequester override).
BrnSound::Logic::ResourceRegistrar& SoundLogicModule::GetResourceRegistrar()
{
    return mResourceRegistrar;
}

// ---------------------------------------------------------------------------
// SoundLogicModule::GetUniqueId  @ 0x826838C8   (override of the engine's
// CgsSound::Logic::Module::GetUniqueId @0x827E1078)
//
//   mr    r8, r3
//   li    r9, -0x14                     ; 0xFFFFFFEC
//   lwz   r11, 0x5214(r8)               ; muBrnUniqueId  (NOT the base's +0x230)
// loop:
//   addi  r3, r11, 1                    ; candidate = cursor + 1
//   addi  r10, r3, -3                   ; candidate - 3
//   mr    r11, r3
//   subfc r10, r10, r9                  ; CA = (0xFFFFFFEC >= candidate-3) unsigned
//   subfe r10, r10, r10                 ; 0 when CA, -1 otherwise
//   clrlwi r10, r10, 31
//   bne   cr6, loop                     ; loop while candidate-3 > 0xFFFFFFEC
//   stw   r3, 0x5214(r8)
//
// i.e. hand out the next id, SKIPPING every candidate for which
// (u32)(candidate - 3) > 0xFFFFFFEC -- that is candidate in
// [0xFFFFFFF0 .. 0xFFFFFFFF] U {0, 1, 2}: the 19 RESERVED idents.  The reserve
// set is exactly the idents this module's own three fixed voices carry
// (mMasterVoice 1, mGlobalReverbVoice 2, mSubmixVoice -16 == 0xFFFFFFF0 ==
// Playback::KU_INIT_SND9_SUBMIX_IDENT, which Playback::Module::CreateVoice
// @0x826D7B00 tests by value), so no generated id can ever alias one of them.
// From a zero cursor the first id handed out is 3.
// ---------------------------------------------------------------------------
u32 SoundLogicModule::GetUniqueId()
{
    // DWARF h:414 IsVoiceIdReserved (header-inline) and no local in DWARF's hints: the member itself is the
    // loop variable (the XDK keeps it in registers and stores it once, ARTIST 0x826838F4). A local copy of the
    // cursor is strength-reduced into a second induction register and does not match (53.8).
    do
    {
        ++muBrnUniqueId;
    }
    while (IsVoiceIdReserved(muBrnUniqueId));

    return muBrnUniqueId;
}

// Native Construct826C9330: initialize the engine, broker and replay channel,
// then the actual module words, random stream, queues and global collection key.
void SoundLogicModule::Construct()
{
    // ARTIST826C9330, reached through SoundLogicModule's real vtable slot zero.
    CgsSound::Logic::Module::Construct();
    mResourceRegistrar.Construct();
    mSoundSerialiser.Construct();
    meBrnPrepareStage = E_PREPSTAGE_PERFMON;
    meBrnReleaseStage = E_BRN_RELEASE_START;
    mpBrnAllocator = 0;
    mpBrnLogicInputBuffer = 0;
    muBrnUniqueId = 3;
    mpBrnLogicOutputBuffer = 0;
    maTriggerActions.Construct();
    mRandomGenerator.Construct();
    mRandomGenerator.SetSeed(static_cast<u32>(CgsSystem::GetSystemTimerBaseTime()));
    mPreUpdateOutput.Construct();

    Io::EaTraxHelper::SetGlobalDataKey(Attrib::StringToKey(KPC_GLOBAL_DATA_KEY));
    miCommandStreamUsage = 0;
    mFreedStreamBufferIds.Clear();
    mbSeenAnyRivals = false;
    mbHoldingVolumes = false;
    mfHoldTimer = 0.0f;
    mbIsNewModule = true;
}

// X360 0x82703C18 (vtable+0x58). The REAL resumable stage machine (phase B5), console
// switch-for-switch:
//   pre-switch: capture the logic allocator (a1[19777]); assert both buffers (cpp:200/:201);
//     AttachBuffers (the ENGINE virtual, vtbl+0x50).
//   case 0: miResourceRegistrarMonitor = AddMonitor("Resource Registrar", page 14, 2.0) ->
//   case 1: the ENGINE base CgsSound::Logic::Module::Prepare(alloc, in, out, &the 0x820AA480
//     rodata ModuleParams {16,16,16} == the DWARF-declared ModuleParams::DEFAULT); on true
//     advance to 2 (+ the console's progress word = 1); either way DetachBuffers + return
//     false (one chunk per call).
//   case 2: first entry constructs the 3 Voices (Submix ident -16 / Master 1 / GlobalReverb
//     2 against the GenericRwacFactory name + their VoiceSpec names) and returns false; the
//     re-entry Connects Submix+Reverb to "Send01" and LoadAssets BurnoutGlobalData, then
//     falls into
//   case 3: bridge resources under the output write lock and return false.
//     ResourcesAreReady advances to case 4 when BurnoutGlobalData is ready.
//   case 4: CreateStateManagers ->
//   case 5: LockForWrite(out); PrepareStateManagersOnBoot(4) -- not ready -> ResourceBridging
//     + unlock + detach + false (retry); ready -> unlock ->
//   case 6: DetachBuffers + return true.
//
bool SoundLogicModule::Prepare(rw::IResourceAllocator* apAllocator,
                               CgsModule::IOBuffer* apInputBuffer,
                               CgsModule::IOBuffer* apOutputBuffer)
{
    mpBrnAllocator = apAllocator;   // X360 a1[19777] = a2

    CGS_ASSERT_AT(apInputBuffer, "lpInputBuffer", CGS_ARTIST_FILE, 200);
    CGS_ASSERT_AT(apOutputBuffer, "lpOutputBuffer", CGS_ARTIST_FILE, 201);

    // The ENGINE AttachBuffers (X360 vtbl+0x50). ARTIST stores nothing else here: the
    // Brn-side buffer pointers are not written by Prepare.
    AttachBuffers(apInputBuffer, apOutputBuffer);

    // ARTIST 0x82703CAC..0x82703F14: no result local. Each stage that is not finished
    // `break`s to the shared DetachBuffers + `return false`; DONE detaches and returns true
    // in its own arm (0x82703EB4).
    switch (meBrnPrepareStage)
    {
    case E_PREPSTAGE_PERFMON:
        // X360 case 0 (a1[19826]): 5-arg AddMonitor, page 14, budget 2.0, libperf-tagged.
        miResourceRegistrarMonitor = CgsDev::PerfMonCpu::AddMonitor(
            "Resource Registrar", static_cast<CgsDev::PerfMonCpuPage>(14), false, 2.0f, true);
        // fall through
    case E_PREPSTAGE_BASE:
        meBrnPrepareStage = E_PREPSTAGE_BASE;
        // The ENGINE base's resumable Prepare (base + environment + proxies stages).
        if (CgsSound::Logic::Module::Prepare(apAllocator, apInputBuffer, apOutputBuffer,
                                             K_MODULE_PARAMS))
        {
            meBrnPrepareStage = E_PREPSTAGE_VOICES;
            meBrnReleaseStage = E_BRN_RELEASE_SELF;
        }
        break;   // one chunk per call
    case E_PREPSTAGE_VOICES:
        meBrnPrepareStage = E_PREPSTAGE_VOICES;
        if (!mMasterVoice.IsCreated())
        {
            // ARTIST re-reads GenericRwacFactory::SK_NAME for each call (0x82703D9C /
            // 0x82703DB8 / 0x82703DDC) after hashing that call's spec name. DWARF
            // (_compile/BrnSoundUnity.cpp) lists the spec-name locals lVoiceSpecName (cpp:249)
            // and lGlobalReverbSpecName (cpp:254) in this block.
            CgsSound::Playback::Name lVoiceSpecName("SubmixVoiceSpec");
            mSubmixVoice.Construct(
                this, CgsSound::Playback::KU_INIT_SND9_SUBMIX_IDENT,
                static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                static_cast<u32>(lVoiceSpecName.GetValue()));
            lVoiceSpecName = CgsSound::Playback::Name("MasterVoiceSpec");
            mMasterVoice.Construct(
                this, 1,
                static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                static_cast<u32>(lVoiceSpecName.GetValue()));
            CgsSound::Playback::Name lGlobalReverbSpecName("GlobalReverbVoiceSpec");
            mGlobalReverbVoice.Construct(
                this, 2,
                static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                static_cast<u32>(lGlobalReverbSpecName.GetValue()));
            break; // console returns after the construct pass and re-enters stage 2.
        }
        // ARTIST hashes "Send01" once per Connect (0x82703DFC / 0x82703E14): a Name temporary
        // per call (DWARF lists the inlined Name::Name / GetValue in this function).
        mSubmixVoice.Connect(static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue()), 1);
        mGlobalReverbVoice.Connect(static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue()), 1);
        meBrnReleaseStage = E_BRN_RELEASE_MASTER_VOICE;
        LoadAsset("Sound\\BurnoutGlobalData.bin", "BurnoutGlobalData",
                  BrnSound::Logic::ResourceRegistrar::E_ATTRIBSYS);
        // fall through
    case E_PREPSTAGE_BRIDGE:
        meBrnPrepareStage = E_PREPSTAGE_BRIDGE;
        // X360 case 3: ResourceBridging under the output write lock.
        apOutputBuffer->LockForWrite();
        ResourceBridging();
        apOutputBuffer->UnlockForWrite();
        break;   // ResourcesAreReady advances the stage.
    case E_PREPSTAGE_STATEMANAGERS:
        meBrnPrepareStage = E_PREPSTAGE_STATEMANAGERS;
        // X360 case 4: create the 9 managers + register them into the ENGINE base's
        // Environment.
        CreateStateManagers();
        // fall through
    case E_PREPSTAGE_BOOTPREPARE:
        meBrnPrepareStage = E_PREPSTAGE_BOOTPREPARE;
        // X360 case 5, under the output write lock; a not-ready manager bridges +
        // retries next tick (stage stays here).
        apOutputBuffer->LockForWrite();
        if (!PrepareStateManagersOnBoot(4))
        {
            ResourceBridging();
            apOutputBuffer->UnlockForWrite();
            break;
        }
        apOutputBuffer->UnlockForWrite();
        // fall through
    case E_PREPSTAGE_DONE:
        meBrnPrepareStage = E_PREPSTAGE_DONE;
        DetachBuffers();
        return true;
    default:
        CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 348);   // li r5,0x15C
    }

    // Console: every unfinished exit detaches the per-call buffers (vtbl+0x54).
    DetachBuffers();
    return false;
}

// ARTIST 0x826C97B0. Preserve the base release retry and both stage words.
bool SoundLogicModule::Release()
{
    switch (meBrnReleaseStage)
    {
    // The staged-release idiom of the module Release bodies (PropEntityModule:: Release): an empty
    // START arm falling into the next, a failed base `break`ing out of the switch to the one `return
    // false`. ARTIST 0x826C97D4 tests START and SELF apart (`cmplwi 1; blt; beq`) and gives the
    // failed base its own `li r3,0` + epilogue (0x826C9830).
    case E_BRN_RELEASE_START:
    {
    }
    case E_BRN_RELEASE_SELF:
        meBrnReleaseStage = E_BRN_RELEASE_SELF;
        if (!CgsSound::Logic::Module::Release())
            break;
        meBrnPrepareStage = E_PREPSTAGE_BASE;
        // fall through
    case E_BRN_RELEASE_DONE:
        meBrnReleaseStage = E_BRN_RELEASE_DONE;
        meBrnPrepareStage = E_PREPSTAGE_PERFMON;
        return true;
    default:
        CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 450);   // li r5,0x1C2
    }
    return false;
}

// ARTIST 0x82697850. The serialiser Destruct call (0x82697870) folds to the shared blr 0x8284CB38.
void SoundLogicModule::Destruct()
{
    CgsModule::ModuleSingleBuffered::Destruct();
    mSoundSerialiser.Destruct();
    maTriggerActions.Clear();
    miCommandStreamUsage = 0;
}

// ARTIST 0x82703F18. Pending requests are bridged on the retry path.
bool SoundLogicModule::PrepareOnEnteringGameplay(rw::IResourceAllocator* apAllocator,
                                                  CgsModule::IOBuffer* apInputBuffer,
                                                  CgsModule::IOBuffer* apOutputBuffer)
{
    mpBrnAllocator = apAllocator;
    CGS_ASSERT_AT(apInputBuffer, "lpInputBuffer", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 380);
    CGS_ASSERT_AT(apOutputBuffer, "lpOutputBuffer", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 381);
    AttachBuffers(apInputBuffer, apOutputBuffer);
    apOutputBuffer->LockForWrite();
    const bool lbPrepared = PrepareStateManagersOnEnteringGameplay(4);
    if (!lbPrepared)
        ResourceBridging();
    apOutputBuffer->UnlockForWrite();
    DetachBuffers();
    return lbPrepared;
}

// X360 0x82702E80. Bridge the broker's per-frame resource traffic:
//   ResourceRegistrar::Update(this+21016);                                    // <- real, runs now
//   VariableEventQueue<4096,16>::Append(*(this+19608)+2068, this+74952);      // <- grow-in
//   VariableEventQueue<2048,16>::Append(*(this+19608)+4,    this+72888);      // <- grow-in
// MINIMAL-THEN-GROW: the registrar Update is REAL (drains the request queues, resolves requested
// resources to handles, promotes queued->requested, GCs unreferenced files). On the freshly-
// Construct'd empty registrar at boot it is a safe no-op (empty queues/pools), but this is what
// actually exercises the reconstructed broker Update path at runtime.
//
// DWARF (BrnSoundUnity CU) lists one call, VariableEventQueue<4096,16>::Append<4096>, and LogicOutputBuffer's two request
// interfaces are public members (DWARF BrnSoundLogicModuleIo.h:81 / :82): ARTIST reads them straight off
// mpBrnLogicOutputBuffer (0x82702EA4 `addi r3,r11,0x814`, 0x82702EB8 `addi r3,r11,4`), with no null assert and no
// lock-asserting accessor call. The accessors of the output buffer are not used here.
void SoundLogicModule::ResourceBridging()
{
    mResourceRegistrar.Update();
    mpBrnLogicOutputBuffer->mResourceRequestInterface.mRequestQueue.Append(
        mResourceRegistrar.GetResourceRequestInterface().mRequestQueue);
    mpBrnLogicOutputBuffer->mAttribSysRequestInterface.mRequestQueue.Append(
        mResourceRegistrar.GetAttribsysRequestInterface().mRequestQueue);
}

// ARTIST 0x826ED6C8 (DWARF BrnSoundLogicModule.cpp:1739; the cases in its order, which is also ARTIST's). Turns the GUI's
// events into the sound messages of BrnMessageData.h.
void SoundLogicModule::ProcessGuiEvents(
    const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue)
{
    typedef CgsSound::Io::MessageHeader MH;

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventType;

    liEventType = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent)
    {
        switch (liEventType)
        {
        case 469:   // GuiEvent100PerCentComplete
        {
            const BrnGui::GuiEvent100PerCentComplete* lpAudioEvent =
                reinterpret_cast<const BrnGui::GuiEvent100PerCentComplete*>(lpEvent);
            {
                CgsSound::Io::Message<bool> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_100PERCENT, 0, 0, 1, MH::E_EFFECT_TYPE_CONTROL);
                lMessage.mData = lpAudioEvent->mbEntered;
                PostMessage(lMessage);
            }
            {
                CgsGui::GuiEventPlayMusicOnMenuStream lPlayMusicOnMenuStream;
                if (lpAudioEvent->mbEntered)
                {
                    lPlayMusicOnMenuStream.mName = CgsSound::Playback::Name(BrnGui::KPC_MENU_MUSIC_STREAM_NAME);
                }
                else
                {
                    lPlayMusicOnMenuStream.mName = CgsSound::Playback::K_NULL_NAME;
                }
                lPlayMusicOnMenuStream.mbRewardsScreenCredits = true;
                lPlayMusicOnMenuStream.mbOverrideCustomSoundtracks = false;

                CgsSound::Io::Message<CgsGui::GuiEventPlayMusicOnMenuStream> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
                lMessage.mData = lPlayMusicOnMenuStream;
                PostMessage(lMessage);
            }
            break;
        }

        case 456:
        {
            const BrnGui::GuiAudioEvent* lpAudioEvent = static_cast<const BrnGui::GuiAudioEvent*>(lpEvent);
            CGS_ASSERT_AT(lpAudioEvent, "lpAudioEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1902);
            CgsSound::Io::Message<BrnGui::GuiAudioEvent> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_GUIAUDIO_EVENT, 0, 0, 1, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpAudioEvent;
            PostMessage(lMessage);
            break;
        }

        case 457:
        {
            const BrnGui::GuiAudioTriggerEvent* lpTriggerEvent =
                static_cast<const BrnGui::GuiAudioTriggerEvent*>(lpEvent);
            CGS_ASSERT_AT(lpTriggerEvent, "lpTriggerEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1915);
            CgsSound::Io::Message<BrnGui::GuiAudioTriggerEvent> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_GUI_AUDIO_TRIGGER, 0, 0, 0, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpTriggerEvent;
            PostMessage(lMessage);
            break;
        }

        case 458:
        {
            const BrnGui::GuiEventAudioTraxUpdate* lpTraxEvent =
                reinterpret_cast<const BrnGui::GuiEventAudioTraxUpdate*>(lpEvent);
            CGS_ASSERT_AT(lpTraxEvent, "lpTraxEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1928);
            CgsSound::Io::Message<BrnGui::GuiEventAudioTraxUpdate> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_EATRAX, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpTraxEvent;
            PostMessage(lMessage);
            break;
        }

        case 459:
        {
            const BrnGui::GuiEventAudioTraxLastPlayedIndexes* lpTraxEvent =
                static_cast<const BrnGui::GuiEventAudioTraxLastPlayedIndexes*>(lpEvent);
            CGS_ASSERT_AT(lpTraxEvent, "lpTraxEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1941);
            CgsSound::Io::Message<BrnGui::GuiEventAudioTraxLastPlayedIndexes> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_EATRAX_LAST_PLAYED_INDEXES, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpTraxEvent;
            PostMessage(lMessage);
            break;
        }

        case 460:
        {
            const BrnGui::GuiEventAudioTraxPreview* lpPreviewEvent =
                static_cast<const BrnGui::GuiEventAudioTraxPreview*>(lpEvent);
            CGS_ASSERT_AT(lpPreviewEvent, "lpPreviewEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1954);
            CgsSound::Io::Message<BrnGui::GuiEventAudioTraxPreview> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_EATRAX_PREVIEW, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpPreviewEvent;
            PostMessage(lMessage);
            break;
        }

        case 461:   // next track
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_EATRAX_ADVANCE_TRACK, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = true;
            PostMessage(lMessage);
            break;
        }

        case 462:
        {
            const BrnGui::GuiEventAudioTraxPlayOrder* lpPlayOrderEvent =
                static_cast<const BrnGui::GuiEventAudioTraxPlayOrder*>(lpEvent);
            CGS_ASSERT_AT(lpPlayOrderEvent, "lpPlayOrderEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1976);
            CgsSound::Io::Message<BrnGui::GuiEventAudioTraxPlayOrder> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_EATRAX_PLAY_ORDER, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpPlayOrderEvent;
            PostMessage(lMessage);
            break;
        }

        case 298:
        {
            const BrnGui::GuiEventPostEventNewRivalSequenceStart* lpNewRivalEvent =
                static_cast<const BrnGui::GuiEventPostEventNewRivalSequenceStart*>(lpEvent);
            CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
            lMessage.Construct(E_SOUND_MESSAGE_PLAY_SEQUENCE, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpNewRivalEvent->mRivalUnlockName;
            PostMessage(lMessage);

            CgsSound::Io::Message<u64> lVoiceOverMessage;
            lVoiceOverMessage.Construct(E_SOUND_MESSAGE_NEW_RIVAL_SEQUENCE);
            lVoiceOverMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lVoiceOverMessage.mData = lpNewRivalEvent->mVoiceOver;
            PostMessage(lVoiceOverMessage);
            break;
        }

        case 463:
        {
            const BrnGui::GuiEventAudioSettings* lpSettingsEvent =
                static_cast<const BrnGui::GuiEventAudioSettings*>(lpEvent);
            CGS_ASSERT_AT(lpSettingsEvent, "lpSettingsEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 2007);
            CgsSound::Io::Message<BrnGui::GuiEventAudioSettings> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SETTINGS, 0, 0, 0, MH::E_EFFECT_TYPE_CONTROL);
            lMessage.mData = *lpSettingsEvent;
            PostMessage(lMessage);
            break;
        }

        case 464:
        {
            const BrnGui::GuiEventAudioEventIntros* lpIntroEvent =
                static_cast<const BrnGui::GuiEventAudioEventIntros*>(lpEvent);
            CGS_ASSERT_AT(lpIntroEvent, "lpIntroEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 2020);
            CgsSound::Io::Message<BrnGui::GuiEventAudioEventIntros> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SPEECH_INTRO);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpIntroEvent;
            PostMessage(lMessage);
            break;
        }

        case 465:
        {
            const Io::RootInputBuffer::GuiAudioEventResults* lpResultsEvent =
                reinterpret_cast<const Io::RootInputBuffer::GuiAudioEventResults*>(lpEvent);
            CGS_ASSERT_AT(lpResultsEvent, "lpResultsEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 2034);
            mpBrnLogicInputBuffer->SetGuiAudioEventResults(*lpResultsEvent);
            break;
        }

        case 31:   // to the speech effect, then to the music effect
        {
            const CgsGui::GuiEventGetLanguage* lpLanguageEvent =
                static_cast<const CgsGui::GuiEventGetLanguage*>(lpEvent);
            CGS_ASSERT_AT(lpLanguageEvent, "lpLanguageEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 2042);
            CgsSound::Io::Message<CgsLanguage::ELanguage> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SPEECH_SET_LANGUAGE);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpLanguageEvent->mLanguage;
            PostMessage(lMessage);

            lMessage.SetDestination(0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);
            break;
        }

        case 33:
        {
            const CgsGui::GuiEventLoadingScreenState* lpLoadingScreenEvent =
                reinterpret_cast<const CgsGui::GuiEventLoadingScreenState*>(lpEvent);
            CGS_ASSERT_AT(lpLoadingScreenEvent, "lpLoadingScreenEvent", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 2060);
            if (lpLoadingScreenEvent->mbIsVisible)
            {
                mFrameInformation.maPaused.SetBit(1);
            }
            else
            {
                mFrameInformation.maPaused.UnSetBit(1);
            }
            break;
        }

        case 23:
        {
            const CgsGui::GuiEventPlayMusicOnMenuStream* lpPlayStartScreenMusicEvent =
                static_cast<const CgsGui::GuiEventPlayMusicOnMenuStream*>(lpEvent);
            CgsSound::Io::Message<CgsGui::GuiEventPlayMusicOnMenuStream> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM);
            lMessage.SetDestination(0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpPlayStartScreenMusicEvent;
            PostMessage(lMessage);
            break;
        }

        case 302:
        {
            const BrnGui::GuiEventPostEventFreeCarSequenceStart* lpFreeCarEvent =
                static_cast<const BrnGui::GuiEventPostEventFreeCarSequenceStart*>(lpEvent);
            CgsSound::Io::Message<u64> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SPEECH_CAR_WON);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpFreeCarEvent->mVoiceOver;
            PostMessage(lMessage);
            break;
        }

        case 256:
        {
            const BrnGui::GuiEventNetworkCreateGame* lpCreateNetGameEvent =
                reinterpret_cast<const BrnGui::GuiEventNetworkCreateGame*>(lpEvent);
            if (lpCreateNetGameEvent->meGameMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY)
            {
                CgsSound::Io::Message<AttribSys::Enums::OnlineVoiceOver::OnlineVoiceOver> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_ONLINE_VO);
                lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                lMessage.mData = AttribSys::Enums::OnlineVoiceOver::E_PLAYER_HOSTS_LOBBY;
                PostMessage(lMessage);
            }
            break;
        }

        case 303:
        {
            const BrnGui::GuiEventPostEventRankUpSequenceStart* lpRankUpSeqEvent =
                static_cast<const BrnGui::GuiEventPostEventRankUpSequenceStart*>(lpEvent);
            if (lpRankUpSeqEvent->mbIsOneHundredPercentComplete && lpRankUpSeqEvent->miPlayerNewRank == 6)
            {
                CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_VO);
                lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                lMessage.mData = CgsSound::Playback::Name("100_Percent_And_Elite");
                PostMessage(lMessage);
            }
            else
            {
                CgsSound::Io::Message<s32> lMessage;
                lMessage.Construct(E_SOUND_MESSAGE_RANK_UP_SEQUENCE);
                lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                lMessage.mData = lpRankUpSeqEvent->miPlayerNewRank;
                PostMessage(lMessage);
            }
            break;
        }

        case 466:
        {
            const BrnGui::GuiEventAudioVoiceOver* lpVoiceOverEvent =
                static_cast<const BrnGui::GuiEventAudioVoiceOver*>(lpEvent);
            CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_VO);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpVoiceOverEvent->mVoiceOverName;
            PostMessage(lMessage);
            break;
        }

        case 468:
        {
            const BrnGui::GuiEventAudioGenericSequence* lpLicenceSequence =
                static_cast<const BrnGui::GuiEventAudioGenericSequence*>(lpEvent);
            CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
            lMessage.Construct(E_SOUND_MESSAGE_PLAY_SEQUENCE, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpLicenceSequence->mStreamName;
            PostMessage(lMessage);
            break;
        }

        case 88:   // GuiMuteDac, an event only this build has
            if (reinterpret_cast<const BrnGui::GuiMuteDac*>(lpEvent)->maData[0])
            {
                GetPlaybackModule().GetEnvironment().StopDac();
            }
            else
            {
                GetPlaybackModule().GetEnvironment().StartDac();
            }
            break;
        }

        liEventType = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
}

// ARTIST 0x826EC250. The playback module reports the voice id for every stream
// buffer that has completed its close/grace-period cycle. StreamingEffect::Detach
// waits for this message before it releases its State, so each id is addressed to
// effect object 0 in all three StreamingState instances (manager 6).
void SoundLogicModule::ProcessStreamFreedQueue(
    const CgsSound::Playback::Module::Io::OutputBuffer::FreedBuffersArray& lFreedBuffersArray)
{
    CgsSound::Io::Message<CgsSound::Io::QueueElement> lMessage;
    lMessage.Construct(E_SOUNDMESSAGE_QUEUE_ELEMENT);
    for (u32 lu32Index = 0; lu32Index < lFreedBuffersArray.GetLength(); ++lu32Index)
    {
        for (u32 lu32Instance = 0; lu32Instance < 3; ++lu32Instance)
        {
            lMessage.mData = lFreedBuffersArray.GetItem(lu32Index);
            lMessage.SetDestination(6, static_cast<u16>(lu32Instance), 0,
                                    CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);
        }
    }
}

// DWARF (BrnSoundUnity CU, BrnSoundLogicModule.cpp:1694): ProcessCarDataLoadingQueue(int32_t luiPlayerCarIndex, const
// AudioCarLoadedDataQueue* lpAudioCarLoadedDataQueue), a `uint8_t liCount` loop that re-reads the queue length each pass
// (ARTIST 0x826B0364..0x826B0374: addi, lwz 8(queue), clrlwi 24, cmpw). The player index is unused by the body; Update
// passes it in r4 (0x82702C98).
void SoundLogicModule::ProcessCarDataLoadingQueue(
    s32 luiPlayerCarIndex, const Io::AudioCarLoadedDataQueue* lpAudioCarLoadedDataQueue)
{
    using BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent;
    for (u8 liCount = 0; liCount < lpAudioCarLoadedDataQueue->GetLength(); ++liCount)
    {
        const AudioCarDataLoadedEvent& lAudioCarDataLoadedEvent = lpAudioCarLoadedDataQueue->GetEvent(liCount);
        CGS_ASSERT_AT(lAudioCarDataLoadedEvent.meMessageType == AudioCarDataLoadedEvent::E_REQUEST_LOAD_DATA ||
                   lAudioCarDataLoadedEvent.meMessageType == AudioCarDataLoadedEvent::E_REQUEST_UNLOAD_DATA,
                   "lAudioCarDataLoadedEvent.GetMessageType() == AudioCarDataLoadedEvent::E_REQUEST_LOAD_DATA || lAudioCarDataLoadedEvent.GetMessageType() == AudioCarDataLoadedEvent::E_REQUEST_UNLOAD_DATA", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1808);
        switch (lAudioCarDataLoadedEvent.meMessageType)
        {
        case AudioCarDataLoadedEvent::E_REQUEST_LOAD_DATA:
            BrnSound::Vehicles::VehicleStateManager::AddEntry(
                lAudioCarDataLoadedEvent.mAssetID, lAudioCarDataLoadedEvent.mpVehicleListEntry,
                lAudioCarDataLoadedEvent.miActiveRaceCarIndex, lAudioCarDataLoadedEvent.mbIsPlayer);
            break;
        case AudioCarDataLoadedEvent::E_REQUEST_UNLOAD_DATA:
            BrnSound::Vehicles::VehicleStateManager::RemoveEntry(
                lAudioCarDataLoadedEvent.mAssetID, lAudioCarDataLoadedEvent.miActiveRaceCarIndex);
            break;
        }
    }
}

// ARTIST 0x826EC400 (DWARF BrnSoundLogicModule.cpp:1143; the cases in its order, which is also ARTIST's). Turns the game
// state's actions into the sound messages of BrnMessageData.h. The player index is part of the signature but is not read.
void SoundLogicModule::ProcessGameActionQueue(
    s32 /*luiPlayerCarIndex*/,
    const Io::RootInputBuffer::GameActionQueue* lpGameActionQueue)
{
    typedef CgsSound::Io::MessageHeader MH;
    typedef BrnSound::Logic::MusicEffect MusicEffect;
    using namespace BrnGameState::GameStateModuleIO;

    const CgsModule::Event* lpAction;
    s32 liActionSize;
    s32 liActionType;

    liActionType = lpGameActionQueue->GetFirstEvent(&lpAction, &liActionSize);
    while (lpAction)
    {
        switch (liActionType)
        {
        case E_ACTION_START_MODE_INTRO:
        {
            const StartModeIntroAction* lpStartModeIntroAction = static_cast<const StartModeIntroAction*>(lpAction);
            if (lpStartModeIntroAction->meGameMode < E_MODE_OFFLINE_COUNT)
            {
                CgsSound::Io::Message<f32> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_SPEECH_FADE_STOP);
                lMessage.mData = 2.0f;   // 0x82001D9C
                lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                PostMessage(lMessage);
            }
        }
        // falls through (0x826EC730)
        case E_ACTION_STOP_MODE_COUNTDOWN:
        case E_ACTION_FINISHED_MODE_NOTIFY:
        case E_ACTION_STOP_MODE:
        {
            CgsSound::Io::Message<EGameActionType> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_GAMEACTION);
            lMessage.mData = static_cast<EGameActionType>(liActionType);
            lMessage.SetDestination(0, 0, 1, MH::E_EFFECT_TYPE_CONTROL);
            PostMessage(lMessage);
            break;
        }

        case 86:
        case 88:
            mFrameInformation.maPaused.SetBit(0);
            break;

        case 87:
        case 89:
            mFrameInformation.maPaused.UnSetBit(0);
            break;

        case E_ACTION_SOUND_TRIGGER:
        {
            const SoundTriggerAction* lpTriggerAction = static_cast<const SoundTriggerAction*>(lpAction);
            maTriggerActions.Append(*lpTriggerAction);
            if (mSoundSerialiser.IsRecording())
            {
                mSoundSerialiser.GetStaticLayout()->mEventQueue.AddEvent(
                    lpAction, E_ACTION_SOUND_TRIGGER, sizeof(SoundTriggerAction));
            }
            break;
        }

        case E_ACTION_ON_STUNT_ELEMENT_COMPLETE:
        {
            const OnStuntElementCompleteAction* lpStuntAction =
                static_cast<const OnStuntElementCompleteAction*>(lpAction);
            if (lpStuntAction->meStuntElementType == BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH)
            {
                CgsSound::Io::Message<BrnSound::Logic::FxMessage_StuntSmash> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_FXMESSAGE);
                lMessage.SetDestination(0, 0, 3, MH::E_EFFECT_TYPE_OBJECT);
                PostMessage(lMessage);
            }
            else if (lpStuntAction->meStuntElementType == BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD)
            {
                CgsSound::Io::Message<BrnSound::Logic::FxMessage_StuntStunt> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_FXMESSAGE);
                lMessage.SetDestination(0, 0, 3, MH::E_EFFECT_TYPE_OBJECT);
                PostMessage(lMessage);
            }
            break;
        }

        case E_ACTION_INPROGRESS_STUNT:   // the convoy stunt, an action only this build handles here
        {
            const InProgressStuntAction* lpStuntAction = static_cast<const InProgressStuntAction*>(lpAction);
            if ((lpStuntAction->muStuntActionInProgress & 0x80) == 0x80)
            {
                if (lpStuntAction->miCarInFrontIndex != -1)
                {
                    mFrameInformation.mbInConvoy = true;
                }
                mFrameInformation.miCarInFrontIndex = lpStuntAction->miCarInFrontIndex;
            }
            break;
        }

        case E_ACTION_PLAYER_IN_SHORTCUT:
        {
            const PlayerInShortcutAction* lpPlayerInShortcut = static_cast<const PlayerInShortcutAction*>(lpAction);
            GetEnvironment().GetDynamicMixer().SetSnapshot(15, lpPlayerInShortcut->mbIsEnteringShortcut);
            break;
        }

        case E_ACTION_SOUND_BIND_PROPS:
        {
            CgsSound::Io::Message<BrnSound::ESoundMessages> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_COLLISION_BIND_TO_PROPS, 5);
            lMessage.mData = E_SOUNDMESSAGE_COLLISION_BIND_TO_PROPS;
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_CAR_SELECT_TRANSITION_IN:
        {
            const CarSelectTransitionInAction* lpCarSelectAction =
                static_cast<const CarSelectTransitionInAction*>(lpAction);
            if (lpCarSelectAction->mbStart)
            {
                GetEnvironment().GetDynamicMixer().SetSnapshot(6, true);
            }
            break;
        }

        case E_ACTION_CAR_SELECT_FINISHED:
            GetEnvironment().GetDynamicMixer().SetSnapshot(6, false);
            break;

        case E_ACTION_BODY_SHOP_DRIVE_THRU:
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_PLAYER_CAR_REPAIRED);
            lMessage.SetDestination(1, 0, 3, MH::E_EFFECT_TYPE_CONTROL);
            lMessage.mData = true;
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_ROAD_RAGE_PLAYER_DAMAGE:
        {
            const RoadRagePlayerDamageAction* lpRoadRagePlayerDamageAction =
                static_cast<const RoadRagePlayerDamageAction*>(lpAction);
            CgsSound::Io::Message<RoadRagePlayerDamageAction> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_PLAYER_CAR_DAMAGE);
            lMessage.SetDestination(1, 0, 3, MH::E_EFFECT_TYPE_CONTROL);
            lMessage.mData = *lpRoadRagePlayerDamageAction;
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_ON_JUMP_START:
        {
            // DWARF cpp:1298, ARTIST .data 0x82F2FD38.
            static CgsID KI_CAR_PARK_JUMP_IDS[11] =
            {
                0x75542, 0x75540, 0x75541, 0x782CD, 0x782CE, 0x782A8, 0x7725A, 0x77255, 0x7FC80, 0x4E38C, 0x7B999
            };
            const OnJumpStartAction* lpJumpStartAction = static_cast<const OnJumpStartAction*>(lpAction);
            for (u32 luCnt = 0; luCnt < 11; ++luCnt)
            {
                if (KI_CAR_PARK_JUMP_IDS[luCnt] == lpJumpStartAction->mID)
                {
                    CgsSound::Io::Message<BrnSound::Logic::FxMessage_StruntJump> lMessage;
                    lMessage.Construct(E_SOUNDMESSAGE_FXMESSAGE);
                    lMessage.SetDestination(0, 0, 3, MH::E_EFFECT_TYPE_OBJECT);
                    PostMessage(lMessage);
                }
            }
            break;
        }

        case E_ACTION_SHOW_MODE_RESULTS:
        {
            const ShowModeResultsAction* lpModeResultsAction = static_cast<const ShowModeResultsAction*>(lpAction);
            CGS_ASSERT_AT(lpModeResultsAction, "lpModeResultsAction", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1412);
            CgsSound::Io::Message<ShowModeResultsAction> lMessage;
            lMessage.Construct(E_SOUND_MESSAGE_EVENT_RESULTS, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpModeResultsAction;
            PostMessage(lMessage);

            if (lpModeResultsAction->meGameModeType < E_MODE_OFFLINE_COUNT)
            {
                if ((lpModeResultsAction->meGameModeType != E_MODE_BURNING_ROUTE && !lpModeResultsAction->mu8FieldE0) ||
                    (lpModeResultsAction->meGameModeType == E_MODE_BURNING_ROUTE && lpModeResultsAction->mu8FieldE1))
                {
                    CgsSound::Io::Message<BrnSound::GameModeLostResults> lVOMessage;
                    lVOMessage.Construct(E_SOUNDMESSAGE_SPEECH_GAMEMODE_LOST);
                    lVOMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                    lVOMessage.mData.meGameMode = lpModeResultsAction->meGameModeType;
                    lVOMessage.mData.miNumLossesForGameMode = lpModeResultsAction->miNumLossesForGameMode;
                    PostMessage(lVOMessage);
                }
            }
            else if (lpModeResultsAction->meGameModeType == E_MODE_ONLINE_FUGITIVE)
            {
                // Only this build has the mode, so the locals of this block (0x826EC980..0x826ECA64) have no DWARF:
                // the two teams' online stunt scores, the player's own team first.
                const ScoringOutputInterface* lpScoringInterface = GetBrnInputStructure()->GetScoringInterface();
                const OnlineScoringOutputInterface* lpOnlineScoringInterface =
                    GetBrnInputStructure()->GetOnlineScoringInterface();
                s32 laiTeamScore[2] = { 0, 0 };
                const EPlayerTeam lePlayerTeam =
                    lpOnlineScoringInterface->maePlayerTeam[lpScoringInterface->mePlayerRaceCarIndex];
                for (EActiveRaceCarIndex leCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                     ++leCarIndex)
                {
                    const EPlayerTeam leTeam = lpOnlineScoringInterface->maePlayerTeam[leCarIndex];
                    if (leTeam == E_PLAYER_TEAM_BLUE_TEAM || leTeam == E_PLAYER_TEAM_RED_TEAM)
                    {
                        const s32 liTeam = leTeam == lePlayerTeam ? 0 : 1;
                        laiTeamScore[liTeam] +=
                            lpScoringInterface->maCarScoreData[leCarIndex].miOnlineStuntScore;
                    }
                }
                if (laiTeamScore[0] < laiTeamScore[1])
                {
                    CgsSound::Io::Message<BrnSound::GameModeLostResults> lVOMessage;
                    lVOMessage.Construct(E_SOUNDMESSAGE_SPEECH_GAMEMODE_LOST);
                    lVOMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                    lVOMessage.mData.meGameMode = lpModeResultsAction->meGameModeType;
                    PostMessage(lVOMessage);
                }
            }
            break;
        }

        case E_ACTION_SHOWTIME_INTRO_START:
        {
            CgsSound::Io::Message<bool> lMessage;
            lMessage.Construct(E_SOUND_MESSAGE_SHOWTIME_INTRO, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = true;
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_DRIVE_THRU_JUNK_YARD_ON_GAME_START:   // to the music effect, then to the ambience
        {
            CgsSound::Io::Message<MusicEffect::EJunkyardAmbience> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_IN_JUNKYARD);
            lMessage.mData = MusicEffect::E_JUNKYARD_AMBIENCE_STANDARD;
            lMessage.SetDestination(0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);

            lMessage.SetDestination(0, 0, 6, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_DRIVE_THRU_JUNK_YARD:
        {
            const DriveThruJunkYardAction* lpJunkYardDriveThruAction =
                static_cast<const DriveThruJunkYardAction*>(lpAction);
            CgsSound::Io::Message<MusicEffect::EJunkyardAmbience> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_IN_JUNKYARD);
            if (lpJunkYardDriveThruAction->mbIsInJunkYard)
            {
                lMessage.mData = MusicEffect::E_JUNKYARD_AMBIENCE_STANDARD;
            }
            else
            {
                lMessage.mData = MusicEffect::E_JUNKYARD_AMBIENCE_NONE;

                CgsSound::Io::Message<CgsSound::Playback::Name> lStopMusicMessage;
                lStopMusicMessage.Construct(E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM);
                lStopMusicMessage.SetDestination(0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
                lStopMusicMessage.mData = CgsSound::Playback::K_NULL_NAME;
                PostMessage(lStopMusicMessage);
            }
            lMessage.SetDestination(0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);

            lMessage.SetDestination(0, 0, 6, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_GAME_TRAINING:
        {
            const GameTrainingAction* lpGameTrainingAction = static_cast<const GameTrainingAction*>(lpAction);
            CGS_ASSERT_AT(lpGameTrainingAction, "lpGameTrainingAction", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 1553);
            CgsSound::Io::Message<BrnProgression::ETrainingType> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SPEECH_FIRST_TIME_TIP);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpGameTrainingAction->meTrainingType;
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_QUIT_MODE_OFFLINE:
        {
            CgsSound::Io::Message<BrnSound::Logic::FxMessage_QuitEvent> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_FXMESSAGE, 0, 0, 3, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_NEW_CAR_UNLOCKED:
        {
            const NewCarUnlockedAction* lpNewCarUnlockedAction = static_cast<const NewCarUnlockedAction*>(lpAction);
            CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
            lMessage.Construct(E_SOUND_MESSAGE_PLAY_SEQUENCE, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
            if (lpNewCarUnlockedAction->meType == NewCarUnlockedAction::E_TYPE_SHUTDOWN_RIVAL)
            {
                lMessage.mData = CgsSound::Playback::Name("shutdown");
            }
            else
            {
                lMessage.mData = CgsSound::Playback::Name("liveryunlock");
            }
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_RESET_PLAYER_CAR:
        {
            const ResetPlayerCarAction* lpResetPlayerCarAction = static_cast<const ResetPlayerCarAction*>(lpAction);
            CgsSound::Io::Message<ResetPlayerCarAction::CarSelectType> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_RESET_CAR_IN_JUNKYARD);
            lMessage.mData = lpResetPlayerCarAction->meCarSelectType;
            lMessage.SetDestination(0, 0, 6, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);

            lMessage.SetDestination(1, 0, 9, MH::E_EFFECT_TYPE_OBJECT);
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_FREEBURN_CHALLENGE:
        {
            using namespace AttribSys::Enums::OnlineVoiceOver;
            const FreeburnChallengeAction* lpFreeburnChallengeAction =
                static_cast<const FreeburnChallengeAction*>(lpAction);
            switch (lpFreeburnChallengeAction->meEventType)
            {
            case BrnNetwork::BrnNetworkModuleIO::E_CHALLENGE_EVENT_TRIGGERED:
            {
                CgsSound::Io::Message<OnlineVoiceOver> lMessage;
                lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_ONLINE_VO);
                lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                lMessage.mData = lpFreeburnChallengeAction->mbIsHost ? E_PLAYER_STARTS_CHALLENGE : E_HOST_STARTS_CHALLENGE;
                PostMessage(lMessage);
                break;
            }
            case BrnNetwork::BrnNetworkModuleIO::E_CHALLENGE_EVENT_ENDED:
                if (lpFreeburnChallengeAction->meChallengeStatus == BrnGameState::E_CHALLENGE_STATUS_ABORTED &&
                    !lpFreeburnChallengeAction->mbAbortingToStartNewChallenge)
                {
                    CgsSound::Io::Message<OnlineVoiceOver> lMessage;
                    lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_ONLINE_VO);
                    lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                    lMessage.mData = E_CHALLENGE_CANCELLED;
                    PostMessage(lMessage);
                }
                else if (lpFreeburnChallengeAction->meChallengeStatus == BrnGameState::E_CHALLENGE_STATUS_SUCCESS)
                {
                    CgsSound::Io::Message<OnlineVoiceOver> lMessage;
                    lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_ONLINE_VO);
                    lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
                    lMessage.mData = E_CHALLENGE_COMPLETE;
                    PostMessage(lMessage);
                }
                break;
            }
            break;
        }

        case E_ACTION_TROPHY_UNLOCK:
        {
            const TrophyUnlockAction* lpTrophyUnlockAction = static_cast<const TrophyUnlockAction*>(lpAction);
            CgsSound::Io::Message<BrnProgression::TrophyUnlockData::UnlockType> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_TROPHY_UNLOCK);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = lpTrophyUnlockAction->meUnlockType;
            PostMessage(lMessage);
            break;
        }

        case E_ACTION_ALL_EVENTS_DISCOVERED:
        {
            CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_SPEECH_TRIGGER_VO);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = CgsSound::Playback::Name("Find_All_Events");
            PostMessage(lMessage);
            break;
        }
        }

        liActionType = lpGameActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
    }
}

// The world -> sound game events. Only a vehicle impact is handled: its three words go out
// unchanged as sound message 19 to effect object 4 of every instance of state manager 2.
// The player index is part of the signature but is not read.
void SoundLogicModule::ProcessGameEventQueue(
    EActiveRaceCarIndex /*aePlayerCarIndex*/,
    const Io::RootInputBuffer::GameEventQueue* apEvents)
{
    typedef CgsSound::Io::MessageHeader MH;
    using BrnGameState::GameStateModuleIO::VehicleImpactEvent;

    // DWARF locals (BrnSoundUnity): lpEvent (cpp:1028), liEventId (:1030), liEventSize (:1031), all
    // uninitialised (ARTIST stores nothing before GetFirstEvent); lpImpactEvent (:1040), lMessage (:1043).
    const CgsModule::Event* lpEvent;
    s32 liEventId;
    s32 liEventSize;
    liEventId = apEvents->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent)
    {
        if (liEventId == BrnGameState::GameStateModuleIO::E_EVENT_VEHICLE_IMPACT)
        {
            const VehicleImpactEvent* lpImpactEvent =
                reinterpret_cast<const VehicleImpactEvent*>(lpEvent);
            CgsSound::Io::Message<VehicleImpactEvent> lMessage;
            lMessage.Construct(19, 2, MH::KU16_NO_DESTINATION, 4, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = *lpImpactEvent;
            PostMessage(lMessage);
        }
        liEventId = apEvents->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
}

// The director camera's flag edges. A flag "rises" when it is set this frame and differs
// from the previous frame's bit.
//   JY_FLASH rises                    -> GUI audio trigger "CodeCameraFlash" (action 7)
//   JY_NEW_CAR_INTRO rises            -> sound message 28, the "JunkyardNeon" sting
//   ONLINE_RACE_INTRO_START rises     -> forget the rivals seen so far
//   ONLINE_RACE_INTRO_RIVAL is set    -> the rival sweep FX every frame, plus the online-race
//                                        VO (message 29) the first time
//   ONLINE_RACE_INTRO_FINISHED rises  -> GUI audio trigger "OnlineRaceStart" (action 0)
void SoundLogicModule::ProcessCameraFlags(const Io::RootInputBuffer::DirectorCamera& lCamera)
{
    typedef CgsSound::Io::MessageHeader MH;
    typedef BrnDirector::Camera::CameraState CameraState;

    if (lCamera.mState.HasChangedToSet(CameraState::E_FLAG_JY_FLASH))
    {
        CgsSound::Io::Message<BrnGui::GuiAudioTriggerEvent> lMessage;
        lMessage.Construct(E_SOUNDMESSAGE_GUI_AUDIO_TRIGGER, 0, 0, 0, MH::E_EFFECT_TYPE_OBJECT);
        lMessage.mData.Construct(7, "", "CodeCameraFlash", "");
        PostMessage(lMessage);
    }

    if (lCamera.mState.HasChangedToSet(CameraState::E_FLAG_JY_NEW_CAR_INTRO))
    {
        CgsSound::Io::Message<CgsSound::Playback::Name> lMessage;
        lMessage.Construct(E_SOUND_MESSAGE_PLAY_SEQUENCE, 0, 0, 2, MH::E_EFFECT_TYPE_OBJECT);
        lMessage.mData = CgsSound::Playback::Name("JunkyardNeon");
        PostMessage(lMessage);
    }

    if (lCamera.mState.HasChangedToSet(CameraState::E_FLAG_ONLINE_RACE_INTRO_START))
    {
        mbSeenAnyRivals = false;
    }

    if (lCamera.mState.IsFlagSet(CameraState::E_FLAG_ONLINE_RACE_INTRO_RIVAL))
    {
        CgsSound::Io::Message<BrnSound::Logic::FxMessage_OnlineRivalSweep> lMessage;
        lMessage.Construct(E_SOUNDMESSAGE_FXMESSAGE, 0, 0, 3, MH::E_EFFECT_TYPE_OBJECT);
        PostMessage(lMessage);

        if (!mbSeenAnyRivals)
        {
            CgsSound::Io::Message<BrnGameState::GameStateModuleIO::EGameModeType> lMessage;
            lMessage.Construct(E_SOUNDMESSAGE_GAME_MODE_STARTED);
            lMessage.SetDestination(0, 0, 5, MH::E_EFFECT_TYPE_OBJECT);
            lMessage.mData = BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE;
            PostMessage(lMessage);
        }
        mbSeenAnyRivals = true;
    }

    if (lCamera.mState.HasChangedToSet(CameraState::E_FLAG_ONLINE_RACE_INTRO_FINISHED))
    {
        CgsSound::Io::Message<BrnGui::GuiAudioTriggerEvent> lMessage;
        lMessage.Construct(E_SOUNDMESSAGE_GUI_AUDIO_TRIGGER, 0, 0, 0, MH::E_EFFECT_TYPE_OBJECT);
        lMessage.mData.Construct(0, "", "OnlineRaceStart", "");
        PostMessage(lMessage);
    }
}

// ARTIST 0x826978A0 / 0x826978B8. SoundLogicModule mirrors the generic logic
// engine's buffer pair into its typed Burnout pair. State managers use the typed
// input during Environment::Update, so both pairs must have the same lifetime.
void SoundLogicModule::AttachBuffers(CgsModule::IOBuffer* apInputBuffer,
                                     CgsModule::IOBuffer* apOutputBuffer)
{
    CgsSound::Logic::Module::AttachBuffers(apInputBuffer, apOutputBuffer);
    mpBrnLogicInputBuffer = static_cast<Io::LogicInputBuffer*>(apInputBuffer);
    mpBrnLogicOutputBuffer = static_cast<Io::LogicOutputBuffer*>(apOutputBuffer);
}

void SoundLogicModule::DetachBuffers()
{
    CgsSound::Logic::Module::DetachBuffers();
    mpBrnLogicInputBuffer = 0;
    mpBrnLogicOutputBuffer = 0;
}

// ARTIST 0x826C9860. Camera microphone 0 receives the director camera matrix.
// When the player car is active, player microphone 0 uses the same orientation
// at the player-car position pulled back along the flattened, normalised camera-at
// by KVF_CAR_MIC_OFFSET (ARTIST 0x826C99EC: vmulfp by the vector at 0x830060B0, then
// vsubfp from the car position).
void SoundLogicModule::UpdateMicrophones(const Io::LogicInputBuffer* lpLogicInputBuffer)
{
    const rw::math::vpu::Matrix44Affine lCameraTransform = lpLogicInputBuffer->GetDirectorCamera()->GetTransform();
    GetEnvironment().GetMicrophoneSystem().GetMicrophone(CgsSound::Logic::MicrophoneSystem::E_MIC_CAMERA,
                                                         CgsSound::Logic::MicrophoneSystem::E_PLAYER_1)
        ->SetMicrophoneMatrix(lCameraTransform);

    if (lpLogicInputBuffer->GetVehicleInterface().IsPlayerCarActive())
    {
        const BrnPhysics::Vehicle::RaceCarState* lpPlayerVehicle =
            lpLogicInputBuffer->GetVehicleInterface().GetRaceCarState(lpLogicInputBuffer->GetPlayerActiveRaceCarIndex());

        rw::math::vpu::Vector3 lvCameraAt = lCameraTransform.At();
        lvCameraAt.SetY(0.0f);
        lvCameraAt = rw::math::vpu::Normalize(lvCameraAt);

        const rw::math::vpu::Vector3 lvNewCarPos = lpPlayerVehicle->mTransform.Pos() - (lvCameraAt * KVF_CAR_MIC_OFFSET);
        rw::math::vpu::Matrix44Affine lCarTransform = lCameraTransform;
        lCarTransform.Pos() = lvNewCarPos;
        GetEnvironment().GetMicrophoneSystem().GetMicrophone(CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                                                             CgsSound::Logic::MicrophoneSystem::E_PLAYER_1)
            ->SetMicrophoneMatrix(lCarTransform);
    }

    GetEnvironment().GetMicrophoneSystem().SetNumberOfPlayers(1);
}

// ARTIST 0x826B0040. Build the per-frame player/camera snapshot consumed by
// collision, world-emitter, passby, and global mixer logic.
void SoundLogicModule::UpdateFrameInformation(
    f32 lfTimeStepSimulation,
    const Io::LogicInputBuffer* lpLogicInputBuffer,
    BrnUpdateSet lUpdateSet,
    EActiveRaceCarIndex luiPlayerCarIndex)
{
    // DWARF cpp:1082..:1084. ARTIST fills the last two behind a guard (0x826B006C): 0.0125 (0x820B1410) and 0.0033333336
    // (0x820B140C), three quarters and a fifth of a frame.
    static const f32 KF_60HZ_FRAME = 1.0f / 60.0f;
    static const f32 KF_IMPACT_TIME_THRESHOLD = KF_60HZ_FRAME * 0.75f;
    static const f32 KF_SLOW_MO_THRESHOLD = KF_60HZ_FRAME * 0.2f;

    bool lbSlowMo = lfTimeStepSimulation < KF_SLOW_MO_THRESHOLD &&
                    lpLogicInputBuffer->GetDirectorCamera()->GetEffects().GetSimTimeScale() < 1.0f;
    bool lbImpactTime = lfTimeStepSimulation < KF_IMPACT_TIME_THRESHOLD &&
                        lpLogicInputBuffer->GetDirectorCamera()->GetEffects().GetSimTimeScale() < 1.0f;

    if (lbSlowMo)
    {
        mFrameInformation.meImpactTime.Update(AttribSys::Enums::eImpactTime::VSlow);
    }
    else if (lbImpactTime)
    {
        mFrameInformation.meImpactTime.Update(AttribSys::Enums::eImpactTime::True);
    }
    else
    {
        mFrameInformation.meImpactTime.Update(AttribSys::Enums::eImpactTime::False);
    }

    mFrameInformation.mIsHardStop.Update(lpLogicInputBuffer->GetVehicleInterface().IsPlayerCarCrashing());
    mFrameInformation.mbInReplay = (lUpdateSet & 0x100) != 0;
    mFrameInformation.mbInConvoy = false;   // ProcessGameActionQueue's convoy stunt sets it again

    if (lpLogicInputBuffer->GetVehicleInterface().IsPlayerCarActive())
    {
        const BrnPhysics::Vehicle::RaceCarState* lpPlayerVehicle =
            lpLogicInputBuffer->GetVehicleInterface().GetRaceCarState(luiPlayerCarIndex);
        mFrameInformation.UpdateFatalityFlag(lpLogicInputBuffer->GetVehicleInterface().IsPlayerCarFatalyCrashing());
        mFrameInformation.mPlayerTransform = lpPlayerVehicle->mTransform;
    }
}

void SoundLogicModule::Update(f32 lfGameTimeStep, f32 lfSimTimeStep,
                              CgsModule::IOBuffer* lpInputBuffer,
                              CgsModule::IOBuffer* lpOutputBuffer,
                              BrnUpdateSet lUpdateSet)
{
    CGS_ASSERT_AT(lpInputBuffer, "lpInputBuffer", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 527);
    CGS_ASSERT_AT(lpOutputBuffer, "lpOutputBuffer", CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 528);

    AttachBuffers(lpInputBuffer, lpOutputBuffer);

    maTriggerActions.Clear();
    mPreUpdateOutput.Clear();

    // The volume hold PrepareStateManagersOnEnteringGameplay opens: released on the music, then on the submixes.
    if (mbHoldingVolumes)
    {
        if (mfHoldTimer > 0.0f)
        {
            mfHoldTimer -= lfGameTimeStep;
        }
        else
        {
            CgsSound::Io::Message<bool> lHoldVolumesMessage;
            lHoldVolumesMessage.Construct(E_SOUNDMESSAGE_HOLD_VOLUMES);
            lHoldVolumesMessage.mData = false;
            lHoldVolumesMessage.SetDestination(0, 0, 2, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            PostMessage(lHoldVolumesMessage);
            lHoldVolumesMessage.SetDestination(0, 0, 4, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
            PostMessage(lHoldVolumesMessage);
            mbHoldingVolumes = false;
        }
    }

    // The replay parts of this function are ARTIST's alone (the PS3 build has no sound serialiser): play back the
    // recorded frame, or start an empty one (0x82702B40..0x82702BD8).
    if (mSoundSerialiser.GetStaticLayout())
    {
        if (mSoundSerialiser.IsPlaying())
        {
            if (!mSoundSerialiser.SkipModuleSerialise())
            {
                mSoundSerialiser.Read(mSoundSerialiser.GetStaticLayout());
            }
        }
        else
        {
            mSoundSerialiser.GetStaticLayout()->Construct();
        }
    }
    mSoundSerialiser.SetDataRestored(true);
    mSoundSerialiser.SetDataReady(true);

    const Io::RootInputBuffer* lpInput = static_cast<const Io::RootInputBuffer*>(lpInputBuffer);
    mpBrnLogicInputBuffer->LockForRead();
    UpdateMicrophones(lpInput);
    EActiveRaceCarIndex lePlayerCarIndex = lpInput->GetPlayerActiveRaceCarIndex();
    UpdateFrameInformation(lfSimTimeStep, lpInput, lUpdateSet, lePlayerCarIndex);

    if (mSoundSerialiser.IsPlaying())
    {
        // The recorded sound triggers go through the live dispatch.
        Io::RootInputBuffer::GameActionQueue lReplayActionQueue;
        lReplayActionQueue.Construct();
        lReplayActionQueue.Append(mSoundSerialiser.GetStaticLayout()->mEventQueue);
        ProcessGameActionQueue(lePlayerCarIndex, &lReplayActionQueue);
    }

    ProcessGameActionQueue(lePlayerCarIndex, &lpInput->GetGameActionQueue());
    ProcessCarDataLoadingQueue(lePlayerCarIndex, lpInput->GetAudioCarLoadedDataQueue());
    ProcessGameEventQueue(lePlayerCarIndex, lpInput->GetGameEventQueue());
    ProcessGuiEvents(lpInput->GetGuiEventQueue());
    ProcessCameraFlags(*lpInput->GetDirectorCamera());
    mpBrnLogicInputBuffer->UnlockForRead();

    if (mSoundSerialiser.IsRecording())
    {
        mSoundSerialiser.GetStaticLayout()->mCurrentFrame.mfTimeStep = lfSimTimeStep;
    }

    CgsSound::Logic::Module::Update(lfGameTimeStep, lfSimTimeStep, lpInputBuffer, lpOutputBuffer);

    AttachBuffers(lpInputBuffer, lpOutputBuffer);

    mpBrnLogicInputBuffer->LockForRead();
    mpBrnLogicOutputBuffer->LockForWrite();
    CgsDev::PerfMonCpu::StartMonitor(miResourceRegistrarMonitor);
    mResourceRegistrar.Update();
    CgsDev::PerfMonCpu::StopMonitor(miResourceRegistrarMonitor);

    ProcessStreamFreedQueue(mFreedStreamBufferIds);
    mFreedStreamBufferIds.Clear();
    mpBrnLogicOutputBuffer->GetReplayRequestInterface()->RegisterSerialiser(&mSoundSerialiser);
    mpBrnLogicInputBuffer->UnlockForRead();
    mpBrnLogicOutputBuffer->UnlockForWrite();

    if ((lUpdateSet & 8) != 0 && mSoundSerialiser.IsRecording() && !mSoundSerialiser.SkipModuleSerialise())
    {
        mSoundSerialiser.Write(mSoundSerialiser.GetStaticLayout());
    }

    mpBrnLogicOutputBuffer->LockForWrite();
    mpBrnLogicInputBuffer->LockForWrite();
    mpBrnLogicOutputBuffer->GetResourceRequestInterface()->Append(mResourceRegistrar.GetResourceRequestInterface());
    mpBrnLogicOutputBuffer->GetAttribSysRequestInterface()->Append(&mResourceRegistrar.GetAttribsysRequestInterface());
    mpBrnLogicOutputBuffer->UnlockForWrite();
    mpBrnLogicInputBuffer->UnlockForWrite();

    DetachBuffers();
}

// ===========================================================================================
// X360 0x826EC108. PrepareStateManagersOnEnteringGameplay -- THE CALL THAT STARTS AI CAR AUDIO.
//
// The twin of PrepareStateManagersOnBoot above, with the mask sense INVERTED. X360:
//   826EC130  slw   r11, r30, r29     ; 1 << i
//   826EC134  and   r11, r11, r26     ; & mask
//   826EC13C  beq   -> next slot      ; bit NOT set -> SKIP  (the boot twin skips when SET)
// so it prepares ONLY the slots named by the mask, and a manager that answers false aborts
// the pass (826EC168 -> 826EC240 `li r3,0`) so the caller retries next tick.
//
// WHY IT MATTERS: boot calls PrepareStateManagersOnBoot(4), whose mask means SKIP, and bit 2
// is AIVehicleStateManager (registered ObjectIDs: 0 Global, 1 PlayerVehicle, 2 AIVehicle,
// 3 Traffic, 4 Passby, 5 Collision, 6 Streaming, 7 Emitter). Boot deliberately leaves the AI
// vehicle manager unprepared and THIS function, with the same literal 4, is what prepares it.
// Until it runs, AIVehicleStateManager::UpdateParams returns on its first line
// (`if (mePrepareState != E_PREPARE_FINISHED) return;`), so UpdateVehicleLoading never runs,
// so no NON-PLAYER audio entry is ever answered with OnAssetLoaded. Measured 2026-09-16: a
// car picked in the junkyard is registered non-player for the duration of the podium swap
// (CarSelectManager::TeleportCurrentVehicle writes mbCarSelectDontStreamAudio = 1, faithfully
// -- console 0x82392F78), its audio slot parks at E_RACECARSTREAMINGSOUND_ATTACHING forever,
// its ENGINES bundles are never streamed and PlayerVehicleState::Attach never runs for it.
// That is the owner's "every single car that is not the Cavalry doesn't have any sound", and
// the same hole silences AI opponents.
//
// [marked deviation -- DRIVER, not body] The console reaches this from
//   LoadingScriptedState::LoadSoundModuleAgain        @0x823E7700   (no body in this tree)
//    -> RootSoundModule::PrepareOnEnteringGameplay    @0x82704188
//       -> SoundLogicModule::PrepareOnEnteringGameplay@0x82703F18
//          -> this(4), inside LockForWrite / [retry: ResourceBridging] / UnlockForWrite.
//
// On success the console holds the music and submix volumes (message 15, true) for one
// second, restarts the mixer (message 43) and returns true; Update releases the hold.
// ===========================================================================================
bool SoundLogicModule::PrepareStateManagersOnEnteringGameplay(s32 liIncludeBitfield)
{
    // BrnSoundLogicModule.cpp:776 (DWARF): the index is `uint32_t i` (ARTIST cmplwi).
    for (u32 i = 0; i < KI_NUM_STATE_MANAGERS; ++i)
    {
        const bool lbPrepareThisOne = (((1 << i) & liIncludeBitfield) != 0);
        if (lbPrepareThisOne && mapStateManagers[i] != 0)
        {
            if (!mapStateManagers[i]->Prepare())   // vtable +0x0C
            {
                return false;   // still loading -> the caller retries next tick
            }
        }
    }

    // E_SOUNDMESSAGE_HOLD_VOLUMES to the music effect (2), then the same message re-addressed
    // to the submixes effect (4). DWARF locals lHoldVolumesMessage (cpp:793) and lMessage
    // (cpp:805); ARTIST re-reads the event id of the reused message after the first post
    // (lhz 0x58 at 0x826EC1BC) and stores only the new destination (SetDestination).
    CgsSound::Io::Message<bool> lHoldVolumesMessage;
    lHoldVolumesMessage.mData = true;
    lHoldVolumesMessage.Construct(15, 0, 0, 2, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
    PostMessage(lHoldVolumesMessage);
    lHoldVolumesMessage.SetDestination(0, 0, 4, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
    PostMessage(lHoldVolumesMessage);

    mbHoldingVolumes = true;
    mfHoldTimer      = 1.0f;

    // E_SOUNDMESSAGE_RESTART_MIXER to the mixer control (0).
    CgsSound::Io::Message<bool> lMessage;
    lMessage.mData = true;
    lMessage.Construct(43, 0, 0, 0, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
    PostMessage(lMessage);

    return true;
}

// X360 0x826AFEF8. Create the 9 sound-logic state managers and register them in the
// embedded Environment. X360 store-for-store (a1 == this):
//   v2 = a1 + 10576;            ; &lEnvironment
//   v3 = 0;  v4 = a1 + 79064;   ; slot index + &mapStateManagers[0]
//   do {
//       result = StateManager::CreateStateMan(v3, a1);   ; factory(i, this)
//       *v4 = result;                                    ; mapStateManagers[i] = result
//       if ( result ) {
//           result = Environment::AddStateManager(v2);   ; lEnvironment.AddStateManager(result)
//           if ( !result ) <assert "lEnvironment.AddStateManager( mapStateManagers[ i ] )"  // :753>
//       }
//       ++v3; ++v4;
//   } while ( v3 < 9 );
//
// Reproduced BY NAME: the loop fills mapStateManagers[i] from the factory (which scans
// the RTTI registry by id), and every non-null manager is registered in lEnvironment.
// The X360 guards the AddStateManager call with `if (result)` -- a null slot (no leaf
// registered for that id) is skipped. NOTE (2026-08-25): the 8 manager TUs ARE in the build, so the
// registry is empty, every CreateStateMan returns null, every slot is set null, and
// AddStateManager is never called -> a safe no-op exactly as the X360 degrades.
//
// FLAG (faithful guard): the X360 asserts the AddStateManager *return* (it returns 1 on
// every path -- see CgsEnvironment.cpp -- so the assert is a vacuous tripwire). The
// embedded Environment's AddStateManager itself asserts the manager is non-null, its
// state-type is in range, and the slot is free; those are the real registration guards.
void SoundLogicModule::CreateStateManagers()
{
    // BrnSoundLogicModule.cpp:696/699 (DWARF): the `lEnvironment` reference is taken once
    // before the loop (ARTIST keeps this+0x2950 in r26; AddStateManager is non-const) and
    // the index is `uint32_t i` (ARTIST cmplwi).
    CgsSound::Logic::Environment& lEnvironment = GetEnvironment();
    for (u32 i = 0; i < KI_NUM_STATE_MANAGERS; ++i)
    {
        mapStateManagers[i] = CgsSound::Logic::StateManager::CreateStateMan(i, this);

        if (mapStateManagers[i] != 0)
        {
            // The X360 asserts this returns true (it always does); AddStateManager itself
            // fires the real registration asserts.
            CGS_ASSERT_AT(lEnvironment.AddStateManager(mapStateManagers[i]),
                "lEnvironment.AddStateManager( mapStateManagers[ i ] )",
                    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                    "../Sound/Module/LogicModule/BrnSoundLogicModule.cpp", 753 /* ARTIST 0x826AFF5C */);

        }
    }
}

// X360 0x826837F8. Boot-prepare the created state managers (boot caller passes mask 4).
// X360 store-for-store (a1 == this, a2 == luSkipMask):
//   v3 = a1 + 79064; v4 = 0; v5 = a1 + 79064;          ; &mapStateManagers[0]
//   do {
//       if ( ((1 << v4) & a2) == 0 && *v5 && !(*(**v5 + 12))(*v5) )   ; skip-bit / null-guard / Prepare()
//           return 0;                                                  ; a manager not ready -> retry boot
//       ++v4; ++v5;
//   } while ( v4 < 9 );
//   if ( *v3 ) {                                          ; mapStateManagers[0]
//       v6 = (*(**v3 + 20))(*v3, 0);                      ; GetChildStateManager(0)  (vtable +0x14)
//       if ( v6 ) (*(*v6 + 12))(v6, 0);                   ; child->Prepare()         (vtable +0x0C)
//   }
//   return 1;
//
// Reproduced BY NAME: for each slot not masked out and non-null, call its Prepare()
// (the per-manager bring-up state machine, overridden by each leaf); a false return
// aborts (returns false so the boot stage stays and retries). Then the
// mapStateManagers[0] child special-case: fetch its child via GetChildStateManager(0)
// and, if present, Prepare() the child. The null-guard `*v5 != 0` means empty slots
// (no registered leaf) are skipped -> (2026-08-25: managers ARE in the build now; only truly-empty ids return)
// true immediately (safe no-op), matching the X360's degenerate behaviour.
//
// NOTE (skip-mask sense): the X360 SKIPS Prepare when `((1<<i) & mask) != 0`; mask 4 ==
// bit 2, so on boot slot 2's Prepare is skipped here (faithful to the boot call).
bool SoundLogicModule::PrepareStateManagersOnBoot(s32 liSkipBitfield)
{
    // BrnSoundLogicModule.cpp:728 (DWARF): the index is `uint32_t i` (ARTIST cmplwi).
    for (u32 i = 0; i < KI_NUM_STATE_MANAGERS; ++i)
    {
        const bool lbSkip = (((1 << i) & liSkipBitfield) != 0);
        if (!lbSkip && mapStateManagers[i] != 0)
        {
            if (!mapStateManagers[i]->Prepare())   // vtable +0x0C
            {
                return false;   // not ready yet -> the boot stage retries
            }
        }
    }

    // The mapStateManagers[0] global-state attach special-case. The vtable +0x14
    // call is StateManager::GetFreeState(void*), and the returned State's +0x0C
    // slot is State::Attach(void*) -- not a child-manager Prepare call.
    if (mapStateManagers[0] != 0)
    {
        CgsSound::Logic::State* lpGlobalState =
            mapStateManagers[0]->GetFreeState(0);           // vtable +0x14
        if (lpGlobalState != 0)
            lpGlobalState->Attach(0);                       // State vtable +0x0C
    }

    return true;
}

// X360 0x826E1F10 (DWARF :152; bodied 2026-08-25, faithful-audio-engine phase C1).
// Publish the module's accumulated pre-update output block into the caller's
// scratch buffer: assert (cpp:495), write-lock, the SetPreUpdateOutput copy
// (@0x826E0C10 -- the two memcpy spans + the car-data Clear+Append), unlock.
void SoundLogicModule::PreUpdate(Io::LogicPreUpdateOutputBuffer* apLogicPreUpdateOutput)
{
    CGS_ASSERT_AT(apLogicPreUpdateOutput != 0,
        "lpLogicPreUpdateOutput",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../Sound/Module/LogicModule/BrnSoundLogicModule.cpp", 495 /* ARTIST 0x826E1F3C */);

    apLogicPreUpdateOutput->LockForWrite();
    apLogicPreUpdateOutput->SetPreUpdateOutput(mPreUpdateOutput);
    apLogicPreUpdateOutput->UnlockForWrite();
}

// DWARF BrnSoundLogicModule.cpp:2150 (the body's call list is the inlined burnoutglobaldata accessor; the
// `EeSampleTags` typedef is eSampleTags.h:25). ARTIST 0x82683900 (148 B, called out of line by
// BrnEffectObject::GetSampleTag 0x82696660, 0x826FE400 and HUDEffect::UpdateStuntRun 0x82701598): the index assert
// (`li r5,0x8d7` = source line 2263, the unity member's path, message string 0x820ABE20), then the five-entry
// RefSpec array of mBurnoutGlobalData (this + 0x13508) read through the accessor, whose default-data fallback
// is Attrib::DefaultDataArea(0x18).
const Attrib::RefSpec& SoundLogicModule::GetSampleTags(EeSampleTags leSampleTags) const
{
    // DWARF local lGlobalData (BrnSoundLogicModule.cpp:2152): ARTIST forms its address (this + 0x13508, 0x82683918 /
    // 0x82683920) before the assert and reads the attribute layout pointer through it afterwards (0x82683948).
    const Attrib::Gen::burnoutglobaldata& lGlobalData = GetGlobalData();
    CGS_ASSERT_AT(leSampleTags < AttribSys::Enums::eSampleTags::SampleTagCount,
                  "leSampleTags < AttribSys::Enums::eSampleTags::SampleTagCount",
                  CGS_ARTIST_BRNSOUNDLOGICMODULE_FILE, 2263);
    return lGlobalData.SampleTags(leSampleTags);
}

} // namespace Module
} // namespace BrnSound

#undef CGS_ARTIST_FILE
