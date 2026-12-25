#ifndef BRN_SOUND_LOGIC_BRN_SPEECH_EFFECT_H
#define BRN_SOUND_LOGIC_BRN_SPEECH_EFFECT_H

#include "types.hpp"
#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"
#include "GameSource/Sound/Streaming/BrnIStreamUser.h"
#include "GameSource/Gui/BrnGuiShared.h"   // BrnGui::ECompassPoints (CompassDirectionToString's DWARF parameter)
#include "GameSource/AttribSys/Generated/classes/speechdata.h"   // mSpeechData (DWARF BrnSpeechEffect.h:242)
#include "GameSource/AttribSys/Enums/eLanguage.h"                // meLanguage (DWARF BrnSpeechEffect.h:244)

namespace Attrib
{
    struct RefSpec;
    namespace Gen
    {
        class languagestreamcollection;
        class languagestreamconfiguration;
    }
}

namespace BrnSound
{
namespace Logic
{
namespace Streaming { class StreamingStateManager; }

class SpeechEffect : public BrnEffectObject,
                     public Streaming::IStreamUser
{
public:
    enum EPlayState
    {
        E_STOPPED = 0,
        E_PLAY_REQUESTED = 1,
        E_PLAYING = 2
    };

    SpeechEffect();
    virtual ~SpeechEffect();

    CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const ;
    const char* GetTypeName() const ;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF: static data member (ARTIST 0x82F2F8EC)
    static CgsSound::Logic::EffectObject* CreateObject(u32 auType);

    bool Attach() ;
    bool Detach() ;
    void UpdateParams(f32 afDeltaTime) ;
    void Notify(const CgsSound::Io::MessageHeader* apMessage) ;

    const CgsSound::Logic::VoiceWrapper::CreateParams& GetCreateParams() const ;
    void UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& arVoice,
                           f32 afGain, f32 afElapsedTime) ;
    void StreamStopped() ;

    bool PlaySpeechMapping(CgsSound::Playback::Name lSpeechName, bool lbSendVOFinishedMessage = false);
    void PlayStream(u32 auContentSpec, bool abFirstTimeTip = false);
    // DWARF (_compile/BrnSoundUnity.cpp): CompassDirectionToString(BrnGui::ECompassPoints) and
    // GameModeToString(GuiEventStopMode::EGameModeType), one parameter each (ARTIST reads it in r4).
    // The mode enum's home does not include cleanly here, so it is carried as s32 as in
    // BrnGuiDemangledEventTypes.h (GuiEventStopMode::meStoppedGameModeType).
    const char* CompassDirectionToString(BrnGui::ECompassPoints leCompassPoint);
    const char* GameModeToString(s32 leGameMode);

    // DWARF BrnSpeechEffect.cpp:344 -- CgsLanguage::ELanguage -> AttribSys::Enums::eLanguage.
    // X360 @0x82687F80 (a bare switch; the console calls it on the message payload).
    static AttribSys::Enums::eLanguage::eLanguage GetLanguage(s32 aeCgsLanguage);

    // X360 @0x8269E918 -- DWARF BrnSpeechEffect.h:118 `bool GetSpeechMapping(SoundLogicModule*, Name, RefSpec&)`, in the public
    // section (h:60..:122): MusicEffect::GetStreamFromVideoName 0x826BB9B0 calls it too (0x826BB9FC).
    static bool GetSpeechMapping(BrnSound::Module::SoundLogicModule* lpLogicModule, CgsSound::Playback::Name lSpeechName,
                                 Attrib::RefSpec& lLanguageStreamRefSpec);

private:
    // X360 @0x826BCC68 (`PlaySpeech(const languagestreamconfiguration&, bool)`) and its
    // RefSpec-taking sibling: ContentSpecs[meLanguage] -> PlayStream.
    bool PlaySpeech(const Attrib::RefSpec& arRefSpec, bool abFirstTimeTip);
    bool PlaySpeech(const Attrib::Gen::languagestreamconfiguration& arStream, bool abFirstTimeTip);
    // X360 @0x826D3098: pick a random element of the collection's Items array.
    bool PlayRandomSpeechVariation(const Attrib::Gen::languagestreamcollection& arVariations,
                                   bool abFirstTimeTip);

    // X360 @0x8269E6C8 / @0x8269E838.
    bool IsOneOnOne() const;
    bool IsLocalPlayerRunner() const;


    // DWARF BrnSpeechEffect.h:231..:250 in declaration order; the offsets are ARTIST's (the constructor 0x826BB4E8 stores
    // the base vptrs, the IStreamUser vptr at +0x38 and CreateParams at +0x40..+0x6C, then runs speechdata's constructor
    // at +0x74; nothing else, so mePlayState and the flags are left to Attach). There is no cached streaming-manager
    // member: Detach and PlayStream read the state manager from the logic module each time.
    EPlayState mePlayState;                                         // +0x3C  h:231
    CgsSound::Logic::VoiceWrapper::CreateParams mParams;            // +0x40  h:237
    bool mbFlagSpeechIsStillPlaying;                                // +0x70  h:239
    bool mbFirstTimeTipPlaying;                                     // +0x71  h:240
    Attrib::Gen::speechdata mSpeechData;                            // +0x74  h:242
    AttribSys::Enums::eLanguage::eLanguage meLanguage;              // +0x84  h:244
    u32 muNextRoadRageIntroIndex;                                   // +0x88  h:246
    u32 muNextStuntRunIntroIndex;                                   // +0x8C  h:247
    uintptr_t muQueuedContentSpec;                                  // +0x90  h:249
    bool mbQueuedSpeechIsFirstTimeTip;                              // +0x94  h:250
};

// The header's own path, as its inline functions' asserts bake it (string 0x820ACD48).
#define BRN_SPEECHEFFECT_H_FILE "..\\..\\..\\GameSource\\Sound/Global/BrnSpeechEffect.h"

// ARTIST 0x82687000: a switch returning one literal per point (jump table 0x8268702C), the
// default asserting on BrnSpeechEffect.h:321 (the function's DWARF home is the header).
inline const char* SpeechEffect::CompassDirectionToString(BrnGui::ECompassPoints leCompassPoint)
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

inline const char* SpeechEffect::GameModeToString(s32 leGameMode)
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

#endif
