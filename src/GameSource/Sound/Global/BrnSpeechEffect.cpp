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
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"           // the two intro cursors' seed draw
#include "GameSource/AttribSys/Generated/attrib_findcollection.h" // Attrib::FindCollection (cases 25/35)
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"  // BrnSound::GameModeLostResults
#include "GameSource/AttribSys/Enums/Training.h"
#include "GameSource/AttribSys/Enums/OnlineVoiceOver.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioEventIntros.h"
#include "SharedClasses/Progression/BrnTrainingTypes.h"
#include "SharedClasses/Progression/BrnTrophyUnlockData.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"

#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)
#define CGS_ARTIST_CGSRANDOM_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsRandom.h"
// ARTIST's assert path for this unity member (__FILE__ inside BrnSoundUnity).
#define BRN_SPEECHEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnSpeechEffect.cpp"

namespace BrnSound
{
namespace Logic
{

// DWARF BrnSpeechEffect.cpp:36..47 -- the trophy and "already completed" speech names, each interned by its own MakeHash
// thunk (0x82C62EC0..0x82C630A0; the address in the comment is the .bss dword the thunk stores).
const CgsSound::Playback::Name K_COMPLETE_ALL_STUNTS("Complete_All_Stunts");                    // 0x8300A6F4 @0x82C62EC0
const CgsSound::Playback::Name K_COMPLETE_ALL_SMASHES("Complete_All_Smashes");                  // 0x8300833C @0x82C62EF0
const CgsSound::Playback::Name K_COMPLETE_ALL_JUMPS("Complete_All_Jumps");                      // 0x83008098 @0x82C62F20
const CgsSound::Playback::Name K_COMPLETE_ALL_TIMEROADRULES("Complete_All_TimeRoadRules");      // 0x82FFBF28 @0x82C62F50
const CgsSound::Playback::Name K_COMPLETE_ALL_CRASHROADRULES("Complete_All_CrashRoadRules");    // 0x82FFBF2C @0x82C62F80
const CgsSound::Playback::Name K_COMPLETE_ALL_CHALLENGES("Complete_All_Challenges");            // 0x82FFBF24 @0x82C62FB0
const CgsSound::Playback::Name K_ALREADY_COMPLETED_STUNT_RUN("Already_Completed_Stunt_Run");    // 0x830080B4 @0x82C62FE0
const CgsSound::Playback::Name K_ALREADY_COMPLETED_ROAD_RAGE("Already_Completed_Road_Rage");    // 0x83005FB4 @0x82C63010
const CgsSound::Playback::Name K_ALREADY_COMPLETED_RACE("Already_Completed_Race");              // 0x83005FD4 @0x82C63040
const CgsSound::Playback::Name K_ALREADY_COMPLETED_MARKED_MAN("Already_Completed_Marked_Man");  // 0x8300869C @0x82C63070
const CgsSound::Playback::Name K_ALREADY_COMPLETED_BURNING_ROUTE("Already_Completed_Burning_Route"); // 0x830082AC @0x82C630A0

// DWARF BrnSpeechEffect.cpp:51 `const ETraining[77]`, ARTIST 0x820AA668: the first-time tip of each BrnProgression::ETrainingType.
const AttribSys::Enums::Training::Training KAE_TRAINING_TYPE_TO_TRAINING_INDEX_MAPPING[BrnProgression::E_TRAINING_TYPE_NOT_TIMED_COUNT] =
{
    AttribSys::Enums::Training::E_TRAINING_LEAVES_JUNKYARD,
    AttribSys::Enums::Training::E_TRAINING_MAP_APPEARS,
    AttribSys::Enums::Training::E_TRAINING_START_ENGINE,
    AttribSys::Enums::Training::E_TRAINING_FIRST_USE_AUTOREPAIR,
    AttribSys::Enums::Training::E_TRAINING_ENTERS_JUNKYARD,
    AttribSys::Enums::Training::E_TRAINING_DRIVES_STUNT_CAR,
    AttribSys::Enums::Training::E_TRAINING_DRIVES_DANGER_CAR,
    AttribSys::Enums::Training::E_TRAINING_DRIVES_AGGRESSION_CAR,
    AttribSys::Enums::Training::E_TRAINING_DISCOVERS_EVENT,
    AttribSys::Enums::Training::E_TRAINING_POINT_TO_POINT_EVENT,
    AttribSys::Enums::Training::E_TRAINING_USES_GAS_STATION,
    AttribSys::Enums::Training::E_TRAINING_USES_BODY_SHOP,
    AttribSys::Enums::Training::E_TRAINING_SUPER_JUMP,
    AttribSys::Enums::Training::E_TRAINING_BILLBOARD,
    AttribSys::Enums::Training::E_TRAINING_SMASH,
    AttribSys::Enums::Training::E_TRAINING_BARREL_ROLL,
    AttribSys::Enums::Training::E_TRAINING_OTHER_DRIVER,
    AttribSys::Enums::Training::E_TRAINING_WON_EVENT,
    AttribSys::Enums::Training::E_TRAINING_LICENCE_UPGRADE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_DANGER_BOOST_FULL,
    AttribSys::Enums::Training::E_TRAINING_BURNOUT,
    AttribSys::Enums::Training::E_TRAINING_AGGRESSION_TAKEDOWN,
    AttribSys::Enums::Training::E_TRAINING_AGGRESSION_LOST_BOOST_CHUNK,
    AttribSys::Enums::Training::E_TRAINING_CORRECT_CAR_FOR_CHALLENGE,
    AttribSys::Enums::Training::E_TRAINING_WRONG_CAR_FOR_CHALLENGE,
    AttribSys::Enums::Training::E_TRAINING_ROAD_RULES_ON,
    AttribSys::Enums::Training::E_TRAINING_ROAD_RULES_FORCE_ON,
    AttribSys::Enums::Training::E_TRAINING_CRASH_ROAD_RULES_ON,
    AttribSys::Enums::Training::E_TRAINING_WON_ROAD_RULE_TIME,
    AttribSys::Enums::Training::E_TRAINING_WON_ROAD_RULE_CRASH,
    AttribSys::Enums::Training::E_TRAINING_WON_ROAD,
    AttribSys::Enums::Training::E_TRAINING_RIVAL_SHUTDOWN,
    AttribSys::Enums::Training::E_TRAINING_ACTIVATED_EASY_DRIVE,
    AttribSys::Enums::Training::E_TRAINING_FINDS_CAR_PARK,
    AttribSys::Enums::Training::E_TRAINING_USES_E_BRAKE,
    AttribSys::Enums::Training::E_TRAINING_FLAT_SPIN,
    AttribSys::Enums::Training::E_TRAINING_POWER_PARK,
    AttribSys::Enums::Training::E_TRAINING_MAP_INFORMATION,
    AttribSys::Enums::Training::E_TRAINING_LIVERY_WIN,
    AttribSys::Enums::Training::E_TRAINING_TAKEDOWN,
    AttribSys::Enums::Training::E_TRAINING_INTRO_TO_ONLINE_1,
    AttribSys::Enums::Training::E_TRAINING_INTRO_TO_ONLINE_2,
    AttribSys::Enums::Training::E_TRAINING_INTRO_TO_ONLINE_3,
    AttribSys::Enums::Training::E_TRAINING_WON_ROAD_RULE_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_LOST_ROAD_RULE_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_USES_PAINT_SHOP,
    AttribSys::Enums::Training::E_TRAINING_QUITS_EVENT,
    AttribSys::Enums::Training::E_TRAINING_TOTALLED,
    AttribSys::Enums::Training::E_TRAINING_BARREL_ROLL_FAILED,
    AttribSys::Enums::Training::E_TRAINING_BOOST,
    AttribSys::Enums::Training::E_TRAINING_BOOST,
    AttribSys::Enums::Training::E_TRAINING_BOOST,
    AttribSys::Enums::Training::E_TRAINING_BOOST,
    AttribSys::Enums::Training::E_TRAINING_BOOST,
    AttribSys::Enums::Training::E_TRAINING_2ND_WRECK_THROUGH_AUTOREPAIR,
    AttribSys::Enums::Training::E_TRAINING_TAKEN_DOWN_IN_MARKED_MAN,
    AttribSys::Enums::Training::E_TRAINING_DAMAGE_CRITICAL,
    AttribSys::Enums::Training::E_TRAINING_TRY_A_FLAT_SPIN,
    AttribSys::Enums::Training::E_TRAINING_FREEBURNING_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_ONLINE_FREEBURN_TAKEDOWN,
    AttribSys::Enums::Training::E_TRAINING_ACTIVATED_ROADRULES_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_FINISH_ONLINE_RACE,
    AttribSys::Enums::Training::E_TRAINING_JOIN_FREEBURN_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_JOIN_FREEBURN_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_JOIN_FREEBURN_ONLINE,
    AttribSys::Enums::Training::E_TRAINING_OPEN_ONLINE_CHALLENGES_1,
    AttribSys::Enums::Training::E_TRAINING_OPEN_ONLINE_CHALLENGES_2,
    AttribSys::Enums::Training::E_TRAINING_OPEN_ONLINE_CHALLENGES_3,
    AttribSys::Enums::Training::E_TRAINING_ONLINE_FREEBURN_TAKEDOWN_NOCAM,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
    AttribSys::Enums::Training::E_TRAINING_NONE,
};

const u32 KU_NUM_EVENTS_COMPLETED_UNTIL_SHORT_INTROS = 5;   // DWARF BrnSpeechEffect.cpp:34

namespace
{
// The training types of the first downloadable content, one id: SpeechEffect::Notify's assert text (0x820B60C8) names both
// ends as BrnProgression enumerators, which the PS3 build does not have.
const s32 KI_TRAINING_TYPE_DLC1_START = 77;
const s32 KI_TRAINING_TYPE_DLC1_END   = 78;

// The two CgsSound::Playback::Name constants ARTIST's start-up code interns after the eleven DWARF-named ones above. They are
// X360-only and no build names them (PROVISIONAL NAMES, after their strings).
const CgsSound::Playback::Name KA_DLC1_TRAINING_SPEECH[KI_TRAINING_TYPE_DLC1_END - KI_TRAINING_TYPE_DLC1_START] =
{
    CgsSound::Playback::Name("online_sr_int")                          // 0x830060AC @0x82C630D0, indexed by Notify (0x826E7E24)
};
const CgsSound::Playback::Name K_ONLINE_SR_LOSE("online_sr_lose");    // 0x830080A4 @0x82C63100

const u32 KU_MAX_SPEECH_NAME_LENGTH = 32;   // DWARF BrnSpeechEffect.h:234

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
    CGS_ASSERT_AT(lSpeechStream.IsValid(), "lSpeechStream.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 952);
    CGS_ASSERT_AT(lSpeechStream.Num_ContentSpecs() == AttribSys::Enums::eLanguage::Count,
        "lSpeechStream.Num_ContentSpecs() == AttribSys::Enums::eLanguage::Count", BRN_SPEECHEFFECT_CPP_FILE, 953);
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
        GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface();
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

// ARTIST 0x826E7B20 (DWARF BrnSpeechEffect.cpp:446; the cases in ARTIST's order).
void SpeechEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    using namespace BrnGameState::GameStateModuleIO;

    CGS_ASSERT_AT(lpMessageHeader, "lpMessageHeader", BRN_SPEECHEFFECT_CPP_FILE, 456);

    switch (lpMessageHeader->GetEventId())
    {
    case E_SOUNDMESSAGE_SPEECH_TRIGGER_VO:
    {
        const CgsSound::Io::Message<CgsSound::Playback::Name>* lpMessage =
            static_cast<const CgsSound::Io::Message<CgsSound::Playback::Name>*>(lpMessageHeader);
        PlaySpeechMapping(lpMessage->mData);
        break;
    }

    case E_SOUND_MESSAGE_NEW_RIVAL_SEQUENCE:
    case E_SOUNDMESSAGE_SPEECH_CAR_WON:
    {
        const CgsSound::Io::Message<u64>* lpMessage = static_cast<const CgsSound::Io::Message<u64>*>(lpMessageHeader);
        Attrib::Gen::languagestreamconfiguration lSpeechStream(lpMessage->mData);
        if (lSpeechStream.IsValid())
        {
            PlaySpeech(lSpeechStream, false);
        }
        break;
    }

    case E_SOUNDMESSAGE_SPEECH_SET_LANGUAGE:
    {
        const CgsSound::Io::Message<CgsLanguage::ELanguage>* lpMessage =
            static_cast<const CgsSound::Io::Message<CgsLanguage::ELanguage>*>(lpMessageHeader);
        meLanguage = GetLanguage(lpMessage->mData);
        break;
    }

    case E_SOUNDMESSAGE_SPEECH_FIRST_TIME_TIP:
    {
        const CgsSound::Io::Message<BrnProgression::ETrainingType>* lpMessage =
            static_cast<const CgsSound::Io::Message<BrnProgression::ETrainingType>*>(lpMessageHeader);
        if (lpMessage->mData < BrnProgression::E_TRAINING_TYPE_NOT_TIMED_COUNT)
        {
            AttribSys::Enums::Training::Training leTrainingType =
                KAE_TRAINING_TYPE_TO_TRAINING_INDEX_MAPPING[lpMessage->mData];
            CGS_ASSERT_AT(leTrainingType >= 0 && leTrainingType < AttribSys::Enums::Training::E_TRAINING_COUNT,
                          "leTrainingType >= 0 && leTrainingType < AttribSys::Enums::Training::E_TRAINING_COUNT",
                          BRN_SPEECHEFFECT_CPP_FILE, 508);
            const Attrib::RefSpec& lSpeechStreamRefSpec = mSpeechData.FirstTimeTips(leTrainingType);
            Attrib::Gen::languagestreamconfiguration lSpeechStream(lSpeechStreamRefSpec);
            if (lSpeechStream.IsValid())
            {
                PlaySpeech(lSpeechStreamRefSpec, true);
            }
        }
        else if (lpMessage->mData >= BrnProgression::E_TRAINING_TYPE_TIMED_TIP_1)
        {
            Attrib::Gen::languagestreamcollection lAtomikaFreeburnVos(mSpeechData.AtomikaFreeburnVos());
            CGS_ASSERT_AT(lAtomikaFreeburnVos.IsValid(), "lAtomikaFreeburnVos.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 523);
            CGS_ASSERT_AT((lpMessage->mData - BrnProgression::E_TRAINING_TYPE_TIMED_TIP_1) <
                              static_cast<s32>(lAtomikaFreeburnVos.Num_Items()),
                          "(lpMessage->mData - BrnProgression::E_TRAINING_TYPE_TIMED_TIP_1) < static_cast<int32_t>(lAtomikaFreeburnVos.Num_Items())",
                          BRN_SPEECHEFFECT_CPP_FILE, 524);
            const Attrib::RefSpec& lSpeechStreamRefSpec =
                lAtomikaFreeburnVos.Items(lpMessage->mData - BrnProgression::E_TRAINING_TYPE_TIMED_TIP_1);
            Attrib::Gen::languagestreamconfiguration lSpeechStream(lSpeechStreamRefSpec);
            if (lSpeechStream.IsValid())
            {
                PlaySpeech(lSpeechStreamRefSpec, true);
            }
        }
        else
        {
            CGS_ASSERT_AT(lpMessage->mData >= KI_TRAINING_TYPE_DLC1_START && lpMessage->mData < KI_TRAINING_TYPE_DLC1_END,
                          "lpMessage->mData >= BrnProgression::E_TRAINING_TYPE_DLC1_START && lpMessage->mData < BrnProgression::E_TRAINING_TYPE_DLC1_END",
                          BRN_SPEECHEFFECT_CPP_FILE, 538);
            PlaySpeechMapping(KA_DLC1_TRAINING_SPEECH[lpMessage->mData - KI_TRAINING_TYPE_DLC1_START], true);
        }
        break;
    }

    case E_SOUNDMESSAGE_SPEECH_TRIGGER_ONLINE_VO:
    {
        if (mePlayState == E_STOPPED)
        {
            const CgsSound::Io::Message<AttribSys::Enums::OnlineVoiceOver::OnlineVoiceOver>* lpMessage =
                static_cast<const CgsSound::Io::Message<AttribSys::Enums::OnlineVoiceOver::OnlineVoiceOver>*>(lpMessageHeader);
            CGS_ASSERT_AT(AttribSys::Enums::OnlineVoiceOver::E_COUNT == mSpeechData.Num_OnlineVoiceOvers(),
                          "AttribSys::Enums::OnlineVoiceOver::E_COUNT == mSpeechData.Num_OnlineVoiceOvers()",
                          BRN_SPEECHEFFECT_CPP_FILE, 553);
            Attrib::Gen::languagestreamcollection lSpeechVariations(mSpeechData.OnlineVoiceOvers(lpMessage->mData));
            PlayRandomSpeechVariation(lSpeechVariations, false);
        }
        break;
    }

    case E_SOUNDMESSAGE_GAME_MODE_STARTED:   // the two online modes that have an opening line
    {
        const CgsSound::Io::Message<EGameModeType>* lpMessage =
            static_cast<const CgsSound::Io::Message<EGameModeType>*>(lpMessageHeader);
        switch (lpMessage->mData)
        {
        case E_MODE_ONLINE_RACE:
        {
            Attrib::RefSpec lSpeechVariationsRefSpec;
            if (IsOneOnOne())
            {
                lSpeechVariationsRefSpec = mSpeechData.OnlineVoiceOvers(AttribSys::Enums::OnlineVoiceOver::E_RACE_ONE_OPPONENT);
            }
            else
            {
                lSpeechVariationsRefSpec = mSpeechData.OnlineVoiceOvers(AttribSys::Enums::OnlineVoiceOver::E_RACE_MANY_OPPONENTS);
            }
            Attrib::Gen::languagestreamcollection lSpeechVariations(lSpeechVariationsRefSpec);
            PlayRandomSpeechVariation(lSpeechVariations, false);
            break;
        }
        case E_MODE_ONLINE_BURNING_HOME_RUN:
        {
            Attrib::RefSpec lSpeechVariationsRefSpec;
            if (IsLocalPlayerRunner())
            {
                lSpeechVariationsRefSpec =
                    mSpeechData.OnlineVoiceOvers(AttribSys::Enums::OnlineVoiceOver::E_BURNING_HOME_RUN_PLAYER_IS_RUNNER);
            }
            else
            {
                lSpeechVariationsRefSpec =
                    mSpeechData.OnlineVoiceOvers(AttribSys::Enums::OnlineVoiceOver::E_BURNING_HOME_RUN_PLAYER_IS_NOT_RUNNER);
            }
            Attrib::Gen::languagestreamcollection lSpeechVariations(lSpeechVariationsRefSpec);
            PlayRandomSpeechVariation(lSpeechVariations, false);
            break;
        }
        }
        break;
    }

    case E_SOUND_MESSAGE_RANK_UP_SEQUENCE:
    {
        const CgsSound::Io::Message<s32>* lpMessage = static_cast<const CgsSound::Io::Message<s32>*>(lpMessageHeader);
        CGS_ASSERT_STREAM_AT(lpMessage->mData >= 1 && lpMessage->mData <= mSpeechData.Num_LicenseUpgradeVoiceOvers(),
                             "Trying to play rank up sequence " << lpMessage->mData << " when there are "
                                 << mSpeechData.Num_LicenseUpgradeVoiceOvers() << "\n",
                             BRN_SPEECHEFFECT_CPP_FILE, 627);
        const Attrib::RefSpec& lSpeechStreamRefSpec = mSpeechData.LicenseUpgradeVoiceOvers(lpMessage->mData - 1);
        Attrib::Gen::languagestreamconfiguration lSpeechStream(lSpeechStreamRefSpec);
        if (lSpeechStream.IsValid())
        {
            PlaySpeech(lSpeechStream, false);
        }
        break;
    }

    case E_SOUNDMESSAGE_TROPHY_UNLOCK:
    {
        typedef BrnProgression::TrophyUnlockData TrophyUnlockData;
        const CgsSound::Io::Message<TrophyUnlockData::UnlockType>* lpMessage =
            static_cast<const CgsSound::Io::Message<TrophyUnlockData::UnlockType>*>(lpMessageHeader);
        switch (lpMessage->mData)
        {
        case TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_STUNTS:
            PlaySpeechMapping(K_COMPLETE_ALL_STUNTS);
            break;
        case TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_SMASHES:
            PlaySpeechMapping(K_COMPLETE_ALL_SMASHES);
            break;
        case TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_JUMPS:
            PlaySpeechMapping(K_COMPLETE_ALL_JUMPS);
            break;
        case TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_TIMEROADRULES:
            PlaySpeechMapping(K_COMPLETE_ALL_TIMEROADRULES);
            break;
        case TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_CRASHROADRULES:
            PlaySpeechMapping(K_COMPLETE_ALL_CRASHROADRULES);
            break;
        case TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_ONLINECHALLENGE:
            PlaySpeechMapping(K_COMPLETE_ALL_CHALLENGES);
            break;
        }
        break;
    }

    case E_SOUNDMESSAGE_SPEECH_GAMEMODE_LOST:
    {
        if (mePlayState == E_STOPPED)
        {
            const CgsSound::Io::Message<BrnSound::GameModeLostResults>* lpMessage =
                static_cast<const CgsSound::Io::Message<BrnSound::GameModeLostResults>*>(lpMessageHeader);
            if (lpMessage->mData.meGameMode < E_MODE_OFFLINE_COUNT)
            {
                if (lpMessage->mData.miNumLossesForGameMode <= 5)
                {
                    Attrib::Gen::languagestreamcollection lVoiceOvers;
                    switch (lpMessage->mData.meGameMode)
                    {
                    case E_MODE_BURNING_ROUTE:
                        lVoiceOvers.ChangeWithDefault(mSpeechData.BurningRouteLostVoiceOvers());
                        break;
                    case E_MODE_MARKED_MAN:
                        lVoiceOvers.ChangeWithDefault(mSpeechData.MarkedManLostVoiceOvers());
                        break;
                    case E_MODE_OFFLINE_RACE:
                        lVoiceOvers.ChangeWithDefault(mSpeechData.RaceLostVoiceOvers());
                        break;
                    case E_MODE_ROAD_RAGE:
                        lVoiceOvers.ChangeWithDefault(mSpeechData.RoadRageLostVoiceOvers());
                        break;
                    case E_MODE_STUNT_ATTACK:
                        lVoiceOvers.ChangeWithDefault(mSpeechData.StuntRunLostVoiceOvers());
                        break;
                    default:
                        return;
                    }
                    CGS_ASSERT_AT(lVoiceOvers.IsValid(), "lVoiceOvers.IsValid()", BRN_SPEECHEFFECT_CPP_FILE, 722);
                    CGS_ASSERT_AT(lpMessage->mData.miNumLossesForGameMode > 0,
                                  "lpMessage->mData.miNumLossesForGameMode > 0", BRN_SPEECHEFFECT_CPP_FILE, 723);
                    PlaySpeech(lVoiceOvers.Items(lpMessage->mData.miNumLossesForGameMode - 1), false);
                }
            }
            else if (lpMessage->mData.meGameMode == E_MODE_ONLINE_FUGITIVE ||
                     lpMessage->mData.meGameMode == E_MODE_ONLINE_FREE_BURN ||
                     lpMessage->mData.meGameMode == E_MODE_ONLINE_MODE_END)
            {
                PlaySpeechMapping(K_ONLINE_SR_LOSE);
            }
        }
        break;
    }

    case E_SOUNDMESSAGE_SPEECH_FADE_STOP:
    {
        if (mePlayState != E_STOPPED)
        {
            const CgsSound::Io::Message<f32>* lpMessage = static_cast<const CgsSound::Io::Message<f32>*>(lpMessageHeader);
            Streaming::StreamingStateManager* lpStreamingStateMan = static_cast<Streaming::StreamingStateManager*>(
                GetLogicModule()->GetEnvironment().GetStateManager(6));
            CGS_ASSERT_AT(lpStreamingStateMan, "lpStreamingStateMan", BRN_SPEECHEFFECT_CPP_FILE, 757);
            Streaming::StreamStopRequest lRequest(this, lpMessage->mData);
            lpStreamingStateMan->PostStreamRequest(lRequest);
        }
        break;
    }

    case E_SOUNDMESSAGE_SPEECH_INTRO:
    {
        const CgsSound::Io::Message<BrnGui::GuiEventAudioEventIntros>* lpMessage =
            static_cast<const CgsSound::Io::Message<BrnGui::GuiEventAudioEventIntros>*>(lpMessageHeader);
        if (lpMessage->mData.mbIsJunctionAlreadyWon && lpMessage->mData.miPlayerRank < 5)
        {
            switch (lpMessage->mData.meGameMode)
            {
            case E_MODE_OFFLINE_RACE:
                PlaySpeechMapping(K_ALREADY_COMPLETED_RACE);
                break;
            case E_MODE_BURNING_ROUTE:
                PlaySpeechMapping(K_ALREADY_COMPLETED_BURNING_ROUTE);
                break;
            case E_MODE_MARKED_MAN:
                PlaySpeechMapping(K_ALREADY_COMPLETED_MARKED_MAN);
                break;
            case E_MODE_ROAD_RAGE:
                PlaySpeechMapping(K_ALREADY_COMPLETED_ROAD_RAGE);
                break;
            case E_MODE_STUNT_ATTACK:
                PlaySpeechMapping(K_ALREADY_COMPLETED_STUNT_RUN);
                break;
            }
        }
        else
        {
            char lpcSpeechName[KU_MAX_SPEECH_NAME_LENGTH];
            bool lbUseShortIntro =
                lpMessage->mData.muPlayerHasWonGameModeCount >= KU_NUM_EVENTS_COMPLETED_UNTIL_SHORT_INTROS;
            switch (lpMessage->mData.meGameMode)
            {
            case E_MODE_OFFLINE_RACE:
                CgsCore::SPrintf(lpcSpeechName, KU_MAX_SPEECH_NAME_LENGTH, "%s%s_%d%s_%s",
                                 GameModeToString(lpMessage->mData.meGameMode),
                                 CompassDirectionToString(lpMessage->mData.meCompassDirection),
                                 lpMessage->mData.mDestinationLandmarkID, IsOneOnOne() ? "_ooo" : "",
                                 lbUseShortIntro ? "s" : "l");
                PlaySpeechMapping(CgsSound::Playback::Name(lpcSpeechName));
                break;
            case E_MODE_BURNING_ROUTE:
            case E_MODE_MARKED_MAN:
                CgsCore::SPrintf(lpcSpeechName, KU_MAX_SPEECH_NAME_LENGTH, "%s%s_%d_%s",
                                 GameModeToString(lpMessage->mData.meGameMode),
                                 CompassDirectionToString(lpMessage->mData.meCompassDirection),
                                 lpMessage->mData.mDestinationLandmarkID, lbUseShortIntro ? "s" : "l");
                PlaySpeechMapping(CgsSound::Playback::Name(lpcSpeechName));
                break;
            case E_MODE_ROAD_RAGE:
                if (lbUseShortIntro)
                {
                    muNextRoadRageIntroIndex = (muNextRoadRageIntroIndex + 1) % mSpeechData.Num_RoadRageIntrosShort();
                    PlaySpeech(mSpeechData.RoadRageIntrosShort(muNextRoadRageIntroIndex), false);
                }
                else
                {
                    muNextRoadRageIntroIndex = (muNextRoadRageIntroIndex + 1) % mSpeechData.Num_RoadRageIntros();
                    PlaySpeech(mSpeechData.RoadRageIntros(muNextRoadRageIntroIndex), false);
                }
                break;
            case E_MODE_STUNT_ATTACK:
                if (lbUseShortIntro)
                {
                    muNextStuntRunIntroIndex = (muNextStuntRunIntroIndex + 1) % mSpeechData.Num_StuntRunIntrosShort();
                    PlaySpeech(mSpeechData.StuntRunIntrosShort(muNextStuntRunIntroIndex), false);
                }
                else
                {
                    muNextStuntRunIntroIndex = (muNextStuntRunIntroIndex + 1) % mSpeechData.Num_StuntRunIntros();
                    PlaySpeech(mSpeechData.StuntRunIntros(muNextStuntRunIntroIndex), false);
                }
                break;
            }
        }
        break;
    }

    default:
        CGS_FAIL_AT("Unexpected sound message.", BRN_SPEECHEFFECT_CPP_FILE, 879);
        break;
    }
}


} // namespace Logic
} // namespace BrnSound

#undef BRN_SPEECHEFFECT_CPP_FILE
