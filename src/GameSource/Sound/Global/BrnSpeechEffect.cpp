#include "GameSource/Sound/Global/BrnSpeechEffect.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"          // CgsGui::GuiEventRequestLanguage (Attach)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"        // MusicVoiceSpec send names (PlayStream)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // MusicVoiceSpec parameter names (UpdateVoiceParams)
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/AttribSys/Generated/classes/streammappings.h"
#include "GameSource/AttribSys/Generated/classes/speechdata.h"
#include "GameSource/AttribSys/Generated/classes/languagestreamconfiguration.h"
#include "GameSource/AttribSys/Generated/classes/languagestreamcollection.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Language/CgsSku.h"             // CgsLanguage::ELanguage (GetLanguage's cases)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"          // CgsCore::SPrintf (the event-intro name builder)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"       // [DIAG] the BRN_SPEECH_DIAG witness only
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"           // the two intro cursors' seed draw
#include "GameSource/AttribSys/Generated/attrib_findcollection.h" // Attrib::FindCollection (cases 25/35)
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"  // BrnSound::GameModeLostResults
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"

#include <cstdlib>   // getenv -- [DIAG] only
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)
#define CGS_ARTIST_CGSRANDOM_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsRandom.h"
// ARTIST's assert path for this unity member (__FILE__ inside BrnSoundUnity).
#define BRN_SPEECHEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnSpeechEffect.cpp"
// The header's own path, as its inline CompassDirectionToString bakes it (string 0x820ACD48).
#define BRN_SPEECHEFFECT_H_FILE "..\\..\\..\\GameSource\\Sound/Global/BrnSpeechEffect.h"

namespace BrnSound
{
namespace Logic
{

namespace
{
// ARTIST dword_820AA668: ETrainingType 0..76 -> speechdata::FirstTimeTips index.
// This table is read directly by SpeechEffect::Notify @ 0x826E7B20, case 0x22.
const u8 KAE_TRAINING_TYPE_TO_TIP_INDEX[77] = {
    54, 55, 56, 57,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12,
    13, 14, 15,  0, 17, 18, 19, 20, 42, 21, 22, 29, 30, 23, 24, 25,
    26, 27, 28, 31, 32, 33, 39, 34, 35, 43, 44, 45, 36, 37, 38, 40,
    41, 46, 47, 47, 47, 47, 47, 58, 59, 60, 61, 62, 63, 65, 66, 67,
    67, 67, 68, 69, 70, 64,  0,  0,  0,  0,  0,  0,  0
};

// BrnProgression::ETrainingType landmarks the console's case 0x22 switches on
// (the assert strings at BrnSpeechEffect.cpp:523/:538 name them).
const s32 KI_TRAINING_TYPE_COUNT       = 77;   // E_TRAINING_COUNT (the FirstTimeTips domain)
const s32 KI_TRAINING_TYPE_DLC1_START  = 77;
const s32 KI_TRAINING_TYPE_DLC1_END    = 78;
const s32 KI_TRAINING_TYPE_TIMED_TIP_1 = 128;  // the Atomika free-burn VO block (128..235)

// The .bss CgsSound::Playback::Name constants the console's dynamic initialisers fill
// in. Each was recovered from its own MakeHash thunk (address in the trailing comment);
// dword_82FFBF24 has no export entry at all and was read out of the image
// (thunk @0x82C62FB0: `addi r3,r11,-0x6c7c ; 820B9384` -> "Complete_All_Challenges",
//  `stw r3,-0x40dc(r11) ; 82FFBF24`).
const char* const KAPC_TROPHY_VO_1      = "Complete_All_Stunts";           // 8300A6F4 @0x82C62EC0
const char* const KAPC_TROPHY_VO_2      = "Complete_All_Jumps";            // 83008098 @0x82C62F20
const char* const KAPC_TROPHY_VO_3      = "Complete_All_Smashes";          // 8300833C @0x82C62EF0
const char* const KAPC_TROPHY_VO_6      = "Complete_All_TimeRoadRules";    // 82FFBF28 @0x82C62F50
const char* const KAPC_TROPHY_VO_7      = "Complete_All_CrashRoadRules";   // 82FFBF2C @0x82C62F80
const char* const KAPC_TROPHY_VO_10     = "Complete_All_Challenges";       // 82FFBF24 @0x82C62FB0
const char* const KAPC_DONE_RACE        = "Already_Completed_Race";           // 83005FD4 @0x82C63040
const char* const KAPC_DONE_ROAD_RAGE   = "Already_Completed_Road_Rage";      // 83005FB4 @0x82C63010
const char* const KAPC_DONE_BURNING_RT  = "Already_Completed_Burning_Route";  // 830082AC @0x82C630A0
const char* const KAPC_DONE_STUNT_RUN   = "Already_Completed_Stunt_Run";      // 830080B4 @0x82C62FE0
const char* const KAPC_DONE_MARKED_MAN  = "Already_Completed_Marked_Man";     // 8300869C @0x82C63070
const char* const KAPC_ONLINE_SR_LOSE   = "online_sr_lose";                   // 830080A4 @0x82C63100
const char* const KAPC_ONLINE_SR_INT    = "online_sr_int";                    // 830060AC @0x82C630D0

const u32 KU_MAX_SPEECH_NAME_LENGTH = 32;   // DWARF BrnSpeechEffect.h:234

// The sound-message 31 payload is the GUI event's own 24-byte record, copied verbatim by
// the dispatch (BrnSoundLogicModule.cpp case 464 -> `GuiAudioEventIntrosPayload`, a
// 24-byte opaque block in that TU's anonymous namespace). Layout-identical local mirror
// so this TU can name the Message<T> it receives; the six fields below are read at the
// console's own byte offsets (Notify reads *(msg+16/24/28/32/36/37), i.e. payload
// 0/8/12/16/20/21).
struct GuiAudioEventIntrosData
{
    u8 maData[24];
    s32 GetS32At(u32 luOffset) const
    {
        s32 liValue = 0;
        for (u32 luByte = 0; luByte < 4u; ++luByte)
            reinterpret_cast<u8*>(&liValue)[luByte] = maData[luOffset + luByte];
        return liValue;
    }
    u8 GetU8At(u32 luOffset) const { return maData[luOffset]; }
};

// ---------------------------------------------------------------------------------
// [DIAG] NOT IN THE X360 BINARY. Off unless BRN_SPEECH_DIAG is set. It reports, per
// speech message, the three quantities that decide whether a line is heard:
//   the message id + its payload, the ContentSpec the mapping/collection resolved to
//   (0 == resolved to nothing), and the PlayStream outcome (requested / queued /
//   dropped). A `[speech]` line with cs=0 is a data miss; no `[speech] notify` line at
//   all is a producer/dispatch miss. Bounded so an event storm cannot run the log away.
// DELETE-WHEN: the Atomika free-burn VOs are audible on a plain -Drive run.
// ---------------------------------------------------------------------------------
bool SpeechDiagBudget()
{
    static const s32 KI_MAX_LINES = 2000;
    static s32 siLines = 0;
    if (siLines >= KI_MAX_LINES)
        return false;
    ++siLines;
    return CgsDev::Log::gpDebugPrint != 0;
}
}

// DWARF BrnSpeechEffect.h:273. ARTIST 0x826BB4E8 writes only what the bases and the two class-typed members construct
// (BrnEffectObject, IStreamUser, CreateParams, speechdata); mePlayState, the flags, meLanguage and the intro cursors stay
// unwritten until Attach.
SpeechEffect::SpeechEffect() {}

SpeechEffect::~SpeechEffect() {}

CgsSound::Logic::EffectObject* SpeechEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) SpeechEffect();
    else
        return new (sTypeInfo.typeName, true) SpeechEffect();
}

// ARTIST 0x82F2F8EC: {0x50, "SpeechEffect", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> SpeechEffect::sTypeInfo(
    80, "SpeechEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &SpeechEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SpeechEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* SpeechEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* SpeechEffect::GetTypeName() const {
    return sTypeInfo.typeName;
}


// DWARF BrnSpeechEffect.cpp:161..:195 (locals lpLogicModule :174, lSpeechDataRefSpec :178, lRequestLanguage :186; the PS3 line
// table gives the statement order: the five state stores 168..172, the module and its assert 174/175, the RefSpec 178 and
// ChangeWithDefault 179, the IsValid assert 181, meLanguage 184, the language request 186, the two intro cursors 190/191).
// ARTIST 0x826F7D48 has no streaming-manager read here and no cached member (PlayStream and Detach read it live).
bool SpeechEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    mbFlagSpeechIsStillPlaying = false;
    mbFirstTimeTipPlaying = false;
    mePlayState = E_STOPPED;
    muQueuedContentSpec = 0;
    mbQueuedSpeechIsFirstTimeTip = false;

    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_SPEECHEFFECT_CPP_FILE, 183);

    const Attrib::RefSpec& lSpeechDataRefSpec = lpLogicModule->GetGlobalData().SpeechData();
    mSpeechData.ChangeWithDefault(lSpeechDataRefSpec);
    CGS_ASSERT_AT(mSpeechData.IsValid(), "mSpeechData.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 189);

    meLanguage = AttribSys::Enums::eLanguage::English;

    CgsGui::GuiEventRequestLanguage lRequestLanguage;
    lpLogicModule->GetPreUpdateOutput().mGuiOutEventQueue.AddEvent(
        reinterpret_cast<const CgsModule::Event*>(&lRequestLanguage), lRequestLanguage.GetEventType(), sizeof(lRequestLanguage));

    muNextRoadRageIntroIndex = lpLogicModule->GetRandomGenerator().RandomUInt(0u, mSpeechData.Num_RoadRageIntros() - 1u);
    muNextStuntRunIntroIndex = lpLogicModule->GetRandomGenerator().RandomUInt(0u, mSpeechData.Num_StuntRunIntros() - 1u);
    return true;
}

// ---------------------------------------------------------------------------
// SpeechEffect::Detach  @ 0x826F7F50
//
// ⛔ CORRECTED 2026-09-16 -- this body had an INVENTED ARM and read the wrong source.
// It used to be `if (mpStreamingManager) ...`, i.e. a silent skip on a CACHED member.
// The console does neither:
//   826F7F68  bl 0x826EBF88            ; BrnEffectObject::Detach
//   826F7F80  lwz r11, 0x28(r31)       ; mpLogicModule, read LIVE
//   826F7F84  lwz r30, 0x296C(r11)     ; GetEnvironment().GetStateManager(6)
//   826F7F88  cmplwi r30, 0 / bne      ; ...and on NULL it ASSERTS (BrnSpeechEffect.cpp:225,
//   826F7F90..  BeginAssert/FireAssert ;    li r5, 0xE1) -- it does not skip
//   826F7FB0  addic. r11, r31, -4      ; the null-preserving (IStreamUser*)this adjust
//   826F7FD0  lfs f0, [0x82003F40]     ; 0.25f, the stop request's fade-out
//   ...then PostStreamRequest UNCONDITIONALLY.
// A silent `if` where the console asserts is the documented invented-arm defect class:
// it converts a loud programming error into a missing sound. The identical tail is at
// PresentationEffect::Detach @0x826F785C and AmbienceEffect::Detach @0x826F50DC.
// ---------------------------------------------------------------------------
bool SpeechEffect::Detach()
{
    if (!BrnEffectObject::Detach())                          // 826F7F68 / 826F7F78
        return false;

    // 826F7F80 / 826F7F84 -- read LIVE off the module, not from a cached member.
    Streaming::StreamingStateManager* lpStreamingStateMan =
        static_cast<Streaming::StreamingStateManager*>(
            GetBrnLogicModule()->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_SPEECHEFFECT_CPP_FILE, 225);   // 826F7F90.. (cpp:225)

    // 826F7FB0..826F7FEC -- unconditional. .rdata 0x82003F40 == 0.25f.
    lpStreamingStateMan->PostStreamRequest(Streaming::StreamStopRequest(this, 0.25f));
    return true;
}

const CgsSound::Logic::VoiceWrapper::CreateParams& SpeechEffect::GetCreateParams() const
{
    return mParams;
}

// DWARF BrnSpeechEffect.cpp:319 (local lfMixerVolume :325). ARTIST 0x826BCB60: the mixer volume first, the voice's PauseControl
// parameter and its Send01 gain, both through the MusicVoiceSpec name arrays, then the playing flag and state.
void SpeechEffect::UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& lVoice, f32 lfStreamGain, f32 lfElapsedTime)
{
    const f32 lfMixerVolume = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);

    lVoice.SetParameter(BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl, 0.0f,
        BrnSound::ParameterIndexes::MusicVoiceSpec::gaMusicVoiceSpecParameterNames[BrnSound::ParameterIndexes::MusicVoiceSpec::PauseControl]);
    lVoice.SetGain(0, lfMixerVolume * lfStreamGain, BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames[0]);

    mbFlagSpeechIsStillPlaying = true;
    mePlayState = E_PLAYING;
}

void SpeechEffect::StreamStopped()
{
    mbFlagSpeechIsStillPlaying = false;
}

// DWARF BrnSpeechEffect.cpp:1007 (locals K_VOICE_SPEC :1021, lpStreamingStateMan :1036, lRequest :1041). ARTIST 0x8269EAF0: any state
// but STOPPED queues the request; otherwise the voice's CreateParams are filled HERE (not in Attach), the streaming manager is
// read live off the logic module and the request is posted.
void SpeechEffect::PlayStream(u32 luContentSpec, bool lbSendVOFinishedMessage)
{
    if (mePlayState != E_STOPPED)
    {
        muQueuedContentSpec = luContentSpec;
        mbQueuedSpeechIsFirstTimeTip = lbSendVOFinishedMessage;
        return;
    }

    static const CgsSound::Playback::Name K_VOICE_SPEC("MusicVoiceSpec");

    mParams.mpLogicModule = GetLogicModule();
    mParams.mFactoryName = static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
    mParams.mVoiceSpecName = static_cast<u32>(K_VOICE_SPEC.GetValue());
    mParams.mSlotName = static_cast<u32>(CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
    mParams.mContentSpecName = luContentSpec;
    mParams.mSendName = static_cast<u32>(BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames[0].GetValue());
    mParams.miSendIndex = 0;
    mParams.mSubMixVoiceID = 1;

    Streaming::StreamingStateManager* lpStreamingStateMan = static_cast<Streaming::StreamingStateManager*>(
        GetBrnLogicModule()->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_SPEECHEFFECT_CPP_FILE, 1074);

    Streaming::StreamRequest lRequest(this, 6, 0.1f);
    lpStreamingStateMan->PostStreamRequest(lRequest);

    mePlayState = E_PLAY_REQUESTED;
    mbFirstTimeTipPlaying = lbSendVOFinishedMessage;
}

// DWARF BrnSpeechEffect.cpp:949 (locals lStreamMappingsRefSpec :954, lStreamMappings :955, luIndex :959). ARTIST 0x8269E918 takes the
// logic module in r3 (no `this`): a static member. It walks the two parallel arrays of streammappings and copies the matching
// language-stream RefSpec out.
bool SpeechEffect::GetSpeechMapping(BrnSound::Module::SoundLogicModule* lpLogicModule, CgsSound::Playback::Name lSpeechName,
                                    Attrib::RefSpec& lLanguageStreamRefSpec)
{
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_SPEECHEFFECT_CPP_FILE, 986);

    const Attrib::RefSpec& lStreamMappingsRefSpec = lpLogicModule->GetGlobalData().StreamMappings();
    Attrib::Gen::streammappings lStreamMappings(lStreamMappingsRefSpec);
    CGS_ASSERT_AT(lStreamMappings.Num_LanguageStreamConfigurations() == lStreamMappings.Num_UserStringsHashed(),
        "lStreamMappings.Num_LanguageStreamConfigurations() == lStreamMappings.Num_UserStringsHashed()",
        BRN_SPEECHEFFECT_CPP_FILE, 992);

    for (unsigned int luIndex = 0; luIndex < lStreamMappings.Num_UserStringsHashed(); ++luIndex)
    {
        if (lStreamMappings.UserStringsHashed(luIndex) == lSpeechName.GetValue())
        {
            lLanguageStreamRefSpec = lStreamMappings.LanguageStreamConfigurations(luIndex);
            return true;
        }
    }
    return false;
}

// DWARF BrnSpeechEffect.cpp:982 (locals lpLogicModule :985, lLanguageStreamRefSpec :986).
bool SpeechEffect::PlaySpeechMapping(CgsSound::Playback::Name lSpeechName, bool lbSendVOFinishedMessage)
{
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
    Attrib::RefSpec lLanguageStreamRefSpec;
    if (GetSpeechMapping(lpLogicModule, lSpeechName, lLanguageStreamRefSpec))
        return PlaySpeech(lLanguageStreamRefSpec, lbSendVOFinishedMessage);
    return false;
}

// X360 @0x826BCC68 -- the RefSpec overload (BrnSpeechEffect.cpp:885) wraps the spec as
// a languagestreamconfiguration and falls into the configuration overload.
// DWARF BrnSpeechEffect.cpp:885 (local lLanguageStream :887, then the configuration overload :915 inlined at luContentSpec :920).
bool SpeechEffect::PlaySpeech(const Attrib::RefSpec& lSpeechStream, bool lbSendVOFinishedMessage)
{
    Attrib::Gen::languagestreamconfiguration lLanguageStream(lSpeechStream);
    CGS_ASSERT_AT(lLanguageStream.IsValid(), "lLanguageStream.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 924);
    CGS_ASSERT_AT(lLanguageStream.Num_ContentSpecs() == AttribSys::Enums::eLanguage::Count,
        "lLanguageStream.Num_ContentSpecs() == AttribSys::Enums::eLanguage::Count", BRN_SPEECHEFFECT_CPP_FILE, 925);
    const u32 luContentSpec = lLanguageStream.ContentSpecs(static_cast<u32>(meLanguage));
    if (luContentSpec != 0)
    {
        PlayStream(luContentSpec, lbSendVOFinishedMessage);
        return true;
    }
    return false;
}

bool SpeechEffect::PlaySpeech(const Attrib::Gen::languagestreamconfiguration& lSpeechStream, bool lbSendVOFinishedMessage)
{
    const u32 luContentSpec = lSpeechStream.ContentSpecs(static_cast<u32>(meLanguage));
    if (luContentSpec != 0)
    {
        PlayStream(luContentSpec, lbSendVOFinishedMessage);
        return true;
    }
    return false;
}

// X360 @0x826D3098: draw Items[random % Num_Items()] and play it.
// DWARF BrnSpeechEffect.cpp:863 (local luRandomIndex :868); asserts :900 / :901, the draw is the Random::RandomUInt(min, max) form.
bool SpeechEffect::PlayRandomSpeechVariation(const Attrib::Gen::languagestreamcollection& lSpeechVariations,
                                             bool lbSendVOFinishedMessage)
{
    CGS_ASSERT_AT(lSpeechVariations.IsValid(), "lSpeechVariations.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 900);
    CGS_ASSERT_AT(lSpeechVariations.Num_Items() > 0, "lSpeechVariations.Num_Items() > 0", BRN_SPEECHEFFECT_CPP_FILE, 901);
    const u32 luRandomIndex = GetBrnLogicModule()->GetRandomGenerator().RandomUInt(0u, lSpeechVariations.Num_Items() - 1u);
    return PlaySpeech(lSpeechVariations.Items(luRandomIndex), lbSendVOFinishedMessage);
}

bool SpeechEffect::PlayFirstTimeTip(s32 aiTrainingType)
{
    const BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
    Attrib::Gen::speechdata lSpeechData(lpModule->GetGlobalData().SpeechData());

    // ⭐ THE THREE ARMS OF X360 Notify case 0x22 (@0x826E7C34..0x826E7DB0). The old body
    // here had only the first, and `return false` for everything at or above 77 -- which
    // is EVERY Atomika free-burn line (TrainingManager::PlayNewAtomikaFreeburnVO
    // @0x82365FC8 requests ids 128..235).
    if (aiTrainingType >= KI_TRAINING_TYPE_TIMED_TIP_1)
    {
        // `sub_8269E638(v83, mSpeechData.mpAttributeData + 368, 0)` -- the Atomika
        // free-burn VO collection, indexed by (type - E_TRAINING_TYPE_TIMED_TIP_1).
        Attrib::Gen::languagestreamcollection lAtomikaFreeburnVos(
            lSpeechData.AtomikaFreeburnVos());
        CGS_ASSERT(lAtomikaFreeburnVos.IsValid(), "lAtomikaFreeburnVos.IsValid()");
        const u32 luIndex = static_cast<u32>(aiTrainingType - KI_TRAINING_TYPE_TIMED_TIP_1);
        const u32 luCount = lAtomikaFreeburnVos.Num_Items();
        CGS_ASSERT(luIndex < luCount,
                   "(lpMessage->mData - BrnProgression::E_TRAINING_TYPE_TIMED_TIP_1)"
                   " < static_cast<int32_t>(lAtomikaFreeburnVos.Num_Items())");
        if (luIndex >= luCount)
            return false;
        return PlaySpeech(lAtomikaFreeburnVos.Items(luIndex), true);
    }

    if (aiTrainingType >= KI_TRAINING_TYPE_DLC1_START)
    {
        // The console indexes dword_830060AC[type - 77]; its own assert restricts the
        // range to [DLC1_START, DLC1_END) == exactly 77, whose Name is "online_sr_int".
        CGS_ASSERT(aiTrainingType < KI_TRAINING_TYPE_DLC1_END,
                   "lpMessage->mData >= BrnProgression::E_TRAINING_TYPE_DLC1_START &&"
                   " lpMessage->mData < BrnProgression::E_TRAINING_TYPE_DLC1_END");
        if (aiTrainingType >= KI_TRAINING_TYPE_DLC1_END)
            return false;
        return PlaySpeechMapping(CgsSound::Playback::Name(KAPC_ONLINE_SR_INT), true);
    }

    if (aiTrainingType < 0)
        return false;

    const u32 luTipIndex = KAE_TRAINING_TYPE_TO_TIP_INDEX[aiTrainingType];
    CGS_ASSERT(luTipIndex <= 0x46u,
               "leTrainingType >= 0 && leTrainingType < AttribSys::Enums::Training::E_TRAINING_COUNT");
    return PlaySpeech(lSpeechData.FirstTimeTips(luTipIndex), true);
}

// DWARF BrnSpeechEffect.cpp:237 (locals lEvent :253, lMessage :245). The PS3 line table: the state test 239, STOPPED 241, the
// first-time-tip message 242..249, the GUI event 253, the queued request 256..260, the mixer value 281, the flag 282.
void SpeechEffect::UpdateParams(f32 lf32TimeStep)
{
    if (mePlayState == E_PLAYING && !mbFlagSpeechIsStillPlaying)
    {
        mePlayState = E_STOPPED;
        if (mbFirstTimeTipPlaying)
        {
            const u8 lMessage = 0;
            GetBrnLogicModule()->GetPreUpdateOutput().GetAudioEffectsMessageQueue().AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lMessage), 2, 1);
            mbFirstTimeTipPlaying = false;
        }
        // GuiEventAudioVoiceOverFinished (id 467) is an empty payload: no store for it (ARTIST has none at 0x826F8074).
        const CgsGui::GuiEvent<467> lEvent;
        GetBrnLogicModule()->GetPreUpdateOutput().mGuiOutEventQueue.AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lEvent), lEvent.GetEventType(), sizeof(lEvent));
        if (muQueuedContentSpec)
        {
            PlayStream(muQueuedContentSpec, mbQueuedSpeechIsFirstTimeTip);
            muQueuedContentSpec = 0;
            mbQueuedSpeechIsFirstTimeTip = false;
        }
    }
    SetMixerInputValue(0, mbFlagSpeechIsStillPlaying ? 0x7FFF : 0);
    mbFlagSpeechIsStillPlaying = false;
}

// X360 @0x8269E6C8 (DWARF BrnSpeechEffect.cpp:384..:391). "One on one" == no more active race
// cars than the player plus one. The vehicle interface is held by reference (DWARF
// `const RootInputBuffer::VehicleInterface & lVehicleInterface`, :384: ARTIST tests no pointer
// after the 0x82694D30 call); IsPlayerCarActive() is the header-inline accessor whose h:967 assert
// and -1 sentinel the console inlines here, and EActiveRaceCarIndex's postfix ++ is the BurnoutConstants.h:39
// assert at the loop step.
bool SpeechEffect::IsOneOnOne() const
{
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface& lVehicleInterface =
        *GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface();
    u32 luVehicleCount = 0;
    const u32 luThreshold = lVehicleInterface.IsPlayerCarActive() ? 2u : 1u;
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex)
    {
        if (lVehicleInterface.IsRaceCarActive(leActiveRaceCarIndex))
        {
            ++luVehicleCount;
            if (luVehicleCount > luThreshold)
                return false;
        }
    }
    return true;
}

// X360 @0x8269E838 (DWARF BrnSpeechEffect.cpp:417 / :420). The local player is the runner when the
// online scoring snapshot puts the player's race car on the blue team (EPlayerTeam == 2): ARTIST
// loads mePlayerRaceCarIndex (scoring +0xA34) and indexes maePlayerTeam (online +0x60) with it.
bool SpeechEffect::IsLocalPlayerRunner() const
{
    const Module::Io::RootInputBuffer::OnlineScoringOutputInterface* lpOnlineScoringInterface =
        GetBrnLogicModule()->GetBrnInputStructure()->GetOnlineScoringInterface();
    const Module::Io::RootInputBuffer::ScoringOutputInterface* lpScoringInterface =
        GetBrnLogicModule()->GetBrnInputStructure()->GetScoringInterface();
    CGS_ASSERT_AT(lpScoringInterface && lpOnlineScoringInterface,
               "lpScoringInterface && lpOnlineScoringInterface", BRN_SPEECHEFFECT_CPP_FILE, 431);
    return lpOnlineScoringInterface->maePlayerTeam[lpScoringInterface->mePlayerRaceCarIndex] ==
           BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM;
}

// ARTIST 0x82687F80: the jump table spans E_LANGUAGE_ENGLISH_US (7) .. E_LANGUAGE_SPANISH (22), so
// English US is its own (first) case, merged with the default's English; the return blocks follow
// the AttribSys eLanguage order English, French, German, Italian, Spanish, Japanese (DWARF
// AttribSys/Enums/eLanguage.h:26; that enum is not in this tree, its values are spelled).
AttribSys::Enums::eLanguage::eLanguage SpeechEffect::GetLanguage(s32 aeCgsLanguage)
{
    switch (aeCgsLanguage)
    {
    case CgsLanguage::E_LANGUAGE_ENGLISH_US: return AttribSys::Enums::eLanguage::English;
    case CgsLanguage::E_LANGUAGE_FRENCH:     return AttribSys::Enums::eLanguage::French;
    case CgsLanguage::E_LANGUAGE_GERMAN:     return AttribSys::Enums::eLanguage::German;
    case CgsLanguage::E_LANGUAGE_ITALIAN:    return AttribSys::Enums::eLanguage::Italian;
    case CgsLanguage::E_LANGUAGE_SPANISH:    return AttribSys::Enums::eLanguage::Spanish;
    case CgsLanguage::E_LANGUAGE_JAPANESE:   return AttribSys::Enums::eLanguage::Japanese;
    default:                                 return AttribSys::Enums::eLanguage::English;
    }
}

// =====================================================================================
// ⭐ Notify -- X360 @0x826E7B20, all fourteen jump-table entries. The tree carried only
// two (0x22 first-time tip and 0x24 trigger VO); the sound dispatch POSTS twelve, so
// every other speech line the game asked for was received and dropped on the floor.
// The payload offsets below are the console's own: a CgsSound::Io::Message<T>'s mData
// starts at header+16, so `*(a2+16)` is mData[0], `*(a2+20)` is mData[4], ...
// =====================================================================================
void SpeechEffect::Notify(const CgsSound::Io::MessageHeader* apMessage)
{
    CGS_ASSERT_AT(apMessage != 0, "lpMessageHeader", BRN_SPEECHEFFECT_CPP_FILE, 456);
    if (!apMessage)
        return;

    const s32 liEventId = static_cast<s32>(apMessage->GetEventId());

    switch (liEventId)
    {
    case 0x19:   // 25 -- new rival sequence
    case 0x23:   // 35 -- car won
    {
        // `ld r4, 0x10(r30)` then `FindCollection(<languagestreamconfiguration class>,
        // r4)`: the 64-bit payload IS the collection key of the line's stream config.
        const CgsSound::Io::Message<u64>* lpMessage =
            static_cast<const CgsSound::Io::Message<u64>*>(apMessage);
        static const u64 KU_LANGUAGESTREAMCONFIGURATION_CLASS = 0xE0E111DBD50CC1F0ull;
        Attrib::Collection* lpCollection =
            Attrib::FindCollection(KU_LANGUAGESTREAMCONFIGURATION_CLASS, lpMessage->mData);
        Attrib::Gen::languagestreamconfiguration lSpeechStream(lpCollection, 0);
        if (lSpeechStream.IsValid())
            PlaySpeech(lSpeechStream, false);
        break;
    }

    case 0x1B:   // 27 -- rank up (the licence-upgrade bank, 1-based)
    {
        const CgsSound::Io::Message<s32>* lpMessage =
            static_cast<const CgsSound::Io::Message<s32>*>(apMessage);
        const BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        Attrib::Gen::speechdata lSpeechData(lpModule->GetGlobalData().SpeechData());
        const s32 liRank = lpMessage->mData;
        CGS_ASSERT(liRank >= 1 &&
                       liRank <= static_cast<s32>(lSpeechData.Num_LicenseUpgradeVoiceOvers()),
                   "Trying to play a rank up sequence out of range");
        if (liRank < 1)
            break;
        PlaySpeech(lSpeechData.LicenseUpgradeVoiceOvers(static_cast<u32>(liRank - 1)), false);
        break;
    }

    case 0x1D:   // 29 -- game mode started (the two ONLINE modes only)
    {
        const CgsSound::Io::Message<s32>* lpMessage =
            static_cast<const CgsSound::Io::Message<s32>*>(apMessage);
        const BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        Attrib::Gen::speechdata lSpeechData(lpModule->GetGlobalData().SpeechData());
        if (lpMessage->mData == 10)
        {
            const u32 luVo = IsOneOnOne() ? 6u : 7u;
            Attrib::Gen::languagestreamcollection lVariations(
                *static_cast<const Attrib::RefSpec*>(lSpeechData.OnlineVoiceOvers(luVo)));
            PlayRandomSpeechVariation(lVariations, false);
        }
        else if (lpMessage->mData == 13)
        {
            const u32 luVo = IsLocalPlayerRunner() ? 8u : 9u;
            Attrib::Gen::languagestreamcollection lVariations(
                *static_cast<const Attrib::RefSpec*>(lSpeechData.OnlineVoiceOvers(luVo)));
            PlayRandomSpeechVariation(lVariations, false);
        }
        break;
    }

    case 0x1E:   // 30 -- trophy unlocked
    {
        const CgsSound::Io::Message<s32>* lpMessage =
            static_cast<const CgsSound::Io::Message<s32>*>(apMessage);
        const char* lpcName = 0;
        switch (lpMessage->mData)
        {
        case 1:  lpcName = KAPC_TROPHY_VO_1;  break;
        case 2:  lpcName = KAPC_TROPHY_VO_2;  break;
        case 3:  lpcName = KAPC_TROPHY_VO_3;  break;
        case 6:  lpcName = KAPC_TROPHY_VO_6;  break;
        case 7:  lpcName = KAPC_TROPHY_VO_7;  break;
        case 10: lpcName = KAPC_TROPHY_VO_10; break;
        default: break;   // the console's `goto LABEL_5` -- no line for the other trophies
        }
        if (lpcName)
            PlaySpeechMapping(CgsSound::Playback::Name(lpcName), false);
        break;
    }

    case 0x1F:   // 31 -- the event-start (Atomika) intro
    {
        const CgsSound::Io::Message<GuiAudioEventIntrosData>* lpMessage =
            static_cast<const CgsSound::Io::Message<GuiAudioEventIntrosData>*>(apMessage);
        const GuiAudioEventIntrosData& lrIntro = lpMessage->mData;
        const s32 liEventIndex = lrIntro.GetS32At(0);    // console *(a2+16)
        const s32 liCompass    = lrIntro.GetS32At(8);    // console *(a2+24)
        const s32 liGameMode   = lrIntro.GetS32At(12);   // console *(a2+28)
        const u32 luLength     = static_cast<u32>(lrIntro.GetS32At(16)); // console *(a2+32)
        const u8  lu8Completed = lrIntro.GetU8At(20);    // console *(a2+36)
        const u8  lu8Attempts  = lrIntro.GetU8At(21);    // console *(a2+37)
        const bool lbLong      = (luLength < 5u);

        if (lu8Completed && lu8Attempts < 5)
        {
            // Already completed this event: a fixed per-mode "you already did this" line.
            const char* lpcName = 0;
            switch (liGameMode)
            {
            case 0: lpcName = KAPC_DONE_RACE;       break;
            case 3: lpcName = KAPC_DONE_ROAD_RAGE;  break;
            case 5: lpcName = KAPC_DONE_BURNING_RT; break;
            case 7: lpcName = KAPC_DONE_STUNT_RUN;  break;
            case 8: lpcName = KAPC_DONE_MARKED_MAN; break;
            default: break;
            }
            if (lpcName)
                PlaySpeechMapping(CgsSound::Playback::Name(lpcName), false);
            break;
        }

        const BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        Attrib::Gen::speechdata lSpeechData(lpModule->GetGlobalData().SpeechData());
        char laName[KU_MAX_SPEECH_NAME_LENGTH];
        switch (liGameMode)
        {
        case 0:   // race -- "<mode><compass>_<n>[_ooo]_<l|s>"
            CgsCore::SPrintf(laName, KU_MAX_SPEECH_NAME_LENGTH, "%s%s_%d%s_%s",
                             GameModeToString(liGameMode),
                             CompassDirectionToString(static_cast<BrnGui::ECompassPoints>(liCompass)),
                             liEventIndex,
                             IsOneOnOne() ? "_ooo" : "",
                             lbLong ? "l" : "s");
            PlaySpeechMapping(CgsSound::Playback::Name(laName), false);
            break;

        case 5:   // burning route
        case 8:   // marked man -- "<mode><compass>_<n>_<l|s>"
            CgsCore::SPrintf(laName, KU_MAX_SPEECH_NAME_LENGTH, "%s%s_%d_%s",
                             GameModeToString(liGameMode),
                             CompassDirectionToString(static_cast<BrnGui::ECompassPoints>(liCompass)),
                             liEventIndex,
                             lbLong ? "l" : "s");
            PlaySpeechMapping(CgsSound::Playback::Name(laName), false);
            break;

        case 3:   // road rage -- walk the authored intro bank
        {
            const u32 luCount = lbLong ? lSpeechData.Num_RoadRageIntros()
                                       : lSpeechData.Num_RoadRageIntrosShort();
            CGS_ASSERT(luCount > 0, "luMod > 0");
            if (!luCount)
                break;
            muNextRoadRageIntroIndex = (muNextRoadRageIntroIndex + 1u) % luCount;
            PlaySpeech(lbLong ? lSpeechData.RoadRageIntros(muNextRoadRageIntroIndex)
                              : lSpeechData.RoadRageIntrosShort(muNextRoadRageIntroIndex),
                       false);
            break;
        }

        case 7:   // stunt run -- same, on its own bank
        {
            const u32 luCount = lbLong ? lSpeechData.Num_StuntRunIntros()
                                       : lSpeechData.Num_StuntRunIntrosShort();
            CGS_ASSERT(luCount > 0, "luMod > 0");
            if (!luCount)
                break;
            muNextStuntRunIntroIndex = (muNextStuntRunIntroIndex + 1u) % luCount;
            PlaySpeech(lbLong ? lSpeechData.StuntRunIntros(muNextStuntRunIntroIndex)
                              : lSpeechData.StuntRunIntrosShort(muNextStuntRunIntroIndex),
                       false);
            break;
        }

        default:
            break;
        }
        break;
    }

    case 0x20:   // 32 -- game mode LOST ("you lost this one again")
    {
        if (mePlayState != E_STOPPED)   // console `if (!*(this+56))`
            break;
        const CgsSound::Io::Message<BrnSound::GameModeLostResults>* lpMessage =
            static_cast<const CgsSound::Io::Message<BrnSound::GameModeLostResults>*>(apMessage);
        const s32 liGameMode = lpMessage->mData.meGameMode;
        const s32 liLosses   = lpMessage->mData.miNumLossesForGameMode;
        if (liGameMode >= 10)
        {
            // The three online stunt-run modes share one "you lost" line.
            if (liGameMode == 12 || liGameMode == 14 || liGameMode == 17)
            {
                PlaySpeechMapping(CgsSound::Playback::Name(KAPC_ONLINE_SR_LOSE), false);
            }
            break;
        }
        if (liLosses > 5)
            break;   // console `else if (*(a2+20) <= 5)`

        const BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        Attrib::Gen::speechdata lSpeechData(lpModule->GetGlobalData().SpeechData());
        const Attrib::RefSpec* lpBank = 0;
        switch (liGameMode)
        {
        case 0: lpBank = &lSpeechData.RaceLostVoiceOvers();         break;  // data+296
        case 3: lpBank = &lSpeechData.RoadRageLostVoiceOvers();     break;  // data+272
        case 5: lpBank = &lSpeechData.BurningRouteLostVoiceOvers(); break;  // data+344
        case 7: lpBank = &lSpeechData.StuntRunLostVoiceOvers();     break;  // data+248
        case 8: lpBank = &lSpeechData.MarkedManLostVoiceOvers();    break;  // data+320
        default: break;
        }
        if (!lpBank)
            break;
        Attrib::Gen::languagestreamcollection lVoiceOvers(*lpBank);
        CGS_ASSERT_AT(lVoiceOvers.IsValid(), "lVoiceOvers.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 722);
        CGS_ASSERT_AT(liLosses > 0, "lpMessage->mData.miNumLossesForGameMode > 0", BRN_SPEECHEFFECT_CPP_FILE, 723);
        if (liLosses <= 0)
            break;
        PlaySpeech(lVoiceOvers.Items(static_cast<u32>(liLosses - 1)), false);
        break;
    }

    case 0x21:   // 33 -- set language
    {
        const CgsSound::Io::Message<s32>* lpMessage =
            static_cast<const CgsSound::Io::Message<s32>*>(apMessage);
        meLanguage = GetLanguage(lpMessage->mData);
        break;
    }

    case 0x22:   // 34 -- first-time tip / DLC tip / Atomika free-burn VO
    {
        const CgsSound::Io::Message<s32>* lpMessage =
            static_cast<const CgsSound::Io::Message<s32>*>(apMessage);
        PlayFirstTimeTip(lpMessage->mData);
        break;
    }

    case 0x24:   // 36 -- trigger VO by mapping name
    {
        const CgsSound::Io::Message<CgsSound::Playback::Name>* lpMessage =
            static_cast<const CgsSound::Io::Message<CgsSound::Playback::Name>*>(apMessage);
        PlaySpeechMapping(lpMessage->mData, false);
        break;
    }

    case 0x25:   // 37 -- online VO by index
    {
        if (mePlayState != E_STOPPED)   // console `if (!*(this+56))`
            break;
        const CgsSound::Io::Message<s32>* lpMessage =
            static_cast<const CgsSound::Io::Message<s32>*>(apMessage);
        const BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        Attrib::Gen::speechdata lSpeechData(lpModule->GetGlobalData().SpeechData());
        Attrib::Gen::languagestreamcollection lVariations(
            *static_cast<const Attrib::RefSpec*>(
                lSpeechData.OnlineVoiceOvers(static_cast<u32>(lpMessage->mData))));
        PlayRandomSpeechVariation(lVariations, false);
        break;
    }

    case 0x26:   // 38 -- fade / stop whatever is playing
    {
        // ⛔ CORRECTED 2026-09-16 -- the SAME invented arm that Detach @0x826F7F50
        // carried, in the one place that is actually REACHABLE in normal play
        // (Detach is only dispatched from State::UpdateParams' E_UPDATE_DETATCHING
        // arm, and nothing in the tree ever detaches the GlobalState that owns this
        // effect). The console @0x826E83AC:
        //   826E83AC  lwz r11, 0x38(r31)     ; mePlayState
        //   826E83B4  beq -> 0x826E88C4      ; the early break below
        //   826E83B8  lwz r11, 0x28(r31)     ; mpLogicModule, read LIVE
        //   826E83BC  lwz r29, 0x296C(r11)   ; GetEnvironment().GetStateManager(6)
        //   826E83C0  cmplwi r29, 0 / bne -> 0x826E83E4
        //   826E83C8..  BeginAssert/FireAssert (li r5, 0x2F5 == cpp:757) / EndAssert
        //   826E83E4  addic. r10, r31, -4    ; the null-preserving (IStreamUser*)this
        //   826E83FC  lfs f0, 0x10(r30)      ; lpMessage->mData, the fade time
        //   826E841C  bl 0x826835D8          ; PostStreamRequest -- UNCONDITIONAL
        // It reads the manager LIVE off the module rather than from the cached
        // mpStreamingManager, and it does NOT guard the post.
        if (mePlayState == E_STOPPED)   // console `if (*(this+56))`
            break;
        const CgsSound::Io::Message<f32>* lpMessage =
            static_cast<const CgsSound::Io::Message<f32>*>(apMessage);

        // 826E83B8 / 826E83BC -- live off the module, not the cached member.
        Streaming::StreamingStateManager* lpStreamingStateMan =
            static_cast<Streaming::StreamingStateManager*>(
                static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)
                    ->GetEnvironment().GetStateManager(6));
        CGS_ASSERT_AT(lpStreamingStateMan != 0, "lpStreamingStateMan", BRN_SPEECHEFFECT_CPP_FILE, 757);   // 826E83C8.. (cpp:757)

        // 826E83E4..826E841C -- unconditional.
        lpStreamingStateMan->PostStreamRequest(
            Streaming::StreamStopRequest(this, lpMessage->mData));
        break;
    }

    default:
        CGS_FAIL_AT("Unexpected sound message.", BRN_SPEECHEFFECT_CPP_FILE, 879);
        break;
    }
}

// ARTIST 0x82687000: a switch returning one literal per point (jump table 0x8268702C), the
// default asserting on BrnSpeechEffect.h:321 (the function's DWARF home is the header).
const char* SpeechEffect::CompassDirectionToString(BrnGui::ECompassPoints leCompassPoint)
{
    switch (leCompassPoint)
    {
    case BrnGui::E_COMPASS_POINTS_N:  return "n";
    case BrnGui::E_COMPASS_POINTS_NW: return "nw";
    case BrnGui::E_COMPASS_POINTS_W:  return "w";
    case BrnGui::E_COMPASS_POINTS_SW: return "sw";
    case BrnGui::E_COMPASS_POINTS_S:  return "s";
    case BrnGui::E_COMPASS_POINTS_SE: return "se";
    case BrnGui::E_COMPASS_POINTS_E:  return "e";
    case BrnGui::E_COMPASS_POINTS_NE: return "ne";
    default:
        CGS_FAIL_AT("Unknown compass direction", BRN_SPEECHEFFECT_H_FILE, 321);
        return "";
    }
}

const char* SpeechEffect::GameModeToString(s32 leGameMode)
{
    switch (leGameMode)
    {
    case 0: return "r";
    case 3: return "rr";
    case 5: return "pc";
    case 7: return "sr";
    case 8: return "mm";
    default: return "";
    }
}

} // namespace Logic
} // namespace BrnSound

#undef BRN_SPEECHEFFECT_CPP_FILE
