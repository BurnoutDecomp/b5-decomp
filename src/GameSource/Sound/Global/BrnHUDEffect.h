#ifndef BRN_SOUND_LOGIC_BRN_HUD_EFFECT_H
#define BRN_SOUND_LOGIC_BRN_HUD_EFFECT_H

#include "types.hpp"
#include "BrnCommonTypes.h"                                        // Vector3 (GetSlipstreamAmount params), CgsID
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"
#include "GameShared/GameClasses/Sound/Logic/CgsVoiceWrapper.h"    // CgsSound::Logic::VoiceWrapper (maVoices / CustomHudVoice)
#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"   // committed BrnEffectObject dual base (BY NAME)
#include "GameSource/Sound/Global/BrnMusicEffect.h"                // BrnSound::Logic::MusicStream (mMusicStream)
#include "GameSource/AttribSys/Generated/classes/presentationcomponent.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"             // BrnGui::GuiAudioEvent (mLastPlayedEvent)
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"   // RootInputBuffer::ScoringOutputInterface (the game-mode HUD lane's argument)

// =============================================================================
// BrnSound::Logic::HUDEffect
//   GameSource/Sound/Global/BrnHUDEffect.h (DWARF home) +
//   GameSource/Sound/Global/BrnHUDEffect.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. HUDEffect is the sound-logic EFFECT
// OBJECT that plays the HUD/GUI stings: it is registered with ObjectID 0x10, so
// CgsSound::Logic::StateManager's CreateEffectFromRegistry resolves it as
// state ((0x10 >> 16) & 0xFF) == 0 (Global) / effect id ((0x10 >> 4) & 0x7F) == 1,
// which is exactly the (manager 0, state 0, effect 1) address sound message 5
// (E_SOUNDMESSAGE_GUIAUDIO_EVENT) is posted to by
// SoundLogicModule::ProcessGuiEvents case 456.
//
// THE RECON'D FUNCTION SET OF THIS TU (each with its ARTIST address):
//   HUDEffect()                       @ 0x826E1940
//   ~HUDEffect()                      @ 0x826E1BC8
//   Attach()                          @ 0x8269C3C8
//   Detach()                          @ 0x826F5EF0
//   ProcessUpdate()                   @ 0x826E7220
//   UpdateParams(f32)                 @ 0x827037E0 (export hole; raw ARTIST PPC)
//   UpdateSlipStreaming(f32)          @ 0x82701BA8
//   Notify(const MessageHeader*)      @ 0x826F5F68
//   FindEventMapping(...)             @ 0x82686928
//   IsReTrigger(const GuiAudioEvent*) @ 0x82686858
//   GetFreeVoice(u8)                  @ 0x826D2530
//   PlaySound(const SampleTag&, u8)   @ 0x826F6338
//   GetSlipstreamAmount(...)          @ 0x82686BA8
//   GameModeData::GameModeData        @ 0x826AFE88
//   GameModeData::Reset               @ 0x826977D8
//
// The message-driven GUI sting lane (Notify -> FindEventMapping -> maVoices),
// convoy slipstream lane (UpdateParams -> UpdateSlipStreaming), and score/countdown
// lane (UpdateParams -> UpdateGameModeHud) are reconstructed here.
//
// LAYOUT (X360 byte offsets, all cross-checked between FOUR functions at once --
// the virtuals receive the EffectBase sub-object pointer, which the asm shows as
// `this + 4`, while the private helpers receive `HUDEffect*` directly, which is
// why the same field reads as a1+1180 in Attach/Notify and a1+1184 nowhere):
//     +0x038 (  56)  mau8RoundRobins[256]   (FindEventMapping `*(v21 + a1 + 56)`)
//     +0x138 ( 312)  maVoices[3]            (Detach `a1 + 308`, stride 80)
//     +0x228 ( 552)  mau8MixerOutputs[3]    (Attach `*(v6 - 3) = 3`)
//     +0x22B ( 555)  mau8ChokeGroups[3]     (Attach `*v6++ = 0`)
//     +0x230 ( 560)  maGameModeVoices[4]    (Detach `a1 + 556`, stride 92)
//     +0x3A0 ( 928)  mMusicStream           (0x60 bytes; Attach LP 96000 / priority 2)
//     +0x400 (1024)  mSlipstreamAverage     (0x30 bytes; samples/cursor/mean)
//     +0x430 (1072)  mGameModeData          (Reset @0x8270275C `addi r3, r26, 0x430`;
//                                           every member below lines up with the
//                                           console's a1+1072.. cursors, e.g.
//                                           mEventTimeRemaining at 0x460(r31) in
//                                           UpdateRoadRage @0x82701AD0)
//     +0x4A0 (1184)  mHudMessageData        (Attach ChangeWithDefault(a1 + 1180))
//     +0x4B0 (1200)  mLastPlayedEvent       (Notify `*(a1 + 1196) = *v15`)
//     +0x4C8 (1224)  mLastReceivedHudMessage(Notify `*(a1 + 1220) = *(a2 + 32)`)
//     +0x4D0 (1232)  mfTimeSinceLastTrigger (Attach 0.5, Notify 0.0, IsReTrigger < 0.5)
//     +0x4D4 (1236)  muRoundRobin
// Members are pinned BY NAME + SEQUENCE; absolute offsets are NOT static_asserted
// on the 64-bit host (pointer members widen).
// =============================================================================

namespace BrnSound
{
namespace Logic
{
extern bool KB_HUD_SPEW_MESSAGES;

// BrnHUDEffect.h:47 (DWARF). One HUD voice with its client-side volume/pitch and
// the dynamic-mixer output slot it reads its gain from. 92 bytes on the console
// (VoiceWrapper 0x50 + two floats + one byte + pad), which is exactly the stride
// Detach @0x826F5EF0 and ProcessUpdate @0x826E7220 walk maGameModeVoices with.
struct CustomHudVoice
{
    // BrnHUDEffect.h:55, inlined in HUDEffect::HUDEffect (ARTIST 0x826E1A84..0x826E1AC0).
    void Construct()
    {
        mfClientVolume = 1.0f;
        mfClientPitch  = 1.0f;
        mu8MixerOutput = 3;
    }

    // BrnHUDEffect.h:62, inlined in HUDEffect::Attach (ARTIST 0x8269C44C..0x8269C454).
    bool Prepare()
    {
        mfClientVolume = 1.0f;
        mfClientPitch  = 1.0f;
        mu8MixerOutput = 3;
        return true;
    }

    CgsSound::Logic::VoiceWrapper mVoice;   // BrnHUDEffect.h:68  (+0x00)
    f32                           mfClientVolume; // :70          (+0x50)
    f32                           mfClientPitch;  // :71          (+0x54)
    u8                            mu8MixerOutput; // :72          (+0x58)
};

// BrnHUDEffect.h:106 (DWARF). HUDEffect : public BrnSound::Logic::BrnEffectObject.
struct HUDEffect : public BrnSound::Logic::BrnEffectObject
{
    enum { E_NUM_VOICES = 3, E_NUM_GAME_MODE_VOICES = 4, KI_MAX_MAPPINGS = 256 };

    // BrnHUDEffect.h:124 (DWARF). The presentation splice-bank tags the game-mode
    // HUD lane plays through PlaySound(ePresentationSampleTags, u8).
    enum ePresentationSampleTags
    {
        E_SPLICE_SMASH_THROUGH         = 0,
        E_SPLICE_STUNT                 = 1,
        E_SPLICE_CAMERA_CUT            = 2,
        E_SPLICE_JUMP_CAM_LANDING      = 3,
        E_SPLICE_STUNT_NEGATIVE        = 4,
        E_SPLICE_STUNT_POSITIVE1       = 5,
        E_SPLICE_STUNT_POSITIVE2       = 6,
        E_SPLICE_STUNT_POSITIVE3       = 7,
        E_SPLICE_QUIT_EVENT            = 8,
        E_SPLICE_STUNT_SCORE_FAST      = 9,
        E_SPLICE_STUNT_SCORE_MEDIUM    = 10,
        E_SPLICE_STUNT_SCORE_SLOW      = 11,
        E_SPLICE_STUNT_SCORE_V_SLOW    = 12,
        E_SPLICE_STUNT_MULTIPLIERS     = 13,
        E_SPLICE_EVENT_COUNTDOWN       = 14,
        E_SPLICE_SHOWTIME_SCORE_FAST   = 15,
        E_SPLICE_SHOWTIME_SCORE_MEDIUM = 16,
        E_SPLICE_SHOWTIME_SCORE_SLOW   = 17,
        E_SPLICE_SHOWTIME_SCORE_V_SLOW = 18,
        E_SPLICE_SHOWTIME_BOOST_EARN   = 19,
        E_SPLICE_ROAD_RAGE_TIME_ADD    = 20,
        E_SPLICE_ROAD_RAGE_COUNT_DOWN  = 21,
        E_SPLICE_ROAD_RAGE_TIME_ENDED  = 22,
        E_SPLICE_ONLINE_RIVAL_SWEEP    = 23
    };



    // BrnHUDEffect.h:290 (DWARF). Per-game-mode HUD-audio data block.
    struct GameModeData
    {
        // The members' own constructors. @ 0x826AFE88.
        GameModeData();

        // BrnHUDEffect.h:298 (DWARF), header-inline: HUDEffect::HUDEffect expands it (ARTIST 0x826E1AF8..0x826E1B68).
        void Construct()
        {
            mEventScoreDelta.Flush(0.0f);
            mEventTimeRemaining.Flush(0.0f);
            mEventBoostAmount.Flush(0.0f);
            mfTimeSinceScoreTick = 0.0f;
            mStuntScore.Flush(0);
            mStuntComboMultiplier.Flush(1);
            mStuntResultScore.Flush(0);
            mShowtimeScore.Flush(0.0f);
            mShowtimeBoostDelta.Flush(0.0f);
            mbTimeExtended = true;
        }

        // BrnHUDEffect.h:305 (DWARF). Logical reset between events (combo
        // multiplier defaults to 1, time-extended flag set). @ 0x826977D8.
        void Reset();

        // ORDER mirrors the DWARF / X360 access sequence.
        CgsSound::Utils::Average<10, f32> mEventScoreDelta;     // :312
        CgsSound::Utils::DataPoint<f32>   mEventTimeRemaining;  // :313
        CgsSound::Utils::DataPoint<f32>   mEventBoostAmount;    // :314
        f32                               mfTimeSinceScoreTick; // :315
        CgsSound::Utils::DataPoint<s32>   mStuntScore;          // :318
        CgsSound::Utils::DataPoint<s32>   mStuntComboMultiplier;// :319
        CgsSound::Utils::DataPoint<s32>   mStuntResultScore;    // :320
        CgsSound::Utils::DataPoint<f32>   mShowtimeScore;       // :323
        CgsSound::Utils::DataPoint<f32>   mShowtimeBoostDelta;  // :324
        bool                              mbTimeExtended;       // :327
    };

    // @ 0x826E1940 -- the anchor ctor.
    HUDEffect();

    // @ 0x826E1E00 vector deleting destructor + @ 0x826E1BC0 adjustor{4} forward to
    // this virtual dtor (compiler-synthesised; the leaf anchor is @0x826E1BC8).
    virtual ~HUDEffect();
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F88C)

    CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const ;
    const char* GetTypeName() const ;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();
    static CgsSound::Logic::EffectObject* CreateObject(u32 auType);

    // @ 0x8269C3C8 -- bind the HUD-message mapping table and reset every voice.
    virtual bool Attach();
    // @ 0x826F5EF0 -- release all seven voices after the base detach.
    virtual bool Detach();
    // @ 0x826E7220 -- pump the seven wrappers and re-apply their DMix gains.
    virtual void ProcessUpdate();
    // @ 0x826F5F68 -- the GUI audio event (sound message 5) entry point.
    virtual void Notify(const CgsSound::Io::MessageHeader* apMessageHeader);
    // Advance the re-trigger timer and update the slipstream/game-mode HUD lanes.
    virtual void UpdateParams(f32 af32DeltaTime);

    // @ 0x82686BA8. Slipstream-audio weight from player position, predicted front-car
    // position, and negated normalized front-car direction in v1/v2/v3. `this` (r3) is
    // unused by the body. UpdateSlipStreaming passes the result on without rounding (0x82701F1C..0x82701F30).
    f32 GetSlipstreamAmount(Vector3 lPlayerPosition,
                            Vector3 lFrontPredictedPosition,
                            Vector3 lNegatedFrontDirection);

private:
    // @ 0x82686928 (DWARF BrnHUDEffect.cpp:402).
    bool FindEventMapping(const Attrib::Gen::presentationcomponent& lComponent,
                          const BrnGui::GuiAudioEvent* lpAudioEvent,
                          s32& liSampleOut, u8& lu8MixerOutputOut, u8& lu8ChokeGroupOut);
    // DWARF BrnHUDEffect.cpp:451, inlined in Notify (ARTIST 0x826F60D4..0x826F60F4).
    bool FindPauseEventMapping(const BrnGui::GuiAudioEvent* lpAudioEvent,
                               s32& liSampleOut, u8& lu8MixerOutputOut, u8& lu8ChokeGroupOut) const;
    // @ 0x82686858 (DWARF BrnHUDEffect.cpp:351).
    bool IsReTrigger(const BrnGui::GuiAudioEvent* lpAudioEvent) const;

    // ---- the game-mode HUD audio lane ------------------------------------------
    // Called from UpdateParams after the convoy slipstream update.
    void UpdateGameModeHud(const Module::SoundLogicModule* lpLogicModule);   // @0x82702670
    // ARTIST @0x82701BA8. The member type/extent is fixed by constructor, Attach,
    // and Record accesses; DecFIGS does not supply the original member identifier.
    void UpdateSlipStreaming(f32 afDeltaTime);
    // DWARF BrnHUDEffect.h:694 takes the scoring interface (the body never reads it; UpdateGameModeHud passes it).
    void UpdateShowtime(const Module::Io::RootInputBuffer::ScoringOutputInterface* apScoring);   // @0x82701830
    void UpdateRoadRage(const Module::Io::RootInputBuffer::ScoringOutputInterface* apScoring);   // @0x82701AA0
    void UpdateStuntRun(const Module::Io::RootInputBuffer::ScoringOutputInterface* apScoring);   // @0x82701598
    // @0x826FE400 -- the countdown cue Road Rage, Stunt Attack and the timed events share.
    void UpdateEventTimeRemaining(f32 afTimeRemaining, f32 afWindow,
                                  ePresentationSampleTags aeTag, u8 au8MixerOutput);
    // @0x826FE540 -- the splice-bank PlaySound overload (DWARF's second one).
    void PlaySound(ePresentationSampleTags aeTag, u8 au8MixerOutput);
    // @ 0x826D2530 (DWARF BrnHUDEffect.cpp:480).
    s32 GetFreeVoice(u8 au8ChokeGroup);
    // @ 0x826F6338 (DWARF BrnHUDEffect.cpp:911) -- the game-mode HUD voice lane.
    void PlaySound(const BrnEffectObject::SampleTag& lSampleTag, u8 lu8MixerOutput);

public:
    // --- members, DWARF BrnHUDEffect.h:331-343 order -------------------------
    u8                            mau8RoundRobins[KI_MAX_MAPPINGS];   // :331
    CgsSound::Logic::VoiceWrapper maVoices[E_NUM_VOICES];             // :332
    u8                            mau8MixerOutputs[E_NUM_VOICES];     // :333
    u8                            mau8ChokeGroups[E_NUM_VOICES];      // :334
    CustomHudVoice                maGameModeVoices[E_NUM_GAME_MODE_VOICES]; // :336
    // ARTIST constructor/Attach and MusicStream::Update prove this 0x60-byte
    // subobject begins at +0x3A0. The following 0x30-byte average is a separate
    // HUDEffect region, not part of MusicStream.
    MusicStream                   mMusicStream;
    // ARTIST UpdateSlipStreaming records at this+0x400 and reads the mean at
    // +0x42C; ctor and Attach clear the same 10 samples, cursor and mean. The
    // original member name is absent from the DecFIGS HUDEffect declaration, so
    // this is a descriptive name for the attested Average<10,f32> owner/span.
    CgsSound::Utils::Average<10, f32> mSlipstreamAverage;
    GameModeData                  mGameModeData;                      // :338
    Attrib::Gen::presentationcomponent mHudMessageData;               // :339
    BrnGui::GuiAudioEvent         mLastPlayedEvent;                   // :340
    CgsID                         mLastReceivedHudMessage;            // :341
    f32                           mfTimeSinceLastTrigger;             // :342
    u32                           muRoundRobin;                       // :343

};

} // namespace Logic
} // namespace BrnSound

#endif // BRN_SOUND_LOGIC_BRN_HUD_EFFECT_H
